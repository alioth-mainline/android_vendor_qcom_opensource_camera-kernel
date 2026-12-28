/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _CAM_COMPAT_LINUX_OF_GPIO_H
#define _CAM_COMPAT_LINUX_OF_GPIO_H

#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/property.h>
#include <linux/string.h>

static inline int of_get_named_gpio(const struct device_node *np,
				    const char *propname, int index)
{
	char buf[64];
	const char *con_id = propname;
	struct gpio_desc *desc;
	size_t len;
	int gpio;

	if (!np || !propname)
		return -EINVAL;

	if (!strcmp(propname, "gpios") || !strcmp(propname, "gpio")) {
		con_id = NULL;
	} else {
		len = strlen(propname);
		if (len > 6 && !strcmp(propname + len - 6, "-gpios") &&
		    len - 6 < sizeof(buf)) {
			memcpy(buf, propname, len - 6);
			buf[len - 6] = '\0';
			con_id = buf;
		} else if (len > 5 && !strcmp(propname + len - 5, "-gpio") &&
			   len - 5 < sizeof(buf)) {
			memcpy(buf, propname, len - 5);
			buf[len - 5] = '\0';
			con_id = buf;
		}
	}

	desc = fwnode_gpiod_get_index(of_fwnode_handle((struct device_node *)np),
				      con_id, index, GPIOD_ASIS, NULL);
	if (IS_ERR(desc))
		return PTR_ERR(desc);

	gpio = desc_to_gpio(desc);
	gpiod_put(desc);
	return gpio;
}

static inline void gpio_set_value_cansleep(unsigned int gpio, int value)
{
	gpiod_set_raw_value_cansleep(gpio_to_desc(gpio), value);
}

#endif /* _CAM_COMPAT_LINUX_OF_GPIO_H */
