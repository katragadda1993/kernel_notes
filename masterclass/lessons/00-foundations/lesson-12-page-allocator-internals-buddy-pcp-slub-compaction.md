# Lesson 12 — Page Allocator Internals, Buddy Allocation, Per-CPU Page Lists, SLUB and Compaction

**Source baseline:** Linux v7.4-rc4  
**Duration:** 60 minutes  
**Learning paths:** Linux foundations; driver engineering; SoC integration; debugging/performance

## Objectives

- Distinguish the page allocator, SLUB object allocator, vmalloc family and DMA API.
- Calculate allocation order and trace the page allocator fast/slow paths.
- Explain buddy split/coalesce, PCP lists, migration types and fragmentation.
- Describe the current v7.4-rc4 SLUB sheaf-and-barn design.
- Explain reclaim versus compaction and debug high-order allocation failures.
- Choose safe allocation strategies for audio, DSP, PCIe and firmware DMA paths.

## Session plan

| Time | Topic |
|---|---|
| 00–05 | Lesson 11 recap; allocation layers |
| 05–15 | NUMA nodes, zones, pageblocks and migration types |
| 15–28 | Buddy orders, splitting/coalescing and call path |
| 28–40 | PCP lists and current SLUB sheaves/barn |
| 40–50 | Compaction, fragmentation and DMA constraints |
| 50–56 | Observability and debugging |
| 56–60 | Knowledge check and homework |

## 1. Allocation layers

- **Page allocator:** physical page frames in power-of-two contiguous blocks. APIs include alloc_pages() and __free_pages().
- **SLUB:** small kernel objects packed into page-backed slabs. APIs include kmalloc()/kfree() and kmem_cache_alloc()/kmem_cache_free().
- **vmalloc():** virtually contiguous kernel mapping; backing pages need not form one physical run.
- **DMA API:** device-visible mapping and coherence contract. A CPU virtual address, physical address and DMA address are not interchangeable.

| Requirement | Appropriate abstraction |
|---|---|
| CPU-only structure | kmalloc() or kmem_cache |
| Repeated fixed-size objects | dedicated kmem_cache |
| Physically contiguous page block | alloc_pages(), only if required |
| Virtually contiguous kernel mapping | vmalloc()/kv* helper as appropriate |
| Device-visible coherent/streaming buffer | DMA API |
| Small coherent descriptors | dma_pool, when suitable |

A successful kmalloc() does not make an object DMA-safe.


### Design backstory: why buddy and slab are separate

The buddy algorithm is suited to page-level requests expressed as powers of two: splitting a larger block and merging a free buddy gives the allocator a structured way to manage contiguous page runs. That simplicity comes with external fragmentation and power-of-two internal waste.

The slab family addresses a different problem: kernel subsystems frequently allocate many small objects whose sizes are unrelated to page orders. Keeping same-size objects in page-backed caches reduces repeated page-allocation work and object-level waste. The current SLUB source header attributes the implementation to SGI in 2007 and records later SUSE work in 2025. The v7.4-rc4 sheaf/barn design is a further evolution focused on CPU-local batching and NUMA-local sharing, not a replacement for the buddy allocator.

Sources: [SLUB source history/header](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L1-L35), [sheaf/barn integration](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba).

## 2. Nodes, zones and migration types

A NUMA node is a locality domain. A zone is a physical-memory range with addressability/placement constraints. A pageblock is a larger unit used by migration and compaction. A zone's free_area contains buddy blocks by order and migration type.

Depending on architecture/configuration, zones include DMA, DMA32, NORMAL, HIGHMEM, MOVABLE and DEVICE. DMA/DMA32 are not a replacement for the DMA API.

Migration types include MIGRATE_UNMOVABLE, MIGRATE_RECLAIMABLE, MIGRATE_MOVABLE, MIGRATE_CMA, MIGRATE_ISOLATE and MIGRATE_HIGHATOMIC. Fallback is policy-controlled; free memory is not one undifferentiated pool.

References: [physical memory](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/physical_memory.rst), [migration fallback in page_alloc.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L1903-L1940).

## 3. Buddy allocator

An allocation order is a power-of-two number of base pages:

\[
N_{\mathrm{pages}}=2^{\mathrm{order}},\qquad
\mathrm{bytes}=\mathrm{PAGE\_SIZE}\times 2^{\mathrm{order}}
\]

For 4 KiB pages:

| Order | Pages | Size |
|---:|---:|---:|
| 0 | 1 | 4 KiB |
| 1 | 2 | 8 KiB |
| 2 | 4 | 16 KiB |
| 3 | 8 | 32 KiB |
| 4 | 16 | 64 KiB |
| 5 | 32 | 128 KiB |
| 6 | 64 | 256 KiB |
| 9 | 512 | 2 MiB |

Use PAGE_SIZE in kernel code; page size is architecture/configuration dependent.

### Split

Given a free order-5 block and an order-2 request:
1. Search the requested order.
2. Find a larger free block if needed.
3. Remove it and split into equal buddies.
4. Return one half to the next lower-order free list.
5. Repeat until the requested order is reached.

### Coalesce

When freeing a block, Linux checks whether its buddy is free at the same order and compatible for merging. Conceptually, within a zone:

\[
\mathrm{buddy\_pfn}=\mathrm{pfn}\oplus 2^{\mathrm{order}}
\]

Real code also respects zone boundaries, migration type, references and reserved pages. The XOR equation is the conceptual buddy relationship, not the full algorithm.

Sources: [free_area/zone](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/mmzone.h#L176), [split/expand](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L1716-L1755), [free-block search](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L1903-L1925).

### Fragmentation

If 32 pages are free but every other page is allocated, the free total can be 16 pages while the largest block is order 0. An order-3 request needs eight adjacent pages and can fail. This is external fragmentation. Internal fragmentation occurs when a block is larger than the caller's actual use; slab allocation reduces this for small objects.

## 4. Page allocator call path

High-level v7.4-rc4 path:

~~~text
alloc_pages(gfp, order)
  -> __alloc_pages_noprof()
     -> __alloc_frozen_pages_noprof()
        -> prepare_alloc_pages()
        -> get_page_from_freelist()       [fast path]
           -> zonelist / nodemask / cpuset / watermarks
           -> rmqueue()
              -> rmqueue_pcplist()       [if order eligible]
              -> rmqueue_buddy()         [zone buddy lists]
        -> __alloc_pages_slowpath()      [fast path failed]
           -> kswapd / retries / reserve policy
           -> direct reclaim when permitted
           -> compaction when permitted/useful
           -> retry / OOM handling as allowed
~~~

The actual path depends on GFP flags, order, NUMA policy, nodemask, cpuset, watermarks, reserves and pressure.

- [allocation entry](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L5450-L5538)
- [get_page_from_freelist()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L3811-L3865)
- [__alloc_pages_slowpath()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L4792-L5055)

### PCP lists

Per-CPU page lists cache eligible free pages near the allocating/freeing CPU to reduce zone-lock contention. Lists are indexed by order and migration type. Refill/free can be batched to/from buddy lists. CPU hotplug and draining must move cached pages safely. Not every order is PCP eligible.

Sources: [per_cpu_pages](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/mmzone.h#L820), [PCP operations](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L3335-L3409), [rmqueue selection](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c#L3422-L3451).

### GFP and slow-path policy

- GFP_KERNEL normally permits direct reclaim and may sleep.
- GFP_NOWAIT avoids direct reclaim and may fail quickly.
- GFP_ATOMIC can access certain reserves; it is not a success guarantee.
- __GFP_NORETRY limits retries; callers need a fallback.
- __GFP_NOFAIL is exceptional and must not hide an unbounded requirement.
- GFP_NOFS/GFP_NOIO scopes prevent reclaim recursion into filesystem/I/O paths whose locks may already be held.

Read the [memory allocation guide](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/memory-allocation.rst).

## 5. SLUB: current sheaf-and-barn design

SLUB obtains page-backed slabs and subdivides them into same-size objects. This reuses memory, improves locality and supports cache-specific debugging/accounting.

**Version warning:** do not assume an older SLUB diagram with one active slab freelist per CPU describes v7.4-rc4.

This source baseline has:
- Per-CPU main, spare and RCU-free sheaves.
- A sheaf is an array of object pointers cached by a CPU.
- A per-NUMA-node barn holds full/empty sheaves and can hold a partial sheaf.
- Per-node partial slab lists.
- Separate synchronization for per-CPU sheaf operations, barn and node partial lists.

The layers keep common operations CPU-local and batch cross-CPU transfers through a node-local barn. A slab is page-backed storage; a sheaf is a cache of free object pointers.

Sources:
- [SLUB design comments/locking](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L1-L180)
- [barn/sheaf/per-CPU structures](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L449-L495)
- [slab_alloc_node() fast path](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L5000-L5035)
- [___slab_alloc() slow path](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L4570-L4641)

kmem_cache_alloc() enters slab_alloc_node(), tries the per-CPU sheaf path, then ___slab_alloc(). The slow path looks for a partial slab or obtains a new slab, which ultimately needs page allocator backing. SLUB cache pressure and high-order page allocation are related but not identical metrics.

## 6. Compaction versus reclaim

| Reclaim | Compaction |
|---|---|
| Tries to free pages | Tries to create larger contiguous free ranges |
| Evicts/reclaims contents | Migrates movable pages |
| Reduces memory use | Rearranges physical placement |
| May involve I/O | May involve page migration |

Compaction isolates movable pages and free pages from different ranges, migrates contents into free destinations and leaves a larger contiguous free range. Pinned/unmovable pages, migration failures, pageblock type and zone constraints can prevent success.

Sources: [try_to_compact_pages()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/compaction.c#L2824-L2900), [compact_zone()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/compaction.c#L2562-L2635), [page migration](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/page_migration.rst).

CMA reserves pageblocks that can generally serve movable allocations and later be reclaimed into a contiguous region for a device request. CMA does not let drivers bypass the DMA API.

## 7. Driver/SoC examples

A stereo 96 kHz stream using 32-bit containers consumes 96000 × 2 × 4 = 768000 bytes/s. A 16 KiB ring represents about 21.33 ms. Ring byte size is not automatically an allocator order.

For audio/DSP:
1. Allocate/map during PCM setup, not in the period interrupt.
2. Use the DMA API and honor the returned DMA handle.
3. Preallocate descriptors and metadata before the real-time path.
4. Keep IRQ/period handling bounded.
5. Synchronize streaming mappings for direction/architecture.
6. On stop/remove, stop the device, synchronize IRQ/work, wait for DMA completion, unmap and then release pages.

For PCIe, separate CPU metadata (kmalloc/kmem_cache), device-visible descriptors (dma_pool/coherent allocation) and payloads (streaming DMA/SG). For firmware/DSP shared memory, free pages do not prove DSP reachability, coherence, address-width compliance or reservation.

## 8. Observability

| Interface | Purpose |
|---|---|
| /proc/buddyinfo | Free buddy blocks by order/node/zone |
| /proc/pagetypeinfo | Free blocks by order/migration type |
| /proc/zoneinfo | Watermarks and zone counters |
| /proc/slabinfo | Active/total objects and slab geometry |
| /sys/kernel/slab/<cache>/ | Per-cache attributes |
| /proc/vmstat | Global VM/allocation/compaction counters |
| page_owner debugfs | Allocation stacks, if configured |
| kmem/compaction tracepoints | Allocation/free and compaction evidence |

v7.4-rc4 trace definitions include kmem:mm_page_alloc, kmem:mm_page_free, kmem:kmalloc, kmem:kmem_cache_alloc, compaction:mm_compaction_begin, compaction:mm_compaction_end and compaction:mm_compaction_try_to_compact_pages. Check tracefs available_events before enabling.

Order-failure workflow: record order/GFP/node/nodemask/cpuset/context; compare buddyinfo/pagetypeinfo for eligible zones; check watermarks/reserves; inspect migration types, PCP, compaction and pinned pages; remove unnecessary contiguity requirements; consider preallocation, dma_pool, SG or DMA API helpers.

Slab-corruption workflow: identify cache via slabinfo/sysfs; check cache merging; use targeted SLUB debug on a disposable system; correlate alloc/free traces and page-owner evidence; audit double-free/UAF/freelist overwrite/cross-CPU frees and kmem_cache_destroy() ordering.

Page-owner support requires CONFIG_PAGE_OWNER and boot configuration such as page_owner=on. It adds overhead; plan it rather than enabling casually on production. See [page_owner docs](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/page_owner.rst).

## 9. Concurrency and common mistakes

- PCP is per CPU; CPU hotplug/draining must not strand pages.
- SLUB synchronization includes per-CPU sheaf local trylock, barn lock and node partial-list lock.
- Never free an object twice or while another CPU owns a reference.
- kmem_cache_destroy() must not race outstanding objects/callbacks.
- Never release DMA memory while the device can still access it.
- GFP_KERNEL can reclaim/sleep; do not use in hard IRQ.
- GFP_ATOMIC is not a substitute for preallocation.
- High-order failure does not prove low total free RAM.
- Large kmalloc() does not guarantee a DMA-safe or physically contiguous buffer.
- Debugging options can change object size, slab order and timing.

## 10. Lab and validation

Lab: [Lesson 12 allocator lab](lesson-12-page-allocator-internals/README.md).

~~~bash
gcc -O2 -g -Wall -Wextra -Werror -std=c11 -o buddy_model buddy_model.c
./buddy_model
python3 -m py_compile allocator_observer.py
python3 allocator_observer.py --top 12
~~~

**Actually tested:** Linux 6.18.57 x86-64, GCC 14.2.0, Python 3.13.0, 4096-byte runtime pages. The C model passed six consecutive runs. It demonstrated 32 free non-contiguous pages with largest order 0 (order-3 failed), then full coalescing to order 6 and a successful order-3 allocation. Python syntax and JSON validation passed. The observer parsed three node-0 zones and 12 slab caches. /proc/pagetypeinfo and /proc/zoneinfo were available; /proc/allocinfo and page-owner debugfs stacks were unavailable.

**Not tested:** actual kernel high-order allocation under pressure, compaction, SLUB debugging, page-owner boot instrumentation, NUMA hardware, CMA, DMA hardware, arm64 or a full v7.4-rc4 build. The buddy model is educational only; the observer is a non-atomic read-only snapshot.

## 11. Exercises

**Beginner**
1. Calculate orders 0–5 on a 16 KiB PAGE_SIZE system.
2. Explain why 128 MiB free does not guarantee order 10.
3. Compare kmalloc(128), kmem_cache_alloc() and alloc_pages(order 0).

**Intermediate**
1. Compare buddyinfo and pagetypeinfo across zones.
2. Trace alloc_pages() to rmqueue_pcplist() and rmqueue_buddy().
3. Compare PCP lists, SLUB sheaves and the per-node barn.
4. Identify an allocation that could recurse into filesystem reclaim; propose a GFP scope/design fix.

**Advanced/staff**
1. A second multichannel audio stream fails during PCM setup under pressure. Investigate order, GFP, NUMA, DMA mask, IOMMU, SG, CMA, watermarks, compaction and teardown.
2. A PCIe device reports IOMMU faults after timeout. Audit descriptor/buffer ownership from allocation through completion, reset, unmap and free.
3. Compare an SG ring with a single high-order contiguous allocation.
4. Use SLUB lock ordering to identify CPU-local and node-shared operations.

## 12. Knowledge check

1. Order 4 with 4 KiB pages? **16 pages, 64 KiB.**
2. Why can order 3 fail with 32 free pages? **Free pages may be scattered or in an ineligible zone/migratetype.**
3. Purpose of PCP lists? **Per-CPU caching and batched movement to reduce zone-lock contention.**
4. Sheaf versus slab? **Slab is page-backed object storage; sheaf is a per-CPU array of free-object pointers.**
5. Does compaction free memory? **It primarily migrates movable pages to create contiguous free ranges; reclaim frees pages.**
6. Is GFP_DMA universally DMA-safe? **No; configure DMA mask and use DMA API.**
7. Why not allocate a DMA ring in a period IRQ? **Allocation can fail, contend, reclaim or sleep; preallocate/map before stream start.**

## Key takeaways

- Page order describes physically contiguous base pages, not a generic buffer size.
- Buddy lists, PCP, migration types, zones and NUMA policy affect success.
- v7.4-rc4 SLUB uses per-CPU sheaves and a per-node barn, backed by the page allocator.
- Reclaim and compaction solve different problems.
- DMA API defines device-visible memory; raw physical addresses/GFP_DMA do not.
- Preallocation, SG, dma_pool and bounded -ENOMEM handling are often better than large high-order allocations.

## Next lesson

**Lesson 13 — NUMA, Memory Policy, Memory Hotplug, CMA and Device DMA Constraints.**

## References

- [mm/page_alloc.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_alloc.c)
- [mm/slub.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c)
- [mm/compaction.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/compaction.c)
- [mmzone.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/mmzone.h)
- [Memory allocation guide](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/memory-allocation.rst)
- [Physical memory](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/physical_memory.rst)
- [Slab documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/slab.rst)
- [Page migration](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/page_migration.rst)
- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api.rst)
- [SLUB sheaf/barn merge](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba)
- [SLUB barn prefill commit](https://github.com/torvalds/linux/commit/1b87ea06a34b213e45e3e0c4effd5043f15046ed)
- [Page/slab maintainer routing discussion](https://lore.kernel.org/linux-mm/20261101-maint-page_alloc-update-v1-0-27e8c246b13d@kernel.org/)
- [MM hotfix merge](https://github.com/torvalds/linux/commit/b312ada03437d5874a8dbac6b4a1d479c2af3da9)
