#include <zephyr/kernel.h>

#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>

#define SENSOR_NODE_DEV_ADDR	0x60
#define SENSOR_NODE_ID_ADDR		0xFF

static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

int main(void)
{
	int err;
	uint8_t dev_id;
	uint8_t hr_addr = 0x01;
	uint32_t sensor_data;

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

		k_sleep(K_MSEC(1000));
	}

	return 0;
}
