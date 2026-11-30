// SPDX-License-Identifier: GPL-2.0
/*
 * Lesson 16: illustrative platform-driver lifecycle example.
 * The compatible/HID and register layout are fictional. Do not bind this
 * module to real hardware; it is provided to teach the driver-core APIs.
 */
#include <linux/acpi.h>
#include <linux/clk.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/reset.h>

#define DEMO_ID_OFFSET 0x00

static void lesson16_clk_disable(void *data)
{
	clk_disable_unprepare(data);
}

static void lesson16_reset_assert(void *data)
{
	reset_control_assert(data);
}

static int lesson16_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct reset_control *rst;
	struct clk *clk;
	void __iomem *base;
	int irq, ret;
	u32 id;

	/* A missing provider is represented by -EPROBE_DEFER, not absence. */
	clk = devm_clk_get_optional(dev, "core");
	if (IS_ERR(clk))
		return dev_err_probe(dev, PTR_ERR(clk), "failed to get core clock\n");

	if (clk) {
		ret = clk_prepare_enable(clk);
		if (ret)
			return dev_err_probe(dev, ret, "failed to enable core clock\n");

		ret = devm_add_action_or_reset(dev, lesson16_clk_disable, clk);
		if (ret)
			return ret;
	}

	rst = devm_reset_control_get_optional_exclusive(dev, "core");
	if (IS_ERR(rst))
		return dev_err_probe(dev, PTR_ERR(rst), "failed to get reset\n");

	if (rst) {
		ret = reset_control_deassert(rst);
		if (ret)
			return dev_err_probe(dev, ret, "failed to deassert reset\n");

		ret = devm_add_action_or_reset(dev, lesson16_reset_assert, rst);
		if (ret)
			return ret;
	}

	/* Requests the memory region and creates an __iomem mapping. */
	base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(base))
		return dev_err_probe(dev, PTR_ERR(base), "failed to map register resource\n");

	irq = platform_get_irq_optional(pdev, 0);
	if (irq == -EPROBE_DEFER)
		return dev_err_probe(dev, irq, "interrupt provider is not ready\n");
	if (irq < 0 && irq != -ENXIO)
		return dev_err_probe(dev, irq, "failed to get optional IRQ\n");

	/* Illustrative read-only ID register; real offsets come from the spec. */
	id = readl(base + DEMO_ID_OFFSET);
	dev_info(dev, "example block probed: id=0x%08x irq=%d\n", id, irq);
	return 0;
}

static void lesson16_remove(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "example block removed\n");
	/* Real drivers must stop DMA, mask/ack IRQs and quiesce callbacks first. */
}

static const struct of_device_id lesson16_of_match[] = {
	{ .compatible = "example,lesson16-platform-demo" },
	{ }
};
MODULE_DEVICE_TABLE(of, lesson16_of_match);

static const struct acpi_device_id lesson16_acpi_match[] = {
	{ "EXM0001", 0 },
	{ }
};
MODULE_DEVICE_TABLE(acpi, lesson16_acpi_match);

static struct platform_driver lesson16_driver = {
	.probe = lesson16_probe,
	.remove = lesson16_remove,
	.driver = {
		.name = "lesson16-platform-demo",
		.of_match_table = lesson16_of_match,
		.acpi_match_table = ACPI_PTR(lesson16_acpi_match),
	},
};
module_platform_driver(lesson16_driver);

MODULE_DESCRIPTION("Linux kernel masterclass Lesson 16 platform driver example");
MODULE_AUTHOR("Linux Kernel Masterclass");
MODULE_LICENSE("GPL");
