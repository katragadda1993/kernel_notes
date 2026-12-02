/*
 * Lesson 20: USB URB lifetime and xHCI transfer-ring teaching model.
 * This is a userspace model, NOT a USB host-controller implementation.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RING_SLOTS 8u
#define RING_USABLE (RING_SLOTS - 1u) /* last slot models a Link TRB */

enum urb_state {
    URB_IDLE,
    URB_SUBMITTED,
    URB_UNLINK_PENDING,
};

struct urb_model {
    unsigned int id;
    enum urb_state state;
    int status;
    unsigned int refs;
    unsigned int reject;
    bool anchored;
    unsigned int callbacks;
};

static int urb_anchor(struct urb_model *u)
{
    if (u->anchored)
        return -EALREADY;
    u->anchored = true;
    u->refs++;
    return 0;
}

static void urb_unanchor(struct urb_model *u)
{
    if (!u->anchored)
        return;
    u->anchored = false;
    if (u->refs > 1)
        u->refs--;
}

static int urb_submit(struct urb_model *u)
{
    if (u->reject)
        return -EPERM;
    if (u->state != URB_IDLE)
        return -EBUSY;
    u->state = URB_SUBMITTED;
    u->status = -EINPROGRESS;
    u->refs++; /* host-controller ownership until giveback */
    return 0;
}

static void urb_complete(struct urb_model *u, int status,
                         bool completion_tries_resubmit, int *resubmit_result)
{
    if (u->state != URB_SUBMITTED && u->state != URB_UNLINK_PENDING)
        return;
    u->status = status;
    u->state = URB_IDLE;
    urb_unanchor(u); /* usbcore drops anchor ownership before callback */
    u->callbacks++;
    if (u->refs > 1)
        u->refs--; /* giveback drops HCD ownership */
    if (completion_tries_resubmit)
        *resubmit_result = urb_submit(u);
}

static int urb_unlink(struct urb_model *u)
{
    if (u->state != URB_SUBMITTED)
        return -EIDRM;
    u->state = URB_UNLINK_PENDING;
    return -EINPROGRESS; /* completion is still asynchronous */
}

static void urb_kill(struct urb_model *u, bool completion_tries_resubmit,
                     int *resubmit_result)
{
    u->reject++;
    if (u->state == URB_SUBMITTED || u->state == URB_UNLINK_PENDING)
        urb_complete(u, -ENOENT, completion_tries_resubmit, resubmit_result);
    /* A real usb_kill_urb() waits for the completion callback to finish. */
    u->reject--;
}

static void urb_poison(struct urb_model *u, int *resubmit_result)
{
    u->reject++;
    if (u->state == URB_SUBMITTED || u->state == URB_UNLINK_PENDING)
        urb_complete(u, -ENOENT, true, resubmit_result);
}

static void urb_unpoison(struct urb_model *u)
{
    if (u->reject)
        u->reject--;
}

struct trb_model {
    uint32_t id;
    uint8_t cycle;
    bool valid;
};

struct ring_model {
    struct trb_model slots[RING_SLOTS];
    unsigned int enq;
    unsigned int deq;
    unsigned int used;
    uint8_t producer_cycle;
    uint8_t consumer_cycle;
};

static void ring_init(struct ring_model *r)
{
    memset(r, 0, sizeof(*r));
    r->producer_cycle = 1;
    r->consumer_cycle = 1;
}

static int ring_enqueue(struct ring_model *r, uint32_t id)
{
    struct trb_model *t;
    if (r->used == RING_USABLE)
        return -ENOSPC;
    t = &r->slots[r->enq];
    if (t->valid)
        return -EUCLEAN;
    /* Model payload writes followed by a DMA write barrier and cycle publish. */
    t->id = id;
    t->valid = true;
    t->cycle = r->producer_cycle;
    r->used++;
    r->enq++;
    if (r->enq == RING_USABLE) {
        r->enq = 0; /* skip Link TRB */
        r->producer_cycle ^= 1u;
    }
    return 0;
}

static int ring_dequeue(struct ring_model *r, uint32_t *id)
{
    struct trb_model *t;
    if (!r->used)
        return -EAGAIN;
    t = &r->slots[r->deq];
    if (!t->valid || t->cycle != r->consumer_cycle)
        return -EIO; /* stale cycle means not owned by software */
    *id = t->id;
    t->valid = false;
    r->used--;
    r->deq++;
    if (r->deq == RING_USABLE) {
        r->deq = 0;
        r->consumer_cycle ^= 1u;
    }
    return 0;
}

static int test_normal_completion(void)
{
    struct urb_model u = {.id = 1, .state = URB_IDLE, .refs = 1};
    if (urb_anchor(&u) || urb_submit(&u)) return 1;
    if (u.refs != 3 || !u.anchored) return 2;
    urb_complete(&u, 0, false, NULL);
    if (u.state != URB_IDLE || u.status || u.anchored || u.refs != 1 || u.callbacks != 1)
        return 3;
    return 0;
}

static int test_async_unlink(void)
{
    struct urb_model u = {.id = 2, .state = URB_IDLE, .refs = 1};
    if (urb_anchor(&u) || urb_submit(&u)) return 1;
    if (urb_unlink(&u) != -EINPROGRESS) return 2;
    if (u.state != URB_UNLINK_PENDING || u.callbacks) return 3;
    urb_complete(&u, -ECONNRESET, false, NULL);
    if (u.state != URB_IDLE || u.status != -ECONNRESET || u.anchored) return 4;
    return 0;
}

static int test_kill_blocks_callback_resubmit(void)
{
    struct urb_model u = {.id = 3, .state = URB_IDLE, .refs = 1};
    int retry = 0;
    if (urb_anchor(&u) || urb_submit(&u)) return 1;
    urb_kill(&u, true, &retry);
    if (u.state != URB_IDLE || u.anchored || u.reject || retry != -EPERM) return 2;
    if (urb_submit(&u)) return 3; /* kill's temporary reject has been removed */
    return 0;
}

static int test_poison_requires_unpoison(void)
{
    struct urb_model u = {.id = 4, .state = URB_IDLE, .refs = 1};
    int retry = 0;
    if (urb_anchor(&u) || urb_submit(&u)) return 1;
    urb_poison(&u, &retry);
    if (u.state != URB_IDLE || !u.reject || retry != -EPERM) return 2;
    if (urb_submit(&u) != -EPERM) return 3;
    urb_unpoison(&u);
    if (urb_submit(&u)) return 4;
    return 0;
}

static int test_ring_wrap_and_cycle(void)
{
    struct ring_model r;
    uint32_t id;
    ring_init(&r);
    for (uint32_t i = 1; i <= RING_USABLE; i++)
        if (ring_enqueue(&r, i)) return 1;
    if (ring_enqueue(&r, 99) != -ENOSPC) return 2;
    for (uint32_t i = 1; i <= RING_USABLE; i++) {
        if (ring_dequeue(&r, &id) || id != i) return 3;
    }
    for (uint32_t i = 20; i <= 22; i++)
        if (ring_enqueue(&r, i)) return 4;
    for (uint32_t i = 20; i <= 22; i++) {
        if (ring_dequeue(&r, &id) || id != i) return 5;
    }
    if (r.used || r.producer_cycle != r.consumer_cycle) return 6;
    return 0;
}

static int test_iso_packet_accounting(void)
{
    const int status[] = {0, 0, -EXDEV, 0};
    const unsigned int actual[] = {192, 192, 0, 192};
    unsigned int bytes = 0, errors = 0;
    for (unsigned int i = 0; i < 4; i++) {
        bytes += actual[i];
        if (status[i]) errors++;
    }
    return (bytes == 576 && errors == 1) ? 0 : 1;
}

int main(void)
{
    const struct { const char *name; int (*fn)(void); } tests[] = {
        {"normal completion releases HCD and anchor references", test_normal_completion},
        {"unlink is asynchronous until completion giveback", test_async_unlink},
        {"kill waits and blocks completion-time resubmit", test_kill_blocks_callback_resubmit},
        {"poison rejects resubmit until explicit unpoison", test_poison_requires_unpoison},
        {"transfer ring wraps and toggles cycle ownership", test_ring_wrap_and_cycle},
        {"isochronous packet errors remain per-packet", test_iso_packet_accounting},
    };
    unsigned int failures = 0;
    for (unsigned int i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        int ret = tests[i].fn();
        printf("%s: %s (rc=%d)\n", ret ? "FAIL" : "PASS", tests[i].name, ret);
        failures += ret != 0;
    }
    printf("SUMMARY: %u failure(s)\n", failures);
    return failures ? 1 : 0;
}
