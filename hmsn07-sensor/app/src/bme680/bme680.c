#include "bme680.h"

int bme680_read_calib(const struct device *i2c_dev, struct bme680_calib *calib)
{
    uint8_t buf[2];
    uint8_t reg;

    /* T1 — unsigned 16-bit, LSB first */
    reg = BME680_REG_T1_LSB;
    if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, buf, 2) != 0) {
        return -1;
    }
    calib->T1 = (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));

    /* T2 — signed 16-bit, LSB first */
    reg = BME680_REG_T2_LSB;
    if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, buf, 2) != 0) {
        return -1;
    }
    calib->T2 = (int16_t)(buf[0] | ((uint16_t)buf[1] << 8));

    /* T3 — signed 8-bit */
    reg = BME680_REG_T3;
    if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, buf, 1) != 0) {
        return -1;
    }
    calib->T3 = (int8_t)buf[0];

    return 0;
}

int32_t bme680_compensate_temp(struct bme680_calib *calib, uint32_t adc_temp)
{
    int32_t var1, var2, var3;

    /* BME680 datasheet section 3.3.1 compensation formula */
    var1 = ((int32_t)adc_temp >> 3) - ((int32_t)calib->T1 << 1);
    var2 = (var1 * (int32_t)calib->T2) >> 11;
    var3 = (((var1 >> 1) * (var1 >> 1)) >> 12) * ((int32_t)calib->T3 << 4);
    var3 = var3 >> 14;

    calib->t_fine = var2 + var3;

    return ((calib->t_fine * 5) + 128) >> 8; /* result in °C * 100 */
}

int bme680_init(const struct device *i2c_dev, struct bme680_calib *calib)
{
    uint8_t chip_id;
    uint8_t reg;
    uint8_t cmd[2];

    reg = BME680_REG_CHIP_ID;
    if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, &chip_id, 1) != 0) {
        printk("BME680: cannot reach sensor\n");
        return -1;
    }
    if (chip_id != BME680_CHIP_ID_VAL) {
        printk("BME680: wrong chip ID 0x%02x\n", chip_id);
        return -1;
    }
    printk("BME680: chip ID 0x%02x OK\n", chip_id);

    /* soft reset */
    cmd[0] = BME680_REG_RESET;
    cmd[1] = BME680_RESET_VAL;
    i2c_write(i2c_dev, cmd, 2, BME680_ADDR);
    k_msleep(10);

    if (bme680_read_calib(i2c_dev, calib) != 0) {
        printk("BME680: calibration read failed\n");
        return -1;
    }
    printk("BME680: T1=%u T2=%d T3=%d\n", calib->T1, calib->T2, calib->T3);

    /* humidity oversampling x1 */
    cmd[0] = BME680_REG_CTRL_HUM;
    cmd[1] = 0x01;
    i2c_write(i2c_dev, cmd, 2, BME680_ADDR);

    return 0;
}

int bme680_read_temp(const struct device *i2c_dev, struct bme680_calib *calib, int32_t *temp_out)
{
    uint8_t cmd[2];
    uint8_t reg;
    uint8_t status;
    uint8_t raw[3];

    /* trigger forced mode measurement — temp oversampling 2x */
    cmd[0] = BME680_REG_CTRL_MEAS;
    cmd[1] = 0x41;
    if (i2c_write(i2c_dev, cmd, 2, BME680_ADDR) != 0) {
        return -1;
    }

    /* wait for measurement to complete */
    do {
        k_msleep(5);
        reg = BME680_REG_STATUS;
        if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, &status, 1) != 0) {
            return -1;
        }
    } while (status & BME680_STATUS_MEASURING);

    /* read 3 raw temperature registers */
    reg = BME680_REG_TEMP_MSB;
    if (i2c_write_read(i2c_dev, BME680_ADDR, &reg, 1, raw, 3) != 0) {
        return -1;
    }

    /* combine into 20-bit ADC value */
    uint32_t adc_temp = ((uint32_t)raw[0] << 12) |
                        ((uint32_t)raw[1] << 4)  |
                        ((uint32_t)raw[2] >> 4);

    *temp_out = bme680_compensate_temp(calib, adc_temp);

    return 0;
}