# Lesson 95 — PCIe DMA queues, MSI-X completion, reset recovery and IOMMU isolation

**Track:** PCIe / DMA / IOMMU / driver reliability · **Level:** advanced–staff · **Study time:** 180–220 minutes  
**Pinned source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364).

> **Proof obligation:** after reset, error recovery or removal, prove that no old PCIe transaction, interrupt, deferred completion or userspace operation can mutate a new queue generation or access retired memory.

## 1. Learning objectives

1. Trace enumeration, BAR resources, probe, bus mastering, DMA and MSI-X.
2. Distinguish CPU virtual/physical, BAR resource, MMIO mapping and DMA/IOVA addresses.
3. Design descriptor rings with explicit producer, consumer and ownership rules.
4. Explain MSI-X allocation, affinity, queue/vector mapping and interrupt moderation.
5. Integrate DMA masks and IOMMU isolation without assuming physical equals DMA.
6. Design reset/remove state machines for outstanding requests and late completions.
7. Compare FLR, secondary-bus reset, device-specific reset and AER recovery.
8. Validate invariants with tracing, fault injection, KUnit, kselftest and hardware tests.

## 2. Motivation and documented architecture

PCIe endpoints can initiate memory transactions (bus mastering); the host configures them through configuration space and BARs. High-throughput devices therefore use asynchronous queues rather than synchronous CPU-driven transfers. MSI-X permits multiple independently routed interrupt vectors. IOMMUs translate device-visible addresses and constrain access.

**Documented fact:** PCI core APIs own enumeration/resource enablement and provide helpers for BAR mapping, DMA masks, MSI/MSI-X and error recovery. Endpoint-specific specifications define queue stop and reset semantics.

**Observed Linux behavior:** a PCI driver binds through struct pci_driver; probe receives struct pci_dev. BAR mapping, DMA mask setup, vector allocation and bus-master enablement are explicit operations.

**Engineering interpretation:** reset is a distributed protocol transition involving endpoint queues, outstanding transactions, interrupt routing, IOMMU mappings, CPU references and possibly firmware.

## 3. Data flow

~~~text
userspace / block / net / ALSA
          |
   subsystem request
          |
   driver software queue
          |
   DMA-mapped payload + descriptor ring
          |
       BAR doorbell
          |
      PCIe endpoint
       /        \
 DMA read     DMA write completion
       \        /
   IOMMU translation / requester permissions
          |
    MSI-X interrupt
          |
 hard IRQ: acknowledge + schedule
          |
 NAPI / IRQ thread / completion worker
          |
 validate queue + tag + generation
          |
 complete exactly once
~~~

This is a reasoning template, not a claim that every endpoint uses this exact pipeline.

### Address domains

- CPU virtual address: dereferenced by kernel code.
- CPU physical address: backing RAM.
- BAR resource address: PCI resource assigned by firmware/PCI core.
- __iomem mapping: CPU mapping accessed with I/O accessors.
- DMA address / IOVA: device-visible address returned by DMA API.

Never derive a DMA address by casting a pointer or using virt_to_phys(). DMA windows, masks, bounce buffering and IOMMU translation make the address opaque.

## 4. Probe and API call path

A common sequence, subject to the device specification:

1. Match ID and enter probe.
2. Enable memory resources with pcim_enable_device() or pci_enable_device_mem().
3. Claim/map BARs with managed PCI helpers or pci_request_regions() + pci_iomap().
4. Set streaming/coherent DMA masks with dma_set_mask_and_coherent().
5. Allocate control rings and map payloads; check dma_mapping_error().
6. Allocate MSI/MSI-X vectors with pci_alloc_irq_vectors(); handle fewer vectors than requested if supported.
7. Obtain IRQ numbers with pci_irq_vector() and register handlers.
8. Initialize queues while hardware remains in documented disabled state.
9. Enable bus mastering with pci_set_master() only when DMA state is ready.
10. Publish the device to upper layers only after externally reachable state is valid.

Important APIs:
- pci_enable_device_mem(): enable memory resources; pair with disable unless managed.
- pci_request_regions(): claim BAR resources.
- pci_iomap(): map a BAR; use readl()/writel() or appropriate accessors.
- dma_set_mask_and_coherent(): declare addressability before DMA allocation/mapping.
- pci_alloc_irq_vectors(): allocate vectors; inspect returned count.
- pci_irq_vector(): retrieve Linux IRQ for vector index.
- request_irq(): register handler; teardown synchronizes/frees it.
- pci_set_master()/pci_clear_master(): control bus mastering, not a complete proof of transaction drain.
- dma_map_sg(): program hardware using mapped segment count; unmap with original input count per DMA API.

Do not copy a generic order blindly: some devices require firmware setup before queue enable, others require IRQ readiness before final enable. Source and device specification govern.

## 5. Queue ownership and memory ordering

For every ring specify:
- producer/consumer ownership and full/empty representation;
- phase/wrap semantics, descriptor format, alignment and boundaries;
- DMA visibility and ordering;
- doorbell semantics;
- completion identity and exactly-once completion;
- stop/drain/reuse condition.

Typical coherent-descriptor publication:
1. CPU fills all descriptor fields.
2. Apply required DMA write ordering before ownership publication.
3. Set ownership/valid bit or producer index according to device contract.
4. Ring MMIO doorbell using required I/O accessor/order.
5. Device consumes descriptor and writes completion.
6. CPU observes completion ownership/status; apply required DMA read ordering before dependent fields.
7. Validate queue, tag and generation before touching request state.

A barrier is not cache maintenance. Coherent memory still requires ordering. Streaming payloads need correct direction and sync transitions. DMA barriers do not automatically order every posted MMIO write.

### Stale completion defence

A queue slot can be reused. A late completion identified only by slot index can corrupt a new request. Use device-supported command IDs/phase bits and software generation/epoch where possible. Validate queue, request identity, generation and request state; arbitrate timeout and IRQ completion exactly once.

A software generation cannot distinguish old/new completions if the device protocol carries no distinguishing identity. Then reset/queue reinitialization must guarantee old completions are impossible before reuse.

## 6. MSI-X topology choices

**One vector per queue:** low demux contention and clear ownership; consumes vectors and increases affinity/CPU-hotplug complexity.

**Shared vectors:** fewer vectors and easier allocation; requires demultiplexing, can increase contention and head-of-line delay.

**Hybrid:** dedicated admin vector plus grouped I/O queues; often balances resource use and isolation.

pci_alloc_irq_vectors() returns the allocated count; never assume the requested count was granted. Affinity is not a permanent CPU guarantee. CPU hotplug can migrate IRQs.

Keep hard IRQ work bounded: acknowledge/mask as required, capture minimal state and schedule NAPI, threaded IRQ or work. NAPI fits network poll/budget semantics; threaded IRQ fits sleepable bounded service; workqueues fit deferrable process-context work. No sleeping in hard IRQ context.

## 7. IOMMU isolation and fault attribution

An IOMMU translates device-visible IOVAs and enforces permissions. PCIe requester identity (RID) associates transactions with device/function and IOMMU domain; PASID may add process/address-space identity when supported.

Record:
- timestamp and reset generation;
- requester ID, domain and PASID if applicable;
- IOVA, access type and permissions;
- queue, descriptor and request tag;
- map/unmap, reset and power-state timeline.

A fault may mean stale DMA, wrong direction/permissions, uninitialized descriptor, address truncation, teardown race or device failure. It is evidence, not a diagnosis.

## 8. Reset, AER and recovery state machine

~~~text
ONLINE -> QUIESCING -> DMA_STOPPING -> IRQ_DRAINING
       -> RESETTING -> REINITIALIZING -> ONLINE
       \-> FAILED / REMOVING
~~~

Generic proof-oriented sequence:
1. Block new submissions; mark stopping and advance/prepare generation.
2. Freeze upper-layer queues and detach external operations as needed.
3. Ask device/firmware to stop queues; wait for documented idle acknowledgement.
4. Disable queue engines and interrupt generation per device spec.
5. Drain/abort outstanding commands with exactly-once completion semantics.
6. Clear bus mastering and perform required transaction drain/reset sequence.
7. Synchronize Linux IRQ handlers and drain threaded/deferred completion.
8. Retire old generation.
9. Only after DMA quiescence, unmap/free DMA memory.
10. Reinitialize registers, rings, vectors and firmware; enable bus mastering only when safe.
11. Resume submissions.

**Critical distinction:** synchronize_irq() waits for Linux handler execution; it does not stop endpoint DMA. Cancelling work drains software work, not device transactions. Clearing bus master is necessary in many paths but may not alone drain already-issued transactions. Follow PCIe and device-specific requirements.

Reset mechanisms are not interchangeable:
- FLR is function-scoped where supported; shared engines/firmware may need more.
- Secondary Bus Reset affects downstream devices and has a wider blast radius.
- Device-specific reset may be needed to stop internal engines/firmware.
- AER callbacks coordinate error detection, slot reset and resume with PCI core.

## 9. Concurrency, lifetime and failure-first challenges

1. IRQ during teardown: state transition must be visible before masking/freeing; handler tolerates QUIESCING/REMOVING and never touches retired queue memory.
2. Completion versus timeout/reset: one owner completes request; avoid double completion/free.
3. Reset while runtime-suspended: PM references, config access and device wake must be ordered.
4. CPU hotplug changes IRQ affinity: queue-to-CPU assumptions must tolerate migration.
5. IOMMU detach races late DMA: detach/unmap does not stop requester or drain transactions.
6. Firmware crash with shared memory: timeout does not prove firmware stopped; require reset/isolation.
7. Partial probe failure: every BAR, vector, IRQ, mapping, queue and PM reference needs one unwind owner.
8. Surprise removal: MMIO reads may fail; error paths cannot assume responsive hardware.

A giant global lock simplifies the first argument but causes contention, long latency and lock-order cycles. Narrow state locks and explicit references scale better but require documented lock hierarchy and state transitions.

## 10. Source archaeology — exact v7.4-rc6 links

- [PCI driver API](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci.rst)
- [PCI MSI guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/msi-howto.rst)
- [PCI error recovery](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci-error-recovery.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [PCI header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pci.h)
- [PCI MSI implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/pci/msi/api.c)
- [PCI error recovery core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/pci/pcie/err.c)
- [NVMe PCI driver](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/pci.c)
- [IOMMU DMA implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/iommu/dma-iommu.c)

Compare generic API contract with a real driver. NVMe behavior is not a universal PCIe endpoint contract.

## 11. Runnable labs

### A. Inspect topology and capabilities

~~~sh
lspci -nn
lspci -tv
lspci -vv -s <BDF>
readlink /sys/bus/pci/devices/<BDF>/driver
cat /sys/bus/pci/devices/<BDF>/numa_node
~~~

Expected: topology, IDs, BARs, capabilities and bound driver. MSI-X capability presence does not prove vectors were allocated.

### B. Inspect resources and IRQ accounting

~~~sh
BDF=0000:00:00.0   # replace with a device you understand
cat /sys/bus/pci/devices/$BDF/resource
grep -i "$BDF" /proc/interrupts
lspci -vv -s "$BDF" | grep -A8 -E 'MSI|MSI-X|Region'
~~~

Expected: resource ranges and any attributed interrupt lines. Do not unbind production storage/network devices.

### C. Trace IRQ activity on a disposable system

~~~sh
sudo trace-cmd list -e | grep -E 'irq|workqueue|pci|nvme'
sudo trace-cmd record -e irq:irq_handler_entry -e irq:irq_handler_exit sleep 5
sudo trace-cmd report
~~~

Expected: records only for enabled tracepoints and activity during capture. Names depend on kernel config/version; inspect list first.

### D. QEMU

Use a disposable VM snapshot; inspect virtual PCI device, sysfs, binding and interrupt state. A generic virtual device may not model realistic multi-queue/MSI-X/reset semantics. Record the model; do not generalize to physical silicon.

**No lab was executed in this run.** Commands and expected observations are a runbook, not test results.

## 12. Debugging playbooks

**Completion timeout:** verify doorbell/readback requirements, indices/phase bits, descriptor endian/alignment, DMA mapping, vector enable/mask and affinity. Distinguish lost IRQ from no completion.

**IOMMU fault after FLR:** correlate RID/domain/PASID/IOVA; inspect whether mapping retired before DMA stopped; check outstanding transactions and function-reset scope; inspect stale generation.

**Duplicate completion after AER:** trace request state transitions, drain old IRQ/work before ring reuse, prevent tag reuse while old completions can arrive, inspect PCI error callback and upper-layer freeze/thaw order.

Common mistakes: BAR used as DMA address; mapping error ignored; original SG count programmed instead of mapped count; assumed MSI-X vector count; bus mastering enabled too early; synchronize_irq mistaken for DMA stop; ring freed after timeout without stop proof; FLR assumed to reset shared firmware; timeout and IRQ both complete request.

## 13. Validation and observability

- PCI config/BAR: lspci -vv, sysfs resources and binding.
- IRQ: /proc/interrupts, IRQ tracepoints, affinity files.
- DMA: DMA API debugging, map/unmap accounting, IOMMU fault logs.
- Concurrency: lockdep, KCSAN, reset/unbind/timeout stress.
- Lifetime: KASAN, refcount diagnostics, probe-unwind fault injection.
- State machine: KUnit transition, timeout-vs-completion, generation and partial-init tests.
- Integration: kselftest/subsystem tests in disposable VM/device.
- Performance: queue-depth sweeps, IRQ moderation, CPU affinity, p50/p99/p99.9 latency, throughput, CPU cost and power.

Observability gap: generic IRQ traces do not identify descriptor generation or firmware queue state. Add tracepoints with queue ID, tag, generation and timestamp; avoid payload disclosure and instrumentation-induced timing distortion.

Stage faults: software timeout and allocation failure first; virtual reset next; physical FLR/AER/hot-unplug only on sacrificial hardware with console recovery. Never perform destructive reset on production root storage.

## 14. Design trade-offs

| Design | Benefit | Cost |
|---|---|---|
| One vector/queue | Low demux contention | Vector/affinity complexity |
| Shared vectors | Fewer vectors | Demux and contention |
| Polling | Low interrupt overhead at load | CPU/power at idle |
| Adaptive interrupt + poll | Balances load/idle | More state/tuning |
| Global queue lock | Simple initial reasoning | Contention/deadlock |
| Per-queue + state locks | Better scaling | Lock hierarchy complexity |
| FLR | Narrow reset scope | May not reset shared engine |
| Bus reset | Broad recovery | Disrupts siblings |

Upstream may reject a custom PCI abstraction that duplicates PCI core ownership, bypasses generic error recovery, assumes fixed vectors or invents non-portable reset logic. Reuse subsystem/PCI APIs unless a documented hardware requirement justifies lower-level control.

## 15. Exercises

**Beginner:** draw address spaces; explain pci_iomap versus dma_map_single; inspect MSI-X capability and IRQ accounting.

**Intermediate:** design a two-queue phase-bit ring; write probe unwind pseudocode; define exactly-once timeout/IRQ arbitration.

**Advanced/staff:** prove when queue memory can be freed; design vector placement across CPU hotplug; build FLR/AER/surprise-removal/IOMMU/firmware failure matrix; distinguish stale DMA from cache bug on non-coherent SoC; propose KUnit state tests and falsifiable hardware experiments.

## 16. Cross-subsystem integration

- NVMe: blk-mq tags, queue pairs, DMA payloads, MSI-X and controller reset.
- Networking: queue pairs, NAPI, moderation, BQL/backpressure and XDP ownership.
- Audio: PCIe DSP/DMIC cyclic DMA and period IRQ; period completion is not whole-ring quiescence.
- Firmware: shared memory needs epoch/restart semantics; mailbox timeout is not DMA stop.
- SoC interconnect: requester identity, firewall, IOMMU and bandwidth/QoS affect throughput and fault attribution.

## 17. References and completion criterion

Use the pinned source links above plus the PCIe Base Specification and actual endpoint programming manual for transaction ordering, queue ownership, FLR scope and stop guarantees. Do not infer proprietary history from generic Linux code.

**Completion criterion:** defend, with source and test evidence, the exact point at which a queue generation is quiescent and its DMA-visible memory can safely be reused.
