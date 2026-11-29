# Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM

**Stage:** 3 / 13 — Core kernel internals and advanced memory  
**Duration:** 60 minutes  
**Source baseline:** Linux **v7.4-rc4**. Later mainline fixes are analysed separately; they are not silently folded into the pinned implementation baseline.  
**Prerequisites:** Lessons 06 (allocation/GFP), 07 (object lifetime), 08 (execution contexts), 09 (tasks/scheduler) and 10 (VMAs/page tables/page faults).

## Learning objectives

By the end of this session, you should be able to:

1. Distinguish file page cache, anonymous memory, swap cache, slab memory and DMA buffers.
2. Trace a buffered file read into the page cache and explain folio, mapping and readahead roles.
3. Explain background reclaim (kswapd) versus allocation-context direct reclaim.
4. Follow reclaim from shrink_node() through folio isolation, writeback, swap or eviction.
5. Explain workingset refault detection and the Multi-Gen LRU (MGLRU) model.
6. Interpret cgroup v2 memory controls, memory events and PSI.
7. Diagnose a memory-cgroup OOM separately from global OOM and ordinary -ENOMEM.
8. Relate memory pressure and reclaim stalls to DMA-backed audio, DSP and other latency-sensitive drivers.

## 60-minute agenda

| Time | Topic |
|---|---|
| 00–05 | Lesson 10 recap; what consumes reclaimable memory? |
| 05–15 | Page cache, address_space, folios, dirty state and writeback |
| 15–27 | Watermarks, kswapd, direct reclaim and reclaim call path |
| 27–39 | Workingset, MGLRU, swap, zswap and zram |
| 39–49 | Memcg limits, PSI, OOM and fragmentation |
| 49–55 | Driver/SoC case study and failure triage |
| 55–60 | Lab interpretation, knowledge check and homework |

---

## 1. Why page cache and reclaim matter

Lesson 10 showed that a VMA can exist without every page being resident. This lesson asks what happens after the machine has accumulated resident pages and a new allocation needs memory.

Linux deliberately uses otherwise-idle RAM for useful caching. A machine with low MemFree is not necessarily out of memory: clean file cache can often be discarded and read again. Conversely, a machine can report substantial MemAvailable while a particular cgroup, NUMA node, DMA zone or high-order allocation is constrained.

Keep these categories separate:

| Memory type | Typical contents | Reclaim path |
|---|---|---|
| File page cache | File data cached by an inode's address_space | Clean folios can be dropped; dirty folios normally need writeback first |
| Anonymous memory | Heap, stack and private anonymous mappings | Usually needs swap, zswap or another backing mechanism before eviction |
| Swap cache | Folios currently associated with swap entries | Reclaim/writeout and swap-in paths coordinate slot and folio lifetime |
| Slab | Kernel objects such as dentries, inodes and caches | Reclaimable caches use shrinkers; unreclaimable slab cannot simply be discarded |
| Unevictable/pinned memory | Mlocked pages, some long-term pins and special mappings | Not ordinary reclaim candidates; can reduce available reclaim capacity |
| Device/DMA memory | Driver buffers, coherent allocations, device-private memory | Governed by DMA/IOMMU/device ownership rules; not interchangeable with page cache |

**Important:** page cache is not the CPU L1/L2/L3 cache. It is kernel-managed RAM caching filesystem contents. A folio is the MM unit representing one or more physically contiguous base pages. A large folio is not automatically a Transparent Huge Page (THP); page-cache large folios and anonymous THP have related but distinct policies and paths.

## 2. Page cache architecture

### 2.1 The mapping model

A file's inode normally owns an address_space (inode->i_mapping). The mapping's i_pages XArray indexes cached folios by file page index. The folio carries the index, mapping association, lock, reference state, dirty/writeback state and LRU state.

~~~text
userspace read()/mmap()
        |
        v
VFS file operation
        |
        v
address_space (inode->i_mapping)
        |
        +---- i_pages XArray: file offset -> folio
        |
        +---- address_space_operations
                 |
                 +---- read_folio / readahead
                 +---- writepages / dirty-folio handling
~~~

A cache hit can be satisfied from an already-present folio. A miss can allocate a folio, insert it into the mapping, ask the filesystem to fill it and then make the data available to the reader. The page cache is shared across readers of the same file mapping; it is not one private copy per process.

### 2.2 Buffered read call path

A useful v7.4-rc4 path to study is:

~~~text
read(2)
  -> VFS read_iter
     -> filemap_read()
        -> filemap_get_pages()
           -> lookup/reuse cached folios
           -> trigger readahead on a miss when appropriate
           -> allocate/insert folio if needed
           -> filesystem read_folio/readahead operation
        -> copy data from folios to the iterator
~~~

filemap_add_folio() inserts a locked folio into the mapping's XArray and accounts it. The filesystem-specific operation fills the data; the folio must be completed/unlocked through the filesystem's completion path. Error paths must remove or invalidate incomplete entries correctly. Do not confuse insertion into the page cache with successful completion of disk I/O.

Pinned source:
- filemap_add_folio() and __filemap_add_folio(): [mm/filemap.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/filemap.c#L847-L970)
- filemap_get_pages() and filemap_read(): [mm/filemap.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/filemap.c#L2715-L2853)

### 2.3 Dirty folios and writeback

A buffered write usually modifies a page-cache folio and marks it dirty. Dirty means the cached contents differ from the backing store; it does not mean the data has already reached persistent media.

~~~text
buffered write
    -> page-cache folio modified
    -> folio marked dirty
    -> writeback selection
    -> filesystem writepages / iomap / block I/O
    -> I/O completion
    -> folio no longer under writeback
~~~

Reclaim cannot safely discard dirty file data as if it were clean. It may initiate or wait for writeback, or leave the folio for a later pass depending on reclaim context and policy. A folio under writeback is also not equivalent to a free folio.

The same distinction matters for shmem/tmpfs: its pages are swap-backed, even though users access them through file-like interfaces. memory.stat has file, shmem, file_dirty, file_writeback and related counters; some fields describe overlapping views, so do not blindly add every field together.

### 2.4 Readahead and large folios

Readahead attempts to fetch nearby file data before the application explicitly asks for it. It can improve sequential throughput but can also consume cache for pages that are never used. Large folios reduce per-page overhead for suitable filesystems/workloads, but require consistent folio-order constraints and invalidation locking.

A file's cache policy, block size and supported minimum/maximum folio order must remain synchronized. The November 27 readahead proposal discussed later in this lesson is a concrete example of a race between set_blocksize() and mmap readahead.

## 3. Reclaim: who frees memory and when?

### 3.1 Watermarks and allocation pressure

Zones maintain watermarks. When free pages fall below relevant thresholds, the allocator may wake background reclaim and/or perform direct reclaim. The allocator's request matters:

- order-0 allocation needs one base page;
- a higher-order allocation needs a physically contiguous block of pages;
- GFP flags constrain whether reclaim may sleep, perform I/O or enter filesystem code;
- NUMA policy, cpusets, zone restrictions and memory cgroups constrain eligible memory.

MemAvailable is an estimate of memory available to new workloads without swapping. It is not the same as MemFree, and it does not guarantee a specific allocation will succeed.

### 3.2 Background reclaim: kswapd

kswapd is a per-node kernel thread. When free memory crosses a watermark, the allocator can wake it. kswapd scans zones and tries to bring usable free memory back toward the target watermarks before allocation stalls become severe.

Simplified path:

~~~text
allocation observes low watermark
       |
       +---- wakeup_kswapd()
       |         |
       |         v
       |       kswapd()
       |         |
       |       balance_pgdat()
       |         |
       |       kswapd_shrink_node()
       |         |
       |       shrink_node()
       |
       +---- allocation still needs pages now?
                 |
                 v
             direct reclaim
~~~

### 3.3 Direct reclaim

If an allocation cannot be satisfied from available free lists, a sleepable allocation context may reclaim synchronously. This means the task making the allocation can spend time scanning, unmapping, writing back, swapping and waiting for memory to become available.

A useful v7.4-rc4 call-path sketch:

~~~text
__alloc_pages_slowpath()
    -> try_to_free_pages()
       -> do_try_to_free_pages()
          -> shrink_zones()
             -> shrink_node()
                -> iterate target memcgs / lruvecs
                -> shrink_lruvec() or lru_gen_shrink_lruvec()
                   -> shrink inactive folios
                      -> shrink_folio_list()
                         -> unmap / writeback / swap / free
~~~

Exact branches depend on GFP permissions, reclaim order, memcg scope, NUMA zonelist, MGLRU configuration and whether the request is for a high-order allocation.

Pinned source:
- shrink_folio_list(): [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/vmscan.c#L1159-L1225)
- shrink_lruvec() and shrink_node(): [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/vmscan.c#L6187-L6495)
- do_try_to_free_pages() and try_to_free_pages(): [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/vmscan.c#L6745-L7002)
- balance_pgdat() and kswapd(): [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/vmscan.c#L7314-L7716)

### 3.4 What reclaim can actually do

| Candidate | Typical reclaim action | Why it may not be freed immediately |
|---|---|---|
| Clean file-cache folio | Remove from page cache and free | Extra references, mapping locks, pins or concurrent I/O |
| Dirty file-cache folio | Write back, then retry eviction | Filesystem I/O, writeback errors, folio lock contention |
| Anonymous folio | Swap it out if allowed and backing exists | No swap, pinned/mapped state, migration/locking constraints |
| Slab object | Ask owning shrinker to release objects | Cache may be unreclaimable or object still referenced |
| Mlocked/unevictable folio | Skip ordinary reclaim | Explicit lock/policy or special mapping |
| Long-term pinned user page | Usually cannot be migrated/reclaimed normally | Device may still DMA to the page; unpin only after device ownership ends |

Reclaim is not a universal "free any memory" operation. The MM must preserve filesystem data, user-visible contents, device ownership, references and translation correctness.

### 3.5 GFP and reclaim context

The GFP mask is part of the caller's contract:

- GFP_KERNEL may sleep and perform reclaim/I/O when allowed.
- GFP_NOWAIT avoids direct reclaim and can fail quickly.
- GFP_ATOMIC is for genuinely atomic contexts and uses reserves; it is not a general latency optimization.
- __GFP_IO and __GFP_FS influence whether reclaim can enter I/O and filesystem paths.
- memalloc_nofs_save() / memalloc_noio_save() constrain reclaim recursion for specific lock-order situations.

Do not call a potentially sleeping allocation while holding a spinlock or from a hard IRQ. Conversely, replacing every allocation with GFP_ATOMIC can exhaust reserves and hide an architectural problem.

## 4. Working-set behavior and MGLRU

### 4.1 Classic active/inactive LRU intuition

The traditional reclaim model separates anonymous and file-backed pages into active and inactive lists. Access/aging moves folios between lists; reclaim scans colder candidates first. It is an approximation of recency, not a perfect least-recently-used history.

When a folio is evicted, workingset code can leave a shadow entry containing eviction context. If the page refaults soon enough, the kernel can infer that it was part of the working set and reactivate it. This helps distinguish cold cache from a workload that is repeatedly evicting and rereading useful data.

Pinned source:
- workingset_eviction(): [mm/workingset.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/workingset.c#L392-L430)
- workingset_refault(): [mm/workingset.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/workingset.c#L548-L590)

### 4.2 Multi-Gen LRU

MGLRU is an alternative reclaim implementation. It groups folios into generations that represent recency/aging windows and uses access information from page tables and other observations to estimate which generations are cold. It also uses tiers to account for access frequency. It is not simply "a longer active list."

The design goal is to improve reclaim decisions and reduce overhead under memory pressure, especially for large, mixed workloads. It has runtime controls when built with CONFIG_LRU_GEN and CONFIG_LRU_GEN_ENABLED:

~~~sh
cat /sys/kernel/mm/lru_gen/enabled
cat /sys/kernel/mm/lru_gen/min_ttl_ms
~~~

Do not write to these controls on a production device as a casual experiment. In particular, min_ttl_ms can deliberately protect a recent working set; if that set cannot be retained, the documented policy can invoke OOM rather than allowing indefinite thrashing.

The upstream v7.4-rc4 guide documents the feature flags, working-set estimation and proactive reclaim interface: [Documentation/admin-guide/mm/multigen_lru.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/multigen_lru.rst).

## 5. Swap, swap cache, zswap and zram

### 5.1 Swap is backing storage, not a magic memory extension

Anonymous pages have no file from which they can simply be reread. When reclaim needs to evict them, swap provides backing storage. The page-table entry is replaced with a swap entry; a later access faults and the kernel brings the data back.

Simplified swap-out:

~~~text
anonymous folio selected for reclaim
        |
        v
allocate swap entry / add to swap cache
        |
        v
write folio to swap backing
        |
        v
remove user mappings / install swap entries
        |
        v
folio becomes reclaimable when references and ownership allow
~~~

Simplified swap-in:

~~~text
access to non-present swap PTE
        |
        v
do_swap_page()
        |
        v
swapin_readahead() / swap-cache lookup
        |
        v
read folio if not resident
        |
        v
install present PTE and restore access
~~~

The swap cache is an in-memory coordination/cache layer for swap entries. It is not the swap device itself. A failed swap write must not be treated as successful eviction; shmem and anonymous paths have to preserve the folio/data until backing is valid.

Pinned source:
- swapin_readahead(): [mm/swap_state.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/swap_state.c#L1040-L1105)
- swap I/O paths: [mm/page_io.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_io.c#L204-L250) and [read path](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/page_io.c#L425-L510)

### 5.2 zswap versus zram

- **zswap** is a compressed cache in RAM for pages being swapped; it can later write entries to the configured backing swap device.
- **zram** exposes a compressed RAM-backed block device, commonly configured as swap. It is itself a swap backend.
- Neither makes RAM unlimited. Compression consumes CPU and memory; incompressible data, writeback, reclaim and latency still matter.

vm.swappiness is a rough relative I/O-cost control for swapping versus filesystem paging, not a percentage of RAM to swap. In v7.4-rc4 the documented range is 0–200 and the default is 60. The right value depends on the actual storage and workload; in-memory compressed swap can change the cost model. See [sysctl/vm.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/sysctl/vm.rst#L1069-L1098).

## 6. Memory cgroups: pressure boundaries per workload

System-wide free memory can look healthy while one service is repeatedly reclaiming or hitting its cgroup limit. On cgroup v2, inspect the workload's own memory controller files.

| File | Meaning |
|---|---|
| memory.current | Current charged memory for the cgroup and descendants |
| memory.peak | Recorded peak usage |
| memory.stat | Breakdown: anon, file, shmem, dirty/writeback, slab, page tables, reclaim and workingset counters |
| memory.low / memory.min | Best-effort / stronger protection against reclaim, subject to hierarchy and overcommit rules |
| memory.high | Throttle boundary; crossing it triggers heavy reclaim and throttling, but does not itself invoke OOM |
| memory.max | Hard limit; if reclaim cannot bring usage under it, a memcg OOM can occur |
| memory.swap.current / memory.swap.max | Swap usage and swap limit |
| memory.events / .local | Hierarchical or local low, high, max, oom, oom_kill and group-OOM event counters |
| memory.pressure | PSI for tasks in that cgroup, when PSI/cgroup support is available |

**Operational distinction:** memory.high is a pressure/throttling control. memory.max is the hard safety boundary that can invoke a memory-cgroup OOM. memory.oom.group=1 can make the cgroup an indivisible workload for group OOM handling, subject to OOM protection rules.

Useful keys in memory.stat include anon, file, shmem, file_dirty, file_writeback, inactive_anon, active_anon, inactive_file, active_file, slab_reclaimable, slab_unreclaimable, workingset_refault_file, pgscan, pgsteal, pswpin and pswpout. Parse by key, never by fixed line number; new fields can appear.

Pinned source: [cgroup v2 memory controller documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/cgroup-v2.rst#L1378-L1570).

## 7. PSI: measure lost productivity, not just memory occupancy

Pressure Stall Information is often more useful than a single memory-usage percentage.

~~~sh
cat /proc/pressure/memory
# some avg10=... avg60=... avg300=... total=...
# full avg10=... avg60=... avg300=... total=...
~~~

- some: at least one non-idle task is stalled on memory.
- full: all non-idle tasks are stalled on memory simultaneously; sustained full pressure indicates severe loss of forward progress.
- avg10, avg60, avg300: rolling averages over those windows.
- total: cumulative stall time in microseconds.

PSI is not a direct measure of "RAM used." It measures how much workload time is lost because tasks are stalled on a resource. The kernel documentation explains the distinction and trigger interface: [Documentation/accounting/psi.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/accounting/psi.rst#L35-L90).

A high memory.current with low memory PSI may be healthy cache use. A moderate memory footprint with rising some/full, direct reclaim and swap I/O may be a serious latency problem.

## 8. OOM: global versus memory-cgroup failure

The OOM killer is not the first reclaim mechanism. Reclaim tries to make progress first. If the allocation cannot be satisfied under its constraints, the OOM path may select a victim.

Important distinctions:

1. **Global OOM:** system-wide allocation cannot be satisfied after allowed reclaim.
2. **Memcg OOM:** a cgroup's memory.max is reached and reclaim within that boundary cannot make enough room. Other system memory can remain available.
3. **Allocation failure without OOM kill:** some allocation types/flags do not invoke OOM; high-order allocation or non-retrying requests can fail with -ENOMEM.
4. **OOM victim selection:** considers memory usage, constraints and oom_score_adj; it does not always kill the process with the largest RSS.
5. **OOM reaper:** asynchronously unmaps eligible victim address space to help free memory; it does not make all pinned/device-owned pages instantly reusable.

Start with kernel logs and the cgroup's memory.events, not a guess based on one process's RSS:

~~~sh
dmesg -T | grep -i -E 'out of memory|oom-kill|killed process|memory cgroup'
cat /proc/pressure/memory
cat /proc/meminfo
cat /proc/vmstat | grep -E 'pgscan|pgsteal|pswp|pgmajfault'
~~~

Pinned source:
- select_bad_process(), oom_kill_process(), out_of_memory(): [mm/oom_kill.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/oom_kill.c#L355-L420)
- OOM decision and victim path: [mm/oom_kill.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/oom_kill.c#L1001-L1175)
- memcg high-boundary reclaim/throttling: [mm/memcontrol.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memcontrol.c#L2612-L2702)

Do not tune oom_kill_allocating_task, panic_on_oom, overcommit or swappiness without first proving which constraint is failing. These controls change system policy; they are not substitutes for correct memory sizing and reclaim diagnosis.

## 9. Compaction and fragmentation: free pages do not imply contiguous pages

Reclaim frees pages. Compaction migrates movable pages to create larger contiguous free ranges. A high-order allocation can fail even when the system has many free pages because those pages are fragmented, pinned or outside the permitted zone/node.

~~~sh
cat /proc/buddyinfo
cat /proc/pagetypeinfo
grep -E 'compact|allocstall|pgscan|pgsteal' /proc/vmstat
~~~

Lesson 12 will go deeper into buddy allocation, per-CPU page lists, SLUB and compaction. For this lesson, remember that reclaim and compaction solve different problems.

## 10. SoC and driver integration: memory pressure can become an audio bug

Consider a 48 kHz stereo PCM stream with 128 frames per period:

~~~text
period duration = 128 / 48000 = 2.667 ms
~~~

The DMA engine may continue consuming already-submitted descriptors while the host CPU is stalled in direct reclaim. The next period interrupt may arrive, but the userspace refill thread or a sleepable kernel worker can be delayed. If available ring slack is exhausted, ALSA can report XRUN even though the DMA engine itself is functioning correctly.

A disciplined debug sequence:

1. Verify DMA pointer/descriptor progress and FIFO underflow/overflow status.
2. Trace the PCM period interrupt and snd_pcm_period_elapsed().
3. Check whether the host thread enters direct reclaim; inspect task stack, sched trace and vmstat.
4. Correlate /proc/pressure/memory, cgroup memory.events, memory.stat and swap counters.
5. Separate host scheduling delay from storage writeback/swap I/O and firmware/DSP scheduling.
6. Check whether DMA buffers are pinned, coherent or streaming-mapped correctly; do not infer that a DMA address is a CPU physical address.
7. Verify remove/reset/timeout paths stop DMA and release user-page pins only after the device can no longer access them.

Design implications:

- Preallocate latency-critical descriptors and ring metadata during stream setup, not in the period IRQ.
- Keep hard-IRQ work minimal; do not perform reclaimable allocations there.
- Use the DMA API and correct mapping lifetime. Page-cache folios are not a substitute for dma_alloc_coherent() or streaming DMA mappings.
- Long-term user-page pins can constrain migration/reclaim; unpin only after DMA is stopped and drained.
- GFP_NOWAIT can avoid direct reclaim but can fail; use it only with a correct failure path or preallocated reserve.
- A memcg memory.high event can create latency before any OOM occurs. Monitor pressure and preserve sufficient working-set headroom.

## 11. Hands-on lab: observe anonymous memory and file page cache safely

The lab creates a bounded anonymous mapping and a temporary file. It touches each page, observes residency with mincore(), records process fault deltas, reads /proc/meminfo and cgroup v2 files when available, then issues POSIX_FADV_DONTNEED and takes another residency snapshot.

Files:
- [Lab README](lesson-11-page-cache-reclaim-swap-memory-pressure-oom/README.md)
- [memory_pressure_lab.c](lesson-11-page-cache-reclaim-swap-memory-pressure-oom/memory_pressure_lab.c)
- [Makefile](lesson-11-page-cache-reclaim-swap-memory-pressure-oom/Makefile)

Build/run:

~~~sh
cd masterclass/lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom
make clean all
./memory_pressure_lab          # default 32 MiB per mapping
./memory_pressure_lab 16       # explicit bounded size
~~~

The program accepts 1–128 MiB. It does not intentionally exhaust RAM, disable swap, write global VM sysctls, trigger OOM or change cgroup limits.

Representative run from the authoring environment (Linux 6.18.57 x86-64, GCC 14.2.0, 4 KiB base pages, 16 MiB per mapping):

~~~text
page_size=4096 bytes workload=16 MiB pages=4096
[anonymous] touched=16 MiB resident=4096/4096 pages
[file-cache] read-touch checksum=28672 resident=4096/4096 pages
[touch] minor_faults_delta=4367 major_faults_delta=0
[advice] POSIX_FADV_DONTNEED issued; it is advisory, not a reclaim guarantee
[after-advice] file-cache resident snapshot=0/4096 pages (not a guarantee of future residency)
NOTE: no global memory pressure, swap exhaustion, or OOM was induced.
~~~

**Validation record:** compiled with -O2 -g -Wall -Wextra -Werror -std=c11; six consecutive 16 MiB runs passed. All six observed 4096/4096 anonymous pages resident, 4096/4096 file-cache pages resident before advice, 4367 minor faults and zero major faults; after the advisory DONTNEED call, mincore() observed 0/4096 resident file pages in this overlayfs container. The exact fault count, cache eviction and cgroup counters are environment-dependent.

**Limits:** mincore() reports residency, not PFNs or PTE contents. POSIX_FADV_DONTNEED is advisory. The container had no swap and /proc/pressure/memory was unavailable; no swap-in/out, reclaim under real pressure, PSI stall, memcg OOM, KASAN/lockdep, arm64 or hardware behavior was tested.

Optional observation commands on a host with permissions:

~~~sh
vmstat 1
watch -n 1 'grep -E "MemAvailable|Cached|Dirty|Writeback|Swap" /proc/meminfo'
cat /proc/pressure/memory
cat /sys/fs/cgroup/memory.current
cat /sys/fs/cgroup/memory.stat
cat /sys/fs/cgroup/memory.events
cat /sys/fs/cgroup/memory.pressure
~~~

Optional cgroup exercise, only in a delegated cgroup v2 environment with systemd user scopes:

~~~sh
systemd-run --user --scope --unit=lesson11-lab \
  -p MemoryAccounting=yes \
  -p MemoryHigh=64M \
  -p MemoryMax=192M \
  -p MemorySwapMax=0 \
  ./memory_pressure_lab 48
~~~

This is intended to demonstrate a high-boundary throttle with a hard limit above the bounded test footprint, not to force OOM. The program's built-in cgroup snapshot reads the visible mount root and may not be the transient scope itself. In a second terminal, inspect the scope directly with: cg=$(systemctl --user show lesson11-lab.scope -p ControlGroup --value); cat "/sys/fs/cgroup${cg}/memory.events"; cat "/sys/fs/cgroup${cg}/memory.pressure". If user scopes or controller delegation are unavailable, skip this step. Do not lower memory.max until a workload is guaranteed to fit.

## 12. Debugging scenarios

| Symptom | Plausible cause | Evidence to collect |
|---|---|---|
| MemFree is low but the system is responsive | Useful page cache | MemAvailable, cache/refault counters, PSI |
| Application stalls while memory.current approaches memory.high | Memcg direct reclaim/throttling | memory.events:high, memory.pressure, task stacks, latency |
| Global memory looks available but one service is OOM-killed | Its own memory.max or swap limit | memory.events, memory.max, memory.swap.max, OOM log constraint |
| Dirty cache grows and write latency spikes | Writeback congestion or storage bottleneck | Dirty/writeback counters, writeback tracepoints, block latency |
| Anonymous RSS is reclaimed and later faults are slow | Swap-out/in or zswap/zram pressure | pswpout, pswpin, swap usage, major faults, block I/O |
| Audio XRUNs occur during memory activity while DMA advances | Host refill/period thread delayed in reclaim or I/O | DMA pointer, IRQ timestamps, sched_wakeup/sched_switch, PSI, cgroup events |
| High-order allocation fails despite many free pages | Fragmentation, zone restriction or pinned pages | /proc/buddyinfo, pagetypeinfo, compaction and allocation-failure trace |
| POSIX_FADV_DONTNEED appears ineffective | Dirty pages, mappings/references, filesystem behavior or concurrent access | Check dirty/writeback state, unmap references, filesystem and mincore snapshot |

## 13. Exercises

- **Beginner:** Explain why MemFree and MemAvailable answer different questions.
- **Beginner:** Draw the difference between file page cache, anonymous memory and swap cache.
- **Beginner:** Explain why a dirty file folio cannot be discarded like a clean one.
- **Intermediate:** Trace a buffered read cache miss from filemap_read() to the filesystem's folio-fill operation.
- **Intermediate:** Compare kswapd reclaim and direct reclaim, including which task pays the latency.
- **Intermediate:** Explain how workingset shadow entries and refault distance reduce repeated cache thrashing.
- **Advanced:** A cgroup has memory.current below the host's available RAM but increments memory.events:high. Explain the expected reclaim/throttle behavior and what you would measure.
- **Advanced:** A device driver pins a userspace buffer for DMA. Describe how reclaim, migration, process exit and device reset interact; identify exactly when unpinning is safe.
- **Advanced:** Design a trace that distinguishes dirty page-cache writeback stalls from anonymous swap-in latency.
- **Architecture/design:** Choose between a larger ring buffer, bounded preallocation, a memcg memory.high budget and an on-demand allocation strategy for a low-latency audio pipeline. Discuss memory footprint, reclaim, failure semantics and worst-case latency.

## 14. Knowledge check

1. What object maps file offsets to page-cache folios?
2. Why is a folio not synonymous with a THP?
3. What is the difference between a clean file-cache folio and a dirty file-cache folio during reclaim?
4. What does direct reclaim make the allocating task do?
5. Why does Linux keep kswapd separate from the task that needs memory now?
6. What does MGLRU add beyond the classic active/inactive list model?
7. Why is swap cache not the same as the swap device?
8. Does memory.high invoke the OOM killer when crossed?
9. What do PSI some and full mean?
10. Why can a memcg OOM occur while the host still has available RAM?

Answer checkpoints: [Interview question bank](../../INTERVIEW-QUESTION-BANK.md), questions 227–236.

## 15. Upstream source archaeology and current engineering lessons

### 15.1 MGLRU reclaim lock contention — RFC, not merged

On November 27, Ridong Chen posted an RFC to shorten the lru_lock hold time in MGLRU's scan_folios(). The author reported that, in a synthetic 24-thread workload where all threads refaulted file pages inside one memcg, roughly 40% of cycles were spent waiting for lru_lock. The proposed changes update LRU sizes once per zone and prefetch the previous folio outside the critical section. The posted benchmark showed up to 21.6% more reads per CPU with both patches at 24 CPUs, but little/no gain at one CPU.

MGLRU maintainer Kairui Song replied that the approach should be discussed against other in-flight MGLRU work and raised code-complexity concerns. **This remains an RFC/review discussion in this checkpoint, not merged functionality.** It is evidence of a contention target under a specific workload, not proof that every MGLRU workload is lock-bound.

Sources: [RFC thread](https://lore.kernel.org/linux-mm/20261127060315.1119672-1-ridong.chen@linux.dev/) and [maintainer response](https://lore.kernel.org/linux-mm/awnYv_mxag0b6Dny@KASONG-MC4/).

### 15.2 Folio-order race in mmap readahead — proposed patch

A November 27 patch explains that block-device mmap readahead could read mapping_min_folio_order() before taking the shared invalidate lock. Concurrent set_blocksize() updates block size and minimum folio order under the exclusive invalidate lock. The mismatch could allocate a folio smaller than the new block size and reach a NULL dereference in the buffer-head path. The proposed fix takes the shared invalidate lock before calculating order limits and holds it through allocation/I/O submission. Jan Kara reviewed the approach positively, but the patch is not treated as merged in this checkpoint.

Source: [linux-mm discussion and diff](https://lore.kernel.org/linux-mm/20261127072340.73758-1-zhaogongyi@bytedance.com/).

### 15.3 Core MM fixes merged for 7.4-rc5

Mainline merge [1f1b6ca3145a](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e) includes fixes for folio-lock deadlocks during split/migration, stale TLB/rmap ordering, MADV_FREE data loss/stale swap exposure, device-memory migration lifetime, copy_process() failure cleanup and shmem swap-write failure handling.

For reclaim specifically, mm/vmscan: flush deferred writable TLB entries before unlocking the folio and mm/shmem: don't drop a folio whose swap write failed are important: reclaim cannot discard a folio while stale translations may still write to it, and failed backing-store I/O must not be mistaken for successful eviction. The merge was confirmed by the kernel pull tracker on November 27. It is merged mainline development for the 7.4 cycle; it does not mean 7.4-rc5 has been published.

### 15.4 RPMB device lifetime and devres — merged mainline

The November 29 SCSI fixes merge [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8) includes an RPMB lifetime correction: unregister is moved to the underlying device's remove/unbind path rather than its release callback; frame routing and unregister are serialized with a mutex; the route callback is cleared before the device is deleted. This is a reminder that a device object exposed through another subsystem can outlive the driver's devres-managed probe resources. The same pull includes UFS, target, SCSI and HBA fixes.

### Evidence labels

- **Observed implementation:** source behavior in v7.4-rc4 links above.
- **Merged mainline:** commits 1f1b6ca3145a and 4f069ab1ec24.
- **RFC/proposed:** MGLRU lock-hold-time RFC and page-cache readahead invalidate-lock patch.
- **Engineering interpretation:** memory-pressure diagnosis must correlate reclaim, writeback, swap, PSI, cgroup charging and device ownership; no single counter proves the root cause.

## 16. Completion criteria

Draw the page-cache object graph and trace both a cache hit and a cache miss. Trace one allocation through direct reclaim and contrast it with kswapd's background path. Explain how a dirty folio, anonymous folio and pinned DMA folio differ during reclaim. On a cgroup v2 host, collect memory.stat, memory.events and PSI before/after a bounded workload. For an audio stream, show whether the failure is DMA progress, IRQ delivery, host scheduling, reclaim, writeback or swap latency.

**Next lesson:** Lesson 12 — Page Allocator Internals, Buddy Allocation, Per-CPU Page Lists, SLUB and Compaction.
