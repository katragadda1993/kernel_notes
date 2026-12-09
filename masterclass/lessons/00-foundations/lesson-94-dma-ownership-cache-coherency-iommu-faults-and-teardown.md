
# Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown

**Track:** systems foundations → device-driver engineering → silicon integration  
**Level:** advanced / senior engineer · **Study time:** 160–200 minutes  
**Pinned source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364).

> **Core proof obligation:** do not free, reuse, unmap or repurpose DMA-visible memory until every device-side access has ended and the mapping is retired according to the DMA API.

## 1. Learning objectives

You will learn to:
1. Distinguish CPU virtual, CPU physical, DMA/bus and IOVA addresses.
2. Choose coherent allocation versus streaming mapping and pair map/sync/unmap correctly.
3. Explain cache ownership and why DMA barriers are not cache maintenance.
4. Publish descriptors with correct device-defined ownership and ordering.
5. Triage IOMMU faults using requester, domain, IOVA and request-generation evidence.
6. Prove safe stop, reset, hot-unplug and teardown before freeing DMA-visible memory.
7. Apply the same invariants to PCIe/NVMe, cyclic audio DMA, DSP shared memory and firmware IPC.
8. Validate with DMA API debugging, IOMMU logs, tracing, KASAN/KCSAN, KUnit and stress tests.

## 2. Engineering motivation and documented contract

DMA lets peripherals access memory without CPU copying every byte. It is essential for high-rate audio capture, networking, NVMe and DSP pipelines. But a CPU pointer is not a device address, and CPU caches may not automatically agree with a non-coherent device.

The Linux DMA API abstracts architecture-specific addressing and cache-maintenance details behind a device-scoped contract. Drivers must use the device DMA mask and mapping APIs rather than deriving a bus address from a physical address or casting a pointer. An IOMMU can translate a device-visible IOVA to backing pages and enforce isolation.

**Documented contract:** the pinned DMA API and DMA API HOWTO define coherent and streaming mappings, direction, synchronization and mapping lifetime.

**Observed source behavior:** mapping operations are associated with struct device and return dma_addr_t. The returned address is programmed into hardware. Mapping failure is tested with dma_mapping_error(dev, dma).

**Engineering interpretation:** a DMA mapping is both a resource and an ownership protocol—not merely an address conversion.

## 3. Address spaces and data path

~~~text
CPU virtual address
      | CPU page tables / allocator
      v
CPU physical pages
      | DMA API mapping
      v
DMA address / IOVA ------------------+
      |                              |
      v                              v
PCIe requester / SoC DMA master   IOMMU page tables
      |                              |
      +--------- bus transaction ----+
                     |
                     v
               backing memory
~~~

Never assume these addresses are numerically equal. An IOMMU may allocate an unrelated IOVA; a bus may have offsets or restricted DMA windows. dma_addr_t is an opaque device address.

Configure the device DMA mask using the appropriate DMA mask API before allocating/mapping. If the device cannot address all RAM, bounce buffering may be used where supported; this affects performance but does not excuse incorrect masks.

## 4. Coherent versus streaming DMA

**Coherent allocation:** use dma_alloc_coherent() for long-lived control structures or rings requiring shared visibility. Coherent does not mean unordered: descriptor fields still need DMA barriers before ownership handoff and after completion observation.

**Streaming mapping:** use dma_map_single()/dma_map_page() for payloads whose ownership moves between CPU and device. Direction:
- DMA_TO_DEVICE: device reads memory.
- DMA_FROM_DEVICE: device writes memory.
- DMA_BIDIRECTIONAL: both; only when genuinely required.

For a persistently mapped streaming buffer, call dma_sync_single_for_device() before device ownership and dma_sync_single_for_cpu() before CPU access, with the correct direction. Unmap only when mapping lifetime ends. Never sync after unmap or unmap twice.

| Design | Strength | Cost / risk |
|---|---|---|
| Coherent ring | Shared control state; no streaming sync calls | Still needs ordering; can be costly for large payloads |
| Streaming payload | Architecture-specific cache handling | Direction and sync pairing must be exact |
| Coherent everything | Simple ownership mental model | Can waste bandwidth/memory and hide poor batching |
| Map/unmap each transfer | Clear short lifetime | Mapping overhead and IOVA churn |
| Persistent map + sync | Amortizes map cost | More complex ownership and teardown |

Do not replace streaming mappings with coherent allocations just to silence corruption. Prove the access pattern and measure.

## 5. Descriptor ownership and ordering

A generic ring protocol:
1. CPU owns a free descriptor.
2. CPU fills address, length, flags and request cookie.
3. CPU executes the required DMA write barrier.
4. CPU publishes device ownership or rings the doorbell.
5. Device consumes descriptor and transfers data.
6. Device writes completion status and changes ownership.
7. CPU observes completion, applies required DMA read barrier, then reads dependent fields.
8. CPU reuses the slot only after the device contract proves it is no longer in use.

Illustrative pseudocode (device-specific bits and MMIO sequencing must come from the hardware specification):

~~~c
desc->addr = cpu_to_le64(dma_addr);
desc->len = cpu_to_le32(len);
desc->cookie = cpu_to_le32(cookie);
dma_wmb();
WRITE_ONCE(desc->flags, cpu_to_le32(DESC_OWNED_BY_DEVICE));

if (!(le32_to_cpu(READ_ONCE(desc->flags)) & DESC_OWNED_BY_DEVICE)) {
        dma_rmb();
        status = le32_to_cpu(desc->status);
        cookie = le32_to_cpu(desc->cookie);
}
~~~

This is a protocol sketch, not drop-in code. Some devices require an MMIO doorbell after publication; use the correct readl()/writel() or ordered variants and device-specific flush/readback rules. dma_wmb() orders DMA-visible memory operations; it does not flush a streaming cache mapping and does not order every MMIO transaction.

**Failure-first:** if ownership becomes visible before address/length, hardware can consume a partially initialized descriptor. If CPU reads completion fields before ordering is established, stale data may be processed. If a slot is reused before old completion is impossible, stale completion can corrupt the new request.

## 6. API and call-path walkthrough

### Streaming payload

~~~c
dma_addr_t dma;

dma = dma_map_single(dev, buf, len, DMA_FROM_DEVICE);
if (dma_mapping_error(dev, dma))
        return -EIO;

/* Program dma, not buf, into the device descriptor. */
~~~

The mapping layer may allocate an IOMMU IOVA, perform cache maintenance, use a bounce buffer or provide a direct mapping depending on platform configuration.

After the device has completed and stopped writing:

~~~c
dma_unmap_single(dev, dma, len, DMA_FROM_DEVICE);
~~~

For a persistent mapping, synchronize for CPU before reading device-written data and synchronize for device before returning ownership. Pair device, address, size and direction.

### Coherent ring

~~~c
ring = dma_alloc_coherent(dev, bytes, &ring_dma, GFP_KERNEL);
if (!ring)
        return -ENOMEM;
/* Hardware gets ring_dma; CPU accesses ring. */
...
dma_free_coherent(dev, bytes, ring, ring_dma);
~~~

Do not free the ring until DMA is quiesced. dma_free_coherent() is not a device-stop operation.

### Scatter-gather

Use dma_map_sg() and its returned mapped segment count to program hardware. The DMA layer may merge input entries. Unmap using the original scatterlist and original input nents as required by the API contract; do not confuse mapped segment count with original nents.

### IOMMU

The IOMMU translates IOVA to physical backing pages and can report faults for unmapped or permission-invalid accesses. Correlate fault records with requester ID/device, domain, IOVA, access type, PASID where relevant, queue/request ID, reset generation and timestamp. A fault after unmap can mean late device transaction, stale descriptor, wrong length, reset sequencing or ATS/invalidation interaction—not automatically random memory corruption.

## 7. Teardown is a proof, not a cleanup list

~~~text
RUNNING
  -> STOP_SUBMISSIONS
  -> MARK_STOPPING + increment generation
  -> MASK device interrupt source (if protocol permits)
  -> stop queue / device-specific abort
  -> wait for documented DMA-idle or reset completion
  -> synchronize IRQ handlers
  -> drain completion/deferred work
  -> unmap streaming buffers / free coherent rings
  -> release IOMMU and software references
  -> DEAD
~~~

The exact order is hardware-specific. Some devices need interrupts enabled while stop completes; some reset flows require function-level reset or bus-master disable. Do not copy a generic sequence blindly. Read the device specification and subsystem driver.

free_irq()/synchronize_irq() prevents handler concurrency after the relevant synchronization point; it does not prove the device stopped DMA. Work cancellation does not terminate hardware transactions. Clearing bus mastering is not universally equivalent to draining already-issued transactions.

**Lifetime invariant:** no DMA-visible allocation is freed or reused until hardware quiescence is established, interrupt/deferred paths are drained, and mappings are retired.

## 8. Non-obvious engineering challenges

### A. Reset races with completion and tag reuse
A reset can race an IRQ that already read a completion entry. Stop submissions, use generation/request identity, serialize queue state and define when old completions become impossible. A generation check protects software from stale completions; it does not stop DMA writes into old memory.

### B. Non-coherent cache and partial ownership
CPU and device must not concurrently own a streaming buffer. Cache-line granularity can make adjacent data unsafe on some architectures. Avoid sharing cache lines between independently owned objects; obey mapping/sync API constraints. Do not assume all platforms are coherent.

### C. IOMMU fault during power transition
Runtime suspend may power down a device/IOMMU path while a transaction or invalidation is pending. Coordinate PM references, queue stop, interrupt routing and domain lifetime. A PM usage count alone does not prove outstanding transactions drained.

### D. Firmware/DSP shared memory
A DSP may continue writing after host timeout. Timeout means the host stopped waiting, not that firmware stopped. Require protocol-level stop/cancel acknowledgement, reset isolation or a documented retention strategy before reuse.

## 9. Hardware integration examples

**DMIC → DMA → ALSA:** cyclic periods require distinguishing period completion from whole-buffer termination. ALSA period notification does not mean the whole ring is safe to reuse. On stop, coordinate DMA halt, IRQ synchronization and PCM buffer lifetime. A late IRQ after hw_free can access retired state.

**PCIe/NVMe:** descriptor and completion rings often use coherent memory; payloads use streaming mappings or block-layer DMA mapping. MSI-X affinity does not change DMA ownership. During reset, abort/drain commands and prevent tag reuse until old completion/DMA is impossible.

**DSP/remoteproc:** shared memory mapping and cache behavior follow the platform's remoteproc contract. RPMsg timeout is not firmware quiescence. Use request IDs and boot generations; after crash, fence the old generation and preserve buffers until remote stop/reset is confirmed.

**SoC interconnect:** bandwidth/QoS affects latency but does not replace mapping correctness. Correlate master ID, address, firewall/security and IOMMU event before changing masks or cache behavior.

## 10. Runnable labs

### Lab 1 — Inspect API and architecture hooks

On a v7.4-rc6 source checkout:

~~~bash
git checkout v7.4-rc6
git rev-parse HEAD
grep -n "dma_map_single\|dma_sync_single_for_cpu\|dma_unmap_single" include/linux/dma-mapping.h
grep -n "dma_wmb\|dma_rmb" include/linux/dma-mapping.h include/asm-generic/barrier.h
grep -n "dma_alloc_coherent" Documentation/core-api/dma-api.rst
~~~

Expected: checkout prints the v7.4-rc6 commit; grep prints declarations/documentation locations. Line numbers vary and are not asserted.

### Lab 2 — DMA API debug on a disposable test kernel

Enable the relevant DMA API debugging configuration supported by the target kernel, then:

~~~bash
zcat /proc/config.gz 2>/dev/null | grep -E 'DMA_API_DEBUG|IOMMU'
dmesg -T | grep -Ei 'DMA-API|IOMMU|DMAR|SMMU'
~~~

Expected: config lines if /proc/config.gz is enabled and any existing boot-time DMA/IOMMU messages. Empty grep does not prove correctness. Never corrupt DMA addresses on production hardware.

### Lab 3 — IOMMU fault triage

For a safely reproducible fault, capture full kernel log, device BDF/requester ID, IOVA, read/write direction, domain/PASID, queue/request ID and reset generation. Compare IOVA with active mappings and descriptors. Reproduce with one queue and bounded workload before increasing concurrency.

### Lab 4 — Descriptor ordering model

Write a userspace C11 producer/consumer model to demonstrate that CPU atomics model CPU threads, not a DMA device or non-coherent cache. Document what it cannot prove: DMA mapping, architecture cache maintenance, MMIO ordering and hardware quiescence. Do not present userspace output as DMA validation.

**No lab is claimed to have been executed.** Expected output is guidance, not observed evidence.

## 11. Debugging playbook

| Symptom | Hypotheses | Evidence |
|---|---|---|
| IOMMU page fault | Wrong DMA address, stale descriptor, early unmap, wrong requester/domain | IOVA, RID, active maps, reset generation |
| Corruption only on non-coherent SoC | Missing sync, wrong direction, cache-line sharing, ordering | DMA API debug, ownership timeline |
| Works without IOMMU | Address truncation, IOVA lifetime, domain attach/invalidation | DMA mask, map/unmap, IOMMU logs |
| Rare corruption after reset | Late DMA/completion, tag reuse, incomplete reset | generation, hardware idle proof, IRQ/work trace |
| Audio clicks/xruns | Period accounting, lost IRQ, cache sync, ring ownership | ALSA trace, DMA residue, period sequence |
| Firmware crash then stale data | Timeout treated as stop, old generation, cache issue | remoteproc state, request ID, reset acknowledgement |

Common mistakes: programming CPU pointers into descriptors; ignoring dma_mapping_error(); wrong direction; sync after unmap; confusing dma_wmb() with cache maintenance; assuming coherent means ordered; using mapped SG count for unmap; freeing immediately after masking IRQs; assuming no IOMMU fault proves valid DMA; assuming timeout or runtime suspend stops bus mastering.

## 12. Observability and validation

- **dma-api-debug:** catches several API misuse patterns, not device protocol correctness.
- **IOMMU fault reporting:** preserve the full fault record and correlate with queue ownership.
- **Tracepoints/ftrace:** correlate map/unmap, submit/complete, IRQ, reset, PM and request generation. Keep trace overhead bounded.
- **KASAN:** CPU-side use-after-free/out-of-bounds; not arbitrary device writes.
- **KCSAN:** sampled CPU data races; it does not model a DMA engine as a C thread.
- **KUnit:** test state machine, map-failure unwind, generation mismatch, timeout and queue ownership.
- **kselftest/integration:** stress queue saturation, reset with outstanding requests, hot-unplug, suspend/resume and repeated open/close.
- **Fault injection:** allocation/map failure, firmware timeout, lost completion, delayed stop acknowledgement, reset at each transition and IOMMU fault where safe.

Validation matrix: coherent and non-coherent platforms where available; IOMMU on/off; supported DMA masks; single/multi-queue; reset during active DMA; runtime/system PM; hot-unplug; firmware crash. Mark untested cells explicitly.

## 13. Exercises

**Beginner:** Explain why virt_to_phys() is not a portable replacement for dma_map_single(). Which address is programmed into hardware?

**Intermediate:** A DMA_FROM_DEVICE buffer is mapped once and reused for 100 transfers. Draw the ownership timeline and place sync/unmap operations. What prevents CPU access during device ownership?

**Advanced:** Design a PCIe queue reset protocol: stop submissions, abort, hardware-idle evidence, IRQ synchronization, completion draining, generation validation, unmap and timeout behavior.

**Staff:** A DSP uses shared buffers through an IOMMU; firmware crashes while runtime suspend begins. Compare reset-before-unmap, retain-memory-until-remote-stop, and IOMMU isolation/domain teardown. Discuss guarantees, limitations, deadlock, memory pressure and recovery latency.

## 14. Pinned upstream source references

- [DMA API documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA mapping declarations](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dma-mapping.h)
- [DMA barriers](https://github.com/torvalds/linux/blob/v7.4-rc6/include/asm-generic/barrier.h)
- [DMA/IOMMU implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/iommu)
- [PCI MSI implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci/msi)
- [ALSA PCM core](https://github.com/torvalds/linux/tree/v7.4-rc6/sound/core/pcm)
- [Remoteproc framework](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/remoteproc)

Source archaeology rule: inspect the tagged source, commit history and maintainer documentation before attributing motivation. No proprietary silicon history is inferred. Separate documented DMA API guarantees, observed code sequencing and hypothetical recovery proposals.

## 15. Completion gate

Submit an address-space diagram, coherent/streaming decision table, descriptor ownership timeline, map/sync/unmap accounting, IOMMU fault triage record, reset/teardown state machine, test matrix and exact commands/output from your own environment. The review must show why hardware can no longer access memory before it is freed.

**Next:** Lesson 95 — PCIe DMA queues, MSI-X completion, reset recovery and IOMMU isolation as a full driver case study.
