# Lesson 14 — DMA API and IOMMU: Coherent vs Streaming Mapping, SG, SWIOTLB, Cache Ownership and DMAengine

**Duration:** 60 minutes  
**Pinned source baseline:** Linux **v7.4-rc5** (published 2026-11-29)  
**Prerequisites:** Lessons 06–08 and 10–13: allocation, lifetime, synchronization, VM, page allocator, NUMA/CMA and DMA constraints.

> **Core rule:** A CPU pointer is not a device address. Program the device with the DMA address returned by the DMA API, and keep that mapping alive until the device can no longer access it.

## 60-minute agenda

| Time | Topic |
|---|---|
| 00–05 | Recap, objectives and address domains |
| 05–15 | DMA masks; coherent versus streaming mappings |
| 15–27 | Cache ownership, barriers and scatter-gather invariants |
| 27–39 | IOMMU, IOVA, SWIOTLB and failure analysis |
| 39–49 | DMAengine client, cyclic audio and teardown |
| 49–55 | Debugging matrix and worked bandwidth example |
| 55–60 | Exercises and knowledge check |

## 1. Learning objectives

By the end, you should be able to:

1. Distinguish CPU virtual, CPU physical, bus/DMA and IOVA addresses.
2. Select coherent memory for control structures and streaming mappings for payloads.
3. Set/check DMA masks and segment constraints before programming hardware.
4. Pair mapping, synchronization and unmapping APIs correctly.
5. Explain why the mapped SG count is used for descriptors but the original count is used for unmap/sync.
6. Separate cache ownership from memory ordering.
7. Explain IOMMU translation and SWIOTLB bounce buffering without hard-coding either backend into a driver.
8. Trace a DMAengine client through channel request, prepare, submit, issue, completion and safe termination.
9. Debug address truncation, IOMMU faults, stale cache data, descriptor races and teardown use-after-free.

## 2. Address domains: four different meanings

| Address | CPU/device use | Typical type | Meaning |
|---|---|---|---|
| CPU virtual | CPU loads/stores | void pointer | Kernel mapping of RAM |
| CPU physical | CPU MMU / memory system | phys_addr_t | Physical RAM address |
| Device DMA/bus | DMA engine | dma_addr_t | Address programmed into the device |
| IOVA | IOMMU input | dma_addr_t to the driver | Device-visible address translated to physical pages |

The DMA API returns a **dma_addr_t**. Do not dereference it from the CPU or assume it equals a physical address. Direct-DMA platforms may produce similar values; IOMMU systems can return an unrelated IOVA.

~~~mermaid
flowchart LR
  CPU[CPU] --> VA[CPU virtual]
  VA --> MMU[CPU page tables]
  MMU --> PA[Physical RAM]
  DEV[DMA device] --> IOVA[DMA address / IOVA]
  IOVA --> IOMMU[IOMMU]
  IOMMU --> PA
~~~

Without an IOMMU, the DMA backend may use direct mapping or host-bridge dma-ranges translation. With an IOMMU, it allocates IOVA space and installs translations. With SWIOTLB, it may use a bounce buffer and copy data. Driver code should use the same DMA API in all cases.

**Never substitute virt_to_phys(), page_to_phys() or a cast of a CPU pointer for a DMA mapping.** Never truncate a 64-bit DMA address to fit a 32-bit register. Configure a supported mask or reject the device configuration.

### 2.1 DMA masks and segment limits

For a 32-bit DMA engine:

~~~c
ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
if (ret)
    return dev_err_probe(dev, ret, "32-bit DMA unavailable\n");
~~~

Set masks before allocating or mapping. A 64-bit PCI BAR does not imply 64-bit device-to-RAM DMA capability; BAR addressing and DMA addressing are separate contracts.

Record the device's DMA mask, dma_max_mapping_size(), dma_max_opt_mapping_size(), maximum segment size, segment boundary, descriptor address width, alignment, burst and transfer-width requirements. A DMA API mapping cannot override the descriptor format or limits of the hardware.

### 2.2 MMIO resources are not RAM buffers

dma_map_resource()/dma_unmap_resource() map a device MMIO resource into a DMA address space when a supported device-to-device DMA operation needs it. They are not for RAM buffers. Do not call dma_map_single() on an ioremap() pointer.

For a conventional DMAengine slave transfer, the client supplies the peripheral FIFO bus address and bus width/burst in dma_slave_config, while mapping the RAM payload with the DMA device associated with the channel.

## 3. Coherent and streaming DMA

### 3.1 Coherent memory: descriptor rings and control structures

Use coherent DMA memory for structures the CPU and device may inspect/update concurrently: descriptor rings, queue control blocks and mailboxes.

~~~c
void *cpu_ring;
dma_addr_t dma_ring;

cpu_ring = dma_alloc_coherent(dev, ring_bytes, &dma_ring, GFP_KERNEL);
if (!cpu_ring)
    return -ENOMEM;

/* Program hardware with dma_ring, not virt_to_phys(cpu_ring). */
writel(lower_32_bits(dma_ring), regs + RING_BASE_LO);
writel(upper_32_bits(dma_ring), regs + RING_BASE_HI);

/* Only after hardware is stopped and cannot fetch descriptors. */
dma_free_coherent(dev, ring_bytes, cpu_ring, dma_ring);
~~~

The CPU pointer and DMA handle are a pair. Free with the same device, size, pointer and handle. Coherent allocations can be expensive; dma_pool is useful for many small, aligned descriptors.

**Coherent does not mean ordered.** Cache coherency and ordering are different. Publish descriptor fields before an ownership bit/doorbell:

~~~c
WRITE_ONCE(desc->addr, cpu_to_le64(payload_dma));
WRITE_ONCE(desc->len, cpu_to_le32(payload_len));
dma_wmb();
WRITE_ONCE(desc->flags, cpu_to_le32(DESC_OWNED_BY_DEVICE));
writel(queue_tail, regs + QUEUE_DOORBELL);
~~~

On completion, read the ownership/status field first, then order subsequent device-written fields:

~~~c
u32 flags = le32_to_cpu(READ_ONCE(desc->flags));

if (!(flags & DESC_OWNED_BY_DEVICE)) {
    dma_rmb();
    status = le32_to_cpu(READ_ONCE(desc->status));
}
~~~

This illustrates ordering only; descriptor layout and MMIO sequencing are hardware-specific. A lock between CPU threads does not flush a non-coherent DMA cache or stop a bus master.

### 3.2 Streaming mappings: payload ownership transfer

| DMA API direction | Data flow | CPU rule while device owns the buffer |
|---|---|---|
| DMA_TO_DEVICE | RAM → device | Finish CPU writes before handoff; do not modify while device reads |
| DMA_FROM_DEVICE | device → RAM | Do not read data being written; sync for CPU before consuming on non-coherent paths |
| DMA_BIDIRECTIONAL | both directions | Use only if both sides may read/write; follow both ownership handoffs |

~~~c
dma_addr_t dma;

dma = dma_map_single(dev, buffer, len, DMA_TO_DEVICE);
if (dma_mapping_error(dev, dma))
    return -EIO;

program_device_dma(dma, len);
wait_for_dma_completion();

/* Only after hardware can no longer access the buffer. */
dma_unmap_single(dev, dma, len, DMA_TO_DEVICE);
~~~

The buffer must be suitable for single-buffer DMA (for example, kmalloc memory). A virtually contiguous vmalloc() range is not necessarily physically contiguous; use page/SG APIs for non-contiguous memory.

If a streaming mapping is reused and the CPU touches it between transfers, use the matching dma_sync_single_for_cpu() and dma_sync_single_for_device() calls. For SG mappings use the SG sync APIs. Keep the mapping alive and obey the ownership cycle on every handoff.

### 3.3 Do not confuse synchronization mechanisms

- dma_sync_*(): cache/ownership transition for a streaming mapping.
- dma_wmb()/dma_rmb(): ordering of accesses to device-visible memory.
- readl()/writel(): MMIO accessors with architecture-defined I/O semantics.
- A lock: serializes CPU threads; it does not itself perform DMA cache maintenance.

v7.4-rc5 also documents dma_alloc_noncontiguous() for non-coherent allocations represented by an sg_table whose DMA view is one mapped segment. Use dma_sync_sgtable_for_device()/for_cpu() as required. It is not interchangeable with dma_alloc_coherent(). Optional IOVA-oriented helpers such as dma_iova_try_alloc() and dma_iova_link() are advanced APIs; most drivers should use the ordinary mapping APIs unless profiling and the device contract justify extra state.

## 4. Scatter-gather: original entries versus mapped segments

The input scatterlist describes memory fragments. The DMA backend may merge entries into fewer DMA segments. Program hardware from sg_dma_address() and sg_dma_len() after mapping:

~~~c
int orig_nents = sgt->orig_nents;
int mapped_nents;
struct scatterlist *sg;
int i;

mapped_nents = dma_map_sg(dev, sgt->sgl, orig_nents, DMA_TO_DEVICE);
if (!mapped_nents)
    return -EIO;

for_each_sg(sgt->sgl, sg, mapped_nents, i) {
    hw_desc[i].addr = cpu_to_le64(sg_dma_address(sg));
    hw_desc[i].len  = cpu_to_le32(sg_dma_len(sg));
}

/* After device completion and after DMA has stopped: */
dma_unmap_sg(dev, sgt->sgl, orig_nents, DMA_TO_DEVICE);
~~~

**Invariant:**

- mapped_nents walks/programs the device DMA segments;
- orig_nents is passed to dma_unmap_sg() and dma_sync_sg_for_cpu/device().

Do not map an already mapped SG list again. Do not program hardware using sg->length/offset instead of the mapped DMA address/length. The returned count may be smaller than or equal to the original count.

## 5. IOMMU and SWIOTLB solve different constraints

### 5.1 IOMMU translation

An IOMMU maps a device-visible IOVA to physical pages. It can provide a contiguous device-visible range backed by scattered physical pages. It does **not** make physical pages contiguous and does **not** automatically make CPU caches coherent.

Typical path:

~~~text
driver -> dma_map_single()/dma_map_sg()
       -> generic DMA mapping layer
       -> direct backend OR IOMMU DMA backend OR SWIOTLB
       -> return dma_addr_t to driver
device -> DMA address/IOVA -> IOMMU -> physical RAM
~~~

Use the generic DMA API; do not branch on an assumed backend. IOMMU isolation depends on the domain, requester/stream ID, mapping lifetime, invalidation and device trust model. Unmap only after the device cannot issue further accesses. A stale descriptor or bus master still running after unmap can cause faults or access a subsequently reused IOVA.

**IOMMU fault triage:** capture device/BDF, domain, DMA address, length, direction, requester ID, access type and fault address. Check the DMA mask, register width, correct struct device used for mapping, SG offsets/lengths, mapping lifetime and whether descriptor prefetch/bus mastering was stopped before unmap.

### 5.2 SWIOTLB bounce buffering

SWIOTLB is a DMA-layer bounce-buffer pool. The DMA backend uses it when a device cannot safely access original memory directly or policy requires an intermediate buffer. The device DMA targets the bounce buffer; the kernel copies data between it and the original buffer during map/sync/unmap.

Common cases include limited DMA addressing (such as a 32-bit device on a system with RAM above 4 GiB), confidential-computing guests requiring shared/unencrypted bounce memory, and untrusted devices where IOMMU granularity could expose unrelated bytes sharing a page/granule.

Drivers do not call SWIOTLB internals. They set correct device DMA attributes and use dma_map_*, dma_unmap_* and dma_sync_*.

Trade-offs: extra CPU copies, memory bandwidth and finite pool capacity. A “SWIOTLB buffer is full” diagnostic requires checking maximum mapping size, concurrent mapped bytes and pool configuration. Do not treat SWIOTLB as a replacement for DMA masks or correct lifetime.

## 6. DMAengine client and provider

DMAengine separates a controller provider from a peripheral client. The provider owns channels, hardware descriptors, IRQs, residue reporting and termination. The client requests a channel and describes the transfer.

~~~mermaid
sequenceDiagram
  participant C as Client
  participant F as DMAengine
  participant P as Provider
  participant H as Hardware
  C->>F: dma_request_chan(dev, "rx")
  F-->>C: dma_chan
  C->>C: dmaengine_get_dma_device(chan)
  C->>C: dma_map_sg(dma_dev, orig_nents, DMA_FROM_DEVICE)
  C->>F: slave_config + prep_slave_sg(mapped_nents)
  C->>F: dmaengine_submit(desc)
  C->>F: dma_async_issue_pending(chan)
  F->>P: start descriptor
  P->>H: DMA transaction
  H-->>P: completion status/IRQ
  P-->>C: callback
  C->>C: consume data; unmap with orig_nents
~~~

The v7.4-rc5 API distinction matters:

- DMA mapping APIs use enum dma_data_direction: DMA_TO_DEVICE, DMA_FROM_DEVICE, DMA_BIDIRECTIONAL.
- DMAengine prep APIs use enum dma_transfer_direction: DMA_MEM_TO_DEV, DMA_DEV_TO_MEM, DMA_MEM_TO_MEM.
- For receive, map RAM with DMA_FROM_DEVICE and prepare the slave transfer with DMA_DEV_TO_MEM. For transmit, use DMA_TO_DEVICE and DMA_MEM_TO_DEV.
- dmaengine_get_dma_device(chan) returns the device to use for DMA mapping. In v7.4-rc5 it selects the per-channel device when chan_dma_dev is set; otherwise it returns the provider device. Do not blindly map with the peripheral's dev or chan->device->dev.
- dmaengine_prep_slave_sg() receives mapped_nents. dma_unmap_sg() still receives orig_nents.
- Some providers hold a spinlock from successful prep until submit, so keep descriptor preparation, callback assignment and dmaengine_submit() closely paired; do not sleep or perform unrelated work in between. After dmaengine_submit(), the descriptor belongs to the provider and the client must treat its descriptor pointer as invalid.
- dmaengine_submit() queues a descriptor and returns a cookie; dma_async_issue_pending() starts pending work.
- Completion callbacks run in the documented DMAengine tasklet context; keep them short and non-sleeping. Slave/cyclic callbacks may prepare/submit the next transaction or request dmaengine_terminate_async(), so providers must drop their internal locks before invoking callbacks.

Receive example (illustrative driver fragment):

~~~c
struct dma_chan *chan;
struct device *dma_dev;
struct dma_async_tx_descriptor *desc;
int orig_nents = sgt->orig_nents;
int mapped_nents;
int ret;
dma_cookie_t cookie;

chan = dma_request_chan(dev, "rx");
if (IS_ERR(chan))
    return dev_err_probe(dev, PTR_ERR(chan), "no RX DMA channel\n");

dma_dev = dmaengine_get_dma_device(chan);
mapped_nents = dma_map_sg(dma_dev, sgt->sgl, orig_nents,
                          DMA_FROM_DEVICE);
if (!mapped_nents)
    goto err_release;

ret = dmaengine_slave_config(chan, &cfg);
if (ret)
    goto err_unmap;

desc = dmaengine_prep_slave_sg(chan, sgt->sgl, mapped_nents,
                               DMA_DEV_TO_MEM,
                               DMA_PREP_INTERRUPT | DMA_CTRL_ACK);
if (!desc)
    goto err_unmap;

desc->callback = rx_complete;
desc->callback_param = ctx;
cookie = dmaengine_submit(desc);
if (dma_submit_error(cookie))
    goto err_unmap;

dma_async_issue_pending(chan);
~~~

This is not a complete driver: it omits locking, timeout/recovery, callback reference management and the full unwind path. Keep the mapping alive until completion or termination and synchronization. Do not free callback state while a callback may still run.

### 6.1 Cyclic audio DMA

Cyclic DMA divides a ring into periods and wraps around until explicitly stopped. The CPU/DSP must finish processing a period before hardware reuses that region.

~~~c
struct device *dma_dev = dmaengine_get_dma_device(chan);
void *cpu_buf;
dma_addr_t dma_buf;
struct dma_async_tx_descriptor *desc;

cpu_buf = dma_alloc_coherent(dma_dev, buffer_bytes, &dma_buf, GFP_KERNEL);
if (!cpu_buf)
    return -ENOMEM;

desc = dmaengine_prep_dma_cyclic(chan, dma_buf, buffer_bytes,
                                 period_bytes, DMA_MEM_TO_DEV,
                                 DMA_PREP_INTERRUPT);
if (!desc)
    goto err_free;

/* Attach callback, submit and issue pending.
 * Stop and synchronize before freeing cpu_buf/dma_buf.
 */
~~~

For 48 kHz stereo in 32-bit containers:

48,000 × 2 × 4 = 384,000 bytes/s.

A 4,096-byte period is about 10.67 ms; a 16 KiB ring is about 42.67 ms. Bandwidth is modest, but FIFO deadlines, IRQ/callback latency, DSP processing and period scheduling decide whether the stream glitches.

### 6.2 Termination and lifetime

- dmaengine_terminate_sync() waits for hardware activity and running callbacks to finish. It may sleep; do not call from atomic context or from the completion callback.
- dmaengine_terminate_async() can be called from atomic context/callback, but return does not prove callbacks and hardware are fully stopped.
- After async termination, call dmaengine_synchronize() from a suitable context before freeing memory or callback state.
- Do not call dma_async_issue_pending() between terminate_async() and synchronize().
- dmaengine_terminate_all() is deprecated for new code.

Safe remove/PM sequence: block new submissions; stop the peripheral request source; terminate DMA; synchronize callbacks/IRQs/work; ensure descriptor fetch/bus mastering has stopped; unmap/free buffers; release the channel; then release client state. Apply an equivalent quiesce order to reset and runtime suspend.

## 7. Debugging scenarios

| Symptom | Likely causes | First evidence |
|---|---|---|
| Works on coherent x86, corrupts on non-coherent ARM | Missing sync, wrong direction, descriptor barrier, CPU/device race | Map/sync/unmap trace, ownership state, DMA API debug |
| Works without IOMMU, faults with IOMMU | Wrong DMA device, IOVA truncation, requester-ID mismatch, stale mapping, out-of-range access | IOMMU fault address/access/requester ID; compare returned DMA address with programmed register |
| “SWIOTLB buffer is full” | Mapping too large, too many concurrent bounce mappings, pool too small | dma_max_mapping_size(), in-flight mapped bytes, boot/config |
| Audio stops after hw_free/runtime suspend | Async terminate without synchronize, callback uses freed PCM state, FIFO request still active | RUNNING → STOPPING → QUIESCED → UNMAPPED trace |
| Corruption for selected SG counts | Wrong count for hardware/unmap, sg->length used after map, descriptor length/boundary overflow | orig_nents, mapped_nents, sg_dma_address/len, descriptor limits |

## 8. Validation matrix

| Test | Pass evidence |
|---|---|
| DMA mask | dma_set_mask_and_coherent() checked; no address truncation |
| Single mapping | Error checked; direction and matching unmap correct |
| SG mapping | Mapped count programs hardware; original count unmaps/syncs |
| Segment constraints | Every descriptor obeys max size, alignment and boundary |
| Non-coherent ownership | No CPU access while device owns the buffer; syncs paired |
| Coherent ring | Descriptor fields and ownership bit ordered with DMA barriers |
| IOMMU | IOVA programmed; injected/observed fault identifies requester/address/access |
| SWIOTLB | Restricted-mask test succeeds within pool limits |
| DMAengine | Submit/callback/terminate/restart; no callback after state release |
| Audio cyclic | Period count, pointer, XRUNs and latency meet platform target |
| Teardown/PM | No DMA after unmap/free; callbacks/IRQs synchronized before release |

## 9. Exercises

**Beginner**
1. Why must a CPU not dereference dma_addr_t?
2. Compare coherent descriptors and streaming payloads.
3. For DMA_FROM_DEVICE, when may the CPU read received data?
4. Why does a 64-bit BAR not prove 64-bit DMA capability?

**Intermediate**
1. Extend the lab to six input SG entries and four mapped segments; keep unmap count original.
2. Add a 64 KiB boundary-crossing segment and reject it.
3. Draw the ownership state transitions for a reused DMA_FROM_DEVICE mapping.
4. Explain why a DMAengine client maps with dmaengine_get_dma_device(chan).
5. Calculate bandwidth for eight 96 kHz channels in 32-bit containers and the duration of a 4 KiB period.

**Advanced**
1. Trace v7.4-rc5 kernel/dma/mapping.c to direct, IOMMU or SWIOTLB backend.
2. Build a DMAengine client on a disposable board/VM; test slave_sg and cyclic modes.
3. In a disposable instrumented kernel, deliberately pass mapped_nents to dma_unmap_sg() and observe DMA API debug; never ship the bug.
4. Prove dmaengine_synchronize() precedes freeing callback state and DMA memory.

**Staff-level design review:** design a multi-codec audio SoC with DSP, AXI DMA, a 32-bit peripheral DMA engine, IOMMU, non-coherent CPU caches and hypervisor. Document buffer types, mapping device, masks, SG limits, IOVA/SWIOTLB/CMA choices, cache ownership, descriptor ordering, callback context, latency, stop/reset/runtime-PM/remove order and how the design prevents DMA after unmap/IOVA reuse.

## 10. Knowledge check

1. Can CPU dereference dma_addr_t? **No**; it is a device-visible address.
2. What does dma_alloc_coherent() return? **CPU virtual pointer plus DMA handle.**
3. Does coherent remove barriers? **No; coherency and ordering differ.**
4. What does dma_map_sg() return? **Mapped DMA segment count.**
5. Which count goes to dma_unmap_sg()? **Original input nents.**
6. Does IOMMU make pages physically contiguous or caches coherent? **No.**
7. What is SWIOTLB? **DMA-layer bounce buffering; drivers still use normal DMA APIs.**
8. Which device maps a DMAengine client's buffer? **dmaengine_get_dma_device(chan).**
9. Can memory be freed after terminate_async()? **Not until dmaengine_synchronize() completes.**
10. Why not terminate_sync() in atomic/callback context? **It may wait/sleep and deadlock.**

## Key takeaways

- Use the DMA API; never substitute physical-address guesses.
- Set DMA masks and hardware segment limits before programming descriptors.
- Coherent control structures and streaming payloads have different contracts.
- Cache synchronization and DMA barriers solve different problems.
- SG: mapped count programs hardware; original count unmaps/syncs.
- IOMMU translates/isolates; SWIOTLB bounces; CMA provides physical contiguity. They solve different constraints.
- DMAengine clients map with the channel's DMA device.
- Stop requests, terminate, synchronize, then unmap/free.

## Source archaeology and design rationale

The DMA API HOWTO distinguishes CPU virtual, CPU physical and device bus addresses and explains that IOMMUs/host bridges may create arbitrary mappings. The generic DMA API keeps drivers bus/architecture independent.

The DMAengine provider guide records that controller drivers historically used async_tx for memory-to-memory work; as peripheral transfers became necessary, DMAengine was extended, and async_tx became a client layer on top.

**Merged mainline IOMMU case study:** [8c8611425a36](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb), merged 2026-11-27, fixes AMD Cezanne IOMMU-v2 page-table cache visibility, VeriSilicon IOMMU runtime-PM/IRQ/TLB-resume issues affecting an RK3588 AV1 decoder, and Hyper-V domain lifetime when domain deletion fails. IOMMU correctness includes page-table cache visibility, IRQ context, PM references, TLB invalidation and lifetime—not just buffer mapping.

**Proposed/review only:** [DMA channel bus and FSL eDMA per-channel IOMMU series v7](https://lists.openwall.net/linux-kernel/2026/11/16/263). The v7.4-rc5 header already has dmaengine_get_dma_device() and a chan_dma_dev selector; the broader bus/DT integration series is still review material, not a merged feature. The v7 series rationale documents that assigning dev->bus after device_register() can unbalance bus references and cause teardown UAF; it proposes registering the bus before channel-device registration. It also fixes FSL eDMA remove ordering so channel devices/IOMMU groups are released before virtual-channel cleanup. The series author reports repeated local i.MX95 bind/unbind and per-channel IOMMU tests using a local DT overlay; this is submitter-reported validation, not mainline CI. A separate [Nov-17 v6 review](https://lists.openwall.net/linux-kernel/2026/11/17/3162) discusses a struct-device/PASID-style association. Establish bus/device/IOMMU association before device_register(). Do not infer that every DMAengine channel has a separate IOMMU domain: the helper selects the per-channel device only when chan_dma_dev is set.

## References pinned to Linux v7.4-rc5

- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst)
- [SWIOTLB](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/swiotlb.rst)
- [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/client.rst)
- [DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/provider.rst)
- [DMA mapping implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/dma/mapping.c)
- [Direct DMA backend](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/dma/direct.c)
- [SWIOTLB implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/dma/swiotlb.c)
- [IOMMU DMA backend](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/iommu/dma-iommu.c)
- [DMAengine header and dmaengine_get_dma_device()](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dmaengine.h)
- [DMA mapping header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dma-mapping.h)
- [virt-dma helper](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.c)

## Lab files

See [the runnable lab directory](lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine/README.md). It is a userspace model of SG coalescing, synthetic IOVA versus physical address, DMA mask/boundary checks and CPU/device ownership. It does not execute real kernel DMA, IOMMU, SWIOTLB or DMAengine hardware.
