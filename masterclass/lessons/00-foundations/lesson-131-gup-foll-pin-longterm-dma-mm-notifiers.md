# Lesson 131 — GUP, FOLL_PIN, Long-Term Page Pins and DMA Lifetime

**Track:** Advanced VM internals / DMA and device-memory correctness  
**Source baseline:** Linux v7.4 (released 2026-12-20); v7.5 merge-window changes are classified separately.  
**Suggested duration:** 75–90 minutes  
**Prerequisites:** Lessons 10, 14, 19, 42, 43 and 128–130.  
**Status:** Source-driven lesson. The bounded userspace lab was compiled and run; it does not invoke kernel GUP or DMA APIs.

## Learning objectives

By the end, you should be able to:

1. Explain why a normal page reference (GUP/FOLL_GET) is not interchangeable with a DMA data pin (FOLL_PIN).
2. Choose among get_user_pages(), pin_user_pages(), fast and remote variants, and decide when FOLL_LONGTERM is justified.
3. Handle partial pin results, page-array ownership, dirtying and unpin operations correctly.
4. Explain how pin accounting interacts with folios, migration, reclaim, compaction, memory hotplug and memcg pressure.
5. Design an MMU-notifier or interval-notifier protocol for a device that caches process translations.
6. Connect pinned pages to DMA mapping, IOMMU IOVA, ATS/PASID, PCIe peer-to-peer, RDMA, io_uring and accelerator userptr.
7. Prove that reset, process exit, unmap, hot-unplug and error unwind cannot leave a device accessing freed memory.

## 1. Why page pinning is a separate contract

A driver may need a process buffer while hardware performs DMA. Holding a reference to struct page prevents the page object from being freed, but it does not express the stronger fact that an external agent may access the page contents and that the page must not be migrated or repurposed in ways that break device access.

Linux distinguishes ordinary GUP references from DMA-style pins:

- **FOLL_GET:** obtain a page reference for struct page lifetime/metadata operations. Release with the matching page-reference API.
- **FOLL_PIN:** obtain a stronger pin for an external agent that accesses page data. Use pin_user_pages*() wrappers; the wrapper sets FOLL_PIN internally. Release with unpin_user_page(s), not put_page().
- **FOLL_LONGTERM:** a more restrictive form of FOLL_PIN for pages held for a long time, often under userspace control. It is a caller-selected flag and requires FOLL_PIN.

Do not set FOLL_PIN directly at a call site. The wrapper choice makes acquisition and release pairing visible and reviewable.

This distinction exists because filesystem and VM code need to reason about pages whose contents may be modified outside the normal CPU/filesystem path. Long-lived pins also interfere with migration, compaction, memory hot-remove and reclaim. A driver that pins indefinitely without accounting and teardown can turn a local optimization into a system-wide memory-capacity problem.

**Documented contract:** the pinned kernel documentation defines FOLL_PIN/FOLL_LONGTERM and the matching pin/unpin APIs.  
**Observed implementation:** GUP, page refcounts, pincount tracking, migration checks and notifier paths are spread across MM and subsystem code.  
**Engineering interpretation:** page lifetime, data ownership, address translation and device quiescence are four different contracts. A successful pin proves only one of them.

## 2. Address and ownership model

~~~text
userspace virtual address (process mm)
              |
              v
        VMA / page tables
              |
       GUP / pin_user_pages*
              |
              v
       struct page / folio
              |
       DMA API mapping for device
              |
              v
        DMA address / IOVA
              |
      IOMMU translation and permissions
              |
              v
        PCIe / SoC device DMA engine
~~~

Do not collapse these address spaces into one:

- A userspace virtual address is meaningful in an mm.
- A PFN/struct page identifies system memory through the kernel memory model.
- A DMA address is what the device is programmed to use; it may be an IOVA, bus address or bounce-buffer address.
- A PASID/ATS/SVA path can let a device use process address-space translations, but still requires invalidation and lifetime coordination.

Pinning does not create an IOMMU mapping. DMA mapping does not pin userspace pages by itself. An IOVA does not prove that the device has stopped using it. An MMU notifier does not automatically stop hardware; the driver must implement that part of the protocol.

## 3. API selection and exact ownership rules

Use the v7.4 source baseline:

- [Pin-user-pages documentation](https://github.com/torvalds/linux/blob/v7.4/Documentation/core-api/pin_user_pages.rst)
- [GUP implementation](https://github.com/torvalds/linux/blob/v7.4/mm/gup.c)
- [GUP and MM declarations](https://github.com/torvalds/linux/blob/v7.4/include/linux/mm.h)
- [Page/folio flags and pin tracking](https://github.com/torvalds/linux/blob/v7.4/include/linux/mm_types.h)

### 3.1 Select the wrapper by data ownership

| Need | Preferred family | Release |
|---|---|---|
| Inspect/use page metadata; no external data access | get_user_pages*() where justified | matching page-reference release |
| Short-lived device access to page contents | pin_user_pages*() | unpin_user_pages*() |
| Long-lived RDMA/userptr registration | pin_user_pages*() with FOLL_LONGTERM | unpin_user_pages*() |
| Device mirrors process translations and can fault/invalidate | HMM/SVA plus notifier protocol where supported | device-specific invalidation and teardown |

The exact helper depends on whether the caller operates on current or remote mm, whether it may fault pages in, and which lock/context it owns. Read the v7.4 declarations and implementation before copying a signature into a driver.

### 3.2 Partial results are real

A pin operation can return fewer pages than requested. Treat the return value as the count actually acquired, not as a boolean.

Correct unwind shape:

1. Request N pages.
2. Record the returned count.
3. If the count is less than N, release exactly the acquired prefix.
4. If any of those pages were written by the device, use the dirty-unpin contract for the pages that need it.
5. Unmap only DMA mappings that were successfully created.
6. Return the original error or a deliberate short-I/O result; never fabricate a full mapping.

Do not unpin N pages after acquiring only K. Do not free the page array while an asynchronous completion or invalidation callback can still access it.

### 3.3 Dirtying is part of correctness

For a device-to-memory transfer, the device changes page contents without a CPU store. File-backed pages may need to be marked dirty before the pin is finally released so writeback and filesystem accounting do not lose the modification.

Use the appropriate unpin helper, such as unpin_user_pages_dirty_lock(), when the device wrote data and the mapping requires dirty accounting. Do not mark pages dirty for a read-only transaction merely because a write-capable pin was acquired. Track which ranges were actually written.

### 3.4 FOLL_LONGTERM is not a performance flag

Use it only when the registration lifetime is genuinely long-lived. It is more restrictive and can reject page types that cannot safely be held long-term. DAX is a documented example: pinning can imply locking filesystem blocks in a way the current model does not support.

Long-term pins may trigger migration checks, including attempts to move eligible pages before pinning, but they do not guarantee that every page type is migratable or that every requested range can be pinned. Define a per-process/per-device pin budget and a reliable unregister path.

## 4. Pin accounting, folios and the fast path

FOLL_PIN has separate tracking from ordinary references. The implementation uses a pin-counting bias for ordinary pages and dedicated pincount handling for large folios to avoid treating an arbitrarily large folio as one undifferentiated reference. The folio_maybe_dma_pinned() family is a conservative signal, not a perfect ownership database: ordinary refcount noise can create false positives in some cases.

Useful observations on kernels that expose them:

~~~bash
grep -E '^nr_foll_pin_(acquired|released) ' /proc/vmstat
grep -E '^(Unevictable|Mlocked|AnonPages|FilePages):' /proc/meminfo
grep -E '^(VmLck|VmPin):' /proc/self/status
~~~

The pin counters are system-wide logical acquisition/release counters. A difference is not automatically a leak: long-term pins can legitimately remain outstanding, and concurrent processes can change the counters while sampling.

### 4.1 GUP-fast and PTE-mapped large folios

The fast path can walk page tables without taking the normal page-table lock on every entry, under architecture-specific rules and with retry/fallback behavior. It must still prove that the PTEs refer to the expected folio, that the mapping did not change underneath the scan, and that page/folio lifetime is held while references are acquired.

A v7.5 merge-window optimization batches consecutive PTEs mapping the same large folio with compatible protection. This reduces repeated per-page reference/pincount work for PTE-mapped multi-size THP and large folios. It does not mean that one folio reference replaces the required page-granularity ownership accounting. The implementation still preserves per-page rules and checks relevant unshare/protection conditions.

The source is in [mm/gup.c at v7.4](https://github.com/torvalds/linux/blob/v7.4/mm/gup.c); compare the merge-window patch series linked in the upstream briefing.

## 5. MMU notifiers and device translation invalidation

A pin keeps a page alive; it does not promise that a device may continue using a stale userspace virtual address forever.

A device that caches process translations, mirrors page tables, or uses SVA/PASID must coordinate invalidation with the mm. A conceptual interval-notifier flow is:

1. Register the interval notifier for the process range.
2. Begin a read sequence and pin/map the pages needed for the device operation.
3. Before publishing work to hardware, verify that the notifier sequence has not changed.
4. If invalidation races with setup, discard the new mapping and retry or fail safely.
5. When the mm invalidates the range, stop new submissions that depend on it.
6. Quiesce or fence the device so no outstanding transaction can touch the old translation.
7. Tear down device/IOMMU mappings, release pins, and only then allow the invalidation protocol to complete according to its contract.
8. Unregister the notifier only after callbacks/work are drained and the device no longer depends on the mm.

Relevant sources:

- [MMU notifier API](https://github.com/torvalds/linux/blob/v7.4/include/linux/mmu_notifier.h)
- [MMU notifier implementation](https://github.com/torvalds/linux/blob/v7.4/mm/mmu_notifier.c)
- [HMM documentation](https://github.com/torvalds/linux/blob/v7.4/Documentation/mm/hmm.rst)
- [HMM implementation](https://github.com/torvalds/linux/tree/v7.4/mm)

The callback context, blockable/non-blockable behavior, lock ordering and exact interval-notifier retry contract must be checked in the target tree. Never wait for a completion while holding a lock that the completion path needs. Never assume an MMU notifier itself drains a device queue.

## 6. DMA, IOMMU and subsystem integration

### 6.1 Building a scatter-gather mapping

A common flow is:

1. Pin the user pages.
2. Build an SG table from the pinned page array and byte offsets.
3. Map the SG table using the correct struct device and DMA direction.
4. Program the device with the DMA segments returned by the DMA API.
5. On completion, stop device access, unmap with the original SG bookkeeping required by the selected helper, dirty pages if the device wrote them, then unpin.

The mapped DMA segment count may differ from the original SG entry count due to merging. Use the mapped count for hardware descriptors and preserve the original table/count for the matching unmap operation. Follow the exact DMA API contract for dma_map_sg() versus dma_map_sgtable().

### 6.2 SoC/audio example

For an audio capture buffer shared with a DSP:

- The ALSA/ASoC or userspace interface owns the logical buffer contract.
- The CPU and DSP must agree on period ownership and cache-coherency rules.
- DMA mapping establishes the device-visible address.
- A long-term user pin may prevent reclaim/migration for the registration lifetime.
- DSP firmware reset must stop outstanding accesses before IOMMU unmap and unpin.
- Mark pages dirty when capture DMA changed their contents and the mapping needs dirty accounting.

A buffer that is merely pinned is not automatically coherent, mapped, period-safe or immune to firmware reset.

### 6.3 PCIe/RDMA and P2P

RDMA memory registration is a classic long-term pin user. A strict IOMMU configuration reduces the DMA reach of a device, but does not make every PCIe topology equivalent: PCIe switches can have peer-to-peer routing windows. IOMMUFD added advisory IOVA reservation interfaces so userspace VMMs can avoid IOVA ranges that might be routed as PCIe P2P traffic rather than translated by the IOMMU. This is a distinct address-space/topology issue, not a replacement for pin/unpin lifetime.

## 7. Failure-first engineering cases

### Case A — munmap races with active DMA

**Failure:** userspace unmaps a registered range while a queue still owns descriptors.  
**Invariant:** no device transaction may reach the page after the driver releases its pin or IOVA.  
**Design:** notifier invalidation blocks new work; a device fence/queue drain establishes quiescence; unmap and unpin follow. If the device cannot stop within the required invalidation contract, the driver must fail the operation safely rather than acknowledge invalidation early.

### Case B — partial pin followed by mapping failure

**Failure:** 700 of 1024 pages pin successfully; SG construction or IOMMU mapping fails.  
**Invariant:** every acquired reference is released exactly once, and no descriptor references an unmapped IOVA.  
**Design:** maintain separate counts for pages pinned, SG entries created, DMA segments mapped and descriptors published. Unwind in reverse ownership order.

### Case C — reset/remove while completion is pending

**Failure:** hot-unplug or firmware crash races a completion callback and user close.  
**Invariant:** no callback, work item, IRQ thread or hardware queue may dereference the pin context after final release.  
**Design:** stop submissions; mask/disable the source; synchronize IRQ; terminate/drain DMA; flush work; unregister notifier; unmap IOVA; dirty-unpin if needed; drop mm/device references; free state.

### Case D — long-term pin exhausts movable memory

**Failure:** RDMA or accelerator registrations pin too much memory, causing reclaim/compaction and hot-remove failures.  
**Invariant:** pinning is bounded, observable and revocable.  
**Design:** enforce per-mm/device quotas, expose registration accounting, reject excessive requests, and provide an unregister/recovery path. Do not hide the problem by raising global watermarks or using GFP_ATOMIC.

### Case E — fork/COW or write-protection race

**Failure:** a read-only pin observes a shared anonymous page while fork/COW or unsharing changes exclusivity.  
**Invariant:** the pinned data page must match the intended userspace mapping and access permissions.  
**Design:** use the proper write flags and wrapper, respect GUP's unshare rules, and never assume a VMA's presence alone proves exclusive writable ownership.

### Case F — reset with stale ATS/PASID translation

**Failure:** software removes an IOVA while a device-side translation cache or outstanding request can still use it.  
**Invariant:** translation invalidation and transaction completion are ordered before page release.  
**Design:** follow the IOMMU/device ATS invalidation protocol, drain outstanding requests, and verify reset semantics for the actual PCIe device and IOMMU.

## 8. Common mistakes

- Using get_user_pages() for a DMA data pin because it appears to work in a basic test.
- Releasing FOLL_PIN pages with put_page(), or releasing FOLL_GET references with unpin_user_page().
- Treating FOLL_LONGTERM as a generic optimization or applying it to every short DMA.
- Assuming a successful pin is a DMA mapping or cache-coherency operation.
- Ignoring partial pin counts.
- Unpinning before the device is quiescent.
- Forgetting dirty accounting for device-written file-backed pages.
- Assuming MMU notifier callbacks stop hardware automatically.
- Assuming pin counters are per-process or that VmLck equals DMA-pinned memory.
- Freeing the page array while completion, reset or invalidation work still references it.

## 9. Observability and validation plan

### Read-only inspection

~~~bash
grep -E '^nr_foll_pin_(acquired|released) ' /proc/vmstat
grep -E '^(VmLck|VmPin):' /proc/self/status
grep -E '^(Unevictable|Mlocked|AnonPages|FilePages):' /proc/meminfo
grep -E 'CONFIG_(MMU_NOTIFIER|HMM_MIRROR|IOMMU_SUPPORT|ZONE_DEVICE)=' /boot/config-$(uname -r) 2>/dev/null || true
~~~

### Kernel selftest / benchmark

In a full kernel source tree configured with the relevant MM selftests:

~~~bash
make -C tools/testing/selftests/mm gup_test
sudo tools/testing/selftests/mm/gup_test -a
sudo tools/testing/selftests/mm/gup_test -b
~~~

Check the exact options in the v7.4 source before running. Benchmark pin/unpin throughput separately for base pages, PTE-mapped large folios and PMD-mapped THP. Report page size, folio order, CPU, NUMA node, warm-up, median and tail distribution. Do not use a microbenchmark result as proof of notifier or DMA correctness.

### Required stress matrix

- Pin/unpin under concurrent fork, munmap, mprotect, mremap and MADV_DONTNEED.
- Partial pin and allocation failure at every stage.
- THP split/collapse while GUP-fast pins PTE-mapped large folios.
- Memory pressure, compaction, hotplug and long-term pin quotas.
- Device reset, queue timeout, process exit and hot-unplug during active DMA.
- IOMMU fault injection and stale ATS/PASID invalidation.
- KASAN/KCSAN/lockdep, MM selftests, RDMA tests and driver-specific KUnit tests.
- HIL: compare audio period p99/p99.9, DSP completion, PCIe throughput and IOMMU fault counters under pin pressure.

## 10. Design alternatives and trade-offs

| Design | Advantages | Costs / rejection reasons |
|---|---|---|
| Copy through a kernel bounce buffer | Simple ownership; no long-term user pin | Extra copy, memory bandwidth and latency; can be best for small/short transfers |
| Short-lived FOLL_PIN per request | Explicit DMA data lifetime; easier revocation | Repeated pin/unpin overhead and page faults |
| Long-term registered user buffer | Low per-I/O overhead; suits RDMA/userptr | Memory pressure, migration limits, teardown complexity and quota/security requirements |
| SVA/PASID with MMU notifier | Device can use process VA semantics where supported | Device translation cache, invalidation, ATS/IOMMU ordering and firmware complexity |
| Kernel-owned coherent DMA pool | Predictable DMA ownership and latency | Reserved memory footprint, copy or registration interface, less flexibility |

Reject the apparently simpler “just hold a page reference forever” design: it hides external data access from the VM/filesystem contract and can block migration/reclaim without providing the required dirtying, invalidation or device-quiescence semantics.

## 11. Exercises

### Beginner
1. Explain the difference between FOLL_GET, FOLL_PIN and FOLL_LONGTERM.
2. Trace a short DMA request from user VA to IOVA and identify each owner.
3. Explain why mlock()/VmLck does not prove that a driver used FOLL_PIN.

### Intermediate
1. Write the error-unwind table for a 512-page pin where SG allocation fails after page 300.
2. Explain when unpin_user_pages_dirty_lock() is required for capture DMA.
3. Compare GUP-fast and slow GUP for a PTE-mapped large folio.

### Advanced
1. Design an interval-notifier invalidation protocol for a GPU userptr mapping; identify locks, sequence checks, fences and teardown ordering.
2. Show how fork/COW, THP split and a concurrent device pin can interact. Identify the invariants GUP must preserve.
3. Propose per-mm and per-device pin budgets for an RDMA/audio/DSP SoC. Define counters, rejection behavior and recovery.

### Staff / architecture
Design a zero-copy path shared by io_uring, PCIe DMA and a remote DSP. Compare long-term registration, short-term pins and SVA/PASID. Include security boundaries, P2P IOVA reservations, memory pressure, device reset, firmware crash, partial completion, dirty tracking, hotplug and application p99 latency.

## 12. Source archaeology and references

### Primary v7.4 source map

- [pin_user_pages.rst](https://github.com/torvalds/linux/blob/v7.4/Documentation/core-api/pin_user_pages.rst)
- [mm/gup.c](https://github.com/torvalds/linux/blob/v7.4/mm/gup.c)
- [include/linux/mm.h](https://github.com/torvalds/linux/blob/v7.4/include/linux/mm.h)
- [include/linux/mm_types.h](https://github.com/torvalds/linux/blob/v7.4/include/linux/mm_types.h)
- [mm/memremap.c](https://github.com/torvalds/linux/blob/v7.4/mm/memremap.c)
- [mm/migrate.c](https://github.com/torvalds/linux/blob/v7.4/mm/migrate.c)
- [mm/mmu_notifier.c](https://github.com/torvalds/linux/blob/v7.4/mm/mmu_notifier.c)
- [include/linux/mmu_notifier.h](https://github.com/torvalds/linux/blob/v7.4/include/linux/mmu_notifier.h)
- [RDMA umem implementation](https://github.com/torvalds/linux/blob/v7.4/drivers/infiniband/core/umem.c)
- [GUP selftest](https://github.com/torvalds/linux/blob/v7.4/tools/testing/selftests/mm/gup_test.c)
- [DMA API documentation](https://github.com/torvalds/linux/blob/v7.4/Documentation/core-api/dma-api.rst)

### History and rationale

- The pin-user-pages documentation explains why data pins need a separate tracking/release path from ordinary page references.
- The November 2026 GUP-fast PTE-batching review explains the per-PTE refcount/pincount cost for multi-size THP and the need to preserve per-page unshare and lockless-PTE rules.
- The December 2026 page-refcount ordering discussion explains why publishing a refcount before folio pincount initialization is unsafe on weakly ordered systems.

Separate documented rationale (maintainer messages/docs), observed implementation (pinned v7.4 source) and engineering interpretation (the failure-first designs above). Do not infer proprietary device behavior.

## 13. Lab validation record

### Lab: mlock versus FOLL_PIN observation

Source: [pin_observe.c](../../labs/pin_observe.c)

Build and run:

~~~bash
gcc -O2 -Wall -Wextra -Werror -std=c11 pin_observe.c -o pin_observe
./pin_observe 4
~~~

**Executed in the authoring container:** GCC 14.2.0, Linux 6.18.64 x86-64, 4 KiB base page size. The 4 MiB mapping was touched; RLIMIT_MEMLOCK was 8 MiB; mlock succeeded and VmLck rose from 0 to 4096 KiB; munlock returned VmLck to 0. The available nr_foll_pin_acquired/released counters remained 0 in this run.

**Interpretation limit:** this validates the bounded userspace mlock/VmLck observer only. mlock is not a kernel-driver FOLL_PIN test, the vmstat counters are system-wide, and no DMA mapping, IOMMU, GUP selftest, RDMA, SVA, notifier invalidation, kernel build or physical hardware behavior was tested.

**Definition of done:** every acquired pin is released exactly once; device access is quiesced before unpin; dirty state is preserved where required; IOVA and notifier lifetime are explicit; partial failure is tested; every unexecuted test is labelled unverified.
