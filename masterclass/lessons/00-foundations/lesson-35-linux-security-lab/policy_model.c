#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

enum decision { DENY_SECCOMP, DENY_CAPABILITY, DENY_LSM, ALLOW };
struct request {
    unsigned int syscall_nr;
    unsigned int capability_bit;
    unsigned int task_userns;
    unsigned int object_userns;
    uint32_t permitted_caps;
    uint32_t effective_caps;
    bool lsm_allow;
};

static bool seccomp_allows(unsigned int nr)
{
    return nr == 2U || nr == 16U;
}

static bool capability_allows(const struct request *r)
{
    uint32_t bit;

    if (r->task_userns != r->object_userns || r->capability_bit >= 32U)
        return false;

    bit = UINT32_C(1) << r->capability_bit;
    return (r->permitted_caps & bit) != 0U &&
           (r->effective_caps & bit) != 0U;
}

static enum decision authorize(const struct request *r)
{
    if (!seccomp_allows(r->syscall_nr))
        return DENY_SECCOMP;
    if (!capability_allows(r))
        return DENY_CAPABILITY;
    if (!r->lsm_allow)
        return DENY_LSM;
    return ALLOW;
}

static const char *name(enum decision d)
{
    switch (d) {
    case DENY_SECCOMP: return "DENY: syscall filtered";
    case DENY_CAPABILITY: return "DENY: capability scope or set mismatch";
    case DENY_LSM: return "DENY: LSM policy";
    case ALLOW: return "ALLOW: all modeled layers passed";
    }
    return "INVALID";
}

int main(void)
{
    const uint32_t cap = UINT32_C(1) << 5;
    const struct request cases[] = {
        { 16U, 5U, 7U, 7U, cap, cap, true },
        { 16U, 5U, 8U, 7U, cap, cap, true },
        { 16U, 5U, 7U, 7U, cap, cap, false },
        { 999U, 5U, 7U, 7U, cap, cap, true },
        { 16U, 5U, 7U, 7U, 0U, 0U, true }
    };
    const char *labels[] = {
        "authorized request", "wrong namespace", "policy denial",
        "filtered syscall", "capability absent"
    };
    size_t i;

    for (i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++)
        printf("%s: %s\n", labels[i], name(authorize(&cases[i])));

    return 0;
}
