# Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults

**Stage:** 3 — Core kernel internals  
**Duration:** 60 minutes  
**Source baseline:** Linux v7.4-rc4, with implementation links pinned to that tag  
**Prerequisites:** Lessons 06–09: allocation/GFP context, object lifetime, synchronization, task creation and scheduling

## Learning objectives

By the end of this lesson, you should be able to:

1. Explain why a process virtual address is not a physical address and why an mmap-created range may have no resident pages yet.
2. Distinguish an address-space VMA from a hardware page-table mapping.
3. Walk a virtual address through PGD, P4D, PUD, PMD and PTE, including folded levels and huge-page mappings.
4. Trace an x86-64 or arm64 user page fault into the architecture-independent MM fault handler.
5. Explain demand-zero allocation, file-backed faults, swap faults, copy-on-write (COW), protection faults and major/minor accounting.
6. Identify the locking and lifetime rules around VMAs, page tables, folios and TLB invalidation.
7. Explain why CPU page tables and IOMMU page tables are separate translation domains in a DMA-capable SoC.

## 60-minute plan

| Time | Topic |
|---|---|
| 00–05 | Recap task_struct/mm_struct and learning objectives |
| 05–15 | Address spaces, VMAs, mmap and Maple Tree |
| 15–25 | Page-table hierarchy, MMU, TLB and huge pages |
| 25–38 | x86/arm64 page-fault path and handle_mm_fault() |
| 38–48 | Anonymous/file-backed faults, COW and protection changes |
| 48–55 | MM locking, TLB lifetime and driver/DMA integration |
| 55–60 | Lab results, knowledge check and homework |

## 1. Why virtual memory exists

A process should not need to know which physical RAM chip or DRAM row stores its data. It needs a stable, private address space with permissions. Virtual memory provides:

- **Isolation:** one process cannot normally dereference another process's virtual address space.
- **Relocation:** a process can use the same virtual layout regardless of where its pages reside in physical memory.
- **Sparse allocation:** large address ranges can be reserved without immediately allocating physical RAM for every byte.
- **Sharing:** read-only code, shared libraries and explicitly shared mappings can be mapped into more than one process.
- **Protection:** read, write and execute permissions are enforced by the MMU.
- **Demand paging:** the kernel can populate a page only when it is first accessed, or retrieve it from backing storage when required.

The MMU performs translation on behalf of the CPU. The kernel creates, modifies and tears down the translation structures, handles faults, tracks backing objects and coordinates TLB invalidation.

A **TLB miss is not automatically a page fault**. If the hardware page-table walk finds a valid mapping, the processor can refill the TLB and continue without entering the kernel. A page fault/translation exception occurs when the walk or permission check cannot complete the access.

### Historical/design context

Paged virtual memory predates Linux. The Ferranti Atlas is commonly credited with pioneering paged virtual memory in 1962; the 80386 brought hardware paging to the x86 platform on which early Linux developed. As address spaces and RAM sizes grew, Linux evolved from simpler page-table layouts to architecture-neutral multi-level page-table helpers.

The VMA index also evolved. The older VMA representation used both a linked list for iteration and a red-black tree for lookup. The Maple Tree conversion series replaced that dual VMA index with a range-oriented tree. The 2022 source history shows fork-time VMA duplication moving to a native Maple Tree iterator and bulk node preallocation. This is an address-range metadata index, **not** the CPU page table.

Source archaeology:
- [Maple Tree conversion in dup_mmap(), commit c9dbe82 (2022-09-27)](https://github.com/torvalds/linux/commit/c9dbe82cb99db5b6029c6bc43fcf7881d3f50268)
- [Maple Tree design documentation](https://docs.kernel.org/6.14/core-api/maple_tree.html)
- [LWN: Introducing Maple Trees](https://lwn.net/Articles/845507/)

## 2. Address spaces, mm_struct and VMAs

### 2.1 mm_struct

A user task points to an address-space descriptor through task_struct->mm. Threads created with CLONE_VM share that mm; a normal fork creates a distinct mm and initially shares eligible physical pages through COW.

Important v7.4-rc4 fields include:

- pgd: the top-level page-table root for the address space.
- mm_mt: Maple Tree containing the VMA ranges.
- mmap_lock: address-space-level read/write semaphore.
- page_table_lock: protects selected page-table/accounting operations.
- mm_users: active users of the address space.
- mm_count: references that keep the mm_struct allocation alive.
- total_vm, hiwater_vm and pgtables_bytes: virtual/page-table accounting.

A kernel thread normally has mm == NULL while borrowing an active_mm for architecture/scheduler purposes. Do not interpret active_mm as ownership of an ordinary userspace address space.

### 2.2 vm_area_struct

A Virtual Memory Area (VMA) describes one half-open virtual interval:

    [vm_start, vm_end)

The VMA records attributes that are uniform across the interval: permissions, mapping type, file backing, page offset, policy and optional vm_ops callbacks. A process may have many VMAs separated by unmapped holes.

Examples include:

- executable text and read-only data;
- writable data and heap;
- stack and guard regions;
- shared-library mappings;
- anonymous mmap allocations;
- file-backed mmap regions;
- device or special mappings.

**VMA existence does not prove that every page has a present PTE or a resident physical page.** A VMA is the kernel's description of an allowed region and its backing semantics. Page tables describe which virtual pages currently translate to physical memory and with what permissions.

### 2.3 mmap() is not “allocate all RAM now”

A simplified path is:

    userspace mmap()
        -> mmap syscall path
        -> ksys_mmap_pgoff()
        -> vm_mmap_pgoff()/do_mmap()
        -> address selection and validation
        -> mmap_region()
        -> VMA inserted into mm->mm_mt

The mapping may be established without populating every PTE. The first access to an unmapped page can fault and cause the kernel to allocate or retrieve the page.

For anonymous memory, the kernel can initially satisfy a read fault with a shared zero page where supported. A write fault normally needs a private zero-filled folio/page. For file-backed memory, the kernel consults the file's address_space/page cache and the filesystem's fault operation.

### 2.4 Maple Tree and VMA concurrency

In v7.4-rc4, mm_struct contains mm_mt. The VMA lookup path can use lock_vma_under_rcu() for an optimistic VMA read lock. If that fast path cannot safely acquire the VMA, architecture fault code falls back to the mmap-lock-based lookup path.

Conceptually:

- mmap_lock protects address-space-wide VMA modifications and stabilizes the broader map.
- VMA read/write locking allows finer-grained VMA stability.
- reverse-mapping (rmap) locks stabilize the links used to find VMAs from file-backed or anonymous folios.
- page-table locks protect page-table entries at the relevant granularity.

Do not assume that holding a VMA lock protects the physical page contents or every PTE. The locks protect different objects and invariants.

## 3. Page-table hierarchy and translation

Linux presents a five-level software hierarchy:

    Virtual address
         |
         v
       PGD
         |
        P4D
         |
        PUD
         |
        PMD
         |
        PTE
         |
         v
    Physical page frame + page offset

Not every architecture uses all five hardware levels. Unneeded levels are folded by architecture-specific definitions. A huge mapping can terminate at a higher level (for example, PMD or PUD) rather than reaching a base-page PTE.

A page-table entry can encode architecture-specific information such as:

- physical page-frame number or next-level table address;
- present/valid state;
- user/kernel access;
- read/write permission;
- execute-never/no-execute permission;
- accessed/young and dirty state;
- special, migration, swap or device-related encodings.

Do not decode raw PTE bits with a generic mask copied from another architecture. Use the architecture's page-table helpers and definitions.

### 3.1 TLB and page-walk behavior

The MMU first checks translation caches such as the TLB. On a TLB miss, hardware walks the page tables. If the mapping is valid, it can cache the translation. If an entry is absent or the access violates permissions, the CPU raises an architecture exception.

Changing a PTE does not automatically make every CPU's cached translation disappear. The kernel uses architecture TLB-flush helpers and, where needed, cross-CPU shootdowns. Unmap/protection paths often batch invalidation and page release through MMU-gather machinery so a page is not freed while stale translations can still reference it.

### 3.2 Huge pages

Transparent Huge Pages (THP) and other huge mappings can map a larger aligned range with a PMD/PUD-level entry. Benefits include fewer page-table entries and potentially better TLB reach. Trade-offs include allocation/compaction pressure, memory fragmentation, larger COW granularity in some paths and latency spikes. A driver or performance test must not assume that every mapping is composed of 4 KiB PTEs.

## 4. Page-fault path: from CPU exception to MM

### 4.1 x86-64

For a user-mode page fault, the x86 path enters the page-fault exception handler and reaches do_user_addr_fault(). The fault address is obtained from CR2 and the error code describes the access/fault characteristics.

The v7.4-rc4 path first attempts a VMA lookup/read lock under RCU for user faults. If that cannot be used, it takes the mmap-lock-based path, finds or expands the VMA as permitted, checks access permissions and calls handle_mm_fault().

### 4.2 arm64

On arm64, the data/instruction abort path reaches do_page_fault(). FAR_EL1 provides the fault address and ESR_EL1 describes the exception class and access type. The architecture code determines whether it is a read, write or instruction fault, validates the VMA access and calls the same architecture-independent handle_mm_fault() core.

The exception registers and entry assembly are architecture-specific; the VMA/page-table resolution machinery is largely shared.

### 4.3 Core MM path

Simplified flow:

    CPU load/store/fetch
          |
          v
    TLB/page-table walk fails or permission check fails
          |
          v
    x86 do_user_addr_fault() / arm64 do_page_fault()
          |
          v
    locate and stabilize VMA; validate access
          |
          v
    handle_mm_fault()
          |
          v
    __handle_mm_fault()
          |
          +--> allocate/walk PGD/P4D/PUD/PMD levels
          |
          v
    handle_pte_fault() or huge-page fault handling
          |
          +--> do_anonymous_page()
          +--> do_wp_page() / wp_page_copy()
          +--> filemap_fault() / filesystem fault op
          +--> swap, migration, userfaultfd or device-private path
          |
          v
    install/update page-table entry, account fault, flush/update as required
          |
          v
    return/retry instruction or deliver signal/error

The path can sleep. File-backed faults can wait for I/O; reclaim and allocation can also block or retry. This is why arbitrary user-memory access is not safe inside hard IRQ context, with interrupts disabled or while holding a spinlock.

### 4.4 Common fault classes

| Fault situation | Typical resolution |
|---|---|
| Valid anonymous VMA, first write | Allocate a zero-filled anonymous folio and install writable mapping |
| Valid anonymous VMA, first read | May map the shared zero page; a later write takes a write-protection fault |
| File-backed page already in page cache | Map/reference the cached folio; often a minor fault |
| File-backed page requires storage read | Filesystem/page-cache fault path may wait for I/O; often major accounting |
| Swapped page | Swap-in path retrieves or reuses the page and restores mapping |
| Private COW write | Reuse an exclusive anonymous folio or copy into a private folio |
| Address outside a valid VMA | Invalid mapping; normally SIGSEGV/SEGV_MAPERR |
| Access violates VMA permissions | Normally SIGSEGV/SEGV_ACCERR or architecture-specific protection error |
| Truncated/invalid file-backed range | May return SIGBUS |
| userfaultfd-managed range | Fault can be delegated to userspace according to its registration mode |
| THP/hugetlb/device-private entry | Specialized huge-page or device-memory fault handling |

A page fault is not automatically fatal. Demand paging, COW, swap-in and file mapping are normal, recoverable operations.

### 4.5 Minor versus major accounting

Linux records minor and major fault counters, but they are kernel accounting categories, not a direct count of every hardware translation exception or every physical disk read.

In v7.4-rc4, mm_account_fault() classifies a completed fault as major when the result carries VM_FAULT_MAJOR or the path has been retried (FAULT_FLAG_TRIED); otherwise a successful fault is counted as minor. Failed faults are not counted as successful minor/major events by the perf page-fault counters. Use block/page-cache tracing if you need to prove actual storage I/O.

## 5. Demand-zero and copy-on-write

### 5.1 Demand-zero anonymous memory

Suppose an application calls mmap() for 64 MiB of anonymous private memory. The VMA can be created before 64 MiB of private physical pages are allocated. On first access to a page:

1. The CPU faults because there is no usable translation.
2. The MM validates that the address lies in a readable/writable VMA.
3. The kernel allocates or selects the required backing page/folio.
4. It initializes anonymous memory to zero as required.
5. It installs a PTE (or a larger mapping) with the appropriate permissions.
6. The instruction is retried.

A read may use the global zero page rather than allocating a private page. A later write then requires a private writable page.

### 5.2 Copy-on-write after fork()

Before fork, a parent may own a writable anonymous page. To avoid eagerly copying all of the process's memory:

1. Parent and child page tables can refer to the same physical page.
2. The shared mapping is made read-only for the COW protocol.
3. A write by either process causes a protection fault.
4. do_wp_page() checks whether the anonymous folio can safely be reused exclusively.
5. If reuse is not safe, wp_page_copy() creates/copies a private page and updates the faulting process's PTE.
6. The other process retains its original data.

COW is a write-protection protocol. It is not “copy every page at fork” and it is not “every write always copies”: the kernel can reuse a page when its ownership/exclusivity conditions permit it.

### 5.3 mprotect() and munmap()

mprotect() changes VMA permissions and updates affected page-table entries; it may split or merge VMAs and requires the appropriate MM locking and TLB maintenance. A successful mprotect(PROT_READ) is not merely a metadata update: CPUs must not keep using stale writable TLB entries.

munmap() removes a range from the address space, unmaps its PTEs, updates reverse mappings/accounting, performs TLB invalidation and only then allows the underlying page-table/page memory to be released safely. Mapping teardown is a lifetime protocol, not just deleting a VMA node.

## 6. Concurrency, locking and lifetime

Keep these objects distinct:

| Object | Main protection/lifetime concern |
|---|---|
| mm_struct | mm_users/mm_count references; address-space-wide mmap_lock |
| vm_area_struct | Maple Tree lookup, VMA read/write stability, RCU and VMA references |
| Page-table pages/entries | page_table_lock and architecture-specific page-table locks/atomic helpers |
| Anonymous/file-backed folios | folio/page references, anon_vma or address_space reverse mapping, LRU/reclaim |
| TLB translations | architecture flush helpers and cross-CPU shootdown before reuse/free |
| User memory pinned for a device | pin/unpin lifetime, DMA mapping lifetime and CPU/device ownership |

Important engineering rules:

- Do not retain a raw VMA pointer after dropping the lock/reference that stabilizes it.
- Do not free a page-table page or backing folio while another CPU can still use a stale translation.
- A page-table lock does not replace mmap/VMA/rmap locking.
- A VMA lock does not make a page's contents immutable.
- A user pointer is not a kernel pointer and is not a DMA address.
- copy_from_user()/copy_to_user() can fault and must be used only in a context where fault handling is permitted.
- Never hold a spinlock across a potentially faulting user access, blocking allocation, filesystem operation or I/O wait.
- Fault handling can drop/reacquire locks and return VM_FAULT_RETRY. Callers must follow the documented retry/lifetime contract and must not dereference a VMA after the lock may have been dropped.

## 7. Driver and SoC integration: CPU MMU versus IOMMU

This distinction is critical for PCIe, audio DMA, DSP shared memory and accelerators.

    CPU access:
    userspace virtual address
            |
            v
    CPU MMU / process page tables
            |
            v
    CPU physical page frame

    Device DMA:
    device IOVA / dma_addr_t
            |
            v
    IOMMU page tables (when enabled)
            |
            v
    CPU physical page frame

These are separate translation domains. A CPU PTE maps a process virtual address; an IOMMU PTE maps a device-visible IOVA. The DMA API may return an IOVA in dma_addr_t. Do not derive a DMA address from a userspace pointer, and do not assume a CPU physical address is the device address.

### 7.1 Mapping a device buffer to userspace

For a coherent DMA allocation, use the DMA subsystem's mmap helper (for example, dma_mmap_coherent() where appropriate) rather than inventing a raw PFN mapping. The helper preserves the DMA allocation's mapping attributes and architecture-specific rules.

For device MMIO BAR/register windows, use the proper I/O mapping helper and restrictive VMA permissions/attributes. Do not expose privileged registers or use normal cacheable RAM attributes for device memory.

A VMA can outlive the file descriptor that created it. A driver exposing MMIO or DMA buffers must use vm_ops open/close or another correct reference scheme so the device/buffer state remains alive until the last mapping is closed. Hot-unplug must prevent new mappings and make existing mappings safe; devm alone does not solve a VMA that outlives remove().

### 7.2 DMA from userspace pages

If a device must DMA directly to/from user pages, the driver needs a supported pinning and DMA-mapping design:

1. Validate the user range and direction.
2. Pin pages using the appropriate pin_user_pages*() API when long-lived DMA pinning is genuinely required.
3. Build the scatter-gather representation.
4. Map it with the DMA API for the device and direction.
5. Transfer ownership with the documented DMA synchronization/barrier protocol.
6. Stop DMA and wait for completion before unmapping/unpinning.
7. Unpin pages on every success, timeout, cancellation and error path.

Long-term pins can prevent migration/reclaim and affect memory compaction/CMA. Use FOLL_LONGTERM only when the use case requires it and the API's restrictions are met. Do not keep arbitrary user pages pinned indefinitely.

### 7.3 Audio example

An ALSA application may mmap a PCM ring buffer. The CPU-side virtual mapping, DMA buffer allocation, IOMMU mapping and DMA descriptor ownership are different concerns.

For a 96 kHz stereo stream with 32-bit containers:

    bandwidth = 96,000 frames/s x 2 channels x 4 bytes
              = 768,000 bytes/s

A 256-frame period lasts:

    256 / 96,000 = 2.667 ms

If the application receives SIGBUS/SIGSEGV, inspect the VMA and mapping lifetime. If the application mapping is valid but DMA reads stale/corrupt data, inspect DMA mapping, cache coherency, IOMMU translation, descriptor ownership and device-side addressing. If the mapping is removed while DMA is active, the driver has a teardown/lifetime bug even if the CPU PTEs are otherwise correct.

## 8. Debugging playbook

| Symptom | Likely layer | Evidence to collect |
|---|---|---|
| SIGSEGV immediately after access | VMA missing or permission mismatch | fault address, si_code, /proc/PID/maps, access type |
| SIGBUS in a file mapping | backing file/range or special mapping failure | file size, offset, filesystem/device errors |
| Large minor-fault count at startup | demand-zero, COW, mapping setup or page-table population | getrusage, perf page-fault counters, workload phase |
| Major faults and latency spikes | file/swap backing path or retry/I/O | perf, page-cache/block trace, swap activity |
| COW unexpectedly consumes memory | many pages written after fork, sharing assumptions wrong | RSS/PSS, smaps, fork/write pattern |
| TLB-related stale access after mprotect/unmap | missing or incorrect invalidation in kernel/architecture path | TLB trace/debug, architecture-specific reproduction |
| DMA IOMMU fault | wrong IOVA, direction, mapping lifetime or unmap ordering | IOMMU fault log, dma_addr_t, SG entries, map/unmap trace |
| Device mapping crashes after hot-unplug | VMA outlived driver/device state | vm_ops open/close refs, remove path, mapping lifetime |
| Memory pressure causes fault stalls | reclaim, compaction, memcg or allocation constraints | PSI, vmstat, memory.events, tracepoints |

Useful commands:

~~~sh
# Process virtual ranges and permissions
cat /proc/$PID/maps

# Per-VMA RSS/PSS, anonymous/file-backed and page-size information
cat /proc/$PID/smaps

# Fault counters and process memory summary
grep -E '^(VmSize|VmRSS|VmPTE|VmSwap|RssAnon|RssFile|RssShmem|Minflt|Majflt)' /proc/$PID/status
cat /proc/$PID/stat

# System VM counters
grep -E '^(pgfault|pgmajfault|pgscan|pgsteal|pswpin|pswpout) ' /proc/vmstat

# If perf is installed and permitted
perf stat -e page-faults,minor-faults,major-faults -- ./vm_fault_lab
~~~

Counter names and availability vary by kernel/configuration. /proc/PID/stat field parsing must account for the parenthesized command name; do not split it naïvely on spaces.

## 9. Hands-on lab: demand paging, residency and COW

The lab is a userspace experiment. It demonstrates observable VM behavior without pretending to inspect private kernel PTEs.

Files:
- [Lab README](lesson-10-virtual-memory-address-spaces-page-tables-page-faults/README.md)
- [vm_fault_lab.c](lesson-10-virtual-memory-address-spaces-page-tables-page-faults/vm_fault_lab.c)
- [Makefile](lesson-10-virtual-memory-address-spaces-page-tables-page-faults/Makefile)

Build and run:

~~~sh
cd masterclass/lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults
make clean all
./vm_fault_lab
~~~

The program:
1. mmaps 2,048 anonymous private pages.
2. Uses mincore() to observe residency immediately after mmap().
3. Writes one byte per page and records the process minor-fault counter delta.
4. Forks and makes the child write the first page, exercising COW.
5. Verifies the parent still sees its original byte.
6. Changes the second page to read-only with mprotect() and reads it safely.
7. Unmaps the range.

Observed in the authoring environment (Linux 6.18.57, x86-64, 4 KiB pages, GCC 14.2.0):

~~~text
page_size=4096 bytes, mapping=8388608 bytes (2048 pages)
resident immediately after mmap: 0/2048 pages
write-touch minor-fault delta: 2048
resident after write-touch: 2048/2048 pages
child: value=90, write minor-fault delta=1
parent after child write: value=0 (expected 0)
mprotect: second page changed to read-only; read=1
PASS: demand allocation, page residency, private COW isolation and VMA protection change observed.
~~~

The build and six consecutive executions passed. The exact fault count and residency output can vary by architecture, page size, kernel configuration, memory pressure and surrounding activity. mincore() is a residency observation, not a dump of the process's exact PTE bits. getrusage() counts can include incidental process faults. The lab does not prove a specific physical PFN, inspect kernel page tables or exercise major file-backed I/O faults.

## 10. Exercises

### Beginner
1. Explain why mmap() can succeed even though no private physical page has yet been allocated for every mapped page.
2. Explain the difference between a VMA and a PTE.
3. Why is a TLB miss not necessarily a page fault?
4. Explain why the PGD/P4D/PUD/PMD/PTE hierarchy may be folded on an architecture.

### Intermediate
5. Trace an x86 write-protection fault from do_user_addr_fault() to do_wp_page(). Identify where the VMA is checked and where the PTE is protected.
6. Compare an anonymous demand-zero fault, a file-backed cache hit and a file-backed storage miss.
7. Explain why mprotect() must coordinate page-table changes and TLB invalidation.
8. Explain the role of Maple Tree, mmap_lock and VMA read locking. Which structure is used by the MMU hardware?

### Advanced
9. A PCIe accelerator DMA engine reports IOMMU faults only after an application unmaps its buffer. Design a pin/map/submit/complete/unmap/unpin lifetime audit. Include timeout, cancellation and process-exit paths.
10. An ALSA PCM stream maps a DMA buffer into userspace and crashes after hot-unplug. Explain how VMA lifetime can outlive the file descriptor and design the vm_ops/reference/removal protocol.
11. A workload shows high minor faults but no major faults. Explain why this does not prove physical storage reads and identify the next measurements.
12. A fork-heavy process uses more memory after children begin writing. Explain COW breakage, page exclusivity and how to measure PSS/RSS effects.

## 11. Knowledge check

1. What does mm_struct represent, and which tasks can share it?
2. What does a VMA describe that a page-table entry does not?
3. Why can an mmap-created VMA exist without resident physical pages?
4. Which page-table levels are used by Linux, and why can some be folded?
5. What is the difference between a TLB miss and a recoverable page fault?
6. What information do x86 CR2/error-code and arm64 FAR_EL1/ESR_EL1 contribute?
7. When can an anonymous read fault use the shared zero page?
8. Why does a COW write fault sometimes copy a page and sometimes reuse it?
9. Why must TLB invalidation be coordinated before old page-table/backing memory is reused?
10. Why is dma_addr_t not interchangeable with a userspace virtual address or CPU physical address?

Answer checkpoints: [Interview question bank](../../INTERVIEW-QUESTION-BANK.md), questions 217–226.

## 12. References — Linux v7.4-rc4 source baseline

- [include/linux/mm_types.h — vm_area_struct](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/mm_types.h#L961-L1055)
- [include/linux/mm_types.h — mm_struct, Maple Tree, pgd, mmap_lock and page_table_lock](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/mm_types.h#L1214-L1330)
- [mm/mmap.c — do_mmap() and ksys_mmap_pgoff()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mmap.c#L338-L630)
- [arch/x86/mm/fault.c — do_user_addr_fault()](https://github.com/torvalds/linux/blob/v7.4-rc4/arch/x86/mm/fault.c#L1216-L1458)
- [arch/arm64/mm/fault.c — do_page_fault()](https://github.com/torvalds/linux/blob/v7.4-rc4/arch/arm64/mm/fault.c#L611-L780)
- [mm/memory.c — __handle_mm_fault() and handle_mm_fault()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory.c#L6738-L7042)
- [mm/memory.c — do_wp_page() and COW decision](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory.c#L4477-L4569)
- [mm/memory.c — do_anonymous_page() and zero-page/demand allocation](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory.c#L5553-L5655)
- [mm/mprotect.c — do_mprotect_pkey()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mprotect.c#L870-L1035)
- [Documentation/mm/page_tables.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/page_tables.rst)
- [Documentation/mm/process_addrs.rst — VMA and page-table locking](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/mm/process_addrs.rst)
- [Linux 6.18 Process Addresses documentation](https://docs.kernel.org/6.18/mm/process_addrs.html)
- [Linux Page Tables documentation](https://docs.kernel.org/mm/page_tables.html)
- [Linux MM API documentation](https://docs.kernel.org/core-api/mm-api.html)
- [Maple Tree VMA fork-duplication change](https://github.com/torvalds/linux/commit/c9dbe82cb99db5b6029c6bc43fcf7881d3f50268)
- [mmap(2)](https://man7.org/linux/man-pages/man2/mmap.2.html)
- [mprotect(2)](https://man7.org/linux/man-pages/man2/mprotect.2.html)
- [mincore(2)](https://man7.org/linux/man-pages/man2/mincore.2.html)
- [getrusage(2)](https://man7.org/linux/man-pages/man2/getrusage.2.html)

## 13. Completion criteria

Draw two separate diagrams: (1) userspace VA → CPU page tables → physical page, and (2) device IOVA → IOMMU → physical page. Then trace a write fault through the architecture handler, VMA validation, handle_mm_fault(), PTE/COW resolution and TLB update. Run the lab and explain why the VMA exists before its pages become resident.

**Next lesson:** Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM.
