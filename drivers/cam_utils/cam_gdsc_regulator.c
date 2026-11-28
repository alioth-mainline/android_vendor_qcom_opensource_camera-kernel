// SPDX-License-Identifier: GPL-2.0-only
/*
 * Bridge downstream Qualcomm camera-kernel gdscr-supply regulator lookups
 * to mainline camcc genpd power-domains ("penguin,cam-gdsc-regulator").
 */

#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/machine.h>
#include <linux/regulator/of_regulator.h>

#include "cam_gdsc_regulator.h"

struct cam_gdsc_reg {
	struct device *dev;
	struct regulator_desc desc;
	bool enabled;
};

static int cam_gdsc_reg_enable(struct regulator_dev *rdev)
{
	struct cam_gdsc_reg *g = rdev_get_drvdata(rdev);
	int rc;

	if (g->enabled)
		return 0;

	rc = pm_runtime_resume_and_get(g->dev);
	if (rc < 0)
		return rc;

	g->enabled = true;
	return 0;
}

static int cam_gdsc_reg_disable(struct regulator_dev *rdev)
{
	struct cam_gdsc_reg *g = rdev_get_drvdata(rdev);

	if (!g->enabled)
		return 0;

	g->enabled = false;
	pm_runtime_put_sync(g->dev);
	return 0;
}

static int cam_gdsc_reg_is_enabled(struct regulator_dev *rdev)
{
	struct cam_gdsc_reg *g = rdev_get_drvdata(rdev);

	return g->enabled ? 1 : 0;
}

static const struct regulator_ops cam_gdsc_reg_ops = {
	.enable = cam_gdsc_reg_enable,
	.disable = cam_gdsc_reg_disable,
	.is_enabled = cam_gdsc_reg_is_enabled,
};

static int cam_gdsc_regulator_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct cam_gdsc_reg *g;
	struct regulator_config cfg = {};
	struct regulator_dev *rdev;
	const char *name = dev_name(dev);

	g = devm_kzalloc(dev, sizeof(*g), GFP_KERNEL);
	if (!g)
		return -ENOMEM;

	g->dev = dev;
	of_property_read_string(dev->of_node, "regulator-name", &name);

	g->desc.name = name;
	g->desc.type = REGULATOR_VOLTAGE;
	g->desc.owner = THIS_MODULE;
	g->desc.ops = &cam_gdsc_reg_ops;

	cfg.dev = dev;
	cfg.of_node = dev->of_node;
	cfg.driver_data = g;
	cfg.init_data = of_get_regulator_init_data(dev, dev->of_node, &g->desc);

	pm_runtime_enable(dev);

	rdev = devm_regulator_register(dev, &g->desc, &cfg);
	if (IS_ERR(rdev)) {
		pm_runtime_disable(dev);
		return PTR_ERR(rdev);
	}

	platform_set_drvdata(pdev, g);
	return 0;
}

static void cam_gdsc_regulator_remove(struct platform_device *pdev)
{
	struct cam_gdsc_reg *g = platform_get_drvdata(pdev);

	if (g && g->enabled) {
		g->enabled = false;
		pm_runtime_put_sync(&pdev->dev);
	}
	pm_runtime_disable(&pdev->dev);
}

static const struct of_device_id cam_gdsc_regulator_of_match[] = {
	{ .compatible = "penguin,cam-gdsc-regulator" },
	{ }
};
MODULE_DEVICE_TABLE(of, cam_gdsc_regulator_of_match);

static struct platform_driver cam_gdsc_regulator_driver = {
	.probe = cam_gdsc_regulator_probe,
	.remove = cam_gdsc_regulator_remove,
	.driver = {
		.name = "cam-gdsc-regulator",
		.of_match_table = cam_gdsc_regulator_of_match,
	},
};

int cam_gdsc_regulator_init(void)
{
	return platform_driver_register(&cam_gdsc_regulator_driver);
}

void cam_gdsc_regulator_exit(void)
{
	platform_driver_unregister(&cam_gdsc_regulator_driver);
}
