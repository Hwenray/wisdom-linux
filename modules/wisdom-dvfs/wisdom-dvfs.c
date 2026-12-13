// SPDX-License-Identifier: GPL-2.0-only
/*
 * Let the CPU and GPU clocks scale only on a chip that the voltages in the
 * device tree are for: loading fails unless the ASV fuses name that group.
 * It only reads: the fuses, through EL3 as asv_exynos7885.h does in Samsung's
 * kernel, what the bucks are set to, and, for debugfs wisdom-ect, the
 * bootloader's Exynos Characteristic Table, where the voltages are from.
 */
#include <linux/arm-smccc.h>
#include <linux/debugfs.h>
#include <linux/firmware/samsung/exynos-acpm-protocol.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#define ECT_BASE	0x90000000
#define ECT_SIZE	0x19000
#define ASV_FUSES	0x10009000
#define SMC_CMD_REG	((unsigned long)-101)
#define SMC_REG_READ(a)	((0x3UL << 30) | ((a) >> 2))

/* cpucl0, cpucl1/2 and g3d: ASV group 7 and no correction; table version 20 */
#define ASV_CPU		0x00070007
#define ASV_G3D		0x0007
#define ASV_TABLE	20

static const struct { const char *name; u8 reg; } bucks[] = {
	{ "cpucl0 (A73)", 0x17 }, { "cpucl1/2 (A53)", 0x19 }, { "g3d", 0x1d },
};

static struct platform_device *pdev;
static struct dentry *file;
static struct debugfs_blob_wrapper blob;

static int __init dump_init(void)
{
	struct device_node *np;
	struct acpm_handle *acpm;
	struct arm_smccc_res res;
	u32 fuse[4];
	void *ect;
	int i, ret = 0;
	u8 val;

	pdev = platform_device_register_simple("wisdom-dvfs", -1, NULL, 0);
	if (IS_ERR(pdev))
		return PTR_ERR(pdev);

	ect = memremap(ECT_BASE, ECT_SIZE, MEMREMAP_WC);
	blob.data = kmalloc(ECT_SIZE, GFP_KERNEL);
	if (!ect || !blob.data) {
		ret = -ENOMEM;
		goto out;
	}
	memcpy(blob.data, ect, ECT_SIZE);
	blob.size = ECT_SIZE;
	file = debugfs_create_blob("wisdom-ect", 0400, NULL, &blob);

	for (i = 0; i < ARRAY_SIZE(fuse); i++) {
		arm_smccc_smc(SMC_CMD_REG, SMC_REG_READ(ASV_FUSES + 4 * i), 0, 0, 0, 0, 0, 0, &res);
		fuse[i] = res.a2;
		dev_info(&pdev->dev, "ASV fuse %d: %#010x (%ld)\n", i, (u32)res.a2, (long)res.a0);
	}

	if ((fuse[0] & 0x00ff00ff) != ASV_CPU || (fuse[1] & 0xff) != ASV_G3D ||
	    (fuse[3] & 0x7f) != ASV_TABLE) {
		dev_warn(&pdev->dev, "no voltages for this chip, clocks stay as they are\n");
		ret = -ENODEV;
		goto out;
	}

	np = of_find_compatible_node(NULL, NULL, "samsung,exynos7885-acpm-ipc");
	acpm = devm_acpm_get_by_node(&pdev->dev, np);
	of_node_put(np);
	if (IS_ERR_OR_NULL(acpm)) {
		ret = acpm ? PTR_ERR(acpm) : -ENODEV;
		goto out;
	}
	for (i = 0; i < ARRAY_SIZE(bucks); i++) {
		ret = acpm->ops.pmic_ops.read_reg(acpm, 2, 1, bucks[i].reg, 0, &val);
		if (ret)
			break;
		dev_info(&pdev->dev, "buck %s: %u uV\n", bucks[i].name, 300000 + val * 6250);
	}
out:
	if (ect)
		memunmap(ect);
	if (ret) {
		debugfs_remove(file);
		kfree(blob.data);
		platform_device_unregister(pdev);
	}
	return ret;
}
module_init(dump_init);

static void __exit dump_exit(void)
{
	debugfs_remove(file);
	kfree(blob.data);
	platform_device_unregister(pdev);
}
module_exit(dump_exit);

MODULE_DESCRIPTION("SM-P205: check that the CPU and GPU voltages are for this chip");
MODULE_LICENSE("GPL");
