# Lesson 128 — NUMA Balancing, Memory Locality and Task/Page Migration

**Track:** VM, scheduler and device integration  
**Baseline:** Linux v7.4-rc6, links pinned to this tag  
**Prerequisites:** Lessons 126–127

## Learning objectives

- Explain automatic NUMA balancing and hinting-fault feedback.
- Distinguish task migration, folio migration, memory policy and memory-tier promotion.
- Trace NUMA scans and faults through scheduler and MM code.
- Explain why DMA-pinned, hugetlb and DAX memory are difficult locality signals.
- Audit page-table, TLB, secondary-MMU, folio-reference and pin lifetimes.
- Design measurable placement for VFIO/RDMA/io_uring, PCIe queues and audio/DSP workloads.

## 1. Why locality is a systems property

A task can execute on node 0 while its working set resides on node 3. Moving the task and moving its pages are different operations. The scheduler controls runnable task placement; the MM subsystem controls backing-page placement subject to mapping, reference, policy and device constraints.

Automatic NUMA balancing is a feedback mechanism. It scans eligible VMAs, makes selected mappings generate NUMA hinting faults, and uses those faults to estimate where a task accesses memory. The scheduler can use the resulting statistics to influence placement. It is not a guarantee that every page follows every task.

A simplistic “move task to least-loaded CPU” policy can increase remote-memory traffic. A simplistic “move all pages to the executing CPU's node” policy can violate explicit memory policy, thrash shared working sets, or break device DMA stability.

## 2. Keep four mechanisms distinct

| Mechanism | What changes | Constraints |
|---|---|---|
| Task migration | CPU on which a task runs | Affinity, cpuset, scheduler topology, hotplug |
| Page/folio migration | Physical backing node | Pins, mappings, references, locks, device/secondary-MMU translations |
| NUMA memory policy | Allocation preference and allowed nodes | Task/VMA policy, cpuset, capacity |
| Memory tier promotion/demotion | Page location across tiers | Hotness, tier capacity, migration support and reclaim |

Task migration can occur while pages remain fixed. Page migration can occur without moving the task. A remote page may be intentional under interleave or bind policies.

## 3. Automatic balancing data flow

```text
task_numa_work() scans eligible VMAs
        |
        v
NUMA hinting protection is installed
        |
        v
task accesses the mapping and faults
        |
        v
architecture fault entry -> handle_mm_fault()
        |
        v
NUMA hinting fault accounting
        |
        v
task_numa_fault() updates node statistics
        |
        +----> task placement feedback
        |
        +----> eligible page migration
```

The exact path depends on architecture and configuration. A hinting fault is not a normal absent-page fault: it samples access to an existing mapping whose protection was changed for observation.

### Source map — v7.4-rc6

- [NUMA memory policy documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/numa_memory_policy.rst)
- [Scheduler NUMA balancing](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/fair.c)
- [Fault handling](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memory.c)
- [Memory policy and NUMA migration](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/mempolicy.c)
- [Folio migration](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/migrate.c)
- [Reverse mapping and unmap](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/rmap.c)
- [Page migration documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/page_migration.rst)
- [DMA-pinned folio NUMA skip history](https://github.com/torvalds/linux/commit/03aa8e4f2732)

Read the current call paths in task_numa_work(), task_numa_fault(), task_numa_placement(), numa_migrate_preferred(), handle_mm_fault(), and the migration helpers. Use git blame and commit history in a local v7.4-rc6 clone to establish when each invariant was introduced; do not infer proprietary platform history.

## 4. Page migration is a protocol, not memcpy

A successful migration requires more than copying bytes. The kernel must isolate and validate the folio, coordinate references and mappings, install migration entries as appropriate, allocate destination memory, copy contents, replace mappings, update reverse mappings and complete required TLB/MMU synchronization. Concurrent faults and unmaps must see a valid state.

Failure modes include:
- destination allocation failure under memory pressure;
- folio becomes pinned or otherwise ineligible;
- concurrent unmap, truncate, reclaim or migration;
- shared mappings with consumers on multiple nodes;
- secondary MMU/device translation caches not invalidated correctly;
- cpuset or memory policy changes during placement.

A failed migration should leave the original mapping valid and release all temporary state.

## 5. Why DMA-pinned memory is a hard case

VFIO, RDMA and registered io_uring buffers may pin backing pages while a device uses their DMA mapping or IOVA. The DMA address is not a CPU physical address and does not tell the scheduler where the backing page resides. Moving the folio without coordinating the pin owner, IOMMU mapping and device translation can invalidate the device's view.

Excluding pinned folios from hinting protection preserves safety but also hides a locality signal from the scheduler. This is the central problem explored by a current proposed series.

### Upstream proposal: accessed-bit sampling for non-migratable memory

On 2026-12-06 Qiliang Yuan posted [PATCH 0/8: sched/numa placement signal for memory that NUMA balancing cannot migrate](https://lore.kernel.org/linux-mm/20261206-feat-numab-series-v1-0-2af21ad24718@linux.dev/). It proposes sampling accessed bits for pinned memory, hugetlb and DAX instead of installing hinting protections or migrating those pages; later patches use the signal to keep tasks closer to immovable memory. The series also considers secondary MMUs and sharing samples among threads.

**Classification: proposed/review only. It is not merged mainline or released functionality.**

The author reports VM measurements for specific configurations, including large improvements in some pointer-chasing workloads. These are author-reported results, not independently reproduced results here and not transferable to physical SoCs without measurement. The cover letter also identifies limitations when threads share pinned memory on different nodes.

This is a useful design trade-off: sample access without moving the pinned folio, but accept page-table walk cost, accessed-bit semantic/architecture concerns, secondary-MMU coordination and ambiguous signals for shared buffers. “Just migrate the pinned page” is not a valid simplification.

## 6. Device and SoC integration

### PCIe, VFIO, RDMA and io_uring
A userspace task may register/pin memory and submit work to a PCIe device. The task can migrate while its registered pages remain on the original node. Investigate CPU placement, folio node, device/root-port locality, queue affinity, MSI-X/NAPI completion placement, IOMMU mapping and completion latency separately.

### Audio and DSP
Moving an ALSA control or processing thread does not move a device-owned DMA buffer. A DSP may access shared memory independently of Linux task placement. For XRUN diagnosis correlate period deadlines, IRQ-to-thread latency, DMA completion, DSP firmware service, buffer locality and NoC/interconnect contention. CPU MHz or local DRAM alone is not a deadline guarantee.

### Memory tiering
Promotion/demotion is not task migration. A page can move between memory tiers while the task stays put. Measure access hotness, tier capacity, policy and task placement as separate signals.

## 7. Runnable lab A — inspect topology and policy

Read-only; does not trigger migration.

```bash
uname -a
numactl --hardware
numastat
grep -E 'Cpus_allowed_list|Mems_allowed_list' /proc/self/status
cat /sys/devices/system/node/node*/cpulist
cat /sys/devices/system/node/node*/distance
```

Expected output shape varies by host:

```text
available: 2 nodes (0-1)
node 0 cpus: ...
node 0 size: ... MB
node 1 cpus: ...
Cpus_allowed_list: ...
Mems_allowed_list: ...
```

Questions: Are CPU and memory nodes one-to-one? Are there memory-only nodes? Does the distance matrix show multiple locality levels? Is this physical or virtual topology?

## 8. Runnable lab B — compare controlled placement

Create a bounded page-touch microbenchmark:

```bash
cat > numa_touch.c <<'EOF'
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    size_t mib = argc > 1 ? strtoul(argv[1], NULL, 10) : 128;
    size_t bytes = mib * 1024UL * 1024UL;
    volatile unsigned char *p = malloc(bytes);
    struct timespec a, b;
    unsigned long long sum = 0;
    if (!p) { perror("malloc"); return 1; }
    memset((void *)p, 0, bytes);
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int r = 0; r < 20; r++)
        for (size_t i = 0; i < bytes; i += 4096) {
            p[i]++;
            sum += p[i];
        }
    clock_gettime(CLOCK_MONOTONIC, &b);
    printf("bytes=%zu checksum=%llu elapsed_ms=%.3f\n", bytes, sum,
           (b.tv_sec-a.tv_sec)*1000.0 + (b.tv_nsec-a.tv_nsec)/1e6);
    free((void *)p);
    return 0;
}
EOF
cc -O2 -Wall -Wextra -Werror numa_touch.c -o numa_touch
numactl --cpunodebind=0 --membind=0 ./numa_touch 128
numactl --cpunodebind=1 --membind=0 ./numa_touch 128
```

Expected output is a checksum and elapsed time, not a fixed performance number. Only run the second command if node 1 is allowed and exists. Repeat with randomized order and report distributions. This touches one byte per 4 KiB and is not a bandwidth benchmark or proof that automatic NUMA balancing migrated anything.

## 9. Observability and failure-first debugging

Useful interfaces, subject to kernel configuration:
- /proc/<pid>/numa_maps for VMA node distribution and policy;
- numastat -p <pid> for process counters;
- /proc/vmstat for exported NUMA hinting/migration counters;
- tracefs: discover events rather than assuming names;
- perf for page faults, context switches, migrations and architecture-specific memory events.

```bash
grep -Ei 'numa|migrate|sched_wakeup|sched_switch' \
  /sys/kernel/tracing/available_events 2>/dev/null
```

Scenarios:
1. **Pinned buffer stays remote:** verify pin owner, folio node, task CPU, device locality and queue/IRQ placement. Never force migration around the pin contract.
2. **Migration oscillation:** task and pages chase each other as workload phases change. Inspect scan rate, shared access, policy, cpuset and migration failures.
3. **KVM stale translation:** CPU PTE state is not the whole story. Audit MMU notifier and secondary-MMU invalidation ordering.
4. **Hotplug removes preferred CPU:** confirm fallback respects effective affinity/cpuset and leaves runnable work schedulable.
5. **XRUN despite local pages:** correlate IRQ, DMA, DSP and NoC tail latency; do not blame NUMA by default.
6. **Allocation failure:** confirm failed destination allocation unwinds state and preserves original mappings.

## 10. Concurrency and lifetime checklist

- A reference, DMA pin and migration-eligibility check are different contracts.
- PTE/PMD accessed-bit changes must use architecture/MM helpers and page-table locks.
- Reverse mappings mean one folio can be visible through multiple VMAs and tasks.
- TLB invalidation and secondary-MMU notifications are correctness requirements, not optional performance work.
- Migration entries coordinate concurrent faults; every error path must restore a valid mapping.
- Asynchronous NUMA work must respect task/mm lifetime and exit/fork teardown.
- Optional scan metadata allocation failure should skip sampling safely.
- cpuset and explicit mempolicy constraints remain authoritative.

## 11. Alternatives and engineering trade-offs

| Approach | Benefit | Cost |
|---|---|---|
| Automatic hinting-fault balancing | Adapts to phases | Scan/fault overhead; non-migratable mappings need special handling |
| Explicit mempolicy/cpuset | Predictable | Workload knowledge and operational maintenance |
| First-touch placement | Simple when initialization matches use | Parallel initialization/shared data can misplace pages |
| Pinning plus queue affinity | Stable device locality | Less flexibility and possible CPU imbalance |
| Proposed accessed-bit sampling | Locality signal without moving pinned pages | Not merged; scan, architecture, shared-thread and secondary-MMU questions |

A maintainable upstream design favors explicit ownership and conservative fallback over violating pinning, memory policy or translation invalidation contracts.

## 12. Validation plan

- KUnit: test pure accounting/policy helpers where a suitable test seam exists.
- kselftest: inspect tools/testing/selftests/mm and NUMA policy tests.
- Stress: task migration, cpuset updates, hotplug and memory pressure.
- KCSAN: data races; KASAN: lifetime; lockdep: lock-order problems.
- Fault injection: destination allocation failures where supported.
- KVM/VFIO/RDMA test: validate secondary-MMU and pin lifetime on a controlled test system.

Acceptance metrics: local/remote latency, task migrations, page migrations and failures, remote memory traffic, CPU capacity/frequency, I/O completion tail latency, audio XRUNs and energy. Record topology, kernel config, firmware, workload, repetitions and measurement method.

## 13. Exercises

**Beginner**
1. Explain why task migration does not imply page migration.
2. Inspect NUMA topology and a process's numa_maps.
3. Explain why a DMA-pinned folio is not freely movable.

**Intermediate**
1. Trace a hinting fault from architecture entry through MM and scheduler accounting.
2. Compare first-touch, explicit mempolicy and automatic balancing for producer/consumer threads.
3. Design an experiment separating remote-memory latency from CPU frequency effects.

**Advanced / Staff**
1. Audit migration of a folio mapped by a KVM guest and pinned for device DMA. Identify all translation caches and lifetime owners.
2. Design placement for io_uring registered buffers shared by threads on different nodes; explain why one preferred node can mislead.
3. Diagnose audio XRUNs when CPU locality improves but PCIe DMA completion worsens.
4. Review the proposed accessed-bit sampling series for page-table correctness, scan overhead, secondary-MMU safety and shared-thread ambiguity.

## References
- [NUMA memory policy, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/numa_memory_policy.rst)
- [Page migration, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/page_migration.rst)
- [fair.c](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/fair.c)
- [mempolicy.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/mempolicy.c)
- [migrate.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/migrate.c)
- [rmap.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/rmap.c)
- [Full linux-mm proposal thread](https://lore.kernel.org/linux-mm/20261206-feat-numab-series-v1-0-2af21ad24718@linux.dev/)

**Validation record:** Labs are documented, not executed in this publication. No kernel build, KUnit, kselftest, migration stress, KVM/VFIO/RDMA, physical SoC, DSP or audio test is claimed.
