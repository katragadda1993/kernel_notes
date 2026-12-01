/* SPDX-License-Identifier: MIT
 * Educational model of runtime-PM resource sequencing.
 * This is not a Linux PM-core or regulator/clock framework implementation.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

struct power_state {
    bool supplier_on;
    unsigned int supplier_users;
    bool regulator_on;
    bool clock_on;
    bool reset_deasserted;
    bool runtime_active;
    bool autosuspend_pending;
    bool wake_irq_armed;
    bool dma_active;
    unsigned int usage_count;
};

enum fail_stage {
    FAIL_NONE = 0,
    FAIL_REGULATOR,
    FAIL_CLOCK,
    FAIL_RESET,
    FAIL_READY,
};

static int supplier_get(struct power_state *s)
{
    if (s->supplier_users++ == 0)
        s->supplier_on = true;
    return 0;
}

static void supplier_put(struct power_state *s)
{
    if (s->supplier_users == 0)
        return;
    if (--s->supplier_users == 0)
        s->supplier_on = false;
}

static void power_off(struct power_state *s)
{
    /* Hardware-specific order: assert reset before removing its clock/rail. */
    s->reset_deasserted = false;
    s->clock_on = false;
    s->regulator_on = false;
    s->runtime_active = false;
}

static int power_on(struct power_state *s, enum fail_stage fail)
{
    if (!s->supplier_on)
        return -1;
    if (fail == FAIL_REGULATOR)
        goto rollback;
    s->regulator_on = true;
    if (fail == FAIL_CLOCK)
        goto rollback;
    s->clock_on = true;
    if (fail == FAIL_RESET)
        goto rollback;
    s->reset_deasserted = true;
    if (fail == FAIL_READY)
        goto rollback;
    s->runtime_active = true;
    return 0;
rollback:
    power_off(s);
    return -1;
}

static int runtime_get(struct power_state *s, enum fail_stage fail)
{
    if (s->usage_count == 0 && !s->runtime_active) {
        if (supplier_get(s) != 0)
            return -1;
        if (power_on(s, fail) != 0) {
            supplier_put(s);
            return -1;
        }
    }
    s->autosuspend_pending = false;
    s->usage_count++;
    return 0;
}

static void runtime_put_autosuspend(struct power_state *s)
{
    if (s->usage_count == 0)
        return;
    if (--s->usage_count == 0)
        s->autosuspend_pending = true;
}

static void autosuspend_fire(struct power_state *s)
{
    if (!s->autosuspend_pending || s->usage_count != 0 || s->dma_active)
        return;
    power_off(s);
    supplier_put(s);
    s->autosuspend_pending = false;
}

static int system_suspend(struct power_state *s, bool wake_capable)
{
    if (s->usage_count != 0 || s->dma_active)
        return -1;
    s->autosuspend_pending = false;
    s->wake_irq_armed = wake_capable;
    if (s->runtime_active) {
        power_off(s);
        supplier_put(s);
    }
    return 0;
}

static int system_resume(struct power_state *s)
{
    int ret;
    if (s->runtime_active)
        return 0;
    ret = supplier_get(s);
    if (ret)
        return ret;
    ret = power_on(s, FAIL_NONE);
    if (ret) {
        supplier_put(s);
        return ret;
    }
    s->wake_irq_armed = false;
    return 0;
}

static bool resources_off(const struct power_state *s)
{
    return !s->regulator_on && !s->clock_on && !s->reset_deasserted &&
           !s->runtime_active;
}

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s\n", msg); \
        failures++; \
    } else { \
        printf("PASS: %s\n", msg); \
    } \
} while (0)

int main(void)
{
    struct power_state s;
    int failures = 0;
    enum fail_stage stage;

    memset(&s, 0, sizeof(s));
    CHECK(runtime_get(&s, FAIL_NONE) == 0, "resume acquires supplier, rail, clock and reset in order");
    CHECK(s.runtime_active && s.reset_deasserted && s.clock_on && s.regulator_on,
          "successful resume leaves device operational");
    runtime_put_autosuspend(&s);
    CHECK(s.autosuspend_pending && s.usage_count == 0,
          "last put schedules autosuspend instead of powering off inline");
    autosuspend_fire(&s);
    CHECK(resources_off(&s) && s.supplier_users == 0 && !s.supplier_on,
          "autosuspend powers down consumer before releasing supplier reference");

    for (stage = FAIL_REGULATOR; stage <= FAIL_READY; stage++) {
        memset(&s, 0, sizeof(s));
        CHECK(runtime_get(&s, stage) != 0 && resources_off(&s) &&
              s.supplier_users == 0 && !s.supplier_on,
              "resume failure unwinds every acquired stage and supplier reference");
    }

    memset(&s, 0, sizeof(s));
    CHECK(runtime_get(&s, FAIL_NONE) == 0 && runtime_get(&s, FAIL_NONE) == 0,
          "two users hold independent runtime-PM usage references");
    runtime_put_autosuspend(&s);
    autosuspend_fire(&s);
    CHECK(s.runtime_active && s.usage_count == 1,
          "one remaining user prevents autosuspend");
    runtime_put_autosuspend(&s);
    autosuspend_fire(&s);
    CHECK(resources_off(&s), "device suspends only after the final user releases it");

    memset(&s, 0, sizeof(s));
    CHECK(runtime_get(&s, FAIL_NONE) == 0, "consumer resumes with supplier active");
    s.dma_active = true;
    runtime_put_autosuspend(&s);
    autosuspend_fire(&s);
    CHECK(s.runtime_active && s.supplier_on,
          "active DMA blocks the model autosuspend transition");
    s.dma_active = false;
    autosuspend_fire(&s);
    CHECK(resources_off(&s), "quiesced DMA allows autosuspend and supplier release");

    memset(&s, 0, sizeof(s));
    CHECK(runtime_get(&s, FAIL_NONE) == 0, "wake-capable device resumes");
    runtime_put_autosuspend(&s);
    CHECK(system_suspend(&s, true) == 0 && resources_off(&s) && s.wake_irq_armed,
          "system suspend powers device off but retains independent wake IRQ");
    CHECK(system_resume(&s) == 0 && s.runtime_active && !s.wake_irq_armed,
          "system resume restores supplier and device before disarming wake IRQ");

    printf("SUMMARY: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
