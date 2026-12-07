# Lesson 43 — Linux Memory Reclaim, Compaction and MGLRU

**Stage:** Advanced VM engineering  
**Source baseline:** Linux **v7.4-rc6** (tagged 2026-12-06); check compatibility before applying to another branch.  
**Checkpoint:** 2026-12-07 11:15 IST  
**Estimated study time:** 60–75 minutes  
**Prerequisites:** Lessons 11–13, 20, 41 and 42.

## Learning objectives

By the end, you should be able to:

1. Explain why reclaim, compaction, writeback, swap and OOM are separate mechanisms.
2. Read workingset/refault signals without treating a single counter as proof of a leak.
3. Explain the conceptual difference between classic active/inactive LRU and Multi-Gen LRU (MGLRU).
4. Correlate memory pressure with memcg limits, PSI stalls, reclaim cost and application tail latency.
5. Design tests that distinguish reclaim inefficiency, pinned/unmovable memory, writeback stalls and allocation constraints.
6. Explain the consequences of driver-owned pages, long-term pins and DMA buffers during reclaim and compaction.

## 1. Why this machinery exists

Linux cannot promise that every allocation can reclaim arbitrary memory immediately. Reclaim chooses memory that can be made available; compaction relocates movable pages to assemble physically contiguous free blocks; writeback persists dirty file-backed pages; swap provides backing for eligible anonymous memory; OOM handling is a last-resort response when progress cannot be made within the applicable constraints.

The historical active/inactive LRU approximates recency using lists and referenced/active state. MGLRU was developed to improve reclaim decisions using generations and refault feedback, particularly where simple list movement and scanning costs do not represent access patterns well. Treat the algorithm as a policy and feedback system, not a promise that the coldest-looking page is always the safest victim.

**Documented facts:** Linux documentation describes MGLRU as a generational LRU implementation and exposes controls/statistics when configured.  
**Observed implementation:** v7.4-rc6 has MGLRU code under `mm/vmscan.c` and related headers; configuration and runtime controls depend on architecture/configuration.  
**Engineering interpretation:** a workload's refault cost, I/O latency and memory locality matter as much as a snapshot of free pages.

## 2. Memory-pressure data flow

```text
allocation request (order, GFP, nodemask, memcg)
          |
          v
fast path: PCP / buddy allocation
          |
          +---- success ------------------------------> caller
          |
          v
slow path: watermark / reclaim decision
          |
          +--> memcg reclaim (if constrained)
          |       |
          |       +--> age / scan generations (MGLRU when enabled)
          |       +--> reclaim eligible clean pages
          |       +--> dirty pages -> writeback / wait / retry
          |       +--> anonymous pages -> swap when permitted
          |
          +--> compaction (when contiguous extent is needed)
          |
          +--> retry / throttling / direct reclaim
          |
          +--> allocation failure / OOM policy
```

The exact order and retry behavior depend on GFP flags, allocation order, watermarks, zone, nodemask, reclaim mode, memcg state and kernel configuration. Do not assume every allocation runs all stages.

### Reclaim versus compaction

| Mechanism | Goal | Typical cost | Does not guarantee |
|---|---|---|---|
| Reclaim | Make pages free | Scanning, writeback, swap, refault risk | A large contiguous extent |
| Compaction | Move movable pages to create contiguous free blocks | Migration, page isolation, CPU/cache traffic | More total free memory |
| Writeback | Persist dirty file-backed data | Storage latency and congestion | Immediate allocation success |
| Swap | Evict eligible anonymous pages to backing store | I/O and later swap-in faults | Low latency |
| OOM | Terminate tasks when recovery fails | Disruptive victim selection and teardown | Correct application-level recovery |

## 3. MGLRU mental model

MGLRU groups pages into generations that approximate recency. Access observations age pages into newer generations; reclaim selects old generations while considering type, tier and refault feedback. The implementation is more nuanced than a single global age queue: memory cgroups, NUMA nodes, anon/file types and access tiers affect decisions.

Classic LRU intuition: move a page between active/inactive lists and scan inactive candidates.  
MGLRU intuition: maintain generations, observe access/refault behavior and choose reclaim candidates with more history.

Do not assume MGLRU is always faster. Results depend on workload, memory size, access pattern, storage, page type, memcg topology and kernel configuration. Compare on the same kernel/config and control the workload.

Pinned source:
- [MGLRU design documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/multigen_lru.rst)
- [VM reclaim implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [MGLRU header, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mm_inline.h)

## 4. Interfaces and call-path landmarks

Use these as source-navigation anchors; exact inline helpers and call ordering can change between releases.

- Allocation entry: `__alloc_pages()` / `__alloc_pages_slowpath()` in `mm/page_alloc.c`.
- Reclaim entry: `try_to_free_pages()`, `do_try_to_free_pages()` and `shrink_node()` in `mm/vmscan.c`.
- Memcg-aware reclaim: `shrink_node_memcgs()` and memcg reclaim helpers in `mm/vmscan.c`.
- LRU aging and generation selection: MGLRU helpers in `mm/vmscan.c` and `include/linux/mm_inline.h`.
- Compaction: `try_to_compact_pages()` and `compact_zone()` in `mm/compaction.c`.
- PSI accounting: `psi_memstall_enter()` / `psi_memstall_leave()` and PSI core in `kernel/sched/psi.c`.
- OOM path: `out_of_memory()` and victim selection in `mm/oom_kill.c`.

A typical high-order allocation may first fail its fast path, then enter slow-path reclaim/compaction according to flags and policy. A driver must not paper over this by changing GFP flags blindly: `GFP_ATOMIC` is not a generic “make allocation succeed” option and can consume scarce reserves.

## 5. Memcg, PSI and application symptoms

Memory cgroups impose a second boundary beyond host-wide availability. A host can show substantial `MemAvailable` while a container hits `memory.max`, accumulates `memory.events` high/max/oom counters, or experiences reclaim stalls. `memory.high` can throttle workloads before the hard limit. PSI reports time lost to resource contention; it is not a direct measure of bytes reclaimed.

Read together:
- `memory.current`, `memory.high`, `memory.max`, `memory.events`, `memory.stat`
- `/proc/pressure/memory`
- `/proc/vmstat` reclaim/refault/scan counters
- `/proc/meminfo`, `/proc/buddyinfo`, `/proc/pagetypeinfo`

Counter names and availability vary by kernel/config. Compare deltas over a controlled interval, not isolated totals.

## 6. Driver and SoC integration

### Audio/DSP example

A cyclic DMA ring and DSP shared-memory pool may be long-lived and pinned. Reclaim cannot simply evict a device-owned buffer while hardware may access it. Over-pinning can reduce reclaimable memory and worsen compaction. Prefer bounded pools sized from measured period/queue requirements; release mappings and pins only after DMA and firmware are proven quiescent.

### PCIe accelerator example

A device using SVA/ATS has translation invalidation requirements in addition to ordinary DMA ownership. Memory pressure can trigger migration or unmap paths. Driver/device invalidation, outstanding transaction drain and page lifetime must agree. A successful CPU-side unmap alone is not proof that the endpoint has stopped using a cached translation.

### Interconnect and bandwidth

Compaction and migration move cache lines and pages across memory controllers/NoC paths. A throughput-oriented memory placement policy can compete with latency-sensitive DMA. Measure per-node bandwidth and IRQ/period latency; do not infer locality from CPU affinity alone.

## 7. Failure-first engineering scenarios

1. **PSI rises while MemAvailable remains high.** Investigate memcg limits, direct reclaim, writeback, pinned pages and allocation constraints; global free memory does not disprove local pressure.
2. **High-order allocation fails but order-0 succeeds.** Inspect fragmentation, migratetypes, CMA, unmovable pages and compaction success/failure counters.
3. **Audio XRUNs during memory pressure.** Correlate period deadlines with PSI, direct reclaim, writeback and compaction tracepoints. Determine whether allocation occurs on a latency-critical path.
4. **Memory use grows after repeated device resets.** Compare page pins, DMA mappings, memcg charge, page_owner and driver pool references; a DMA mapping leak may not look like a slab-object leak.
5. **Firmware continues DMA after the host frees a pool.** Treat as a device-lifetime violation: stop/acknowledge firmware, drain DMA, synchronize IRQ/work and invalidate IOMMU mappings before reuse. Reclaim policy cannot make this safe.

## 8. Alternative designs and trade-offs

- **Preallocated coherent pool vs on-demand streaming mappings:** a bounded pool reduces allocation/mapping jitter and supports deterministic audio/firmware rings, but consumes memory continuously and may fragment or constrain placement. On-demand mappings reduce idle footprint but add map/unmap, cache-sync and failure latency.
- **Base pages vs huge pages:** huge pages improve TLB reach and can help large sequential workloads; base pages improve fine-grained reclaim/migration and avoid compaction costs. Use measurements, not ideology.
- **Global host tuning vs per-memcg policy:** global knobs are simple but can penalize unrelated workloads. Memcg isolation offers control but adds hierarchy and accounting complexity.
- **MGLRU vs classic LRU:** MGLRU can use richer recency/refault feedback; classic LRU may be simpler to reason about and is a useful baseline. Validate actual workload behavior and kernel configuration.

An apparently simpler policy can be rejected because it ignores writeback, refault cost, memcg isolation, migration constraints or fairness across NUMA nodes.

## 9. Runnable lab — safe reclaim observation

From the repository root:

```bash
bash masterclass/lessons/00-foundations/lesson-43-reclaim-lab/reclaim-observer.sh 5
```

The script is read-only: it samples selected VM counters, memory PSI and meminfo twice with a bounded delay. It does not induce memory pressure or change sysctls.

Expected output shape (numeric values are host- and workload-dependent):

```text
=== snapshot: before ===
MemAvailable: ...
pgscan_kswapd ...
pgscan_direct ...
pgsteal_kswapd ...
pgsteal_direct ...
=== memory PSI ===
some avg10=... avg60=... avg300=... total=...
=== snapshot: after ===
...
=== counter deltas ===
pgscan_direct: ...
pgsteal_direct: ...
```

Interpretation:
- Direct scans rising during a controlled workload suggest allocation-triggered reclaim activity; they do not alone prove a latency problem.
- PSI `some` indicates some tasks stalled; `full` indicates all non-idle tasks stalled simultaneously in the measured scope.
- A zero delta can mean no reclaim occurred in the sample window, not that reclaim is disabled.
- Run in a controlled test environment and record kernel version, cgroup and workload.

Optional privileged diagnostics (read-only):
```bash
grep -E 'pgscan|pgsteal|workingset|compact|allocstall|pswp' /proc/vmstat
cat /proc/pressure/memory
cat /proc/buddyinfo
cat /proc/pagetypeinfo
```

For cgroup v2, inspect the workload's own directory under `/sys/fs/cgroup`; do not assume the root cgroup represents a container.

## 10. Debugging workflow

1. Record kernel release, config, NUMA topology, cgroup limits and workload phases.
2. Snapshot VM counters, PSI, memcg events and buddyinfo before/after.
3. Distinguish direct reclaim, kswapd reclaim, compaction, writeback and swap.
4. Use tracepoints available on the target kernel (discover with `trace-cmd list -e | grep -E 'vmscan|compaction|writeback|psi'`).
5. Correlate with scheduler/IRQ/audio/DMA timelines.
6. Reproduce with one controlled variable changed: MGLRU setting, THP policy, memory.high, workload locality or buffer pool size.
7. Test teardown and recovery: stop device DMA, reset firmware, unmap, release pins and verify counters return toward baseline.

Common mistakes: treating MemAvailable as a guarantee; comparing counters across different intervals; using GFP_ATOMIC to hide sleeping-context design problems; assuming compaction creates free memory; ignoring memcg; changing several knobs simultaneously; and freeing device-visible memory before proving quiescence.

## 11. Validation strategy

- KUnit: test driver pool accounting, allocation-failure unwind and state transitions with injected failures.
- kselftest: exercise cgroup memory.high/max behavior and userspace-visible recovery.
- Fault injection: allocation failures and error paths; keep tests isolated from production workloads.
- Stress: mixed anon/file cache, memory.high throttling, concurrent device reset and sustained DMA.
- Sanitizers: KASAN/KCSAN/lockdep can find CPU-side defects but do not prove device DMA correctness.
- Performance: record throughput, p50/p99/p99.9 latency, PSI, refaults, reclaim scans, compaction stalls and audio XRUN count.

## 12. Exercises

**Beginner**
1. Explain why reclaim cannot guarantee a contiguous order-8 allocation.
2. Interpret `pgscan_direct` and `pgsteal_direct` deltas.
3. Explain why a memcg can be under pressure while the host has free memory.

**Intermediate**
4. Design a controlled MGLRU-versus-classic-LRU comparison. State workload, warm-up, counters and tail-latency controls.
5. Explain when dirty file pages require writeback and why this can stall allocation.
6. Compare base-page and huge-page behavior for a streaming audio/DSP workload.

**Advanced / Staff**
7. Design a bounded DMA buffer pool that remains reliable under memcg pressure and repeated reset.
8. Investigate a high-order allocation failure with high MemAvailable; provide evidence to distinguish fragmentation from watermark/nodemask constraints.
9. Propose a KUnit + kselftest + hardware validation matrix for reclaim during runtime suspend and firmware crash recovery.

## References (pinned)

- [MGLRU design, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/multigen_lru.rst)
- [VM reclaim, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c)
- [Page allocator, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/page_alloc.c)
- [Compaction, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/compaction.c)
- [Memory cgroups, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/cgroup-v2.rst)
- [PSI documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/accounting/psi.rst)
- [DAMON documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/mm/damon)
- [Kernel development process](https://docs.kernel.org/process/2.Process.html)

## Knowledge check

1. Why are reclaim and compaction not interchangeable?
2. What evidence separates global memory pressure from memcg-local pressure?
3. Why can long-term DMA pins affect compaction and reclaim?
4. What does a rise in PSI establish—and what does it not establish?
5. Why must MGLRU comparisons control workload and configuration?

**Next:** Lesson 44 — Memory cgroups, container memory isolation, OOM behavior and memory accounting internals.
