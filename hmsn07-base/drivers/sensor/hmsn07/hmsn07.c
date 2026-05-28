#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/sensor.h>

#include <app/drivers/sensor/hmsn07.h>

#define DT_DRV_COMPAT zephyr_hmsn07

typedef int (*hmsn07_bus_check_fn)(const struct i2c_dt_spec *dev);
typedef int (*hmsn07_reg_read_fn)(const struct device *dev, uint8_t *buf, uint32_t size);
typedef int (*hmsn07_reg_write_fn)(const struct device *dev, uint8_t *buf, uint32_t val);

struct hmsn07_data
{
    uint32_t heart_rate;
    uint32_t spo2;
    uint32_t temperature;
};

struct hmsn07_bus_io
{
	hmsn07_bus_check_fn check;
	hmsn07_reg_read_fn read;
	hmsn07_reg_write_fn write;
};

struct hmsn07_config
{
    struct i2c_dt_spec bus_i2c;
    const struct hmsn07_bus_io *bus_io;
};

static int hmsn07_bus_check_i2c(const struct i2c_dt_spec *dev)
{
    return device_is_ready(dev->bus) ? 0 : -ENODEV;
}

static int hmsn07_reg_read_i2c(const struct device *dev, uint8_t *buf, uint32_t size)
{
    const struct hmsn07_config *config = dev->config;

    return i2c_read_dt(&config->bus_i2c, buf, size);
}

static int hmsn07_reg_write_i2c(const struct device *dev, uint8_t *buf, uint32_t size)
{
    const struct hmsn07_config *config = dev->config;

    return i2c_write_dt(&config->bus_i2c, buf, size);
}

const struct hmsn07_bus_io bus_io_i2c =
{
    .check = hmsn07_bus_check_i2c,
    .read = hmsn07_reg_read_i2c,
    .write = hmsn07_reg_write_i2c,
};

static int hmsn07_init(const struct device *dev)
{
    const struct hmsn07_config *config = dev->config;
    int err;

    err = config->bus_io->check(&config->bus_i2c);
    if (err < 0)
    {
        return err;
    }

    return 0;
}

static int hmsn07_sample_fetch(const struct device *dev, enum sensor_channel chan)
{
    const struct hmsn07_data *data = dev->data;
    const struct hmsn07_config *config = dev->config;
    uint8_t sensor_mode;
    int rc;

    if (chan != SENSOR_CHAN_ALL && (enum hmsn07_custom_channels)chan != HMSN07_CHAN_HEART_RATE && (enum hmsn07_custom_channels)chan != HMSN07_CHAN_SPO2 && (enum hmsn07_custom_channels)chan != HMSN07_CHAN_BODY_TEMP)
        return -ENOTSUP;
    
    sensor_mode = chan - SENSOR_CHAN_ALL;
    
    rc = config->bus_io->write(dev, &sensor_mode, sizeof(sensor_mode));
    if (rc < 0)
    {
        return rc;
    }

    if (sensor_mode == 0)
    {
        rc = config->bus_io->read(dev, (uint8_t*)data, sizeof(struct hmsn07_data));
    }
    else
    {
        rc = config->bus_io->read(dev, (uint8_t*)((uint32_t*)data + sensor_mode - 1), sizeof(uint32_t));
    }

    if (rc < 0)
    {
        return rc;
    }
    
    return 0;
}

static int hmsn07_channel_get(const struct device *dev, enum sensor_channel chan, struct sensor_value *val)
{
    struct hmsn07_data *data = dev->data;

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
// 2 bytes sent over i2c command and value
static int hmsn07_attr_set( const struct device *dev, enum sensor_channel chan, enum sensor_attribute attr, const struct sensor_value *val)
{
    const struct hmsn07_config *config = dev->config;
    uint8_t buf[2];
    if(attr == (enum sensor_attribute)HMSN07_ATTR_SW_SAMPLE_COUNT)
    {
        buf[0]= 0xB2;
    }
    else if(attr == (enum sensor_attribute)HMSN07_ATTR_ACK)
    {
        buf[0]= 0xAA;
        return config->bus_io->write(dev, buf, 1);
    }
    else
    {
        return -ENOTSUP;
    }

    buf[1]=(uint8_t)val->val1;
    return config->bus_io->write(dev, buf, sizeof(buf));
}

static DEVICE_API(sensor, hmsn07_api_fns) = 
{
	.sample_fetch = hmsn07_sample_fetch,
	.channel_get = hmsn07_channel_get,
	.attr_set = hmsn07_attr_set,
};

#define HMSN07_DEFINE(inst)                                     \
    static struct hmsn07_data hmsn07_data_##inst;               \
    static const struct hmsn07_config hmsn07_config_##inst =    \
        {                                                       \
            .bus_i2c = I2C_DT_SPEC_INST_GET(inst),              \
            .bus_io = &bus_io_i2c,                              \
        };                                                      \
    SENSOR_DEVICE_DT_INST_DEFINE(inst,                          \
        hmsn07_init,                                            \
        NULL,                                                   \
        &hmsn07_data_##inst,                                    \
        &hmsn07_config_##inst,                                  \
        POST_KERNEL,                                            \
        CONFIG_SENSOR_INIT_PRIORITY,                            \
        &hmsn07_api_fns);

DT_INST_FOREACH_STATUS_OKAY(HMSN07_DEFINE)