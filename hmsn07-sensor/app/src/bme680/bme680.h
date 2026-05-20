#ifndef BME680_H
#define BME680_H


#include <zephyr/kernel.h>
#include <zephyr/drivers/i2c.h>
#include <stdint.h>

// SDO pin connected to VDDIO on Grove module → address 0x77
#define BME680_ADDR             0x77

//BME680 control registers

#define BME680_REG_CHIP_ID      0xD0    /* chip ID register — should read 0x61 */
#define BME680_CHIP_ID_VAL      0x61    /* expected chip ID value */
#define BME680_REG_RESET        0xE0    /* soft reset register */
#define BME680_RESET_VAL        0xB6    /* value to trigger soft reset */
#define BME680_REG_CTRL_HUM     0x72    /* humidity oversampling control */
#define BME680_REG_CTRL_MEAS    0x74   

//BME680 status and temperature data registers/* temp/pressure oversampling + mode 

#define BME680_REG_STATUS       0x1D    /* measurement status register */
#define BME680_STATUS_MEASURING (1 << 5)/* bit 5 = 1 means measurement running */
#define BME680_REG_TEMP_MSB     0x22    /* temperature raw data MSB */
#define BME680_REG_TEMP_LSB     0x23    /* temperature raw data LSB */
#define BME680_REG_TEMP_XLSB    0x24    /* temperature raw data XLSB (bits 3:0) */

 //BME680 calibration registers

 #define BME680_REG_T1_LSB       0xE9    /* T1 calibration LSB */
#define BME680_REG_T2_LSB       0x8A    /* T2 calibration LSB */
#define BME680_REG_T3           0x8C    /* T3 calibration byte */

struct bme680_calib {
    uint16_t T1;      
    int16_t  T2;      
    int8_t   T3;      
    int32_t  t_fine;  
};

/* Read T1, T2, T3 calibration coefficients from the sensor */
int bme680_read_calib(const struct device *i2c_dev, struct bme680_calib *calib);

/* Convert raw 20-bit ADC value to real temperature (returns °C * 100) */
int32_t bme680_compensate_temp(struct bme680_calib *calib, uint32_t adc_temp);

/* Initialize the sensor: check chip ID, reset, read calibration */
int bme680_init(const struct device *i2c_dev, struct bme680_calib *calib);

/* Trigger one forced-mode measurement and return temperature in °C * 100 */
int bme680_read_temp(const struct device *i2c_dev, struct bme680_calib *calib, int32_t *temp_out);

#endif 
