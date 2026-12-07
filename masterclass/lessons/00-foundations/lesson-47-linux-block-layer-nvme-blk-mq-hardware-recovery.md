# Lesson 47 — Linux Block Layer and NVMe: blk-mq, DMA, Completion and Recovery

**Track:** Storage and driver engineering  
**Source baseline:** Linux v7.4-rc6 (development baseline; verify every API against the target tree)  
**Duration:** 75–90 minutes  
**Prerequisites:** Lessons 46 (page cache/writeback), 41–45 (memory, ownership and teardown), PCIe/DMA/IRQ lessons in the earlier curriculum.

## Learning objectives

By the end, you should be able to:
- Follow buffered filesystem I/O into bios, blk-mq requests, hardware queues and NVMe commands.
- Explain tags, queue mapping, dispatch, completion and request lifetime.
- Distinguish CPU virtual, physical, DMA and NVMe namespace logical-block addresses.
- Reason about DMA ordering, coherent versus streaming mappings, MSI-X and polling.
- Diagnose timeout, abort, controller reset, PCIe link loss and stale completion races.
- Design validation that distinguishes a software queue bug from firmware/controller, PCIe, IOMMU or media failure.

## Why this architecture exists

The legacy single-queue block model became a bottleneck on systems with many CPUs and parallel storage queues. blk-mq provides per-CPU software submission contexts and hardware dispatch queues, with tags tracking in-flight requests. NVMe's multi-queue command model maps naturally to this structure. This is a scalability design, not a promise that every request is lockless or that every device queue maps one-to-one to a CPU.

**Documented contract:** blk-mq documentation describes software staging queues, hardware contexts, tags and dispatch. NVMe defines submission/completion queues and command identifiers. **Engineering interpretation:** queue locality reduces shared-lock contention, but queue depth, interrupt affinity, NUMA placement and controller limits still determine observed latency.

## End-to-end data flow

Buffered write:
1. userspace `write()` dirties page-cache folios;
2. filesystem writeback maps file ranges and builds bios;
3. bio submission enters block layer; bios may be merged/split and converted into requests;
4. blk-mq selects a hardware context and allocates a request tag;
5. NVMe driver builds a command in an SQ, publishes it with required ordering and rings the doorbell;
6. controller fetches command/data via DMA and processes namespace LBAs;
7. controller posts a CQE; IRQ/MSI-X or polling observes it;
8. driver validates CQE command identifier/status, completes the request and returns tag/resources;
9. filesystem/writeback receives completion/error; later `fsync()` enforces filesystem and device durability semantics.

Direct I/O can enter filesystem iomap/direct-I/O paths without the ordinary page-cache data path, but it still uses block-layer requests and DMA. It is not synonymous with zero-copy or durable completion.

## blk-mq concepts and call-path study

Inspect the exact target tree; function names and internal helpers evolve:
- `struct request_queue`: queue policy and limits.
- `struct blk_mq_tag_set`: queue depth, hardware queue count, ops and tag allocation.
- `struct blk_mq_hw_ctx`: per-hardware-context dispatch state.
- `struct request`: block operation, segments, tag and completion state.
- `struct bio`: block I/O description, often representing filesystem/page-cache segments.
- `blk_mq_ops.queue_rq()`: driver dispatch callback; return values control whether/how dispatch proceeds.
- Completion helpers: driver must complete each accepted request exactly once, following the block API contract.

Navigation:
- [block/blk-mq.c v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/block/blk-mq.c)
- [block/blk-mq-tag.c](https://github.com/torvalds/linux/blob/v7.4-rc6/block/blk-mq-tag.c)
- [include/linux/blk-mq.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/blk-mq.h)
- [drivers/nvme/host/pci.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/pci.c)
- [drivers/nvme/host/core.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/core.c)
- [NVMe host documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/nvme)
- [blk-mq documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/block/blk-mq.rst)

Read `queue_rq` implementation with its tag and queue mapping callers. Trace request allocation → driver dispatch → command publication → CQE lookup → block completion. Do not copy internal NVMe helper names into an out-of-tree driver; use the subsystem interfaces.

## NVMe queue and DMA ownership

An NVMe submission queue is a ring of commands in host memory; a completion queue is a ring of completion entries. The command identifier correlates a completion with an outstanding command. The doorbell tells the controller that new SQ entries are available; phase/status handling distinguishes new CQEs from old ring contents.

The controller is a DMA bus master. CPU ordering around SQ entry publication and doorbell, CQE visibility, DMA mapping lifetime and queue teardown are correctness requirements. Coherent queue memory does not remove the need for ordering barriers. Payload mappings may be streaming DMA mappings and require the DMA API's ownership/synchronization rules.

**Do not confuse addresses:**
- namespace LBA: logical block address inside a namespace;
- CPU virtual address: process/kernel mapping;
- CPU physical address: system RAM address;
- DMA address/IOVA: address programmed for device DMA, potentially translated by IOMMU.

Use the DMA API, not `virt_to_phys()`, to derive device addresses. Respect device DMA masks, segment limits, alignment and boundary constraints.

## Interrupts, polling and locality

MSI-X commonly provides multiple vectors, allowing completion queues to be associated with vectors and CPUs. IRQ affinity, blk-mq queue mapping and NUMA placement should be evaluated together. Polling can reduce interrupt overhead for selected latency-sensitive workloads but consumes CPU and power; interrupts are generally more efficient at low utilization. Hybrid policies may help but complicate measurement.

For an audio capture workload writing to NVMe, separate:
- audio DMA period deadline and ALSA wakeup;
- userspace buffering and filesystem dirtying;
- blk-mq dispatch latency;
- controller service and CQ completion;
- writeback and fsync durability latency.

A slow fsync does not prove a slow NVMe command; correlate timestamps across layers.

## Timeout, abort and reset: failure-first design

A timeout is evidence that expected completion was not observed by a deadline. It does not prove the command never reached the device. It may be delayed, completed with a lost interrupt, stuck in firmware, blocked by link failure or already completed while the host is entering recovery.

A safe recovery design must define:
1. stop or freeze new dispatch;
2. serialize recovery against concurrent reset/removal;
3. determine whether the command can be aborted and whether abort completion is trustworthy;
4. quiesce controller DMA before freeing SQ/CQ/payload memory;
5. disable/synchronize IRQs and polling paths as required;
6. drain or fail outstanding requests exactly once;
7. reset/reinitialize controller and queues;
8. reject stale CQEs using queue/controller generation and valid command-ID ownership;
9. restore namespace/queue state and resume dispatch only after hardware is ready.

Actual NVMe driver recovery is more nuanced and controller-state dependent. Never assume FLR or writing CC.EN=0 instantly proves DMA has stopped; follow the controller spec, PCI core reset contract and driver implementation.

## Non-obvious staff-level failure scenarios

### 1. Completion arrives while timeout recovery starts
A completion IRQ and timeout work can race. Request/tag lifetime must be serialized so completion and error completion cannot both free the same request or return a tag twice. Examine lock ordering, state transitions and completion ownership.

### 2. Reset completes but old DMA is still possible
If the controller or bridge can still issue transactions, freeing queue memory creates use-after-free from the device's perspective. Prove bus-master quiescence and IOMMU/PCI reset semantics before unmapping. An IOMMU fault is useful evidence, not a substitute for correct teardown.

### 3. Lost MSI-X versus genuinely hung command
Compare CQ head/phase and memory visibility with IRQ counters and polling results. If CQE is present but no interrupt arrived, investigate vector masking, affinity, interrupt remapping and handler races. If no CQE exists, investigate command fetch, controller health and link state.

### 4. Surprise removal / PCIe link failure
MMIO reads may fail or return all-ones depending on platform; do not keep touching dead BARs. Coordinate PCI error recovery callbacks, queue freeze, IRQ teardown, DMA unmapping and namespace removal. Reprobe must not reuse stale queue generations.

### 5. Power transition during outstanding I/O
Runtime/system PM must drain or preserve requests according to device and subsystem contracts. A firmware power collapse that loses queue state requires controller reinitialization; merely restoring clocks is insufficient.

### 6. Firmware/SoC interconnect backpressure
A storage controller may share NoC/DDR bandwidth with audio DSP or display. Increased completion latency can be caused by fabric QoS or memory contention rather than block queue software. Validate with hardware counters and controlled workload isolation; do not infer proprietary fabric behavior.

## Alternatives and trade-offs

| Design | Advantages | Costs / risks |
|---|---|---|
| Interrupt-driven completions | Low idle CPU/power; natural under light load | IRQ and scheduling latency; vector pressure |
| Polling | Lower completion notification latency under sustained load | CPU/power cost; starvation if poll budget is wrong |
| Deep queues | Throughput and device parallelism | Tail latency, memory use, more outstanding work to drain |
| Shallow queues | Predictability and bounded resources | Lower peak throughput |
| Per-CPU/per-NUMA queue mapping | Locality and reduced contention | Affinity/migration complexity and uneven queue load |

The simplest design—one global lock and one completion queue—may be easier to reason about but scales poorly and ignores NVMe parallelism. Conversely, maximizing queue count/depth can worsen p99 latency and recovery complexity. Measure workload goals, not headline IOPS alone.

## Runnable, safe labs

These labs are observational and do not reset or write destructive patterns to a device.

### Lab A — inventory block devices and queue limits

```bash
lsblk -o NAME,TYPE,SIZE,ROTA,RO,MODEL
for q in /sys/block/*/queue; do
  echo "== $q"
  for f in nr_requests max_sectors_kb max_segments logical_block_size            physical_block_size scheduler; do
    [ -r "$q/$f" ] && printf '%s=' "$f" && cat "$q/$f"
  done
done
```

Expected: one section per visible block device; values vary by driver/device. No NVMe device may be present.

### Lab B — NVMe topology and interrupts

```bash
nvme list 2>/dev/null || true
lspci -nnk | grep -A4 -i 'non-volatile'
grep -iE 'nvme|pcie' /proc/interrupts
```

Expected: installed NVMe controllers and associated interrupt names where available. Missing tools/devices are an environment limitation, not a failed kernel.

### Lab C — trace block request latency

With trace-cmd installed and a non-production test system:
```bash
sudo trace-cmd list -e | grep '^block:'
sudo trace-cmd record -e block:block_rq_issue -e block:block_rq_complete -- sleep 5
sudo trace-cmd report
```

Expected: issue/completion events only if the selected device performs I/O during the window and those tracepoints exist. This short idle test may show no events. Never run a destructive benchmark on a production filesystem.

### Optional fio (disposable test file only)

```bash
fio --name=seqwrite --filename=/var/tmp/fio-test.bin --size=256M \
    --rw=write --bs=128k --iodepth=16 --direct=1 \
    --ioengine=libaio --runtime=20 --time_based --group_reporting
rm -f /var/tmp/fio-test.bin
```

Check available space and use a disposable filesystem. fio output is workload- and device-specific; no performance result is promised.

## Debugging workflow

1. Record kernel version, NVMe model/firmware, PCIe link width/speed, namespace format and filesystem.
2. Capture `nvme list -v`, `nvme smart-log` and `lspci -vv` where supported.
3. Correlate block issue/complete events, IRQ counts, kernel logs and application timestamps.
4. Check controller reset/AER/IOMMU errors, queue depth, CPU/NUMA affinity and power transitions.
5. Reproduce on a disposable device with bounded queue depth and one variable changed at a time.
6. Use fault injection or emulation to test timeout/reset paths; never simulate by freeing DMA memory while hardware might own it.

## Error handling and observability

Distinguish block status from NVMe command status and PCIe transport failure. Preserve the first useful error while recording subsequent recovery failures. Avoid unbounded printk in IRQ/completion paths. Use tracepoints, dynamic debug, counters and rate-limited logs. Validate exactly-once completion, tag reuse, stale completion rejection and queue freeze/unfreeze balance.

Useful validation:
- KUnit for pure state machines, tag/generation logic and error mapping;
- kselftest for user-visible block behavior and ioctl/ABI;
- blktests for block/filesystem integration;
- fault injection/emulated controller for timeout, reset and hot-remove;
- lockdep/KASAN/KCSAN and DMA API debugging;
- stress with concurrent fsync, discard, suspend/resume and namespace removal.

## Exercises

**Beginner:** Draw write() → folio → bio → request → NVMe SQ/CQ → completion. Explain why write() is not durable.

**Intermediate:** Use trace events to compute issue-to-completion latency and compare it with application fsync latency. Identify which intervals are not represented.

**Advanced:** Design an NVMe reset state machine that handles completion-vs-timeout races, surprise removal, outstanding DMA, IRQ synchronization and stale CQEs. State the proof required before queue memory is freed.

## Source archaeology checklist

- Read `git log --oneline -- drivers/nvme/host block` on a local v7.4-rc6 clone.
- Use `git blame` on timeout, reset and completion paths to find the introducing commits.
- Read NVMe pull requests and review discussion on lore; separate maintainer rationale from your interpretation.
- Compare v7.4-rc6 with the target stable/LTS branch before backporting. Do not assume internal blk-mq/NVMe interfaces are stable.

## References

- [blk-mq documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/block/blk-mq.rst)
- [NVMe host driver, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/host)
- [Block layer source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/block)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [PCI error recovery, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci-error-recovery.rst)
- [NVMe specifications](https://nvmexpress.org/specifications/)

**Validation record:** Documentation and commands added. No kernel build, fio, trace-cmd, NVMe reset, KUnit, blktests or physical storage test is claimed unless separately recorded in the progress ledger.
