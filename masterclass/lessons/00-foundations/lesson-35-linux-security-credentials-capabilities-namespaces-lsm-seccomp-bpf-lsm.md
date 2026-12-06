# Lesson 35 — Linux Security Architecture: Credentials, Capabilities, Namespaces, LSM, Seccomp and BPF LSM

**Teaching baseline:** Linux v7.4-rc5 (pin all source-reading exercises to this tag unless stated otherwise).  
**Level:** Intermediate → Advanced → Staff engineering  
**Suggested duration:** 60 minutes  
**Previous:** Lesson 34 — Rust for Linux  
**Next:** Lesson 36 — eBPF architecture, verifier, BTF, CO-RE and observability (security hooks revisited).

## 1. Learning objectives

By the end, you should be able to:
- Trace a task's credentials and distinguish real/effective/saved/filesystem IDs and capability sets.
- Explain why capabilities split traditional root privilege, and why user namespaces change the meaning of privilege.
- Separate namespace isolation from authorization and from resource control.
- Describe the Linux Security Module (LSM) hook model, stacking, policy decisions and BPF LSM.
- Explain seccomp's syscall filtering boundary and its limits.
- Design a threat model for a kernel driver/ioctl interface exposed to containers.
- Diagnose a denial without weakening the security boundary blindly.
- Build a small userspace policy model and design KUnit/selftest/fault-injection coverage.

## 2. Why this architecture exists

Traditional Unix discretionary access control (DAC) centered on UID/GID and mode bits. The all-powerful superuser model made least privilege difficult: a daemon needing one privileged operation often ran with broad authority. Linux capabilities split privileged operations into named units; namespaces provide scoped views of global resources; LSM adds mandatory access-control and other security policy hooks; seccomp constrains the syscall surface available to a process.

These mechanisms solve different problems:
- **DAC:** who owns an object and what its mode bits permit.
- **Capabilities:** whether a task has a specific privileged authority in the relevant user namespace.
- **Namespaces:** which objects/resources a task can see or administer in its namespace context.
- **LSM:** whether a security policy permits an operation on the relevant subject/object.
- **Seccomp:** whether a syscall invocation, based on syscall number and arguments, is allowed to proceed.
- **Cgroups/rlimits:** how much resource a task can consume; not an authorization substitute.

A container is not a single security primitive. It is a composition of namespaces, credentials/capabilities, mount setup, cgroups, LSM policy, seccomp and runtime controls.

## 3. Request authorization: a layered mental model

```mermaid
flowchart TD
 U[Userspace syscall / ioctl] --> S[Syscall entry and seccomp]
 S --> V[VFS / subsystem / driver validation]
 V --> D[DAC and capability checks]
 D --> L[LSM hooks and active policies]
 L --> O[Object-specific operation]
 O --> H[Hardware / firmware action]
```

This is a conceptual map, not a universal literal call order. Actual ordering depends on syscall, subsystem, object type and hook placement. A driver may perform capability checks before or after other validation; VFS has its own permission paths; LSM hooks are placed at specific security-sensitive points. Always read the exact call path.

**Critical rule:** a successful capability check does not imply an LSM allow; an LSM allow does not make an invalid pointer safe; seccomp allow does not authorize the object operation.

## 4. Credentials and capabilities

A task refers to a `struct cred` containing identity and security state. Credentials are generally immutable after publication: code prepares a new credential object, modifies it while private, then commits it. This avoids readers observing partially updated credential fields.

Conceptual credential dimensions:
- real/effective/saved UID and GID;
- filesystem UID/GID used in filesystem permission checks;
- supplementary groups;
- permitted, effective, inheritable, bounding and ambient capability sets;
- user namespace association;
- LSM-specific security blob.

Capabilities:
- **Permitted (P):** capabilities the thread may make effective.
- **Effective (E):** capabilities currently used for permission checks.
- **Inheritable (I):** capabilities eligible to flow across exec under the capability rules.
- **Bounding (B):** ceiling on capabilities that can be gained through exec.
- **Ambient (A):** selected capabilities preserved across exec for eligible non-privileged executables.

Do not reduce this to "root equals all capabilities". UID 0 inside a child user namespace is not equivalent to host initial-user-namespace root. A capability is interpreted relative to a target user namespace and operation.

### Source-reading path

Pinned source:
- [include/linux/cred.h at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/cred.h)
- [kernel/cred.c at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/cred.c)
- [kernel/capability.c at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/capability.c)
- [security/commoncap.c at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/security/commoncap.c)

Inspect `prepare_creds()`, `commit_creds()`, `abort_creds()`, `cap_capable()` and the capability exec transition logic. Follow callers rather than assuming every permission check directly calls one helper.

**Concurrency/lifetime:** a credential pointer may be read under RCU. Never mutate a published credential in place. A reference to a task or cred does not freeze unrelated namespace, file or device state.

## 5. Namespaces: isolation is not authorization

Common namespaces:
- user: UID/GID mappings and capability scope;
- mount: mount topology;
- PID: process ID view and PID 1 semantics;
- network: interfaces, routes, sockets and network stack state;
- IPC: System V IPC and POSIX message queues;
- UTS: hostname/domain name;
- cgroup: cgroup namespace view;
- time: selected clock offsets.

A namespace creates a scoped view or ownership domain. It does not automatically isolate every kernel object, device register, DMA engine, firmware mailbox or shared physical resource.

### User namespace trap

A process can be UID 0 in a child user namespace while lacking authority over host resources owned by the initial user namespace. A driver that checks only `uid == 0` is almost certainly wrong. If the operation truly requires a capability, use the correct capability helper and user-namespace context; if it requires ownership of a device or object, check that object's policy too.

### Device nodes and containers

A visible `/dev/example` node is not proof of safe access. The path can be bind-mounted, device-cgroup policy can restrict it, LSM can deny open/ioctl, and the driver must still validate each operation. A malicious container can send malformed ioctl payloads after opening a device.

Pinned sources:
- [kernel/user_namespace.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/user_namespace.c)
- [kernel/nsproxy.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/nsproxy.c)
- [Documentation/admin-guide/namespaces](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/admin-guide/namespaces)

## 6. LSM architecture

LSM provides hooks at security-sensitive kernel operations. The framework is not one monolithic policy engine: selected LSMs implement hooks and maintain policy-specific state. Common examples include SELinux, AppArmor, Smack, TOMOYO, Landlock and BPF LSM (configuration and stacking availability vary by kernel build).

Typical conceptual path:
1. A subsystem reaches a security-sensitive operation.
2. It invokes the corresponding `security_*` wrapper.
3. The LSM framework dispatches configured hooks.
4. A policy can allow or deny; hook-specific semantics matter.
5. The caller handles the result and may return an errno.

Pinned sources:
- [include/linux/lsm_hooks.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/lsm_hooks.h)
- [security/security.c](https://github.com/torvalds/linux/blob/v7.4-rc5/security/security.c)
- [security/Makefile](https://github.com/torvalds/linux/blob/v7.4-rc5/security/Makefile)
- [LSM admin guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/admin-guide/LSM/index.rst)

Do not write a new LSM for a narrow device permission that can be expressed through an existing subsystem, device ownership, capabilities, SELinux/AppArmor policy or a dedicated mediated interface. New hooks and LSMs have a long-term ABI, maintenance and stacking cost.

### BPF LSM

BPF LSM allows BPF programs to attach to selected LSM hooks when the kernel is configured to support it. It can provide programmable policy/telemetry, but it does not bypass the hook's semantics, verifier, attach permissions or the system's LSM configuration. Treat BPF programs and maps as privileged policy artifacts. Pinning a program/map is not equivalent to securing its ownership or update path.

Pinned sources:
- [Documentation/bpf/prog_types.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/prog_types.rst)
- [samples/bpf](https://github.com/torvalds/linux/tree/v7.4-rc5/samples/bpf)
- [tools/testing/selftests/bpf](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/testing/selftests/bpf)

## 7. Seccomp: constrain the syscall surface

Seccomp filters can inspect syscall metadata and arguments and return actions such as allow, errno, trap, kill, trace or user notification (exact supported actions depend on kernel version/configuration). Classic seccomp-BPF filters are not general object-aware authorization policies.

A filter sees syscall number, architecture and raw argument values. It generally cannot safely dereference arbitrary userspace pointers to inspect pointed-to structures. This is intentional: pointer dereference would create TOCTOU and memory-safety problems.

Pinned sources:
- [kernel/seccomp.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/seccomp.c)
- [include/uapi/linux/seccomp.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/uapi/linux/seccomp.h)
- [Documentation/userspace-api/seccomp_filter.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/userspace-api/seccomp_filter.rst)

**Design trade-off:** syscall allowlists reduce attack surface but can break legitimate runtime/library behavior. Start with observed syscall traces and a narrow profile; test startup, error paths, plugin loading, crash reporting and upgrades. Do not blindly allow broad syscall families to "fix" a container.

## 8. Driver and SoC security: the attack surface

Consider an audio DSP control driver:
- userspace opens a misc/char device;
- ioctl configures a DSP pipeline;
- driver validates structure size/version and user pointers;
- driver checks caller authority and device state;
- driver sends firmware IPC;
- firmware configures DMA and DSP memory;
- completion arrives through IRQ/mailbox and wakes userspace.

Security questions:
1. Can an unprivileged process select arbitrary DSP memory addresses?
2. Does the firmware validate message length, opcode and shared-memory offsets?
3. Can a namespace/container reach the device node?
4. Does ioctl accept 32-bit compat layouts safely?
5. Can reset race with an ioctl or mmap?
6. Can DMA escape the intended IOMMU domain?
7. Does a firmware crash leave stale mappings or reusable handles?
8. Are debugfs, tracepoints and crash dumps leaking keys/audio buffers?

A capability check is only one layer. Validate all lengths, offsets, enum values, alignment, reserved fields, versioning and state transitions. Prefer handles/offsets within kernel-owned allocations over arbitrary physical addresses. Keep firmware protocol validation separate from userspace ABI validation.

## 9. Out-of-the-box: five security engineering challenges

### Challenge A — "Root" inside a container asks for a privileged ioctl
**Hypothesis:** a driver uses `capable(CAP_SYS_ADMIN)` but the operation is intended to be host-admin-only.  
**Think:** Which user namespace should own the authority? Is CAP_SYS_ADMIN overbroad? Can device ownership, a narrower capability, delegated file descriptor or privileged broker express the policy better? Test child user namespaces and host access separately.

### Challenge B — seccomp allows ioctl, but ioctl is unsafe
Seccomp cannot validate the pointed-to ioctl structure. The driver must validate the copied-in structure, size/version, pointer arithmetic and state. A syscall allowlist is not a substitute for robust ioctl parsing.

### Challenge C — firmware mailbox is a confused deputy
An unprivileged caller may induce a privileged kernel driver to ask firmware to access resources outside the caller's intended scope. Bind every firmware command to kernel-validated object handles and authorization; do not forward arbitrary caller-supplied addresses or opcodes.

### Challenge D — LSM policy update while device handles remain open
Ask whether permission is checked only at open or again at each sensitive operation. Decide what revocation semantics are required. Open-file lifetime and policy lifetime are different; document the intended behavior and test policy change after open.

### Challenge E — debug interface leaks secrets
A driver may restrict ioctl but expose the same memory through debugfs, tracepoints, mmap or crash dumps. Inventory all observation surfaces and define data classification, redaction and access policy.

## 10. Runnable userspace lab: layered policy model

The companion lab models capability scope, namespace identity, an LSM decision and seccomp syscall filtering. It is intentionally a teaching model—not a reimplementation of kernel security or a substitute for namespace/LSM/seccomp integration tests.

See [lab README](lesson-35-linux-security-lab/README.md) and [policy_model.c](lesson-35-linux-security-lab/policy_model.c).

Build:
```sh
cd masterclass/lessons/00-foundations/lesson-35-linux-security-lab
cc -std=c11 -Wall -Wextra -Werror -pedantic -O2 policy_model.c -o policy_model
./policy_model
```

Expected output includes allow for a scoped authorized request, and denials for a capability mismatch, LSM denial and syscall not in the seccomp allowlist. The model demonstrates why one successful layer does not imply overall authorization.

## 11. Debugging and observability

| Symptom | Investigate | Avoid |
|---|---|---|
| `open()` returns EACCES | DAC, mount flags, device node ownership, LSM audit | assuming capability failure |
| ioctl returns EPERM | capability/user namespace context, LSM hook, driver-specific check | granting CAP_SYS_ADMIN globally |
| container works on host but not inside namespace | UID/GID mapping, mount/device visibility, cgroup device policy, LSM | assuming namespaces automatically grant access |
| seccomp kills process | audit action, architecture/syscall number, runtime profile | disabling seccomp wholesale |
| firmware accepts unexpected command | ioctl validation, mailbox parser, shared-memory bounds, IOMMU | trusting firmware input |
| policy change does not revoke existing handle | open-time vs operation-time check design | assuming open permission is permanent or revocable automatically |

Useful tools: `strace`, audit logs, `dmesg`, `/proc/<pid>/status` (Cap* fields, Seccomp), `/proc/<pid>/uid_map`, `/proc/<pid>/gid_map`, `lsns`, `capsh`, `getcap`, `bpftool`, `perf`, ftrace and subsystem-specific tracepoints. Availability and privileges vary.

For kernel testing use KUnit for internal policy helpers, kselftest for userspace ABI and namespace/seccomp behavior, syzkaller for syscall/ioctl surface fuzzing, KASAN/KMSAN/KCSAN/UBSAN and fault injection where applicable. Test denied paths as thoroughly as allowed paths.

## 12. Source archaeology and design trade-offs

- Credential immutability plus RCU publication lets readers inspect credentials without observing in-place mutation. The cost is allocation/reference management and explicit commit/abort paths.
- Capabilities reduce the all-or-nothing root model but can become an overbroad permission bucket; prefer the narrowest object-specific policy that fits.
- LSM hooks centralize policy integration but create hook ABI/stacking and policy-composition complexity.
- Seccomp deliberately filters syscall metadata rather than dereferencing user pointers; object validation remains in the syscall/subsystem/driver.
- Namespaces isolate views and ownership contexts, but shared hardware and firmware remain shared physical resources.

Read history using the pinned source's git history and relevant LSM/security maintainer discussions. Separate commit rationale from your own architectural interpretation. This lesson does not claim proprietary vendor threat models.

## 13. Exercises

**Beginner**
1. Explain the five capability sets and identify which are consulted during exec.
2. Compare UID 0 in the initial user namespace and a child user namespace.
3. Explain why seccomp cannot validate an ioctl's pointed-to structure.

**Intermediate**
4. Draw the open→ioctl→firmware IPC path for a DSP control device and mark every validation boundary.
5. Create a seccomp profile for a small command-line tool using strace evidence; test error handling and startup.
6. Inspect `/proc/self/status` and map CapInh/Prm/Eff/Bnd/Amb to the model.

**Advanced / Staff**
7. Design a host-admin-only reset ioctl that is safe for a device fd passed into a container. State the user namespace and policy semantics.
8. Propose LSM or existing-policy integration for revocation after open; describe compatibility implications.
9. Design syzkaller/KUnit/kselftest coverage for malformed ioctl sizes, integer overflow, compat ABI, concurrent reset/remove and firmware crash.
10. Threat-model a DSP firmware mailbox as a confused deputy. Specify handles, message validation, DMA isolation and audit evidence.

## 14. Knowledge check — answer checkpoints

1. **Does CAP_SYS_ADMIN mean host root?** No. Capability checks are namespace-relative; identify the target object's user namespace and intended authority.
2. **Does a mount namespace isolate hardware?** No. It changes mount topology; device access still depends on node visibility, cgroups, LSM and driver checks.
3. **Can seccomp inspect a pointed-to ioctl struct?** Not safely as a general policy mechanism; validate it in the kernel operation after copying/validating userspace data.
4. **Does LSM allow imply the driver request is safe?** No. It only answers its policy hook; memory, range, state, lifetime and hardware checks remain necessary.
5. **Can an already-open fd bypass all future policy?** Depends on where checks are placed and the object's semantics. Specify open-time versus per-operation authorization and revocation.
6. **Does BPF LSM replace SELinux/AppArmor?** No. It is another programmable LSM integration point subject to kernel configuration, hook semantics and policy composition.

## 15. Session recap

- Credentials are immutable snapshots; capability checks are namespace-aware.
- Namespaces, capabilities, LSM, seccomp and cgroups are complementary, not interchangeable.
- Driver security must cover ioctl parsing, firmware IPC, DMA, mmap, debug interfaces and teardown.
- The best security design minimizes authority and validates at every trust boundary.
- A denial is diagnostic evidence; do not fix it by globally weakening policy.

## References

- [Linux v7.4-rc5 credentials](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/cred.h)
- [Linux v7.4-rc5 capabilities](https://github.com/torvalds/linux/blob/v7.4-rc5/security/commoncap.c)
- [Linux v7.4-rc5 LSM hooks](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/lsm_hooks.h)
- [Linux v7.4-rc5 LSM framework](https://github.com/torvalds/linux/blob/v7.4-rc5/security/security.c)
- [Linux v7.4-rc5 seccomp](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/seccomp.c)
- [Linux v7.4-rc5 seccomp filter documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/userspace-api/seccomp_filter.rst)
- [Linux namespaces documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/admin-guide/namespaces)
- [Linux security documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/security)
