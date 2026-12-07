# Lesson 45 — Kernel Memory Accounting, SLUB, Page Cache and Cgroup Lifecycle

**Source baseline:** Linux v7.4-rc6 (tagged source links below)  
**Level:** Intermediate → staff engineering  
**Suggested duration:** 75–90 minutes  
**Scope boundary:** This lesson studies *who owns and accounts memory over time*. It does not repeat Lesson 43 reclaim algorithms or Lesson 44 cgroup control-file semantics.

## Learning objectives

By the end, you should be able to:
1. Distinguish task membership, memory charge ownership, allocator ownership, object references and device transaction ownership.
2. Explain page-cache folio accounting, shared mappings, writeback and reclaim without double-counting overlapping counters.
3. Explain SLUB object caches, per-CPU partial state, memcg-aware slab accounting and delayed object freeing.
4. Trace a resource from allocation through charge, use, migration, uncharge and final release.
5. Diagnose apparent leaks across process exit, cgroup migration, file close, driver reset and firmware crash.
6. Design instrumentation and tests that prove lifecycle invariants rather than merely compare snapshots.

## Why this matters

A process can exit while a file-backed folio remains cached, a socket retains buffers, a kernel object remains referenced, or a device still owns an outstanding DMA transaction. The phrase “the process owns the memory” is therefore dangerously imprecise.

The kernel has several overlapping but non-identical models:
- **Membership:** which cgroup a task currently belongs to.
- **Charge attribution:** which memory cgroup is charged for a page/folio or accounted kernel object.
- **Allocator state:** which allocator/cache owns the free or allocated storage.
- **Reference lifetime:** which references prevent an object from being destroyed.
- **Device ownership:** whether hardware/firmware can still access a buffer or mapping.

A correct design names each model separately and defines the transitions between them.

## Historical and architectural motivation

The memory controller evolved from early cgroup accounting toward hierarchical cgroup-v2 controls. Kernel memory accounting expanded beyond anonymous memory to include page cache and selected kernel allocations; slab accounting became more closely associated with memory-cgroup lifetime. The design must handle shared objects and asynchronous release without assuming that the task which triggered allocation remains alive.

**Documented fact:** cgroup-v2 ABI and kernel memory-controller documentation define observable controls and accounting interfaces.  
**Observed implementation:** memcontrol, page-cache, slab and object-reference paths maintain different pieces of this lifecycle.  
**Engineering interpretation:** a single “bytes owned by PID” counter cannot accurately describe all resources retained on behalf of a workload.

## Architecture and data flow

```text
task / file / socket / driver context
          |
          +--> allocation request (GFP / API / execution context)
                    |
                    +--> allocator (page allocator / SLUB / vmalloc)
                    |
                    +--> charge/accounting decision (memcg where applicable)
                    |
                    +--> object references and sharing
                              |
             +----------------+-------------------+
             |                |                   |
          page cache        slab object        driver buffer
             |                |                   |
        mapping/I/O       callbacks/RCU       DMA mapping + device
             |                |                   |
        writeback/reclaim  final put/free      quiesce + unmap + unpin
             |                |                   |
          uncharge          uncharge/free      release storage
```

The arrows are conceptual, not a claim that every allocation follows one universal sequence. The exact charge point and accounting policy depend on allocation type and kernel configuration.

## 1. Task membership is not charge ownership

A task's current cgroup is obtained through the cgroup subsystem, but an already charged page or kernel object does not necessarily migrate merely because the task is moved. Shared page-cache folios can be referenced by multiple mappings and processes. Kernel objects can outlive their initiating task.

**Design rule:** record the allocation/charge context and the lifetime owner; do not reconstruct ownership from the current PID at free time.

Useful evidence:
- `memory.current`, `memory.stat`, `memory.events.local` and `memory.pressure` are different views, not interchangeable ledgers.
- `memory.stat` fields may overlap conceptually; do not sum all fields into a purported total.
- A global slab/page-cache view and a cgroup-local view answer different questions.

## 2. Page cache and folio lifecycle

A buffered read may find an existing page-cache folio or instantiate one. The folio can remain cached after the reading process closes its file. Dirty state, writeback, mappings, references and reclaim eligibility all affect when it can be freed.

Conceptual path:
1. Filesystem read path looks up or creates a folio in the mapping.
2. The folio is charged/accounted according to the memory-controller path.
3. The folio may be mapped into multiple address spaces or retained by I/O.
4. Dirtying/writeback changes reclaimability and latency.
5. Unmapping does not imply immediate freeing if references remain.
6. Reclaim removes eligible cache state; final reference release permits allocator reuse and corresponding accounting release.

Do not infer a leak from `memory.current` remaining high immediately after a process exits. First distinguish cache retention, dirty/writeback backlog, references, pinned pages and truly unreachable objects.

## 3. SLUB and kernel-object accounting

SLUB allocates objects from caches, with fast paths involving per-CPU state and slower paths involving partial/full slabs and page allocation. Object lifetime may be extended by references, workqueues, RCU callbacks or subsystem-specific teardown.

Important distinctions:
- An object cache's total slab pages are not the same as live object bytes.
- Per-CPU caching improves allocation latency but complicates instantaneous attribution.
- A cache may contain objects from several logical workloads depending on cache/accounting configuration.
- RCU-delayed freeing means logical release and physical reuse occur at different times.
- A driver must not free an object merely because userspace closed its file if IRQ/work/firmware callbacks can still reference it.

Inspect the target kernel's memcg slab-accounting implementation and configuration; do not assume every cache is accounted or isolated identically.

## 4. Sockets, shared memory and kernel allocations

Socket buffers, networking metadata, shared-memory mappings, filesystem metadata and driver-private allocations have subsystem-specific accounting paths. Some allocations are charged to a socket or memory cgroup; others may be global, unaccounted, or accounted under a different ownership model.

For a multi-tenant device:
- Expose explicit per-context quota and pool-occupancy counters.
- Treat memcg accounting as one signal, not the sole authorization boundary.
- Bound descriptor count, queue depth and firmware allocations independently.
- Make teardown drain references and hardware transactions before releasing storage.

## 5. Driver/firmware lifecycle: the critical separation

For a DMA-backed DSP stream, maintain at least these state machines:

| Resource | Release condition |
|---|---|
| userspace file/context | final file/context reference drops |
| kernel request object | all CPU/IRQ/work references drained |
| page pin | no CPU/device consumer requires the pin |
| DMA mapping | device access stopped and DMA API unmap/sync contract satisfied |
| IOMMU mapping | endpoint cannot issue further transactions using it |
| descriptor slot | completion/cancellation/reset ownership resolved |
| firmware handle | firmware confirms release or reset guarantees it is invalid |
| cgroup charge | corresponding accounted object/page is actually released |

A robust teardown sequence is:
1. Reject new submissions and revoke new userspace operations.
2. Mark context stopping and increment/reset a generation identifier.
3. Stop queue/firmware production using the documented hardware protocol.
4. Quiesce DMA and establish that the endpoint cannot access buffers.
5. Synchronize IRQs/NAPI and cancel or flush work without deadlocking.
6. Drain completions and stale-generation responses.
7. Remove device-visible mappings; obey DMA API and IOMMU invalidation requirements.
8. Drop page pins and references.
9. Release buffers and accounting objects only after final references drain.

**Never use cgroup removal, process exit, a timeout alone, or an IOMMU unmap call as a substitute for proving the device has stopped.**

## 6. Two implementation strategies

### A. Shared bounded device pool
- **Advantages:** low allocation jitter, fewer mapping operations, predictable fast path.
- **Costs:** explicit tenant quotas are essential; one tenant can monopolize slots; accounting attribution may not naturally follow task membership.
- **Use when:** latency-critical audio/DSP buffers have known upper bounds.

### B. Per-context allocations/pools
- **Advantages:** clearer isolation and ownership; simpler per-context teardown and quota enforcement.
- **Costs:** more metadata, fragmentation, duplicated reserve capacity and potentially higher setup latency.
- **Use when:** contexts require strong isolation or independent reset/recovery.

A hybrid is often appropriate: a bounded device-wide reserve with per-context quotas and leases. This is an engineering option, not a universal upstream prescription.

## Failure-first scenarios

1. **Process exits, memory remains:** inspect file/page-cache references, sockets, kernel objects and device contexts before calling it a leak.
2. **Cgroup moves, counters do not move as expected:** distinguish task membership from existing page/object charge ownership.
3. **SLUB usage grows after repeated reset:** compare live objects, slab pages, RCU backlog, workqueue references and per-device context counts.
4. **Firmware crash during DMA:** invalidate the old generation, establish endpoint reset/quiescence, then drain references; never recycle buffers based only on host timeout.
5. **High page-cache usage with low application RSS:** distinguish file cache from anonymous resident memory and inspect dirty/writeback state.
6. **Cgroup reaches limit but device pool still grows:** memcg is not automatically a complete accounting system for all firmware/device resources; enforce explicit quotas.
7. **Hot-unplug races final close:** object lifetime must be independent from the physical device's registered state; fail operations after removal while allowing safe final release.

## Call paths and source map (pinned to v7.4-rc6)

Use these exact source entry points while following callers/callees:
- [mm/memcontrol.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memcontrol.c) — memory-cgroup charge, uncharge and reclaim integration.
- [mm/slub.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/slub.c) — SLUB allocation/free and slab lifecycle.
- [mm/filemap.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/filemap.c) — page-cache folio lookup and insertion paths.
- [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c) — reclaim.
- [mm/page_alloc.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/page_alloc.c) — page allocator and freeing.
- [Documentation/admin-guide/cgroup-v2.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/cgroup-v2.rst) — user-visible ABI.
- [Documentation/core-api/dma-api.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst) — DMA mapping contract.

A useful source-archaeology workflow is `git log --follow -- mm/memcontrol.c`, `git blame -L <start>,<end> mm/memcontrol.c`, and reading the associated commit message and lore review. This lesson links the pinned source; it does not claim those commands were run in this environment.

## Runnable labs

### Lab A — compare process exit with page-cache retention

Run in a disposable Linux VM with cgroup v2 mounted. This lab is observational and does not change limits.

```bash
findmnt -t cgroup2
cat /proc/meminfo | grep -E '^(Cached|Dirty|Writeback|Slab|SReclaimable|SUnreclaim):'
cat /sys/fs/cgroup/memory.current
cat /sys/fs/cgroup/memory.stat
```

Create/read a test file, close it, then repeat the observations:

```bash
dd if=/dev/zero of=/tmp/memcg-pagecache-lab.bin bs=1M count=64 conv=fsync
cat /tmp/memcg-pagecache-lab.bin >/dev/null
rm -f /tmp/memcg-pagecache-lab.bin
sync
cat /proc/meminfo | grep -E '^(Cached|Dirty|Writeback|Slab|SReclaimable|SUnreclaim):'
```

**Expected interpretation:** cache/slab counters can remain elevated after the process exits or file is removed. Exact values vary with filesystem, kernel configuration, cache pressure and concurrent activity. This is not a deterministic leak test.

### Lab B — observe slab and object trends

```bash
grep -E '^(kmalloc-|dentry|inode_cache|buffer_head)' /proc/slabinfo | head
slabtop -o
cat /sys/kernel/slab/*/object_size 2>/dev/null | head
```

**Expected:** available cache names and values depend on configuration and permissions. Slab pages, active objects and object size are distinct quantities.

### Lab C — compare cgroup and global signals

```bash
cat /sys/fs/cgroup/memory.current
cat /sys/fs/cgroup/memory.stat
cat /sys/fs/cgroup/memory.events.local
cat /sys/fs/cgroup/memory.pressure
cat /proc/vmstat | grep -E 'pgscan|pgsteal|workingset'
```

Take two timestamped snapshots around one controlled workload. Do not sum overlapping `memory.stat` fields. Do not infer that a counter delta proves a specific allocation site.

## Debugging and observability plan

Correlate:
- cgroup memory.current/stat/events.local/pressure;
- /proc/meminfo, /proc/vmstat, /proc/slabinfo and slabtop;
- page-owner and kmem tracepoints where enabled;
- workqueue, RCU and refcount diagnostics;
- driver pool occupancy, outstanding descriptors and reset generation;
- IOMMU fault reports and hardware completion/error status;
- audio period deadlines/XRUNs or network queue drops.

**Observability gaps:** counters are often aggregate, sampled and asynchronous. A missing completion event does not prove hardware did not write memory. A stable counter does not prove an object is safe to free.

## Concurrency, lifetime and error handling checklist

- Protect context state transitions with a documented lock/atomic protocol.
- Do not hold a spinlock while waiting for firmware, DMA or workqueue completion.
- Avoid cancel_work_sync() while holding a lock required by the worker.
- Keep object references valid across IRQ/work callbacks; use generation IDs to reject stale completions, not as a replacement for references.
- Make allocation failure unwind exactly reverse acquisition order.
- Make close/remove/reset idempotent or explicitly serialize them.
- Keep CPU memory barriers, DMA synchronization and device protocol ordering conceptually separate.
- Test memory-pressure failure in sleepable and atomic contexts independently.

## Validation strategy

- **KUnit:** test charge/accounting helpers and driver state transitions where internal interfaces permit.
- **kselftest:** validate observable cgroup ABI, permissions, migration and process/file lifecycle.
- **Fault injection:** fail allocation at every acquisition point; test partial probe and reset unwind.
- **KASAN/KFENCE:** CPU-side use-after-free/out-of-bounds.
- **KCSAN/lockdep:** data races and lock ordering.
- **kmemleak/page_owner:** investigate retained CPU allocations and allocation provenance.
- **Stress:** repeated open/close, cgroup migration, memory.high/max pressure, reset, suspend/resume and hot-unplug.
- **Hardware validation:** use IOMMU fault telemetry and endpoint-specific quiescence evidence; sanitizers cannot prove no late DMA.

## Exercises

**Beginner**
1. Explain why process exit does not imply page-cache release.
2. Distinguish slab pages from active slab objects.
3. Explain why memory.stat fields must not be blindly summed.

**Intermediate**
4. Trace a buffered file read to page-cache insertion and eventual reclaim.
5. Design counters for a per-context DMA pool.
6. Explain why cgroup migration does not automatically transfer every existing charge.

**Advanced**
7. Build a reset/close/hot-unplug race matrix for a PCIe DSP driver.
8. Propose a method to distinguish RCU-delayed freeing from a genuine reference leak.
9. Design a bounded shared pool with per-tenant fairness and failure policy.

**Staff design review**
10. A DSP crashes while userspace exits and memcg OOM runs. Specify the ownership graph, lock order, stop protocol, IOMMU sequence, reference drain, accounting behavior and tests needed before memory reuse.

## References

- Linux v7.4-rc6 source links above.
- [Cgroup v2 documentation](https://docs.kernel.org/admin-guide/cgroup-v2.html)
- [Memory management documentation](https://docs.kernel.org/mm/index.html)
- [DMA API HOWTO](https://docs.kernel.org/core-api/dma-api-howto.html)
- [SLUB documentation](https://docs.kernel.org/mm/slub.html)
- [Linux kernel memory model](https://docs.kernel.org/dev-tools/lkmm/index.html)

## Validation statement

The lesson is a source-guided engineering tutorial. No kernel build, cgroup pressure run, slab leak reproduction, KUnit/kselftest, fault injection, DMA test or hardware validation is claimed. Run the labs on a disposable VM and record the exact kernel version/configuration and outputs.
