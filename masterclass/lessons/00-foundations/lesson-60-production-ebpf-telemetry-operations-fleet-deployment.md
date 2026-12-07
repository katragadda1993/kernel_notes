# Lesson 60 — Production eBPF Telemetry Operations and Fleet Deployment

**Level:** Advanced / senior / staff  
**Duration:** 100–130 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 57–59; BPF verifier, BTF/CO-RE, libbpf skeletons, maps, links, ring buffers and event schemas.

## Learning objectives

By the end, you should be able to:
1. Design a least-privilege loader/collector split and explain the relevant capability, LSM, lockdown and BPF policy boundaries.
2. Treat bpffs pins as persistent references, not as a database or proof of ownership.
3. Reconcile kernel objects after daemon crash/restart without trusting PID files or stale userspace state.
4. Design map schema migration and rollback across independently upgraded producers and consumers.
5. Build a kernel/config/BTF/architecture/toolchain compatibility inventory and classify failures precisely.
6. Budget BPF memory, verifier complexity, event throughput and userspace queues.
7. Stage fleet rollout with canaries, health gates, audit trails and deterministic rollback.
8. Validate partial failure, hot-unplug, kernel upgrade and telemetry-induced workload perturbation.

## Why operations is a separate engineering problem

A program that passes the verifier is only one component of a deployed system. A production agent also owns file descriptors, BPF links, maps, pins, event consumers, service credentials, configuration, compatibility policy and rollout state. Those objects have different lifetimes.

A process can crash while a pinned map remains reachable. A link can disappear when its last reference closes while a pin or another FD retains a map. A kernel upgrade can preserve bpffs state but change BTF, helpers, attach support or semantics. A daemon restart must therefore discover actual kernel state rather than assume that the previous process's in-memory model survived.

**Documented fact:** BPF objects are kernel objects referenced by FDs and, when pinned, by bpffs dentries. Closing one FD does not destroy an object while other references remain.  
**Observed implementation:** inspect `fs/bpf/inode.c`, `kernel/bpf/syscall.c` and the BPF object/link operations at the pinned source revision below.  
**Engineering interpretation:** persistent pins need explicit ownership, schema identity and garbage-collection policy. A pin is not a transactional state store.

## Architecture: separate authority from observation

A defensible deployment separates a privileged control plane from a less-privileged data/telemetry plane:

```text
signed package + policy + compatibility manifest
                    |
           privileged loader
     (verify, reconcile, load, attach)
                    |
        BPF links / maps / pins
                    |
       kernel hooks and bounded events
                    |
          unprivileged collector
   (decode, validate, aggregate, export)
                    |
        local bounded spool / backend
```

The loader has narrowly scoped authority to load/attach and manage objects. The collector receives only the FDs or IPC stream it needs; it should not inherit broad administrative privileges merely because the loader needs them. The exact capability requirements depend on kernel version, configuration, program/map type, namespace and LSM policy. Do not hard-code a universal capability recipe: inspect the target kernel's BPF privilege checks and test the deployed policy.

### Alternative designs

| Design | Advantages | Costs / risks |
|---|---|---|
| One privileged daemon | Simple FD ownership and deployment | Large attack surface; parser/exporter compromise inherits loader authority |
| Privileged loader + unprivileged collector | Smaller privilege boundary; independent restart | FD handoff/IPC protocol, coordination and split failure handling |
| External supervisor + short-lived loader | Strong lifecycle isolation and auditability | More components and reconciliation complexity |

A maintainer may reject a seemingly simpler global pin directory or permissive capability grant because it obscures ownership, leaks stale objects, expands privilege and makes multi-tenant cleanup unsafe.

## Object and service lifecycle

### 1. Discover, do not assume

At startup:
- Read kernel release, architecture, relevant config, BTF availability and identity/hash.
- Record libbpf, bpftool, clang/LLVM and object build IDs.
- Inspect bpffs mount and expected pin roots.
- Enumerate only the agent's namespace/directory; validate object type and metadata.
- Compare observed programs, links and maps against a signed desired-state manifest.
- Refuse destructive cleanup when ownership cannot be established.

Never infer that an object belongs to the current agent from a name alone. Use an installation UUID, schema version, object build ID and explicit owner metadata. Treat metadata as a consistency aid, not as an authorization boundary.

### 2. Load and attach transactionally

A safe sequence is:
1. Validate package signature and manifest.
2. Check compatibility before loading.
3. Open object and configure map sizes/rodata.
4. Load; capture verifier log on failure.
5. Create links/attachments.
6. Verify attachment state and health counters.
7. Publish the new generation as active.
8. Retire the previous generation only after the new one is healthy.

Partial failure must unwind only resources created by this attempt. Do not detach an existing healthy program simply because a new attachment failed. Where hook semantics permit, use link-based ownership and an explicit handover protocol; not every attach type offers atomic replacement.

### 3. Crash recovery

After daemon crash, the kernel may retain pins and objects. Recovery algorithm:
- Open the agent-owned pin root.
- Validate object type and recorded generation.
- Check whether required program/link references still exist and whether attachment is effective.
- Recreate userspace consumers only after validating map/event schema.
- Identify orphaned generations conservatively.
- Remove only objects whose ownership and no-longer-needed status are proven.

A PID file is not evidence that a kernel link is alive. A process restart is not evidence that the old link is gone.

## bpffs ownership, pins and namespace boundaries

Relevant operations include `BPF_OBJ_PIN`, `BPF_OBJ_GET`, link pin/get operations and bpffs mount management. A pin extends reachability; it does not automatically provide:
- exclusive ownership;
- schema migration;
- access control beyond filesystem/mount/LSM policy;
- cleanup after package uninstall;
- compatibility across kernel upgrades.

Use a dedicated directory with controlled permissions and a documented owner. Consider mount namespaces and container visibility. Avoid sharing writable pins between tenants. A privileged cleanup service must not follow attacker-controlled paths or delete objects based only on a predictable filename.

### Pin naming and generation policy

Example conceptual layout (adapt to local policy):
```text
/sys/fs/bpf/telemetry/<agent-uuid>/
  generations/<generation-id>/
    maps/
    links/
    manifest.json
  active -> generations/<generation-id>
```
The symlink-like illustration is a naming convention, not a guarantee that every BPF object can be atomically switched as a filesystem tree. The control plane must implement and verify the actual handover.

## Map persistence and schema migration

Map persistence can be useful for counters, configuration and shared state, but it creates a compatibility contract. A map's kernel type, key/value sizes, flags, BTF key/value types, map-in-map relationships and semantic meaning all matter.

Use a manifest with:
- logical map name and kernel map type;
- key/value size and BTF type identity;
- flags, max_entries and NUMA/inner-map constraints;
- schema version and semantic version;
- migration function/version;
- expected producer and consumer generation.

### Migration strategies

**A. In-place compatible extension:** only when old readers safely tolerate the new representation and layout/semantics truly remain compatible. Do not assume appending a field is harmless: BTF and value-size contracts can change.

**B. New map + dual-read/dual-write:** create v2, populate/translate, run compatibility checks, switch readers/writers, then retire v1 after references drain. Safer rollback, more memory and temporary complexity.

**C. Reset ephemeral state:** appropriate for reconstructible counters/histograms, not durable policy or security state. Document the reset and its observability impact.

Prefer a new map for incompatible schemas. The additional memory is often cheaper than ambiguous interpretation of persistent bytes. Never reinterpret an old map merely because its pin name matches.

## Compatibility matrix: kernel is more than a version string

Record and test a tuple:
- kernel release and build identity;
- architecture and endianness;
- kernel config relevant to BPF, BTF, JIT, tracing and target hook;
- vmlinux BTF presence and identity;
- helper/kfunc availability and program/attach type;
- LSM, lockdown, unprivileged BPF and capability policy;
- libbpf, bpftool, clang/LLVM versions;
- object hash, CO-RE relocations and event schema version.

CO-RE relocates supported type/field references; it does not guarantee helper availability, kfunc semantics, attach support, permission or behavior. A vendor kernel may backport features without matching upstream version numbers. Feature probing and actual load/attach tests are stronger than release-string comparisons.

### Failure classification

| Symptom | Likely class | Evidence to capture |
|---|---|---|
| BTF file absent | Build/config/image | config, file identity, build manifest |
| CO-RE relocation failure | Type/layout mismatch | libbpf log, BTF, object BTF |
| Unknown helper/kfunc | Feature/API availability | verifier log, target feature inventory |
| Permission denied | Capability/LSM/lockdown/policy | audit log, credentials, policy |
| Attach rejected | Hook/driver/config support | attach type, target device, errno |
| Verifier rejection | Program safety/complexity | full verifier log, instruction and state limits |
| Program loads but no events | Runtime path/policy | link state, hook hit counters, filter config |

Do not convert every load failure into “kernel too old”; classify it before deciding whether to rebuild, change policy or reject the target.

## Resource budgets and multi-tenant safety

Set explicit budgets for:
- map count and map memory;
- max_entries and per-CPU multiplication;
- ring-buffer capacity and retained pages;
- verifier instruction/state complexity and load time;
- attached programs/links per tenant;
- event rate and maximum event size;
- userspace queue and spool disk usage;
- CPU time, wakeups and export bandwidth.

Per-CPU maps reduce cacheline contention but memory grows with possible CPUs and entries. A shared ring buffer simplifies ordering but can contend. Sharded buffers scale at the cost of cross-shard ordering. Sampling/aggregation bounds event volume but reduces forensic detail.

A tenant must not be able to exhaust global BPF memory or exporter disk through unbounded map creation or event production. Admission control must include worst-case CPU count and map sizing, not only current online CPUs.

## Security and auditability

- Verify signed artifacts before privileged loading.
- Keep private signing keys out of the target.
- Separate loader credentials from collector credentials.
- Restrict bpffs mount visibility and pin-directory permissions.
- Audit who loaded, attached, pinned, replaced and removed each object.
- Record object hash, manifest version, kernel identity, attach target and result.
- Avoid exporting raw packet payloads, addresses or firmware secrets unless required and authorized.
- Apply retention, redaction and tenant isolation to telemetry itself.
- Treat BPF program and map metadata as potentially sensitive operational information.

LSM and lockdown policy can affect BPF operations. The correct policy is deployment-specific; do not recommend disabling security controls to make a lab pass.

## Fleet rollout and rollback

Use a staged state machine:
```text
DISCOVER -> PREFLIGHT -> LOAD -> ATTACH -> CANARY
    -> HEALTHY -> EXPAND -> COMMIT
       \\-> FAILED -> DETACH_NEW -> RESTORE_OLD
```
The diagram is a proposed operational model, not a kernel API state machine.

Canary health gates should include:
- load/attach success and verifier rejection rate;
- expected hook-hit counters;
- producer reservation failures and userspace queue drops;
- collector CPU/memory and export backlog;
- host CPU/IRQ/NAPI latency and workload p99;
- audio XRUN/period-latency indicators where relevant;
- no unexpected map growth or stale generations.

Rollback must restore the previous known-good attachment and consumer schema. Keep the old generation until the new one passes health gates. For incompatible map state, rollback may require retaining v1 or running dual state; a binary rollback alone is insufficient.

## Failure-first scenarios

### Scenario 1: daemon crashes after pinning maps but before recording success
**Risk:** orphaned maps and ambiguous active generation.  
**Investigation:** enumerate only agent-owned pin root, compare generation manifest and link state, inspect references.  
**Recovery:** reconcile conservatively; do not delete by PID or filename alone. Add crash injection between each transaction step.

### Scenario 2: kernel update changes BTF or helper availability
**Risk:** old object relocates but fails helper/attach validation, or loads with changed assumptions.  
**Investigation:** compare BTF identity, config, verifier log and actual feature probes.  
**Recovery:** hold rollout, build a compatible artifact or disable optional telemetry; do not weaken global security policy.

### Scenario 3: stale v1 map is opened by v2 daemon
**Risk:** byte layout or semantics misinterpreted despite successful object open.  
**Investigation:** validate type, sizes, flags, BTF and schema manifest before use.  
**Recovery:** dual-map migration or reset only reconstructible state.

### Scenario 4: fleet rollout overloads CPU and disk
**Risk:** telemetry creates the regression it is meant to diagnose.  
**Investigation:** event-rate, ring failures, per-CPU CPU time, queue depth, spool growth and workload p99.  
**Recovery:** stop expansion, lower sampling, aggregate in kernel, cap queues and roll back if SLO gates fail.

### Scenario 5: NIC reset/audio suspend while telemetry detaches
**Risk:** BPF link lifetime is confused with driver DMA/IRQ quiescence.  
**Investigation:** correlate netdevice state, NAPI, DMA completion, page-pool references, ALSA trigger/PM state and BPF link lifecycle.  
**Recovery:** let each subsystem perform its own documented quiescence. Detaching telemetry does not stop NIC DMA or drain audio DMA.

## Runnable labs

These labs inspect a disposable test environment. They do not modify production attachment state. Run with appropriate privileges and only on a host where BPF policy permits the operation.

### Lab A — inventory the compatibility tuple
```bash
uname -a
uname -m
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF present" || echo "vmlinux BTF absent"
bpftool version
clang --version
pkg-config --modversion libbpf 2>/dev/null || true
mount | grep -E ' on /sys/fs/bpf '
```
Expected: kernel/architecture and tool versions print; BTF and bpffs checks report presence or absence. Absence is an inventory result, not a reason to disable security.

### Lab B — inspect only your agent-owned pins
```bash
sudo bpftool prog show
sudo bpftool map show
sudo bpftool link show
sudo find /sys/fs/bpf/telemetry -maxdepth 4 -ls 2>/dev/null
```
Expected: current BPF objects/links/maps and any agent-owned pins are listed. Do not delete objects during this lab.

### Lab C — inspect BPF policy and kernel configuration
```bash
sysctl kernel.unprivileged_bpf_disabled 2>/dev/null || true
grep -E 'CONFIG_(BPF|BPF_SYSCALL|DEBUG_INFO_BTF|BPF_JIT)=' /boot/config-$(uname -r) 2>/dev/null || true
```
Expected: available policy/config values; missing config file is not proof that an option is disabled.

### Lab D — test service supervision in a disposable unit
Create a local test service only after reviewing your init system's policy. For systemd, inspect:
```bash
systemctl show --property=User,Group,NoNewPrivileges,CapabilityBoundingSet   your-telemetry.service
systemctl cat your-telemetry.service
journalctl -u your-telemetry.service --since today
```
Expected: effective unit configuration and logs. Do not copy a broad capability set from another distribution; derive minimum authority from the actual program types and operations.

### Lab E — rollout simulation (userspace-only)
Implement a small state-machine test with injected failures after preflight, load, attach, canary and commit. Assert that failure before commit preserves the old generation and that cleanup removes only resources created by the failed generation. This is a design exercise; no kernel objects are changed.

## Observability and validation plan

- BPF selftests for object/map/link operations and target hook support.
- KUnit for userspace-independent policy/state-machine helpers if extracted into kernel code; do not force kernel tests onto a userspace agent.
- Decoder fuzzing with truncated, oversized, unknown-version and malformed events.
- Fault injection at every loader transaction boundary.
- Stress daemon crash/restart, attach/detach, kernel upgrade and concurrent operator actions.
- KASAN/KCSAN/lockdep for kernel-side changes; sanitizers for userspace decoder/agent.
- Measure no-agent baseline, aggregate-only, sampled events and full event stream.
- Test at least one older LTS and one current kernel per supported architecture/configuration.
- Test NIC reset, PCIe error recovery, runtime PM and audio suspend independently; verify telemetry does not claim to own device quiescence.

## Common failure modes

- Treating bpffs pins as durable schema-compatible storage.
- Using PID files as proof of link existence.
- Granting CAP_SYS_ADMIN broadly without checking modern BPF privilege policy.
- Assuming CO-RE guarantees helper/attach compatibility.
- Deleting all pins on uninstall without checking shared ownership.
- Replacing a healthy program before new-generation health checks pass.
- Using unbounded userspace queues or disk spools.
- Ignoring map memory multiplication on large CPU-count systems.
- Counting only kernel ringbuf failures and missing downstream exporter loss.
- Claiming telemetry detach quiesces DMA, IRQ or firmware activity.

## Exercises

**Beginner**
1. Produce a compatibility inventory for two different kernel installations.
2. Explain the difference between an FD, a pin and a BPF link.
3. Inspect an agent-owned bpffs directory without changing it.

**Intermediate**
4. Define a versioned map manifest and decide which schema changes require a new map.
5. Design a privileged loader/unprivileged collector FD handoff.
6. Write a rollout state machine with failure injection and safe rollback.

**Advanced / staff**
7. Design fleet-wide quotas for per-CPU maps and ring buffers on systems with different possible-CPU counts.
8. Prove that uninstall cannot remove another tenant's object; define ownership and namespace boundaries.
9. Design crash recovery for every failure point between load, attach, pin and commit.
10. Propose a validation matrix spanning LTS kernels, BTF/no-BTF, architecture, lockdown, NIC reset and audio runtime PM.
11. Define SLO gates that detect the observer effect before fleet expansion.
12. Review whether an apparently simpler shared writable bpffs namespace is acceptable for multi-tenant hosts; justify the security and operational decision.

## Upstream source archaeology (pinned)

All implementation links below refer to the same v7.4-rc6 commit, not moving master:
- [BPF syscall/object operations](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [bpffs implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/bpf/inode.c)
- [BPF ring-buffer design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst)
- [libbpf overview](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/libbpf/libbpf_overview.rst)
- [BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [BPF documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)

**Documented facts** are the documented object and API contracts. **Observed source behavior** must be checked at the pinned files and call paths. **Engineering proposals** in the state machine, manifest and rollout design are educational architecture, not upstream kernel features.

## References

- [Kernel BPF documentation](https://docs.kernel.org/bpf/)
- [libbpf API documentation](https://libbpf.readthedocs.io/)
- [bpftool documentation](https://github.com/libbpf/bpftool)
- [BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- Lessons 57–59 and [Interview Question Bank](../../INTERVIEW-QUESTION-BANK.md)

**Validation status:** Labs and validation plans are documented. No kernel build, BPF load/attach, service deployment, fleet rollout, fault injection, selftest, fuzzing, benchmark or physical hardware test was executed for this lesson.
