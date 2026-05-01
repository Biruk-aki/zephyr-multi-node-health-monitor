#include <zephyr/kernel.h>

#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/printk.h>

static const struct device *i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

int main(void)
{
	int err;
	uint8_t id;

	k_sleep(K_MSEC(500));

	if (!device_is_ready(i2c_dev))
	{
		printk("Device not ready\n");
		return 1;
	}

	err = i2c_reg_read_byte(i2c_dev, 0x60, 0xFF, &id);
	if (err < 0)
	{
		printk("Cannot communicate with device (%d)\n", err);
		return 1;
	}

	printk("Device ID: %d\n", id);

	return 0;
}
