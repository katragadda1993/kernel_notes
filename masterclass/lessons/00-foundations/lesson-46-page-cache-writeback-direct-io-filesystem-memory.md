# Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions

**Track:** Systems foundations → memory, VFS and storage  
**Baseline:** Linux v7.4-rc6 source links (development baseline; verify APIs against the target tree)  
**Duration:** 60–90 minutes  
**Prerequisites:** Lessons 41–45 (allocators, VM, reclaim, memcg, folio/object lifetime)

## Learning objectives

By the end, explain buffered read/write, page-cache folio lookup and insertion, dirtying and writeback, direct-I/O alignment and coherency constraints, mmap interactions, filesystem address-space operations, iomap, block submission and NVMe completion. Diagnose writeback stalls without confusing dirty throttling with device latency. Design safe capture pipelines for audio/DSP logs and firmware dumps.

## Why this matters

The page cache is not simply a RAM copy of a file. It is a coherence and writeback mechanism shared by read(), write(), mmap(), filesystem operations and reclaim. Buffered I/O can acknowledge data to a process before durable media completion. Direct I/O avoids much page-cache traffic but does not automatically mean durable, aligned, zero-copy or faster I/O.

Historically, Linux evolved from page-based cache interfaces toward folios to represent larger contiguous cache units and reduce per-page overhead. Filesystems increasingly use iomap for extent-oriented I/O mapping. Treat this as documented architectural evolution, not a claim that every filesystem or path uses iomap.

## Architecture and data flow

### Buffered read

`read(fd) → VFS → filesystem read_iter → filemap/page-cache lookup → cache miss: allocate folio + filesystem read → copy_to_user`

The exact path varies by filesystem, readahead state, cache hit, encryption, DAX and iterator implementation. A cache hit can avoid storage I/O; it does not guarantee the data is current if external writers bypass coherence contracts.

### Buffered write

`write(fd) → VFS → filesystem write_iter → page-cache folio update → mark dirty → return`

Later writeback:
`writeback worker / fsync / reclaim → filesystem writepages → map extents → bio → blk-mq → driver → NVMe submission/completion`

The write() return generally means bytes were accepted into the kernel's buffered path, not that nonvolatile media has committed them. fsync()/fdatasync() and filesystem/device flush/FUA semantics are part of durability.

### Direct I/O

`O_DIRECT / direct-I/O API → filesystem direct_IO or iomap path → pin/map user pages as required → bio submission → completion`

Alignment requirements depend on filesystem, device logical/physical block sizes and kernel/filesystem support. Misalignment may fail or fall back in specific paths; never assume universal behavior. Direct I/O can interact with cached mappings and may require invalidation, waiting or serialization to preserve coherency.

## Source map (pinned)

- [v7.4-rc6 mm/filemap.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/filemap.c) — filemap read, cache lookup/insertion and buffered write helpers.
- [v7.4-rc6 mm/page-writeback.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/page-writeback.c) — dirty accounting, writeback state and throttling.
- [v7.4-rc6 mm/readahead.c](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/readahead.c) — readahead policy.
- [v7.4-rc6 fs/iomap/](https://github.com/torvalds/linux/tree/v7.4-rc6/fs/iomap) — iomap implementation.
- [v7.4-rc6 fs/read_write.c](https://github.com/torvalds/linux/blob/v7.4-rc6/fs/read_write.c) — VFS read/write entry points.
- [v7.4-rc6 block/blk-mq.c](https://github.com/torvalds/linux/blob/v7.4-rc6/block/blk-mq.c) — multiqueue block request lifecycle.
- [v7.4-rc6 Documentation/filesystems/vfs.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/filesystems/vfs.rst)
- [v7.4-rc6 Documentation/filesystems/iomap/operations.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/filesystems/iomap/operations.rst)
- [v7.4-rc6 Documentation/block/](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/block)

## API and call-path walkthrough

1. VFS dispatches through file operations (for example read_iter/write_iter); filesystem policy determines buffered, direct, DAX or special handling.
2. Buffered paths use address_space/page-cache helpers. XArray indexes cache entries; folios may cover multiple base pages.
3. Dirty state is tracked at folio/mapping level. Dirty throttling limits producers when dirty memory grows relative to writeback progress.
4. Filesystem writepages maps dirty ranges to extents and constructs bios. iomap is a framework used by several filesystems, not a mandatory universal layer.
5. bio enters block layer; blk-mq maps/dispatches requests to hardware queues. NVMe driver builds commands and rings submission queues.
6. Completion updates request state and wakes relevant waiters; filesystem writeback completion clears writeback state and errors are recorded for later observation.
7. fsync coordinates data and required metadata ordering. Filesystem journal/CoW and device cache semantics affect what durability means.

Important interfaces to inspect in the target tree include `filemap_read()`, `generic_file_read_iter()`, `generic_perform_write()`, `filemap_fdatawrite_range()`, `filemap_fdatawait_range()`, `write_cache_pages()`, filesystem `->writepages`, iomap operations and `submit_bio()`. Names and call paths evolve; follow actual callers in the pinned tree before modifying code.

## Buffered I/O versus direct I/O

| Dimension | Buffered | Direct |
|---|---|---|
| Cache | Uses page cache | Attempts to bypass page cache for data |
| Small I/O | Often efficient via aggregation/readahead | Alignment and setup overhead can dominate |
| Reuse | Benefits from cache hits | Repeated reads may hit storage again |
| Coherency | Central page-cache model | Must coordinate overlapping cached mappings |
| Durability | write() is not durable completion | Completion is not automatically fsync durability |
| Complexity | Kernel handles caching and writeback | Caller/filesystem must honor alignment and concurrency rules |

Alternative designs: buffered I/O is usually the maintainable default; O_DIRECT can fit databases or controlled streaming pipelines with explicit alignment and cache policy. Do not add O_DIRECT merely because a workload is “high throughput”.

## Failure-first engineering scenarios

1. **Dirty throttling mistaken for NVMe latency:** correlate dirty/writeback counters, writeback tracepoints, block issue/complete latency and filesystem extent mapping. High dirty pages alone do not identify the bottleneck.
2. **Concurrent buffered and direct writes overlap:** define serialization/coherency rules; stress overlapping ranges, mmap writers and fsync. A simpler “always invalidate cache” approach can race with active mappings and be expensive.
3. **Device reset during writeback:** block requests may fail after filesystem dirty state was established. Verify error propagation, mapping errseq handling, retry policy and fsync reporting; never report durable success after lost I/O.
4. **Audio capture writes stall:** separate userspace scheduling, page-cache dirty throttling, filesystem allocation, block queueing and device flush latency. Use bounded userspace queues and a dedicated writer; avoid filesystem I/O in IRQ context.
5. **Firmware dump truncated after power loss:** distinguish write completion from fsync and directory-entry durability. Validate filesystem and device flush semantics, and use atomic temp-file/rename protocols where appropriate.

## Concurrency, lifetime and error handling

- Folio references, mapping locks, XArray state and writeback bits protect different aspects; do not infer exclusive ownership from a lookup.
- Truncate/invalidate can race with readahead, mmap faults and writeback. Follow filesystem locking/invalidation rules.
- Writeback errors may be asynchronous; userspace may observe them on later write/fsync/close paths. Check the target kernel's errseq handling.
- A bio completion does not mean application data is durable unless required flush/FUA ordering completed.
- Direct-I/O user pages, block requests and filesystem extents have distinct lifetimes. Cancellation/reset must drain I/O before releasing pins or buffers.
- Do not hold spinlocks across allocation, filesystem operations, waits or device completion.
- For NVMe timeout/reset, freeze/quiesce queues, complete or fail outstanding requests, restore controller/queue state, and prevent stale completions from being applied to reused request tags.

## Runnable labs

### Lab A — buffered versus direct I/O (disposable filesystem only)

Create a temporary file on a test filesystem. O_DIRECT alignment is filesystem/device dependent; query statx DIO alignment where supported and do not assume 512 or 4096 universally.

```bash
uname -r
findmnt -T /tmp -o TARGET,FSTYPE,OPTIONS
stat -f /tmp
fio --name=buffered --filename=/tmp/pagecache-test.bin --size=64M \
  --rw=write --bs=128k --direct=0 --iodepth=1 --runtime=10 --time_based
fio --name=direct --filename=/tmp/pagecache-test.bin --size=64M \
  --rw=write --bs=128k --direct=1 --iodepth=1 --runtime=10 --time_based
```

Expected: fio reports separate throughput/latency distributions. Results depend on filesystem, device, cache state, CPU and mount options; no universal winner is expected. Remove the test file after the experiment.

### Lab B — observe dirty/writeback behavior

```bash
grep -E '^(Dirty|Writeback|Cached|Buffers):' /proc/meminfo
grep -E '^(nr_dirty|nr_writeback|nr_dirtied|nr_written)' /proc/vmstat
cat /proc/pressure/io
```

Sample before/during/after a bounded write workload. Expected: counters may rise and fall asynchronously; a quiet snapshot cannot prove no I/O is pending.

### Lab C — trace block latency

```bash
sudo trace-cmd record -e block:block_rq_issue -e block:block_rq_complete -- sleep 5
sudo trace-cmd report
```

Check event availability first with tracefs; block tracepoint fields vary by kernel. Do not infer filesystem latency from block issue-to-complete alone.

## Observability and validation

- Trace filemap, writeback, iomap and block events where available.
- Compare application write latency, fsync latency, dirty/writeback pages, PSI I/O, filesystem allocation and block issue/complete.
- KUnit: test filesystem-specific range/error helpers and state transitions.
- kselftest: validate read/write/mmap/direct-I/O/fsync ABI and error reporting.
- Fault injection: allocation failures, block I/O errors, timeout/reset and filesystem fault injection in disposable images.
- Stress: concurrent mmap + buffered + direct writes, truncate, rename, fsync, unmount and device reset.
- Fuzz: filesystem-specific syzkaller coverage and malformed ioctl/metadata paths.
- Hardware: test NVMe timeout/reset, surprise removal where supported, power-loss protection assumptions and flush ordering on actual target hardware.

## Exercises

**Beginner**
1. Explain why write() returning success does not prove persistence.
2. Draw buffered read and write paths.
3. Explain why direct I/O does not mean zero-copy or durability.

**Intermediate**
4. Compare buffered and direct I/O for repeated 4 KiB random reads and sequential 1 MiB writes.
5. Trace a dirty folio through filesystem writepages to blk-mq completion.
6. Design a test for concurrent mmap and O_DIRECT writes to overlapping ranges.

**Advanced**
7. Investigate a workload with low block latency but high fsync latency.
8. Design error propagation when NVMe resets during filesystem writeback.
9. Build a high-throughput audio capture-to-file pipeline with bounded queues, explicit durability policy and XRUN/backpressure observability.

**Staff design review**
10. A DSP records data to NVMe while runtime PM and controller reset can occur. Define queue freeze, buffer ownership, filesystem writer behavior, flush guarantees, error reporting and recovery without blocking IRQ context.

## Interview checkpoint

Questions 577–586 are added to the bank: four fundamentals, three source/API, two debugging and one architecture trade-off. See [INTERVIEW-QUESTION-BANK.md](../../INTERVIEW-QUESTION-BANK.md).

## Validation statement

Commands and expected observations are documented, not claimed as executed. No fio, trace-cmd, filesystem fault injection, kernel build, KUnit, kselftest, NVMe reset or power-loss test ran in this authoring run.
