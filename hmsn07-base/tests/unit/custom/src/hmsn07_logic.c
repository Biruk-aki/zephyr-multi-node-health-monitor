#include "hmsn07_logic.h"
#include <errno.h>

int hmsn07_channel_get(struct hmsn07_data *data,
                       enum sensor_channel chan,
                       struct sensor_value *val)
{
    switch ((enum hmsn07_custom_channels)chan)
    {
        case HMSN07_CHAN_HEART_RATE:
            val->val1 = data->heart_rate;
            break;
        case HMSN07_CHAN_SPO2:
            val->val1 = data->spo2;
            break;
        case HMSN07_CHAN_BODY_TEMP:
            val->val1 = data->temperature / 100;
            val->val2 = data->temperature % 100;
            break;
        default:
            return -ENOTSUP;
    }
    return 0;
}