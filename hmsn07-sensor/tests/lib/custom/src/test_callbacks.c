#include "test_callbacks.h"

struct sensor_status sensor_reading;
int i2c_write_requested_cb(struct i2c_target_config *config)
{
	return 0;
}

int i2c_write_received_cb(struct i2c_target_config *cfg, uint8_t val)
{
    switch(val)
    {
        case 0x00:
            sensor_reading.sensor_mode = 0;
            break;
        case 0x01:
            sensor_reading.sensor_mode = SENSOR_HR_OFFSET;
            break;
        case 0x02:
            sensor_reading.sensor_mode = SENSOR_BO_OFFSET;
            break;
        case 0x03:
            sensor_reading.sensor_mode = SENSOR_T_OFFSET;
            break;
        case 0xFF:
            sensor_reading.sensor_mode = 0xFF;
            break;
        default:
            break;
    }

    return 0;
}

int i2c_read_requested_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    if (sensor_reading.sensor_mode == 0xFF)
    {
        *val = 0x07;
    }
    else
    {
        sensor_reading.buffer_index = sensor_reading.sensor_mode;
    
        k_spinlock_key_t key = k_spin_lock(&sensor_reading.sensor_lock);
        memcpy(&sensor_reading.i2c_sensor_data_buffer[sensor_reading.buffer_index], ((uint8_t *)&sensor_reading.data) + sensor_reading.buffer_index, sensor_reading.buffer_index == 0 ? sizeof(struct sensor_data) : sizeof(uint32_t));
        k_spin_unlock(&sensor_reading.sensor_lock, key);

        *val = sensor_reading.i2c_sensor_data_buffer[sensor_reading.buffer_index];
    }

    return 0;
}

int i2c_read_processed_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    uint8_t buffer_size_max = sensor_reading.sensor_mode == 0 ? sizeof(struct sensor_data) : sensor_reading.sensor_mode + sizeof(uint32_t);
    sensor_reading.buffer_index++;

    if (sensor_reading.buffer_index >= buffer_size_max)
    {
        *val = 0xFF;
    }
    else
    {
        *val = sensor_reading.i2c_sensor_data_buffer[sensor_reading.buffer_index];
    }

    return 0;
}


int i2c_stop_cb(struct i2c_target_config *cfg)
{
    sensor_reading.buffer_index = 0;

    return 0;
}