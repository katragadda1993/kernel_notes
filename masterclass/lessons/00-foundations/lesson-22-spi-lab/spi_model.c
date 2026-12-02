/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Educational SPI message/transfer planner; not a kernel emulator. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

struct spi_mode_info {
    bool cpol;
    bool cpha;
    const char *leading_edge;
    const char *sample_edge;
};

struct spi_caps {
    uint32_t max_speed_hz;
    size_t max_transfer_size;
    size_t max_message_size;
    unsigned int fifo_depth;
    unsigned int fifo_width_bits;
    unsigned int dma_min_words;
    bool dma_available;
};

struct spi_plan {
    unsigned int bytes_per_word;
    size_t words;
    unsigned int words_per_fifo_entry;
    size_t fifo_capacity_words;
    bool use_dma;
};

struct spi_segment {
    size_t len;
    bool cs_change;
};

static int decode_mode(unsigned int mode, struct spi_mode_info *out)
{
    if (!out || mode > 3)
        return -EINVAL;

    out->cpol = !!(mode & 2U);
    out->cpha = !!(mode & 1U);
    out->leading_edge = out->cpol ? "falling" : "rising";
    out->sample_edge = out->cpha ? (out->cpol ? "rising" : "falling")
                                 : out->leading_edge;
    return 0;
}

static int plan_transfer(const struct spi_caps *caps, size_t len,
                         unsigned int bits_per_word, uint32_t speed_hz,
                         struct spi_plan *plan)
{
    unsigned int packing_bits;

    if (!caps || !plan || !len || !bits_per_word || bits_per_word > 32)
        return -EINVAL;
    if (!speed_hz || speed_hz > caps->max_speed_hz)
        return -ERANGE;
    if (len > caps->max_transfer_size)
        return -EMSGSIZE;

    plan->bytes_per_word = (bits_per_word + 7U) / 8U;
    if (len % plan->bytes_per_word)
        return -EINVAL;

    plan->words = len / plan->bytes_per_word;
    packing_bits = bits_per_word < 8U ? 8U : bits_per_word;
    if (caps->fifo_width_bits % packing_bits)
        plan->words_per_fifo_entry = 1U;
    else
        plan->words_per_fifo_entry = caps->fifo_width_bits / packing_bits;

    if (!plan->words_per_fifo_entry || !caps->fifo_depth)
        return -EINVAL;

    plan->fifo_capacity_words =
        (size_t)caps->fifo_depth * plan->words_per_fifo_entry;
    plan->use_dma = false;

    if (plan->words > plan->fifo_capacity_words) {
        if (!caps->dma_available || plan->words < caps->dma_min_words)
            return -EMSGSIZE;
        plan->use_dma = true;
    }

    return 0;
}

static int plan_message(const struct spi_segment *segments, size_t nsegments,
                        bool *keep_cs_at_end, size_t *cs_toggles)
{
    size_t i;

    if (!segments || !nsegments || !keep_cs_at_end || !cs_toggles)
        return -EINVAL;

    *cs_toggles = 0;
    for (i = 0; i + 1 < nsegments; i++) {
        if (segments[i].cs_change)
            (*cs_toggles)++;
    }
    *keep_cs_at_end = segments[nsegments - 1].cs_change;
    return 0;
}

static int adjust_mem_data(size_t header_bytes, size_t requested_data,
                           size_t max_transfer, size_t max_message,
                           size_t *adjusted_data)
{
    size_t room;

    if (!adjusted_data || !requested_data || header_bytes >= max_message)
        return -EINVAL;
    room = max_message - header_bytes;
    if (room > max_transfer)
        room = max_transfer;
    *adjusted_data = requested_data < room ? requested_data : room;
    return *adjusted_data ? 0 : -EMSGSIZE;
}

static int dma_mapping_pair(unsigned int map_device, unsigned int unmap_device)
{
    if (!map_device || !unmap_device)
        return -EINVAL;
    return map_device == unmap_device ? 0 : -EXDEV;
}

static unsigned int failures;

#define CHECK(name, expr) do { \
    if (expr) { \
        printf("PASS: %s\n", name); \
    } else { \
        printf("FAIL: %s\n", name); \
        failures++; \
    } \
} while (0)

int main(void)
{
    struct spi_mode_info mode;
    struct spi_plan plan;
    struct spi_caps caps = {
        .max_speed_hz = 50000000U,
        .max_transfer_size = 4096U,
        .max_message_size = 8192U,
        .fifo_depth = 8U,
        .fifo_width_bits = 32U,
        .dma_min_words = 16U,
        .dma_available = true,
    };
    struct spi_segment message[] = {
        { .len = 1U, .cs_change = false },
        { .len = 4U, .cs_change = true },
        { .len = 8U, .cs_change = false },
    };
    size_t toggles = 0, adjusted = 0;
    bool keep_cs = false;
    int ret;

    CHECK("SPI mode 0: CPOL=0, CPHA=0, sample on rising leading edge",
          decode_mode(0, &mode) == 0 && !mode.cpol && !mode.cpha &&
          strcmp(mode.sample_edge, "rising") == 0);
    CHECK("SPI mode 3: CPOL=1, CPHA=1, sample on rising trailing edge",
          decode_mode(3, &mode) == 0 && mode.cpol && mode.cpha &&
          strcmp(mode.sample_edge, "rising") == 0);

    ret = plan_transfer(&caps, 5U, 4U, 2500000U, &plan);
    CHECK("4-bit words occupy one byte each in memory (5 bytes = 5 words)",
          ret == 0 && plan.bytes_per_word == 1U && plan.words == 5U &&
          plan.words_per_fifo_entry == 4U && !plan.use_dma);

    ret = plan_transfer(&caps, 10U, 16U, 10000000U, &plan);
    CHECK("16-bit words use two storage bytes (10 bytes = 5 words)",
          ret == 0 && plan.bytes_per_word == 2U && plan.words == 5U &&
          plan.words_per_fifo_entry == 2U);

    ret = plan_transfer(&caps, 128U, 8U, 12000000U, &plan);
    CHECK("large transfer selects DMA after FIFO capacity is exceeded",
          ret == 0 && plan.words == 128U && plan.fifo_capacity_words == 32U &&
          plan.use_dma);

    ret = plan_transfer(&caps, 5U, 16U, 1000000U, &plan);
    CHECK("reject a transfer whose byte length is not whole storage words",
          ret == -EINVAL);

    ret = plan_message(message, ARRAY_SIZE(message), &keep_cs, &toggles);
    CHECK("message keeps CS across ordinary segments, toggles once, and honors final keep-CS",
          ret == 0 && toggles == 1U && !keep_cs);

    ret = adjust_mem_data(5U, 4096U, 2048U, 1024U, &adjusted);
    CHECK("SPI-MEM data length is bounded by transfer and message header limits",
          ret == 0 && adjusted == 1019U);

    CHECK("DMA mapping and unmapping use the same per-channel DMA device",
          dma_mapping_pair(7U, 7U) == 0);
    CHECK("mismatched DMA mapping device is detected",
          dma_mapping_pair(7U, 3U) == -EXDEV);

    printf("SUMMARY: %u failure(s)\n", failures);
    return failures ? 1 : 0;
}
