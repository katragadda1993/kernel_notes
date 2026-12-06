#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

enum decision { DENY_SECCOMP, DENY_CAPABILITY, DENY_LSM, ALLOW };
struct request {
    unsigned int syscall_nr;
    unsigned int capability_bit;
    unsigned int task_userns;
    unsigned int object_userns;
    bool lsm_allow;
};

static bool seccomp_allows(unsigned int nr)
{
    return nr == 2U || nr == 16U;
}

static bool capability_allows(const struct request *r)
{
    /* Teaching model only: real capability checks are richer and namespace-aware. */
    return r->task_userns == r->object_userns &&
           r->capability_bit < 32U;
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
    case DENY_CAPABILITY: return "DENY: capability scope mismatch";
    case DENY_LSM: return "DENY: LSM policy";
    case ALLOW: return "ALLOW: all modeled layers passed";
    }
    return "INVALID";
}

int main(void)
{
    const struct request cases[] = {
        { .syscall_nr = 16U, .capability_bit = 5U,
          .task_userns = 7U, .object_userns = 7U, .lsm_allow = true },
        { .syscall_nr = 16U, .capability_bit = 5U,
          .task_userns = 8U, .object_userns = 7U, .lsm_allow = true },
        { .syscall_nr = 16U, .capability_bit = 5U,
          .task_userns = 7U, .object_userns = 7U, .lsm_allow = false },
        { .syscall_nr = 999U, .capability_bit = 5U,
          .task_userns = 7U, .object_userns = 7U, .lsm_allow = true }
    };
    const char *labels[] = {
        "authorized request", "wrong namespace", "policy denial",
        "filtered syscall"
    };
    size_t i;

    for (i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++)
        printf("%s: %s\n", labels[i], name(authorize(&cases[i])));

    return 0;
}
