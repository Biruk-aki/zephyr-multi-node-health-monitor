/*
 * Copyright (c) 2021 Legrand North America, LLC.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * @file test custom_lib library
 *
 * This suite verifies that the methods provided with the custom_lib
 * library works correctly.
 */
#include <zephyr/ztest.h>
#include "test_callbacks.h"

// write_received tests: check sensor_mode is set correctly 

//Base sends 0x00 = wants all sensors 
ZTEST(sensor_callbacks, test_write_received_all)
{
    i2c_write_received_cb(NULL, 0x00);
    zassert_equal(sensor_reading.sensor_mode, 0, "mode should be 0 for all sensors");
}

//Base sends 0x01 = wants heart rate only 
ZTEST(sensor_callbacks, test_write_received_heart_rate)
{
    i2c_write_received_cb(NULL, 0x01);
    zassert_equal(sensor_reading.sensor_mode, SENSOR_HR_OFFSET, "mode should be HR offset");
}

//Base sends 0x02 = wants SpO2 only
ZTEST(sensor_callbacks, test_write_received_spo2)
{
    i2c_write_received_cb(NULL, 0x02);
    zassert_equal(sensor_reading.sensor_mode, SENSOR_BO_OFFSET, "mode should be SpO2 offset");
}

//Base sends 0x03 = wants temperature only
ZTEST(sensor_callbacks, test_write_received_temperature)
{
    i2c_write_received_cb(NULL, 0x03);
    zassert_equal(sensor_reading.sensor_mode, SENSOR_T_OFFSET, "mode should be temperature offset");
}

//Base sends 0xFF = asking what sensors are available
ZTEST(sensor_callbacks, test_write_received_capability)
{
    i2c_write_received_cb(NULL, 0xFF);
    zassert_equal(sensor_reading.sensor_mode, 0xFF, "mode should be 0xFF for capability");
}

// read_requested tests: check correct first byte is returned 

// When mode is 0xFF, sensor node should reply 0x07 (3 sensors available) 
ZTEST(sensor_callbacks, test_read_requested_capability)
{
    uint8_t val = 0;
    sensor_reading.sensor_mode = 0xFF;
    i2c_read_requested_cb(NULL, &val);
    zassert_equal(val, 0x07, "capability byte should be 0x07");
}

// When heart rate is 75, first byte returned should match the data 
ZTEST(sensor_callbacks, test_read_requested_heart_rate)
{
    uint8_t val = 0;
    sensor_reading.sensor_mode = SENSOR_HR_OFFSET;
    sensor_reading.data.heart_rate = 72;
    i2c_read_requested_cb(NULL, &val);
    zassert_equal(val, ((uint8_t *)&sensor_reading.data)[SENSOR_HR_OFFSET], "first byte should match heart rate data");
}

//stop test: check buffer resets after read is done 

// After a read, buffer_index must reset to 0 for the next read to start fresh 
ZTEST(sensor_callbacks, test_stop_resets_buffer)
{
    sensor_reading.buffer_index = 5;
    i2c_stop_cb(NULL);
    zassert_equal(sensor_reading.buffer_index, 0, "buffer_index should reset to 0 after stop");
}

ZTEST_SUITE(sensor_callbacks, NULL, NULL, NULL, NULL, NULL);