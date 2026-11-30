/* SPDX-License-Identifier: MIT
 * Educational userspace model for Linux DMAengine provider concepts.
 * This is NOT a kernel DMA provider and does not touch hardware.
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RING_SIZE 4
#define PCM_BUFFER_BYTES 16384U
#define PCM_PERIOD_BYTES 4096U

enum desc_state {
    DESC_FREE = 0,
    DESC_SUBMITTED,
    DESC_ISSUED,
    DESC_ACTIVE,
    DESC_COMPLETE,
    DESC_ABORTED
};

struct hw_desc {
    uint32_t cookie;
    size_t total_len;
    size_t residue;
    enum desc_state state;
};

struct provider_model {
    struct hw_desc ring[RING_SIZE];
    unsigned int submit_head;
    unsigned int issue_head;
    unsigned int active_slot;
    bool active_valid;
    uint32_t next_cookie;
    unsigned int callbacks;
};

struct cyclic_model {
    size_t buffer_bytes;
    size_t period_bytes;
    size_t position;
    size_t residue;
    unsigned int periods;
    unsigned int callbacks;
    bool running;
};

static void provider_init(struct provider_model *p)
{
    memset(p, 0, sizeof(*p));
    p->next_cookie = 1;
}

static int provider_submit(struct provider_model *p, size_t bytes,
                           uint32_t *cookie)
{
    struct hw_desc *d = &p->ring[p->submit_head];

    if (!bytes || d->state == DESC_SUBMITTED || d->state == DESC_ISSUED ||
        d->state == DESC_ACTIVE)
        return -1;

    d->cookie = p->next_cookie++;
    d->total_len = bytes;
    d->residue = bytes;
    d->state = DESC_SUBMITTED;
    *cookie = d->cookie;
    p->submit_head = (p->submit_head + 1U) % RING_SIZE;
    return 0;
}

static void provider_issue_pending(struct provider_model *p)
{
    unsigned int i;

    for (i = 0; i < RING_SIZE; i++) {
        struct hw_desc *d = &p->ring[i];
        if (d->state == DESC_SUBMITTED)
            d->state = DESC_ISSUED;
    }
}

static void provider_start_next(struct provider_model *p)
{
    unsigned int i;

    if (p->active_valid)
        return;

    for (i = 0; i < RING_SIZE; i++) {
        unsigned int slot = (p->issue_head + i) % RING_SIZE;
        if (p->ring[slot].state == DESC_ISSUED) {
            p->ring[slot].state = DESC_ACTIVE;
            p->active_slot = slot;
            p->active_valid = true;
            p->issue_head = (slot + 1U) % RING_SIZE;
            return;
        }
    }
}

static bool provider_tx_status(const struct provider_model *p,
                               uint32_t cookie, size_t *residue)
{
    unsigned int i;

    for (i = 0; i < RING_SIZE; i++) {
        const struct hw_desc *d = &p->ring[i];
        if (d->cookie != cookie)
            continue;
        *residue = d->residue;
        return d->state != DESC_FREE && d->state != DESC_ABORTED;
    }
    return false;
}

static void provider_progress(struct provider_model *p, size_t bytes)
{
    struct hw_desc *d;

    assert(p->active_valid);
    d = &p->ring[p->active_slot];
    assert(d->state == DESC_ACTIVE);
    assert(bytes <= d->residue);
    d->residue -= bytes;
}

static void provider_complete_irq(struct provider_model *p)
{
    struct hw_desc *d;

    assert(p->active_valid);
    d = &p->ring[p->active_slot];
    assert(d->state == DESC_ACTIVE && d->residue == 0);
    d->state = DESC_COMPLETE;
    p->callbacks++;
    p->active_valid = false;
    provider_start_next(p);
}

static void provider_terminate_all(struct provider_model *p)
{
    unsigned int i;

    /* Model: hardware is first stopped, then all outstanding work is aborted. */
    p->active_valid = false;
    for (i = 0; i < RING_SIZE; i++) {
        if (p->ring[i].state == DESC_SUBMITTED ||
            p->ring[i].state == DESC_ISSUED ||
            p->ring[i].state == DESC_ACTIVE)
            p->ring[i].state = DESC_ABORTED;
    }
}

static int cyclic_prep(struct cyclic_model *c, size_t buffer_bytes,
                       size_t period_bytes)
{
    if (!buffer_bytes || !period_bytes || buffer_bytes % period_bytes)
        return -1;

    memset(c, 0, sizeof(*c));
    c->buffer_bytes = buffer_bytes;
    c->period_bytes = period_bytes;
    c->residue = buffer_bytes;
    c->running = true;
    return 0;
}

static void cyclic_period_irq(struct cyclic_model *c)
{
    assert(c->running);
    c->position += c->period_bytes;
    if (c->position == c->buffer_bytes)
        c->position = 0;
    c->residue = c->buffer_bytes - c->position;
    if (!c->residue)
        c->residue = c->buffer_bytes;
    c->periods++;
    c->callbacks++;
}

static void test_queue_and_residue(void)
{
    struct provider_model p;
    uint32_t first, second;
    size_t residue;

    provider_init(&p);
    assert(provider_submit(&p, 8192, &first) == 0);
    assert(provider_submit(&p, 4096, &second) == 0);
    provider_issue_pending(&p);
    provider_start_next(&p);

    assert(provider_tx_status(&p, second, &residue));
    assert(residue == 4096);
    provider_progress(&p, 2048);
    assert(provider_tx_status(&p, first, &residue));
    assert(residue == 6144);
    assert(provider_tx_status(&p, second, &residue));
    assert(residue == 4096);
    puts("[PASS] active and queued cookies report correct residue");
}

static void test_completion_order(void)
{
    struct provider_model p;
    uint32_t first, second;
    size_t residue;

    provider_init(&p);
    assert(provider_submit(&p, 1024, &first) == 0);
    assert(provider_submit(&p, 512, &second) == 0);
    provider_issue_pending(&p);
    provider_start_next(&p);
    provider_progress(&p, 1024);
    provider_complete_irq(&p);
    assert(p.callbacks == 1);
    assert(p.active_valid);
    assert(p.ring[p.active_slot].cookie == second);
    provider_progress(&p, 512);
    provider_complete_irq(&p);
    assert(p.callbacks == 2);
    assert(!provider_tx_status(&p, first, &residue) || residue == 0);
    puts("[PASS] completion retires descriptor and starts next queued transfer");
}

static void test_cyclic_wrap_and_residue(void)
{
    struct cyclic_model c;
    const size_t expected[] = {12288, 8192, 4096, 16384, 12288, 8192};
    unsigned int i;

    assert(cyclic_prep(&c, PCM_BUFFER_BYTES, PCM_PERIOD_BYTES) == 0);
    for (i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        cyclic_period_irq(&c);
        assert(c.residue == expected[i]);
    }
    assert(c.periods == 6 && c.callbacks == 6);
    puts("[PASS] cyclic period callbacks and whole-buffer residue wrap correctly");
}

static void test_invalid_cyclic_geometry(void)
{
    struct cyclic_model c;

    assert(cyclic_prep(&c, 16384, 3000) != 0);
    assert(cyclic_prep(&c, 0, 4096) != 0);
    assert(cyclic_prep(&c, 16384, 0) != 0);
    puts("[PASS] invalid cyclic buffer/period geometry is rejected");
}

static void test_termination_suppresses_callbacks(void)
{
    struct provider_model p;
    uint32_t first, second;

    provider_init(&p);
    assert(provider_submit(&p, 8192, &first) == 0);
    assert(provider_submit(&p, 4096, &second) == 0);
    provider_issue_pending(&p);
    provider_start_next(&p);
    provider_progress(&p, 1024);
    provider_terminate_all(&p);
    assert(!p.active_valid);
    assert(p.callbacks == 0);
    assert(p.ring[0].state == DESC_ABORTED);
    assert(p.ring[1].state == DESC_ABORTED);
    puts("[PASS] terminate aborts active and queued work without completion callbacks");
}

static void test_ring_capacity(void)
{
    struct provider_model p;
    uint32_t cookie;
    unsigned int i;

    provider_init(&p);
    for (i = 0; i < RING_SIZE; i++)
        assert(provider_submit(&p, 256, &cookie) == 0);
    assert(provider_submit(&p, 256, &cookie) != 0);
    puts("[PASS] descriptor ring rejects submission when all slots are owned");
}

int main(void)
{
    test_queue_and_residue();
    test_completion_order();
    test_cyclic_wrap_and_residue();
    test_invalid_cyclic_geometry();
    test_termination_suppresses_callbacks();
    test_ring_capacity();
    puts("All 6 provider-model tests passed.");
    return 0;
}
