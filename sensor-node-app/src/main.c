#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/uart.h>
#include <stddef.h>

#include "bme680.h"
#include "./max30101/max30101.h"
#include <string.h>

// PRE-PROCESSING SECTION

#if !DT_NODE_EXISTS(DT_PATH(zephyr_user)) || !DT_NODE_HAS_PROP(DT_PATH(zephyr_user), io_channels)
    #error "No suitable devicetree overlay specified"
#endif

struct sensor_reading {
    uint32_t heart_rate;
    uint32_t blood_oxygen;
    uint32_t temperature;
};

#define SENSOR_STACK_SIZE   1024
#define SENSOR_THREAD_PRIO  5
#define I2C_THREAD_PRIO     5

#define DT_SPEC_AND_COMMA_FOR_INPUTS(node_id, prop, idx) \
    COND_CODE_1(DT_PHA_HAS_CELL_AT_IDX(node_id, prop, idx, input), \
        (ADC_DT_SPEC_GET_BY_IDX(node_id, idx),), ())

#define SAMPLING_DELAY_MS 60

#define SENSOR_HR_OFFSET offsetof(struct sensor_reading, heart_rate)
#define SENSOR_BO_OFFSET offsetof(struct sensor_reading, blood_oxygen)
#define SENSOR_T_OFFSET offsetof(struct sensor_reading, temperature)

#define SENSOR_BUFFER_MAX sizeof(struct sensor_reading)

// GLOBAL VARIABLES SECTION

static struct sensor_reading sensor_data;

static uint8_t sensor_mode;
static size_t buffer_index;

static uint8_t i2c_sensor_data_buff[sizeof(struct sensor_reading)];

static struct k_spinlock sensor_lock;

// I2C CALLBACK FUNCTIONS SECTION

int i2c_write_requested_cb(struct i2c_target_config *config)
{
	return 0;
}

int i2c_write_received_cb(struct i2c_target_config *cfg, uint8_t val)
{
    switch(val)
    {
        case 0x00:
            sensor_mode = 0;
            break;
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
            break;
    }

    return 0;
}

int i2c_read_requested_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    if (sensor_mode == 0xFF)
    {
        *val = 0x07;
    }
    else
    {
        buffer_index = sensor_mode;
    
        k_spinlock_key_t key = k_spin_lock(&sensor_lock);
        memcpy(&i2c_sensor_data_buff[buffer_index], ((uint8_t *)&sensor_data) + buffer_index, buffer_index == 0 ? sizeof(struct sensor_reading) : sizeof(uint32_t));
        k_spin_unlock(&sensor_lock, key);

        *val = i2c_sensor_data_buff[buffer_index];
    }

    return 0;
}

int i2c_read_processed_cb(struct i2c_target_config *cfg, uint8_t *val)
{
    buffer_index++;

    if (buffer_index >= SENSOR_BUFFER_MAX)
    {
        *val = 0xFF;
    }
    else
    {
        *val = i2c_sensor_data_buff[buffer_index];
    }

    return 0;
}

int i2c_stop_cb(struct i2c_target_config *cfg)
{
    buffer_index = 0;

    return 0;
}

// HEART RATE FUNCTIONS SECTION

bool heart_beat_detected(uint32_t raw_val)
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

// BLOOD OXYGEN FUNCTIONS SECTION

/* code here */

// TEMPERATURE FUNCTIONS SECTION

void temperature_routine(void *p1, void *p2, void *p3)
{
    const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));

    struct bme680_calib bme680_calib_data;

    k_msleep(2000);

    if (!device_is_ready(i2c_dev)) {
        printk("BME680: i2c1 not ready\n");
        return;
    }

    if (bme680_init(i2c_dev, &bme680_calib_data) != 0) {
        printk("BME680: init failed\n");
        return;
    }

    while (1) {
        int32_t temp;
        if (bme680_read_temp(i2c_dev, &bme680_calib_data, &temp) == 0) {
            k_spinlock_key_t key = k_spin_lock(&sensor_lock);
            sensor_data.temperature = temp;
            k_spin_unlock(&sensor_lock, key);
            printk("Temperature: %d.%02d C\n", temp / 100, temp % 100);
        }
        k_msleep(3000);
    }
}

// ROUTINES SECTION

void heart_rate_routine(void *, void *, void *)
{
    const struct adc_dt_spec adc_channels[] = {
        DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), io_channels,
                    DT_SPEC_AND_COMMA_FOR_INPUTS)
    };

    uint32_t beat_ms = 0;

    int err;
    uint16_t buf;
    struct adc_sequence sequence = {
        .buffer = &buf,
        .buffer_size = sizeof(buf),
    };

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
            int32_t val;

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
  
			if (heart_beat_detected(val))
            {
                // heartRateBpm = 60000/beat_ms;

                // printk("Heart rate: %d BPM\n", heartRateBpm);
                k_spinlock_key_t key = k_spin_lock(&sensor_lock);
                sensor_data.heart_rate = 60000/beat_ms;
                k_spin_unlock(&sensor_lock, key);
                beat_ms = 0;
            }
        }

        k_sleep(K_MSEC(60));
        beat_ms += SAMPLING_DELAY_MS;
	}
}

void i2c_routine(void *, void *, void *)
{
    int err;
    const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

    struct i2c_target_callbacks sensor_node_i2c_callbacks = {
        .write_requested = i2c_write_requested_cb,
        .write_received = i2c_write_received_cb,
        .read_requested = i2c_read_requested_cb,
        .read_processed = i2c_read_processed_cb,
        .stop = i2c_stop_cb,
    };
    
    struct i2c_target_config i2c_cfg = {
        .address = 0x60,
        .callbacks = &sensor_node_i2c_callbacks,
    };

    err = i2c_target_register(i2c_dev, &i2c_cfg);
    if (err < 0)
    {
        printk("Failed to register target (%d)\n", err);
        return;
    }

    while(1) k_sleep(K_FOREVER);
}


void max30101_thread_fn(void *p1, void *p2, void *p3)
{
    if (max30101_init() != 0) {
        printk("MAX30101: init failed\n");
        return;
    }

    k_msleep(500);

    while (1) {
        uint32_t red = 0, ir = 0;

        if (max30101_read(&red, &ir) == 0) {
            if (ir > 80000U) {
                float spo2 = 0.0f;
                if (max30101_get_spo2(&spo2) == 0) {
                
                    k_spinlock_key_t key = k_spin_lock(&sensor_lock);
                    sensor_data.blood_oxygen = (uint32_t)spo2;
                k_spin_unlock(&sensor_lock, key);
                 printk("SpO2: %d %%\n", (int)spo2);
                }
            } else {
                k_spinlock_key_t key = k_spin_lock(&sensor_lock);
                sensor_data.blood_oxygen = 0;
                k_spin_unlock(&sensor_lock, key);
                printk("No finger detected\n");
            }
        }

        k_msleep(100);
    }
}


// THREAD INITIALIZATIONS SECTION

K_THREAD_DEFINE(heart_rate_thread, SENSOR_STACK_SIZE, heart_rate_routine, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(temperature_thread, SENSOR_STACK_SIZE, temperature_routine, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(i2c_thread, SENSOR_STACK_SIZE, i2c_routine, NULL, NULL, NULL, I2C_THREAD_PRIO, 0, 0);


K_THREAD_DEFINE(max30101_thread, SENSOR_STACK_SIZE, max30101_thread_fn, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);