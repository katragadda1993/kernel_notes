# Lesson 44 — Memory Cgroups, Container Isolation, OOM and Memory Accounting

**Path:** VM and memory engineering; cross-linked to driver lifecycle/capstone  
**Source baseline:** Linux **v7.4-rc6** (development baseline, not a stable release)  
**Duration:** 75–90 minutes  
**Prerequisites:** Lessons 41–43 (allocators, page tables, reclaim/MGLRU)

## Learning objectives

By the end, you should be able to:

1. Explain how memory is charged to a memory cgroup and why task membership, page ownership and charge lifetime are not identical.
2. Distinguish `memory.min`, `memory.low`, `memory.high`, `memory.max`, proactive reclaim and OOM.
3. Read hierarchical versus local event counters and correlate them with PSI, reclaim and application latency.
4. Diagnose a memcg OOM without assuming the host is globally out of RAM.
5. Account for kernel memory, page cache, anonymous memory, sockets and device-driver allocations with the correct ownership caveats.
6. Design container-visible DMA/audio/DSP interfaces without confusing cgroup accounting with DMA isolation or hardware quiescence.

## Why this exists: motivation and history

Linux control groups evolved from grouping tasks for resource accounting and control into a unified hierarchy. The memory controller makes memory pressure attributable to a workload rather than treating the machine as one undifferentiated pool. The v2 interface provides hierarchical controls and event reporting; v1 remains for compatibility but new deployments should prefer v2.

**Documented fact:** the v2 ABI defines separate best-effort protection, hard protection, throttling and hard-limit controls. **Observed implementation:** charge and reclaim paths operate on memory-cgroup state and reclaimable folios; not every allocation is reclaimable and not every allocation failure invokes OOM. **Engineering interpretation:** a container memory limit is a workload resource policy, not a complete bound on every byte a device or firmware can touch.

Pinned history/source entry points:
- [cgroup v2 design and memory controller, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/cgroup-v2.rst)
- [memcg implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/mm)
- [memcontrol.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memcontrol.c)
- [vmscan.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [OOM control definitions, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/oom.h)
- [cgroup v2 documentation, upstream current documentation](https://docs.kernel.org/admin-guide/cgroup-v2.html)

## Architecture and data flow

A simplified charge/reclaim flow:

```text
userspace allocation / page fault / page-cache / socket / kernel allocation
              |
              v
      memory charge attribution
              |
              v
      memcg page counters / ownership
              |
       +------+----------------------+
       |                             |
       v                             v
 usage below policy             threshold crossed
                                     |
                         memory.high: throttle + reclaim
                         memory.max: reclaim, then memcg OOM
                                     |
                         reclaimable pages / writeback / swap
                                     |
                         charge succeeds or allocation fails
```

This is a conceptual map, not one universal call path. Anonymous faults, page cache, socket memory, slab and driver allocations have different entry points and accounting rules.

### The four policy boundaries

| Interface | Meaning | What it does not mean |
|---|---|---|
| `memory.min` | Hard protection up to the effective boundary | Unlimited protection; overcommit can force OOM elsewhere |
| `memory.low` | Best-effort reclaim protection | Absolute reservation |
| `memory.high` | Throttling/reclaim boundary | OOM limit |
| `memory.max` | Hard usage limit; reclaim then memcg OOM if necessary | Exact instantaneous ceiling; transient overshoot can occur |

Ancestor settings constrain effective protections. A child cannot create more protected memory than its hierarchy grants.

### Accounting is not simply RSS

Inspect:
- `memory.current`: current charged memory for the cgroup and descendants.
- `memory.peak`: peak usage interface (where supported by the target kernel ABI).
- `memory.stat`: breakdown such as anon, file, kernel/slab and other documented counters; field set varies by kernel.
- `memory.events`: hierarchical events.
- `memory.events.local`: events local to this cgroup.
- `memory.pressure`: cgroup PSI where enabled.
- `memory.swap.current`, `memory.swap.max`: swap accounting/control where supported.

Do not add every `memory.stat` field: some are subsets or alternate views. Consult the exact kernel's documentation before building accounting equations.

## API and call-path walkthrough

1. A charge is requested by an allocation/fault path. The precise helper depends on the resource and kernel version.
2. The memory controller updates charge/accounting state associated with the relevant memory cgroup. Page-cache ownership and shared pages complicate attribution; current task membership alone is not a universal answer.
3. If a boundary is crossed, the controller may initiate reclaim. Reclaim scans eligible folios subject to policy, protection, GFP constraints and reclaim context.
4. At `memory.high`, tasks can be throttled and forced into direct reclaim. The kernel documentation explicitly says this does not invoke OOM by itself.
5. At `memory.max`, reclaim is attempted; if the charge cannot be satisfied and OOM is eligible, the memcg OOM path selects a victim within the constrained domain.
6. Allocation contexts that cannot sleep/retry or that are high-order may fail without the familiar OOM-killer path. Therefore absence of an OOM log does not prove absence of a memory-limit failure.

Useful source navigation (v7.4-rc6):
- `mm/memcontrol.c`: charge, uncharge, hierarchy, reclaim and event accounting.
- `mm/vmscan.c`: reclaim decisions and memcg reclaim integration.
- `mm/oom_kill.c`: OOM victim selection and kill path.
- `mm/page_alloc.c`: allocator slow path and allocation context.
- `Documentation/admin-guide/cgroup-v2.rst`: userspace ABI semantics.

## OOM: local versus global

A memcg OOM is constrained by a memory-cgroup domain. It should not be diagnosed as global OOM solely because a process was killed. Inspect kernel logs, cgroup events and the task's actual cgroup. `memory.oom.group` can make a cgroup subtree an indivisible workload for OOM selection, subject to documented exceptions such as protected tasks.

**Failure-first questions:**
- Did a charge fail because of `memory.max`, a cpuset/mempolicy constraint, an allocation order, or global pressure?
- Was OOM eligible in this allocation context?
- Did the OOM killer select one task or group-kill the workload?
- Did a supervisor move tasks between cgroups while pages remained charged elsewhere?
- Is the apparent leak actually page cache, slab, socket memory, pinned pages or a device pool?

## Driver and SoC integration

### Audio/DSP service in a container

A container's `memory.max` constrains charged host memory; it does not automatically revoke an already-programmed DMA descriptor or firmware shared-memory window. If a userspace audio service allocates buffers and passes them to a kernel driver, the driver must define:
- whether pages are pinned, mapped or copied;
- which cgroup is charged and when the charge is released;
- whether kernel-owned ring/descriptors are accounted and visible;
- what happens when a charge fails during stream setup or buffer growth;
- how stop/reset/remove proves DMA quiescence before unpin/unmap/free.

For a real-time audio period path, do not allocate unpredictably under `memory.high`. Preallocate bounded resources during a sleepable setup path, but cap the pool and provide a deterministic failure policy.

### PCIe accelerator and firmware

A device may hold IOVAs or firmware handles after the userspace process exits. Cgroup membership is not a hardware firewall. Use IOMMU domains, file/device ownership checks, per-context resource quotas and explicit teardown. Reset is not proof of quiescence unless the device/firmware contract guarantees it.

### Kernel memory caveat

Slab, page tables, stacks, sockets and other kernel allocations have accounting behavior that depends on configuration and allocation path. Driver allocations made with a device-wide cache or long-lived global pool may not naturally follow the initiating task's cgroup lifetime. Do not promise users that `memory.max` is a complete accounting limit for all physical resources.

## Two viable designs: shared global pool vs per-context pools

| Design | Advantages | Costs/risks |
|---|---|---|
| Shared bounded device pool | High reuse, low fragmentation, predictable hardware ring sizing | Cross-tenant attribution, fairness and cleanup complexity; one tenant can monopolize slots |
| Per-open/per-context pools | Easier quota/accounting and isolation; teardown can follow context lifetime | More memory overhead, fragmentation and setup latency; device may have limited queues |

A third option is dynamic allocation/mapping per request: lower idle footprint but higher latency and failure variability. Choose from measured queue depth, period deadline, memory budget and hardware limits. A simple per-task counter is not enough if firmware and DMA can outlive the task.

## Five non-obvious failure scenarios

1. **High pressure with no global shortage:** `memory.high` throttles a latency-sensitive audio service while host MemAvailable remains high. Correlate cgroup PSI and `memory.events.local`, not just host meminfo.
2. **Hierarchy overcommit:** multiple children declare large `memory.min` values; effective protection is constrained by ancestors. Expect reclaim elsewhere or OOM, not additive reservations.
3. **OOM without an OOM message:** a non-retryable/high-order/atomic allocation can fail without invoking OOM. Driver must propagate failure and unwind.
4. **Task migration across cgroups:** task membership changes do not imply every existing page or kernel object is instantly re-attributed. Inspect ownership/accounting semantics and charge migration behavior.
5. **Late firmware DMA after cgroup teardown:** cgroup deletion or process exit does not stop a bus master. Stop submissions, quiesce endpoint/firmware, drain IRQ/work, invalidate mappings and only then release pages and context.

## Observability and validation

Read-only baseline (run as an administrator; paths are examples):

```bash
findmnt -t cgroup2
cat /proc/self/cgroup
CG=/sys/fs/cgroup
cat "$CG/memory.current" 2>/dev/null || true
cat "$CG/memory.events" 2>/dev/null || true
cat "$CG/memory.stat" 2>/dev/null || true
cat "$CG/memory.pressure" 2>/dev/null || true
cat "$CG/memory.swap.current" 2>/dev/null || true
```

For a delegated test cgroup, inspect controller availability first:
```bash
cat /sys/fs/cgroup/cgroup.controllers
cat /sys/fs/cgroup/cgroup.subtree_control
```

A privileged test harness may create a child cgroup only where delegation and policy permit. Never change the host root cgroup's limits. Use a disposable VM or dedicated test host for OOM experiments.

### Bounded experiment (safe userspace workload)

Create a small test program that allocates/touches a configurable amount of anonymous memory and reports allocation failures. Run it only inside a disposable delegated cgroup with a deliberately generous limit. Capture before/after `memory.current`, `memory.events.local`, PSI and process exit status. Do not use an unbounded stress command on a shared machine.

Example harness outline:
```bash
# In a disposable VM, with a delegated cgroup path chosen by the administrator:
CG=/sys/fs/cgroup/lab-memcg
mkdir "$CG"
echo 256M > "$CG/memory.max"
echo 192M > "$CG/memory.high"
cat "$CG/memory.current" "$CG/memory.events.local"
# Place only the test process in the cgroup, then run a bounded allocator.
# Restore/remove the cgroup only after all tasks have exited.
```
Expected observation: crossing `memory.high` may increase the `high` event and induce reclaim/throttling; approaching `memory.max` may increase `max`/OOM-related events. Exact counters and workload outcome depend on kernel config, swap, reclaimable pages and allocation context. This is an experiment plan, not a claimed run.

### Kernel validation matrix

- KUnit: unit-test driver quota arithmetic, pool state transitions and error unwinds; don't mock the memcg implementation and call it an integration test.
- kselftest: cgroup-v2 ABI, event counters, task migration, OOM group semantics and permissions.
- Fault injection: fail allocation/map/pin at each setup stage; verify no descriptor or mapping survives teardown.
- KASAN/KCSAN/lockdep: CPU memory/lifetime/race/locking defects.
- Stress: concurrent create/destroy, task migration, memory.high pressure, swapoff, reset and suspend/resume.
- Hardware: DMA/IOMMU fault tests, firmware crash, late completion, PCIe FLR/hot-unplug and audio period deadline measurements.
- Metrics: p50/p99/p99.9 latency, XRUNs, PSI, memcg events, pool occupancy, IOMMU faults, outstanding descriptors and reset generation.

No CPU sanitizer proves device DMA has stopped. A software model validates state logic only.

## Common failure modes

- Treating `memory.high` as a hard limit or OOM trigger.
- Treating `memory.low`/`min` as additive reservations independent of ancestors.
- Reading only hierarchical `memory.events` and attributing descendant events to the wrong level.
- Summing overlapping `memory.stat` counters.
- Assuming every failed allocation invokes OOM.
- Assuming task migration immediately moves every existing page/kernel charge.
- Assuming cgroup deletion or process exit tears down DMA.
- Assuming device pool memory is charged to the userspace tenant automatically.

## Exercises

**Beginner**
1. Explain the difference between `memory.low`, `memory.min`, `memory.high` and `memory.max`.
2. Find the current cgroup of a process and read its local and hierarchical memory events.

**Intermediate**
3. Construct a bounded test that crosses `memory.high` but not `memory.max`; explain expected reclaim/throttling evidence.
4. Explain why host `MemAvailable` can be healthy while a container gets memcg OOM.
5. Trace a page-cache-heavy workload and distinguish anon, file and slab accounting without summing overlapping fields.

**Advanced/staff**
6. Design a containerized DSP service with a bounded coherent/streaming buffer pool, per-context quotas and firmware IPC. Specify charge ownership, reset and teardown ordering.
7. A driver allocation fails in atomic context under memcg pressure. Explain why retry/OOM assumptions are unsafe and design a deterministic fallback.
8. Design a test for task migration between cgroups while shared page cache and open device FDs remain alive.
9. Propose a KUnit/kselftest/hardware matrix for memcg pressure racing runtime suspend and PCIe reset.

## References (pinned)

- [cgroup v2 memory controller, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/cgroup-v2.rst)
- [memcontrol.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memcontrol.c)
- [vmscan.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [oom_kill.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/oom_kill.c)
- [page_alloc.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/page_alloc.c)
- [PSI documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/accounting/psi.rst)
- [cgroup v2 kernel documentation](https://docs.kernel.org/admin-guide/cgroup-v2.html)

## Knowledge check

1. Why is `memory.high` not equivalent to `memory.max`?
2. Why can a cgroup OOM occur without global OOM?
3. What is the difference between `memory.events` and `memory.events.local`?
4. Why does process exit not prove device memory is safe to free?
5. Which evidence distinguishes a memcg limit from an atomic/high-order allocation failure?

**Next:** Lesson 45 — Kernel memory accounting and slab/page-cache ownership, including driver allocation attribution and cgroup lifecycle edge cases.
