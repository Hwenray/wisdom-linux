// SPDX-License-Identifier: GPL-2.0-only
/*
 * Wacom W9019 pen digitizer of the SM-P205.
 *
 * The controller does not speak HID over I2C nor the protocol of
 * wacom_i2c.c. The packet formats and the start sequence are those of
 * Samsung's GPL driver (drivers/input/wacom/wacom_i2c.c). Firmware updates,
 * standby modes and the pen-detect line are left out on purpose: this driver
 * never sends a command, it only powers the chip and reads it.
 */
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/input/touchscreen.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>
#include <linux/unaligned.h>

#define PEN_COORD_LEN	14
#define PEN_QUERY_LEN	15
#define PEN_QUERY_MAGIC	0x0f

#define PEN_READY	BIT(7)
#define PEN_ERASER	BIT(6)
#define PEN_BUTTON	BIT(5)
#define PEN_TIP		BIT(4)

struct wisdom_pen {
	struct i2c_client *client;
	struct input_dev *input;
	struct regulator *vddo;
	struct gpio_desc *fwe;
	struct touchscreen_properties prop;
	unsigned int tool;
	unsigned int max_x;
	unsigned int max_y;
	bool prox;
};

static int pen_read(struct i2c_client *client, u8 *buf, int len)
{
	int ret = i2c_master_recv(client, buf, len);

	if (ret == len)
		return 0;
	return ret < 0 ? ret : -EIO;
}

static void pen_release(struct wisdom_pen *pen)
{
	if (!pen->tool && !pen->prox)
		return;

	/*
	 * Keep the last position: reporting X/Y = 0 here, while the tool is
	 * still in proximity until the second sync, makes userspace see a
	 * motion to the top-left corner before the proximity-out.  Samsung's
	 * hover-out path does not report coordinates either.
	 */
	input_report_key(pen->input, BTN_STYLUS, 0);
	input_report_key(pen->input, BTN_TOUCH, 0);
	input_report_abs(pen->input, ABS_PRESSURE, 0);
	input_sync(pen->input);

	input_report_abs(pen->input, ABS_DISTANCE, 0);
	input_report_key(pen->input, BTN_TOOL_RUBBER, 0);
	input_report_key(pen->input, BTN_TOOL_PEN, 0);
	input_sync(pen->input);

	pen->prox = false;
	pen->tool = 0;
}

static irqreturn_t pen_irq(int irq, void *data)
{
	struct wisdom_pen *pen = data;
	u8 d[PEN_COORD_LEN];
	unsigned int x_raw, y_raw;

	if (pen_read(pen->client, d, sizeof(d))) {
		/* The line stays low until it is read; do not spin on it. */
		dev_err_ratelimited(&pen->client->dev, "read failed\n");
		msleep(20);
		return IRQ_HANDLED;
	}

	/* Bit 7 here marks the touch keys of other models; the pen has to be
	 * dropped before the softkey is handled, as Samsung's driver does. */
	if (d[0] & PEN_READY && d[12] & BIT(7)) {
		pen_release(pen);
		return IRQ_HANDLED;
	}

	if (!(d[0] & PEN_READY)) {
		dev_dbg(&pen->client->dev, "status %14ph\n", d);
		pen_release(pen);
		return IRQ_HANDLED;
	}

	/*
	 * Drop packets with an out-of-range coordinate before they can move the
	 * cursor to the opposite edge.  Samsung's driver performs the same check
	 * (after the axis swap) on every packet it reports.
	 */
	x_raw = get_unaligned_be16(&d[1]);
	y_raw = get_unaligned_be16(&d[3]);
	if (x_raw > pen->max_x || y_raw > pen->max_y) {
		dev_dbg_ratelimited(&pen->client->dev,
				    "bad packet %14ph\n", d);
		return IRQ_HANDLED;
	}

	/*
	 * The first packet after hover-in only selects the tool.  Reporting it
	 * would create a touch-down at the hover position that differs from
	 * where the tip later lands, which makes userspaces see a drag.
	 */
	if (!pen->prox) {
		pen->prox = true;
		pen->tool = d[0] & PEN_ERASER ? BTN_TOOL_RUBBER : BTN_TOOL_PEN;
		return IRQ_HANDLED;
	}

	touchscreen_report_pos(pen->input, &pen->prop,
			       get_unaligned_be16(&d[1]),
			       get_unaligned_be16(&d[3]), false);
	input_report_abs(pen->input, ABS_PRESSURE, get_unaligned_be16(&d[5]));
	input_report_abs(pen->input, ABS_DISTANCE, d[7]);
	input_report_abs(pen->input, ABS_TILT_X, (s8)d[9]);
	input_report_abs(pen->input, ABS_TILT_Y, -(s8)d[8]);
	input_report_key(pen->input, BTN_TOUCH, d[0] & PEN_TIP);
	input_report_key(pen->input, BTN_STYLUS, d[0] & PEN_BUTTON);
	input_report_key(pen->input, pen->tool, 1);
	input_sync(pen->input);

	return IRQ_HANDLED;
}

static void pen_power_off(void *data)
{
	struct wisdom_pen *pen = data;

	regulator_disable(pen->vddo);
}

static int pen_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	u8 buf[PEN_COORD_LEN + PEN_QUERY_LEN];
	const u8 *q = buf + PEN_COORD_LEN;
	struct wisdom_pen *pen;
	struct input_dev *input;
	int ret, i;

	pen = devm_kzalloc(dev, sizeof(*pen), GFP_KERNEL);
	input = devm_input_allocate_device(dev);
	if (!pen || !input)
		return -ENOMEM;
	pen->client = client;
	pen->input = input;

	/* High at power up would start the flash loader. */
	pen->fwe = devm_gpiod_get(dev, "fwe", GPIOD_OUT_LOW);
	if (IS_ERR(pen->fwe))
		return dev_err_probe(dev, PTR_ERR(pen->fwe), "fwe gpio\n");
	pen->vddo = devm_regulator_get(dev, "vddo");
	if (IS_ERR(pen->vddo))
		return dev_err_probe(dev, PTR_ERR(pen->vddo), "vddo supply\n");
	ret = regulator_enable(pen->vddo);
	if (ret)
		return ret;
	ret = devm_add_action_or_reset(dev, pen_power_off, pen);
	if (ret)
		return ret;
	msleep(200);

	for (i = 0; i < 3; i++) {
		ret = pen_read(client, buf, sizeof(buf));
		if (!ret && q[0] == PEN_QUERY_MAGIC)
			break;
		msleep(20);
	}
	if (i == 3)
		return dev_err_probe(dev, ret ?: -ENODEV, "no answer (%15ph)\n", q);

	dev_info(dev, "firmware %04x, mpu %02x, %u x %u, pressure %u\n",
		 get_unaligned_be16(&q[7]), q[9], get_unaligned_be16(&q[1]),
		 get_unaligned_be16(&q[3]), get_unaligned_be16(&q[5]));

	input->name = "Wacom W9019 pen";
	input->id.bustype = BUS_I2C;
	input->id.vendor = 0x056a;
	input->id.version = get_unaligned_be16(&q[7]);
	pen->max_x = get_unaligned_be16(&q[1]);
	pen->max_y = get_unaligned_be16(&q[3]);
	__set_bit(INPUT_PROP_DIRECT, input->propbit);
	input_set_capability(input, EV_KEY, BTN_TOUCH);
	input_set_capability(input, EV_KEY, BTN_STYLUS);
	input_set_capability(input, EV_KEY, BTN_TOOL_PEN);
	input_set_capability(input, EV_KEY, BTN_TOOL_RUBBER);
	input_set_abs_params(input, ABS_X, 0, get_unaligned_be16(&q[1]), 4, 0);
	input_set_abs_params(input, ABS_Y, 0, get_unaligned_be16(&q[3]), 4, 0);
	/* 0.01 mm: 10764 steps on the 108 mm side. libinput insists on it. */
	input_abs_set_res(input, ABS_X, 100);
	input_abs_set_res(input, ABS_Y, 100);
	input_set_abs_params(input, ABS_PRESSURE, 0, get_unaligned_be16(&q[5]), 0, 0);
	input_set_abs_params(input, ABS_DISTANCE, 0, q[13], 0, 0);
	input_set_abs_params(input, ABS_TILT_X, -q[11], q[11], 0, 0);
	input_set_abs_params(input, ABS_TILT_Y, -q[12], q[12], 0, 0);
	touchscreen_parse_properties(input, false, &pen->prop);

	ret = input_register_device(input);
	if (ret)
		return ret;

	return devm_request_threaded_irq(dev, client->irq, NULL, pen_irq,
					 IRQF_ONESHOT, "wisdom-pen", pen);
}

static const struct of_device_id pen_of_match[] = {
	{ .compatible = "wacom,w9019" },
	{ }
};
MODULE_DEVICE_TABLE(of, pen_of_match);

static struct i2c_driver pen_driver = {
	.driver = {
		.name = "wisdom-pen",
		.of_match_table = pen_of_match,
	},
	.probe = pen_probe,
};
module_i2c_driver(pen_driver);

MODULE_DESCRIPTION("Wacom W9019 pen digitizer (SM-P205)");
MODULE_LICENSE("GPL");
