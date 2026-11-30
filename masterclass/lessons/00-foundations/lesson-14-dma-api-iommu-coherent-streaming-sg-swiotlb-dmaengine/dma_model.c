/*
 * Educational DMA API model for Lesson 14.
 * NOT the Linux DMA mapper; does not perform real DMA.
 */
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define DMA_MASK_32 UINT64_C(0xffffffff)
#define BOUNDARY_64K UINT64_C(0xffff)
#define MAX_SEGMENT UINT64_C(8192)

struct input_sg { uint64_t phys; size_t len; };
struct dma_segment { uint64_t phys, dma; size_t len; };
enum owner_state { OWNER_UNMAPPED, OWNER_DEVICE, OWNER_CPU };
enum dma_dir { DIR_TO_DEVICE, DIR_FROM_DEVICE, DIR_BIDIRECTIONAL };
struct mapping { enum owner_state owner; bool completed; enum dma_dir dir; };

static bool add_overflow_u64(uint64_t a, uint64_t b, uint64_t *out)
{
    if (UINT64_MAX - a < b)
        return true;
    *out = a + b;
    return false;
}

static bool within_mask(uint64_t addr, size_t len, uint64_t mask)
{
    uint64_t last;
    if (!len || add_overflow_u64(addr, (uint64_t)len - 1, &last))
        return false;
    return last <= mask;
}

static bool within_boundary(uint64_t addr, size_t len, uint64_t mask)
{
    uint64_t last;
    if (!len || add_overflow_u64(addr, (uint64_t)len - 1, &last))
        return false;
    return (addr & ~mask) == (last & ~mask);
}

/* Simplified model: coalesce physically adjacent inputs; assign synthetic IOVAs. */
static int model_map_sg(const struct input_sg *in, int orig_nents,
                        struct dma_segment *out, int out_cap,
                        size_t max_segment, uint64_t boundary_mask,
                        uint64_t dma_mask)
{
    int mapped = 0;
    uint64_t next_iova = UINT64_C(0x80000000);

    for (int i = 0; i < orig_nents; i++) {
        uint64_t phys_end;
        if (!in[i].len || in[i].len > max_segment)
            return -E2BIG;

        if (mapped > 0 &&
            !add_overflow_u64(out[mapped - 1].phys,
                              (uint64_t)out[mapped - 1].len, &phys_end) &&
            phys_end == in[i].phys &&
            out[mapped - 1].len <= max_segment - in[i].len) {
            size_t new_len = out[mapped - 1].len + in[i].len;
            if (within_boundary(out[mapped - 1].dma, new_len, boundary_mask)) {
                out[mapped - 1].len = new_len;
                continue;
            }
        }

        if (mapped == out_cap ||
            !within_mask(next_iova, in[i].len, dma_mask) ||
            !within_boundary(next_iova, in[i].len, boundary_mask))
            return -ERANGE;

        out[mapped].phys = in[i].phys;
        out[mapped].dma = next_iova;
        out[mapped].len = in[i].len;
        mapped++;
        next_iova += UINT64_C(0x10000);
    }
    return mapped;
}

static int model_unmap_sg(int original_nents, int supplied_nents)
{
    return original_nents == supplied_nents ? 0 : -EINVAL;
}

static int mapping_init(struct mapping *m, enum dma_dir dir)
{
    m->dir = dir;
    m->owner = OWNER_DEVICE;
    m->completed = false;
    return 0;
}

static int device_complete(struct mapping *m)
{
    if (m->owner != OWNER_DEVICE || m->completed)
        return -EINVAL;
    m->completed = true;
    return 0;
}

static int sync_for_cpu(struct mapping *m)
{
    if (m->owner != OWNER_DEVICE || !m->completed)
        return -EBUSY;
    m->owner = OWNER_CPU;
    m->completed = false;
    return 0;
}

static int sync_for_device(struct mapping *m)
{
    if (m->owner != OWNER_CPU)
        return -EBUSY;
    m->owner = OWNER_DEVICE;
    m->completed = false;
    return 0;
}

static int mapping_unmap(struct mapping *m)
{
    if (m->owner == OWNER_UNMAPPED ||
        (m->owner == OWNER_DEVICE && !m->completed))
        return -EBUSY;
    m->owner = OWNER_UNMAPPED;
    m->completed = false;
    return 0;
}

static const char *owner_name(enum owner_state s)
{
    switch (s) {
    case OWNER_UNMAPPED: return "UNMAPPED";
    case OWNER_DEVICE: return "DEVICE";
    case OWNER_CPU: return "CPU";
    }
    return "INVALID";
}

static void require_ok(const char *what, int rc)
{
    if (rc) {
        fprintf(stderr, "FAIL: %s: %d\n", what, rc);
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    const struct input_sg sg[] = {
        { UINT64_C(0x110000000), 4096 },
        { UINT64_C(0x110001000), 4096 },
        { UINT64_C(0x110010000), 4096 },
        { UINT64_C(0x110011000), 4096 },
        { UINT64_C(0x110020000), 4096 },
    };
    struct dma_segment mapped[ARRAY_SIZE(sg)] = { 0 };
    const int orig_nents = (int)ARRAY_SIZE(sg);
    int mapped_nents;
    struct mapping m;

    puts("Lesson 14: DMA API model (not a real kernel DMA mapping)");
    printf("device DMA mask: 0x%" PRIx64 " (32-bit)\n", DMA_MASK_32);
    printf("original SG entries: %d\n", orig_nents);

    mapped_nents = model_map_sg(sg, orig_nents, mapped,
                                (int)ARRAY_SIZE(mapped), MAX_SEGMENT,
                                BOUNDARY_64K, DMA_MASK_32);
    if (mapped_nents < 0) {
        fprintf(stderr, "FAIL: model_map_sg: %d\n", mapped_nents);
        return EXIT_FAILURE;
    }

    printf("mapped DMA segments: %d\n", mapped_nents);
    for (int i = 0; i < mapped_nents; i++)
        printf("  segment[%d]: phys=0x%09" PRIx64
               " -> dma/IOVA=0x%08" PRIx64 " len=%zu\n",
               i, mapped[i].phys, mapped[i].dma, mapped[i].len);

    printf("unmap argument required by DMA API: original nents=%d\n",
           orig_nents);
    if (mapped_nents >= orig_nents ||
        model_unmap_sg(orig_nents, mapped_nents) != -EINVAL ||
        model_unmap_sg(orig_nents, orig_nents) != 0) {
        fprintf(stderr, "FAIL: SG merge/unmap count invariant\n");
        return EXIT_FAILURE;
    }
    puts("SG unmap count check: mapped count rejected; original count accepted");

    if (within_mask(sg[0].phys, sg[0].len, DMA_MASK_32) ||
        !within_mask(mapped[0].dma, mapped[0].len, DMA_MASK_32)) {
        fprintf(stderr, "FAIL: expected high phys to map to low 32-bit IOVA\n");
        return EXIT_FAILURE;
    }
    puts("32-bit mask check: high physical RAM is reachable through low IOVA");

    if (within_boundary(UINT64_C(0x8000f000), 8192, BOUNDARY_64K)) {
        fprintf(stderr, "FAIL: segment crossed the modeled 64 KiB boundary\n");
        return EXIT_FAILURE;
    }
    puts("64 KiB segment-boundary check: crossing range rejected");

    require_ok("mapping_init", mapping_init(&m, DIR_FROM_DEVICE));
    printf("map: owner=%s\n", owner_name(m.owner));
    require_ok("device_complete #1", device_complete(&m));
    require_ok("sync_for_cpu #1", sync_for_cpu(&m));
    printf("sync_for_cpu: owner=%s (CPU may inspect received data)\n",
           owner_name(m.owner));
    require_ok("sync_for_device #2", sync_for_device(&m));
    printf("sync_for_device: owner=%s (device may reuse buffer)\n",
           owner_name(m.owner));
    require_ok("device_complete #2", device_complete(&m));
    require_ok("sync_for_cpu #2", sync_for_cpu(&m));
    require_ok("unmap", mapping_unmap(&m));
    printf("unmap after completion: owner=%s\n", owner_name(m.owner));

    puts("PASS: SG count, DMA mask and streaming ownership model");
    return EXIT_SUCCESS;
}
