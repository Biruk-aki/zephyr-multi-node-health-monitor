#ifndef SENSOR_CALLBACKS_H
#define SENSOR_CALLBACKS_H

#include <zephyr/kernel.h>
#include <zephyr/drivers/i2c.h>
#include <stddef.h>
#include <string.h>

struct sensor_data {
    uint32_t heart_rate;
    uint32_t spo2;
    uint32_t temperature;
};

struct sensor_status {
    size_t buffer_index;
    uint8_t i2c_sensor_data_buffer[sizeof(struct sensor_data)];
    struct sensor_data data;
    struct k_spinlock sensor_lock;
    uint8_t sensor_mode;
};

#define SENSOR_HR_OFFSET offsetof(struct sensor_data, heart_rate)
#define SENSOR_BO_OFFSET offsetof(struct sensor_data, spo2)
#define SENSOR_T_OFFSET  offsetof(struct sensor_data, temperature)
#define SENSOR_BUFFER_MAX sizeof(struct sensor_data)

extern struct sensor_status sensor_reading;

int i2c_write_requested_cb(struct i2c_target_config *config);
int i2c_write_received_cb(struct i2c_target_config *cfg, uint8_t val);
int i2c_read_requested_cb(struct i2c_target_config *cfg, uint8_t *val);
int i2c_read_processed_cb(struct i2c_target_config *cfg, uint8_t *val);
int i2c_stop_cb(struct i2c_target_config *cfg);

#endif