# Lesson 42 — Advanced Memory Management: Page Tables, TLBs, NUMA, Migration, HMM and Device Memory

**Baseline:** Linux v7.4-rc5 · **Level:** Advanced/staff · **Duration:** 60 minutes  
**Status:** Source-driven lesson and reproducible lab plan. No kernel build or hardware result is claimed.

## Learning objectives

By the end, you should be able to:
1. Trace a userspace virtual address through VMA, page tables, physical page/folio and TLB.
2. Explain page faults, COW, anonymous/file-backed mappings, huge pages and TLB invalidation.
3. Reason about page-table locking, reverse mapping, mmu notifiers and migration.
4. Explain NUMA placement, automatic NUMA balancing, memory policy and page migration.
5. Distinguish CPU physical memory, DMA addresses, peer/device memory and HMM-managed device-private pages.
6. Design a safe experiment for migration, invalidation, device access and teardown races.

## 60-minute agenda

| Time | Topic |
|---|---|
| 0–7 | Address spaces, VMA and translation layers |
| 7–17 | Page-table walk, faults, COW and huge pages |
| 17–27 | TLB coherence, shootdowns and page-table lifetime |
| 27–37 | NUMA policy, balancing and migration |
| 37–47 | HMM, device-private memory, SVA and DMA boundaries |
| 47–55 | Labs, observability and failure injection |
| 55–60 | Exercises and answer checkpoints |

## 1. The translation model

A process uses virtual addresses, not physical addresses. A VMA describes a permitted range and its policy; it does not mean every page is resident. Hardware page tables translate virtual page numbers to physical frames and attributes. A TLB caches translations.

`userspace VA -> VMA lookup -> page-table walk -> PFN/folio -> CPU physical address`

The device path is different:

`CPU page/physical memory -> DMA API or IOMMU mapping -> device-visible DMA address`

Never assume a CPU physical address equals a DMA address. IOMMU translation, bus windows, encryption, memory attributes and platform topology can intervene.

A page fault can mean demand allocation, file read, COW, migration wait, userfaultfd handling or an access violation. Faults are not synonymous with bugs.

## 2. Page-table walk, faults and COW

On a typical 64-bit architecture, translation uses multiple page-table levels. The exact levels, index widths, canonical-address rules and huge-page encodings are architecture/configuration dependent. Do not hard-code x86 assumptions into portable driver code.

High-level fault path (architecture-specific details omitted):

1. CPU raises a translation/access exception.
2. Architecture fault handler validates address and access type.
3. Kernel finds the VMA and checks permissions.
4. Missing anonymous page may be allocated and zeroed; file-backed page may be populated through page cache.
5. COW write fault allocates/copies or reuses an eligible page, updates PTE and accounting.
6. Required TLB invalidation makes the new translation visible.

COW reduces fork cost but introduces write-fault latency and page duplication. A read-only shared mapping can remain shared; a write changes mapping semantics.

Pinned upstream source:
- [Memory management concepts, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/mm)
- [Page fault implementation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/memory.c)
- [Generic page-table interfaces, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/include/linux)
- [x86 page-table documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/arch/x86/x86_64/mm.rst)

## 3. Huge pages: performance is not free

Huge mappings reduce TLB pressure and page-table overhead, but can increase allocation difficulty, internal fragmentation, copy/migration cost and latency spikes. Transparent Huge Pages (THP), hugetlb reservations and architecture block mappings have different contracts.

Compare:
- Base pages: finer granularity, simpler reclaim and lower internal waste; more TLB entries and page-table overhead.
- Huge pages: larger TLB reach and fewer page-table entries; allocation/compaction and split/collapse behavior add complexity.

Measure workload-specific TLB misses, fault latency, compaction stalls, memory waste and tail latency. Do not infer that enabling THP always improves performance.

## 4. TLB coherence and shootdowns

Changing a PTE in memory does not automatically remove stale translations cached by CPUs. The kernel must follow architecture MMU-gather/TLB invalidation protocols. Depending on architecture and mapping scope, invalidation may involve local invalidation, IPIs to CPUs using the address space, range batching or deferred freeing.

Important invariants:
- Do not free/reuse a page-table page while a CPU can still walk/use it.
- Do not reuse a data page while stale translations can still access it.
- Page-table locks protect page-table updates, but do not replace TLB invalidation.
- Batching reduces IPI cost but extends the interval before reclamation/reuse.
- PCID/ASID and lazy-TLB mechanisms change implementation details, not the correctness requirement.

Failure thought experiment: CPU 0 clears a PTE and immediately returns the page to an allocator. CPU 1 still has a writable TLB entry. CPU 1 can now corrupt the new owner's data. Correct invalidation and deferred reclamation prevent this class of failure.

Source:
- [MMU notifier API, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/mmu_notifier.h)
- [MMU gather interfaces, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/asm-generic/tlb.h)
- [x86 TLB implementation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/arch/x86/mm/tlb.c)

## 5. NUMA placement and migration

NUMA systems have memory nodes with different access costs. CPU affinity, first-touch placement, cpusets, memory policy, page cache, huge pages, IRQ placement and DMA locality all influence observed latency.

Memory policy mechanisms include local allocation, preferred node, bind and interleave. Automatic NUMA balancing can sample access patterns and migrate tasks/pages, but sampling and migration have overhead.

Migration is a protocol, not a memcpy:
1. Isolate an eligible page/folio.
2. Prevent or coordinate new references and mappings.
3. Wait for pins/references that prohibit migration.
4. Copy contents and preserve relevant metadata.
5. Update reverse mappings/page tables and invalidate translations.
6. Complete notifier/device coordination where required.
7. Release the old page only when safe.

A long-term GUP pin, device mapping or unsupported page type can block migration. A NUMA policy that looks ideal for CPU access may be poor for a DMA device attached to another root complex.

Source:
- [NUMA memory policy, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/admin-guide/mm/numa_memory_policy.rst)
- [Memory migration, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/migrate.c)
- [Automatic NUMA balancing, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/admin-guide/mm)

## 6. HMM, device-private memory and SVA

Heterogeneous Memory Management (HMM) helps devices mirror or interact with process address spaces. It does not make a device a CPU and does not eliminate synchronization requirements.

Key distinctions:
- **DMA mapping:** maps memory for device DMA; use DMA API.
- **HMM:** coordinates device-side access to process memory and migration-related events.
- **Device-private memory:** memory owned by a device that can participate in migration/access protocols.
- **SVA/PASID:** allows a device request to be associated with a process address space where platform hardware and drivers support it.
- **ATS/PRI:** optional PCIe capabilities for translation caching and page-request behavior; support and ordering are platform-specific.

MMU notifier/invalidation coordination is critical when CPU mappings change while a device may use mirrored translations. A device must stop or invalidate access according to its contract before memory is freed or repurposed.

Pinned sources:
- [HMM documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/mm/hmm.rst)
- [HMM implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/mm)
- [IOMMU userspace API documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/userspace-api/iommu)
- [PCIe implementation and docs](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/pci)

## 7. Driver design: choose the correct memory contract

| Requirement | Candidate | Main caution |
|---|---|---|
| Small CPU metadata | kmalloc/slab | Not automatically DMA memory |
| Device-visible coherent ring | dma_alloc_coherent | Coherent does not mean ordered; use barriers |
| Streaming payload | dma_map_single/page/sg | Correct direction and sync/unmap |
| Userspace pinned pages | pin_user_pages* where justified | Long-term pins impede migration/reclaim |
| Process VA shared with accelerator | HMM/SVA where supported | Requires invalidation and device protocol |
| Device-local memory | subsystem/device memory API | Not ordinary System RAM |

For a cyclic audio DMA ring, coherent descriptors plus streaming payload buffers may be appropriate, depending on hardware and platform. Keep descriptor publication ordering, completion ownership and cache synchronization explicit. Never hand a device an arbitrary userspace pointer or assume an IOMMU mapping remains valid after reset.

## 8. Five failure-first challenges

1. **Stale TLB after unmap:** page reused before remote CPU invalidation completes. Investigate architecture TLB protocol and MMU-gather lifetime.
2. **NUMA ping-pong:** task and pages migrate in opposite directions under changing CPU affinity. Correlate sched, numa and page-migration events.
3. **Pinned-page pressure:** userspace DMA pins prevent reclaim/migration and cause memcg pressure. Bound pin duration and provide cancellation/teardown.
4. **Device translation stale after CPU unmap:** accelerator caches translations. Validate notifier, ATS invalidation and device quiescence contract.
5. **Huge-page tail-latency regression:** compaction/collapse stalls real-time work. Compare base-page and huge-page policies under identical workloads.

These are engineering scenarios; actual behavior depends on architecture, configuration and device capabilities.

## 9. Practical lab (read-only first)

Record environment:
```bash
uname -a
grep -E 'CONFIG_(NUMA|TRANSPARENT_HUGEPAGE|HUGETLB_PAGE|HMM_MIRROR|IOMMU_SUPPORT)=' /boot/config-$(uname -r) 2>/dev/null || true
numactl --hardware 2>/dev/null || true
cat /proc/self/numa_maps | head
grep -E 'pgfault|pgmajfault|numa_hit|numa_miss|numa_foreign|numa_pte_updates|numa_hint_faults' /proc/vmstat
```

Inspect a bounded userspace mapping:
```bash
cat > /tmp/mm-observe.c <<'EOF'
#define _GNU_SOURCE
#include <sys/mman.h>
#include <sys/resource.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  size_t n = 64UL * 1024 * 1024;
  char *p = mmap(NULL, n, PROT_READ|PROT_WRITE,
                 MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED) return 1;
  struct rusage a, b; getrusage(RUSAGE_SELF, &a);
  for (size_t i=0; i<n; i+=4096) p[i] = (char)i;
  getrusage(RUSAGE_SELF, &b);
  printf("bytes=%zu minor_fault_delta=%ld major_fault_delta=%ld\n",
         n, b.ru_minflt-a.ru_minflt, b.ru_majflt-a.ru_majflt);
  munmap(p, n);
  return 0;
}
EOF
cc -O2 -Wall -Wextra -Werror /tmp/mm-observe.c -o /tmp/mm-observe
/tmp/mm-observe
```

Expected: one summary line; minor-fault delta is workload/kernel dependent and should be nonzero for a fresh anonymous mapping on typical demand-paging systems. Do not treat this as proof of exact PTE layout, THP state or NUMA placement.

Optional observation (requires permissions/tools):
```bash
grep -E 'thp|numa|pgfault' /proc/vmstat
cat /sys/kernel/mm/transparent_hugepage/enabled 2>/dev/null
sudo trace-cmd list -e | grep -E 'mm_|migrate|tlb'
```
Do not change global THP policy or trigger memory pressure on a production host for this lab.

## 10. Debug decision tree

- **High minor faults:** distinguish demand-zero/COW from repeated mapping churn; correlate process counters and tracepoints.
- **High major faults:** inspect file/swap backing and I/O latency.
- **NUMA misses:** inspect CPU placement, cpuset/mempolicy, first touch and IRQ/device locality.
- **Migration stalls:** inspect pins, elevated refs, unmovable pages and notifier/device coordination.
- **TLB shootdown cost:** measure invalidation frequency/range and CPU fanout; do not weaken correctness to reduce IPIs.
- **DMA corruption:** inspect DMA API usage, IOMMU faults, descriptor barriers, cache sync and endpoint quiescence; CPU page-table observations alone are insufficient.

## 11. Exercises

**Beginner:** Explain why VMA existence does not guarantee a resident page. Draw the translation path and identify where a page fault occurs.

**Intermediate:** Compare 4 KiB pages and 2 MiB huge pages for a random-access workload. List metrics needed to decide whether huge pages help.

**Advanced:** Design a NUMA experiment for a PCIe accelerator. Control CPU affinity, memory policy, IRQ affinity, queue placement and device topology; measure throughput and p99 latency.

**Staff:** Design invalidation and teardown for a device that caches process translations. Specify ordering among MMU notifier, device stop, ATS invalidation, IOMMU unmap, completion drain and page release. Identify which guarantees are supplied by kernel APIs and which require device-specific proof.

## 12. Answer checkpoints

- A VMA is metadata/policy; PTE population may be lazy.
- A TLB caches translations; PTE changes require architecture-correct invalidation.
- Huge pages trade TLB reach against allocation, fragmentation and migration costs.
- NUMA locality is multi-dimensional: task, page, IRQ, DMA engine and memory controller.
- GUP pins can constrain migration/reclaim; use pin APIs only for real pin semantics.
- HMM/SVA are not replacements for DMA mapping or device quiescence.
- CPU physical addresses and DMA addresses are different domains.
- A correct teardown proves no CPU, worker, firmware or device can access the page before it is released.

## 13. Source archaeology and history

The MMU/page-table design evolved with multi-level page tables, SMP TLB coherence, NUMA systems, huge pages and accelerator sharing. The key architectural pressure is that translation state exists in more than one place: page-table memory, CPU TLBs and potentially device translation caches. MMU notifiers and migration protocols exist to coordinate those observers. This is a design-level explanation; exact historical rationale for individual interfaces should be taken from their commit history and maintainer documentation.

No local kernel checkout was available in this run, so no local git log/blame is claimed. Source links above are pinned to v7.4-rc5. Architecture-specific behavior must be checked against the target architecture.

## References

- [Linux v7.4-rc5 mm/](https://github.com/torvalds/linux/tree/v7.4-rc5/mm)
- [Linux v7.4-rc5 arch/x86/mm/](https://github.com/torvalds/linux/tree/v7.4-rc5/arch/x86/mm)
- [HMM documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/mm/hmm.rst)
- [NUMA memory policy](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/admin-guide/mm/numa_memory_policy.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst)
- [MMU notifier header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/mmu_notifier.h)
- [Memory migration implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/migrate.c)

**Next:** Lesson 43 — Linux memory reclaim, compaction and MGLRU deep dive, including writeback, workingset/refault, memcg protection and latency-sensitive workload behavior.
