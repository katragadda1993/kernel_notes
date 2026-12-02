// SPDX-License-Identifier: GPL-2.0
/* Compile-only illustrative SPI peripheral driver. The compatible is fictional. */
#include <linux/module.h>
#include <linux/of.h>
#include <linux/spi/spi.h>

#define DEMO_ID_REG 0x00

static int lesson22_spi_probe(struct spi_device *spi)
{
    u8 reg = DEMO_ID_REG;
    u8 id = 0;
    int ret;

    spi->mode = SPI_MODE_0;
    spi->bits_per_word = 8;
    spi->max_speed_hz = min(spi->max_speed_hz, 1000000U);

    ret = spi_setup(spi);
    if (ret)
        return dev_err_probe(&spi->dev, ret, "spi_setup failed\n");

    /* One combined command/read transaction; no hardware is assumed here. */
    ret = spi_write_then_read(spi, &reg, sizeof(reg), &id, sizeof(id));
    if (ret)
        return dev_err_probe(&spi->dev, ret, "ID read failed\n");

    dev_info(&spi->dev, "example device ID: 0x%02x\n", id);
    return 0;
}

static const struct of_device_id lesson22_spi_of_match[] = {
    { .compatible = "example,lesson22-spi-sensor" },
    { }
};
MODULE_DEVICE_TABLE(of, lesson22_spi_of_match);

static const struct spi_device_id lesson22_spi_ids[] = {
    { "lesson22-spi-sensor", 0 },
    { }
};
MODULE_DEVICE_TABLE(spi, lesson22_spi_ids);

static struct spi_driver lesson22_spi_driver = {
    .driver = {
        .name = "lesson22-spi-sensor",
        .of_match_table = lesson22_spi_of_match,
    },
    .probe = lesson22_spi_probe,
    .id_table = lesson22_spi_ids,
};
module_spi_driver(lesson22_spi_driver);

MODULE_DESCRIPTION("Lesson 22 illustrative SPI client driver");
MODULE_AUTHOR("OpenAI educational example");
MODULE_LICENSE("GPL");
