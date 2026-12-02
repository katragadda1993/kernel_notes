/* SPDX-License-Identifier: MIT
 * Educational SoundWire bandwidth/bank-switch lifetime model.
 * This is NOT a SoundWire controller emulator or a wire-level simulator.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define LINKS 2
#define LANES 2

enum stream_state {
    STREAM_ALLOCATED,
    STREAM_CONFIGURED,
    STREAM_PREPARED,
    STREAM_ENABLED,
    STREAM_DISABLED,
    STREAM_DEPREPARED,
    STREAM_RELEASED
};

struct bus_model {
    uint64_t capacity[LANES];
    uint64_t used[LANES];
    unsigned int curr_bank;
    unsigned int next_bank;
};

struct stream_model {
    uint64_t rate;
    uint32_t channels;
    uint32_t bits_per_sample;
    int lane[LINKS];
    enum stream_state state;
};

static unsigned int checks;
static unsigned int failures;

#define CHECK(cond, label) do { \
    checks++; \
    if (cond) printf("PASS: %s\n", label); \
    else { printf("FAIL: %s\n", label); failures++; } \
} while (0)

static int payload_bps(const struct stream_model *s, uint64_t *out)
{
    uint64_t v;

    if (!s->rate || !s->channels || !s->bits_per_sample)
        return -EINVAL;
    if (s->rate > UINT64_MAX / s->channels)
        return -EOVERFLOW;
    v = s->rate * s->channels;
    if (v > UINT64_MAX / s->bits_per_sample)
        return -EOVERFLOW;
    *out = v * s->bits_per_sample;
    return 0;
}

static int allocate_lane(struct bus_model *b, uint64_t need, int *lane)
{
    unsigned int i;

    for (i = 0; i < LANES; i++) {
        if (b->used[i] <= b->capacity[i] &&
            need <= b->capacity[i] - b->used[i]) {
            b->used[i] += need;
            *lane = (int)i;
            return 0;
        }
    }
    return -ENOSPC;
}

/*
 * Model a multi-link prepare that can fail on a later link after an earlier
 * link has already switched banks. Roll back software bandwidth/lane state,
 * but preserve bank state because hardware may already have switched.
 */
static int prepare_multilink(struct bus_model buses[LINKS],
                             struct stream_model *s, int fail_link)
{
    uint64_t old_used[LINKS][LANES];
    unsigned int actual_curr[LINKS], actual_next[LINKS];
    int old_lane[LINKS];
    uint64_t need;
    int i, ret;

    ret = payload_bps(s, &need);
    if (ret)
        return ret;

    for (i = 0; i < LINKS; i++) {
        memcpy(old_used[i], buses[i].used, sizeof(old_used[i]));
        old_lane[i] = s->lane[i];
    }

    for (i = 0; i < LINKS; i++) {
        ret = allocate_lane(&buses[i], need, &s->lane[i]);
        if (ret)
            goto rollback;

        if (i == fail_link) {
            ret = -EIO;
            goto rollback;
        }

        /* Each successfully prepared link programs and switches its bank. */
        buses[i].curr_bank = buses[i].next_bank;
        buses[i].next_bank = buses[i].curr_bank ^ 1U;
    }

    s->state = STREAM_PREPARED;
    return 0;

rollback:
    for (i = 0; i < LINKS; i++) {
        actual_curr[i] = buses[i].curr_bank;
        actual_next[i] = buses[i].next_bank;
        memcpy(buses[i].used, old_used[i], sizeof(old_used[i]));
        s->lane[i] = old_lane[i];
        /* Preserve hardware-observed bank state; never roll it back blindly. */
        buses[i].curr_bank = actual_curr[i];
        buses[i].next_bank = actual_next[i];
    }
    return ret;
}

static int deprepare(struct bus_model buses[LINKS], struct stream_model *s)
{
    uint64_t need;
    int i, ret;

    ret = payload_bps(s, &need);
    if (ret)
        return ret;
    if (s->state != STREAM_PREPARED && s->state != STREAM_ENABLED &&
        s->state != STREAM_DISABLED)
        return -EINVAL;

    for (i = 0; i < LINKS; i++) {
        int lane = s->lane[i];

        if (lane < 0 || lane >= LANES || buses[i].used[lane] < need)
            return -ERANGE;
    }

    for (i = 0; i < LINKS; i++) {
        int lane = s->lane[i];

        buses[i].used[lane] -= need;
        s->lane[i] = 0; /* lane 0 is the default; clear stale multi-lane state */
    }
    s->state = STREAM_DEPREPARED;
    return 0;
}

int main(void)
{
    struct bus_model b[LINKS] = {0};
    struct stream_model s = {
        .rate = 48000, .channels = 2, .bits_per_sample = 24,
        .lane = {0, 0}, .state = STREAM_CONFIGURED
    };
    struct stream_model second = {
        .rate = 48000, .channels = 2, .bits_per_sample = 24,
        .lane = {0, 0}, .state = STREAM_CONFIGURED
    };
    uint64_t need = 0;
    int ret;

    ret = payload_bps(&s, &need);
    CHECK(ret == 0 && need == 2304000ULL,
          "48 kHz x 2 channels x 24 bits = 2.304 Mbit/s payload");

    b[0].capacity[0] = 3000000;
    b[0].capacity[1] = 3000000;
    ret = allocate_lane(&b[0], need, &s.lane[0]);
    CHECK(ret == 0 && s.lane[0] == 0 && b[0].used[0] == need,
          "allocator selects lane 0 when capacity is sufficient");

    b[1].capacity[0] = 1000000;
    b[1].capacity[1] = 3000000;
    ret = allocate_lane(&b[1], need, &s.lane[1]);
    CHECK(ret == 0 && s.lane[1] == 1 && b[1].used[1] == need,
          "allocator selects an available mapped secondary lane");

    /* Reset the first experiment and test a later-link capacity failure. */
    memset(b, 0, sizeof(b));
    b[0].capacity[0] = 3000000;
    b[1].capacity[0] = 1000000;
    b[0].curr_bank = 0; b[0].next_bank = 1;
    b[1].curr_bank = 0; b[1].next_bank = 1;
    s.lane[0] = 0; s.lane[1] = 0; s.state = STREAM_CONFIGURED;
    ret = prepare_multilink(b, &s, 1);
    CHECK(ret == -ENOSPC && b[0].used[0] == 0 && b[1].used[0] == 0,
          "later-link capacity failure rolls back all software bandwidth");

    /* Force a later failure after link 0 has switched its register bank. */
    b[1].capacity[0] = 3000000;
    b[0].curr_bank = 0; b[0].next_bank = 1;
    b[1].curr_bank = 0; b[1].next_bank = 1;
    ret = prepare_multilink(b, &s, 1);
    CHECK(ret == -EIO && b[0].used[0] == 0 && b[1].used[0] == 0,
          "later-link programming failure rolls back every reservation");
    CHECK(b[0].curr_bank == 1 && b[0].next_bank == 0 &&
          b[1].curr_bank == 0 && b[1].next_bank == 1,
          "rollback preserves per-link bank state already observed in hardware");
    CHECK(s.lane[0] == 0 && s.lane[1] == 0,
          "failed prepare clears new lane assignments");

    ret = prepare_multilink(b, &s, -1);
    CHECK(ret == 0 && s.state == STREAM_PREPARED &&
          b[0].used[0] == need && b[1].used[0] == need,
          "successful multi-link prepare reserves both links");
    ret = deprepare(b, &s);
    CHECK(ret == 0 && b[0].used[0] == 0 && b[1].used[0] == 0,
          "deprepare releases bandwidth on every link");
    CHECK(s.lane[0] == 0 && s.lane[1] == 0 &&
          s.state == STREAM_DEPREPARED,
          "deprepare clears stale lane assignments and updates state");

    /* A second stream must not overbook a lane already used by an active one. */
    memset(b, 0, sizeof(b));
    b[0].capacity[0] = 5000000;
    ret = allocate_lane(&b[0], need, &s.lane[0]);
    ret = ret ? ret : allocate_lane(&b[0], need, &second.lane[0]);
    CHECK(ret == 0 && b[0].used[0] == 2 * need,
          "concurrent streams account aggregate payload bandwidth");
    ret = allocate_lane(&b[0], need, &second.lane[1]);
    CHECK(ret == -ENOSPC,
          "third stream is rejected instead of overbooking the lane");

    ret = deprepare(b, &second);
    CHECK(ret == -EINVAL,
          "invalid state transition is rejected without releasing unowned resources");

    s.rate = UINT64_MAX; s.channels = 2; s.bits_per_sample = 32;
    CHECK(payload_bps(&s, &need) == -EOVERFLOW,
          "payload arithmetic detects integer overflow");

    printf("SUMMARY: %u checks, %u failure(s)\n", checks, failures);
    return failures ? 1 : 0;
}
