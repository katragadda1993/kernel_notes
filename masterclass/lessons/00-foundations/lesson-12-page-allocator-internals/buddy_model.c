/*
 * Educational buddy allocator model.
 * This is NOT Linux's allocator and does not model zones, migratetypes,
 * PCP lists, watermarks, NUMA or concurrency. It demonstrates order splitting,
 * coalescing and external fragmentation deterministically.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ORDER 6
#define PAGE_COUNT (1u << MAX_ORDER)

struct buddy_pool {
    bool free_block[MAX_ORDER + 1][PAGE_COUNT];
    bool allocated[PAGE_COUNT];
    unsigned char alloc_order[PAGE_COUNT]; /* order + 1 at allocation head */
};

static void pool_init(struct buddy_pool *p)
{
    memset(p, 0, sizeof(*p));
    p->free_block[MAX_ORDER][0] = true;
}

static unsigned int free_pages(const struct buddy_pool *p)
{
    unsigned int total = 0;
    for (unsigned int order = 0; order <= MAX_ORDER; order++)
        for (unsigned int start = 0; start < PAGE_COUNT; start++)
            if (p->free_block[order][start])
                total += 1u << order;
    return total;
}

static int largest_free_order(const struct buddy_pool *p)
{
    for (int order = MAX_ORDER; order >= 0; order--)
        for (unsigned int start = 0; start < PAGE_COUNT; start++)
            if (p->free_block[order][start])
                return order;
    return -1;
}

static bool invariant_ok(const struct buddy_pool *p)
{
    bool seen[PAGE_COUNT] = { false };
    unsigned int free_count = 0;

    for (unsigned int order = 0; order <= MAX_ORDER; order++) {
        const unsigned int pages = 1u << order;
        for (unsigned int start = 0; start < PAGE_COUNT; start++) {
            if (!p->free_block[order][start])
                continue;
            if (start % pages || start + pages > PAGE_COUNT)
                return false;
            for (unsigned int i = start; i < start + pages; i++) {
                if (seen[i] || p->allocated[i])
                    return false;
                seen[i] = true;
                free_count++;
            }
        }
    }

    for (unsigned int i = 0; i < PAGE_COUNT; i++) {
        if (seen[i] == p->allocated[i])
            return false;
    }
    return free_count == free_pages(p);
}

static int alloc_order(struct buddy_pool *p, unsigned int requested)
{
    if (requested > MAX_ORDER)
        return -1;

    unsigned int found = requested;
    while (found <= MAX_ORDER) {
        bool have = false;
        for (unsigned int start = 0; start < PAGE_COUNT; start++) {
            if (p->free_block[found][start]) {
                have = true;
                break;
            }
        }
        if (have)
            break;
        found++;
    }
    if (found > MAX_ORDER)
        return -1;

    unsigned int start = 0;
    while (!p->free_block[found][start])
        start++;
    p->free_block[found][start] = false;

    while (found > requested) {
        found--;
        p->free_block[found][start + (1u << found)] = true;
    }

    for (unsigned int i = start; i < start + (1u << requested); i++) {
        if (p->allocated[i])
            return -1;
        p->allocated[i] = true;
    }
    p->alloc_order[start] = (unsigned char)(requested + 1);

    if (!invariant_ok(p)) {
        fprintf(stderr, "allocator invariant failed after allocation\n");
        exit(EXIT_FAILURE);
    }
    return (int)start;
}

static bool free_order(struct buddy_pool *p, unsigned int start,
                       unsigned int order)
{
    if (order > MAX_ORDER || start >= PAGE_COUNT ||
        start % (1u << order) || start + (1u << order) > PAGE_COUNT ||
        p->alloc_order[start] != order + 1)
        return false;

    for (unsigned int i = start; i < start + (1u << order); i++) {
        if (!p->allocated[i])
            return false;
    }
    for (unsigned int i = start; i < start + (1u << order); i++)
        p->allocated[i] = false;
    p->alloc_order[start] = 0;

    while (order < MAX_ORDER) {
        const unsigned int buddy = start ^ (1u << order);
        if (!p->free_block[order][buddy])
            break;
        p->free_block[order][buddy] = false;
        if (buddy < start)
            start = buddy;
        order++;
    }
    p->free_block[order][start] = true;

    if (!invariant_ok(p)) {
        fprintf(stderr, "allocator invariant failed after free\n");
        exit(EXIT_FAILURE);
    }
    return true;
}

static void show(const char *label, const struct buddy_pool *p)
{
    printf("%-30s free_pages=%2u largest_order=%d\n",
           label, free_pages(p), largest_free_order(p));
}

int main(void)
{
    struct buddy_pool p;
    int a, b;

    puts("Buddy allocator model: 64 base pages, 4 KiB each (256 KiB total)");
    pool_init(&p);
    show("initial", &p);

    a = alloc_order(&p, 2);
    b = alloc_order(&p, 3);
    if (a != 0 || b != 8)
        return EXIT_FAILURE;
    printf("alloc order 2 -> start=%d pages=%u\n", a, 1u << 2);
    printf("alloc order 3 -> start=%d pages=%u\n", b, 1u << 3);
    show("after split allocations", &p);

    if (!free_order(&p, (unsigned int)a, 2) ||
        !free_order(&p, (unsigned int)b, 3))
        return EXIT_FAILURE;
    show("after coalescing frees", &p);

    pool_init(&p);
    int singles[PAGE_COUNT];
    for (unsigned int i = 0; i < PAGE_COUNT; i++) {
        singles[i] = alloc_order(&p, 0);
        if (singles[i] < 0)
            return EXIT_FAILURE;
    }
    for (unsigned int i = 0; i < PAGE_COUNT; i += 2)
        if (!free_order(&p, (unsigned int)singles[i], 0))
            return EXIT_FAILURE;
    show("fragmented: free every other page", &p);
    printf("request order 3 (8 contiguous pages) -> %s\n",
           alloc_order(&p, 3) < 0 ? "FAIL as expected" : "unexpected success");

    for (unsigned int i = 1; i < PAGE_COUNT; i += 2)
        if (!free_order(&p, (unsigned int)singles[i], 0))
            return EXIT_FAILURE;
    show("after freeing remaining pages", &p);
    printf("request order 3 after coalescing -> start=%d\n", alloc_order(&p, 3));

    puts("PASS: split, allocate, free, coalesce and fragmentation invariants");
    return EXIT_SUCCESS;
}
