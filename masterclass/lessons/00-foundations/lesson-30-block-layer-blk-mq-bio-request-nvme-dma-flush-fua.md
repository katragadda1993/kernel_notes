# Lesson 30 — Block Layer and blk-mq: bio/request lifecycle, queue limits, DMA, flush/FUA, timeouts and NVMe

**Track:** storage and driver engineering · **Source baseline:** Linux v7.4-rc5 (all links tag-pinned) · **Study time:** 90–120 minutes.

## Learning objectives

Trace buffered/direct filesystem I/O to bio, request, blk-mq hardware context and driver; distinguish bio vectors from DMA scatter-gather entries; explain tags, queue freeze/quiesce, completion and timeout recovery; derive queue limits; understand DMA mapping and NVMe PRP/SGL geometry; and state what flush/FUA actually guarantee.

## Engineering motivation and history

The block layer separates filesystem/page-cache policy from device command submission. A bio describes block I/O and memory segments; a request is the dispatch/scheduling unit; blk-mq maps per-CPU software submission contexts to hardware queues/tags. NVMe's multiple SQ/CQ pairs align naturally with this model. SCSI/UFS, virtio-blk and device-mapper share block abstractions but have different lower transport/command models. blk-mq evolved to avoid a single serialized legacy queue bottleneck on multicore/high-IOPS systems.

## Architecture and data flow

```text
read/write/mmap fault or direct I/O
  filesystem / page cache / iomap / direct-I/O
       -> bio (op, sector, bio_vec, flags)
       -> splitting/merging + queue limits + integrity/crypto
       -> request (one or more bios)
       -> blk-mq software context -> hardware context/tag
       -> driver queue_rq()
       -> DMA map SG -> controller descriptors / PRP or SGL
       -> device completion -> unmap/sync -> request completion
       -> bio end_io -> filesystem/page-cache/direct-I/O completion
```

Keep units distinct: filesystem blocks, 512-byte sectors, bytes, bio_vec entries, mapped SG entries, NVMe PRP pages, logical blocks and hardware commands are not interchangeable. Queue limits may split a bio/request; DMA mapping may merge or split segments.

## Core objects and lifecycle

- `struct bio`: operation/flags, starting sector, size, iterator and vector segments; bios can be split/chained and complete asynchronously.
- `struct bio_vec`: page/folio-backed segment, offset and length. It is not a DMA address.
- `struct request`: dispatch object containing one or more bios and driver command state.
- `struct request_queue`: limits, operations, blk-mq tag-set association and lifecycle state.
- `struct blk_mq_tag_set`: queue depth, hardware queue count, tag maps and driver callbacks.
- `struct blk_mq_hw_ctx`: software representation of a hardware dispatch queue; its lifetime must be synchronized with tag-set membership and quiesce operations.

Typical driver path: initialize tag set and queue limits; register disk; blk-mq forms/dispatches requests; `queue_rq()` prepares command/DMA; driver rings doorbell; IRQ/poll completion identifies request; driver ends it exactly once; block core completes bios and releases tag. Check exact callback semantics in the target release. `BLK_STS_RESOURCE` is retry/backpressure, not a completed I/O error; do not keep ownership of a request after returning it to blk-mq.

## API and call-path walkthrough

1. **Disk setup:** NVMe initializes controller/namespace state, tag set, limits and gendisk. Sources: [blk-mq.c](https://github.com/torvalds/linux/blob/v7.4-rc5/block/blk-mq.c), [blk-mq-tag.c](https://github.com/torvalds/linux/blob/v7.4-rc5/block/blk-mq-tag.c), [NVMe core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/core.c), [NVMe PCI](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/pci.c).
2. **Bio submission:** filesystem/block API submits bios; core validates, splits and may merge compatible operations. See [blk-core.c](https://github.com/torvalds/linux/blob/v7.4-rc5/block/blk-core.c) and [bio.c](https://github.com/torvalds/linux/blob/v7.4-rc5/block/bio.c).
3. **Dispatch:** blk-mq selects hctx/tag, applies scheduler/dispatch policy and calls driver queue_rq through release-specific ops.
4. **DMA:** build SG from request payload; map using correct DMA device/direction; obey max segment size/boundary and mapped-entry count. NVMe PCI uses PRP or SGL according to capability and geometry.
5. **Completion:** validate status, release command resources and end request exactly once. Do not reuse request/tag/DMA memory before completion or proven abort/reset/quiesce.
6. **Timeout/reset:** abort/reset logic must stop dispatch, synchronize IRQ/poll/work, quiesce queues and prove DMA stopped before freeing command memory.

## Queue limits and PRP geometry

Limits include logical/physical block size, max sectors/bytes, max segments, segment boundary, DMA alignment, discard and write-zeroes limits. They are promises to upper layers. Advertising a transfer larger than descriptor construction can represent is memory corruption, not just poor performance.

A 4 KiB PRP-list page has 512 8-byte slots. If the final slot is used for a chain pointer, only 511 data PRPs fit that page. PRP1 may cover a partial first page, so the subsequent-page count depends on the initial offset. A nominal 2 MiB cap can therefore be unsafe for a non-page-aligned start. The real [mpt3sas fix dd6ff53a](https://github.com/torvalds/linux/commit/dd6ff53a2706628cdd08edb202e36153de22fec9) documents a PRP-list overrun and limits the transfer to 511 NVMe pages. Do not transplant that numeric limit to unrelated hardware: calculate for the exact descriptor format.

## Flush, FUA and durability

- **Flush** orders earlier writes to nonvolatile media according to device/protocol guarantees. Filesystem journaling/CoW may require preflush and/or postflush.
- **FUA** requests that this write reach nonvolatile media before completion, where supported. It does not replace every filesystem ordering requirement.
- Volatile device cache, controller firmware and power-loss protection affect guarantees. write() completion, request completion, flush completion and transaction durability are different events.
- Inspect `REQ_PREFLUSH`, `REQ_FUA`, queue write-cache properties and NVMe command flags. A software flag alone does not prove power-loss safety.

## NVMe specifics

NVMe has admin and I/O submission/completion queues. Host software posts SQ commands, rings doorbells and consumes CQEs; phase tags distinguish fresh completions. PCIe DMA transfers data through PRP or SGL descriptors. MSI/MSI-X or polling delivers completions. Fabrics/multipath adds controller/path state, ANA and transport recovery; TCP/RDMA data movement and lifetimes differ from PCIe.

Pinned sources: [NVMe host core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/core.c), [PCI driver](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/pci.c), [protocol header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/nvme.h), [blk-mq docs](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/blk-mq.rst), [writeback cache control](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/writeback_cache_control.rst), [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst).

## Concurrency, lifetime and error handling

- Timeout, normal IRQ and reset paths must coordinate single completion.
- Freeze/quiesce prevents new dispatch while reset/removal changes hctx/tag-set state. RCU protects only objects in its lifetime contract; it does not automatically retain nested hctx allocations.
- DMA mapping remains live until completion or hardware is proven unable to access it. A software timeout does not stop bus mastering.
- Namespace removal can race reset/unquiesce. Queue membership, hctx release and tag-set walks require matching synchronization.
- Unwind partial SG maps, PRP pages, tags, requests, namespace objects, IRQs and PM references in reverse acquisition order.
- PCIe AER/surprise removal: block new I/O; freeze/quiesce; mask/synchronize IRQs; stop/reset hardware and prove DMA idle; fail/complete outstanding requests; unmap/free; then release namespace/controller state.

## Source archaeology

- [blk-mq queue-removal quiesce-lock fix 495f22c5](https://github.com/torvalds/linux/commit/495f22c5a99ac38e527294cdc4f3972718b9bee0): its commit message gives a reset-vs-namespace-removal interleaving. unquiesce can see a queue while removal frees nested hctx state; RCU retaining request_queue is insufficient. The fix takes quiesce_lock during tag-set removal. KASAN UAF was reported on PREEMPT_RT; the message describes deterministic hypervisor reproduction.
- [mpt3sas PRP bound fix dd6ff53a](https://github.com/torvalds/linux/commit/dd6ff53a2706628cdd08edb202e36153de22fec9): arm64/SMMUv3 KASAN evidence shows why first-page offset and chain-pointer slots matter.
- [Block/NVMe merge a904dcf3](https://github.com/torvalds/linux/commit/a904dcf3fdf29cdac99ea354789bc5c82df0d5ad): maintainer pull describes NVMe/TLS callback lifetime, subsystem-lock deadlock, gendisk leak, ANA teardown, queue-binding rollback and target-file range/short-I/O fixes.
- [SCSI/RPMB lifecycle fix 4f069ab1](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8): separates RPMB child-device lifetime from devres and serializes request/teardown. Device-managed resources do not automatically match independently published child lifetimes.

These are documented commit facts; release-tag source behavior must be rechecked for the target kernel. No proprietary controller history is inferred.

## Debugging scenarios

1. **I/O stalls at queue depth:** inspect `/sys/block/<dev>/inflight`, iostat, block tracepoints, hctx/tag exhaustion, resource returns, completion IRQs and timeout work.
2. **KASAN UAF during reset/removal:** correlate reset worker, namespace removal, tag-set list, quiesce lock and hctx release; draw the two-task interleaving.
3. **IOMMU fault near transfer end:** inspect mapped SG count/length, PRP chain slot, first-page offset, max transfer, DMA mask and IOVA length.
4. **fsync reports I/O error:** inspect bio/request status, preflush/FUA propagation, volatile cache, NVMe status, reset and delayed writeback error propagation.
5. **Audio recording glitches during storage load:** separate real-time PCM/DMA period deadline from writeback latency; inspect queue latency, throttling, IRQ affinity, power and interconnect votes. Block completion does not normally schedule PCM periods.

## Runnable lab

See [lesson-30-block-lab](lesson-30-block-lab/README.md). The C11 model checks bio segment accounting, queue limits, bounded ring backpressure/completion, LBA overflow and flush/FUA intent. It is not a blk-mq/NVMe emulator.

```sh
cd lesson-30-block-lab
make clean all
./blk_model
make sanitize
```

Expected: `SUMMARY: 7 checks, 0 failures`. Host validation is in validation.log; no kernel/device test is implied.

## Exercises

- **Beginner:** draw bio → request → hctx → driver → completion and label ownership.
- **Intermediate:** calculate PRP-list capacity for different first-page offsets.
- **Intermediate:** explain preflush/FUA and directory fsync in a durable filesystem transaction.
- **Advanced:** inspect NVMe queue_rq/completion in v7.4-rc5 and annotate DMA map/unmap, PRP/SGL, tag and status.
- **Staff:** design PCIe AER recovery while reset races namespace removal and queue unquiesce on PREEMPT_RT. Supply lock order, single-completion proof, DMA-stop proof and fault-injection matrix.

## References

- [blk-mq documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/blk-mq.rst)
- [Block layer core, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/block)
- [NVMe host driver, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/nvme/host)
- [DMA API HOWTO, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst)
- [Block writeback cache control, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/writeback_cache_control.rst)
