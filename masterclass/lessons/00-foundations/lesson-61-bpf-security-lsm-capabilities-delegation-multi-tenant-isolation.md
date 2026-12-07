# Lesson 61 — BPF Security, LSM Interaction, Capabilities, Delegation and Multi-Tenant Isolation

**Level:** Advanced / senior / staff  
**Duration:** 100–130 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 35, 57–60; Linux credentials/capabilities, BPF verifier, BTF/CO-RE, BPF maps/links, bpffs and loader/collector lifecycle.

> Scope note: this lesson separates the v7.4-rc6 baseline from later documentation and proposals. Do not assume that a BPF token, signature-verification feature, LSM hook or delegation mechanism exists on a target merely because a newer `next` document describes it. Probe the exact running kernel and policy.

## Learning objectives

By the end, you should be able to:
1. Trace BPF authorization from userspace credentials through syscall checks, LSM hooks, verifier and attach-time policy.
2. Explain why CAP_BPF/CAP_PERFMON and legacy CAP_SYS_ADMIN are not interchangeable with LSM authorization.
3. Distinguish BPF LSM programs from ordinary tracing/observability programs and from SELinux, AppArmor, Landlock and IPE policy.
4. Design a least-privilege loader/collector split without granting a general-purpose privileged BPF loader to every tenant.
5. Threat-model bpffs pins, map/link FDs, BPF tokens, program replacement, policy mutation and daemon crash.
6. Build a reproducible authorization matrix and test denial, audit, rollback and multi-tenant isolation.
7. Explain how kernel security decisions interact with firmware, DMA-capable devices, PCIe reset, audio/DSP and driver teardown.

## 1. Why BPF security is not just the verifier

The verifier establishes safety properties of a program under its model: pointer bounds, object lifetime rules exposed to the verifier, control flow and helper/kfunc constraints. It does **not** decide whether the caller should be allowed to load that program, whether its policy is acceptable, whether a tenant may attach to a particular hook, or whether the program's behavior is operationally safe.

Treat admission as multiple gates:

- **Credentials/capabilities:** who is making the syscall, in which user namespace and with which effective authority?
- **BPF command/program-type checks:** is this command and program type permitted by the running kernel's BPF permission model?
- **LSM policy:** do active LSMs permit the operation in this security context?
- **Verifier:** is the bytecode safe under the verifier's rules?
- **Attach/target checks:** is this program allowed to attach to this hook, device, cgroup, tracing target or link?
- **Operational policy:** is the requested map memory, event rate, pin namespace and tenant budget acceptable?

No one layer replaces the others. A verifier-accepted program may still be unauthorized; a privileged loader can still load a policy bug; an LSM allow decision does not prove a driver can safely tolerate the program's event rate.

## 2. Short history and design motivation

Linux capabilities split the all-powerful root model into narrower privileges. BPF initially inherited broad CAP_SYS_ADMIN checks; later work introduced CAP_BPF and CAP_PERFMON to make common BPF/performance workflows less dependent on the broad administrative capability. Exact checks are command-, program-type-, kernel-version- and configuration-dependent; do not teach a single capability as a universal BPF permission.

Linux Security Modules provide a framework for multiple security mechanisms to mediate operations. BPF LSM allows verified BPF programs to implement policy at LSM hooks. This is a programmable policy mechanism, not a replacement for the LSM framework or the verifier.

BPF tokens/delegation address a separate operational problem: how a privileged administrator can delegate a constrained subset of BPF authority. Delegation is only as narrow as the kernel's supported token attributes and policy checks. A token is not a generic sandbox and does not automatically constrain every map, attach target, helper, or resource dimension.

Documented design references:
- [BPF LSM documentation, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/prog_lsm.rst)
- [LSM framework documentation, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/index.rst)
- [BPF syscall implementation, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [BPF token implementation, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/token.c)
- [BPF LSM hooks, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/security/bpf/hooks.c)
- [Capabilities, v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/capability.h)
- [BPF program signing documentation (current next docs; not a v7.4-rc6 feature claim)](https://docs.kernel.org/next/bpf/signing.html)

## 3. Authorization and load/attach data flow

Conceptual flow (individual checks vary by command and program type):

```text
tenant / service request
        |
        v
loader credentials + user namespace + token (if supported)
        |
        v
bpf() command dispatch and command-specific permission checks
        |
        +---- LSM admission hooks
        |
        v
program-type / expected-attach-type / target validation
        |
        v
verifier (bpf_check and program-specific validation)
        |
        v
program allocation, JIT/interpreter setup and FD publication
        |
        v
attach/link authorization and target lifetime checks
        |
        v
runtime hook invocation (BPF LSM or other attach type)
```

Important separation:
- **Load authorization** answers whether this caller may create this BPF object.
- **Attach authorization** answers whether the object may influence this target/hook.
- **Runtime policy** answers whether a protected operation should be allowed.
- **Object access** answers who can obtain FDs or pins and mutate maps/program links.
- **Resource governance** answers how much CPU, memory and event bandwidth a tenant may consume.

An implementation may run more than one LSM. The effective result depends on the LSM framework's hook aggregation and the active security stack. Do not assume that a BPF LSM allow can override a denial from another active LSM; inspect the exact hook and LSM ordering/aggregation semantics.

## 4. Capabilities and delegation: avoid oversimplification

### 4.1 CAP_BPF, CAP_PERFMON and CAP_SYS_ADMIN

The kernel's checks evolved to reduce reliance on CAP_SYS_ADMIN, but the precise permission matrix is not “CAP_BPF permits all BPF.” Program type, command, kernel configuration, namespace, perf-related behavior and privileged/unprivileged BPF policy matter.

Inspect the target:
```bash
uname -a
grep -E 'CONFIG_BPF|CONFIG_BPF_SYSCALL|CONFIG_BPF_LSM|CONFIG_SECURITY' /boot/config-$(uname -r) 2>/dev/null
cat /proc/sys/kernel/unprivileged_bpf_disabled 2>/dev/null
capsh --print 2>/dev/null
bpftool feature probe kernel
```

If `/boot/config-$(uname -r)` is unavailable, inspect `/proc/config.gz` if enabled or the distribution's matching config package. `bpftool feature probe` describes features; it does not prove a particular caller's authorization.

### 4.2 BPF tokens

A token is a kernel object representing delegated authority under supported token rules. Administrators must create/configure it through the interface available in the target kernel, then pass the token FD to the loader where supported. Token permissions do not eliminate normal command-specific checks, verifier validation, LSM policy, target constraints or resource limits.

Do not copy a token creation example from a newer kernel documentation page into an older LTS without checking:
- whether the BPF token command and attributes exist;
- which capabilities/commands/program types can be delegated;
- whether the relevant LSM hook is present;
- namespace and bpffs access semantics;
- distribution backports and configuration.

### 4.3 Why not just run every loader as root?

A root loader simplifies initial integration but gives compromised parsing, orchestration or plugin code a broad authority boundary. A constrained loader plus unprivileged collector narrows the exposed attack surface, at the cost of FD handoff, service supervision, policy distribution and recovery complexity.

## 5. BPF LSM: policy placement and pitfalls

A BPF LSM program attaches to an LSM hook and returns a policy result according to that hook's contract. Some hooks use an integer error/allow convention; others have different argument and return semantics. Read the specific hook prototype and documentation; never assume all LSM hooks return a simple boolean.

A useful design discipline:
1. Start from an existing LSM hook with a documented contract.
2. Identify the object being protected and its lifetime.
3. Define default behavior when map lookup fails or policy state is absent.
4. Keep policy data immutable or update it with explicit synchronization/versioning.
5. Make audit output bounded and avoid logging secrets.
6. Test interactions with other active LSMs and namespaces.
7. Prove that policy replacement cannot create an unintended allow window.

BPF LSM is often useful for narrowly scoped dynamic policy and observability. It is not automatically the best place for every policy. SELinux/AppArmor provide mature labeling and policy ecosystems; Landlock provides unprivileged, task-scoped restrictions; seccomp constrains syscall interfaces; IPE evaluates integrity policy. Choose based on the security object and threat model.

## 6. Multi-tenant isolation architecture

A production design should separate at least these identities:
- **Package identity:** signed/reviewed artifact and version.
- **Loader identity:** service allowed to load/attach a bounded program set.
- **Tenant identity:** workload/cgroup/namespace or other stable principal.
- **Object ownership:** map/link/pin owner and generation.
- **Policy identity:** LSM configuration and policy version.
- **Data identity:** tenant labels in telemetry records and storage ACLs.

A PID, map name or bpffs pathname is not sufficient ownership proof. Use an administrator-controlled root, restrictive directory permissions, object type/schema checks, generation metadata and explicit FD transfer. Namespaces help isolate views but do not by themselves isolate every kernel object or every resource.

### Two viable designs

| Design | Advantages | Costs / risks |
|---|---|---|
| Central privileged loader, per-tenant read-only collectors | Small privileged codebase; central policy and audit; simpler upgrade coordination | Central service is high-value target; shared maps can leak data; noisy tenant can consume global resources |
| Per-tenant delegated loader/token and isolated maps | Smaller authority per tenant; independent lifecycle and quotas | More policy objects, map memory, compatibility and cleanup complexity; token scope must be verified |

A hybrid is common: central signed-package admission, narrow delegation, per-tenant maps/cgroups and unprivileged collectors. This is an engineering proposal, not a kernel-mandated architecture.

## 7. Failure-first scenarios

### Scenario A — Tenant loads an allowed program but attaches to the wrong target
Investigate the distinction between program-load permission and attach permission. Validate target identity at attach time; don't trust a userspace-provided ifindex/path/cgroup ID without checking its namespace and lifetime.

### Scenario B — BPF LSM policy map is empty during daemon restart
Decide whether missing state means deny, allow or a pre-defined safe fallback. For security-sensitive operations, “map lookup failed, therefore allow” is usually a dangerous fail-open default. But unconditional deny can brick boot or device recovery. Define a documented bootstrapping policy and test it.

### Scenario C — Policy update races with a protected operation
Map replacement is not automatically a transaction across multiple keys. Use immutable generations plus an atomic selector where suitable; define how in-flight invocations observe old/new policy. Do not free referenced policy objects before the required RCU/refcount lifetime ends.

### Scenario D — A tenant exhausts map memory or ring-buffer capacity
Separate security authorization from resource governance. Bound map sizes, possible-CPU scaling, pinned object count, event rate, collector queue and spool. Apply admission control and per-tenant accounting.

### Scenario E — PCIe reset or audio runtime suspend occurs while policy telemetry is attached
Detaching BPF stops that instrumentation relationship; it does not quiesce the NIC/DSP, terminate DMA, synchronize IRQs or drain firmware IPC. Device lifecycle remains owned by the driver and bus framework.

### Scenario F — Kernel update changes LSM stack or hook availability
Re-run the capability/LSM matrix, inspect active LSM order and config, validate hooks and policy semantics, and retain a known-good rollback path. A matching release number is not a compatibility proof.

## 8. Concurrency, lifetime and error handling

- BPF program, link, map and bpffs pin have distinct references. Closing one FD does not imply all references disappear.
- LSM hook invocation may run in contexts where sleeping is forbidden. Keep BPF policy paths bounded and use only helpers/kfuncs valid for the program type/context.
- RCU-protected policy data must not be freed until readers are quiescent; refcounted objects need balanced acquire/release.
- Policy replacement must define memory ordering and generation visibility.
- Device reset/remove must be handled by the driver; BPF policy detach is not a DMA fence.
- Treat permission errors, unsupported command/attribute, verifier rejection, attach failure and resource exhaustion as distinct failure classes. Preserve verifier and audit logs without leaking sensitive payloads.

## 9. Runnable labs (read-only first)

### Lab 1 — Inventory the security environment
```bash
uname -r
cat /sys/kernel/security/lsm 2>/dev/null || true
cat /proc/sys/kernel/unprivileged_bpf_disabled 2>/dev/null || true
capsh --print 2>/dev/null | sed -n '1,35p'
bpftool feature probe kernel
```
Expected: kernel release, active LSM list if securityfs is mounted, unprivileged-BPF policy if exposed, current process capability sets and feature-probe output. Exact results are host-dependent.

### Lab 2 — Inspect BPF objects without changing them
```bash
mount | grep -E 'bpf|securityfs' || true
bpftool prog show
bpftool map show
bpftool link show
find /sys/fs/bpf -maxdepth 3 -type f -o -type d 2>/dev/null | head -80
```
Expected: only objects visible to the caller and mounted bpffs entries. Lack of permission or an empty listing is not proof that the system has no BPF objects.

### Lab 3 — Compare unprivileged and authorized operations safely
Use a disposable VM. Run a harmless read-only feature probe as an unprivileged account and as the designated operator. Record errno, audit messages, effective capabilities, active LSMs, kernel config and exact command. Do not attempt to bypass policy or weaken production lockdown.

### Lab 4 — BPF LSM selftests in a disposable kernel tree
```bash
cd linux
./tools/testing/selftests/bpf/test_progs -t lsm
```
Expected: test harness reports individual test outcomes or an explicit skip/failure based on configuration and privileges. The exact test names vary by source revision; list them with the harness's help/options and inspect `tools/testing/selftests/bpf/prog_tests/`. This command was not executed for this lesson.

### Lab 5 — Negative authorization matrix
Create a test matrix (do not alter a production host): no BPF capability; only delegated authority where supported; privileged loader; BPF LSM enabled/disabled; lockdown enforcing; target program/attach types present/absent. Record expected denial category and audit evidence. Do not interpret all failures as capability failures.

## 10. Observability and validation strategy

Capture:
- syscall command and errno;
- effective/permitted/inheritable/ambient capabilities and user namespace;
- active LSM list, boot parameters and lockdown state;
- kernel config, BTF/build identity and BPF feature probe;
- verifier log and attach target;
- audit records and policy generation;
- map memory/object count and per-tenant event drops;
- link/pin inventory before and after restart;
- workload p50/p99/p99.9 and audio XRUN / NIC queue / DMA fault counters.

Validation plan:
- BPF selftests and targeted BPF LSM tests;
- LSM stacking tests with the actual production order;
- KUnit for policy-state helpers where suitable;
- kselftest for userspace syscall/permission paths;
- fault injection at load, verifier, attach, pin, FD handoff and daemon restart;
- concurrency stress for policy swap, link detach, map update and task exit;
- KASAN/KCSAN/lockdep for lifetime/race investigation;
- negative tests for cross-tenant map access and event disclosure;
- A/B measure policy overhead under audio/DSP and network load.

Never claim that a test passed unless it ran on the stated kernel/configuration.

## 11. Common mistakes

1. Treating CAP_BPF as a universal permission to load/attach every program.
2. Treating verifier acceptance as a security-policy approval.
3. Assuming BPF LSM allow overrides SELinux/AppArmor or every other LSM.
4. Giving a tenant writable access to a shared bpffs directory.
5. Assuming namespaces isolate every BPF map, link or resource.
6. Assuming BPF token behavior is identical across all LTS/vendor kernels.
7. Using a mutable global policy map without a defined update transaction.
8. Logging untrusted kernel/user data without size limits or privacy review.
9. Treating BPF detach as device DMA/IRQ/firmware quiescence.
10. Assuming a signed artifact is safe: signature proves origin/integrity under a trust policy, not correctness or harmless behavior.

## 12. Exercises

### Beginner
- Explain the difference between capability checks, LSM authorization and verifier checks.
- Inventory active LSMs and BPF-related config on a disposable machine.
- Explain why a BPF pin can outlive its creating process.

### Intermediate
- Build an authorization matrix for tracepoint, kprobe, XDP and BPF LSM program types on two target kernels.
- Design a central loader and unprivileged collector with explicit FD handoff.
- Define safe default behavior for absent or stale policy state.

### Advanced / staff
- Design per-tenant BPF delegation with explicit limits for program types, attach targets, map memory and event bandwidth. Identify which limits are enforced by kernel primitives and which require a trusted control plane.
- Propose immutable policy generations with atomic activation and safe RCU/refcount retirement. Explain how in-flight hooks observe policy changes.
- Threat-model a compromised collector, loader, tenant and device firmware independently.
- Design reset/remove behavior for a PCIe NIC and an audio DSP where BPF telemetry observes activity but does not own device quiescence.
- Prepare an upstream-quality proposal: identify the generic LSM contract, demonstrate why existing hooks are insufficient, include selftests and discuss stacking semantics.

## 13. Upstream source archaeology: facts, observations and interpretation

**Documented facts:** the LSM framework mediates security-sensitive kernel operations; BPF LSM programs attach to defined hooks; capabilities and BPF command checks are separate authorization inputs. The kernel's exact behavior is revision/configuration-specific.

**Observed source landmarks:** `kernel/bpf/syscall.c` contains BPF command dispatch and object operations; `kernel/bpf/token.c` implements token handling in this baseline; `security/bpf/hooks.c` connects BPF-related security hooks; `Documentation/bpf/prog_lsm.rst` documents BPF LSM usage.

**Maintainer evidence:** the v7.4 merge-window LSM pull described namespace-related hooks and mount-idmap context as enabling work for Landlock and future LSM consumers, with BPF LSM developers among the expected users. See [LSM merge discussion, 2026-10-16](https://lkml.iu.edu/2610.2/02930.html). This is rationale for framework extensibility, not evidence that every LSM consumes every new hook.

**Engineering interpretation:** a secure BPF deployment needs an explicit authority graph, object ownership model, resource budget and recovery state machine. These are design recommendations, not upstream APIs.

**Limitations:** no local kernel clone, git blame, BPF load, policy attach, selftest, KUnit, audit-policy experiment, fuzzing, benchmark or hardware validation was executed for this lesson.

## References

- [Linux v7.4-rc6 source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)
- [BPF LSM docs](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/prog_lsm.rst)
- [LSM docs](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/index.rst)
- [BPF token source](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/token.c)
- [BPF LSM hooks](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/bpf/hooks.c)
- [Capabilities UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/capability.h)
- [BPF LSM selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [LSM namespace/idmap merge rationale](https://lkml.iu.edu/2610.2/02930.html)
- [BPF program signing documentation — next, not baseline](https://docs.kernel.org/next/bpf/signing.html)

**Next:** Lesson 62 — Linux LSM architecture in depth: SELinux, AppArmor, Landlock, IPE, integrity, audit, stacking and policy lifecycle.
