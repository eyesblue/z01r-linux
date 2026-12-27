// SPDX-License-Identifier: GPL-2.0-only
//
// Qualcomm PMIC VBUS output regulator driver
//
// Copyright (c) 2020, The Linux Foundation. All rights reserved.

#include <linux/module.h>
#include <linux/power/qcom_smbx_z01r.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/iio/consumer.h>
#include <linux/interrupt.h>
#include <linux/pm.h>
#include <linux/workqueue.h>
#include <linux/mutex.h>
#include <linux/regulator/consumer.h>
#include <linux/err.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>
#include <linux/regmap.h>

#define CMD_OTG				0x40
#define OTG_EN				BIT(0)
#define OTG_CURRENT_LIMIT_CFG		0x52
#define OTG_CURRENT_LIMIT_MASK		GENMASK(2, 0)
#define OTG_CFG				0x53
#define OTG_EN_SRC_CFG			BIT(1)

#define PM4125_VBOOST_EN		0x50
#define PM4125_VBOOST_SEL		0x52
#define PM4125_VBOOST_CFG_MASK		GENMASK(1, 0)
#define PM4125_VBOOST_CFG		0x56
#define PM4125_VBOOST_EN_SRC_CFG	BIT(0)

struct qcom_usb_vbus_reg_data {
	u16 cmd_otg;
	u16 otg_cfg;
	u8  otg_en_src_cfg;
	u16 csel_reg;
	u8 csel_mask;
	const unsigned int *curr_table;
	unsigned int n_current_limits;
	u16 vsel_reg;
	u8 vsel_mask;
	const unsigned int *volt_table;
	unsigned int n_voltages;
	const struct regulator_ops *ops;
};

static const unsigned int pm8150b_curr_table[] = {
	500000, 1000000, 1500000, 2000000, 2500000, 3000000,
};

static const unsigned int pm4125_vboost_table[] = {
	4250000, 4500000, 4750000, 5000000,
};

/* PMI8998 SMB2 uses 250 mA steps, unlike PM8150B. */
static const unsigned int pmi8998_curr_table[] = {
	250000, 500000, 750000, 1000000, 1250000, 1500000, 1750000, 2000000,
};

static const struct regulator_ops qcom_usb_vbus_reg_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
	.get_current_limit = regulator_get_current_limit_regmap,
	.set_current_limit = regulator_set_current_limit_regmap,
};

#define PMI8998_OTG_RT_STS		0x10
#define PMI8998_OTG_FAULTS		GENMASK(1, 0)
#define PMI8998_500MA_SELECTOR		1

/* Registers from offset 0xa0 up take one write after each unlock. */
#define PMI8998_SEC_ACCESS		0xd0
#define PMI8998_SEC_UNLOCK		0xa5
#define PMI8998_OTG_ENG_CFG		0xc0
#define PMI8998_HALT1_8_MODE		BIT(0)
/* DC_ENG_SSUPPLY_CFG2 is in the DCIN peripheral, 0x300 above OTG. */
#define PMI8998_SSUPPLY_CFG2		0x3c1
#define PMI8998_OTG_SS_MASK		GENMASK(2, 0)
#define PMI8998_OTG_SS_SLOW		0x3

/*
 * A sensor that cannot be read says nothing about the connector, so one failed
 * access does not latch the guard; this many polls in a row do. The retries are
 * faster than the 1 s poll, so that the third failure still comes within one
 * poll period of the first.
 */
#define PMI8998_READ_FAIL_LIMIT		3
#define PMI8998_READ_RETRY_MS		300

/*
 * State of the Z01R guard. The flags are deliberately separate:
 *  faulted - Source (OTG) is latched off; never cleared until reboot
 *  oc_latched - an OTG fault IRQ was already reported
 *  connector_recovery - USB input was voted off because of the connector;
 *      only a sustained dry reading with a healthy comparator lifts it
 *  sink_suspend_pending - that vote has not reached the charger yet
 *  charger_resume_pending - the system sleep vote still has to be dropped
 *  armed - callbacks may act; cleared before teardown
 *  read_failures - polls in a row that could not read a sensor; only the poll
 *      writes it
 */
struct pmi8998_vbus_safety {
	struct device *dev;
	struct regmap *regmap;
	struct regulator_dev *rdev;
	struct mutex lock;
	u32 base;
	int oc_irq;
	int fault_irqs[3];
	int thermal_irq;
	u8 current_selector;
	struct i2c_client *thermal;
	struct iio_channel *moisture;
	struct gpio_desc *alert;
	struct delayed_work thermal_poll;
	bool sourcing;
	bool suspended;
	bool pm_prepared;
	bool armed;
	bool faulted;
	bool connector_recovery;
	bool oc_latched;
	bool sink_suspend_pending;
	bool thermal_ready;
	bool charger_resume_pending;
	unsigned int read_failures;
};

/* Serialize hardware writes with enable, disable and fault IRQs. */
static int pmi8998_set_otg(struct pmi8998_vbus_safety *s, bool on)
{
	unsigned int cmd;
	int ret;

	ret = regmap_update_bits(s->regmap, s->base + CMD_OTG, OTG_EN,
				 on ? OTG_EN : 0);
	if (!ret)
		ret = regmap_read(s->regmap, s->base + CMD_OTG, &cmd);
	if (!ret && !!(cmd & OTG_EN) != on)
		ret = -EIO;
	return ret;
}

static int pmi8998_secure_update(struct pmi8998_vbus_safety *s, u32 offset,
				 u8 mask, u8 val)
{
	u32 reg = s->base + offset;
	struct reg_sequence seq[] = {
		{ (reg & 0xff00) | PMI8998_SEC_ACCESS, PMI8998_SEC_UNLOCK },
		{ reg, 0 },
	};
	unsigned int old, now;
	int ret;

	ret = regmap_read(s->regmap, reg, &old);
	if (ret || (old & mask) == val)
		return ret;

	/* One sequence, so no other write can use up the unlock. */
	seq[1].def = (old & ~mask) | val;
	ret = regmap_multi_reg_write(s->regmap, seq, ARRAY_SIZE(seq));
	if (!ret)
		ret = regmap_read(s->regmap, reg, &now);
	if (!ret && (now & mask) != val)
		ret = -EIO;
	return ret;
}

/* Downstream halts the 1-in-8 pulse mode for as long as OTG is on. */
static void pmi8998_halt_1_in_8(struct pmi8998_vbus_safety *s, bool halt)
{
	int ret = pmi8998_secure_update(s, PMI8998_OTG_ENG_CFG,
					PMI8998_HALT1_8_MODE,
					halt ? PMI8998_HALT1_8_MODE : 0);

	if (ret)
		dev_warn_ratelimited(s->dev, "cannot %s OTG 1-in-8 mode: %d\n",
				     halt ? "halt" : "restart", ret);
}

/*
 * Fail closed: if OTG cannot be read back as off, latch the fault and keep
 * sourcing set, so that suspend stays refused. The 1-in-8 pulse mode is only
 * restored once OTG is confirmed off.
 */
static int pmi8998_stop_otg(struct pmi8998_vbus_safety *s)
{
	int ret = pmi8998_set_otg(s, false);

	if (ret) {
		s->faulted = true;
		dev_err_ratelimited(s->dev, "cannot confirm OTG shutdown: %d\n", ret);
	}
	if (!ret) {
		s->sourcing = false;
		pmi8998_halt_1_in_8(s, false);
	}
	return ret;
}

/* Tell a failed sensor access apart from a verdict on what was read. */
static int pmi8998_read_error(int err, bool *read_failed)
{
	*read_failed = true;
	return err;
}

/* ASUS ZS620KL: ASP1690 2DM settings from the stock board driver. */
#define ASP1690_ADDR		0x39
#define ASP1690_MODE		0x31
#define ASP1690_2DM		BIT(6)
#define ASP1690_HIGH		0x3e
#define ASP1690_LOW		0x3f
#define ASP1690_FLAGS		0x42
#define ASP1690_THERM_FLAGS	GENMASK(5, 4)
#define ASP1690_REV		0x43
#define ASP1690_ACK		0x48
#define ASP1690_HOT		0x56

#if IS_REACHABLE(CONFIG_I2C)
/*
 * Fail closed: on boards that describe the ASP1690, anything other than a
 * readable, still-configured and quiet comparator is an error. Its mode and
 * thresholds are read back to catch a chip that lost its setup.
 * *read_failed is set, and never cleared, if the error is from the access.
 */
static int pmi8998_thermal_check(struct pmi8998_vbus_safety *s,
				 bool *read_failed)
{
	struct i2c_client *client = s->thermal;
	int val;

	if (!of_property_present(s->dev->of_node, "asus,asp1690-bus"))
		return 0;
	if (!s->thermal_ready)
		return -ENODEV;

	val = gpiod_get_value_cansleep(s->alert);
	if (val < 0)
		return pmi8998_read_error(val, read_failed);
	if (val)
		return -EOVERFLOW;

	val = i2c_smbus_read_byte_data(client, ASP1690_MODE);
	if (val < 0)
		return pmi8998_read_error(val, read_failed);
	if (!(val & ASP1690_2DM))
		return -EIO;

	val = i2c_smbus_read_byte_data(client, ASP1690_HIGH);
	if (val < 0)
		return pmi8998_read_error(val, read_failed);
	if (val != 0xff)
		return -EIO;

	val = i2c_smbus_read_byte_data(client, ASP1690_LOW);
	if (val < 0)
		return pmi8998_read_error(val, read_failed);
	if (val != ASP1690_HOT)
		return -EIO;

	/* Do not acknowledge an alert in the health check. */
	val = i2c_smbus_read_byte_data(client, ASP1690_FLAGS);
	if (val < 0)
		return pmi8998_read_error(val, read_failed);
	return val & ASP1690_THERM_FLAGS ? -EOVERFLOW : 0;
}

static void pmi8998_thermal_link_del(void *data)
{
	device_link_del(data);
}

static void pmi8998_thermal_power_off(void *data)
{
	gpiod_set_value_cansleep(data, 0);
}

/*
 * Program the ASUS thresholds. Sets thermal_ready once all of it was written;
 * *read_failed is set if an access failed.
 */
static int pmi8998_thermal_program(struct pmi8998_vbus_safety *s,
				   bool *read_failed)
{
	int ret, mode, rev;

	rev = i2c_smbus_read_byte_data(s->thermal, ASP1690_REV);
	if (rev < 0)
		return pmi8998_read_error(rev, read_failed);

	mode = i2c_smbus_read_byte_data(s->thermal, ASP1690_MODE);
	if (mode < 0)
		return pmi8998_read_error(mode, read_failed);
	ret = i2c_smbus_write_byte_data(s->thermal, ASP1690_MODE, mode | ASP1690_2DM);
	if (ret < 0)
		return pmi8998_read_error(ret, read_failed);
	ret = i2c_smbus_read_byte_data(s->thermal, ASP1690_ACK);
	if (ret < 0)
		return pmi8998_read_error(ret, read_failed);
	ret = i2c_smbus_write_byte_data(s->thermal, ASP1690_HIGH, 0xff);
	if (ret < 0)
		return pmi8998_read_error(ret, read_failed);
	ret = i2c_smbus_write_byte_data(s->thermal, ASP1690_LOW, ASP1690_HOT);
	if (ret < 0)
		return pmi8998_read_error(ret, read_failed);
	s->thermal_ready = true;
	dev_dbg(s->dev, "ASP1690 revision %#x\n", rev);
	return 0;
}

static int pmi8998_thermal_init(struct pmi8998_vbus_safety *s)
{
	struct device *dev = s->dev;
	struct i2c_adapter *adapter;
	struct device_node *bus;
	struct device_link *link;
	struct gpio_desc *enable;
	bool read_failed;
	int ret, tries;

	bus = of_parse_phandle(dev->of_node, "asus,asp1690-bus", 0);
	if (!bus)
		return -EINVAL;
	adapter = of_get_i2c_adapter_by_node(bus);
	of_node_put(bus);
	if (!adapter)
		return -EPROBE_DEFER;

	/*
	 * The I2C controller is not our parent in the device tree. The link
	 * makes it suspend after and resume before us, as complete() reads the
	 * ASP1690.
	 */
	link = device_link_add(dev, adapter->dev.parent, DL_FLAG_STATELESS);
	if (!link) {
		i2c_put_adapter(adapter);
		return -ENODEV;
	}
	ret = devm_add_action_or_reset(dev, pmi8998_thermal_link_del, link);
	if (ret) {
		i2c_put_adapter(adapter);
		return ret;
	}
	s->thermal = devm_i2c_new_dummy_device(dev, adapter, ASP1690_ADDR);
	i2c_put_adapter(adapter);
	if (IS_ERR(s->thermal))
		return PTR_ERR(s->thermal);

	s->alert = devm_gpiod_get(dev, "thermal-alert", GPIOD_IN);
	if (IS_ERR(s->alert))
		return PTR_ERR(s->alert);

	enable = devm_gpiod_get(dev, "thermal-enable", GPIOD_OUT_HIGH);
	if (IS_ERR(enable))
		return PTR_ERR(enable);
	ret = devm_add_action_or_reset(dev, pmi8998_thermal_power_off, enable);
	if (ret)
		return ret;

	/*
	 * As in the poll, one failed access must not disable the comparator.
	 * Once the thresholds are written only the check is repeated, so that
	 * reading ACK again cannot clear an alert raised against them.
	 */
	for (tries = 1; ; tries++) {
		read_failed = false;
		ret = s->thermal_ready ? 0 :
			pmi8998_thermal_program(s, &read_failed);
		if (!ret)
			ret = pmi8998_thermal_check(s, &read_failed);
		if (!read_failed || tries == PMI8998_READ_FAIL_LIMIT)
			break;
		dev_warn(dev, "ASP1690 access failed (%d), retrying\n", ret);
		msleep(PMI8998_READ_RETRY_MS);
	}
	if (!ret)
		dev_dbg(dev, "connector comparator verified\n");
	return ret;
}
#else
static int pmi8998_thermal_check(struct pmi8998_vbus_safety *s,
				 bool *read_failed)
{
	return of_property_present(s->dev->of_node, "asus,asp1690-bus") ?
		-EOPNOTSUPP : 0;
}

static int pmi8998_thermal_init(struct pmi8998_vbus_safety *s)
{
	return -EOPNOTSUPP;
}
#endif

static int pmi8998_suspend_sink_input(struct pmi8998_vbus_safety *s)
{
	struct device_node *charger;
	int ret;

	charger = of_parse_phandle(s->dev->of_node, "asus,charger", 0);
	if (!charger) {
		dev_err(s->dev, "connector thermal guard has no charger phandle\n");
		return -ENOENT;
	}

	ret = qcom_smbx_set_thermal_suspend(charger, true);
	of_node_put(charger);
	if (ret)
		dev_err_ratelimited(s->dev, "could not suspend USB input after thermal alert: %d\n",
				    ret);
	else
		dev_warn(s->dev, "USB input suspended by connector thermal guard\n");
	return ret;
}

/*
 * Latch Source off and vote USB input off. The vote can fail, e.g. while the
 * charger is not bound; sink_suspend_pending then makes the poll worker retry
 * it.
 */
static void pmi8998_thermal_fault(struct pmi8998_vbus_safety *s, int reason)
{
	int ret;
	bool first;

	mutex_lock(&s->lock);
	first = !s->connector_recovery;
	s->faulted = true;
	s->connector_recovery = true;
	if (first)
		s->sink_suspend_pending = true;
	ret = pmi8998_stop_otg(s);
	mutex_unlock(&s->lock);

	if (first) {
		/* This is deliberately independent of Source state. */
		if (!pmi8998_suspend_sink_input(s)) {
			mutex_lock(&s->lock);
			s->sink_suspend_pending = false;
			mutex_unlock(&s->lock);
		}
		dev_err(s->dev, "connector thermal guard (%d), OTG shutdown %s; latched until reboot\n",
			reason, ret ? "unconfirmed" : "command verified");
		regulator_notifier_call_chain(s->rdev, REGULATOR_EVENT_FAIL, NULL);
	}
}

static irqreturn_t pmi8998_thermal_irq(int irq, void *data)
{
	pmi8998_thermal_fault(data, -EOVERFLOW);
	return IRQ_HANDLED;
}

/*
 * Connector moisture sense voltage, from the ASUS moisture policy. Ten samples
 * in a row, 300 ms apart, inside LOW..HIGH mean wet (-ENOMSG). After a fault,
 * ten in a row above HIGH are needed to call it dry again.
 */
#define Z01R_MOISTURE_LOW_UV 200000
#define Z01R_MOISTURE_HIGH_UV 1300000

static int pmi8998_moisture_check(struct pmi8998_vbus_safety *s,
				  bool *read_failed)
{
	int i, uv, ret;

	for (i = 0; s->moisture && i < 10; i++) {
		ret = iio_read_channel_processed(s->moisture, &uv);
		if (ret < 0)
			return pmi8998_read_error(ret, read_failed);
		if (uv < Z01R_MOISTURE_LOW_UV || uv > Z01R_MOISTURE_HIGH_UV)
			return 0;
		if (i != 9)
			msleep(300);
	}
	return s->moisture ? -ENOMSG : 0;
}

/*
 * Both sensors, for the poll and resume. A comparator that cannot be read must
 * not hide a wet connector, so the ADC is sampled then too. *read_failed is
 * only returned set if neither sensor reported against the connector.
 */
static int pmi8998_connector_check(struct pmi8998_vbus_safety *s,
				   bool *read_failed)
{
	bool thermal_unread = false, wet_unread = false;
	int ret, wet;

	*read_failed = false;
	ret = pmi8998_thermal_check(s, &thermal_unread);
	if (ret && !thermal_unread)
		return ret;
	wet = pmi8998_moisture_check(s, &wet_unread);
	if (wet && !wet_unread)
		return wet;
	*read_failed = thermal_unread || wet_unread;
	return ret ? ret : wet;
}

static int z01r_charger_sleep(struct pmi8998_vbus_safety *s, bool sleep);

/* complete and the poll worker are serialized by suspended and work draining. */
static void pmi8998_retry_charger_resume(struct pmi8998_vbus_safety *s)
{
	int ret;

	/*
	 * While the connector vote is undelivered, keep the PM vote: dropping
	 * it would turn USB input back on with a suspect connector.
	 */
	if (!READ_ONCE(s->charger_resume_pending) ||
	    READ_ONCE(s->sink_suspend_pending))
		return;

	ret = z01r_charger_sleep(s, false);
	if (ret)
		dev_err_ratelimited(s->dev,
				    "resume input restore failed: %d; retrying with PM vote retained\n",
				    ret);
	else
		WRITE_ONCE(s->charger_resume_pending, false);
}

static void pmi8998_thermal_poll(struct work_struct *work)
{
	struct pmi8998_vbus_safety *s =
		container_of(to_delayed_work(work), struct pmi8998_vbus_safety, thermal_poll);
	bool read_failed, unverified;
	int ret;

	mutex_lock(&s->lock);
	if (!s->armed || s->suspended) {
		mutex_unlock(&s->lock);
		return;
	}
	mutex_unlock(&s->lock);
	if (READ_ONCE(s->sink_suspend_pending) &&
	    !pmi8998_suspend_sink_input(s)) {
		mutex_lock(&s->lock);
		s->sink_suspend_pending = false;
		mutex_unlock(&s->lock);
	}
	ret = pmi8998_connector_check(s, &read_failed);
	s->read_failures = read_failed ? s->read_failures + 1 : 0;
	unverified = read_failed && s->read_failures < PMI8998_READ_FAIL_LIMIT;

	if (unverified) {
		dev_warn_ratelimited(s->dev,
				     "connector sensor read failed (%d), retrying\n",
				     ret);
	} else if (ret) {
		pmi8998_thermal_fault(s, ret);
	} else if (s->moisture && READ_ONCE(s->connector_recovery)) {
		int uv, i, rc;
		struct device_node *charger;

		/* ASUS wet recovery requires sustained dry readings. */
		for (i = 0; i < 10; i++) {
			rc = iio_read_channel_processed(s->moisture, &uv);
			if (rc < 0 || uv <= Z01R_MOISTURE_HIGH_UV)
				break;
			if (i != 9)
				msleep(300);
		}
		if (i == 10) {
			charger = of_parse_phandle(s->dev->of_node, "asus,charger", 0);
			if (charger) {
				mutex_lock(&s->lock);
				/* Serialize the final check with the thermal IRQ. */
				if (s->armed && !s->suspended && s->connector_recovery &&
				    s->faulted && !s->sink_suspend_pending &&
				    !pmi8998_thermal_check(s, &read_failed)) {
					rc = qcom_smbx_set_thermal_suspend(charger, false);
					if (!rc) {
						s->connector_recovery = false;
						dev_info(s->dev, "connector dry: USB input restored; Source remains latched\n");
					}
				}
				mutex_unlock(&s->lock);
				of_node_put(charger);
			}
		}
	}
	/* Keep the PM vote until the sensors have answered or latched. */
	if (!unverified)
		pmi8998_retry_charger_resume(s);
	if (READ_ONCE(s->armed) && !READ_ONCE(s->suspended) &&
	    (READ_ONCE(s->sink_suspend_pending) ||
	     READ_ONCE(s->charger_resume_pending) ||
	     s->moisture || (READ_ONCE(s->sourcing) &&
			     !READ_ONCE(s->faulted))))
		schedule_delayed_work(&s->thermal_poll,
				      msecs_to_jiffies(unverified ?
						PMI8998_READ_RETRY_MS : 1000));
}

static int pmi8998_safe_enable(struct regulator_dev *rdev)
{
	struct pmi8998_vbus_safety *s = rdev_get_drvdata(rdev);
	bool read_failed = false;
	unsigned int val;
	int ret = -EIO;

	mutex_lock(&s->lock);
	if (!s->armed || s->faulted || s->suspended) {
		/* Type-C keeps trying; say why nothing powers up. */
		if (s->faulted)
			dev_warn_ratelimited(s->dev,
					     "OTG stays off after an earlier fault; reboot to use it again\n");
		mutex_unlock(&s->lock);
		return -EPERM;
	}
	mutex_unlock(&s->lock);

	/* Sample before energizing VBUS; the ten-sample wet test may sleep. */
	ret = pmi8998_moisture_check(s, &read_failed);
	if (read_failed) {
		/* Stay off. Type-C retries; the poll latches if it persists. */
		dev_warn_ratelimited(s->dev,
				     "connector ADC read failed, OTG not enabled: %d\n",
				     ret);
		return ret;
	}
	if (ret) {
		mutex_lock(&s->lock);
		/*
		 * Mark connector recovery even if another fault latched Source
		 * meanwhile, or nothing would ever lift the input suspend. Hold
		 * the lock so that the dry recovery cannot run in between.
		 */
		s->faulted = true;
		s->connector_recovery = true;
		pmi8998_stop_otg(s);
		s->sink_suspend_pending = !!pmi8998_suspend_sink_input(s);
		mutex_unlock(&s->lock);
		mod_delayed_work(system_percpu_wq, &s->thermal_poll,
				 msecs_to_jiffies(1000));
		dev_err(s->dev, "connector ADC blocked OTG enable: %d\n", ret);
		return ret;
	}

	mutex_lock(&s->lock);
	if (!s->armed || s->faulted || s->suspended) {
		ret = -EPERM;
		goto out;
	}

	ret = pmi8998_thermal_check(s, &read_failed);
	if (read_failed) {
		dev_warn_ratelimited(s->dev,
				     "comparator read failed, OTG not enabled: %d\n",
				     ret);
		goto out;
	}
	if (ret)
		goto fault;

	ret = regmap_read(s->regmap, s->base + PMI8998_OTG_RT_STS, &val);
	if (!ret && (val & PMI8998_OTG_FAULTS))
		ret = -EIO;
	if (!ret)
		ret = regmap_read(s->regmap, s->base + OTG_CURRENT_LIMIT_CFG, &val);
	if (!ret && (val & OTG_CURRENT_LIMIT_MASK) != s->current_selector)
		ret = -EINVAL;
	if (!ret) {
		pmi8998_halt_1_in_8(s, true);
		ret = pmi8998_set_otg(s, true);
	}
	if (ret)
		goto fault;
	s->sourcing = true;
	if (s->thermal)
		mod_delayed_work(system_percpu_wq, &s->thermal_poll, msecs_to_jiffies(1000));
	goto out;
fault:
	s->faulted = true;
	pmi8998_stop_otg(s);
	dev_err(s->dev, "OTG enable failed and latched: %d\n", ret);
out:
	mutex_unlock(&s->lock);
	return ret;
}

static int pmi8998_safe_disable(struct regulator_dev *rdev)
{
	struct pmi8998_vbus_safety *s = rdev_get_drvdata(rdev);
	int ret;

	mutex_lock(&s->lock);
	ret = pmi8998_stop_otg(s);
	mutex_unlock(&s->lock);
	return ret;
}

static irqreturn_t pmi8998_otg_fault(int irq, void *data)
{
	struct pmi8998_vbus_safety *s = data;
	unsigned long event = REGULATOR_EVENT_FAIL;
	bool first;
	int ret;

	if (irq == s->oc_irq)
		event |= REGULATOR_EVENT_OVER_CURRENT;

	mutex_lock(&s->lock);
	first = !s->oc_latched;
	s->faulted = true;
	s->oc_latched = true;
	ret = pmi8998_stop_otg(s);
	mutex_unlock(&s->lock);

	if (first) {
		dev_err(s->dev, "OTG fault IRQ %d, shutdown %s; latched until reboot\n",
			irq, ret ? "unconfirmed" : "command verified");
		regulator_notifier_call_chain(s->rdev, event, NULL);
	}
	return IRQ_HANDLED;
}

/* Validate the fixed safety limit without allowing consumer reprogramming. */
static int pmi8998_safe_set_current_limit(struct regulator_dev *rdev,
					 int min_uA, int max_uA)
{
	struct pmi8998_vbus_safety *s = rdev_get_drvdata(rdev);
	int limit = pmi8998_curr_table[s->current_selector];
	int ret;

	if (min_uA > limit || max_uA < limit)
		return -EINVAL;

	mutex_lock(&s->lock);
	ret = regulator_get_current_limit_regmap(rdev);
	if (ret >= 0)
		ret = ret == limit ? 0 : -EIO;
	mutex_unlock(&s->lock);
	return ret;
}

static const struct regulator_ops pmi8998_safe_ops = {
	.enable = pmi8998_safe_enable,
	.disable = pmi8998_safe_disable,
	.is_enabled = regulator_is_enabled_regmap,
	.get_current_limit = regulator_get_current_limit_regmap,
	.set_current_limit = pmi8998_safe_set_current_limit,
};

/* The stock PMI8998 driver uses this status transition for diagnostics. */
static irqreturn_t pmi8998_otg_status(int irq, void *data)
{
	return IRQ_HANDLED;
}

/*
 * IRQF_NO_AUTOEN: the handlers notify s->rdev, so probe enables these only
 * after the regulator is registered.
 */
static int pmi8998_request_fault_irqs(struct platform_device *pdev,
				      struct pmi8998_vbus_safety *s)
{
	static const char * const names[] = {
		"otg-overcurrent", "otg-fail", "otg-oc-dis-sw-sts",
	};
	int irq, ret, i;

	for (i = 0; i < ARRAY_SIZE(names); i++) {
		irq = platform_get_irq_byname(pdev, names[i]);
		if (irq < 0)
			return irq;
		s->fault_irqs[i] = irq;
		if (i == 0)
			s->oc_irq = irq;
		ret = devm_request_threaded_irq(&pdev->dev, irq, NULL,
						i == 2 ? pmi8998_otg_status : pmi8998_otg_fault,
						IRQF_ONESHOT | IRQF_NO_AUTOEN, names[i], s);
		if (ret)
			return ret;
	}
	return 0;
}

/* Added after the regulator devres so callbacks are quiesced first. */
static void pmi8998_vbus_release(struct device *dev, void *res)
{
	struct pmi8998_vbus_safety *s = *(struct pmi8998_vbus_safety **)res;
	int i;

	mutex_lock(&s->lock);
	s->armed = false;
	pmi8998_stop_otg(s);
	mutex_unlock(&s->lock);

	for (i = 0; i < ARRAY_SIZE(s->fault_irqs); i++)
		disable_irq(s->fault_irqs[i]);
	if (s->thermal_irq >= 0)
		disable_irq(s->thermal_irq);
	cancel_delayed_work_sync(&s->thermal_poll);
}

static const struct qcom_usb_vbus_reg_data pm8150b_data = {
	.cmd_otg = CMD_OTG,
	.otg_cfg = OTG_CFG,
	.otg_en_src_cfg = OTG_EN_SRC_CFG,
	.csel_reg = OTG_CURRENT_LIMIT_CFG,
	.csel_mask = OTG_CURRENT_LIMIT_MASK,
	.curr_table = pm8150b_curr_table,
	.n_current_limits = ARRAY_SIZE(pm8150b_curr_table),
	.ops = &qcom_usb_vbus_reg_ops,
};

static const struct qcom_usb_vbus_reg_data pmi8998_data = {
	.cmd_otg = CMD_OTG,
	.otg_cfg = OTG_CFG,
	.otg_en_src_cfg = OTG_EN_SRC_CFG,
	.csel_reg = OTG_CURRENT_LIMIT_CFG,
	.csel_mask = OTG_CURRENT_LIMIT_MASK,
	.curr_table = pmi8998_curr_table,
	.n_current_limits = ARRAY_SIZE(pmi8998_curr_table),
	.ops = &qcom_usb_vbus_reg_ops,
};

static const struct regulator_ops qcom_usb_vbus_pm4125_reg_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
	.get_voltage_sel = regulator_get_voltage_sel_regmap,
	.set_voltage_sel = regulator_set_voltage_sel_regmap,
	.list_voltage = regulator_list_voltage_table,
};

static const struct qcom_usb_vbus_reg_data pm4125_data = {
	.cmd_otg = PM4125_VBOOST_EN,
	.otg_cfg = PM4125_VBOOST_CFG,
	.otg_en_src_cfg = PM4125_VBOOST_EN_SRC_CFG,
	.vsel_reg = PM4125_VBOOST_SEL,
	.vsel_mask = PM4125_VBOOST_CFG_MASK,
	.volt_table = pm4125_vboost_table,
	.n_voltages = ARRAY_SIZE(pm4125_vboost_table),
	.ops = &qcom_usb_vbus_pm4125_reg_ops,
};

static int qcom_usb_vbus_regulator_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	const struct qcom_usb_vbus_reg_data *data;
	struct regulator_dev *rdev;
	struct regulator_desc *rdesc;
	struct regmap *regmap;
	struct regulator_config config = { };
	struct regulator_init_data *init_data;
	struct pmi8998_vbus_safety *s = NULL;
	void *quiesce = NULL;
	int ret, i, guard_error = 0;
	bool pmi8998;
	u32 base, val;

	pmi8998 = of_device_is_compatible(dev->of_node, "qcom,pmi8998-vbus-reg");
	ret = of_property_read_u32(dev->of_node, "reg", &base);
	if (ret < 0) {
		dev_err(dev, "no base address found\n");
		return ret;
	}

	data = of_device_get_match_data(dev);
	if (!data)
		return -EINVAL;

	regmap = dev_get_regmap(dev->parent, NULL);
	if (!regmap) {
		dev_err(dev, "Failed to get regmap\n");
		return -ENOENT;
	}

	rdesc = devm_kzalloc_obj(dev, *rdesc);
	if (!rdesc)
		return -ENOMEM;

	rdesc->name = "usb_vbus";
	rdesc->ops = data->ops;
	rdesc->owner = THIS_MODULE;
	rdesc->type = REGULATOR_VOLTAGE;
	rdesc->enable_reg = base + data->cmd_otg;
	rdesc->enable_mask = OTG_EN;

	if (data->curr_table) {
		rdesc->curr_table = data->curr_table;
		rdesc->n_current_limits = data->n_current_limits;
		rdesc->csel_reg = base + data->csel_reg;
		rdesc->csel_mask = data->csel_mask;
	}

	if (data->volt_table) {
		rdesc->volt_table = data->volt_table;
		rdesc->n_voltages = data->n_voltages;
		rdesc->vsel_reg = base + data->vsel_reg;
		rdesc->vsel_mask = data->vsel_mask;
	}

	init_data = of_get_regulator_init_data(dev, dev->of_node, rdesc);
	if (!init_data)
		return -ENOMEM;

	/* Only the explicit Z01R safety candidate uses the fault IRQ policy. */
	if (pmi8998 && of_property_read_bool(dev->of_node, "asus,otg-fault-latch")) {
		s = devm_kzalloc(dev, sizeof(*s), GFP_KERNEL);
		if (!s)
			return -ENOMEM;
		s->dev = dev;
		s->regmap = regmap;
		s->base = base;
		s->thermal_irq = -1;
		mutex_init(&s->lock);
		s->current_selector = PMI8998_500MA_SELECTOR;
		ret = of_property_read_u32(dev->of_node,
					   "asus,otg-current-selector", &val);
		if (!ret) {
			if (val > OTG_CURRENT_LIMIT_MASK)
				return dev_err_probe(dev, -EINVAL,
					"invalid OTG current selector %#x\n", val);
			s->current_selector = val;
		}
		INIT_DELAYED_WORK(&s->thermal_poll, pmi8998_thermal_poll);
		if (of_property_present(dev->of_node, "io-channels")) {
			s->moisture = devm_iio_channel_get(dev, "moisture");
			if (IS_ERR(s->moisture))
				return PTR_ERR(s->moisture);
		}
		config.driver_data = s;
		rdesc->ops = &pmi8998_safe_ops;

		ret = regmap_update_bits(regmap, base + OTG_CFG, OTG_EN_SRC_CFG, 0);
		if (!ret)
			ret = pmi8998_stop_otg(s);
		if (!ret)
			ret = regmap_update_bits(regmap, base + OTG_CURRENT_LIMIT_CFG,
						 OTG_CURRENT_LIMIT_MASK, s->current_selector);
		if (ret)
			return dev_err_probe(dev, ret, "cannot initialize safe OTG\n");

		/*
		 * Downstream selects the slow soft start at probe. Only warn
		 * on failure: OTG worked without it and over-current
		 * protection does not depend on it.
		 */
		ret = pmi8998_secure_update(s, PMI8998_SSUPPLY_CFG2,
					    PMI8998_OTG_SS_MASK,
					    PMI8998_OTG_SS_SLOW);
		if (ret)
			dev_warn(dev, "cannot select slow OTG soft start: %d\n",
				 ret);
	}

	config.dev = dev;
	config.init_data = init_data;
	config.of_node = dev->of_node;
	config.regmap = regmap;

	/* Resolve every fallible dependency before publishing the supply. */
	if (s) {
		ret = pmi8998_request_fault_irqs(pdev, s);
		if (ret)
			return dev_err_probe(dev, ret, "cannot prepare OTG fault IRQs\n");
		if (of_property_present(dev->of_node, "asus,asp1690-bus")) {
			ret = pmi8998_thermal_init(s);
			if (!ret) {
				int irq = gpiod_to_irq(s->alert);

				ret = irq < 0 ? irq : devm_request_threaded_irq(dev, irq,
					NULL, pmi8998_thermal_irq, IRQF_TRIGGER_FALLING |
					IRQF_ONESHOT | IRQF_NO_AUTOEN, "asp1690-thermal", s);
				if (!ret)
					s->thermal_irq = irq;
			}
			/*
			 * Any other comparator failure does not fail probe: a
			 * bound guard can latch Source off and vote USB input
			 * off, which an absent one could not.
			 */
			if (ret == -EPROBE_DEFER)
				return ret;
			if (ret) {
				mutex_lock(&s->lock);
				s->faulted = true;
				s->thermal_ready = false;
				mutex_unlock(&s->lock);
				guard_error = ret;
				dev_err(dev,
					"ASP1690 guard unavailable (%d); blocking Source and Sink\n",
					ret);
			}
		}
		/* Allocate now: no fallible operations may follow publication. */
		quiesce = devres_alloc(pmi8998_vbus_release, sizeof(s), GFP_KERNEL);
		if (!quiesce)
			return -ENOMEM;
		*(struct pmi8998_vbus_safety **)quiesce = s;
	}

	rdev = devm_regulator_register(dev, rdesc, &config);
	if (IS_ERR(rdev)) {
		if (quiesce)
			devres_free(quiesce);
		return dev_err_probe(dev, PTR_ERR(rdev), "cannot register VBUS regulator\n");
	}

	if (s) {
		s->rdev = rdev;
		devres_add(dev, quiesce);
		platform_set_drvdata(pdev, s);
		mutex_lock(&s->lock);
		s->armed = true;
		mutex_unlock(&s->lock);
		/* rdev now exists; apply the same Sink protection as runtime faults. */
		if (guard_error)
			pmi8998_thermal_fault(s, guard_error);
		for (i = 0; i < ARRAY_SIZE(s->fault_irqs); i++)
			enable_irq(s->fault_irqs[i]);
		if (s->thermal_irq >= 0)
			enable_irq(s->thermal_irq);
		if (s->moisture || READ_ONCE(s->sink_suspend_pending))
			mod_delayed_work(system_percpu_wq, &s->thermal_poll,
					 msecs_to_jiffies(1000));
		return 0;
	}

	/* Disable HW logic for VBUS enable */
	return regmap_update_bits(regmap, base + data->otg_cfg,
				  data->otg_en_src_cfg, 0);
}

static void qcom_usb_vbus_shutdown(struct platform_device *pdev)
{
	struct pmi8998_vbus_safety *s = platform_get_drvdata(pdev);

	if (!s)
		return;

	mutex_lock(&s->lock);
	s->armed = false;
	pmi8998_stop_otg(s);
	mutex_unlock(&s->lock);
	cancel_delayed_work_sync(&s->thermal_poll);
}

static int z01r_charger_sleep(struct pmi8998_vbus_safety *s, bool sleep)
{
	struct device_node *charger;
	int ret;

	charger = of_parse_phandle(s->dev->of_node, "asus,charger", 0);
	if (!charger)
		return -ENODEV;
	ret = qcom_smbx_z01r_sleep(charger, sleep);
	of_node_put(charger);
	return ret;
}

static void qcom_usb_vbus_complete(struct device *dev)
{
	struct pmi8998_vbus_safety *s = dev_get_drvdata(dev);
	bool read_failed;
	int ret;

	if (!s || !s->pm_prepared)
		return;
	/* All device resume callbacks have finished: I2C and ADC are usable.
	 * No source enable or connector recovery can race this check.
	 */
	ret = pmi8998_connector_check(s, &read_failed);
	if (read_failed)
		dev_warn(dev, "resume: connector sensor read failed (%d); PM vote retained\n",
			 ret);
	else if (ret)
		pmi8998_thermal_fault(s, ret);
	/* If a fault vote could not reach the charger, retain the PM vote. */
	if (READ_ONCE(s->sink_suspend_pending))
		dev_err(dev, "resume: connector shutdown unconfirmed; PM vote retained\n");
	/* After a failed read, the poll queued below decides. */
	if (!read_failed)
		pmi8998_retry_charger_resume(s);
	mutex_lock(&s->lock);
	s->suspended = false;
	s->pm_prepared = false;
	mutex_unlock(&s->lock);
	mod_delayed_work(system_percpu_wq, &s->thermal_poll, 0);
}

static int qcom_usb_vbus_prepare(struct device *dev)
{
	struct pmi8998_vbus_safety *s = dev_get_drvdata(dev);
	int ret;

	if (!s || !s->moisture)
		return 0;
	mutex_lock(&s->lock);
	/* Source wake and powered peripheral protection are not validated yet.
	 * Reject before any device suspend callback can disturb Wi-Fi/display.
	 */
	if (!s->armed || s->sourcing || IS_ERR_OR_NULL(s->thermal)) {
		mutex_unlock(&s->lock);
		return -EBUSY;
	}
	s->suspended = true; /* also gates concurrent TCPM source enables */
	s->pm_prepared = true;
	mutex_unlock(&s->lock);
	cancel_delayed_work_sync(&s->thermal_poll);
	/*
	 * Only now: a poll that was already running would otherwise take this
	 * as a failed resume, resume the charger early and leave nothing to
	 * resume it after the real wakeup.
	 */
	WRITE_ONCE(s->charger_resume_pending, true);
	ret = z01r_charger_sleep(s, true);
	if (ret) {
		dev_err(dev, "cannot confirm safe suspend power state: %d\n", ret);
		/* A failing prepare callback does not receive complete. */
		qcom_usb_vbus_complete(dev);
	}
	return ret;
}

static int qcom_usb_vbus_suspend(struct device *dev)
{
	struct pmi8998_vbus_safety *s = dev_get_drvdata(dev);
	int ret = 0;

	if (!s || IS_ERR_OR_NULL(s->thermal))
		return 0;
	mutex_lock(&s->lock);
	if (s->moisture)
		ret = s->pm_prepared ? 0 : -EBUSY;
	else if (s->sourcing)
		ret = -EBUSY;
	else
		s->suspended = true;
	mutex_unlock(&s->lock);
	return ret;
}

static int qcom_usb_vbus_resume(struct device *dev)
{
	struct pmi8998_vbus_safety *s = dev_get_drvdata(dev);

	if (s && !s->moisture) {
		mutex_lock(&s->lock);
		s->suspended = false;
		mutex_unlock(&s->lock);
	}
	return 0;
}

static const struct dev_pm_ops qcom_usb_vbus_pm = {
	.prepare = qcom_usb_vbus_prepare,
	.complete = qcom_usb_vbus_complete,
	.suspend = qcom_usb_vbus_suspend,
	.resume = qcom_usb_vbus_resume,
	.freeze = qcom_usb_vbus_suspend,
	.thaw = qcom_usb_vbus_resume,
	.poweroff = qcom_usb_vbus_suspend,
	.restore = qcom_usb_vbus_resume,
};

static const struct of_device_id qcom_usb_vbus_regulator_match[] = {
	{ .compatible = "qcom,pm8150b-vbus-reg", .data = &pm8150b_data },
	{ .compatible = "qcom,pm4125-vbus-reg",  .data = &pm4125_data },
	{ .compatible = "qcom,pmi8998-vbus-reg", .data = &pmi8998_data },
	{ }
};
MODULE_DEVICE_TABLE(of, qcom_usb_vbus_regulator_match);

static struct platform_driver qcom_usb_vbus_regulator_driver = {
	.driver		= {
		.name	= "qcom-usb-vbus-regulator",
		.probe_type = PROBE_PREFER_ASYNCHRONOUS,
		.of_match_table = qcom_usb_vbus_regulator_match,
		.pm = pm_sleep_ptr(&qcom_usb_vbus_pm),
	},
	.probe		= qcom_usb_vbus_regulator_probe,
	.shutdown	= qcom_usb_vbus_shutdown,
	.remove		= qcom_usb_vbus_shutdown,
};
module_platform_driver(qcom_usb_vbus_regulator_driver);

MODULE_DESCRIPTION("Qualcomm USB vbus regulator driver");
MODULE_LICENSE("GPL");
