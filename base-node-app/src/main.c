#include <zephyr/kernel.h>
#include <zephyr/drivers/uart.h> // fro terminal output
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>
#include <stdint.h>  //for uint32_t

 //sensor command definitions 
#define SENSOR_NODE_ADDR  0x60
#define CMD_HEART_RATE    0x01
#define CMD_BLOOD_OXYGEN  0x02
#define CMD_TEMPERATURE   0x03

#define SENSOR_NODE_DEV_ADDR	0x60
#define SENSOR_NODE_ID_ADDR		0xFF

static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

int main(void)
{
	int err;
	uint8_t dev_id;
	uint8_t hr_addr = 0x01;
	uint32_t sensor_data;

	/*added uart device and DTR wait so output is visible on terminal */
    const struct device *uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    uint32_t dtr = 0;
    uint8_t c = 0;

	while (!dtr) {
        uart_line_ctrl_get(uart_dev, UART_LINE_CTRL_DTR, &dtr);
        k_sleep(K_MSEC(100));
    }

	uart_irq_rx_enable(uart_dev);
	k_sleep(K_MSEC(500));

	if (!device_is_ready(i2c_dev))
	{
		printk("Device not ready\n");
		return 1;
	}

	err = i2c_reg_read_byte(i2c_dev, SENSOR_NODE_DEV_ADDR, SENSOR_NODE_ID_ADDR, &dev_id);
	if (err < 0)
	{
		printk("Cannot communicate with device (%d)\n", err);
		return 1;
	}

	printk("Device ID: %d\n", dev_id);

	while(1)
	{
		err = i2c_write_read(i2c_dev, SENSOR_NODE_DEV_ADDR, &hr_addr, sizeof(uint8_t), &sensor_data, sizeof(sensor_data));
		if (err < 0)
		{
			printk("Cannot retrieve heart rate data (%d)\n", err);
			return 1;
		}

		printk("Heart rate: %d BPM\n", sensor_data);

		/*  read temperature from BME680 via sensor node */
        uint8_t temp_cmd = CMD_TEMPERATURE;
        uint32_t temp_data = 0;
        err = i2c_write_read(i2c_dev, SENSOR_NODE_DEV_ADDR, &temp_cmd, sizeof(uint8_t), &temp_data, sizeof(temp_data));
        if (err < 0)
        {
            printk("Cannot retrieve temperature data (%d)\n", err);
        }
        else
        {
            printk("Temperature: %d.%02d C\n", temp_data / 100, temp_data % 100);
        }

        k_sleep(K_MSEC(1000));
    }

    return 0;
}


	/*
	//sensor menu 
	printk("\n=== Health Monitor Base Node ===\n");

    while (1) {
        printk("\nSelect sensor:\n");
        printk("  1 = Heart Rate\n");
        printk("  2 = SpO2\n");
        printk("  3 = Temperature\n");
        printk("Enter choice: ");

        while (uart_poll_in(uart_dev, &c) != 0) {
            k_sleep(K_MSEC(10));
        }

        uint8_t flush;
        while (uart_poll_in(uart_dev, &flush) == 0) {}
        printk("%c\n", c);

        uint8_t cmd;
        switch (c) {
            case '1': cmd = CMD_HEART_RATE;   break;
            case '2': cmd = CMD_BLOOD_OXYGEN; break;
            case '3': cmd = CMD_TEMPERATURE;  break;
            default:
                printk("Invalid. Press 1, 2 or 3.\n");
                continue;
        }

        printk("Polling... press any key to return to menu\n\n");

        while (1) {
            uint8_t raw[4] = {0};
            uint8_t cmd_byte = cmd;

            if (i2c_write_read(i2c_dev, SENSOR_NODE_ADDR, &cmd_byte, 1, raw, 4) < 0) {
                printk("ERROR: Failed to read sensor\n");
            } else {
                uint32_t value = (uint32_t)raw[0]         |
                                ((uint32_t)raw[1] << 8)   |
                                ((uint32_t)raw[2] << 16)  |
                                ((uint32_t)raw[3] << 24);

                if (cmd == CMD_TEMPERATURE) {
                    printk("Temperature: %d.%02d C\n", value / 100, value % 100);
                } else if (cmd == CMD_HEART_RATE) {
                    printk("Heart Rate: %d BPM\n", value);
                } else {
                    printk("SpO2: %d%%\n", value);
                }
            }

            k_msleep(1000);

            if (uart_poll_in(uart_dev, &c) == 0) {
                break;
            }
        }
    }

    return 0;
} */
