
# Lesson 41 — Advanced Kernel Memory Debugging and VM Reliability

**Source baseline:** Linux v7.4-rc5 · **Level:** Advanced · **Duration:** 60 minutes  
**Status:** Detailed curriculum lesson and reproducible lab guide. No kernel or hardware test is claimed.

## Learning objectives

1. Trace physical memory from memblock to buddy allocator, PCP lists, SLUB, reclaim and release.
2. Choose kmalloc, kmem_cache, alloc_pages, vmalloc, kvmalloc and DMA APIs by their guarantees.
3. Distinguish allocation failure, external/internal fragmentation, reclaim stalls, memcg pressure and leaks.
4. Use meminfo, buddyinfo, pagetypeinfo, vmstat, PSI, slabinfo, vmallocinfo, page_owner and kmem tracepoints.
5. Separate CPU object lifetime from device DMA lifetime and IOMMU translation.
6. Design failure tests for probe unwind, reset, hot-unplug, pressure and compaction.

## 60-minute agenda

| Time | Topic |
|---|---|
| 0–7 min | Memory model, boot and terminology |
| 7–17 min | Buddy allocator, zones, PCP, migratetypes and compaction |
| 17–27 min | SLUB, kmalloc, vmalloc, kvmalloc and GFP |
| 27–37 min | Reclaim, memcg, MGLRU, PSI and OOM |
| 37–47 min | page_owner, tracing, DMA/IOMMU and driver failure analysis |
| 47–55 min | Practical lab and fault-injection design |
| 55–60 min | Exercises and knowledge check |

## 1. Why Linux has multiple allocators

Linux does not have one universal allocator. Different clients need different guarantees:

- memblock: early boot allocation before the normal page allocator exists.
- Buddy allocator: page-granular physical frames, zones, NUMA nodes and migratetypes.
- Per-CPU page lists (PCP): fast local caching of order-0 pages to reduce zone-lock contention.
- SLUB: small typed objects packed into slabs.
- vmalloc: virtually contiguous mappings backed by potentially non-contiguous physical pages.
- DMA API: device-visible addresses plus architecture/platform-specific mapping and synchronization.

Historical rationale: the page allocator evolved into a zoned allocator for hardware addressability constraints; PCP lists reduced shared zone-lock contention; slab allocators avoid page-granular waste for frequent small objects. These are documented design motivations, not proprietary vendor history.

Pinned references:
- [Memory allocation API, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/memory-allocation.rst)
- [Physical memory, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/mm/physical_memory.rst)
- [Boot-time memory management](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/boot-time-mm.rst)
- [Page allocator implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/page_alloc.c)
- [SLUB implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/slub.c)

## 2. Boot to runtime: where pages come from

    Firmware memory map
          |
          v
    arch setup / memblock
          | reserve kernel, initrd, firmware tables, crashkernel, CMA
          v
    mem_init / free boot memory
          |
          v
    Buddy allocator: zones + orders + migratetypes
          |
          +---- PCP lists (order-0 fast path)
          |
          +---- higher-order allocations
          |
          v
    SLUB slabs / page cache / anonymous memory / page tables / drivers
          |
          +---- reclaim, compaction, migration, swap, OOM

Memblock manages memory before normal page allocation is ready. Reservations matter: a physical range may exist but must not be handed to the buddy allocator because it contains the kernel image, initrd, firmware data, crash kernel or reserved device memory.

The buddy allocator stores free blocks in power-of-two orders. With 4 KiB pages, order 0 is 4 KiB, order 1 is 8 KiB and order 4 is 64 KiB. A request for order N needs an eligible aligned block of 2^N pages. A large amount of free memory does not imply a sufficiently large contiguous block exists.

Zones represent addressability/placement constraints (architecture-dependent examples include DMA, DMA32, Normal, HighMem and Movable). NUMA adds node locality. Migratetypes help preserve pageblock mobility. Do not assume every architecture has the same zones or limits.

PCP lists cache order-0 pages per CPU. A buddy-list snapshot alone is not the entire allocator state. PCP refill/drain activity can become visible under CPU imbalance or pressure.

## 3. Allocation API selection: guarantees before syntax

| API | Main guarantee | Important limitation |
|---|---|---|
| kmalloc/kzalloc | Kernel virtual address; physically contiguous backing | Large requests constrained by maximum order/contiguous availability |
| kmalloc_array/kcalloc | Overflow-safe array sizing | Still subject to kmalloc size/contiguity limits |
| kmem_cache_alloc | Reusable typed objects | Cache and object lifetime rules matter |
| alloc_pages | Explicit page order and page references | Caller manages page lifetime and mapping |
| vmalloc | Virtually contiguous range | Physical pages may be discontiguous; page-table/TLB overhead |
| kvmalloc | Try kmalloc then vmalloc fallback | Never assume physical contiguity |
| dma_alloc_coherent | CPU/device coherent DMA buffer and DMA handle | Coherency does not imply ordering or safe teardown |
| dma_map_* | Map existing memory for device DMA | Direction, lifetime, sync and unmap must match |

A driver must not pass a kvmalloc/vmalloc pointer to hardware as if it were physically contiguous. Do not convert CPU virtual addresses to bus addresses with virt_to_phys() for general DMA. Use the DMA API.

### GFP flags are execution-context contracts

- GFP_KERNEL may sleep and enter reclaim; only use where sleeping is allowed.
- GFP_NOWAIT avoids direct reclaim and may fail quickly.
- GFP_ATOMIC can access emergency reserves in constrained contexts; it is not a general substitute for preallocation.
- GFP_NOIO/GFP_NOFS constrain reclaim recursion for I/O/filesystem-sensitive paths; use narrowly and document why.
- Zeroing and retry modifiers alter semantics; they do not create memory.

Ask: what can this call path safely do, and how does the caller recover if allocation fails?

## 4. Buddy allocator and fragmentation

External fragmentation: free memory exists, but not as a block large enough for the requested order. Internal fragmentation: the allocator backs a request with a larger allocation unit than the client uses.

Compaction migrates movable pages to create contiguous free ranges. Reclaim frees reclaimable cache/slab pages. They solve different problems:

- Reclaim reduces occupied memory.
- Compaction changes placement to form larger free ranges.
- Neither can freely move pinned, unmovable or device-owned pages.
- Long-lived pinned DMA buffers can reduce mobility and contribute to fragmentation pressure.

Use /proc/buddyinfo for free blocks by zone/order and /proc/pagetypeinfo for migratetype detail. These are snapshots, not proof of why allocation failed. Order, GFP mask, cpuset/mempolicy, watermark, zone, CMA and concurrency all matter.

**Worked calculation:** a 1 MiB physically contiguous request on a 4 KiB page system needs 256 contiguous pages, order 8. A machine can report GiBs free and still fail if no eligible order-8 block exists. Actual maximum order and allocation constraints are architecture/configuration dependent.

## 5. SLUB and object lifetime

SLUB amortizes page allocation by storing many objects in a slab. Frequent small allocations can hit CPU-local fast paths. Under pressure or cache destruction, synchronization across CPU/node structures matters.

Use a dedicated kmem_cache when object size/lifetime patterns justify it, not merely because it sounds faster. Consider object size/alignment, per-CPU behavior, constructor cost, cache merging/debugging, memcg charging, RCU-delayed freeing, CPU hotplug and cache teardown.

A use-after-free can occur while the slab page remains allocated: another object can reuse the freed slot. KASAN can find CPU-side invalid access, but a DMA engine accessing a freed/reused object needs separate device-lifetime reasoning.

## 6. Reclaim, memory cgroups and OOM

Memory pressure is not synonymous with RAM being full. Linux can reclaim clean file cache, write back dirty pages, shrink reclaimable slab, swap anonymous pages, compact memory, throttle allocation or invoke OOM handling.

Evidence:
- /proc/meminfo: broad global accounting.
- /proc/vmstat: cumulative VM events; compare before/after deltas.
- memory.current, memory.stat, memory.events: cgroup view.
- PSI memory: time tasks stall on memory resource pressure.
- /proc/pressure/memory: system-wide memory stall information.
- slabinfo: cache object/slab accounting.
- vmallocinfo: vmalloc area details when enabled.

MGLRU changes reclaim selection behavior; it does not remove the need to understand refaults, working sets, writeback, memcg boundaries and pinned memory. Compare workload and kernel configuration before attributing a regression to one reclaim algorithm.

OOM is a policy outcome after reclaim/allocating constraints, not a generic explanation for every allocation failure. Check order, GFP flags, memcg limit, cpuset, NUMA policy, watermark and logs.

## 7. Memory debugging toolkit

### Snapshot first

    uname -a
    grep -E 'MemAvailable|Slab|SReclaimable|SUnreclaim|PageTables|KernelStack|CmaTotal|CmaFree' /proc/meminfo
    cat /proc/buddyinfo
    cat /proc/pagetypeinfo
    cat /proc/vmstat
    cat /proc/pressure/memory
    cat /proc/slabinfo | head -40
    sudo cat /proc/vmallocinfo | head -80

Capture snapshots at idle, before workload, during pressure and after teardown. Use deltas and repeatable workloads; one snapshot cannot establish a leak.

### page_owner

Enable CONFIG_PAGE_OWNER and boot with page_owner=on (requires reboot). Then:

    sudo mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
    sudo cat /sys/kernel/debug/page_owner > page_owner.txt
    cd linux/tools/mm
    make page_owner_sort
    ./page_owner_sort page_owner.txt page_owner.sorted

Page owner stores allocation stack/order metadata for pages and helps identify retained page allocations. It is not a complete object-level leak detector. Early allocations may have reduced attribution, and instrumentation costs memory/time. Use it for targeted investigation, not as a free always-on production feature.

### Trace allocation activity

Inspect available events first:

    sudo grep -E 'kmem:|mm_page_' /sys/kernel/tracing/available_events

Common events include kmalloc, kmem_cache_alloc/free, mm_page_alloc/free and per-CPU refill/drain events; availability depends on kernel/config. See [events-kmem.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/events-kmem.rst). Use filters and short capture windows; high-rate allocation tracing can perturb the workload.

### Debug configurations

- CONFIG_PAGE_OWNER: page allocation provenance.
- CONFIG_PAGE_POISONING and page allocator debug options: detect some use-after-free/overwrite patterns.
- CONFIG_SLUB_DEBUG: red zones, poisoning, consistency checks and tracking (option dependent).
- CONFIG_KASAN: CPU-side out-of-bounds/UAF.
- CONFIG_KFENCE: sampled memory safety detection.
- CONFIG_KMEMLEAK: possible unreachable kernel allocation reporting.
- CONFIG_DEBUG_PAGEALLOC: aggressive page access checking with significant cost.
- CONFIG_PAGE_TABLE_CHECK: selected page-table invariants.
- CONFIG_DEBUG_VM: extra VM assertions.

Do not enable every debug option and assume timing is representative. Keep debug and performance kernel profiles separate.

## 8. DMA and device memory: the crucial boundary

CPU virtual pointer, physical address and DMA address are different namespaces. An IOMMU may translate device IOVA to physical memory; bus topology and DMA mask constrain what a device can address.

Conceptual streaming mapping lifecycle:

1. Allocate or obtain buffer.
2. Map with dma_map_* using the correct device, direction and size.
3. Check dma_mapping_error().
4. Give DMA address to hardware only after descriptor publication/order requirements are met.
5. For streaming mappings, synchronize for CPU/device when ownership changes and the API/platform requires it.
6. Stop device access and establish completion/quiescence.
7. Unmap and release backing memory only after no device transaction can still access it.

Coherent DMA memory removes explicit cache-maintenance needs for that allocation contract, but still requires correct barriers, descriptor ownership, completion protocol and device shutdown. Coherency is not ordering.

### Failure scenario: late completion after reset

A completion from queue generation G arrives after reset and queue reinitialization at G+1. If software reuses descriptor IDs without an epoch or drains/synchronizes old completions, stale completion may be mistaken for a new request. The protocol-specific recovery must stop/mask, synchronize IRQ/NAPI/work, prove device DMA quiescence, drain/reset queues, advance generation and only then reuse descriptors/buffers. A trace log cannot prove the endpoint stopped DMA.

### Audio/SoC example

A multi-channel audio capture engine may allocate period buffers, descriptors and DSP shared memory. Increasing ring depth can reduce underruns but increases memory footprint and latency. Long-lived pinned buffers can affect compaction/reclaim. Firmware reset must coordinate mailbox state, DMA stop, cache/ownership rules and ALSA teardown. Do not “fix” underruns by blindly increasing buffers until clock, IRQ latency, descriptor starvation, firmware delay and memory pressure are investigated.

## 9. Failure-first design review

| Symptom | Plausible causes | Evidence |
|---|---|---|
| High free memory but order-N fails | Fragmentation, zone/migratetype, watermarks | buddyinfo, pagetypeinfo, allocation trace/GFP context |
| Slab grows continuously | Object leak, cache retention, workload growth, RCU backlog | slabinfo deltas, kmem events, page owner where relevant |
| vmalloc usage grows | Missing vfree, mapping lifetime, module/user mapping retention | vmallocinfo snapshots and call paths |
| OOM only inside container | memcg limit, reclaim protection, cgroup workload | memory.events/stat/current, PSI and kernel log |
| DMA corruption with KASAN clean | DMA length/direction, stale mapping, IOMMU, device overrun | IOMMU faults, descriptor dump, DMA API debug, reset sequence |
| Latency spikes under pressure | Direct reclaim, compaction, writeback, lock contention | PSI, vmstat deltas, tracepoints and allocation context |
| Large allocation fails after uptime | Pinned/unmovable pages, fragmentation, CMA constraints | buddyinfo, pagetypeinfo, page owner, CMA accounting |

### Five non-obvious engineering challenges

1. **Instrumentation changes allocator behavior:** page owner and high-rate kmem events alter memory footprint and timing. Compare instrumented and baseline runs.
2. **Per-CPU caches hide global imbalance:** PCP improves throughput but makes one buddy snapshot incomplete. Refill/drain counters and CPU placement matter.
3. **Pinned pages are system-wide actors:** long-lived DMA pins constrain migration/compaction and can affect unrelated high-order allocations.
4. **Memcg and global views differ:** a system can have available memory while one cgroup cannot allocate within its limit.
5. **Device DMA outlives CPU ownership:** cancelling work is unsafe if hardware can still issue reads/writes to the buffer.

## 10. Practical lab — no special hardware required

### Lab A: Observe memory pressure safely

    mkdir -p ~/kernel-mm-lab
    cd ~/kernel-mm-lab
    cat /proc/meminfo > before.meminfo
    cat /proc/vmstat > before.vmstat
    cat /proc/buddyinfo > before.buddy
    cat /proc/pressure/memory > before.psi

Create memtouch.py:

    size = 64 * 1024 * 1024
    buf = bytearray(size)
    for i in range(0, size, 4096):
        buf[i] = 1
    print(f"touched {size} bytes in {size // 4096} pages")

Run:

    python3 memtouch.py
    cat /proc/meminfo > after.meminfo
    cat /proc/vmstat > after.vmstat
    cat /proc/buddyinfo > after.buddy
    cat /proc/pressure/memory > after.psi
    diff -u before.psi after.psi || true

Expected program output: touched 67108864 bytes in 16384 pages. Global counters may move due to unrelated activity; do not expect exact free-memory deltas. Do not run near OOM or on production systems.

### Lab B: Inspect allocator events

    sudo trace-cmd list -e | grep -E 'kmem|mm_page'

If trace-cmd and events exist, record a short bounded workload with selected events. Inspect fields before filters. Stop tracing and restore tracing state after capture. Never leave broad allocation tracing enabled indefinitely on production.

### Lab C: Page owner investigation plan

On a disposable machine with CONFIG_PAGE_OWNER:
1. Add page_owner=on to boot command line and reboot.
2. Record baseline page-owner stacks.
3. Run one known allocation-heavy workload.
4. Stop workload, allow expected cleanup, capture again.
5. Compare retained allocation stacks/page counts.
6. Repeat with suspected driver loaded/unloaded.
7. Corroborate with object-level accounting and teardown tests; page owner alone does not prove a leak.

## 11. Concurrency, lifetime and error handling checklist

- Is allocation allowed to sleep in this context?
- Can reclaim recurse into the same filesystem or I/O path? Should GFP_NOFS/GFP_NOIO be used?
- Is allocation NUMA/node constrained?
- Is the buffer physically contiguous, virtually contiguous or device-addressable?
- Who owns each page reference and mapping?
- Are page pins long-lived? Can migration/compaction proceed?
- Are RCU callbacks, workqueues, IRQ handlers or NAPI still using the object?
- Is device DMA stopped and completion drained before unmap/free?
- Does failure unwind release resources in reverse order?
- Does reset create a new queue generation and reject stale completions?

## 12. Exercises

**Beginner:** Explain why 2 GiB free does not guarantee a 1 MiB physically contiguous allocation. Calculate its order with 4 KiB pages.

**Intermediate:** A driver allocates a 128 KiB descriptor array. Compare kmalloc, kvmalloc and vmalloc. Which can directly serve a hardware DMA descriptor ring, and what mapping rules apply?

**Advanced:** A device works for hours, then after repeated FLR/reset cycles corrupts a buffer. Build a hypothesis matrix for DMA mask, mapping direction, descriptor reuse, stale completion, IOMMU invalidation, cache sync and IRQ/work teardown. Specify evidence and regression test for each.

**Staff-level:** Design a memory budget for eight 48 kHz, 32-bit capture channels with four periods per stream. Calculate raw buffer bytes for 10 ms periods, then discuss descriptor overhead, alignment, DMA allocation, latency, CMA pressure and memcg interactions. State assumptions and do not confuse CPU-visible bytes with bus bandwidth.

## 13. Knowledge check — answer checkpoints

1. Why can order-0 succeed while order-8 fails? A sufficiently large eligible contiguous block may be unavailable due to fragmentation, zone, migratetype or watermark constraints.
2. Does kvmalloc guarantee physical contiguity? No; it may fall back to vmalloc.
3. Does dma_alloc_coherent mean no barriers are needed? No; coherency and ordering are distinct.
4. Does page_owner identify every kmalloc object leak? No; it tracks page allocation provenance, not every object lifetime.
5. Does compaction equal reclaim? No; compaction migrates movable pages; reclaim frees reclaimable pages.
6. Can a container hit OOM while host MemAvailable is high? Yes; memcg limits/constraints can bind first.
7. Can KASAN prove a device did not write beyond a DMA buffer? No.
8. Why can PCP complicate allocator snapshots? Free pages may be cached per CPU rather than visible in buddy lists at that instant.
9. What must precede freeing a DMA buffer on reset? Device quiescence, completion/IRQ/work synchronization and correct mapping teardown.
10. What proves a leak? Repeatable retained growth tied to a call path after expected cleanup, corroborated by appropriate accounting/lifetime evidence—not one snapshot.

## 14. Source archaeology and exact references

Pinned implementation baseline:
- [mm/page_alloc.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/page_alloc.c)
- [mm/slub.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/slub.c)
- [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/vmscan.c)
- [mm/compaction.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/compaction.c)
- [mm/vmalloc.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/vmalloc.c)
- [GFP definitions](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/gfp_types.h)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst)
- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api.rst)
- [Page owner documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/mm/page_owner.rst)
- [Kmem trace events](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/events-kmem.rst)
- [Memory cgroups](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/admin-guide/cgroup-v2.rst)

Observed source facts must be tied to the pinned tag. Whether a workload should prefer a cache or pool is an engineering decision that must be measured. No proprietary hardware behavior is inferred.

## Takeaways

- Free memory is not the same as eligible contiguous memory.
- GFP flags express reclaim and execution-context constraints.
- Slab, page allocator, vmalloc and DMA APIs solve different problems.
- Reclaim, compaction, memcg pressure and OOM are distinct.
- CPU sanitizers cannot validate device DMA correctness.
- page_owner and tracepoints provide evidence, but instrumentation has cost.
- Driver memory lifetime ends only after every CPU and device user is quiescent.

**Next:** Lesson 42 — Advanced Memory Management: page tables, TLB shootdowns, huge pages, NUMA, migration, HMM and device memory.
