#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/sensor.h>
#include <string.h>

#include<zephyr/drivers/gpio.h>

#include<app/drivers/sensor/hmsn07.h>

//static const struct gpio_dt_spec data_ready_gpio = GPIO_DT_SPEC_GET(DT_NODELABEL(data_ready_pin), gpios);
static const struct gpio_dt_spec data_ready_gpio = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), gpios);
static struct gpio_callback data_ready_cb;

K_SEM_DEFINE(data_ready_sem, 0, 1);
// ISR for data ready signal from sensor
void data_ready_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_sem_give(&data_ready_sem);
}

#define PRINT_MENU printk("Health Monitor Base Node\r\n"	\
				"===========================\r\n"			\
				"0. All sensors\r\n"						\
				"1. Heart rate sensor\r\n"					\
				"2. Blood oxygen (SpO2) sensor\r\n"			\
				"3. Temperature sensor\r\n")

typedef enum {
	SENSOR_IDLE,
	SENSOR_RUNNING,
} sensor_state_t;

static atomic_t sensor_mode;
static volatile sensor_state_t sensor_state = SENSOR_IDLE;

void serial_cb(const struct device *dev, void *data)
{
	uint8_t ch;

	if (!uart_irq_update(dev))
	{
		return;
	}

	if (uart_irq_rx_ready(dev))
	{
		while(uart_fifo_read(dev, &ch, 1) > 0)
		{
			if (sensor_state == SENSOR_RUNNING)
			{
				if (ch == 'q')
				{
					atomic_set(&sensor_mode, 0);
					sensor_state = SENSOR_IDLE;

					PRINT_MENU;
				}
			}
			else if (sensor_state == SENSOR_IDLE)
			{
				switch(ch)
				{
					case '0':
					case '1':
					case '2':
					case '3':
						atomic_set(&sensor_mode, ch - '0' + SENSOR_CHAN_ALL);
						sensor_state = SENSOR_RUNNING;
						printk("Retrieving mode %ld\n", atomic_get(&sensor_mode));
						printk("Press 'q' to stop\n");
						break;
					default:
						break;
				}
			}
		}
	}
}

int main(void)
{
	const struct device *usb_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
	const struct device *sensor_dev = DEVICE_DT_GET_ANY(zephyr_hmsn07);
	struct sensor_value val[3];
	uint32_t dtr = 0;
	uint8_t sensor_chan;
	int err;

	sensor_mode = ATOMIC_INIT(0);

	k_sleep(K_MSEC(500));

	if (!device_is_ready(usb_dev))
	{
		printk("USB device not ready\n");
		return 1;
	}

	while(!dtr)
	{
		uart_line_ctrl_get(usb_dev, UART_LINE_CTRL_DTR, &dtr);
		k_sleep(K_MSEC(100));
	}

	if (sensor_dev == NULL) {
        printk("sensor: device not found\n");
        return -1;
    }

    if (!device_is_ready(sensor_dev)) {
        printk("sensor %s: device not ready\n", sensor_dev->name);
        return -1;
    }
	
	printk("Connected to sensor device: %s\n", sensor_dev->name);

	if(!gpio_is_ready_dt(&data_ready_gpio))
	{
		printk("GPIO not ready\n");
		return -1;
	}
	//configure data ready pin and interrupt
	gpio_pin_configure_dt(&data_ready_gpio, GPIO_INPUT);//configure the pin as inpute (listen)
	gpio_pin_interrupt_configure_dt(&data_ready_gpio, GPIO_INT_EDGE_RISING);//fire the interrupt only when its rising (not when its low or not when its high)
	gpio_init_callback(&data_ready_cb, data_ready_isr, BIT(data_ready_gpio.pin));// this links the callback function we declared and the ISR and the pin number
	gpio_add_callback(data_ready_gpio.port, &data_ready_cb); //add the callback to the GPIO device so it can be called when the interrupt is triggered

//configure sensor attributes before requesting data
	struct sensor_value attr_val;

	attr_val.val1=30; // sample count for software averaging
	sensor_attr_set(sensor_dev,SENSOR_CHAN_ALL,(enum sensor_attribute)HMSN07_ATTR_SW_SAMPLE_COUNT,&attr_val);

	uart_irq_callback_set(usb_dev, serial_cb);

	PRINT_MENU;

	uart_irq_rx_enable(usb_dev);

	while(1)
	{
		k_sem_take(&data_ready_sem, K_FOREVER);
		

		if (sensor_state == SENSOR_RUNNING)
		{
			sensor_chan = atomic_get(&sensor_mode);

			err = sensor_sample_fetch_chan(sensor_dev, sensor_chan);
			if (err < 0)
			{
				printk("Cannot retrieve sensor data (%d)\n", err);
				
			}
			else
			{
				for (size_t i = 0; i < (sensor_chan == SENSOR_CHAN_ALL ? 3 : 1); i++)
					{
				err = sensor_channel_get(sensor_dev, sensor_chan + i + (sensor_mode == SENSOR_CHAN_ALL ? 1 : 0), &val[i]);
				if (err < 0)
				{
					printk("Cannot retrieve sensor data channel %d (%d)\n", sensor_chan + i + (sensor_mode == SENSOR_CHAN_ALL ? 1 : 0), err);
				}
			}

			switch(sensor_chan)
			{
				case SENSOR_CHAN_ALL:
					printk("Heart rate: %d BPM. Blood oxygen (SpO2): %d %%. Temperature: %d.%02d C\n",
						val[0].val1, val[1].val1,
						val[2].val1, val[2].val2);
					break;
				case HMSN07_CHAN_HEART_RATE:
					printk("Heart rate: %d BPM\n", val[0].val1);
					break;
				case HMSN07_CHAN_SPO2:
					printk("Blood oxygen (SpO2): %d %%\n", val[0].val1);
					break;
				case HMSN07_CHAN_BODY_TEMP:
					printk("Temperature: %d.%02d C\n",
						val[0].val1, val[0].val2);
					break;
				default:
					break;
			}
		}

					}
					
	struct sensor_value ack_val;
			ack_val.val1=0xAA;
			sensor_attr_set(sensor_dev, SENSOR_CHAN_ALL, (enum sensor_attribute)HMSN07_ATTR_ACK, &ack_val);
}

	return 0;
}