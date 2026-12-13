// SPDX-License-Identifier: GPL-2.0-only
/*
 * Apply device tree overlays to the running kernel, for driver bring-up.
 *
 *   insmod wisdom-overlay.ko
 *   echo /path/x.dtbo > /sys/module/wisdom_overlay/parameters/apply
 *   echo 1 > /sys/module/wisdom_overlay/parameters/pop	(removes the last one)
 *
 * The module stays loaded while an overlay is applied.
 */
#include <linux/kernel_read_file.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/vmalloc.h>

static DEFINE_MUTEX(stack_lock);
static int stack[16];
static int depth;

static int apply_set(const char *val, const struct kernel_param *kp)
{
	char path[256];
	void *buf = NULL;
	ssize_t len;
	int ret, id = 0;

	if (strscpy(path, val, sizeof(path)) < 0)
		return -ENAMETOOLONG;

	len = kernel_read_file_from_path(strim(path), 0, &buf, SZ_1M, NULL,
					 READING_FIRMWARE);
	if (len < 0)
		return len;

	mutex_lock(&stack_lock);
	if (depth == ARRAY_SIZE(stack)) {
		ret = -ENOSPC;
		goto out;
	}

	ret = of_overlay_fdt_apply(buf, len, &id, NULL);
	if (ret) {
		/* A failure part way leaves an id that must be removed. */
		if (id)
			of_overlay_remove(&id);
		goto out;
	}
	if (!depth)
		__module_get(THIS_MODULE);
	stack[depth++] = id;
	pr_info("applied %s as %d\n", path, id);
out:
	mutex_unlock(&stack_lock);
	vfree(buf);
	return ret;
}

static int pop_set(const char *val, const struct kernel_param *kp)
{
	int ret = -ENOENT;

	mutex_lock(&stack_lock);
	if (depth) {
		ret = of_overlay_remove(&stack[depth - 1]);
		if (!ret && !--depth)
			module_put(THIS_MODULE);
	}
	mutex_unlock(&stack_lock);
	return ret;
}

static const struct kernel_param_ops apply_ops = { .set = apply_set };
static const struct kernel_param_ops pop_ops = { .set = pop_set };
module_param_cb(apply, &apply_ops, NULL, 0200);
MODULE_PARM_DESC(apply, "Path of the overlay to apply");
module_param_cb(pop, &pop_ops, NULL, 0200);
MODULE_PARM_DESC(pop, "Remove the overlay applied last");

static int __init wisdom_overlay_init(void)
{
	return 0;
}
module_init(wisdom_overlay_init);

static void __exit wisdom_overlay_exit(void)
{
}
module_exit(wisdom_overlay_exit);

MODULE_DESCRIPTION("Device tree overlay loader for driver bring-up");
MODULE_LICENSE("GPL");
