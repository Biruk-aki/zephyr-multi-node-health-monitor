#include <zephyr/ztest.h>
#include "hmsn07_logic.h"

/* Test heart rate channel returns correct value */
ZTEST(hmsn07_driver, test_channel_get_heart_rate)
{
    struct hmsn07_data data = {
        .heart_rate = 75,
        .spo2 = 0,
        .temperature = 0
    };
    struct sensor_value val;

    zassert_ok(hmsn07_channel_get(&data, HMSN07_CHAN_HEART_RATE, &val),
               "channel_get failed for heart rate");
    zassert_equal(val.val1, 75, "Heart rate should be 75");
}

/* Test SpO2 channel returns correct value */
ZTEST(hmsn07_driver, test_channel_get_spo2)
{
    struct hmsn07_data data = {
        .heart_rate = 0,
        .spo2 = 98,
        .temperature = 0
    };
    struct sensor_value val;

    zassert_ok(hmsn07_channel_get(&data, HMSN07_CHAN_SPO2, &val),
               "channel_get failed for SpO2");
    zassert_equal(val.val1, 98, "SpO2 should be 98");
}

/* Test temperature splits correctly into val1 and val2 */
ZTEST(hmsn07_driver, test_channel_get_temperature)
{
    struct hmsn07_data data = {
        .heart_rate = 0,
        .spo2 = 0,
        .temperature = 3650
    };
    struct sensor_value val;

    zassert_ok(hmsn07_channel_get(&data, HMSN07_CHAN_BODY_TEMP, &val),
               "channel_get failed for temperature");
    zassert_equal(val.val1, 36, "Temperature integer part should be 36");
    zassert_equal(val.val2, 50, "Temperature decimal part should be 50");
}

/* Test invalid channel returns -ENOTSUP */
ZTEST(hmsn07_driver, test_channel_get_invalid)
{
    struct hmsn07_data data = {0};
    struct sensor_value val;

    zassert_equal(hmsn07_channel_get(&data, SENSOR_CHAN_ACCEL_X, &val),
                  -ENOTSUP, "Invalid channel should return -ENOTSUP");
}

ZTEST_SUITE(hmsn07_driver, NULL, NULL, NULL, NULL, NULL);