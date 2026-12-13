// SPDX-License-Identifier: GPL-2.0-only
/*
 * Sound card of the SM-P205.
 *
 * The audio DSP (ABOX) talks I2S on UAIF0 to the COD3035X codec (headphones
 * and microphones) and on UAIF3 to the TFA9872 speaker amplifier. One
 * playback stream feeds both, but only one UAIF runs at a time: "Playback
 * Output" selects it and follows the headphone jack.
 */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <sound/control.h>
#include <sound/jack.h>
#include <sound/soc.h>

/* ABOX DAI 1 (UAIF0) with the codec, then DAI 0 (UAIF3) with the amplifier. */
SND_SOC_DAILINK_DEFS(playback, DAILINK_COMP_ARRAY(COMP_EMPTY(), COMP_EMPTY()),
		     DAILINK_COMP_ARRAY(COMP_EMPTY(), COMP_EMPTY()),
		     DAILINK_COMP_ARRAY(COMP_EMPTY()));
SND_SOC_DAILINK_DEFS(microphone, DAILINK_COMP_ARRAY(COMP_EMPTY()),
		     DAILINK_COMP_ARRAY(COMP_EMPTY()),
		     DAILINK_COMP_ARRAY(COMP_EMPTY()));

static struct snd_soc_jack hp_jack;
static struct snd_soc_jack_pin hp_jack_pins[] = {
	{ .pin = "Headphone", .mask = SND_JACK_HEADPHONE },
};

static struct snd_soc_card wisdom_card;

static int headphone_event(struct notifier_block *nb, unsigned long status,
			   void *data)
{
	struct snd_ctl_elem_value *value;
	struct snd_kcontrol *kctl;
	int ret;

	kctl = snd_soc_card_get_kcontrol(&wisdom_card, "Playback Output");
	value = kctl ? kzalloc(sizeof(*value), GFP_KERNEL) : NULL;
	if (!value)
		return NOTIFY_DONE;
	value->value.enumerated.item[0] = !!(status & SND_JACK_HEADPHONE);
	ret = kctl->put(kctl, value);
	kfree(value);
	if (ret > 0)
		snd_ctl_notify(wisdom_card.snd_card, SNDRV_CTL_EVENT_MASK_VALUE,
			       &kctl->id);
	return NOTIFY_OK;
}

static struct notifier_block hp_nb = { .notifier_call = headphone_event };

static int headphone_init(struct snd_soc_pcm_runtime *rtd)
{
	struct snd_soc_component *codec = snd_soc_rtd_to_codec(rtd, 0)->component;
	int ret;

	ret = snd_soc_card_jack_new_pins(rtd->card, "Headphone Jack",
					 SND_JACK_HEADSET, &hp_jack,
					 hp_jack_pins, ARRAY_SIZE(hp_jack_pins));
	if (ret)
		return ret;
	snd_soc_jack_notifier_register(&hp_jack, &hp_nb);
	ret = snd_soc_component_set_jack(codec, &hp_jack, NULL);
	if (ret)
		snd_soc_jack_notifier_unregister(&hp_jack, &hp_nb);
	return ret;
}

static void headphone_exit(struct snd_soc_pcm_runtime *rtd)
{
	snd_soc_component_set_jack(snd_soc_rtd_to_codec(rtd, 0)->component,
				   NULL, NULL);
	snd_soc_jack_notifier_unregister(&hp_jack, &hp_nb);
}

/*
 * The codec clock comes from the ABOX firmware and stops with the stream:
 * power the codec down first. Starting a stream sleeps.
 */
#define WISDOM_LINK						\
	.dai_fmt = SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_NB_NF |	\
		   SND_SOC_DAIFMT_CBC_CFC,			\
	.ignore_pmdown_time = 1,				\
	.nonatomic = 1

static struct snd_soc_dai_link wisdom_links[] = {
	{
		.name = "Playback",
		.stream_name = "Playback",
		.init = headphone_init,
		.exit = headphone_exit,
		.playback_only = 1,
		WISDOM_LINK,
		SND_SOC_DAILINK_REG(playback),
	}, {
		.name = "Microphone",
		.stream_name = "Capture",
		.capture_only = 1,
		WISDOM_LINK,
		SND_SOC_DAILINK_REG(microphone),
	},
};

static const struct snd_soc_dapm_widget wisdom_widgets[] = {
	SND_SOC_DAPM_HP("Headphone", NULL),
	SND_SOC_DAPM_SPK("Speaker", NULL),
	SND_SOC_DAPM_MIC("Main Mic", NULL),
	SND_SOC_DAPM_MIC("Second Mic", NULL),
};

static struct snd_soc_card wisdom_card = {
	.owner = THIS_MODULE,
	.driver_name = "wisdom",
	.dai_link = wisdom_links,
	.num_links = ARRAY_SIZE(wisdom_links),
	.dapm_widgets = wisdom_widgets,
	.num_dapm_widgets = ARRAY_SIZE(wisdom_widgets),
};

/* The link keeps the node reference of both ends. */
static int wisdom_sound_dai(struct device_node *np, const char *name,
			    unsigned int cells, unsigned int id,
			    struct snd_soc_dai_link_component *dlc)
{
	struct of_phandle_args args = {
		.np = of_parse_phandle(np, name, 0),
		.args_count = cells,
		.args = { id },
	};
	int ret;

	if (!args.np)
		return -EINVAL;
	ret = snd_soc_get_dlc(&args, dlc);
	if (ret)
		of_node_put(args.np);
	return ret;
}

static int wisdom_sound_probe(struct platform_device *pdev)
{
	static const char cpu[] = "samsung,audio-cpu";
	static const char codec[] = "samsung,audio-codec";
	struct snd_soc_dai_link *play = &wisdom_links[0], *rec = &wisdom_links[1];
	struct device *dev = &pdev->dev;
	struct device_node *np = dev->of_node;
	int ret;

	ret = wisdom_sound_dai(np, cpu, 1, 1, &play->cpus[0]);
	ret = ret ?: wisdom_sound_dai(np, codec, 0, 0, &play->codecs[0]);
	ret = ret ?: wisdom_sound_dai(np, cpu, 1, 0, &play->cpus[1]);
	ret = ret ?: wisdom_sound_dai(np, "samsung,audio-amplifier", 0, 0,
				      &play->codecs[1]);
	ret = ret ?: wisdom_sound_dai(np, cpu, 1, 2, &rec->cpus[0]);
	ret = ret ?: wisdom_sound_dai(np, codec, 0, 0, &rec->codecs[0]);
	if (ret)
		goto err;
	play->platforms->of_node = play->cpus->of_node;
	rec->platforms->of_node = rec->cpus->of_node;

	wisdom_card.dev = dev;
	ret = snd_soc_of_parse_card_name(&wisdom_card, "model");
	if (!ret)
		ret = snd_soc_of_parse_audio_routing(&wisdom_card, "audio-routing");
	if (!ret)
		ret = devm_snd_soc_register_card(dev, &wisdom_card);
	if (!ret)
		return 0;
err:
	return dev_err_probe(dev, ret, "no card\n");
}

static const struct of_device_id wisdom_sound_of_match[] = {
	{ .compatible = "samsung,wisdom-audio" },
	{ }
};
MODULE_DEVICE_TABLE(of, wisdom_sound_of_match);

static struct platform_driver wisdom_sound_driver = {
	.probe = wisdom_sound_probe,
	.driver = {
		.name = "wisdom-sound",
		.of_match_table = wisdom_sound_of_match,
		.suppress_bind_attrs = true,
	},
};
module_platform_driver(wisdom_sound_driver);

MODULE_DESCRIPTION("SM-P205 sound card");
MODULE_LICENSE("GPL");
