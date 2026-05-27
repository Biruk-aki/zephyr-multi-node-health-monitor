#include "max30101.h"

#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>
#include <zephyr/kernel.h>
#include <math.h>

/* =========================================================
 * Register map
 * ========================================================= */
#define MAX30101_ADDR       0x57

#define REG_INTR_STATUS_1   0x00
#define REG_INTR_STATUS_2   0x01
#define REG_INTR_ENABLE_1   0x02
#define REG_INTR_ENABLE_2   0x03
#define REG_FIFO_WR_PTR     0x04
#define REG_OVF_COUNTER     0x05
#define REG_FIFO_RD_PTR     0x06
#define REG_FIFO_DATA       0x07
#define REG_FIFO_CONFIG     0x08
#define REG_MODE_CONFIG     0x09
#define REG_SPO2_CONFIG     0x0A
#define REG_LED1_PA         0x0C   /* RED */
#define REG_LED2_PA         0x0D   /* IR  */

/* =========================================================
 * I2C device handle (I2C1 = GP2/GP3)
 * ========================================================= */
static const struct device *i2c_dev;

//configuration
#define SPO2_SAMPLES_MAX 100 //limit 
static  uint8_t SPO2_SAMPLES = 15; //samples before calculating spo2,

/* =========================================================
 * Low-level helpers
 * ========================================================= */
static int write_reg(uint8_t reg, uint8_t val)
{
    uint8_t data[2] = {reg, val};
    return i2c_write(i2c_dev, data, 2, MAX30101_ADDR);
}

static int read_reg(uint8_t reg, uint8_t *val)
{
    return i2c_burst_read(i2c_dev, MAX30101_ADDR, reg, val, 1);
}

static int read_fifo_raw(uint8_t *data, int len)
{
    return i2c_burst_read(i2c_dev, MAX30101_ADDR, REG_FIFO_DATA, data, len);
}

/* =========================================================
 * Initialise sensor
 * ========================================================= */
int max30101_init(void)
{
    i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));

    if (!device_is_ready(i2c_dev)) {
        printk("MAX30101: I2C1 not ready\n");
        return -1;
    }

    k_msleep(50);

    /* Software reset */
    write_reg(REG_MODE_CONFIG, 0x40);
    k_msleep(100);

    /* Clear FIFO pointers */
    write_reg(REG_FIFO_WR_PTR,  0x00);
    write_reg(REG_OVF_COUNTER,  0x00);
    write_reg(REG_FIFO_RD_PTR,  0x00);

    /*
     * FIFO config:
     *   SMP_AVE = 111b (32 samples averaged) — slows effective output rate
     *   FIFO_ROLLOVER_EN = 1
     *   FIFO_A_FULL = 0x0F
     * Averaging 32 samples at 100sps gives ~3 output samples/sec,
     * which is plenty for SpO2 and prevents FIFO overflow.
     */
    write_reg(REG_FIFO_CONFIG, 0xEF);

    /* SpO2 mode: both RED (LED1) and IR (LED2) active */
    write_reg(REG_MODE_CONFIG, 0x03);

    /*
     * SpO2 config:
     *   SPO2_ADC_RGE  = 01 (4096 nA full scale)
     *   SPO2_SR       = 001 (100 samples/s)
     *   LED_PW        = 11  (18-bit, 411 µs pulse)
     */
    write_reg(REG_SPO2_CONFIG, 0x27);

    /* LED pulse amplitude (~7 mA each) */
    write_reg(REG_LED1_PA, 0x24);   /* RED */
    write_reg(REG_LED2_PA, 0x24);   /* IR  */

    printk("MAX30101: initialised on I2C1 (GP2/GP3)\n");
    return 0;
}

/* =========================================================
 * Read one sample from the FIFO
 *
 * The MAX30101 FIFO stores samples as two consecutive
 * 3-byte words (MSB first, 18-bit data in bits [17:0]):
 *   byte0[1:0] | byte1[7:0] | byte2[7:0]  → first LED channel
 *   byte3[1:0] | byte4[7:0] | byte5[7:0]  → second LED channel
 *
 * In SpO2 mode the order is: RED first, IR second.
 * ========================================================= */
int max30101_read(uint32_t *red, uint32_t *ir)
{
    uint8_t wr_ptr = 0, rd_ptr = 0, ovf = 0;
    read_reg(REG_FIFO_WR_PTR,  &wr_ptr);
    read_reg(REG_FIFO_RD_PTR,  &rd_ptr);
    read_reg(REG_OVF_COUNTER,  &ovf);

    /* If overflow occurred, reset FIFO pointers and try again next call */
    if (ovf > 0) {
        printk("MAX30101: FIFO overflow (%d), resetting\n", ovf);
        write_reg(REG_FIFO_WR_PTR, 0x00);
        write_reg(REG_OVF_COUNTER, 0x00);
        write_reg(REG_FIFO_RD_PTR, 0x00);
        return -2;
    }

    int num_samples = ((int)wr_ptr - (int)rd_ptr + 32) % 32;
    if (num_samples == 0) {
        return -2;   /* FIFO empty — caller should retry */
    }

    uint8_t buf[6];
    if (read_fifo_raw(buf, 6) != 0) {
        return -1;
    }

    /* RED is first in SpO2 mode */
    *red = ((uint32_t)(buf[0] & 0x03) << 16) |
           ((uint32_t)buf[1]           <<  8) |
            (uint32_t)buf[2];

    /* IR is second */
    *ir  = ((uint32_t)(buf[3] & 0x03) << 16) |
           ((uint32_t)buf[4]           <<  8) |
            (uint32_t)buf[5];

    return 0;
}

/* =========================================================
 * SpO2 estimation
 *
 * A proper implementation needs AC/DC separation (Ratio-of-
 * Ratios).  This version averages N samples, separates AC
 * (peak-to-peak) from DC (mean), then applies the empirical
 * formula:  SpO2 = 110 - 25 * R
 * where R = (AC_red / DC_red) / (AC_ir / DC_ir)
 *
 * For a medical-grade result you would use a pre-characterised
 * lookup table supplied by Maxim, but this is a reasonable
 * demonstration approximation.
 * ========================================================= */
//#define SPO2_SAMPLES 50

void max30101_apply_config(uint8_t cmd, uint8_t val){
    if(cmd==0xB2){
        if(val > 0 && val <= SPO2_SAMPLES_MAX){
            SPO2_SAMPLES = val;
        }
    }
}

int max30101_get_spo2(float *spo2)
{
    uint32_t red_buf[SPO2_SAMPLES];
    uint32_t ir_buf[SPO2_SAMPLES];

    /* Collect samples */
     
    for (int i = 0; i < SPO2_SAMPLES; i++) {
        int ret;
        /* Retry until a fresh sample is available */
        do {
            ret = max30101_read(&red_buf[i], &ir_buf[i]);
            if (ret == -2) {
                k_msleep(10);
            } else if (ret != 0) {
                return -1;
            }
        } while (ret == -2);
        k_msleep(10);
    }

    /* Compute DC (mean) and AC (peak-to-peak) for each channel */
    uint64_t sum_red = 0, sum_ir = 0;
    uint32_t max_red = 0, min_red = UINT32_MAX;
    uint32_t max_ir  = 0, min_ir  = UINT32_MAX;

    for (int i = 0; i < SPO2_SAMPLES; i++) {
        sum_red += red_buf[i];
        sum_ir  += ir_buf[i];
        if (red_buf[i] > max_red) max_red = red_buf[i];
        if (red_buf[i] < min_red) min_red = red_buf[i];
        if (ir_buf[i]  > max_ir)  max_ir  = ir_buf[i];
        if (ir_buf[i]  < min_ir)  min_ir  = ir_buf[i];
    }

    float dc_red = (float)sum_red / SPO2_SAMPLES;
    float dc_ir  = (float)sum_ir  / SPO2_SAMPLES;
    float ac_red = (float)(max_red - min_red);
    float ac_ir  = (float)(max_ir  - min_ir);

    if (dc_red == 0.0f || dc_ir == 0.0f || ac_ir == 0.0f) {
        *spo2 = 0.0f;
        return 0;
    }

    float R = (ac_red / dc_red) / (ac_ir / dc_ir);
    float est = 110.0f - 25.0f * R;

    /* Clamp to physiologically plausible range */
    if (est > 100.0f) est = 100.0f;
    if (est <  70.0f) est =   0.0f;   /* below 70 % → likely no finger */

    *spo2 = est;
    return 0;
}

/* =========================================================
 * Finger detection
 * ========================================================= */
int max30101_finger_detected(void)
{
    uint32_t red, ir;
    int ret = max30101_read(&red, &ir);
    if (ret != 0) {
        return 0;
    }
    /* IR values with finger present are ~100k+ on this hardware */
    return (ir > 80000U) ? 1 : 0;
}