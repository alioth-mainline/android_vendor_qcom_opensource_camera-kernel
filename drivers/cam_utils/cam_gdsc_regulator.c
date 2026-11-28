// SPDX-License-Identifier: GPL-2.0-only
/*
 * Bridge downstream Qualcomm camera-kernel gdscr-supply regulator lookups
 * to mainline camcc genpd power-domains ("penguin,cam-gdsc-regulator").
 */

#include <linux/clk.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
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

static int cam_gdsc_reg_set_mode(struct regulator_dev *rdev, unsigned int mode)
{
	struct cam_gdsc_reg *g = rdev_get_drvdata(rdev);
	bool hwmode;
	int rc;

	if (mode == REGULATOR_MODE_FAST)
		hwmode = true;
	else if (mode == REGULATOR_MODE_NORMAL)
		hwmode = false;
	else
		return -EINVAL;

	rc = dev_pm_genpd_set_hwmode(g->dev, hwmode);
	if (rc == -EOPNOTSUPP)
		return 0;
	return rc;
}

static unsigned int cam_gdsc_reg_get_mode(struct regulator_dev *rdev)
{
	struct cam_gdsc_reg *g = rdev_get_drvdata(rdev);

	return dev_pm_genpd_get_hwmode(g->dev) ?
		REGULATOR_MODE_FAST : REGULATOR_MODE_NORMAL;
}

static const struct regulator_ops cam_gdsc_reg_ops = {
	.enable = cam_gdsc_reg_enable,
	.disable = cam_gdsc_reg_disable,
	.is_enabled = cam_gdsc_reg_is_enabled,
	.set_mode = cam_gdsc_reg_set_mode,
	.get_mode = cam_gdsc_reg_get_mode,
};

static int cam_gdsc_regulator_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct cam_gdsc_reg *g;
	struct regulator_config cfg = {};
	struct regulator_init_data *init_data;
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

	init_data = of_get_regulator_init_data(dev, dev->of_node, &g->desc);
	if (!init_data) {
		init_data = devm_kzalloc(dev, sizeof(*init_data), GFP_KERNEL);
		if (!init_data)
			return -ENOMEM;
	}
	init_data->constraints.valid_modes_mask |=
		REGULATOR_MODE_NORMAL | REGULATOR_MODE_FAST;
	init_data->constraints.valid_ops_mask |= REGULATOR_CHANGE_MODE;

	cfg.dev = dev;
	cfg.of_node = dev->of_node;
	cfg.driver_data = g;
	cfg.init_data = init_data;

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

static struct clk *cam_gdsc_clk;

int cam_gdsc_regulator_init(void)
{
	struct device_node *camcc_np;

	/*
	 * Work around mainline camcc-sm8250 registering CAM_CC_GDSC_CLK (id 37)
	 * after force-enabling it in probe, which causes sync_state() to gate
	 * it off and leave titan_top/bps/ipe GDSCs stuck at 'off'. No-op once
	 * CAM_CC_GDSC_CLK is unregistered in camcc-sm8250.
	 */
	camcc_np = of_find_compatible_node(NULL, NULL, "qcom,sm8250-camcc");
	if (camcc_np) {
		struct of_phandle_args clkspec = {
			.np = camcc_np,
			.args_count = 1,
			.args = { 37 }, /* CAM_CC_GDSC_CLK */
		};
		struct clk *clk = of_clk_get_from_provider(&clkspec);

		of_node_put(camcc_np);
		if (!IS_ERR_OR_NULL(clk)) {
			if (clk_prepare_enable(clk) == 0)
				cam_gdsc_clk = clk;
			else
				clk_put(clk);
		}
	}

	return platform_driver_register(&cam_gdsc_regulator_driver);
}

void cam_gdsc_regulator_exit(void)
{
	platform_driver_unregister(&cam_gdsc_regulator_driver);
	if (cam_gdsc_clk) {
		clk_disable_unprepare(cam_gdsc_clk);
		clk_put(cam_gdsc_clk);
		cam_gdsc_clk = NULL;
	}
}
