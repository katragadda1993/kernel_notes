/* SPDX-License-Identifier: MIT
 * Educational userspace model for Linux I3C bus-management concepts.
 * This is not a protocol-compliant I3C controller or wire-level emulator.
 */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TARGETS 8U
#define MAX_IBI_SLOTS 8U
#define I3C_ADDR_MIN 0x08U
#define I3C_ADDR_MAX 0x77U
#define I3C_BROADCAST_ADDR 0x7eU
#define I3C_HOTJOIN_ADDR 0x02U
#define PID_MASK UINT64_C(0x0000ffffffffffff)

enum slot_state { SLOT_RESERVED, SLOT_FREE, SLOT_I2C, SLOT_I3C, SLOT_DESIRED };
enum bus_mode { BUS_PURE, BUS_MIXED_FAST, BUS_MIXED_LIMITED, BUS_MIXED_SLOW };
enum xfer_mode { XFER_SDR = 0, XFER_HDR_DDR = 1, XFER_HDR_TSL = 2, XFER_HDR_TSP = 3 };
enum ccc_id { CCC_RSTDAA, CCC_ENTDAA, CCC_ENEC, CCC_DISEC, CCC_GETPID, CCC_GETHDRCAP };

struct target {
    uint64_t pid;
    uint8_t static_addr;
    uint8_t preferred_dyn_addr;
    uint8_t dyn_addr;
    bool supports_ibi;
    bool supports_hdr_ddr;
    bool ibi_enabled;
    unsigned int max_ibi_payload;
};

struct ibi_slot { bool busy; unsigned int len; unsigned char data[8]; };

struct bus {
    enum slot_state slots[128];
    enum bus_mode mode;
    struct target targets[MAX_TARGETS];
    size_t target_count;
    unsigned int controller_hdr_mask;
    unsigned int ibi_slot_count;
    unsigned int ibi_max_payload;
    struct ibi_slot ibi[MAX_IBI_SLOTS];
    unsigned int ibi_pending;
    unsigned int ibi_callbacks;
    bool ibi_requested;
    bool hotjoin_enabled;
    bool maintenance;
    unsigned int normal_users;
    bool shutting_down;
};

static unsigned int hdr_bus_mask(enum bus_mode mode)
{
    switch (mode) {
    case BUS_PURE:
        return (1U << XFER_HDR_DDR) | (1U << XFER_HDR_TSL) | (1U << XFER_HDR_TSP);
    case BUS_MIXED_FAST:
        return (1U << XFER_HDR_DDR) | (1U << XFER_HDR_TSL);
    case BUS_MIXED_LIMITED:
    case BUS_MIXED_SLOW:
        return 0U;
    }
    return 0U;
}

static void bus_init(struct bus *bus, enum bus_mode mode, unsigned int controller_hdr_mask)
{
    unsigned int a;
    memset(bus, 0, sizeof(*bus));
    bus->mode = mode;
    bus->controller_hdr_mask = controller_hdr_mask;
    for (a = 0U; a < 128U; a++)
        bus->slots[a] = (a >= I3C_ADDR_MIN && a <= I3C_ADDR_MAX) ? SLOT_FREE : SLOT_RESERVED;
}

static int add_i2c_device(struct bus *bus, uint8_t addr)
{
    if (addr < I3C_ADDR_MIN || addr > I3C_ADDR_MAX || bus->slots[addr] != SLOT_FREE)
        return -EINVAL;
    bus->slots[addr] = SLOT_I2C;
    return 0;
}

static int add_target(struct bus *bus, const struct target *target)
{
    size_t i;
    if (bus->target_count >= MAX_TARGETS || target->pid == 0U || (target->pid & ~PID_MASK))
        return -EINVAL;
    for (i = 0U; i < bus->target_count; i++)
        if (bus->targets[i].pid == target->pid)
            return -EEXIST;
    bus->targets[bus->target_count++] = *target;
    return 0;
}

static int normal_begin(struct bus *bus)
{
    if (bus->maintenance || bus->shutting_down)
        return -EBUSY;
    bus->normal_users++;
    return 0;
}

static void normal_end(struct bus *bus)
{
    if (bus->normal_users > 0U)
        bus->normal_users--;
}

static int maintenance_begin(struct bus *bus)
{
    if (bus->maintenance || bus->normal_users != 0U || bus->shutting_down)
        return -EBUSY;
    bus->maintenance = true;
    return 0;
}

static void maintenance_end(struct bus *bus)
{
    bus->maintenance = false;
}

static int reserve_preferred(struct bus *bus)
{
    size_t i;
    for (i = 0U; i < bus->target_count; i++) {
        uint8_t a = bus->targets[i].preferred_dyn_addr;
        if (!a || bus->targets[i].dyn_addr)
            continue;
        if (a < I3C_ADDR_MIN || a > I3C_ADDR_MAX || bus->slots[a] != SLOT_FREE)
            return -EBUSY;
        bus->slots[a] = SLOT_DESIRED;
    }
    return 0;
}

static int allocate_addr(struct bus *bus, uint8_t *out)
{
    unsigned int a;
    for (a = I3C_ADDR_MIN; a <= I3C_ADDR_MAX; a++) {
        if (bus->slots[a] == SLOT_FREE) {
            bus->slots[a] = SLOT_I3C;
            *out = (uint8_t)a;
            return 0;
        }
    }
    return -ENOSPC;
}

/* A sorted PID list models the deterministic winner order of PID arbitration.
 * It deliberately does not model open-drain bit timing or electrical behavior.
 */
static int daa(struct bus *bus)
{
    size_t order[MAX_TARGETS], i, j;
    int ret;
    uint8_t addr;

    if (bus->shutting_down)
        return -ENODEV;
    ret = maintenance_begin(bus);
    if (ret)
        return ret;
    ret = reserve_preferred(bus);
    if (ret)
        goto out;

    for (i = 0U; i < bus->target_count; i++) {
        order[i] = i;
        for (j = i; j > 0U && bus->targets[order[j - 1U]].pid > bus->targets[order[j]].pid; j--) {
            size_t tmp = order[j - 1U];
            order[j - 1U] = order[j];
            order[j] = tmp;
        }
    }

    /* SETDASA-like preassignment for known static-address targets. */
    for (i = 0U; i < bus->target_count; i++) {
        struct target *t = &bus->targets[order[i]];
        if (t->dyn_addr || !t->preferred_dyn_addr || !t->static_addr)
            continue;
        addr = t->preferred_dyn_addr;
        if (bus->slots[addr] != SLOT_DESIRED) {
            ret = -EBUSY;
            goto out;
        }
        bus->slots[addr] = SLOT_I3C;
        t->dyn_addr = addr;
    }

    /* ENTDAA-like assignment for targets still lacking a dynamic address. */
    for (i = 0U; i < bus->target_count; i++) {
        struct target *t = &bus->targets[order[i]];
        if (t->dyn_addr)
            continue;
        ret = allocate_addr(bus, &addr);
        if (ret)
            goto out;
        t->dyn_addr = addr;
    }

    /* SETNEWDA-like move to a firmware-requested address after ENTDAA. */
    for (i = 0U; i < bus->target_count; i++) {
        struct target *t = &bus->targets[order[i]];
        uint8_t old_addr = t->dyn_addr;
        uint8_t preferred = t->preferred_dyn_addr;
        if (!old_addr || !preferred || t->static_addr || old_addr == preferred)
            continue;
        if (bus->slots[preferred] != SLOT_DESIRED) {
            ret = -EBUSY;
            goto out;
        }
        bus->slots[old_addr] = SLOT_FREE;
        bus->slots[preferred] = SLOT_I3C;
        t->dyn_addr = preferred;
    }
    ret = 0;
out:
    maintenance_end(bus);
    return ret;
}

static int ccc_supported(const struct bus *bus, enum ccc_id ccc)
{
    (void)bus;
    switch (ccc) {
    case CCC_RSTDAA:
    case CCC_ENTDAA:
    case CCC_ENEC:
    case CCC_DISEC:
    case CCC_GETPID:
    case CCC_GETHDRCAP:
        return 1;
    }
    return 0;
}

static int send_ccc(struct bus *bus, enum ccc_id ccc)
{
    if (!ccc_supported(bus, ccc))
        return -EOPNOTSUPP;
    if (bus->shutting_down)
        return -ENODEV;
    return 0;
}

static int request_ibi(struct bus *bus, unsigned int slots, unsigned int max_payload)
{
    if (bus->ibi_requested || slots == 0U || slots > MAX_IBI_SLOTS || max_payload > sizeof(bus->ibi[0].data))
        return -EINVAL;
    bus->ibi_slot_count = slots;
    bus->ibi_max_payload = max_payload;
    bus->ibi_requested = true;
    return 0;
}

static int enable_ibi(struct bus *bus, struct target *t)
{
    if (!bus->ibi_requested || !t->supports_ibi)
        return -EOPNOTSUPP;
    t->ibi_enabled = true;
    return 0;
}

static int queue_ibi(struct bus *bus, struct target *t, const unsigned char *data, unsigned int len)
{
    unsigned int i;
    if (!t->ibi_enabled)
        return -EACCES;
    if (len > bus->ibi_max_payload)
        return -EMSGSIZE;
    for (i = 0U; i < bus->ibi_slot_count; i++) {
        if (!bus->ibi[i].busy) {
            bus->ibi[i].busy = true;
            bus->ibi[i].len = len;
            if (len)
                memcpy(bus->ibi[i].data, data, len);
            bus->ibi_pending++;
            return 0;
        }
    }
    return -ENOSPC;
}

static void process_ibi(struct bus *bus)
{
    unsigned int i;
    for (i = 0U; i < bus->ibi_slot_count; i++) {
        if (!bus->ibi[i].busy)
            continue;
        bus->ibi[i].busy = false;
        bus->ibi[i].len = 0U;
        bus->ibi_pending--;
        bus->ibi_callbacks++;
    }
}

static int disable_ibi(struct bus *bus, struct target *t)
{
    if (!bus->ibi_requested)
        return -EINVAL;
    t->ibi_enabled = false;
    /* Linux core waits for queued IBI work before disable returns. */
    process_ibi(bus);
    return bus->ibi_pending ? -EBUSY : 0;
}

static int free_ibi(struct bus *bus, struct target *t)
{
    if (t->ibi_enabled || bus->ibi_pending)
        return -EBUSY;
    memset(bus->ibi, 0, sizeof(bus->ibi));
    bus->ibi_slot_count = 0U;
    bus->ibi_max_payload = 0U;
    bus->ibi_requested = false;
    return 0;
}

static int process_hotjoin(struct bus *bus, struct target *t)
{
    if (!bus->hotjoin_enabled)
        return -EOPNOTSUPP;
    if (t->dyn_addr)
        return -EALREADY;
    /* Hardware reports the Hot-Join request; the core queues DAA work. */
    return daa(bus);
}

static unsigned int supported_modes(const struct bus *bus, const struct target *t)
{
    unsigned int target_mask = t->supports_hdr_ddr ? (1U << XFER_HDR_DDR) : 0U;
    return (1U << XFER_SDR) | (bus->controller_hdr_mask & hdr_bus_mask(bus->mode) & target_mask);
}

static int check_xfer_mode(const struct bus *bus, const struct target *t,
                           enum xfer_mode mode, unsigned int len)
{
    if (!(supported_modes(bus, t) & (1U << mode)))
        return -EOPNOTSUPP;
    if (mode == XFER_HDR_DDR && (len < 2U || (len & 1U)))
        return -EINVAL;
    return 0;
}

static unsigned int tests_run;
static unsigned int tests_failed;
#define CHECK(name, expr) do { \
    tests_run++; \
    if (expr) printf("PASS: %s\n", name); \
    else { printf("FAIL: %s\n", name); tests_failed++; } \
} while (0)

int main(void)
{
    struct bus bus;
    struct target a = { .pid = UINT64_C(0x123456789abc), .static_addr = 0x68,
        .preferred_dyn_addr = 0x10, .supports_ibi = true, .supports_hdr_ddr = true };
    struct target b = { .pid = UINT64_C(0x223456789abc), .supports_ibi = false, .preferred_dyn_addr = 0x12 };
    struct target c = { .pid = UINT64_C(0x323456789abc), .supports_ibi = true };
    unsigned char mdb = 0x42U;
    struct target *ta, *tb, *tc;
    int ret;

    bus_init(&bus, BUS_PURE, (1U << XFER_HDR_DDR));
    CHECK("legacy I2C address is reserved before I3C DAA", add_i2c_device(&bus, 0x50U) == 0);
    CHECK("duplicate legacy address is rejected", add_i2c_device(&bus, 0x50U) == -EINVAL);
    CHECK("three unique PIDs can be registered", add_target(&bus, &a) == 0 &&
          add_target(&bus, &b) == 0 && add_target(&bus, &c) == 0);
    CHECK("duplicate PID is rejected", add_target(&bus, &a) == -EEXIST);
    CHECK("broadcast CCC support is checked before sending", send_ccc(&bus, CCC_ENTDAA) == 0);
    CHECK("unsupported CCC fails explicitly", send_ccc(&bus, (enum ccc_id)99) == -EOPNOTSUPP);

    CHECK("normal transfer acquires read-side bus use", normal_begin(&bus) == 0);
    CHECK("DAA maintenance is excluded while normal transfer is active", daa(&bus) == -EBUSY);
    normal_end(&bus);
    ret = daa(&bus);
    ta = &bus.targets[0];
    tb = &bus.targets[1];
    tc = &bus.targets[2];
    CHECK("DAA assigns preferred static-address target first", ret == 0 && ta->dyn_addr == 0x10U);
    CHECK("DAA applies preferred dynamic address after ENTDAA for target without static address", tb->dyn_addr == 0x12U);
    CHECK("DAA assigns unique addresses to remaining targets", tb->dyn_addr != 0U && tc->dyn_addr != 0U &&
          tb->dyn_addr != tc->dyn_addr && tb->dyn_addr != ta->dyn_addr && tc->dyn_addr != ta->dyn_addr);
    CHECK("I2C and I3C address slots remain distinct", bus.slots[0x50U] == SLOT_I2C && bus.slots[0x10U] == SLOT_I3C);

    CHECK("IBI request preallocates two slots", request_ibi(&bus, 2U, 4U) == 0);
    CHECK("IBI enable requires target capability", enable_ibi(&bus, tb) == -EOPNOTSUPP);
    CHECK("IBI can be enabled for a capable target", enable_ibi(&bus, ta) == 0);
    CHECK("IBI event is queued into a preallocated slot", queue_ibi(&bus, ta, &mdb, 1U) == 0);
    CHECK("IBI payload larger than negotiated maximum is rejected", queue_ibi(&bus, ta, &mdb, 5U) == -EMSGSIZE);
    CHECK("second IBI consumes second slot", queue_ibi(&bus, ta, &mdb, 1U) == 0);
    CHECK("slot exhaustion reports ENOSPC", queue_ibi(&bus, ta, &mdb, 1U) == -ENOSPC);
    CHECK("disable drains queued IBI work before returning", disable_ibi(&bus, ta) == 0 &&
          bus.ibi_pending == 0U && bus.ibi_callbacks == 2U);
    CHECK("IBI resources can be freed only after disable", free_ibi(&bus, ta) == 0);

    CHECK("HDR-DDR requires controller, bus and target support", check_xfer_mode(&bus, &a, XFER_HDR_DDR, 8U) == 0);
    CHECK("HDR-DDR rejects odd byte lengths", check_xfer_mode(&bus, &a, XFER_HDR_DDR, 3U) == -EINVAL);
    bus.mode = BUS_MIXED_LIMITED;
    CHECK("mixed-limited I2C bus forbids HDR even if controller/target support it",
          check_xfer_mode(&bus, &a, XFER_HDR_DDR, 8U) == -EOPNOTSUPP);
    bus.mode = BUS_PURE;

    bus.hotjoin_enabled = true;
    CHECK("Hot-Join is rejected for an already addressed target", process_hotjoin(&bus, tc) == -EALREADY);
    {
        struct target late = { .pid = UINT64_C(0x423456789abc), .supports_ibi = true };
        CHECK("late target is added without a dynamic address", add_target(&bus, &late) == 0);
        CHECK("Hot-Join queues DAA and assigns a dynamic address", process_hotjoin(&bus, &bus.targets[3]) == 0 &&
              bus.targets[3].dyn_addr != 0U);
    }

    bus.shutting_down = true;
    CHECK("shutdown rejects new normal transfers", normal_begin(&bus) == -EBUSY);
    CHECK("shutdown rejects new DAA maintenance", daa(&bus) == -ENODEV);

    printf("SUMMARY: %u checks, %u failure(s)\n", tests_run, tests_failed);
    return tests_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}