#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/uart.h>
//interrupt pin 
#include <zephyr/drivers/gpio.h>
#include <stddef.h>


#include "sen-ky039hs/sen-ky039hs.h"
#include "max30101/max30101.h"
#include "bme680/bme680.h"

static const struct gpio_dt_spec interrupt_gpio = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), interrupt_gpios);

#if !DT_NODE_EXISTS(DT_PATH(zephyr_user)) || !DT_NODE_HAS_PROP(DT_PATH(zephyr_user), io_channels)
    #error "No suitable devicetree overlay specified"
#endif

struct sensor_data {
    uint32_t heart_rate;
    uint32_t spo2;
    uint32_t temperature;
};

struct sensor_status {
    size_t buffer_index;
    uint8_t i2c_sensor_data_buffer[sizeof(struct sensor_data)];
    struct sensor_data data;
    struct k_spinlock sensor_lock;
    uint8_t sensor_mode;
//gpio 15
    uint8_t gpio_asserted;
    uint8_t selected_channel;
};

#define SENSOR_STACK_SIZE   1024
#define SENSOR_THREAD_PRIO  5
#define I2C_THREAD_PRIO     5

#define DT_SPEC_AND_COMMA_FOR_INPUTS(node_id, prop, idx) \
    COND_CODE_1(DT_PHA_HAS_CELL_AT_IDX(node_id, prop, idx, input), \
        (ADC_DT_SPEC_GET_BY_IDX(node_id, idx),), ())

#define SENSOR_HR_OFFSET offsetof(struct sensor_data, heart_rate)
#define SENSOR_BO_OFFSET offsetof(struct sensor_data, spo2)
#define SENSOR_T_OFFSET offsetof(struct sensor_data, temperature)

#define SENSOR_BUFFER_MAX sizeof(struct sensor_data)

static struct sensor_status sensor_reading;

/*helper function to notify the host that new sensor data is ready by asserting the interrupt pin.
 The host can then read the data over I2C. 
The channel parameter indicates which sensor data is ready (heart rate, spo2, or temperature).
 If selected_channel is set to a specific channel, 
only notify if that channel's data is ready.*/

static void sensor_data_ready_notify(uint8_t channel){
    if(sensor_reading.selected_channel !=0 && sensor_reading.selected_channel != channel){
        return;
    }
    if(!sensor_reading.gpio_asserted){
        gpio_pin_set_dt(&interrupt_gpio, 1);
        sensor_reading.gpio_asserted = 1;
    }

}
int i2c_write_requested_cb(struct i2c_target_config *config)
{
	return 0;
}

int i2c_write_received_cb(struct i2c_target_config *cfg, uint8_t val)
{
//store the config command and apply the value next
    static uint8_t pending_cmd = 0;
    if (pending_cmd != 0) {
        max30101_apply_config(pending_cmd, val);
        pending_cmd = 0;
        return 0;
    }

    switch(val)
    {
        case 0x00:
            sensor_reading.sensor_mode = 0;
            sensor_reading.selected_channel = 0;
            break;
        case 0x01:
            sensor_reading.sensor_mode = SENSOR_HR_OFFSET;
            sensor_reading.selected_channel = 1;
            break;
        case 0x02:
            sensor_reading.sensor_mode = SENSOR_BO_OFFSET;
            sensor_reading.selected_channel = 2;
            break;
        case 0x03:
            sensor_reading.sensor_mode = SENSOR_T_OFFSET;
            sensor_reading.selected_channel = 3;
            break;
        case 0xFF:
            sensor_reading.sensor_mode = 0xFF;
            break;
        case 0xB2:
            pending_cmd = val;
            break;
        case 0xAA:
        // recieved and set the gpio low
            gpio_pin_set_dt(&interrupt_gpio, 0);
            sensor_reading.gpio_asserted = 0;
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

void i2c_thread_fn(void *, void *, void *)
{
    const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));
    int err;
    //gpio initialization
    if(!gpio_is_ready_dt(&interrupt_gpio)){
        printk("GPIO for interrupt not ready\n");
        return;
}
    gpio_pin_configure_dt(&interrupt_gpio, GPIO_OUTPUT_INACTIVE);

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

void heart_rate_thread_fn(void *, void *, void *)
{
    const struct adc_dt_spec adc_channels[] = {
        DT_FOREACH_PROP_ELEM(DT_PATH(zephyr_user), io_channels,
                    DT_SPEC_AND_COMMA_FOR_INPUTS)
    };

    uint32_t beat_ms = 0;
    uint32_t heart_rate_bpm = 0;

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
                heart_rate_bpm = 60000/beat_ms;
                beat_ms = 0;
            }
            else
            {
                if (beat_ms > 2000)
                {
                    if (heart_rate_bpm > 0)
                        heart_rate_bpm = 0;
                }
            }
        }
        
        k_spinlock_key_t key = k_spin_lock(&sensor_reading.sensor_lock);
        sensor_reading.data.heart_rate = heart_rate_bpm;
        k_spin_unlock(&sensor_reading.sensor_lock, key);
        //notify the host that new heart rate data is ready
        sensor_data_ready_notify(1);

        k_sleep(K_MSEC(SAMPLING_DELAY_MS));
        beat_ms += SAMPLING_DELAY_MS;
	}
}

void spo2_thread_fn(void *p1, void *p2, void *p3)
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
                
                    k_spinlock_key_t key = k_spin_lock(&sensor_reading.sensor_lock);
                    sensor_reading.data.spo2 = (uint32_t)spo2;
                k_spin_unlock(&sensor_reading.sensor_lock, key);
//notify the host that new spo2 data is ready
                    sensor_data_ready_notify(2);
                 printk("SpO2: %d %%\n", (int)spo2);
                }
            } else {
                k_spinlock_key_t key = k_spin_lock(&sensor_reading.sensor_lock);
                sensor_reading.data.spo2 = 0;
                k_spin_unlock(&sensor_reading.sensor_lock, key);
//notify the host that new spo2 data is ready (0 indicates no finger detected)
                sensor_data_ready_notify(2);
                printk("No finger detected\n");
            }
        }

        k_msleep(100);
    }
}

void temperature_thread_fn(void *p1, void *p2, void *p3)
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
            k_spinlock_key_t key = k_spin_lock(&sensor_reading.sensor_lock);
            sensor_reading.data.temperature = temp;
            k_spin_unlock(&sensor_reading.sensor_lock, key);

            //notify the host that new temperature data is ready
            sensor_data_ready_notify(3);
            printk("Temperature: %d.%02d C\n", temp / 100, temp % 100);
        }
        k_msleep(3000);
    }
}

K_THREAD_DEFINE(heart_rate_thread, SENSOR_STACK_SIZE, heart_rate_thread_fn, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(spo2_thread, SENSOR_STACK_SIZE, spo2_thread_fn, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(temperature_thread, SENSOR_STACK_SIZE, temperature_thread_fn, NULL, NULL, NULL, SENSOR_THREAD_PRIO, 0, 0);
K_THREAD_DEFINE(i2c_thread, SENSOR_STACK_SIZE, i2c_thread_fn, NULL, NULL, NULL, I2C_THREAD_PRIO, 0, 0);