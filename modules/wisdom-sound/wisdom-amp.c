// SPDX-License-Identifier: GPL-2.0-only
/*
 * NXP TFA9872 speaker amplifier of the SM-P205, at reduced power.
 *
 * The vendor system runs the speaker protection (excursion and coil
 * temperature) in the audio DSP and lets this chip boost its supply to
 * 8.5 V. Without that algorithm this driver bounds the power in hardware:
 * the booster stays off, so the output cannot exceed the battery voltage,
 * and the amplifier gain has a low ceiling. Unlike the vendor driver it does
 * not bypass the over-voltage protection and does not unlock the MTP.
 *
 * Register values: vendor driver (tfa_init.c, GPL-2.0) and Tfa9872.cnt.
 */
#include <linux/bitfield.h>
#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/regmap.h>
#include <sound/soc.h>
#include <sound/tlv.h>

#define TFA_SYS_CTRL0		0x00
#define TFA_PWDN		BIT(0)
#define TFA_I2CR		BIT(1)
#define TFA_AMPE		BIT(3)
#define TFA_DCA			BIT(4)	/* booster */
#define TFA_SYS_CTRL1		0x01
#define TFA_MANSCONF		BIT(2)
#define TFA_MANAOOSC		BIT(4)
#define TFA_REVISION		0x03
#define TFA_STATUS4		0x14
#define TFA_MANSTATE		GENMASK(6, 3)
#define TFA_MANSTATE_OPERATING	9
#define TFA_AMP_GAIN		0x52
#define TFA_AMPGAIN_SHIFT	5
#define TFA_AMPGAIN		GENMASK(12, 5)
/*
 * The vendor value is 208, with the protection running. The rated power of
 * the speaker is unknown, so stay well below; the default is an eighth.
 */
#define TFA_AMPGAIN_MAX		78
#define TFA_AMPGAIN_DEFAULT	26

struct wisdom_amp {
	struct device *dev;
	struct regmap *regmap;
	struct mutex lock;	/* power state and gain */
	unsigned int gain;
	bool configured;
	bool active;
};

/* Tuning of silicon N1B2 (revisions 1b, 2b and 3b), vendor version 21. */
static const struct reg_sequence wisdom_amp_tuning[] = {
	{ 0x02, 0x2dc8 }, { 0x20, 0x0890 }, { 0x22, 0x043c }, { 0x23, 0x0001 },
	{ 0x51, 0x0000 }, { 0x52, 0x5a1c }, { 0x61, 0x0198 }, { 0x63, 0x0a9a },
	{ 0x65, 0x0a82 }, { 0x6f, 0x01e3 }, { 0x70, 0x06fd }, { 0x71, 0x307e },
	{ 0x74, 0xcc84 }, { 0x75, 0x1132 }, { 0x82, 0x01ed }, { 0x83, 0x001a },
};

/*
 * Board fields of Tfa9872.cnt. Code: register, first bit and width - 1.
 * The booster trip points are left out, as the booster is never enabled.
 */
static const struct { u16 code, value; } wisdom_amp_board[] = {
	{ 0x20c3, 0 }, { 0x2144, 15 }, { 0x2224, 15 }, { 0x2103, 1 },
	{ 0x2330, 1 }, { 0x2340, 1 }, { 0x2603, 0 }, { 0x26c3, 0 },
	{ 0x2703, 1 }, { 0x6801, 2 }, { 0x6821, 1 }, { 0x6841, 2 },
	{ 0x6110, 1 }, { 0x6365, 0x1b }, { 0x6565, 0 }, { 0x6163, 6 },
	{ 0x0580, 0 }, { 0x0560, 0 }, { 0x5170, 0 }, { 0x52e0, 1 },
	/* Calibration profile, the one that runs without the booster. */
	{ 0x0203, 8 }, { 0x64e1, 1 }, { 0x62e1, 1 },
};

static int wisdom_amp_set_gain(struct wisdom_amp *amp)
{
	return regmap_update_bits(amp->regmap, TFA_AMP_GAIN, TFA_AMPGAIN,
				  amp->gain << TFA_AMPGAIN_SHIFT);
}

static int wisdom_amp_configure(struct wisdom_amp *amp)
{
	unsigned int key;
	int ret, i;

	ret = regmap_write(amp->regmap, TFA_SYS_CTRL0, TFA_PWDN | TFA_I2CR);
	if (ret)
		return ret;
	usleep_range(1000, 2000);

	/* Key 1 gives access to the tuning registers. */
	ret = regmap_write(amp->regmap, 0x0f, 0x5a6b);
	ret = ret ?: regmap_read(amp->regmap, 0xfb, &key);
	ret = ret ?: regmap_write(amp->regmap, 0xa0, key ^ 0x5a);
	ret = ret ?: regmap_multi_reg_write(amp->regmap, wisdom_amp_tuning,
					    ARRAY_SIZE(wisdom_amp_tuning));
	for (i = 0; !ret && i < ARRAY_SIZE(wisdom_amp_board); i++) {
		unsigned int reg = wisdom_amp_board[i].code >> 8;
		unsigned int shift = wisdom_amp_board[i].code >> 4 & 0xf;
		unsigned int width = (wisdom_amp_board[i].code & 0xf) + 1;

		ret = regmap_update_bits(amp->regmap, reg,
					 GENMASK(shift + width - 1, shift),
					 wisdom_amp_board[i].value << shift);
	}
	ret = ret ?: regmap_set_bits(amp->regmap, TFA_SYS_CTRL1, TFA_MANAOOSC);
	ret = ret ?: wisdom_amp_set_gain(amp);
	regmap_write(amp->regmap, 0x0f, 0);
	return ret;
}

static int wisdom_amp_stop(struct wisdom_amp *amp)
{
	int ret = regmap_clear_bits(amp->regmap, TFA_SYS_CTRL0, TFA_AMPE | TFA_DCA);

	return regmap_set_bits(amp->regmap, TFA_SYS_CTRL0, TFA_PWDN) ?: ret;
}

static int wisdom_amp_start(struct wisdom_amp *amp)
{
	unsigned int val;
	int ret;

	if (!amp->configured) {
		ret = wisdom_amp_configure(amp);
		if (ret)
			return ret;
		amp->configured = true;
	}
	ret = regmap_update_bits(amp->regmap, TFA_SYS_CTRL0,
				 TFA_PWDN | TFA_AMPE | TFA_DCA, TFA_AMPE);
	ret = ret ?: regmap_set_bits(amp->regmap, TFA_SYS_CTRL1, TFA_MANSCONF);
	if (ret) {
		wisdom_amp_stop(amp);
		return ret;
	}
	/* Without a bit clock (headphones selected) it waits, silent. */
	if (regmap_read_poll_timeout(amp->regmap, TFA_STATUS4, val,
				     FIELD_GET(TFA_MANSTATE, val) ==
				     TFA_MANSTATE_OPERATING, 1000, 50000))
		dev_dbg(amp->dev, "not running, status %#x\n", val);
	return 0;
}

static int wisdom_amp_mute(struct snd_soc_dai *dai, int mute, int direction)
{
	struct wisdom_amp *amp = snd_soc_component_get_drvdata(dai->component);
	int ret;

	guard(mutex)(&amp->lock);
	if (amp->active == !mute)
		return 0;
	ret = mute ? wisdom_amp_stop(amp) : wisdom_amp_start(amp);
	if (ret)
		dev_err(amp->dev, "failed to %s: %d\n", mute ? "stop" : "start", ret);
	else
		amp->active = !mute;
	return ret;
}

static const struct snd_soc_dai_ops wisdom_amp_dai_ops = {
	.mute_stream = wisdom_amp_mute,
	/* The PLL needs the bit clock, which starts with the stream. */
	.mute_unmute_on_trigger = 1,
};

static struct snd_soc_dai_driver wisdom_amp_dai = {
	.name = "tfa9872-aif",
	.playback = {
		.stream_name = "Speaker Playback",
		.channels_min = 1,
		.channels_max = 2,
		.rates = SNDRV_PCM_RATE_48000,
		.formats = SNDRV_PCM_FMTBIT_S16_LE,
	},
	.ops = &wisdom_amp_dai_ops,
};

static int wisdom_amp_gain_get(struct snd_kcontrol *kcontrol,
			       struct snd_ctl_elem_value *value)
{
	struct wisdom_amp *amp =
		snd_soc_component_get_drvdata(snd_kcontrol_chip(kcontrol));

	value->value.integer.value[0] = amp->gain;
	return 0;
}

static int wisdom_amp_gain_put(struct snd_kcontrol *kcontrol,
			       struct snd_ctl_elem_value *value)
{
	struct wisdom_amp *amp =
		snd_soc_component_get_drvdata(snd_kcontrol_chip(kcontrol));
	long gain = value->value.integer.value[0];
	int ret;

	if (gain < 0 || gain > TFA_AMPGAIN_MAX)
		return -EINVAL;
	guard(mutex)(&amp->lock);
	if (gain == amp->gain)
		return 0;
	amp->gain = gain;
	/* The gain register hides behind key 1 as well. */
	amp->configured = amp->active;
	if (!amp->active)
		return 1;
	ret = regmap_write(amp->regmap, 0x0f, 0x5a6b);
	ret = ret ?: wisdom_amp_set_gain(amp);
	regmap_write(amp->regmap, 0x0f, 0);
	return ret ?: 1;
}

static const DECLARE_TLV_DB_LINEAR(wisdom_amp_tlv, TLV_DB_GAIN_MUTE, 0);

static const struct snd_kcontrol_new wisdom_amp_controls[] = {
	SOC_SINGLE_EXT_TLV("Speaker Volume", SND_SOC_NOPM, 0, TFA_AMPGAIN_MAX, 0,
			   wisdom_amp_gain_get, wisdom_amp_gain_put,
			   wisdom_amp_tlv),
};

static const struct snd_soc_dapm_widget wisdom_amp_widgets[] = {
	SND_SOC_DAPM_AIF_IN("SPK AIF", "Speaker Playback", 0, SND_SOC_NOPM, 0, 0),
	SND_SOC_DAPM_OUTPUT("SPKOUT"),
};

static const struct snd_soc_dapm_route wisdom_amp_routes[] = {
	{ "SPKOUT", NULL, "SPK AIF" },
};

static const struct snd_soc_component_driver wisdom_amp_component = {
	.controls = wisdom_amp_controls,
	.num_controls = ARRAY_SIZE(wisdom_amp_controls),
	.dapm_widgets = wisdom_amp_widgets,
	.num_dapm_widgets = ARRAY_SIZE(wisdom_amp_widgets),
	.dapm_routes = wisdom_amp_routes,
	.num_dapm_routes = ARRAY_SIZE(wisdom_amp_routes),
	.endianness = 1,
};

static const struct regmap_config wisdom_amp_regmap = {
	.reg_bits = 8,
	.val_bits = 16,
	.max_register = 0xff,
};

static void wisdom_amp_off(void *data)
{
	struct wisdom_amp *amp = data;

	guard(mutex)(&amp->lock);
	if (amp->active && !wisdom_amp_stop(amp))
		amp->active = false;
}

static int wisdom_amp_probe(struct i2c_client *i2c)
{
	struct device *dev = &i2c->dev;
	struct wisdom_amp *amp;
	unsigned int rev;
	int ret;

	amp = devm_kzalloc(dev, sizeof(*amp), GFP_KERNEL);
	if (!amp)
		return -ENOMEM;
	amp->dev = dev;
	amp->gain = TFA_AMPGAIN_DEFAULT;
	mutex_init(&amp->lock);
	amp->regmap = devm_regmap_init_i2c(i2c, &wisdom_amp_regmap);
	if (IS_ERR(amp->regmap))
		return PTR_ERR(amp->regmap);

	/* Only read here; the first stream configures the chip. */
	ret = regmap_read(amp->regmap, TFA_REVISION, &rev);
	if (ret)
		return dev_err_probe(dev, ret, "no answer\n");
	dev_info(dev, "revision %#06x\n", rev);
	if ((rev & 0xfff) != 0xb72)
		return dev_err_probe(dev, -ENODEV, "unknown silicon, left off\n");

	i2c_set_clientdata(i2c, amp);
	ret = devm_add_action_or_reset(dev, wisdom_amp_off, amp);
	if (ret)
		return ret;
	return devm_snd_soc_register_component(dev, &wisdom_amp_component,
					       &wisdom_amp_dai, 1);
}

static const struct of_device_id wisdom_amp_of_match[] = {
	{ .compatible = "nxp,tfa9872" },
	{ }
};
MODULE_DEVICE_TABLE(of, wisdom_amp_of_match);

static struct i2c_driver wisdom_amp_driver = {
	.driver = {
		.name = "wisdom-amp",
		.of_match_table = wisdom_amp_of_match,
	},
	.probe = wisdom_amp_probe,
};
module_i2c_driver(wisdom_amp_driver);

MODULE_DESCRIPTION("TFA9872 speaker amplifier without booster");
MODULE_LICENSE("GPL");
