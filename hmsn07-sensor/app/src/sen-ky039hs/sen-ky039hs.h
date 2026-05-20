#ifndef HMSN07_HR_H
#define HMSN07_HR_H

#include <zephyr/kernel.h>

#define SAMPLING_DELAY_MS 60

bool heart_beat_detected(uint32_t raw_val);

#endif