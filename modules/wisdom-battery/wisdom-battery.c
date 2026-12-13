// SPDX-License-Identifier: GPL-2.0
/*
 * Battery of the Galaxy Tab A 8.0 (SM-P205), read from the S2MU004 fuel gauge.
 *
 * The gauge counts by itself once S-Boot has set it up. This driver writes
 * nothing to it, and nothing to the charger next to it. Register layout and
 * conversions follow Samsung's s2mu004_fuelgauge.c, by way of the read-only
 * driver that ztOS carries for the Galaxy M20 (zrn-s2mu004-fg.c, GPL-2.0).
 */
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mod_devicetable.h>
#include <linux/power_supply.h>
#include <linux/unaligned.h>

#define FG_RVBAT	0x04	/* V, 13 fractional bits */
#define FG_RCUR_CC	0x06	/* A, 12 fractional bits, negative: charging */
#define FG_RSOC		0x08	/* state of charge, 14 fractional bits */

/* vendor battery data: 4200 mAh, charged to 4.3 V */
#define DESIGN_UAH	4200000
#define DESIGN_MAX_UV	4300000
/* vendor fuelgauge,capacity_max: the gauge's reading shown as full, 0.1 % */
#define FULL_PERMILLE	970

static int fg_read(struct i2c_client *client, u8 reg, u16 *val)
{
	u8 buf[2];
	int ret = i2c_smbus_read_i2c_block_data(client, reg, sizeof(buf), buf);

	if (ret < 0)
		return ret;
	if (ret != sizeof(buf))
		return -EIO;
	*val = get_unaligned_le16(buf);

	return 0;
}

static int fg_current(struct i2c_client *client, int *ua)
{
	u16 val;
	int ret = fg_read(client, FG_RCUR_CC, &val);

	if (!ret)
		*ua = -(int)((s64)(s16)val * 1000000 / 4096);

	return ret;
}

static int fg_capacity(struct i2c_client *client, int *percent)
{
	u16 val;
	int ret = fg_read(client, FG_RSOC, &val);

	/* A set sign bit means below empty. */
	if (!ret)
		*percent = clamp((s16)val * 1000 / 16384 * 100 / FULL_PERMILLE,
				 0, 100);

	return ret;
}

static int fg_get_property(struct power_supply *psy,
			   enum power_supply_property psp,
			   union power_supply_propval *val)
{
	static int status = POWER_SUPPLY_STATUS_NOT_CHARGING;
	struct i2c_client *client = power_supply_get_drvdata(psy);
	int ret = 0, ua, percent;
	u16 raw;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		ret = fg_current(client, &ua) ?: fg_capacity(client, &percent);
		if (ret)
			return ret;
		/*
		 * A computer's port gives about what the tablet uses, so the
		 * current swings around zero. Change only on a clear reading.
		 */
		if (ua > 60000)
			status = POWER_SUPPLY_STATUS_CHARGING;
		else if (ua < -60000)
			status = POWER_SUPPLY_STATUS_DISCHARGING;
		else if (percent >= 99)
			status = POWER_SUPPLY_STATUS_FULL;
		val->intval = status;
		break;
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = 1;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		ret = fg_read(client, FG_RVBAT, &raw);
		if (!ret)
			val->intval = (u64)raw * 1000000 >> 13;
		break;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		ret = fg_current(client, &val->intval);
		break;
	case POWER_SUPPLY_PROP_CAPACITY:
		ret = fg_capacity(client, &val->intval);
		break;
	case POWER_SUPPLY_PROP_CHARGE_NOW:
		ret = fg_capacity(client, &percent);
		if (!ret)
			val->intval = DESIGN_UAH / 100 * percent;
		break;
	case POWER_SUPPLY_PROP_CHARGE_FULL:
	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		val->intval = DESIGN_UAH;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX_DESIGN:
		val->intval = DESIGN_MAX_UV;
		break;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LION;
		break;
	case POWER_SUPPLY_PROP_SCOPE:
		val->intval = POWER_SUPPLY_SCOPE_SYSTEM;
		break;
	default:
		return -EINVAL;
	}

	return ret;
}

static const enum power_supply_property fg_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_CHARGE_NOW,
	POWER_SUPPLY_PROP_CHARGE_FULL,
	POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
	POWER_SUPPLY_PROP_VOLTAGE_MAX_DESIGN,
	POWER_SUPPLY_PROP_TECHNOLOGY,
	POWER_SUPPLY_PROP_SCOPE,
};

static const struct power_supply_desc fg_desc = {
	.name = "battery",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = fg_props,
	.num_properties = ARRAY_SIZE(fg_props),
	.get_property = fg_get_property,
};

static int fg_probe(struct i2c_client *client)
{
	struct power_supply_config cfg = {
		.drv_data = client,
		.fwnode = dev_fwnode(&client->dev),
	};
	struct power_supply *psy;
	int percent, ret;

	ret = fg_capacity(client, &percent);
	if (ret)
		return dev_err_probe(&client->dev, ret, "gauge does not answer\n");
	psy = devm_power_supply_register(&client->dev, &fg_desc, &cfg);
	if (IS_ERR(psy))
		return PTR_ERR(psy);
	dev_info(&client->dev, "battery at %d %%\n", percent);

	return 0;
}

static const struct of_device_id fg_of_match[] = {
	{ .compatible = "samsung,wisdom-s2mu004-fg" },
	{ }
};
MODULE_DEVICE_TABLE(of, fg_of_match);

static struct i2c_driver fg_driver = {
	.driver = {
		.name = "wisdom-battery",
		.of_match_table = fg_of_match,
	},
	.probe = fg_probe,
};
module_i2c_driver(fg_driver);

MODULE_DESCRIPTION("SM-P205 battery readings from the S2MU004 fuel gauge");
MODULE_LICENSE("GPL");
