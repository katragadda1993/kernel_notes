// SPDX-License-Identifier: GPL-2.0
/*
 * Illustrative platform IRQ consumer for Lesson 17.
 * Register offsets and bits are fictional; this is a compile-only example.
 */
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/property.h>

#define DEMO_REG_STATUS       0x00
#define DEMO_REG_MASK_SET     0x04
#define DEMO_REG_MASK_CLEAR   0x08
#define DEMO_REG_ACK          0x0c
#define DEMO_IRQ_PENDING      BIT(0)
#define DEMO_IRQ_SOURCE       BIT(0)

struct lesson17_dev {
	void __iomem *base;
	int irq;
	bool stopping;
};

static irqreturn_t lesson17_irq_top(int irq, void *data)
{
	struct lesson17_dev *ldev = data;
	u32 status;

	status = readl(ldev->base + DEMO_REG_STATUS);
	if (!(status & DEMO_IRQ_PENDING))
		return IRQ_NONE;

	/* Hard-IRQ-safe MMIO only: mask this peripheral's interrupt source. */
	writel(DEMO_IRQ_SOURCE, ldev->base + DEMO_REG_MASK_SET);
	readl(ldev->base + DEMO_REG_MASK_SET); /* flush posted write if required */

	if (READ_ONCE(ldev->stopping))
		return IRQ_HANDLED;

	return IRQ_WAKE_THREAD;
}

static irqreturn_t lesson17_irq_thread(int irq, void *data)
{
	struct lesson17_dev *ldev = data;
	u32 status;

	/* Thread context may sleep; keep the example's service short. */
	status = readl(ldev->base + DEMO_REG_STATUS);
	if (status & DEMO_IRQ_PENDING)
		writel(status, ldev->base + DEMO_REG_ACK);

	if (!READ_ONCE(ldev->stopping))
		writel(DEMO_IRQ_SOURCE, ldev->base + DEMO_REG_MASK_CLEAR);

	return IRQ_HANDLED;
}

static int lesson17_probe(struct platform_device *pdev)
{
	struct lesson17_dev *ldev;
	int ret;

	ldev = devm_kzalloc(&pdev->dev, sizeof(*ldev), GFP_KERNEL);
	if (!ldev)
		return -ENOMEM;

	ldev->base = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(ldev->base))
		return dev_err_probe(&pdev->dev, PTR_ERR(ldev->base),
				     "failed to map registers\n");

	ldev->irq = platform_get_irq(pdev, 0);
	if (ldev->irq < 0)
		return dev_err_probe(&pdev->dev, ldev->irq,
				     "failed to get IRQ\n");

	platform_set_drvdata(pdev, ldev);

	/* Trigger type is supplied by firmware/irqdomain, not guessed here. */
	ret = devm_request_threaded_irq(&pdev->dev, ldev->irq,
					lesson17_irq_top,
					lesson17_irq_thread,
					IRQF_ONESHOT,
					dev_name(&pdev->dev), ldev);
	if (ret)
		return dev_err_probe(&pdev->dev, ret,
				     "failed to request threaded IRQ\n");

	/* Enable the peripheral source only after the handler is installed. */
	writel(DEMO_IRQ_SOURCE, ldev->base + DEMO_REG_MASK_CLEAR);
	return 0;
}

static void lesson17_remove(struct platform_device *pdev)
{
	struct lesson17_dev *ldev = platform_get_drvdata(pdev);

	WRITE_ONCE(ldev->stopping, true);
	/* Stop the device from generating more interrupts before synchronization. */
	writel(DEMO_IRQ_SOURCE, ldev->base + DEMO_REG_MASK_SET);
	readl(ldev->base + DEMO_REG_MASK_SET);
	synchronize_irq(ldev->irq);
	/* devres releases the IRQ after remove() returns. */
}

static const struct of_device_id lesson17_of_match[] = {
	{ .compatible = "example,lesson17-irq-demo" },
	{ }
};
MODULE_DEVICE_TABLE(of, lesson17_of_match);

static struct platform_driver lesson17_driver = {
	.probe = lesson17_probe,
	.remove = lesson17_remove,
	.driver = {
		.name = "lesson17-irq-demo",
		.of_match_table = lesson17_of_match,
	},
};
module_platform_driver(lesson17_driver);

MODULE_DESCRIPTION("Lesson 17 threaded IRQ consumer example (fictional hardware)");
MODULE_LICENSE("GPL");
