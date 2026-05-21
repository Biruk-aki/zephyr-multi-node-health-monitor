#ifndef HMSN07_LOGIC_H
#define HMSN07_LOGIC_H

#include <stdint.h>
#include <zephyr/drivers/sensor.h>
#include <app/drivers/sensor/hmsn07.h>

struct hmsn07_data {
    uint32_t heart_rate;
    uint32_t spo2;
    uint32_t temperature;
};

int hmsn07_channel_get(struct hmsn07_data *data,
                       enum sensor_channel chan,
                       struct sensor_value *val);

#endif