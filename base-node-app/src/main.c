#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/i2c.h>
#include <string.h>

#define SENSOR_NODE_DEV_ADDR	0x60
#define SENSOR_NODE_ID_ADDR		0xFF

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

static const struct device *usb_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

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
						atomic_set(&sensor_mode, ch - '0');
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
	int err;
	uint32_t dtr = 0;
	uint8_t dev_id;
	uint8_t sensor_addr;
	uint8_t sensor_raw_data[sizeof(uint32_t) * 3];
	uint32_t sensor_data[3];
	sensor_mode = ATOMIC_INIT(0);

	k_sleep(K_MSEC(500));

	if (!device_is_ready(usb_dev))
	{
		printk("USB device not ready\n");
		return 1;
	}

	if (!device_is_ready(i2c_dev))
	{
		printk("I2C device not ready\n");
		return 1;
	}

	while(!dtr)
	{
		uart_line_ctrl_get(usb_dev, UART_LINE_CTRL_DTR, &dtr);
		k_sleep(K_MSEC(100));
	}

	uart_irq_callback_set(usb_dev, serial_cb);

	err = i2c_reg_read_byte(i2c_dev, SENSOR_NODE_DEV_ADDR, SENSOR_NODE_ID_ADDR, &dev_id);
	if (err < 0)
	{
		printk("Cannot communicate with device (%d)\n", err);
		return 1;
	}

	printk("Device ID: %d\n", dev_id);

	PRINT_MENU;

	uart_irq_rx_enable(usb_dev);

	while(1)
	{
		if (sensor_state == SENSOR_RUNNING)
		{
			sensor_addr = atomic_get(&sensor_mode);
			err = i2c_write_read(i2c_dev, SENSOR_NODE_DEV_ADDR, &sensor_addr, sizeof(sensor_addr), sensor_raw_data, sensor_addr == 0 ? sizeof(sensor_raw_data) : sizeof(uint32_t));
			if (err < 0)
			{
				printk("Cannot retrieve sensor data (%d)\n", err);
				return 1;
			}

			if (atomic_get(&sensor_mode) == 0) {
				for (int i = 0; i < 3; i++) {
					memcpy(&sensor_data[i], &sensor_raw_data[i * sizeof(uint32_t)], sizeof(uint32_t));
				}
			} else {
				memcpy(&sensor_data[0], sensor_raw_data, sizeof(uint32_t));
			}

			switch(atomic_get(&sensor_mode))
			{
				case 0:
					printk("Heart rate: %d BPM. Blood oxygen (SpO2): %d %%. Temperature: %d.%02d C\n",
						sensor_data[0], sensor_data[1],
						sensor_data[2] / 100, sensor_data[2] % 100);
					break;
				case 1:
					printk("Heart rate: %d BPM\n", sensor_data[0]);
					break;
				case 2:
					printk("Blood oxygen (SpO2): %d %%\n", sensor_data[0]);
					break;
				case 3:
					printk("Temperature: %d.%02d C\n",
						sensor_data[0] / 100, sensor_data[0] % 100);
					break;
				default:
					break;
			}

			k_sleep(K_MSEC(1000));
		}
	}

	return 0;
}