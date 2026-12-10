# Lesson 129 — Memory Tiering, DAMON and Proactive Reclamation

**Track:** Memory management / NUMA / reliability / driver integration  
**Baseline:** Linux **v7.4-rc6** (all source links below are pinned to this tag unless explicitly labelled otherwise).  
**Status:** Instructional lesson. Labs are not claimed as executed.

## Learning objectives

By the end, you should be able to:

1. Explain memory tiers, node demotion targets, promotion and demotion without conflating them with ordinary NUMA balancing.
2. Describe DAMON's sampling model and the division between monitoring (DAMON) and action policy (DAMOS).
3. Read DAMOS access patterns, quotas, watermarks, filters, statistics and action semantics.
4. Compare proactive reclamation, MGLRU reclaim, NUMA migration and application-directed placement.
5. Identify why DMA-pinned, device-private, DAX, hugetlb and secondary-MMU mappings require special treatment.
6. Design safe experiments for memory pressure, tier movement, NVMe-backed slow memory and latency-sensitive audio/DSP workloads.
7. Audit lifetime, locking, accounting and failure recovery in a memory-tiering implementation.

## 1. Why this exists: history and motivation

Large systems increasingly expose more than one effective memory performance class: local DRAM, remote NUMA DRAM, CXL-attached memory, persistent/device memory, or other slower capacity. A single flat "free pages" view cannot express the performance cost of placing a hot working set on a slow tier.

Linux memory tiering builds on NUMA topology and migration. Nodes are grouped into tiers based on relative performance; demotion targets describe where colder pages may move. Automatic NUMA balancing can provide access feedback and promote hot pages, while reclaim can demote pages when faster tiers need capacity.

DAMON (Data Access MONitor) takes a different approach: it samples memory access patterns with bounded monitoring overhead and exposes those observations to policy. DAMOS (DAMON-based Operation Schemes) applies configurable actions to regions matching access/age/size patterns. DAMON_RECLAIM is one consumer: proactive reclaim of cold memory under configured conditions. It is not a replacement for normal LRU/MGLRU reclaim or a guarantee that a page is safe to discard.

**Documented rationale:** kernel documentation describes DAMON_RECLAIM as proactive/lightweight reclamation under light memory pressure, intended to reduce later direct-reclaim and kswapd latency spikes in suitable overcommitted workloads. It explicitly does not replace LRU-based reclaim. See the pinned DAMON docs below.

**Observed source behavior:** DAMON monitoring regions are sampled and aggregated; DAMOS evaluates scheme access patterns, quotas, watermarks and filters before asking an operation set to perform an action. "Tried" and "applied" are different statistics.

**Engineering interpretation:** DAMON is a feedback sensor and policy framework, not an oracle. Sampling granularity, access pattern phase changes, quota, page type, pin state and device ownership determine whether a policy is beneficial.

## 2. Architecture and data flow

```text
Workload accesses / page-table or operation-set observations
                    |
                    v
          DAMON monitoring context
       (targets, regions, sampling, aggregation)
                    |
                    v
        DAMOS scheme evaluation
 access pattern + age + size + filters
        + quotas + watermarks
                    |
                    v
             operation set
       (reclaim / pageout / migrate /
          other supported action)
                    |
                    v
      VM reclaim / migration machinery
       folio isolation, references,
       writeback/swap, mapping update,
       TLB + secondary-MMU coordination
                    |
                    v
       memory-tier / NUMA / device effects
```

Keep four distinct concepts separate:

- **DAMON monitoring:** where and how often memory is accessed, approximately.
- **DAMOS policy:** which observed regions are eligible and under what resource budget.
- **Action implementation:** what the selected operation set actually does.
- **VM correctness:** whether reclaim/migration can safely complete with mapping, reference, pin and translation invariants intact.

### Memory-tier movement

- **Promotion:** move a page/folio from a slower tier toward a faster tier because it is hot or otherwise valuable.
- **Demotion:** move colder pages from a constrained faster tier to a slower tier to preserve fast capacity.
- **Reclaim:** free memory, possibly after writeback or swap, according to VM policy.
- **Proactive reclaim:** attempt selected reclaim before severe pressure forces allocation paths into expensive direct reclaim.

Do not equate demotion with reclaim: demotion preserves contents on another tier; reclaim may discard clean file cache or write data to backing storage.

## 3. DAMON and DAMOS concepts

### DAMON monitoring

A DAMON context has targets and monitoring regions. The monitoring backend (for example, virtual-address-space or physical-address-space operations) determines how observations are collected. Sampling and aggregation intervals trade temporal resolution against overhead.

A region's access count is an estimate over an aggregation interval, not a precise hardware performance-counter trace. A workload phase can change between samples. Region splitting/merging adapts spatial granularity but introduces bookkeeping and scan cost.

### DAMOS scheme

A scheme describes:

- **Access pattern:** bounds for region size, number of accesses and age.
- **Action:** an operation supported by the selected operation set.
- **Quotas:** limit action time and/or bytes over a reset interval; prioritization weights influence which eligible regions are handled first.
- **Watermarks:** activate/deactivate a scheme based on a system metric such as free-memory rate.
- **Filters:** include/exclude memory types or other supported target properties.
- **Statistics:** distinguish tried regions/bytes from applied regions/bytes and quota exhaustion.

A zero action count does not necessarily mean the monitor is broken: the access pattern may match nothing, a filter may reject candidates, a watermark may disable the scheme, quota may be exhausted, or the operation set may fail to apply an action.

### Watermark hysteresis

The high/mid/low thresholds are intended to avoid running an expensive scheme continuously when it is unnecessary. Configure and validate the exact semantics from the target kernel's DAMON sysfs documentation; do not copy thresholds from another machine. A bad threshold can oscillate policy activation or reclaim too aggressively.

## 4. Call paths and source map

Use these exact v7.4-rc6 sources:

- [DAMON design](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/damon/design.rst)
- [DAMON usage/sysfs](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/usage.rst)
- [DAMON-based reclaim](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/reclaim.rst)
- [DAMON core](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/core.c)
- [DAMON sysfs interface](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/sysfs.c)
- [DAMON reclaim module](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/reclaim.c)
- [Memory tiering](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memory-tiers.c)
- [Reclaim/vmscan](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [Migration](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/migrate.c)
- [MGLRU](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)

Call-path study (verify exact symbol names and configuration in the pinned tree before using them in a patch):

1. Userspace configures a DAMON context/target/monitoring attributes and commits the configuration through the DAMON sysfs interface.
2. The DAMON worker performs sampling and aggregation using the selected operations backend.
3. The DAMOS evaluation path checks access pattern, region age/size, filters, quotas and watermarks.
4. The selected operation set receives eligible regions and performs its action.
5. For reclaim, the VM's reclaim machinery still owns page isolation, reference checks, writeback/swap and freeing. DAMON does not bypass VM invariants.
6. For migration/demotion, VM migration machinery owns source/destination allocation, folio isolation, mapping replacement, TLB invalidation and secondary-MMU notification.

Do not assume that every DAMOS action uses the same call path or that every "applied" region means every page in the region moved. Inspect operation-set code and statistics.

## 5. API and operational walkthrough

### DAMON sysfs

The sysfs interface is intentionally a structured configuration interface, not a stable ioctl ABI for arbitrary in-kernel drivers. A typical hierarchy contains monitoring contexts, targets, monitoring attributes and schemes. A scheme includes access-pattern bounds, action, quotas, watermarks, filters and stats.

Discover the actual mounted hierarchy before writing:

```sh
mount | grep -E 'damon|sysfs'
find /sys/kernel/mm/damon -maxdepth 5 -type f 2>/dev/null | head -80
grep -E 'CONFIG_DAMON|CONFIG_DAMON_RECLAIM' /boot/config-$(uname -r) 2>/dev/null
```

If the kernel exposes no DAMON sysfs directory, that is a configuration/availability result, not proof that the feature does not exist in all kernels.

### DAMON_RECLAIM

DAMON_RECLAIM is a configured kernel facility. Its parameters and enablement vary with kernel configuration and version. Never enable it on a production target simply because a tutorial uses it. First measure its target selection, effective quotas, watermark state, reclaim activity, refaults and workload tail latency.

### MGLRU relationship

Multi-Gen LRU is part of normal reclaim's page-aging/eviction machinery. DAMON can provide a different observation/policy mechanism. They may complement each other; do not claim DAMON replaces MGLRU or that a DAMOS action has the same semantics as an LRU generation aging decision.

## 6. Hardware and SoC integration

### CXL/NUMA memory tier

A memory node may be slower because of distance, bandwidth, contention or media characteristics. Tier ranking is a platform description, not a per-request latency guarantee. Validate node distances, bandwidth, access latency and topology after hot-add/offline events.

### PCIe DMA and pinned buffers

A DMA-pinned folio cannot be treated as ordinary movable memory. The pin owner, DMA mapping, IOMMU IOVA, device translation caches and completion state must be coordinated. A DMA address is not a physical node identifier. Proactive reclaim must not reclaim or migrate a buffer still owned by a device.

### Audio/DSP

Consider a CPU-produced audio buffer consumed by a DSP through shared memory. A reclaim or tier-demotion policy that targets the wrong region can increase memory latency or cause faults/writeback at an unfortunate time. Audio buffers may be long-term pinned, reserved, coherent DMA allocations or subsystem-managed memory; each has different migration/reclaim eligibility. Measure period deadline, DMA completion, DSP service and NoC contention—not merely page hotness.

### NVMe and storage

Cold page cache can be reclaimed, but the cost of refaulting it may be high if the backing device is slow or busy. Proactive reclaim shifts cost earlier; it does not remove I/O cost. Correlate major faults, readahead, writeback, NVMe queue latency and application p99.

## 7. Failure-first engineering cases

At least five non-obvious failure modes deserve explicit testing:

1. **Hot/cold phase inversion:** a region becomes hot immediately after DAMON samples it as cold. A delayed action reclaims or demotes it. Measure refault and tail-latency penalty; shorten sampling only if overhead remains acceptable.
2. **Pinned DMA buffer:** a scheme matches a region but migration/reclaim rejects it or the wrong filter classifies it. Verify pin owner, page type and operation-set filters; never bypass pin accounting.
3. **Memory hotplug during tier action:** node removal invalidates a target node or demotion path. Audit node online state, tier rebuild, references and retry/fallback behavior.
4. **Writeback congestion:** proactive reclaim pushes dirty pages into writeback and competes with NVMe/audio logs. A low free-memory threshold can trigger a burst. Observe writeback, PSI, IO latency and quota behavior.
5. **Policy lifetime race:** userspace stops/reconfigures a context while worker activity is in flight. Follow stop/commit synchronization, references and teardown ordering; do not assume sysfs write completion implies all asynchronous work has vanished unless documented.
6. **NUMA promotion/demotion oscillation:** task placement and memory-tier policy react on different timescales. Observe repeated node movement and migration failures; add hysteresis rather than simply increasing aggressiveness.
7. **Secondary-MMU stale mapping:** KVM/VFIO or device translation caches may retain mappings. Verify MMU notifier and invalidation ordering on the target architecture.

## 8. Alternatives and trade-offs

| Approach | Strength | Cost / risk |
|---|---|---|
| MGLRU/normal reclaim | Integrated with allocation pressure and VM aging | Reactive pressure can create latency spikes |
| DAMON/DAMOS proactive reclaim | Pattern-aware, quota/watermark controlled | Sampling error, policy tuning and action overhead |
| NUMA balancing/tiering | Scheduler and memory placement feedback | Migration cost, phase lag and pin restrictions |
| Application madvise/mempolicy | Workload owner supplies intent | Requires application changes and correct hints |
| Static reserved pools for DMA/audio | Predictable ownership and latency | Capacity fragmentation and less flexibility |
| Firmware/platform memory manager | Can account for platform-specific resources | Opaque policy, portability and observability challenges |

A simpler "reclaim every cold-looking page" policy is intentionally unsafe: sampled coldness is not proof that a page is discardable, unpinned, unmapped elsewhere, clean, or outside a latency-critical path.

## 9. Runnable labs

All labs below are designed to be safe/read-only by default. They are not executed as part of this publication.

### Lab A — inspect tier topology and DAMON availability

```sh
uname -a
numactl --hardware 2>/dev/null || true
for n in /sys/devices/system/node/node[0-9]*; do
    [ -d "$n" ] || continue
    echo "== $n =="
    cat "$n/meminfo" 2>/dev/null | head -5
    cat "$n/distance" 2>/dev/null || true
done
find /sys/kernel/mm/damon -maxdepth 5 -type f 2>/dev/null | sort | head -100
```

Expected output: kernel identity; available NUMA nodes and distance rows if NUMA sysfs is enabled; DAMON files if the running kernel exposes that interface. Systems with one node or disabled DAMON may show less output. No output is not a test failure.

### Lab B — correlate reclaim and pressure counters

```sh
grep -E '^(pgscan|pgsteal|pgdemote|pgpromote|workingset_refault|pswpout|pswpin)' /proc/vmstat
cat /proc/pressure/memory
cat /proc/pressure/io
```

Take two timestamped snapshots under a controlled workload. Counter deltas are system-wide and cannot attribute activity to a single DAMON scheme. Correlate with scheme statistics and process-level measurements before drawing conclusions.

### Lab C — bounded page-touch experiment (userspace only)

Save as `tier_touch.c`:

```c
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static double seconds(struct timespec a, struct timespec b)
{
    return (b.tv_sec - a.tv_sec) +
           (b.tv_nsec - a.tv_nsec) / 1e9;
}

int main(int argc, char **argv)
{
    size_t mb = argc > 1 ? strtoul(argv[1], NULL, 10) : 64;
    if (!mb || mb > 512) {
        fprintf(stderr, "usage: %s [1..512 MiB]\n", argv[0]);
        return 2;
    }
    size_t len = mb * 1024UL * 1024UL;
    long page = sysconf(_SC_PAGESIZE);
    unsigned char *p = mmap(NULL, len, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (size_t off = 0; off < len; off += (size_t)page)
        p[off] = (unsigned char)(off / (size_t)page);
    clock_gettime(CLOCK_MONOTONIC, &b);
    printf("allocated=%zu MiB page_size=%ld first_touch=%.6f s\n",
           mb, page, seconds(a, b));
    munmap(p, len);
    return 0;
}
```

Build/run:

```sh
cc -O2 -Wall -Wextra -Werror tier_touch.c -o tier_touch
./tier_touch 64
```

Expected output shape: `allocated=64 MiB page_size=<system page size> first_touch=<measured seconds> s`. Timing is machine-specific. This experiment does not prove DAMON behavior, tier promotion, NUMA placement or reclaim. Extend only in a controlled VM/lab and inspect `numa_maps`/node counters.

## 10. Observability and validation plan

- DAMON/DAMOS scheme stats: tried/applied bytes, quota exhaustion, snapshots and effective quotas.
- VM counters: pgscan/pgsteal, pgdemote/pgpromote where available, workingset refaults, swap and reclaim stalls.
- PSI: memory and I/O pressure.
- Trace: reclaim, migration, writeback, page faults, block/NVMe completion and scheduler wakeup.
- KUnit: test pure policy/accounting helpers where a stable test seam exists.
- kselftest: MM, DAMON, NUMA and cgroup tests in the target tree.
- Fault injection: destination allocation failure, writeback error, memory pressure and node-offline transitions where supported.
- KASAN/KCSAN/lockdep: lifetime, data races and lock ordering.
- Stress: concurrent policy reconfiguration, memory hotplug, cgroup pressure, pinned DMA buffers and KVM secondary-MMU mappings.

Acceptance criteria must include throughput and p50/p95/p99/max latency, refaults, reclaimed/demoted/promoted bytes, migration failures, PSI stalls, I/O queue latency, energy and audio XRUN count. Record topology, firmware, kernel config, workload, sampling interval, quotas and repeated-run variance.

## 11. Exercises

### Beginner
1. Explain why DAMON monitoring and DAMOS actions are separate.
2. Distinguish reclaim, demotion and promotion.
3. Inspect node distance and memory pressure counters on a NUMA system.

### Intermediate
1. Design a DAMOS cold-region scheme with conservative quotas and watermarks; explain why the exact values must be measured.
2. Explain why DAMOS tried bytes may differ from applied bytes.
3. Compare proactive reclaim with MGLRU under a workload that repeatedly refaults its working set.

### Advanced / Staff
1. Audit a DAMOS migration/reclaim action while a PCIe device holds DMA pins. Draw all references and translation owners.
2. Design tier policy for a CXL+DRAM server while protecting latency-critical audio/DSP shared memory.
3. Diagnose a system where proactive reclaim reduces direct-reclaim stalls but increases NVMe p99 and application refaults.
4. Review a memory-tier promotion patch for node hotplug, shared folios, migration eligibility, writeback, secondary-MMU invalidation and rollback.
5. Propose an experiment that can disprove the claim that DAMON improves whole-system energy efficiency.

## 12. Source archaeology and evidence discipline

- **Documented fact:** DAMON_RECLAIM is described as proactive/lightweight reclaim for selected use cases, not a replacement for normal reclaim.
- **Observed behavior:** DAMOS tracks tried and applied work separately and has quota/watermark/filter controls.
- **Engineering interpretation:** proactive reclaim trades some background work now for potentially fewer foreground stalls later; the result depends on refault and I/O costs.
- **Hypothesis to test:** a tier-aware DAMOS policy can improve tail latency on a given CXL/DRAM topology. This is not guaranteed by the API or docs.

For history, inspect the git log and blame for the DAMON design, reclaim module and memory-tier code in the pinned source tree, then follow linked lore review threads. Do not infer proprietary platform history from generic kernel code.

## References

- [DAMON design, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/damon/design.rst)
- [DAMON usage, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/usage.rst)
- [DAMON reclaim, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/reclaim.rst)
- [DAMON core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/core.c)
- [DAMON sysfs, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/sysfs.c)
- [DAMON reclaim implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/reclaim.c)
- [Memory tiering, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memory-tiers.c)
- [VM reclaim, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [Linux memory management documentation](https://www.kernel.org/doc/html/v7.4-rc6/mm/index.html)

**Validation record:** Commands and expected output are instructional, not executed. No kernel build, KUnit, kselftest, DAMON policy activation, memory-tier migration, CXL, NVMe, DMA, DSP, audio or physical hardware test is claimed.
