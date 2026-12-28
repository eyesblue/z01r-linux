// SPDX-License-Identifier: GPL-2.0-only
/*
 * Direct optical reads for the CM36656 and TCS3400 on ASUS ZenFone 5Z.
 * Register programming follows LineageOS Z01R 43517620b51f.
 */
#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/iio/iio.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>

#define CM_CS_CONF	0x00
#define CM_PS_CONF1	0x03
#define CM_PS_CONF3	0x04
#define CM_PS_DATA	0xf4
#define CM_ID		0xf6
#define CM_ID_LOW	0x57
#define CM_SHUTDOWN	BIT(0)
#define CM_CS_START	BIT(7)
#define CM_PS_START	BIT(11)
#define CM_PS_IT_2T	BIT(14)
#define CM_PS_LED_110	(2 << 8)
#define CM_PS_RESERVED	BIT(3)
#define CM_CS_IDLE	(CM_CS_START | CM_SHUTDOWN)
#define CM_PS_IDLE	(CM_PS_IT_2T | CM_SHUTDOWN)

#define TCS_CONTROL	0x80
#define TCS_ATIME	0x81
#define TCS_GAIN	0x8f
#define TCS_ID		0x92
#define TCS_STATUS	0x93
#define TCS_ALS_VALID	BIT(0)
#define TCS_POWER_ALS	(BIT(0) | BIT(1))
#define TCS_ATIME_DEFAULT 0x6b
#define TCS_GAIN_16	2
/*
 * One integration step is nominally 2.78 ms. Start polling a bit early (2.65 ms
 * per step) and give up after twice the nominal integration time.
 */
#define TCS_CYCLES	(256 - TCS_ATIME_DEFAULT)
#define TCS_FIRST_POLL_US (TCS_CYCLES * 2650)
#define TCS_POLL_TIMEOUT_US (2 * TCS_CYCLES * 2780 - TCS_FIRST_POLL_US)

/* Attempts to write an idle value, including the first one */
#define IDLE_TRIES	3

struct z01r_optical {
	struct i2c_client *client;
	const struct z01r_optical_chip *chip;
	struct mutex lock;
};

struct z01r_optical_chip {
	const char *name;
	const struct iio_chan_spec *channels;
	unsigned int num_channels;
	int (*identify)(struct i2c_client *client);
	void (*stop)(struct i2c_client *client);
	int (*sample)(struct i2c_client *client, unsigned int address);
};

#define LIGHT_RAW(_modifier, _address) {				\
	.type = IIO_INTENSITY, .modified = 1,			\
	.channel2 = IIO_MOD_LIGHT_##_modifier, .address = (_address), \
	.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),		\
}

static const struct iio_chan_spec cm_channels[] = {
	LIGHT_RAW(RED, 0xf0),
	LIGHT_RAW(GREEN, 0xf1),
	LIGHT_RAW(BLUE, 0xf2),
	LIGHT_RAW(IR, 0xf3),
	{
		.type = IIO_PROXIMITY,
		.address = CM_PS_DATA,
		.info_mask_separate = BIT(IIO_CHAN_INFO_RAW),
	},
};

static const struct iio_chan_spec tcs_channels[] = {
	LIGHT_RAW(CLEAR, 0x94),
	LIGHT_RAW(RED, 0x96),
	LIGHT_RAW(GREEN, 0x98),
	LIGHT_RAW(BLUE, 0x9a),
};

/*
 * The chip keeps measuring until it gets its idle value, so repeat a write that
 * failed. A timeout is not repeated: it has blocked the bus for a second or
 * more already, and the next one probably would as well.
 */
static void z01r_optical_idle(struct i2c_client *client, bool word, u8 reg,
			      u16 value)
{
	unsigned int tries = 0;
	int ret;

	do {
		if (tries)
			usleep_range(1000, 2000);
		ret = word ? i2c_smbus_write_word_data(client, reg, value) :
			     i2c_smbus_write_byte_data(client, reg, value);
	} while (ret && ret != -ETIMEDOUT && ++tries < IDLE_TRIES);

	if (ret)
		dev_warn_ratelimited(&client->dev,
				     "cannot stop measuring (reg 0x%02x): %d\n",
				     reg, ret);
}

static int cm_identify(struct i2c_client *client)
{
	int id = i2c_smbus_read_word_data(client, CM_ID);

	if (id < 0)
		return id;
	return (id & 0xff) == CM_ID_LOW ? 0 : -ENODEV;
}

static void cm_stop(struct i2c_client *client)
{
	z01r_optical_idle(client, true, CM_PS_CONF1, CM_PS_IDLE);
	z01r_optical_idle(client, true, CM_CS_CONF, CM_CS_IDLE);
}

static int cm_sample(struct i2c_client *client, unsigned int address)
{
	bool proximity = address == CM_PS_DATA;
	unsigned int reg = proximity ? CM_PS_CONF1 : CM_CS_CONF;
	unsigned int idle = proximity ? CM_PS_IDLE : CM_CS_IDLE;
	unsigned int start = proximity ? CM_PS_IT_2T | CM_PS_START :
					CM_CS_START;
	int value, ret;

	if (proximity) {
		ret = i2c_smbus_write_word_data(client, CM_PS_CONF1, idle);
		if (ret)
			return ret;
		ret = i2c_smbus_write_word_data(client, CM_PS_CONF3,
					       CM_PS_LED_110 | CM_PS_RESERVED);
		if (ret)
			return ret;
	}

	value = i2c_smbus_write_word_data(client, reg, start);
	if (!value) {
		/* Allow the downstream settling margin for 50 ms color integration. */
		msleep(proximity ? 60 : 63);
		value = i2c_smbus_read_word_data(client, address);
	}
	z01r_optical_idle(client, true, reg, idle);
	return value;
}

static int tcs_read_byte(struct i2c_client *client, unsigned int address)
{
	int ret = i2c_smbus_write_byte(client, address);

	if (ret)
		return ret;
	return i2c_smbus_read_byte(client);
}

static int tcs_identify(struct i2c_client *client)
{
	int id = tcs_read_byte(client, TCS_ID);

	if (id < 0)
		return id;
	return id == 0x90 || id == 0x93 ? 0 : -ENODEV;
}

static void tcs_stop(struct i2c_client *client)
{
	z01r_optical_idle(client, false, TCS_CONTROL, 0);
}

static int tcs_sample(struct i2c_client *client, unsigned int address)
{
	int value, status, ret;

	/* Force a fresh AEN transition if the previous power-off failed. */
	ret = i2c_smbus_write_byte_data(client, TCS_CONTROL, 0);
	if (ret)
		return ret;
	ret = i2c_smbus_write_byte_data(client, TCS_ATIME, TCS_ATIME_DEFAULT);
	if (ret)
		return ret;
	ret = i2c_smbus_write_byte_data(client, TCS_GAIN, TCS_GAIN_16);
	if (ret)
		return ret;
	value = i2c_smbus_write_byte_data(client, TCS_CONTROL, TCS_POWER_ALS);
	if (!value) {
		/* AVALID cannot be set before the first integration completes. */
		fsleep(TCS_FIRST_POLL_US);
		value = read_poll_timeout(tcs_read_byte, status,
					  status < 0 || (status & TCS_ALS_VALID),
					  3000, TCS_POLL_TIMEOUT_US, false,
					  client, TCS_STATUS);
		if (!value)
			value = status < 0 ? status : tcs_read_byte(client, address);
		if (value >= 0) {
			ret = tcs_read_byte(client, address + 1);
			value = ret < 0 ? ret : value | ret << 8;
		}
	}
	z01r_optical_idle(client, false, TCS_CONTROL, 0);
	return value;
}

static const struct z01r_optical_chip cm36656 = {
	.name = "cm36656",
	.channels = cm_channels,
	.num_channels = ARRAY_SIZE(cm_channels),
	.identify = cm_identify,
	.stop = cm_stop,
	.sample = cm_sample,
};

static const struct z01r_optical_chip tcs3400 = {
	.name = "tcs3400",
	.channels = tcs_channels,
	.num_channels = ARRAY_SIZE(tcs_channels),
	.identify = tcs_identify,
	.stop = tcs_stop,
	.sample = tcs_sample,
};

static int z01r_optical_read_raw(struct iio_dev *indio,
				const struct iio_chan_spec *channel,
				int *value, int *value2, long mask)
{
	struct z01r_optical *sensor = iio_priv(indio);
	int sample;

	if (mask != IIO_CHAN_INFO_RAW)
		return -EINVAL;

	guard(mutex)(&sensor->lock);
	sample = sensor->chip->sample(sensor->client, channel->address);
	if (sample < 0)
		return sample;

	*value = sample;
	return IIO_VAL_INT;
}

static const struct iio_info z01r_optical_info = {
	.read_raw = z01r_optical_read_raw,
};

static int z01r_optical_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct z01r_optical *sensor;
	struct iio_dev *indio;
	int ret;

	if (!i2c_check_functionality(client->adapter,
				     I2C_FUNC_SMBUS_BYTE | I2C_FUNC_SMBUS_BYTE_DATA |
				     I2C_FUNC_SMBUS_WORD_DATA))
		return -EOPNOTSUPP;

	indio = devm_iio_device_alloc(dev, sizeof(*sensor));
	if (!indio)
		return -ENOMEM;

	sensor = iio_priv(indio);
	sensor->chip = i2c_get_match_data(client);
	if (!sensor->chip)
		return -ENODEV;
	sensor->client = client;
	mutex_init(&sensor->lock);
	/* Match the downstream IO-rail-first power sequence. */
	ret = devm_regulator_get_enable(dev, "vio");
	if (ret)
		return dev_err_probe(dev, ret, "cannot enable vio supply\n");
	ret = devm_regulator_get_enable(dev, "vdd");
	if (ret)
		return dev_err_probe(dev, ret, "cannot enable vdd supply\n");
	msleep(5);
	ret = sensor->chip->identify(client);
	if (ret)
		return dev_err_probe(dev, ret, "chip identification failed\n");
	/*
	 * A reboot during a read leaves the chip measuring if its supplies stay
	 * on. A failure is only worth a warning, reads do not depend on it.
	 */
	sensor->chip->stop(client);

	indio->name = sensor->chip->name;
	indio->modes = INDIO_DIRECT_MODE;
	indio->info = &z01r_optical_info;
	indio->channels = sensor->chip->channels;
	indio->num_channels = sensor->chip->num_channels;

	return devm_iio_device_register(dev, indio);
}

static const struct of_device_id z01r_optical_match[] = {
	{ .compatible = "capella,cm36656", .data = &cm36656 },
	{ .compatible = "ams,tcs3400", .data = &tcs3400 },
	{ }
};
MODULE_DEVICE_TABLE(of, z01r_optical_match);

static struct i2c_driver z01r_optical_driver = {
	.driver = {
		.name = "z01r-optical",
		.of_match_table = z01r_optical_match,
	},
	.probe = z01r_optical_probe,
};
module_i2c_driver(z01r_optical_driver);

MODULE_DESCRIPTION("ASUS ZenFone 5Z optical sensors");
MODULE_LICENSE("GPL");
