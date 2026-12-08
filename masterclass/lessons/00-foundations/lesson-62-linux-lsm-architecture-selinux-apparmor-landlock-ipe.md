# Lesson 62 — Linux LSM Architecture: SELinux, AppArmor, Landlock, IPE, Stacking and Policy Lifecycle

**Level:** Advanced / senior / staff  
**Duration:** 110–140 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 35 and 61; credentials/capabilities, VFS, BPF LSM, namespaces, audit and kernel object lifetime.

> Version discipline: use the pinned v7.4-rc6 source for implementation claims. Current documentation and mailing-list patches may describe later interfaces. The November 2026 Landlock capability-mediation series discussed below is **proposed/review**, not assumed to be present in this baseline.

## Learning objectives

By the end, you should be able to:
1. Trace an access decision from a VFS operation through the LSM hook dispatcher and the enabled LSMs.
2. Explain LSM initialization, hook registration, ordering and why LSMs are built-in policy providers rather than ordinary unloadable modules.
3. Compare SELinux label/type enforcement, AppArmor path-oriented profiles, Landlock task-scoped restrictions and IPE integrity properties.
4. Explain how LSM stacking composes decisions and why order does not mean that a later allow overrides an earlier denial.
5. Inspect policy state and audit evidence without weakening a production system.
6. Design policy rollout, rollback and tests for firmware, kernel modules, DSP firmware, device nodes and driver control interfaces.
7. Diagnose hook coverage gaps, capability-mediation mismatches and policy/object lifetime races.

## 1. Why LSM exists: history and motivation

Linux discretionary access control (DAC) uses ownership and mode bits. Capabilities split selected root powers into smaller privileges. These mechanisms do not express every system-wide mandatory access-control (MAC), sandboxing or integrity policy.

The Linux Security Modules framework introduced common security hook points so different security systems could mediate operations without each subsystem hard-coding one policy engine. The framework is not a general dynamic module loader: LSMs are selected at build time and initialized as part of the kernel. The configured order is relevant, and boot-time `lsm=` can select/reorder supported modules within framework constraints.

Historical architectural motivation:
- A common hook API avoids duplicating security checks throughout VFS, task, IPC, networking and device paths.
- Security modules need private per-object state (security blobs) as well as access-control hooks.
- Stacking must preserve independent policy decisions; one module must not silently grant what another denies.
- Hook semantics must remain generic enough that new consumers do not require subsystem-specific policy assumptions.

Pinned references:
- [LSM framework documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/lsm.rst)
- [LSM hook definitions, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/lsm_hook_defs.h)
- [LSM public interfaces, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/security.h)
- [LSM dispatcher, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/security.c)
- [LSM initialization, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/lsm_init.c)
- [Security Kconfig and default ordering, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/Kconfig)

## 2. Architecture: hook registration and dispatch

At initialization, an LSM registers a set of hook functions through `security_add_hooks()`. The framework associates hooks with a module identity and adds them to the relevant hook lists. The dispatcher invokes the registered implementations for a given hook.

Conceptual path for a pathname-based file open:

```text
userspace openat2()/openat()
        |
        v
VFS path walk and permission checks
        |
        +--> DAC / inode mode and mount checks
        |
        +--> security_inode_permission() where applicable
        |
        +--> security_file_open() during file setup
                  |
                  v
             LSM hook dispatcher
                  |
       +----------+-----------+------------+
       |          |           |            |
     SELinux   AppArmor   Landlock       BPF LSM
       |          |           |            |
       +----------+-----------+------------+
                  |
           denial or success
```

This is a conceptual map, not a promise that every open traverses exactly these two hooks in this order. VFS operation, cached permission state, mount/idmap context, object type and kernel revision determine the actual call path. Inspect the exact call site before diagnosing a missing decision.

### API and call-path walkthrough

1. A VFS operation reaches a security wrapper such as `security_inode_permission()`, `security_file_open()`, `security_file_permission()` or `security_mmap_file()`.
2. The wrapper in `security/security.c` dispatches the corresponding hook list.
3. A hook can return an error; the framework's integer-hook aggregation preserves a denial rather than allowing a later module to turn it into success.
4. The subsystem propagates the error to the syscall, commonly as `-EACCES` or `-EPERM`; userspace observes `errno`.
5. Audit records are module-specific and may be absent, rate-limited or intentionally disabled. Absence of an audit line is not proof that no hook ran.

Inspect `include/linux/lsm_hook_defs.h` for signatures and `security/security.c` for dispatcher semantics. Do not copy a hook's behavior from an older kernel without checking its current prototype and call sites.

### Initialization and ordering

- `CONFIG_SECURITY` enables the framework; individual LSM Kconfig options control compiled-in implementations.
- `CONFIG_LSM` defines the default ordered list. The boot parameter `lsm=` can select enabled modules; exact restrictions and always-first/always-last ordering are kernel-version-specific.
- `security_add_hooks()` registers hooks during LSM initialization. These are not ordinary runtime-loadable modules.
- `security=...` is a legacy major-LSM selection mechanism; modern systems should reason about the `lsm=` list and the distribution's configuration.

**Documented fact:** the kernel documentation describes LSMs as build-time selectable and ordered.  
**Observed source behavior:** hook lists are populated during initialization and dispatched by the security core.  
**Engineering interpretation:** treat the active LSM list and order as part of the system's security ABI/configuration record; capture it in bug reports and fleet compatibility data.

## 3. Four policy models — do not conflate them

### SELinux: label/type enforcement

SELinux uses security contexts and a policy language to express subject/object relationships, types, roles and permissions. The kernel hook path obtains security state and consults SELinux policy/AVC logic. A denial can depend on process domain, object type, class, permission, transition rules and policy booleans.

Useful source:
- [SELinux hooks, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/selinux/hooks.c)
- [SELinux documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM)

### AppArmor: profile and path-oriented mediation

AppArmor attaches profiles to tasks and mediates operations using profile rules and path-related information, alongside other object and capability checks. Pathnames are not stable object identity: hard links, mount namespaces, rename and file descriptors make path interpretation subtle. AppArmor's implementation has to account for VFS semantics rather than treating a string path as a permanent identity.

Useful source:
- [AppArmor implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/apparmor)
- [AppArmor documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM)

### Landlock: task-scoped restrictions

Landlock lets a process restrict its own future access rights and those of descendants. It is designed to add restrictions on top of system policy, not to grant ambient authority. Rulesets are handled through a userspace ABI and are enforced for the task domain. Inherited restrictions compose so a descendant cannot use a later ruleset to relax restrictions already inherited.

Useful source:
- [Landlock kernel implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/landlock)
- [Landlock userspace ABI, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/userspace-api/landlock.rst)

### IPE: integrity properties

Integrity Policy Enforcement evaluates properties such as fs-verity signatures/digests, dm-verity measurements/signatures and boot-verified origin for operations such as execution, firmware loading and module loading. Its question is not simply "which subject label may access this object?" but "does this object have an integrity property trusted by the active policy?"

Useful source:
- [IPE implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/ipe)
- [IPE administrator documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/ipe.rst)

### Comparison

| Model | Primary policy input | Typical strength | Important limitation |
|---|---|---|---|
| SELinux | Subject/object labels, class and permission | Fine-grained system MAC | Policy authoring and labeling complexity |
| AppArmor | Task profile and mediated operation/path context | Practical profile-based confinement | Path and mount semantics require care |
| Landlock | Per-task ruleset and handled rights | Unprivileged self-restriction | Only operations/resources covered by its ABI are restricted |
| IPE | Integrity/measurement properties | Trust in executable/firmware/module provenance | Does not replace runtime MAC or defend against a compromised kernel |

No one model replaces DAC, capabilities, namespaces, seccomp, BPF verifier or device-level isolation.

## 4. Stacking semantics and the "allow overrides deny" misconception

LSM stacking is not a policy voting system where a permissive module can override a denial from another. For the common integer-returning access-control hooks, a negative return denies the operation. The dispatcher does not interpret a later zero as authority to erase an earlier denial.

This has two consequences:
- Adding a restrictive LSM can reduce the set of permitted operations; it should not expand another LSM's permissions.
- Order still matters for hook side effects, audit output, hook-specific short-circuit rules and initialization constraints. Do not assume order is irrelevant merely because denials compose restrictively.

Some hooks are not simple access-control decisions: blob allocation/free, notifications, capability mediation, task lifecycle and audit hooks have their own contracts. Read each hook's documentation and dispatcher implementation.

### Design trade-offs

**Option A — one comprehensive MAC policy (for example, SELinux):**
- Pros: centralized subject/object policy and rich domain transitions.
- Costs: labeling/policy complexity, integration burden and larger policy review surface.

**Option B — layered controls (system MAC + Landlock + seccomp + IPE):**
- Pros: defense in depth and task-local least privilege; integrity and syscall attack surface can be addressed independently.
- Costs: policy interactions, debugging complexity, deployment compatibility and multiple audit sources.

A simpler design that duplicates policy in every driver is usually rejected: it creates inconsistent enforcement, ABI fragmentation and bypasses through alternate interfaces. Drivers should expose standard subsystem interfaces and rely on system security hooks and device-specific authorization where appropriate.

## 5. Real SoC and driver integration examples

### Firmware and DSP loading

A DSP firmware image may be requested through firmware_class. IPE can enforce integrity properties for firmware operations when configured and supported; SELinux/AppArmor can constrain which service may trigger the operation. The DSP driver must still validate firmware format, version, memory ranges and device state. A signature or digest does not prove the image is compatible with the silicon revision.

### Kernel module and PCIe driver deployment

IPE policy may cover kernel-module loading. Module signature enforcement and lockdown are separate mechanisms. Once a PCIe driver is loaded, SELinux/AppArmor policy can constrain device-management services, but neither LSM prevents a malicious or buggy driver from programming an unsafe DMA address. IOMMU configuration and driver correctness remain separate controls.

### Audio control surfaces

A service can be confined from unrelated filesystem/network resources with Landlock and further constrained by SELinux/AppArmor policy. Access to ALSA device nodes and control interfaces is mediated through the relevant file/device paths, but policy must account for device-node ownership, udev rules, service transitions and any broker process. Do not assume restricting `/dev/snd/*` alone covers every route to audio hardware.

### Firmware IPC and device reset

LSM policy governs userspace access to interfaces; it does not quiesce remote firmware, stop DMA or revoke an already-programmed bus-master transaction. During DSP crash or PCIe reset, the driver must independently stop submissions, mask/synchronize IRQs, quiesce DMA, invalidate mappings and only then release memory. Security policy teardown and hardware teardown are different state machines.

## 6. Policy lifecycle, audit and operational safety

A production policy change should have explicit states:

```text
build candidate
   -> syntax/semantic validation
   -> permissive or audit-only observation (where supported)
   -> staged deployment
   -> activate/enforce
   -> monitor denials and service health
   -> retain known-good rollback path
```

Do not assume every LSM supports a permissive mode or atomic policy replacement. SELinux, AppArmor, Landlock and IPE have different interfaces and update semantics. IPE policy deployment/activation and SELinux policy reload are not interchangeable operations.

Capture:
- `/sys/kernel/security/lsm` when available;
- `CONFIG_LSM` from the running kernel config and `/proc/cmdline`;
- active policy mode and policy version;
- audit records with timestamp, PID/comm, subject, object, operation, decision and policy rule;
- kernel release, vendor build ID, relevant Kconfig, userspace policy tools and policy package revision.

Audit is evidence, not complete ground truth: events may be rate-limited, filtered, unavailable to the observer or absent for hooks that do not emit them.

## 7. Runnable labs

All labs are observational or run in a disposable userspace process. Do not alter the host's global LSM ordering or enforce a new system-wide policy on a production machine.

### Lab A — inventory active security configuration

```bash
uname -a
cat /sys/kernel/security/lsm 2>/dev/null || echo "securityfs LSM list unavailable"
cat /proc/cmdline
grep -E '^(CONFIG_SECURITY=|CONFIG_LSM=|CONFIG_SECURITY_SELINUX=|CONFIG_SECURITY_APPARMOR=|CONFIG_SECURITY_LANDLOCK=|CONFIG_SECURITY_IPE=|CONFIG_BPF_LSM=)' \
  /boot/config-$(uname -r) 2>/dev/null || true
```

Expected: kernel release, boot arguments, and (if exposed) a comma-separated active LSM list. A missing config file or securityfs mount is an environment limitation, not proof that the LSM is absent.

### Lab B — inspect Landlock ABI without restricting the shell

```bash
cat > landlock_probe.c <<'EOF'
#define _GNU_SOURCE
#include <errno.h>
#include <linux/landlock.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void)
{
    long abi = syscall(SYS_landlock_create_ruleset, NULL, 0,
                       LANDLOCK_CREATE_RULESET_VERSION);
    if (abi < 0) {
        perror("landlock ABI probe");
        return 1;
    }
    printf("Landlock ABI version: %ld\n", abi);
    return 0;
}
EOF
cc -Wall -Wextra -O2 landlock_probe.c -o landlock_probe
./landlock_probe
```

Expected: a positive ABI version when the syscall is supported; otherwise a clear errno such as ENOSYS. This probe does not create a ruleset or restrict the caller. Header availability and runtime ABI can differ.

### Lab C — inspect audit evidence safely

```bash
sudo ausearch -m AVC,USER_AVC,INTEGRITY_RULE,INTEGRITY_DATA -ts recent 2>/dev/null
journalctl -k --since "15 minutes ago" | grep -Ei 'avc:|apparmor|landlock|ipe' || true
```

Expected: matching records only if the relevant audit subsystem emitted them and permissions allow reading them. No output is not a test pass.

### Lab D — IPE policy inventory (read-only)

```bash
find /sys/kernel/security/ipe -maxdepth 3 -type f -print 2>/dev/null
```

Expected: policy/status nodes if IPE is configured, enabled and securityfs is mounted. Do not write policy or enforcing controls as part of this lab.

## 8. Debugging scenarios

### Scenario 1 — service gets EACCES after a policy rollout

Collect the syscall and object, process credentials, mount namespace, active LSM list/order, policy revision, audit record, DAC/mount flags and SELinux/AppArmor profile. Distinguish an LSM denial from DAC, read-only mount, Landlock inherited restriction and IPE integrity denial. Reproduce with the same service domain, not an interactive root shell.

### Scenario 2 — policy appears to allow access but operation still fails

A later LSM cannot generally override an earlier denial. Also inspect non-LSM causes: device absent, cgroup/device policy, namespace visibility, capability checks, filesystem state, driver ioctl validation and firmware/device state. Record exact errno and hook/audit evidence.

### Scenario 3 — firmware update passes signature verification but DSP refuses it

Integrity policy establishes only the configured trust property. Check firmware ABI/version, chip revision, DSP boot ROM requirements, segment bounds, reserved-memory layout, signature algorithm support and firmware readiness handshake. Never infer hardware compatibility from a valid signature.

### Scenario 4 — intermittent policy update or inode access crash

Investigate security-blob allocation/free ordering, RCU readers, object references, policy generation publication and module-specific synchronization. Use KASAN/KCSAN/lockdep, stress concurrent lookup/rename/unlink/exec and targeted fault injection. Do not add a global lock without measuring lock contention and reviewing lock ordering.

## 9. Non-obvious failure-first engineering challenges

1. **Hook coverage mismatch:** a policy may mediate `open()` but a previously acquired file descriptor can be used later. Review file-use hooks and descriptor lifetime, not only pathname checks.
2. **Mount and namespace identity:** path-based assumptions can break under bind mounts, idmapped mounts, rename, hard links and mount namespaces. Use the actual object/context passed to the hook.
3. **Policy update versus in-flight operation:** define whether an operation uses the policy generation observed at entry or can see a newly published generation mid-operation. Follow each LSM's synchronization contract.
4. **Audit backpressure:** excessive denial/success auditing can consume CPU and storage or lose records. Rate-limit and size the audit path; never make security decisions depend on userspace receiving an audit event.
5. **Device teardown boundary:** a denied userspace ioctl does not stop already submitted DMA or firmware commands. Driver teardown must establish hardware quiescence independently.

## 10. Common mistakes

- Treating LSMs as loadable modules that can be inserted/removed at runtime.
- Assuming `security=selinux` is equivalent to the full ordered `lsm=` stack.
- Believing one LSM's allow overrides another's deny.
- Treating AppArmor paths as permanent object identity.
- Treating Landlock as a privilege-granting mechanism.
- Treating IPE as a replacement for SELinux/AppArmor or module-signature enforcement.
- Assuming audit absence means no denial or no hook execution.
- Confusing policy revocation with revocation of already-open FDs or hardware DMA.
- Applying a global policy change directly to a production SoC without staged validation and recovery.

## 11. Validation strategy

Use a layered matrix:
- **Build/config:** LSM Kconfig dependencies, `CONFIG_LSM`, architecture and securityfs.
- **Userspace ABI:** Landlock ABI probe and per-ABI selftests.
- **Policy:** positive/negative tests for each subject/object/operation and each active LSM ordering.
- **Concurrency:** policy update/reload against open, mmap, exec, rename, unlink and namespace operations.
- **Lifetime:** inode/security-blob allocation/free and RCU readers under KASAN/KCSAN/lockdep.
- **Device integration:** firmware request, module load, ALSA control access, PCIe reset and DSP crash with hardware-specific tests.
- **Regression:** run `tools/testing/selftests/landlock`, SELinux/AppArmor tests and relevant IPE tests from the exact source tree; record skipped tests and config prerequisites.

Suggested source-tree commands (run from a configured kernel checkout):
```bash
./tools/testing/selftests/landlock/landlock_test
./tools/testing/selftests/landlock/fs_test
./tools/testing/selftests/landlock/net_test
```
Binary names and available test targets depend on the checked-out revision/build; inspect the selftests Makefile and use the supported `make -C tools/testing/selftests TARGETS=landlock` workflow for that tree. No test is claimed as run in this lesson authoring pass.

## 12. Exercises

**Beginner**
1. Explain the difference between DAC, capabilities, MAC and integrity policy.
2. Inventory the active LSM list and explain why the configured order matters.
3. Probe Landlock ABI and distinguish ENOSYS from permission or configuration errors.

**Intermediate**
1. Trace `openat2()` through VFS to the exact LSM hooks in the pinned source.
2. Compare SELinux type enforcement with AppArmor profile mediation for a service accessing `/dev/snd/controlC0`.
3. Write a policy rollout checklist for signed DSP firmware and kernel modules using IPE plus an existing MAC policy.

**Advanced / staff**
1. Design an LSM stack for a multi-tenant audio gateway. State which controls are system-wide MAC, per-process sandbox, integrity and device/firmware isolation.
2. Analyze an RCU/security-blob lifetime race during concurrent inode eviction and policy evaluation. Propose a reproducer and sanitizer plan.
3. Review the proposed Landlock capability-mediation series (below). Explain the hook contract, atomic-context constraints, compatibility and selftest coverage.

## 13. Upstream change and trend watch — 2026-12-08 06:18 IST

### Release/tree snapshot

- kernel.org: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06).
- **5.15.227** and **5.10.276** are marked EOL.
- linux-next: **next-20261207** (2026-12-07).
- Linus mainline HEAD: **292ac9b693fa0ccb541abb54c60a8507507ce364**, v7.4-rc6.

Sources: [kernel.org release index](https://cdn.kernel.org/), [active release lifecycle](https://www.kernel.org/releases.html), [Linus mainline history](https://github.com/torvalds/linux/commits/master).

### Selected security-relevant activity

1. **Merged mainline context — BPF fixes pull f675d60 (2026-12-06).** Includes BPF token inode reopen prevention and RCU inode-storage lifetime correction, among other BPF fixes. The inode-storage issue is relevant to LSM execution during RCU path walks. [Maintainer pull rationale](https://lore-kernel.gnuweeb.org/bpf/20261206013621.3015100-1-alexei.starovoitov%40gmail.com/) and [specific inode-storage fix f6f85b59](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875). Already in v7.4-rc6; not a new post-05:12 change.
2. **Proposed/review — Landlock mediation of capabilities guarding LSM policies.** Mickaël Salaün's [v2 six-patch series, 2026-11-17](https://lists.openwall.net/linux-kernel/2026/11/17/1380), explains that Landlock's capability-use restriction could be bypassed for capabilities checked internally by SELinux/AppArmor/Smack using `cap_capable()`. It proposes `security_capable_lsm()` and a `capable_lsm` hook so the policy-owning LSM can be identified without changing semantics for every existing capable hook consumer, including BPF LSM. The series notes possible atomic context and another task's credentials. [v3 follow-up, 2026-11-18](https://lists.openwall.net/linux-kernel/2026/11/18/2155). No merge into Linus mainline was confirmed in this pass.
3. **Proposed/review context — Landlock namespace-use mediation.** [v6 series, 2026-10-14](https://lists.openwall.net/linux-kernel/2026/10/14/775) proposes restricting namespace creation/join/acquisition through Landlock namespace hooks and a per-type permission model. Treat the review series as historical design context; current merge status was not independently confirmed here.
4. **Released/documented behavior — Landlock's monotonic restriction model.** The current upstream documentation says Landlock is unprivileged, stackable and adds restrictions without relaxing existing DAC/LSM controls. Its ABI/config/boot enablement must be probed on the target. [Userspace documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/userspace-api/landlock.rst).

### Why the capable_lsm proposal matters

Old design described by the series: a MAC LSM guarding its own policy uses a capability check path intentionally not mediated by every other LSM. A Landlock domain that denies general capability use may therefore fail to constrain an operation such as loading another LSM's policy.

Proposed design: a dedicated LSM-aware capability hook identifies the policy-owning LSM. This avoids changing the semantics observed by all existing `capable` hook consumers (including BPF LSM), but means a capability-restricting LSM may need to implement both general and LSM-specific capability mediation.

Impact: policy-management operations for SELinux/AppArmor/Smack and Landlock composition. Risk: hook context can be atomic and credentials may belong to another task; implementations must not sleep or assume `current_cred()`. Compatibility: proposed API only until merged; do not use in released driver/policy code without target-tree verification. Validation: Landlock selftests with Landlock+Smack/AppArmor stacks, SELinux loaded policy, non-root UID/GID, atomic-context call paths and audit expectations.

### Trend observations (evidence-scoped)

- **Policy composition is a live correctness boundary:** multiple November revisions of Landlock capability mediation indicate that a new restriction category must cover indirect capability checks, not only the obvious commoncap path.
- **LSM hook contracts need explicit consumer identity:** the proposed dedicated capable hook attempts to preserve semantics for existing generic hook consumers while allowing policy-owner-specific mediation.
- **Object lifetime remains security-relevant:** merged BPF inode-storage/RCU fix demonstrates that LSM execution can outlive a naive object-free assumption.

These are evidence-backed observations across review revisions and a merged lifetime fix; they are not a claim that the proposed capable_lsm interface has shipped.

### Validation and gaps

- Compare active `CONFIG_LSM`, boot `lsm=`, hook order, SELinux/AppArmor/Smack policies and Landlock ABI.
- Run Landlock selftests with each relevant stack; verify expected fail-before/pass-after behavior from the proposal only on a test kernel carrying the patches.
- Stress capability checks with another task's credentials, atomic context, policy reload and audit enabled.
- Test IPE firmware/module operations separately from MAC authorization.
- No local upstream clone/git blame, full kernel build, LSM selftest, policy enforcement test, KUnit, KASAN/KCSAN, QEMU or physical hardware test was executed in this run.

## 14. References

- [LSM framework, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/lsm.rst)
- [LSM hook definitions, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/lsm_hook_defs.h)
- [Security dispatcher, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/security.c)
- [SELinux hooks](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/selinux/hooks.c)
- [AppArmor source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/apparmor)
- [Landlock userspace ABI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/userspace-api/landlock.rst)
- [IPE documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/ipe.rst)
- [Landlock capability-mediation proposal](https://lists.openwall.net/linux-kernel/2026/11/17/1380)
- [Landlock namespace-use proposal](https://lists.openwall.net/linux-kernel/2026/10/14/775)
- [BPF inode-storage RCU fix](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875)

## 15. Knowledge check

1. Why are LSMs not ordinary loadable kernel modules?
2. Which source file defines hook signatures, and which dispatches them?
3. Can a later LSM allow override an earlier LSM denial?
4. How does Landlock differ from SELinux and AppArmor?
5. What does IPE validate that a conventional MAC policy may not?
6. Why does a valid firmware signature not prove DSP compatibility?
7. Why can a file descriptor continue to matter after a pathname policy decision?
8. What is the proposed purpose of `security_capable_lsm()`?
9. Why must a capable hook be safe in atomic context?
10. Which driver operations must still quiesce independently of LSM policy?

**Answer checkpoints:** LSMs are built-in/selected at boot; hook definitions live in `lsm_hook_defs.h`; dispatcher is in `security/security.c`; negative access-control decisions are not overridden by a later allow; Landlock adds task-scoped restrictions; IPE checks integrity properties; firmware compatibility and DMA quiescence remain driver/hardware responsibilities; the capable_lsm proposal scopes capability mediation to a policy-owning LSM and must be treated as unmerged until verified.

**Completion criteria:** explain one VFS hook call path from source, distinguish all four policy models, run the read-only inventory and Landlock ABI labs, and produce a policy rollout/rollback plus device-quiescence checklist.
