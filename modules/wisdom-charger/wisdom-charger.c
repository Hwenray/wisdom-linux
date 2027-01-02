// SPDX-License-Identifier: GPL-2.0-only
/*
 * S2MU004 charger, OTG boost and USB role control for the Galaxy Tab A 8.0
 * S Pen (SM-P200 / SM-P205).
 *
 * Register layout, limits and every sequence below follow Samsung's
 * GPL-licensed drivers/battery_v2/s2mu004_charger.c from the vendor kernel.
 * Mainline has no Type-C/MUIC driver for this PMIC, so VBUS is polled and the
 * USB data role is changed by hand through this platform device's "role"
 * attribute. "role" = host enables the 5 V boost and moves DWC3 to host mode;
 * "role" = device disables the boost and lets the next poll start charging.
 *
 * The charger is the only part of the PMIC that is touched: no ADC read, no
 * thermal loop and no interrupt handlers. The 80 s watchdog is kicked by the
 * poll, so if the module goes away, charging stops by itself.
 */
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/property.h>
#include <linux/regmap.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/usb/role.h>
#include <linux/workqueue.h>

#define REG_CHG_STATUS0		0x0a
#define REG_CHG_STATUS1		0x0b
#define REG_CHG_CTRL0		0x10
#define REG_CHG_CTRL2		0x12
#define REG_CHG_CTRL4		0x14
#define REG_CHG_CTRL6		0x16
#define REG_CHG_CTRL7		0x17
#define REG_CHG_CTRL8		0x18
#define REG_CHG_CTRL9		0x19
#define REG_CHG_CTRL12		0x1c
#define REG_CHG_CTRL13		0x1d
#define REG_CHG_CTRL14		0x1e
#define REG_CHG_CTRL15		0x1f
#define REG_CHG_CTRL16		0x20
#define REG_CHG_CTRL17		0x21
#define REG_CHG_REV_ID		0x82
#define REG_MUIC_DEVICE_TYPE1	0x62
#define REG_MUIC_CHG_TYPE	0x68
#define REG_MUIC_BCD_RESCAN	0x6a
#define REG_OTG_MODE		0xae
#define REG_ANTI_BURN		0x96

#define CHG_MODE_MASK		0x0f
#define CHG_MODE_OFF		0
#define CHG_MODE_BUCK		1
#define CHG_MODE_CHARGE		3
#define CHG_MODE_OTG		6

/* Status0 CHGIN_STATUS field: non-zero means VBUS is present. */
#define CHGIN_MASK		0xe0

struct s2mu004_charger {
	struct device *dev;
	struct regmap *map;
	struct mutex lock;
	struct delayed_work poll;
	struct delayed_work pd_work;
	struct power_supply *psy;
	struct usb_role_switch *role_sw;
	struct i2c_adapter *ccic_ad;
	enum usb_role role;
	bool auto_role;
	u8 ccic_tries;
	u32 float_uv;
	u32 fast_ua;
	bool online;
	bool charging;
	bool vbus_on;
	bool stopping;
	unsigned int dev_id;
	u8 usb_type;
	u8 type_tries;
	u8 rp_level;
	u8 rp_tries;
	u8 pd_msg_id;
	u32 pd_ma;
	bool pd_done;
	bool pd_attached;
	u8 pd_hr_tries;
	unsigned long pd_attach_jiffies;
	unsigned long pd_hr_jiffies;
	unsigned long pd_last_src;
};

static int chg_update(struct s2mu004_charger *c, u8 reg, u8 mask, u8 val)
{
	return regmap_update_bits(c->map, reg, mask, val);
}

static int s2mu004_set_input_limit(struct s2mu004_charger *c,
				   unsigned int ma)
{
	u8 data;

	if (ma <= 100)
		data = 0x02;
	else if (ma >= 2500)
		data = 0x62;
	else
		data = (ma - 50) / 25;

	return chg_update(c, REG_CHG_CTRL2, 0x7f, data);
}

static int s2mu004_set_fast_charge(struct s2mu004_charger *c,
				   unsigned int ma)
{
	u8 data, cool;

	if (ma < 100)
		ma = 100;
	if (ma > 3150)
		ma = 3150;
	data = ma / 25 - 1;
	cool = min_t(u8, data, 0x11);

	return chg_update(c, REG_CHG_CTRL9, 0x7f, data) ?:
	       chg_update(c, REG_CHG_CTRL8, 0x7f, cool);
}

static int s2mu004_set_float_voltage(struct s2mu004_charger *c,
				     unsigned int mv)
{
	u8 data;

	if (mv < 3900)
		mv = 3900;
	if (mv > 4530)
		data = 0x3f;
	else
		data = (mv - 3900) / 10;

	return chg_update(c, REG_CHG_CTRL6, 0x3f, data);
}

static int s2mu004_charge_off(struct s2mu004_charger *c)
{
	int ret;

	msleep(30);
	ret = chg_update(c, REG_CHG_CTRL0, CHG_MODE_MASK, CHG_MODE_BUCK);
	if (ret)
		return ret;
	msleep(100);
	ret = chg_update(c, REG_ANTI_BURN, BIT(3), BIT(3));
	c->charging = false;
	return ret;
}

static int s2mu004_charge_on(struct s2mu004_charger *c)
{
	int ret;

	ret = chg_update(c, 0x30, 0x03, 0x03);
	if (ret)
		return ret;
	msleep(30);
	ret = chg_update(c, REG_CHG_CTRL0, CHG_MODE_MASK, CHG_MODE_CHARGE);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL16, 0x38, 0x07 << 3);
	if (ret)
		return ret;
	msleep(100);
	ret = chg_update(c, 0x30, 0x03, 0x01);
	if (ret)
		return ret;
	ret = chg_update(c, REG_ANTI_BURN, BIT(3), 0);
	if (ret)
		return ret;
	c->charging = true;
	return 0;
}

static void s2mu004_read_usb_type(struct s2mu004_charger *c)
{
	unsigned int type = 0;

	if (c->pd_done) {
		c->usb_type = POWER_SUPPLY_USB_TYPE_C;
		return;
	}

	if (regmap_read(c->map, REG_MUIC_DEVICE_TYPE1, &type))
		return;

	/* MUIC DEVICE_TYPE1: bit 6 dedicated charger, bit 5 CDP, bit 2 USB. */
	if (type & BIT(6))
		c->usb_type = POWER_SUPPLY_USB_TYPE_DCP;
	else if (type & BIT(5))
		c->usb_type = POWER_SUPPLY_USB_TYPE_CDP;
	else if (type & BIT(2))
		c->usb_type = POWER_SUPPLY_USB_TYPE_SDP;
	else
		c->usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
}

static unsigned int s2mu004_type_ma(struct s2mu004_charger *c)
{
	if (c->pd_done)
		return c->pd_ma;

	/* BC1.2: DCP and CDP may draw 1.5 A, an SDP only 0.5 A. */
	if (c->usb_type == POWER_SUPPLY_USB_TYPE_DCP ||
	    c->usb_type == POWER_SUPPLY_USB_TYPE_CDP)
		return 1500;

	return 500;
}

static int s2mu004_start_charging(struct s2mu004_charger *c)
{
	if (c->vbus_on || c->role == USB_ROLE_HOST)
		return 0;

	s2mu004_read_usb_type(c);
	c->type_tries = 0;

	return s2mu004_set_input_limit(c, s2mu004_type_ma(c)) ?:
	       s2mu004_charge_on(c);
}

static int s2mu004_boost_on(struct s2mu004_charger *c)
{
	int ret;

	ret = s2mu004_charge_off(c);
	if (ret)
		return ret;

	/* Non-factory bypass switch, 1.5 A OTG over-current protection. */
	chg_update(c, REG_CHG_CTRL7, 0x60, 0);
	chg_update(c, REG_CHG_CTRL4, 0x0c, 0x03 << 2);
	msleep(30);
	chg_update(c, REG_OTG_MODE, 0xf0, 0x00);
	ret = chg_update(c, REG_CHG_CTRL0, CHG_MODE_MASK, CHG_MODE_OTG);
	c->vbus_on = !ret;
	return ret;
}

static int s2mu004_boost_off(struct s2mu004_charger *c)
{
	int ret;

	ret = chg_update(c, REG_CHG_CTRL0, CHG_MODE_MASK, CHG_MODE_CHARGE);
	if (ret)
		return ret;
	ret = chg_update(c, REG_OTG_MODE, 0xf0, 0x80);
	c->vbus_on = false;
	return ret;
}

static int s2mu004_hw_init(struct s2mu004_charger *c)
{
	unsigned int rev = 0;
	int ret;

	ret = regmap_read(c->map, REG_CHG_REV_ID, &rev);
	if (ret)
		return ret;
	c->dev_id = (rev & 0xf0) >> 4;

	/* Poor-charger interrupt masked, self discharge off. */
	ret = chg_update(c, 0x32, 0x03, 0x03);
	if (ret)
		return ret;
	ret = chg_update(c, 0xb0, BIT(4), 0);
	if (ret)
		return ret;
	ret = regmap_write(c->map, 0x02, 0);
	if (ret)
		return ret;
	ret = regmap_write(c->map, 0x03, 0);
	if (ret)
		return ret;
	ret = chg_update(c, 0x76, BIT(7), BIT(7));
	if (ret)
		return ret;

	/* Top-off 90 min, watchdog 80 s, restart on watchdog timeout. */
	ret = chg_update(c, REG_CHG_CTRL17, 0x38, 0x06 << 3);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL14, BIT(0), 0);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL13, 0x03, 0x02);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL17, 0x07, 0x05);
	if (ret)
		return ret;

	/* IVR recovery on. */
	ret = chg_update(c, REG_CHG_CTRL13, BIT(5), BIT(5));
	if (ret)
		return ret;

	/* 1 MHz boost and 1 MHz buck oscillators, 1 s top-off debounce. */
	ret = chg_update(c, REG_CHG_CTRL15, 0xe0, 0x02 << 5);
	if (ret)
		return ret;
	ret = chg_update(c, 0xb2, 0xf0, 0);
	if (ret)
		return ret;
	ret = chg_update(c, 0xc0, 0xc0, 0xc0);
	if (ret)
		return ret;

	/* Minimum charging OCP, 1 MHz buck, automatic restart disabled. */
	ret = regmap_write(c->map, 0x29, 0x04);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL12, 0x07, 0x02);
	if (ret)
		return ret;
	ret = chg_update(c, REG_CHG_CTRL12, 0x38, 0x02 << 3);
	if (ret)
		return ret;
	return chg_update(c, REG_CHG_CTRL7, BIT(7), 0);
}

#define CCIC_ADDR		0x3c
#define CCIC_REG_MONITOR	0xb4
#define CCIC_ATTACH_MASK	0x02
#define CCIC_MONITOR_MASK	0x0e
#define CCIC_MONITOR_SOURCE	0x0a
#define CCIC_REG_PORT		0x18
#define CCIC_REG_SET_RP		0x1f
#define CCIC_REG_RPRD		0x27
#define CCIC_REG_CC12		0x28
#define CCIC_REG_MON1		0xb3
#define CCIC_MON_CC1_MASK	0x07
#define CCIC_MON_CC2_SHIFT	3
#define CCIC_MON_CC2_MASK	0x38
#define CCIC_REG_MSG_SEND	0x90
#define CCIC_REG_MSG_HDR_L	0x91
#define CCIC_REG_MSG_HDR_H	0x92
#define CCIC_REG_MSG_OBJ0	0x93
#define CCIC_REG_PLUG_CTRL_MSG	0x19
#define CCIC_MSG_DATA_ROLE_MASK	0x20
#define CCIC_REG_ETC		0xf7
#define CCIC_ETC_SOFT_RESET	0x02
#define CCIC_MSG_SEND_OP_MODE	0x02
#define CCIC_MSG_SEND_SEND_EN	0x01
#define CCIC_MSG_SEND_SOP_HARD_RESET	(0x5 << 2)
#define CCIC_PD_HARD_RESET_TRIES	3
#define CCIC_REG_INT_STATUS0	0xe0
#define CCIC_REG_INT_STATUS1	0xe1
#define CCIC_REG_INT_STATUS2	0xe2
#define CCIC_REG_INT_STATUS4	0xe4
#define CCIC_REG_INT_STATUS5	0xe5
#define CCIC_ACCEPT		BIT(0)
#define CCIC_GOODCRC		BIT(1)
#define CCIC_PSRDY		BIT(4)
#define CCIC_REJECT		BIT(5)
#define CCIC_SRC_CAP		BIT(5)
#define CCIC_WAKEUP		BIT(0)
#define CCIC_HARD_RESET		BIT(2)
#define CCIC_REG_ID_MONITOR	0xf8
#define CCIC_MONITOR_SINK	0x06
#define CCIC_PD_MSG_SRCCAP	1
#define CCIC_PD_MSG_REQUEST	2
#define CCIC_FSM_MANUAL_MASK	0x0f
#define CCIC_FSM_ATTACHED_SNK	0x02
#define CCIC_FSM_MANUAL_EN	0x04
#define CCIC_THRESH_685MV	20
#define CCIC_THRESH_1328MV	35
#define CCIC_THRESH_2057MV	52
#define CCIC_USBPD_RD		0x02
#define CCIC_USBPD_RA		0x04
#define CCIC_RP_LEVEL_DEFAULT	1
#define CCIC_RP_LEVEL_2		2
#define CCIC_RP_LEVEL_3		3

static int s2mu004_ccic_read_reg(struct s2mu004_charger *c, u8 reg, u8 *val)
{
	union i2c_smbus_data data;
	int ret;

	if (!c->ccic_ad)
		return -ENODEV;
	ret = i2c_smbus_xfer(c->ccic_ad, CCIC_ADDR, 0, I2C_SMBUS_READ, reg,
			     I2C_SMBUS_BYTE_DATA, &data);
	if (ret)
		return ret;
	*val = data.byte;
	return 0;
}

static int s2mu004_ccic_write_reg(struct s2mu004_charger *c, u8 reg, u8 val)
{
	union i2c_smbus_data data;

	if (!c->ccic_ad)
		return -ENODEV;
	data.byte = val;
	return i2c_smbus_xfer(c->ccic_ad, CCIC_ADDR, 0, I2C_SMBUS_WRITE, reg,
			      I2C_SMBUS_BYTE_DATA, &data);
}

static int s2mu004_ccic_read(struct s2mu004_charger *c, u8 *val)
{
	return s2mu004_ccic_read_reg(c, CCIC_REG_MONITOR, val);
}

/*
 * The vendor CCIC driver tells the Type-C source's advertised current by
 * comparing the CC voltage against two thresholds.  LEVEL_DEFAULT means a
 * 500 mA source, LEVEL_2 1.5 A and LEVEL_3 3 A.  The registers are put back
 * afterwards so the CCIC's own attach state machine keeps running.
 */
static int s2mu004_ccic_measure_rp(struct s2mu004_charger *c, u8 *level)
{
	u8 cc12 = 0, rprd = 0, setrp = 0, port = 0, val;
	u8 cc1, cc2;
	int ret;

	*level = 0;
	ret = s2mu004_ccic_read_reg(c, CCIC_REG_CC12, &cc12);
	if (ret)
		return ret;
	ret = s2mu004_ccic_read_reg(c, CCIC_REG_RPRD, &rprd);
	if (ret)
		return ret;
	ret = s2mu004_ccic_read_reg(c, CCIC_REG_SET_RP, &setrp);
	if (ret)
		return ret;
	ret = s2mu004_ccic_read_reg(c, CCIC_REG_PORT, &port);
	if (ret)
		return ret;

	ret = s2mu004_ccic_write_reg(c, CCIC_REG_CC12,
				     (cc12 & ~CCIC_FSM_MANUAL_MASK) |
				     CCIC_FSM_ATTACHED_SNK);
	if (ret)
		goto restore;
	ret = s2mu004_ccic_write_reg(c, CCIC_REG_RPRD,
				     rprd | CCIC_FSM_MANUAL_EN);
	if (ret)
		goto restore;
	ret = s2mu004_ccic_write_reg(c, CCIC_REG_SET_RP, CCIC_THRESH_1328MV);
	if (ret)
		goto restore;
	msleep(20);
	ret = s2mu004_ccic_read_reg(c, CCIC_REG_MON1, &val);
	if (ret)
		goto restore;
	cc1 = val & CCIC_MON_CC1_MASK;
	cc2 = (val & CCIC_MON_CC2_MASK) >> CCIC_MON_CC2_SHIFT;
	if (cc1 == CCIC_USBPD_RA && cc2 == CCIC_USBPD_RA) {
		*level = CCIC_RP_LEVEL_3;
	} else {
		ret = s2mu004_ccic_write_reg(c, CCIC_REG_SET_RP,
					     CCIC_THRESH_685MV);
		if (ret)
			goto restore;
		msleep(20);
		ret = s2mu004_ccic_read_reg(c, CCIC_REG_MON1, &val);
		if (ret)
			goto restore;
		cc1 = val & CCIC_MON_CC1_MASK;
		cc2 = (val & CCIC_MON_CC2_MASK) >> CCIC_MON_CC2_SHIFT;
		if (cc1 == CCIC_USBPD_RD || cc2 == CCIC_USBPD_RD)
			*level = CCIC_RP_LEVEL_DEFAULT;
		else
			*level = CCIC_RP_LEVEL_2;
	}
restore:
	s2mu004_ccic_write_reg(c, CCIC_REG_SET_RP, setrp);
	msleep(20);
	s2mu004_ccic_write_reg(c, CCIC_REG_CC12, cc12);
	s2mu004_ccic_write_reg(c, CCIC_REG_RPRD, rprd);
	s2mu004_ccic_write_reg(c, CCIC_REG_PORT, port);
	return ret;
}

static unsigned int s2mu004_rp_ma(u8 level)
{
	switch (level) {
	case CCIC_RP_LEVEL_3:
		return 2500;
	case CCIC_RP_LEVEL_2:
		return 1500;
	default:
		return 500;
	}
}

static struct i2c_adapter *s2mu004_find_ccic(struct device *dev)
{
	int i;

	for (i = 0; i < 32; i++) {
		struct i2c_adapter *ad = i2c_get_adapter(i);
		union i2c_smbus_data data;
		int ret;

		if (!ad)
			continue;
		ret = i2c_smbus_xfer(ad, CCIC_ADDR, 0, I2C_SMBUS_READ,
				     CCIC_REG_MONITOR, I2C_SMBUS_BYTE_DATA,
				     &data);
		if (!ret) {
			dev_info(dev, "CCIC found on i2c-%d (monitor 0x%02x)\n",
				 i, data.byte);
			return ad;
		}
		i2c_put_adapter(ad);
	}
	return NULL;
}

static int s2mu004_ccic_read32(struct s2mu004_charger *c, u8 reg, u32 *val)
{
	u8 b[4];
	int i, ret;

	for (i = 0; i < 4; i++) {
		ret = s2mu004_ccic_read_reg(c, reg + i, &b[i]);
		if (ret)
			return ret;
	}
	*val = (u32)b[0] | ((u32)b[1] << 8) |
	       ((u32)b[2] << 16) | ((u32)b[3] << 24);
	return 0;
}

/*
 * The charger is a USB-C PD source: it advertises Source_Capabilities and
 * hard-resets VBUS over and over until the sink answers with a Request.
 * Without a Request it never stays in the charging state, which looks like
 * a charger that cannot even supply 500 mA.  The CCIC handles packet
 * framing and GoodCRC; the sink only has to read the latched
 * Source_Capabilities and ask for the fixed 5 V PDO.
 */
static int s2mu004_ccic_pd(struct s2mu004_charger *c)
{
	u8 mon, st0, st1, st2, st4, st5, l, h, idm;
	u16 hdr, rh;
	u32 pdo, req;
	unsigned int n, i, ma = 0;
	int ret, changed = 0;

	ret = s2mu004_ccic_read_reg(c, CCIC_REG_MONITOR, &mon);
	if (ret)
		return ret;
	if (!(mon & CCIC_ATTACH_MASK) ||
	    (mon & CCIC_MONITOR_MASK) != CCIC_MONITOR_SINK) {
		if (c->pd_done || c->pd_ma) {
			c->pd_done = false;
			c->pd_ma = 0;
			changed = 1;
		}
		c->pd_msg_id = 0;
		return changed;
	}

	/* The status registers are cleared by reading them. */
	ret  = s2mu004_ccic_read_reg(c, CCIC_REG_INT_STATUS0, &st0);
	ret |= s2mu004_ccic_read_reg(c, CCIC_REG_INT_STATUS1, &st1);
	ret |= s2mu004_ccic_read_reg(c, CCIC_REG_INT_STATUS2, &st2);
	ret |= s2mu004_ccic_read_reg(c, CCIC_REG_INT_STATUS4, &st4);
	ret |= s2mu004_ccic_read_reg(c, CCIC_REG_INT_STATUS5, &st5);
	if (ret)
		return changed;
	if (st0 | st1 | (st2 & ~CCIC_WAKEUP) | st4 | st5)
		dev_info(c->dev,
			 "PD status e0=%02x e1=%02x e2=%02x e4=%02x e5=%02x\n",
			 st0, st1, st2, st4, st5);

	if (st5 & CCIC_HARD_RESET) {
		c->pd_msg_id = 0;
		c->pd_ma = 0;
		if (c->pd_done) {
			c->pd_done = false;
			changed = 1;
		}
	}
	if (st1 & CCIC_REJECT) {
		dev_info(c->dev, "PD Request rejected\n");
		c->pd_ma = 0;
	}

	/* PS_RDY means the source accepted our Request; use its current. */
	if ((st1 & CCIC_PSRDY) && c->pd_ma && !c->pd_done) {
		c->pd_done = true;
		c->usb_type = POWER_SUPPLY_USB_TYPE_C;
		s2mu004_set_input_limit(c, c->pd_ma);
		/* PD attach can drop CTRL9 back to the cool-charging current;
		 * re-apply the requested fast-charge current as well. */
		s2mu004_set_fast_charge(c, c->fast_ua / 1000);
		dev_info(c->dev, "PD PS_RDY, input limit %u mA\n", c->pd_ma);
		return 1;
	}

	/* Answer only a *fresh* Source_Capabilities.  A Request sent on a
	 * stale latch (before the new Source_Cap arrives) gets GoodCRC but
	 * no Accept, and the source hard-resets VBUS a moment later. */
	if (!(st2 & CCIC_SRC_CAP))
		return changed;

	c->pd_last_src = jiffies;

	if (s2mu004_ccic_read_reg(c, CCIC_REG_MSG_HDR_L, &l) ||
	    s2mu004_ccic_read_reg(c, CCIC_REG_MSG_HDR_H, &h))
		return changed;
	hdr = (u16)l | ((u16)h << 8);
	if ((hdr & 0x1f) != CCIC_PD_MSG_SRCCAP)
		return changed;

	n = (hdr >> 12) & 0x7;
	for (i = 0; i < n && i < 7; i++) {
		if (s2mu004_ccic_read32(c, CCIC_REG_MSG_OBJ0 + 4 * i, &pdo))
			continue;
		if ((pdo >> 30) != 0)	/* fixed supply PDOs only */
			continue;
		if (((pdo >> 10) & 0x3ff) != 100 || !(pdo & 0x3ff))
			continue;	/* 100 * 50 mV = 5 V */
		ma = (pdo & 0x3ff) * 10;	/* 10 mA units */
		break;
	}
	if (!ma)
		return changed;
	if (ma > 3000)
		ma = 3000;

	/* Request: object_position 1, no suspend, comm capable, operating
	 * current = operating and maximum current. */
	req = BIT(28) | BIT(25) | BIT(24) |
	      (((ma / 10) & 0x3ff) << 10) | ((ma / 10) & 0x3ff);
	/* The CCIC owns the MessageID counter; the vendor driver reads it
	 * from ID_MONITOR before building every message header. */
	if (s2mu004_ccic_read_reg(c, CCIC_REG_ID_MONITOR, &idm))
		idm = c->pd_msg_id;
	rh = (1 << 12) | ((idm & 0x7) << 9) | (2 << 6) | CCIC_PD_MSG_REQUEST;

	if (s2mu004_ccic_write_reg(c, CCIC_REG_MSG_HDR_L, rh & 0xff) ||
	    s2mu004_ccic_write_reg(c, CCIC_REG_MSG_HDR_H, rh >> 8) ||
	    s2mu004_ccic_write_reg(c, CCIC_REG_MSG_OBJ0 + 0, req & 0xff) ||
	    s2mu004_ccic_write_reg(c, CCIC_REG_MSG_OBJ0 + 1, (req >> 8) & 0xff) ||
	    s2mu004_ccic_write_reg(c, CCIC_REG_MSG_OBJ0 + 2, (req >> 16) & 0xff) ||
	    s2mu004_ccic_write_reg(c, CCIC_REG_MSG_OBJ0 + 3, (req >> 24) & 0xff))
		return changed;

	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, 0x03);
	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, 0x02);
	c->pd_msg_id = (idm + 1) & 0x7;
	c->pd_ma = ma;
	c->pd_done = false;
	dev_info(c->dev,
		 "PD Request sent: %u mA (src hdr 0x%04x, e0=%02x e2=%02x e5=%02x)\n",
		 ma, hdr, st0, st2, st5);
	return changed;
}

/*
 * A PD source that was already connected at boot has finished its
 * Source_Capabilities retries long before this module is loaded, so the sink
 * has to restart the contract itself.  A Hard Reset sent as the sink makes
 * the source re-advertise its capabilities, which the normal handshake in
 * s2mu004_ccic_pd() then answers.  Sequence matches the vendor hard_reset().
 */
static void s2mu004_ccic_send_hard_reset(struct s2mu004_charger *c)
{
	u8 v = CCIC_MSG_SEND_OP_MODE | CCIC_MSG_SEND_SOP_HARD_RESET;
	u8 plug = 0;

	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, v);
	udelay(5);
	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, v | CCIC_MSG_SEND_SEND_EN);
	udelay(1);
	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, CCIC_MSG_SEND_OP_MODE);
	udelay(1);
	s2mu004_ccic_write_reg(c, CCIC_REG_MSG_SEND, 0);
	/* Protocol engine reset; make sure the data role is still UFP. */
	s2mu004_ccic_write_reg(c, CCIC_REG_ETC, CCIC_ETC_SOFT_RESET);
	s2mu004_ccic_write_reg(c, CCIC_REG_ETC, 0);
	if (!s2mu004_ccic_read_reg(c, CCIC_REG_PLUG_CTRL_MSG, &plug)) {
		plug &= ~CCIC_MSG_DATA_ROLE_MASK;
		s2mu004_ccic_write_reg(c, CCIC_REG_PLUG_CTRL_MSG, plug);
	}
}

/*
 * PD needs a fast poll: the source only waits tSenderResponse (~25 ms) for
 * our Request after it sends Source_Capabilities, then it retries and
 * finally hard-resets.  The 2 s charger poll is far too slow for that, so
 * the handshake runs from its own short-interval worker.
 */
static void s2mu004_pd_work(struct work_struct *work)
{
	struct s2mu004_charger *c = container_of(work, struct s2mu004_charger,
						 pd_work.work);
	unsigned long delay = 200;
	bool changed = false;
	u8 mon = 0;
	int ret;

	mutex_lock(&c->lock);
	if (c->stopping) {
		mutex_unlock(&c->lock);
		return;
	}

	if (!c->ccic_ad) {
		delay = 500;
		goto resched;
	}

	ret = s2mu004_ccic_read_reg(c, CCIC_REG_MONITOR, &mon);
	if (ret)
		goto resched;

	if (c->role != USB_ROLE_HOST && (mon & CCIC_ATTACH_MASK) &&
	    (mon & CCIC_MONITOR_MASK) == CCIC_MONITOR_SINK) {
		u8 lvl = 0;

		if (!c->pd_attached) {
			c->pd_attached = true;
			c->pd_attach_jiffies = jiffies;
			c->pd_last_src = jiffies - msecs_to_jiffies(1000);
			c->pd_hr_tries = 0;
			c->pd_hr_jiffies = 0;
		}
		if (s2mu004_ccic_pd(c) > 0)
			changed = true;

		/*
		 * Attached at boot with no fresh Source_Capabilities: kick the
		 * source with a sink Hard Reset and let it advertise again.
		 * Skip this when the slow Rp probe already identified a plain
		 * 500 mA Type-C source: it has no PD to restart, and three Hard
		 * Resets only cycle VBUS and make the port look unstable.
		 */
		if (!c->pd_done && !c->pd_ma && !c->rp_level &&
		    c->pd_hr_tries < CCIC_PD_HARD_RESET_TRIES &&
		    time_after(jiffies,
			       c->pd_attach_jiffies + msecs_to_jiffies(2000)) &&
		    time_after(jiffies,
			       c->pd_hr_jiffies + msecs_to_jiffies(1500))) {
			c->pd_hr_tries++;
			c->pd_hr_jiffies = jiffies;
			s2mu004_ccic_send_hard_reset(c);
			dev_info(c->dev,
				 "PD sink attached without contract, sent Hard Reset (%u/%u)\n",
				 c->pd_hr_tries, CCIC_PD_HARD_RESET_TRIES);
		}
		delay = c->pd_done ? 200 : 10;

		/* A non-PD source still advertises its current through Rp.
		 * Give the PD exchange a head start so the slow Rp
		 * measurement (msleeps while holding c->lock) does not
		 * hold up the 25 ms Request window. */
		if (!c->pd_ma && !c->pd_done && !c->rp_level &&
		    c->rp_tries < 5 &&
		    time_after(jiffies,
			       c->pd_attach_jiffies + msecs_to_jiffies(1000)) &&
		    time_after(jiffies,
			       c->pd_last_src + msecs_to_jiffies(1000))) {
			c->rp_tries++;
			if (!s2mu004_ccic_measure_rp(c, &lvl) && lvl) {
				c->rp_level = lvl;
				s2mu004_set_input_limit(c, s2mu004_rp_ma(lvl));
				changed = true;
			}
		}
	} else if (c->pd_attached) {
		c->pd_attached = false;
		c->pd_last_src = 0;
		c->pd_hr_tries = 0;
		if (c->pd_done || c->pd_ma) {
			c->pd_done = false;
			c->pd_ma = 0;
			changed = true;
		}
	}

resched:
	if (!c->stopping)
		schedule_delayed_work(&c->pd_work, msecs_to_jiffies(delay));
	mutex_unlock(&c->lock);
	if (changed && c->psy)
		power_supply_changed(c->psy);
}

static int s2mu004_set_role(struct s2mu004_charger *c, bool host)
{
	int ret;

	if (host) {
		if (!c->role_sw)
			return -ENODEV;
		if (c->role == USB_ROLE_HOST)
			return 0;
		ret = s2mu004_boost_on(c);
		if (ret)
			return ret;
		ret = usb_role_switch_set_role(c->role_sw, USB_ROLE_HOST);
		if (ret) {
			s2mu004_boost_off(c);
			return ret;
		}
		c->role = USB_ROLE_HOST;
		c->online = false;
	} else {
		if (c->role == USB_ROLE_DEVICE)
			return 0;
		ret = s2mu004_boost_off(c);
		if (ret)
			return ret;
		if (c->role_sw)
			usb_role_switch_set_role(c->role_sw, USB_ROLE_DEVICE);
		c->role = USB_ROLE_DEVICE;
	}
	return 0;
}

static void s2mu004_poll(struct work_struct *work)
{
	struct s2mu004_charger *c = container_of(to_delayed_work(work),
						 struct s2mu004_charger, poll);
	unsigned int st0 = 0, st1 = 0, ctrl13 = 0;
	bool online, changed = false;
	bool toggle = false;
	int ret;

	mutex_lock(&c->lock);
	if (c->stopping)
		goto out;

	if (!c->ccic_ad && c->ccic_tries < 15) {
		c->ccic_tries++;
		c->ccic_ad = s2mu004_find_ccic(c->dev);
	}

	if (c->auto_role) {
		u8 v;

		if (!s2mu004_ccic_read(c, &v)) {
			bool want_host = (v & CCIC_ATTACH_MASK) &&
					 ((v & CCIC_MONITOR_MASK) ==
					  CCIC_MONITOR_SOURCE);

			if (want_host != (c->role == USB_ROLE_HOST)) {
				ret = s2mu004_set_role(c, want_host);
				if (ret)
					dev_warn_ratelimited(c->dev,
							     "role switch failed: %d\n",
							     ret);
				else
					changed = true;
			}
		}
	}

	ret = regmap_read(c->map, REG_CHG_STATUS0, &st0);
	online = !ret && (st0 & CHGIN_MASK) && !c->vbus_on &&
		 c->role != USB_ROLE_HOST;

	if (online != c->online) {
		c->online = online;
		if (online)
			ret = s2mu004_start_charging(c);
		else
			ret = s2mu004_charge_off(c);
		if (ret)
			dev_warn_ratelimited(c->dev,
					     "charger switch failed: %d\n", ret);
		changed = true;
	}

	if (online) {
		u8 old_type = c->usb_type;

		s2mu004_read_usb_type(c);
		if (c->usb_type == POWER_SUPPLY_USB_TYPE_UNKNOWN &&
		    c->type_tries < 4) {
			regmap_update_bits(c->map, REG_MUIC_BCD_RESCAN,
					   BIT(0), BIT(0));
			c->type_tries++;
		}
		if (c->usb_type != old_type) {
			s2mu004_set_input_limit(c, s2mu004_type_ma(c));
			changed = true;
		}
	} else if (c->usb_type != POWER_SUPPLY_USB_TYPE_UNKNOWN) {
		c->usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		changed = true;
	}

	if (!online && c->rp_level) {
		c->rp_level = 0;
		c->rp_tries = 0;
		changed = true;
	}
	if (!online && c->pd_done) {
		c->pd_done = false;
		c->pd_ma = 0;
		changed = true;
	}

	/* Keep the 80 s watchdog happy and recover from a watchdog reset. */
	ret = regmap_read(c->map, REG_CHG_CTRL13, &ctrl13);
	if (!ret && !(ctrl13 & BIT(1))) {
		chg_update(c, REG_CHG_CTRL14, BIT(0), 0);
		chg_update(c, REG_CHG_CTRL13, 0x03, 0x02);
	}
	ret = chg_update(c, REG_CHG_CTRL14, BIT(0), BIT(0));
	if (!ret) {
		ret = regmap_read(c->map, REG_CHG_STATUS1, &st1);
		if (!ret) {
			unsigned int fault = (st1 & 0x78) >> 3;

			if ((fault == 3 || fault == 4) && c->online &&
			    c->charging)
				toggle = true;
		}
	}

	if (toggle && !c->vbus_on) {
		s2mu004_charge_off(c);
		if (s2mu004_charge_on(c))
			dev_warn_ratelimited(c->dev,
					     "charger restart failed\n");
		changed = true;
	}

out:
	mutex_unlock(&c->lock);
	if (changed && c->psy)
		power_supply_changed(c->psy);
	schedule_delayed_work(&c->poll, msecs_to_jiffies(2000));
}

static int s2mu004_get_property(struct power_supply *psy,
				enum power_supply_property psp,
				union power_supply_propval *val)
{
	struct s2mu004_charger *c = power_supply_get_drvdata(psy);
	unsigned int reg = 0;
	int ret;

	switch (psp) {
	case POWER_SUPPLY_PROP_PRESENT:
		val->intval = 1;
		return 0;
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = c->online && !c->vbus_on;
		return 0;
	case POWER_SUPPLY_PROP_STATUS:
		if (!c->online || c->vbus_on)
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
		else if (c->charging)
			val->intval = POWER_SUPPLY_STATUS_CHARGING;
		else
			val->intval = POWER_SUPPLY_STATUS_NOT_CHARGING;
		return 0;
	case POWER_SUPPLY_PROP_HEALTH:
		ret = regmap_read(c->map, REG_CHG_STATUS1, &reg);
		if (ret)
			return ret;
		reg = (reg & 0x78) >> 3;
		if (reg == 5 || reg == 6)
			val->intval = POWER_SUPPLY_HEALTH_OVERHEAT;
		else
			val->intval = POWER_SUPPLY_HEALTH_GOOD;
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_TYPE:
		if (c->rp_level == CCIC_RP_LEVEL_2 ||
		    c->rp_level == CCIC_RP_LEVEL_3 ||
		    c->pd_done ||
		    c->usb_type == POWER_SUPPLY_USB_TYPE_DCP ||
		    c->usb_type == POWER_SUPPLY_USB_TYPE_CDP)
			val->intval = POWER_SUPPLY_CHARGE_TYPE_FAST;
		else if (c->rp_level == CCIC_RP_LEVEL_DEFAULT ||
			 c->usb_type == POWER_SUPPLY_USB_TYPE_SDP)
			val->intval = POWER_SUPPLY_CHARGE_TYPE_STANDARD;
		else
			val->intval = POWER_SUPPLY_CHARGE_TYPE_UNKNOWN;
		return 0;
	case POWER_SUPPLY_PROP_USB_TYPE:
		if (c->rp_level || c->pd_done)
			val->intval = POWER_SUPPLY_USB_TYPE_C;
		else
			val->intval = c->usb_type;
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		ret = regmap_read(c->map, REG_CHG_CTRL6, &reg);
		if (ret)
			return ret;
		val->intval = (3900 + (reg & 0x3f) * 10) * 1000;
		return 0;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX:
		ret = regmap_read(c->map, REG_CHG_CTRL9, &reg);
		if (ret)
			return ret;
		val->intval = ((reg & 0x7f) + 1) * 25000;
		return 0;
	case POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT:
		ret = regmap_read(c->map, REG_CHG_CTRL2, &reg);
		if (ret)
			return ret;
		reg &= 0x7f;
		if (reg <= 0x02)
			val->intval = 100000;
		else if (reg >= 0x62)
			val->intval = 2500000;
		else
			val->intval = (reg * 25 + 50) * 1000;
		return 0;
	case POWER_SUPPLY_PROP_MODEL_NAME:
		val->strval = "s2mu004-charger";
		return 0;
	default:
		return -EINVAL;
	}
}

static int s2mu004_set_property(struct power_supply *psy,
				enum power_supply_property psp,
				const union power_supply_propval *val)
{
	struct s2mu004_charger *c = power_supply_get_drvdata(psy);
	int ret = -EINVAL;

	mutex_lock(&c->lock);
	switch (psp) {
	case POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT:
		if (val->intval >= 100000 && val->intval <= 2500000)
			ret = s2mu004_set_input_limit(c, val->intval / 1000);
		break;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX:
		if (val->intval >= 100000 && val->intval <= 3150000)
			ret = s2mu004_set_fast_charge(c, val->intval / 1000);
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		if (val->intval >= 3900000 && val->intval <= 4530000)
			ret = s2mu004_set_float_voltage(c,
							val->intval / 1000);
		break;
	default:
		break;
	}
	mutex_unlock(&c->lock);
	return ret;
}

static int s2mu004_is_writeable(struct power_supply *psy,
				enum power_supply_property psp)
{
	switch (psp) {
	case POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT:
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX:
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		return 1;
	default:
		return 0;
	}
}

static const enum power_supply_property s2mu004_props[] = {
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_CHARGE_TYPE,
	POWER_SUPPLY_PROP_USB_TYPE,
	POWER_SUPPLY_PROP_VOLTAGE_MAX,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT_MAX,
	POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT,
	POWER_SUPPLY_PROP_MODEL_NAME,
};

static const struct power_supply_desc s2mu004_psy_desc = {
	.name			= "s2mu004-charger",
	.type			= POWER_SUPPLY_TYPE_USB,
	.usb_types		= (1 << POWER_SUPPLY_USB_TYPE_SDP) |
				  (1 << POWER_SUPPLY_USB_TYPE_CDP) |
				  (1 << POWER_SUPPLY_USB_TYPE_DCP) |
				  (1 << POWER_SUPPLY_USB_TYPE_C) |
				  (1 << POWER_SUPPLY_USB_TYPE_UNKNOWN),
	.charge_types		= (1 << POWER_SUPPLY_CHARGE_TYPE_UNKNOWN) |
				  (1 << POWER_SUPPLY_CHARGE_TYPE_NONE) |
				  (1 << POWER_SUPPLY_CHARGE_TYPE_TRICKLE) |
				  (1 << POWER_SUPPLY_CHARGE_TYPE_FAST) |
				  (1 << POWER_SUPPLY_CHARGE_TYPE_STANDARD),
	.properties		= s2mu004_props,
	.num_properties		= ARRAY_SIZE(s2mu004_props),
	.get_property		= s2mu004_get_property,
	.set_property		= s2mu004_set_property,
	.property_is_writeable	= s2mu004_is_writeable,
};

static ssize_t role_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);

	if (c->auto_role)
		return sysfs_emit(buf, "auto\n");
	return sysfs_emit(buf, "%s\n",
			  c->role == USB_ROLE_HOST ? "host" : "device");
}

static ssize_t role_store(struct device *dev, struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);
	bool host;
	int ret = 0;

	if (sysfs_streq(buf, "auto")) {
		mutex_lock(&c->lock);
		c->auto_role = true;
		mutex_unlock(&c->lock);
		schedule_delayed_work(&c->poll, 0);
		return count;
	}
	if (sysfs_streq(buf, "host"))
		host = true;
	else if (sysfs_streq(buf, "device"))
		host = false;
	else
		return -EINVAL;

	mutex_lock(&c->lock);
	c->auto_role = false;
	ret = s2mu004_set_role(c, host);
	mutex_unlock(&c->lock);
	if (!ret && c->psy)
		power_supply_changed(c->psy);
	return ret ? ret : count;
}

static DEVICE_ATTR_RW(role);

static ssize_t vbus_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", c->vbus_on);
}

static ssize_t vbus_store(struct device *dev, struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);
	bool on;
	int ret = 0;

	if (kstrtobool(buf, &on))
		return -EINVAL;

	mutex_lock(&c->lock);
	if (on != c->vbus_on) {
		if (on)
			ret = s2mu004_boost_on(c);
		else
			ret = s2mu004_boost_off(c);
		c->online = false;
	}
	mutex_unlock(&c->lock);
	if (!ret && c->psy)
		power_supply_changed(c->psy);
	return ret ? ret : count;
}

static DEVICE_ATTR_RW(vbus);

static ssize_t regs_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);
	static const u8 regs[] = { 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x68,
				   0x69, 0x6a, 0x0a, 0x0b, 0x10, 0x12, 0x16, 0x19 };
	unsigned int v;
	int i, n = 0;

	mutex_lock(&c->lock);
	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		if (regmap_read(c->map, regs[i], &v))
			v = 0x100;
		n += sysfs_emit_at(buf, n, "0x%02x=0x%02x ", regs[i], v);
	}
	n += sysfs_emit_at(buf, n, "usb_type=%u tries=%u rp=%u rptries=%u\n",
			   c->usb_type, c->type_tries, c->rp_level,
			   c->rp_tries);
	mutex_unlock(&c->lock);
	return n;
}

static DEVICE_ATTR_RO(regs);

static ssize_t rescan_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	struct s2mu004_charger *c = dev_get_drvdata(dev);
	int ret;

	mutex_lock(&c->lock);
	ret = chg_update(c, REG_MUIC_BCD_RESCAN, BIT(0), BIT(0));
	c->type_tries = 0;
	mutex_unlock(&c->lock);
	return ret ? ret : count;
}

static DEVICE_ATTR_WO(rescan);

static struct attribute *s2mu004_attrs[] = {
	&dev_attr_role.attr,
	&dev_attr_vbus.attr,
	&dev_attr_regs.attr,
	&dev_attr_rescan.attr,
	NULL,
};

static const struct attribute_group s2mu004_group = {
	.attrs = s2mu004_attrs,
};

static int s2mu004_charger_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct s2mu004_charger *c;
	struct power_supply_config cfg = {};
	struct fwnode_handle *conn;
	int ret;

	c = devm_kzalloc(dev, sizeof(*c), GFP_KERNEL);
	if (!c)
		return -ENOMEM;

	c->dev = dev;
	c->role = USB_ROLE_DEVICE;
	mutex_init(&c->lock);
	INIT_DELAYED_WORK(&c->poll, s2mu004_poll);
	INIT_DELAYED_WORK(&c->pd_work, s2mu004_pd_work);
	platform_set_drvdata(pdev, c);

	c->map = dev_get_regmap(dev->parent, NULL);
	if (!c->map)
		return -ENODEV;

	conn = device_get_named_child_node(dev, "connector");
	if (!conn) {
		dev_dbg(dev, "no connector node, host mode unavailable\n");
	} else {
		struct usb_role_switch *sw = fwnode_usb_role_switch_get(conn);

		fwnode_handle_put(conn);
		if (IS_ERR(sw))
			return dev_err_probe(dev, PTR_ERR(sw),
					     "USB role switch not found\n");
		if (sw)
			c->role_sw = sw;
	}

	c->ccic_ad = s2mu004_find_ccic(dev);
	if (c->ccic_ad)
		dev_info(dev, "CCIC found; USB role is driven from userspace\n");
	else
		dev_info(dev, "CCIC not ready yet, will be probed from the poll\n");

	if (device_property_read_u32(dev, "samsung,float-voltage-microvolt",
				     &c->float_uv))
		c->float_uv = 4300000;
	if (device_property_read_u32(dev, "samsung,fast-charge-current-microamp",
				     &c->fast_ua))
		c->fast_ua = 1800000;

	ret = s2mu004_hw_init(c);
	if (ret)
		return dev_err_probe(dev, ret, "charger init failed\n");

	ret = s2mu004_set_float_voltage(c, c->float_uv / 1000);
	if (ret)
		return ret;
	ret = s2mu004_set_fast_charge(c, c->fast_ua / 1000);
	if (ret)
		return ret;
	ret = s2mu004_set_input_limit(c, 500);
	if (ret)
		return ret;

	cfg.drv_data = c;
	c->psy = devm_power_supply_register(dev, &s2mu004_psy_desc, &cfg);
	if (IS_ERR(c->psy))
		return PTR_ERR(c->psy);

	ret = devm_device_add_group(dev, &s2mu004_group);
	if (ret)
		return ret;

	schedule_delayed_work(&c->poll, msecs_to_jiffies(500));
	schedule_delayed_work(&c->pd_work, msecs_to_jiffies(200));
	dev_info(dev, "S2MU004 charger ready (rev %u)\n", c->dev_id);
	return 0;
}

static void s2mu004_charger_remove(struct platform_device *pdev)
{
	struct s2mu004_charger *c = platform_get_drvdata(pdev);

	mutex_lock(&c->lock);
	c->stopping = true;
	mutex_unlock(&c->lock);
	cancel_delayed_work_sync(&c->poll);
	cancel_delayed_work_sync(&c->pd_work);

	mutex_lock(&c->lock);
	if (c->vbus_on)
		s2mu004_boost_off(c);
	else
		s2mu004_charge_off(c);
	mutex_unlock(&c->lock);

	if (c->role_sw)
		usb_role_switch_put(c->role_sw);
	if (c->ccic_ad)
		i2c_put_adapter(c->ccic_ad);
}

static const struct of_device_id s2mu004_charger_of_match[] = {
	{ .compatible = "samsung,s2mu004-charger" },
	{ }
};
MODULE_DEVICE_TABLE(of, s2mu004_charger_of_match);

static struct platform_driver s2mu004_charger_driver = {
	.probe	= s2mu004_charger_probe,
	.remove	= s2mu004_charger_remove,
	.driver	= {
		.name		= "s2mu004-charger",
		.of_match_table	= s2mu004_charger_of_match,
	},
};
module_platform_driver(s2mu004_charger_driver);

MODULE_DESCRIPTION("S2MU004 charger, OTG boost and USB role control");
MODULE_LICENSE("GPL");
