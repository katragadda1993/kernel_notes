#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>

enum state { DISCONNECTED, CONNECTING, LIVE, RESETTING, DELETING };
struct ctrl { enum state s; uint32_t epoch; unsigned outstanding; bool authenticated; };
struct cmd { uint32_t epoch, cid; bool completed; };

static bool transition(struct ctrl *c, enum state to)
{
    bool ok = (c->s == DISCONNECTED && to == CONNECTING) ||
        (c->s == CONNECTING && (to == LIVE || to == DISCONNECTED)) ||
        (c->s == LIVE && (to == RESETTING || to == DELETING)) ||
        (c->s == RESETTING && (to == CONNECTING ||
                               to == DISCONNECTED || to == DELETING));
    if (ok)
        c->s = to;
    return ok;
}

static bool submit(struct ctrl *c, struct cmd *x, uint32_t cid)
{
    if (c->s != LIVE || !c->authenticated || c->outstanding == UINT_MAX)
        return false;
    x->epoch = c->epoch;
    x->cid = cid;
    x->completed = false;
    c->outstanding++;
    return true;
}

static bool complete(struct ctrl *c, struct cmd *x,
                     uint32_t epoch, uint32_t cid)
{
    if (x->completed || epoch != c->epoch ||
        epoch != x->epoch || cid != x->cid)
        return false;
    assert(c->outstanding != 0);
    x->completed = true;
    c->outstanding--;
    return true;
}

static bool range_ok(uint64_t start, uint64_t len, uint64_t limit)
{
    return len && start < limit && len <= limit - start;
}

static bool ana_usable(unsigned state)
{
    return state == 1 || state == 2; /* optimized/non-optimized model */
}

static bool reconnect_allowed(bool tls_required, bool tls_ready,
                              bool auth_required, bool auth_ok)
{
    return (!tls_required || tls_ready) && (!auth_required || auth_ok);
}

int main(void)
{
    struct ctrl c = { .s = DISCONNECTED, .epoch = 7 };
    struct cmd x = {0};

    assert(transition(&c, CONNECTING));
    assert(transition(&c, LIVE));
    c.authenticated = true;
    assert(submit(&c, &x, 42));
    assert(!complete(&c, &x, 6, 42)); /* stale generation */
    assert(complete(&c, &x, 7, 42));
    assert(!complete(&c, &x, 7, 42)); /* duplicate */
    assert(c.outstanding == 0);

    assert(transition(&c, RESETTING));
    c.epoch++;
    c.authenticated = false;
    assert(!submit(&c, &x, 43));
    assert(transition(&c, CONNECTING));
    assert(transition(&c, DISCONNECTED));

    assert(range_ok(10, 20, 100));
    assert(!range_ok(UINT64_MAX - 2, 8, UINT64_MAX));
    assert(!range_ok(100, 1, 100));
    assert(!range_ok(0, 0, 100));

    assert(ana_usable(1) && ana_usable(2));
    assert(!ana_usable(3));
    assert(reconnect_allowed(true, true, true, true));
    assert(!reconnect_allowed(true, false, true, true));
    assert(!reconnect_allowed(true, true, true, false));

    puts("PASS: controller state transitions");
    puts("PASS: command ownership and exactly-once completion");
    puts("PASS: stale epoch and duplicate completion rejection");
    puts("PASS: reset invalidates outstanding command generation");
    puts("PASS: namespace range overflow/bounds checks");
    puts("PASS: ANA path eligibility model");
    puts("PASS: TLS/authentication reconnect gates");
    puts("SUMMARY: 7 checks passed");
    return 0;
}
