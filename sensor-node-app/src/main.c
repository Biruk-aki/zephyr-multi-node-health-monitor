#include <zephyr/kernel.h>

#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include "bme680.h"

#include <stddef.h>

// BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_console), zephyr_cdc_acm_uart),
// 	     "Console device is not ACM CDC UART device");

#if !DT_NODE_EXISTS(DT_PATH(zephyr_user)) || !DT_NODE_HAS_PROP(DT_PATH(zephyr_user), io_channels)
    #error "No suitable devicetree overlay specified"
#endif

#define DT_SPEC_AND_COMMA_FOR_INPUTS(node_id, prop, idx) \
    COND_CODE_1(DT_PHA_HAS_CELL_AT_IDX(node_id, prop, idx, input), \
        (ADC_DT_SPEC_GET_BY_IDX(node_id, idx),), ())

#define SAMPLING_DELAY_MS 60

static const struct adc_dt_spec adc_channels[] = {
	DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), io_channels,
			     DT_SPEC_AND_COMMA_FOR_INPUTS)
};

struct sensor_reading {
    // struct k_mutex sensor_mtx;
    atomic_t heart_rate;
    atomic_t blood_oxygen;
    atomic_t temperature;
};

#define SENSOR_HR_OFFSET offsetof(struct sensor_reading, heart_rate)
#define SENSOR_BO_OFFSET offsetof(struct sensor_reading, blood_oxygen)
#define SENSOR_T_OFFSET offsetof(struct sensor_reading, temperature)

#define SENS_BUFFER_SIZE(sensor) sizeof(uint32_t)

static struct sensor_reading sens_reading = {
    .heart_rate = ATOMIC_INIT(0),
    .blood_oxygen = ATOMIC_INIT(0),
    .temperature = ATOMIC_INIT(0)
};
static uint8_t sensor_mode;
static atomic_t buffer_index;
/* BME680 calibration data */
static struct bme680_calib bme680_calib_data;

static uint8_t i2c_sensor_data_buff[sizeof(struct sensor_reading)];

bool heartbeatDetected(uint32_t raw_val)
{
    static uint32_t max_val;
    static bool is_peak = false;
    bool result = false;

    // Here, the current voltage value at the phototransistor is read and temporarily stored in the rawValue variable.
    raw_val *= (1000 / SAMPLING_DELAY_MS);

    // Should the current value deviate too much from the last maximum value (e.g., because the finger was repositioned or removed), the MaxValue will be reset to establish a new baseline.
    if (raw_val * 4L < max_val)
        max_val = raw_val * 0.8;

    if (raw_val > max_val - (1000 / SAMPLING_DELAY_MS))
    {
        // This is where the actual peak is detected. If a new RawValue is greater than the last maximum value, it is recognized as the peak of the recorded data.
        if (raw_val > max_val)
            max_val = raw_val;
        
        // Only one heartbeat should be assigned to the detected peak.
        if (!is_peak)
            result = true;
        is_peak = true;
    }
    else if (raw_val < max_val - (3000 / SAMPLING_DELAY_MS))
    {
        is_peak = false;

        // The maximum value is slightly reduced with each iteration. This is because otherwise, not only would the value remain constant or decrease with each tap, but also if the finger moved even slightly, the signal would become weaker overall.
        max_val -= (1000 / SAMPLING_DELAY_MS);
    }
    return result;
}

void heart_rate_routine(void *, void *, void *)
{
    uint32_t beat_ms = 0;

    int err;
    uint16_t buf;
    struct adc_sequence sequence = {
        .buffer = &buf,
        .buffer_size = sizeof(buf),
    };

    // k_sleep(K_MSEC(200));

    // const struct device *const dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	// uint32_t dtr = 0;

	// /* Poll if the DTR flag was set */
	// while (!dtr) {
	// 	uart_line_ctrl_get(dev, UART_LINE_CTRL_DTR, &dtr);
	// 	/* Give CPU resources to low priority threads. */
	// 	k_sleep(K_MSEC(100));
	// }

    for (size_t i = 0; i < ARRAY_SIZE(adc_channels); ++i)
    {
        if (!adc_is_ready_dt(&adc_channels[i]))
        {
            printk("ADC controller device %s not ready\n", adc_channels[i].dev->name);
            return;
        }

        err = adc_channel_setup_dt(&adc_channels[i]);
        if (err < 0)
        {
            printk("Could not setup channel #%d (%d)\n", i, err);
            return;
        }

        adc_sequence_init_dt(&adc_channels[i], &sequence);
    }

	while (1) {
		for (size_t i = 0; i < ARRAY_SIZE(adc_channels); ++i)
        {
            int32_t val, heartRateBpm;

            err = adc_read_dt(&adc_channels[i], &sequence);
            if (err < 0)
            {
                printk("Could not read (%d)\n", err);
				continue;
            }

            /*
			 * If using differential mode, the 16 bit value
			 * in the ADC sample buffer should be a signed 2's
			 * complement value.
			 */
            if (adc_channels[i].channel_cfg.differential) {
				val = (int32_t)((int16_t)buf);
			} else {
				val = (int32_t)buf;
			}
  
			if (heartbeatDetected(val))
            {
                heartRateBpm = 60000/beat_ms;

                printk("Heart rate: %d BPM\n", heartRateBpm);
                atomic_set(&sens_reading.heart_rate, heartRateBpm);
                beat_ms = 0;
            }
        }

        k_sleep(K_MSEC(60));
        beat_ms += SAMPLING_DELAY_MS;
	}
}
int sensor_node_i2c_write_requested_cb(struct i2c_target_config *config)
{
    return 0;
}

int sensor_node_i2c_write_received_cb(struct i2c_target_config *cfg, uint8_t val)
{
    switch(val)
    {
        case 0x01:
            sensor_mode = SENSOR_HR_OFFSET;
            break;
        case 0x02:
            sensor_mode = SENSOR_BO_OFFSET;
            break;
        case 0x03:
            sensor_mode = SENSOR_T_OFFSET;
            break;
        case 0xFF:
            sensor_mode = 0xFF;
            break;
        default:
            sensor_mode = 0;
            break;
    }

    return 0;
}

int sensor_node_i2c_read_requested_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    if (sensor_mode == 0xFF)
    {
        *val = 0x07;
        return 0;
    }

    buffer_index = ATOMIC_INIT(0);
    
    atomic_val_t data = atomic_get(&sens_reading.heart_rate);

    memcpy(&i2c_sensor_data_buff[sensor_mode], &data, sizeof(atomic_val_t));

    *val = i2c_sensor_data_buff[sensor_mode];
    // printk("%ld: val: %d\n", sensor_mode + atomic_get(&buffer_index), *val);

    return 0;
}

int sensor_node_i2c_read_processed_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    int idx = (int)atomic_inc(&buffer_index) + 1;
    if (idx >= SENS_BUFFER_SIZE(sensor_mode)) {
        *val = 0xFF;
    } else {
        uint8_t *data = (uint8_t *)&sens_reading;
        *val = data[sensor_mode + idx];
    }
    else
    {
        *val = i2c_sensor_data_buff[sensor_mode + atomic_get(&buffer_index)];
    }
    // printk("%ld: val: %d\n", sensor_mode + atomic_get(&buffer_index), *val);
    return 0;
}

int sensor_node_i2c_stop_cb(struct i2c_target_config *cfg)
{
    atomic_set(&buffer_index, 0);

    return 0;
}

static struct i2c_target_callbacks sensor_node_i2c_callbacks = {
    .write_requested = sensor_node_i2c_write_requested_cb,
    .write_received = sensor_node_i2c_write_received_cb,
    .read_requested = sensor_node_i2c_read_requested_cb,
    .read_processed = sensor_node_i2c_read_processed_cb,
    .stop = sensor_node_i2c_stop_cb,
};

void i2c_routine(void *, void *, void *)
{
    int err;
    //changed to i2c1 to avoid conflict with BME680 sensor on i2c0
    const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));
    static struct i2c_target_config i2c_cfg = {
        .address = 0x60,
        .callbacks = &sensor_node_i2c_callbacks,
    };

    if (!device_is_ready(i2c_dev)) {
        printk("i2c1 not ready\n");
        return;
    }

    err = i2c_target_register(i2c_dev, &i2c_cfg);
    if (err < 0)
    {
        printk("Failed to register target (%d)\n", err);
        return;
    }

    printk("I2C target registered at 0x60\n");

    while(1) k_sleep(K_FOREVER);
}

/* BME680 temperature sensor thread */
void bme680_thread_fn(void *p1, void *p2, void *p3)
{
    const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

    /* sensor runs without USB connection */
    k_msleep(2000);

    k_mutex_init(&sens_reading.sensor_mtx);

    if (!device_is_ready(i2c_dev)) {
        printk("BME680: i2c0 not ready\n");
        return;
    }

    if (bme680_init(i2c_dev, &bme680_calib_data) != 0) {
        printk("BME680: init failed\n");
        return;
    }

    while (1) {
        int32_t temp;
        if (bme680_read_temp(i2c_dev, &bme680_calib_data, &temp) == 0) {
            k_mutex_lock(&sens_reading.sensor_mtx, K_FOREVER);
            sens_reading.temperature = (uint32_t)temp;
            k_mutex_unlock(&sens_reading.sensor_mtx);
            printk("Temperature: %d.%02d C\n", temp / 100, temp % 100);
        }
        k_msleep(3000);
    }
}


#define HR_STACK_SIZE 500
#define SENSOR_THREAD_PRIO 5
#define COMM_THREAD_PRIO 5


/*  BME680 thread definition */
K_THREAD_DEFINE(bme680_thread, 1024, bme680_thread_fn, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(heart_rate_thread, HR_STACK_SIZE, heart_rate_routine, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(i2c_thread, HR_STACK_SIZE, i2c_routine, NULL, NULL, NULL, COMM_THREAD_PRIO, 0, 0);
