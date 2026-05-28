#ifndef ZEPHYR_INCLUDE_CUSTOM_SENSOR_DRIVER_HMSN07_H_
#define ZEPHYR_INCLUDE_CUSTOM_SENSOR_DRIVER_HMSN07_H_

#include <zephyr/drivers/sensor.h>

enum hmsn07_custom_channels
{
    HMSN07_CHAN_HEART_RATE = SENSOR_CHAN_PRIV_START,
    HMSN07_CHAN_SPO2,
    HMSN07_CHAN_BODY_TEMP,
};
//for the HW sample rate and SW sample count
enum hmsn07_custom_attr{
    HMSN07_ATTR_SW_SAMPLE_COUNT=SENSOR_ATTR_PRIV_START,
    HMSN07_ATTR_ACK,
};

#endif