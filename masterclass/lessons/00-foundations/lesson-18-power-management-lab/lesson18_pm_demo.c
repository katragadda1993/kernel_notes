// SPDX-License-Identifier: GPL-2.0-only
/*
 * Compile-only teaching example for Lesson 18.
 * The compatible string and register window are intentionally fictional.
 * It assumes the block is initially powered off and held in reset by firmware.
 * Do not bind this example to real hardware.
 */
#include <linux/clk.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/reset.h>

struct lesson18_priv {
	struct clk *clk;
	struct regulator *vdd;
	struct reset_control *rst;
};

static int lesson18_runtime_resume(struct device *dev)
{
	struct lesson18_priv *priv = dev_get_drvdata(dev);
	int ret;

	if (priv->vdd) {
		ret = regulator_enable(priv->vdd);
		if (ret)
			return ret;
	}
	if (priv->clk) {
		ret = clk_prepare_enable(priv->clk);
		if (ret)
			goto err_supply;
	}
	if (priv->rst) {
		ret = reset_control_deassert(priv->rst);
		if (ret)
			goto err_clk;
	}
	/* Hardware-specific settle delay/status polling belongs here. */
	return 0;

err_clk:
	if (priv->clk)
		clk_disable_unprepare(priv->clk);
err_supply:
	if (priv->vdd)
		regulator_disable(priv->vdd);
	return ret;
}

static int lesson18_runtime_suspend(struct device *dev)
{
	struct lesson18_priv *priv = dev_get_drvdata(dev);
	int ret;

	/* Caller must have stopped DMA/firmware requests before runtime suspend. */
	if (priv->rst) {
		ret = reset_control_assert(priv->rst);
		if (ret)
			return ret;
	}
	if (priv->clk)
		clk_disable_unprepare(priv->clk);
	if (priv->vdd) {
		ret = regulator_disable(priv->vdd);
		if (ret) {
			int restore;

			/* Restore a usable state if the last power-off step fails. */
			if (priv->clk) {
				restore = clk_prepare_enable(priv->clk);
				if (restore)
					dev_err(dev, "failed to restore clock: %d\n", restore);
			}
			if (priv->rst) {
				restore = reset_control_deassert(priv->rst);
				if (restore)
					dev_err(dev, "failed to restore reset: %d\n", restore);
			}
			return ret;
		}
	}
	return 0;
}

static DEFINE_RUNTIME_DEV_PM_OPS(lesson18_pm_ops,
				 lesson18_runtime_suspend,
				 lesson18_runtime_resume,
				 NULL);

static int lesson18_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct lesson18_priv *priv;
	int ret;

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	priv->clk = devm_clk_get_optional(dev, "bus");
	if (IS_ERR(priv->clk))
		return dev_err_probe(dev, PTR_ERR(priv->clk), "failed to get bus clock\n");

	priv->vdd = devm_regulator_get_optional(dev, "vdd");
	if (IS_ERR(priv->vdd)) {
		ret = PTR_ERR(priv->vdd);
		if (ret == -ENODEV)
			priv->vdd = NULL;
		else
			return dev_err_probe(dev, ret, "failed to get vdd supply\n");
	}

	priv->rst = devm_reset_control_get_optional_exclusive(dev, "core");
	if (IS_ERR(priv->rst))
		return dev_err_probe(dev, PTR_ERR(priv->rst), "failed to get core reset\n");

	platform_set_drvdata(pdev, priv);

	/*
	 * Firmware contract for this example: rails/clock are off and reset is
	 * asserted at probe. Set runtime state before enabling runtime PM.
	 */
	ret = pm_runtime_set_suspended(dev);
	if (ret)
		return dev_err_probe(dev, ret, "failed to set initial PM state\n");

	pm_runtime_set_autosuspend_delay(dev, 250);
	pm_runtime_use_autosuspend(dev);
	pm_runtime_enable(dev);

	ret = pm_runtime_resume_and_get(dev);
	if (ret < 0)
		goto err_pm;

	/* Perform register initialization only while runtime-active. */
	/* writel(CTRL_INIT, priv->base + CTRL); -- hardware-specific example */

	pm_runtime_mark_last_busy(dev);
	pm_runtime_put_autosuspend(dev);
	return 0;

err_pm:
	pm_runtime_disable(dev);
	pm_runtime_dont_use_autosuspend(dev);
	return dev_err_probe(dev, ret, "failed to power up device\n");
}

static void lesson18_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	int ret;

	/*
	 * A real driver must first stop subsystem users, DMA, firmware requests,
	 * IRQ sources and deferred work. Then resume if needed so final hardware
	 * quiesce can access registers while clocks and rails are available.
	 */
	ret = pm_runtime_resume_and_get(dev);
	pm_runtime_disable(dev);
	if (ret >= 0) {
		int off_ret = lesson18_runtime_suspend(dev);

		if (off_ret)
			dev_err(dev, "failed to power off on remove: %d\n", off_ret);
		else
			pm_runtime_set_suspended(dev);
		pm_runtime_put_noidle(dev);
	} else if (!pm_runtime_status_suspended(dev)) {
		dev_err(dev, "resume failed during remove: %d\n", ret);
	}
	pm_runtime_dont_use_autosuspend(dev);
}

static const struct of_device_id lesson18_of_match[] = {
	{ .compatible = "example,lesson18-power-demo" },
	{ }
};
MODULE_DEVICE_TABLE(of, lesson18_of_match);

static struct platform_driver lesson18_driver = {
	.probe = lesson18_probe,
	.remove = lesson18_remove,
	.driver = {
		.name = "lesson18-power-demo",
		.of_match_table = lesson18_of_match,
		.pm = pm_ptr(&lesson18_pm_ops),
	},
};
module_platform_driver(lesson18_driver);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Lesson 18 runtime-PM sequencing example (fictional hardware)");
