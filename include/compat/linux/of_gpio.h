/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CAM_COMPAT_LINUX_OF_GPIO_H
#define _CAM_COMPAT_LINUX_OF_GPIO_H

#include <linux/errno.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/gpio/driver.h>
#include <linux/of.h>
#include <linux/property.h>

static inline int of_get_named_gpio(const struct device_node *np,
				    const char *propname, int index)
{
	struct of_phandle_args args;
	struct gpio_device *gdev;
	int base, ret;

	if (!np || !propname)
		return -EINVAL;

	ret = of_parse_phandle_with_args(np, propname, "#gpio-cells", index,
					 &args);
	if (ret)
		return ret;

	if (args.args_count < 1) {
		of_node_put(args.np);
		return -EINVAL;
	}

	gdev = gpio_device_find_by_fwnode(of_fwnode_handle(args.np));
	of_node_put(args.np);
	if (!gdev)
		return -EPROBE_DEFER;

	base = gpio_device_get_base(gdev);
	gpio_device_put(gdev);
	if (base < 0)
		return base;

	return base + args.args[0];
}

static inline void gpio_set_value_cansleep(unsigned int gpio, int value)
{
	gpiod_set_raw_value_cansleep(gpio_to_desc(gpio), value);
}

#endif /* _CAM_COMPAT_LINUX_OF_GPIO_H */
