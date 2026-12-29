// SPDX-License-Identifier: GPL-2.0-only
/*
 * Vishay (Capella) VEML3328 RGBC light sensor. Registers, gain steps and the
 * lux formula with its coefficients are those of Samsung's driver for the
 * SM-P205 (drivers/sensors/veml3328.c); a per-unit correction that Samsung
 * keeps in the EFS partition is not used.
 */
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/iio/iio.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/property.h>
#include <linux/regulator/consumer.h>

#define VEML3328_CONF		0x00
#define VEML3328_CLEAR		0x04
#define VEML3328_RED		0x05
#define VEML3328_GREEN		0x06
#define VEML3328_BLUE		0x07
#define VEML3328_ID		0x0c
#define VEML3328_ID_VAL		0x28

#define CONF_SHUTDOWN		0x8001
#define CONF_IT_100MS		(1 << 4)
#define IT_MS			100

/* total gain as a fraction of 2, and its bits */
static const struct {
	u8 twice;
	u16 bits;
} gains[] = {
	{ 1, 3 << 10 },			/* 1/2 */
	{ 4, 1 << 12 },			/* 2 */
	{ 16, 2 << 12 | 1 << 10 },	/* 8 */
};

struct veml3328 {
	struct i2c_client *client;
	struct mutex lock; /* gain and the reading that belongs to it */
	unsigned int gain;
};

static int veml3328_set_gain(struct veml3328 *sensor, unsigned int gain)
{
	int ret = i2c_smbus_write_word_data(sensor->client, VEML3328_CONF,
					    CONF_IT_100MS | gains[gain].bits);

	if (ret)
		return ret;
	sensor->gain = gain;
	msleep(2 * IT_MS + 20);

	return 0;
}

static int veml3328_lux(struct veml3328 *sensor, int *lux)
{
	static const u8 regs[] = { VEML3328_RED, VEML3328_GREEN,
				   VEML3328_BLUE, VEML3328_CLEAR };
	static const int coef[] = { 148, 302, 116, -114 };
	unsigned int i, tries;
	int ret;

	guard(mutex)(&sensor->lock);

	for (tries = 0; ; tries++) {
		int low = 65535, high = 0, sum = 0;

		for (i = 0; i < ARRAY_SIZE(regs); i++) {
			ret = i2c_smbus_read_word_data(sensor->client, regs[i]);
			if (ret < 0)
				return ret;
			low = min(low, ret);
			high = max(high, ret);
			sum += ret * coef[i];
		}

		if (high >= 60000 && sensor->gain && tries < 2)
			ret = veml3328_set_gain(sensor, sensor->gain - 1);
		else if (low <= 100 && high < 15000 && tries < 2 &&
			 sensor->gain < ARRAY_SIZE(gains) - 1)
			ret = veml3328_set_gain(sensor, sensor->gain + 1);
		else {
			*lux = max(sum / 1000 * 1060 * 2 /
				   (IT_MS * gains[sensor->gain].twice), 0);
			return 0;
		}
		if (ret)
			return ret;
	}
}

static int veml3328_read_raw(struct iio_dev *indio,
			     struct iio_chan_spec const *chan, int *val,
			     int *val2, long mask)
{
	int ret;

	if (mask != IIO_CHAN_INFO_PROCESSED)
		return -EINVAL;
	ret = veml3328_lux(iio_priv(indio), val);

	return ret ?: IIO_VAL_INT;
}

static const struct iio_chan_spec veml3328_channels[] = {
	{
		.type = IIO_LIGHT,
		.info_mask_separate = BIT(IIO_CHAN_INFO_PROCESSED),
	},
};

static const struct iio_info veml3328_info = {
	.read_raw = veml3328_read_raw,
};

static void veml3328_off(void *client)
{
	i2c_smbus_write_word_data(client, VEML3328_CONF, CONF_SHUTDOWN);
}

static int veml3328_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct veml3328 *sensor;
	struct iio_dev *indio;
	int ret;

	indio = devm_iio_device_alloc(dev, sizeof(*sensor));
	if (!indio)
		return -ENOMEM;
	sensor = iio_priv(indio);
	sensor->client = client;
	ret = devm_mutex_init(dev, &sensor->lock);
	if (ret)
		return ret;

	/* Older overlays assume the bootloader has enabled the rail. */
	if (device_property_present(dev, "vdd-supply")) {
		ret = devm_regulator_get_enable(dev, "vdd");
		if (ret)
			return dev_err_probe(dev, ret, "cannot enable VDD\n");
	}

	ret = i2c_smbus_read_word_data(client, VEML3328_ID);
	if (ret < 0)
		return dev_err_probe(dev, ret, "no answer\n");
	if ((ret & 0xff) != VEML3328_ID_VAL)
		return dev_err_probe(dev, -ENODEV, "unknown ID %#x\n", ret);

	ret = veml3328_set_gain(sensor, ARRAY_SIZE(gains) - 1);
	if (ret)
		return ret;
	ret = devm_add_action_or_reset(dev, veml3328_off, client);
	if (ret)
		return ret;

	indio->name = "veml3328";
	indio->modes = INDIO_DIRECT_MODE;
	indio->channels = veml3328_channels;
	indio->num_channels = ARRAY_SIZE(veml3328_channels);
	indio->info = &veml3328_info;

	return devm_iio_device_register(dev, indio);
}

static const struct of_device_id veml3328_of_match[] = {
	{ .compatible = "vishay,veml3328" },
	{ }
};
MODULE_DEVICE_TABLE(of, veml3328_of_match);

static struct i2c_driver veml3328_driver = {
	.driver = {
		.name = "wisdom-light",
		.of_match_table = veml3328_of_match,
	},
	.probe = veml3328_probe,
};
module_i2c_driver(veml3328_driver);

MODULE_DESCRIPTION("VEML3328 ambient light sensor");
MODULE_LICENSE("GPL");
