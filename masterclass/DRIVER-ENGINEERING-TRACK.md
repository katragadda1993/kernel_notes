# Driver Engineering Track: Specification to Upstream

This track follows a hardware driver's full lifecycle, not just its probe function.

## Lifecycle
1. **Understand the hardware contract** — programming model, register specification, reset values, clocks, power, interrupts, DMA, coherency, firmware and errata.
2. **Map the Linux subsystem** — identify bus, framework, existing drivers, bindings, maintainers and expected userspace ABI.
3. **Describe the device** — Device Tree/ACPI, resources, interrupts, clocks, resets, regulators, IOMMU and power domains.
4. **Probe safely** — validate resources, map MMIO, configure DMA masks, initialize locks/state and handle deferred probe.
5. **Initialize hardware** — reset sequencing, clock/power sequencing, register programming and readiness polling.
6. **Move data** — PIO or DMA, descriptor formats, ownership, barriers, cache synchronization and completion.
7. **Handle events** — IRQ top/bottom halves, threaded handlers, workqueues, timeouts and error recovery.
8. **Expose the right interface** — use the relevant kernel subsystem; avoid inventing a private ioctl ABI where a standard framework exists.
9. **Manage power** — runtime PM, system sleep, wakeup, clock gating and state restoration.
10. **Remove and recover** — stop producers, quiesce DMA, synchronize IRQ/work, release references and handle hot-unplug/reset.
11. **Validate** — normal/error paths, concurrency, fault injection, sanitizers, stress, suspend/resume and performance.
12. **Upstream** — bindings, documentation, maintainers, minimal patch series, review and stable backport considerations.

## Required design checklist
- Register access ordering, endianness and reserved-bit handling
- DMA mask, mapping direction, coherency and descriptor ownership
- IRQ acknowledgement, shared interrupt behavior and teardown synchronization
- Object lifetime, reference counting and asynchronous callback cancellation
- Probe error unwinding and deferred-probe behavior
- Reset and recovery state machine
- Runtime/system PM ordering and failure handling
- Userspace ABI stability and subsystem fit
- Tests that demonstrate both success and failure behavior

## Capstone sequence
1. Character driver and lifetime rules
2. Platform driver with Device Tree, MMIO and IRQ
3. DMAengine client with cyclic and scatter-gather transfers
4. PCIe endpoint driver with MSI/MSI-X and recovery analysis
5. I2C/SPI client with retries and fault injection
6. ALSA PCM/ASoC path with DMA and XRUN diagnosis
7. remoteproc/RPMsg/mailbox IPC integration
8. Runtime PM and remove-path race investigation
9. DMA corruption and cache-coherency root-cause exercise
10. Upstream patch from issue reproduction through review-ready submission

Each capstone must run in QEMU, a mock/test framework, or documented real hardware. Clearly mark hardware-dependent steps; never fabricate results.


## Foundation prerequisite

Before implementing a driver entry point, complete [Lesson 01 — The User/Kernel Boundary](lessons/00-foundations/lesson-01-user-kernel-boundary.md) and [Lesson 02 — Linux Boot and Early Initialization](lessons/00-foundations/lesson-02-linux-boot-and-early-init.md). A driver request path begins in a syscall or subsystem interface, while hardware completion is commonly asynchronous through IRQs, polling or deferred work. Lesson 02 adds the earlier bootloader-to-kernel hardware ownership contract, including DMA quiescence, firmware descriptions and initramfs driver availability. Keep request context and completion context separate in every design and trace.


## Boot-time driver availability and firmware handoff

Before probe() can run, the bootloader and kernel must agree on the hardware state:

- Boot firmware must stop or reset DMA-capable bus masters before handing RAM to Linux. This is explicitly required by the arm64 boot protocol.
- Device Tree/ACPI must describe MMIO resources, IRQs, clocks, resets, regulators, IOMMU and reserved memory consistently with the hardware.
- Drivers needed to discover or mount the real root filesystem must either be built into the kernel or be available as modules (with firmware and dependencies) inside initramfs.
- A provider that is not registered when a consumer probes may cause deferred probing; boot ordering is not a substitute for explicit framework dependencies.
- Firmware-backed IPC sessions and shared-memory channels must have a defined ownership transition from boot firmware to Linux.

For an SoC containing an audio DSP, PCIe endpoint and storage controller, write down which boot stage owns each DMA engine and reserved-memory region. The kernel must not reuse memory while firmware or a device can still access it.


## Build and ABI prerequisite

Complete [Lesson 03 — C, ELF, Linker and Kbuild Foundations](lessons/00-foundations/lesson-03-c-elf-kernel-build.md) before implementing a hardware-facing driver. Record the target architecture, compiler, kernel commit, .config, generated headers and Module.symvers source.

For every hardware-visible structure, document size, member offsets, alignment, endianness and ownership. Distinguish CPU virtual, CPU physical and device DMA addresses. Use __iomem accessors for registers, endian conversions for device formats and the DMA API for mappings. Do not treat __packed or a successful x86 build as proof of portable hardware layout.

For a driver built into vmlinux, verify its Kconfig dependency and initcall/provider ordering. For a module, verify vermagic, exported symbols, namespaces, symbol versions and firmware availability. Never load a module built against a different target kernel merely because it compiled.


## Source-tree and build-environment prerequisite

Complete [Lesson 04 — Linux Kernel Source Tree, Configuration and Reproducible Builds](lessons/00-foundations/lesson-04-kernel-tree-config-reproducible-builds.md) before beginning an in-tree driver change. Identify the owning subsystem using MAINTAINERS and get_maintainer.pl; inspect the subsystem tree and recent accepted patches. Keep one output directory per architecture/configuration, pin the source revision and config fragments, and record the exact compiler/binutils versions.

For SoC work, the same source revision can be built for a host-side mock/test configuration and an arm64 target, but these are distinct artifacts. Do not reuse x86 generated headers or objects in an arm64 output tree. A successful build only proves the selected compile/link paths; it does not prove probe ordering, firmware availability, register behavior, DMA coherency or hardware functionality.


## Module runtime and safe-debugging prerequisite

Complete [Lesson 05 — Kernel Runtime Essentials](lessons/00-foundations/lesson-05-kernel-runtime-modules-logging-debugging.md) before writing an asynchronous driver. Understand init failure unwinding, parameter validation, device-aware logging, dynamic debug and module references. Every work item, timer, IRQ thread and firmware callback needs an explicit stop/synchronize/free sequence. A module reference protects code lifetime; it does not prove that DMA or firmware access to a buffer has stopped.


## Memory allocation and DMA contract prerequisite

Complete Lesson 06 — Kernel Memory Allocation and GFP Context before choosing driver buffer allocation APIs.

For each allocation, record object size, alignment and overflow safety; CPU virtual and physical contiguity requirements; device DMA requirements and the DMA API used; execution context and reclaim/sleep permission; possible reclaim recursion into filesystem or I/O; ownership, failure unwind and the point all asynchronous users stop.

Typical SoC/PCIe/audio split:
- CPU-only control structures: kzalloc() or a typed kmem_cache;
- hardware descriptor ring: commonly dma_alloc_coherent() and its returned DMA handle;
- streaming payload: subsystem buffer API plus streaming DMA mapping/SG as appropriate;
- large CPU-only tables: kvzalloc() only when physical contiguity is unnecessary.

Never cast a CPU pointer to dma_addr_t, assume vmalloc() memory is one physical segment, or free devm memory while a DMA engine/IRQ/work item/firmware callback can still access it.


## Object lifetime and reference ownership

Complete [Lesson 07 — Kernel Object Lifetime, References and Error Unwinding](lessons/00-foundations/lesson-07-object-lifetime-references-error-unwinding.md) before exposing driver-private state to multiple asynchronous users.

For each object, maintain an ownership ledger:

- creator/driver binding reference;
- registry or subsystem publication reference;
- one reference per open file/stream that can outlive the initiating call;
- one reference per queued callback or asynchronous request;
- references retained by firmware/remote processors only when the protocol explicitly models such ownership.

Use `kref`/`refcount_t` for memory lifetime, locks for mutable state, RCU for safe lockless publication/lookup where justified, and subsystem/device references for their corresponding objects. These mechanisms are not interchangeable.

Devres resources are tied to device detach and are not reference-counted. Do not let an open PCM stream, sysfs callback or firmware completion retain a pointer to `devm_kzalloc()` memory after unbind. `get_device()` keeps the device object alive but does not automatically extend the lifetime of arbitrary devres private data.

### Teardown order to prove

1. Stop accepting new users/requests and mark the state as stopping.
2. Unpublish subsystem/registry interfaces so no new lookup/open can start.
3. Stop the hardware/firmware producer; quiesce bus mastering and DMA.
4. Mask and synchronize IRQs and unregister callbacks/notifiers.
5. Cancel/flush work and timers in a sleepable context; drain chained work before destroying its queue.
6. Drop registry, device and asynchronous references exactly once.
7. Free DMA/private memory only after the last software and hardware user is gone.
8. Let devres release the remaining device-bound resources after `remove()` returns.

For PCIe audio/DSP designs, keep the descriptor ring, streaming payload, stream state and firmware IPC context as separate ownership objects. A stream reference must not accidentally keep a removed MMIO mapping or active DMA buffer alive.


## Execution-context and synchronization prerequisite

Complete [Lesson 08 — Execution Contexts and Synchronization](lessons/00-foundations/lesson-08-execution-contexts-synchronization.md) before implementing concurrent IRQ/DMA/firmware paths.

For each callback/API, record whether it runs in process, threaded-IRQ, hard-IRQ, softirq, timer or workqueue context; whether it can sleep; which lock classes it may acquire; and which producers can run concurrently. Draw a lock-order graph rather than relying on code order intuition.

### Driver context checklist

- Keep a hard-IRQ primary handler minimal: identify/acknowledge the source, capture only essential state and defer sleepable work.
- Prefer threaded IRQs or workqueues for operations that need mutexes, bus transactions, firmware IPC or waits.
- Use mutexes for sleepable task-context configuration; use spinlocks for short non-sleeping shared-state sections.
- Re-evaluate `spinlock_t` versus `raw_spinlock_t` under PREEMPT_RT. Do not assume `_irqsave` has identical hard-IRQ masking semantics on RT.
- Distinguish local IRQ/BH/preemption disabling from cross-CPU mutual exclusion.
- Use wait queues for predicates and completions for one-shot operations; publish the condition/data before waking.
- Define CPU-to-CPU acquire/release ordering separately from DMA descriptor ordering and MMIO accessor rules.
- On teardown, stop new producers, mask/synchronize IRQs, stop DMA, drain threaded/workqueue/timer/firmware callbacks, then release locks and state. Never wait while holding a lock required by the callback being drained.

### Audio/DMA design exercise

For an ALSA PCM stream, document the path from process-context hw_params/trigger through DMA descriptor submission, hard-IRQ or threaded-IRQ completion, period notification and XRUN recovery. Identify:
1. Which state is protected by the stream mutex.
2. Which fast-path indices/status fields require a short lock or atomic protocol.
3. Whether the primary IRQ can touch the same state on PREEMPT_RT.
4. Which DMA barrier/cache-sync operation transfers ownership.
5. Which completion/wait queue represents command or drain completion.
6. How runtime suspend prevents register access after clocks are gated while preserving required wake events.


## Task model, scheduler and latency-sensitive driver paths

Complete [Lesson 09 — Task State, Process Creation and Scheduler Fundamentals](lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals.md) before designing a driver that blocks, wakes workers or depends on bounded host-side response time.

For every driver task/thread, document:

- whether it is a userspace process, kernel thread, threaded IRQ or workqueue worker;
- which resources it shares with other tasks and who owns each task_struct/device reference;
- the wait predicate and the event that changes it;
- whether the task can sleep, which wait/completion API it uses and how signals/timeouts are handled;
- the wakeup producer, IRQ/firmware/DMA completion source and the tracepoint used to correlate wakeup with actual execution;
- CPU affinity, cpuset/cgroup constraints, scheduling policy and priority;
- teardown ordering so no producer can wake a task after its state or device resources are freed.

### Audio DMA scheduling exercise

For an ALSA PCM stream, distinguish the hardware DMA schedule from the Linux host-task schedule:

1. DMA consumes descriptors and moves samples independently once ownership is transferred.
2. A period interrupt or completion path updates ALSA state and wakes a userspace waiter or kernel worker.
3. The waiter becomes runnable, is placed on a runqueue and eventually executes.
4. The host refills/submits the next period before buffer slack is exhausted.

Measure DMA pointer progress, IRQ-to-wakeup latency, wakeup-to-run latency and refill execution time separately. A host scheduling delay can cause XRUN even while the DMA engine is operating correctly. Conversely, a FIFO underflow with the host thread running on time points toward a hardware/data-path problem.

Do not solve every latency issue by assigning SCHED_FIFO. Prove the worst-case execution budget, account for IRQ/thread priorities and ensure the selected policy cannot starve recovery, firmware IPC or other system work.


## User virtual memory, device mmap and DMA ownership

Complete [Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults.md) before implementing a driver that maps buffers or device resources into userspace.

Keep these address domains separate:

- userspace virtual address: meaningful in one process mm;
- kernel virtual address: meaningful in the kernel mapping;
- CPU physical address/page frame: RAM address used by the CPU memory system;
- device IOVA/dma_addr_t: address presented to the device after DMA API/IOMMU mapping;
- PCIe BAR/MMIO resource: device register aperture, not ordinary cacheable RAM.

### Driver design checklist

- For coherent DMA buffers, use the appropriate DMA mmap helper (for example dma_mmap_coherent()) rather than inventing raw PFN remapping.
- For MMIO, use the correct I/O mapping helper and architecture/device memory attributes; never expose privileged registers by default.
- Set VMA flags and permissions according to the mapping type and subsystem contract; do not copy a random VM_IO/VM_PFNMAP flag recipe.
- Treat VMA lifetime independently from file-descriptor lifetime. A mapping may remain after close(); use vm_ops open/close or another explicit reference design.
- On remove/hot-unplug, prevent new mappings, stop new submissions, stop/drain DMA, synchronize IRQ/work/firmware callbacks and keep backing state alive until all mappings close.
- For DMA to user pages, use an appropriate pin_user_pages*() API, map the resulting SG list through the DMA API, and unmap/unpin only after device completion.
- Account for FOLL_LONGTERM restrictions, migration/reclaim effects, cache synchronization and process exit.
- Never pass a userspace pointer directly to hardware or assume the CPU physical address is the device DMA address.

### Audio/DSP capstone scenario

An audio application mmaps a PCM ring, while an audio DSP consumes the same backing pages through a DMA/IOMMU mapping. Draw both translation paths. Define which component owns each period, what prevents page migration/free during DMA, how cache ownership is transferred on non-coherent systems, and how the VMA/device reference survives application close and device unplug.


## Memory pressure, reclaim and DMA-backed driver behavior

Complete [Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom.md) before treating allocation latency as a generic scheduler or DMA problem.

For each driver allocation, record:

- allocation size/order, GFP mask, execution context and whether direct reclaim is permitted;
- whether the object is reclaimable, pinned, DMA-mapped, coherent, streaming or device-private;
- whether reclaim can enter filesystem I/O or wait on a callback that depends on the same driver;
- which memory cgroup is charged and which memory.high/memory.max boundary applies;
- whether latency correlates with PSI some/full, memory.events:high, pgscan_direct, pgsteal_direct, writeback or pswpin/pswpout;
- whether a high-order allocation fails from fragmentation even when aggregate free memory appears adequate.

### DMA/audio design checklist under pressure

1. Preallocate period-critical descriptors, ring metadata and bounded work items during stream setup.
2. Do not allocate with a sleepable GFP mask from hard IRQ or while holding a spinlock.
3. Treat GFP_NOWAIT as a possible failure, not a guarantee; provide a bounded reserve or explicit error/recovery path.
4. Keep user-page pin lifetime separate from DMA mapping lifetime. Stop and drain the device before unmapping and unpinning.
5. Avoid long-term pins unless the device/ABI requires them; pins can block migration and reduce reclaim/compaction options.
6. Monitor per-cgroup memory.current/stat/events/pressure rather than relying only on host MemFree.
7. Distinguish a DMA/FIFO failure from a host period-thread delayed by direct reclaim or swap/writeback latency.
8. Never treat page-cache folios as a substitute for the DMA API or infer a dma_addr_t from a CPU physical address.

### Memory-pressure failure review

For an audio XRUN or DSP command timeout under memory pressure, capture one aligned timeline containing:
- DMA pointer and descriptor ownership transitions;
- IRQ entry/exit and period notification;
- task wakeup and actual scheduled execution;
- reclaim/writeback/swap events and PSI;
- cgroup high/max/oom event deltas;
- firmware IPC latency and DSP-side underrun/overrun status.

A rising memory.high counter with no OOM kill is already meaningful: the workload may be throttled and synchronously reclaiming. A memcg OOM can occur while the host still has available RAM. Do not tune swappiness or OOM sysctls before identifying the failing boundary.


## Memory-allocation and DMA integration checkpoint

Before selecting a buffer allocator in a driver, document DMA address width/mask, IOMMU presence, SG/descriptor support, coherent versus streaming memory, physical-contiguity versus contiguous-IOVA requirements, and whether memory must be preallocated before a real-time path.

Rules:
1. Use kmalloc()/kmem_cache for CPU-only metadata; use dma_pool or the appropriate coherent DMA API for small device-visible descriptors.
2. Use dma_map_single()/dma_map_sg() or the appropriate DMA API for streaming payloads. Honor the returned DMA address and direction.
3. Do not use virt_to_phys(), page_to_phys() or GFP_DMA as a substitute for the DMA API.
4. Avoid large high-order allocations unless hardware truly requires contiguous physical pages. Prefer SG or IOMMU-backed mappings when supported.
5. Preallocate/map audio/DSP buffers before stream start. Do not allocate in a hard IRQ or PCM period callback.
6. On stop, timeout, reset and remove, stop the bus master, drain descriptors, synchronize IRQ/work and only then unmap/free.
7. Record allocation order, GFP flags, NUMA node, DMA mask, IOVA, mapping direction and teardown state.
8. Test low-memory and fragmentation failure paths; -ENOMEM must not leave a partially programmed DMA engine or stale descriptor.

See [Lesson 12](lessons/00-foundations/lesson-12-page-allocator-internals-buddy-pcp-slub-compaction.md).


## NUMA, memory hotplug, CMA and device DMA constraints

Complete [Lesson 13](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints.md) before selecting a device-visible buffer allocator.

### Probe-time contract

Record the following before allocating DMA memory:

1. Device NUMA node from firmware/device model; allow NUMA_NO_NODE when locality is unknown.
2. Streaming and coherent DMA masks supported by the hardware.
3. Whether the platform uses direct DMA, IOMMU translation or SWIOTLB.
4. Whether the engine supports scatter-gather and the maximum descriptor segment length.
5. Segment boundary/alignment requirements.
6. Whether hardware needs physically contiguous pages, one contiguous DMA segment, or simply an SG list.
7. Whether the device has a dedicated reserved-memory/CMA pool and whether the binding requires devm_of_reserved_mem_device_init().
8. Whether memory can be pinned long-term and whether that conflicts with memory hot-remove.

### Selection rules

- Use kmalloc/kmem_cache for CPU-only metadata.
- Use dma_pool or the appropriate coherent DMA API for small device-visible descriptors.
- Use dma_map_sg()/dma_map_sgtable() for SG payloads when the hardware supports them. Program the returned mapped segment count and unmap with the original input entry count.
- Use dma_alloc_coherent() for coherent rings/control structures when the device contract requires it; do not infer the physical address from the CPU pointer.
- Use CMA only when physical contiguity is a real requirement or the platform DMA backend chooses the device/default CMA area. CMA allocation can fail when pages cannot be migrated.
- Prefer IOMMU-backed mappings or SG over large physically contiguous allocations when the hardware and platform support them.
- Set and check DMA masks before allocating or mapping buffers. Never replace a failed mask with address truncation or a guessed GFP_DMA flag.
- Use device locality where appropriate, but measure actual node placement and account for fallback.
- Avoid long-term pins when possible. If pins are required, define a bounded lifetime and ensure the device is stopped/drained before unpinning.
- Do not online/offline memory from a driver as a shortcut for allocating buffers. Memory hotplug is a separate platform/admin lifecycle with explicit locks and notifiers.

### Hot-remove and DMA teardown checklist

1. Stop new submissions and prevent new descriptors from becoming device-owned.
2. Quiesce the engine and wait for outstanding transactions to complete or abort.
3. Mask/synchronize IRQs and drain tasklets/workqueues that can touch the ring.
4. Unmap streaming DMA mappings and release coherent/CMA buffers only after device access has ceased.
5. Unpin user pages only after all device references are gone.
6. Make failure paths idempotent and preserve a valid state if reset/remove races with suspend or memory-hotplug notifications.
7. Capture memory node, DMA mask, IOVA, mapped SG count, pin count, DMA ownership and teardown state in diagnostics.

### Audio/DSP and PCIe design review

For a PCM/DSP ring, preallocate period-critical descriptors before stream start. Measure the DMA completion path separately from the host task's NUMA locality and wake-to-run latency. A memory-local host buffer can still be unreachable to a 32-bit DMA engine.

For a PCIe accelerator with a 32-bit DMA mask on a 64-bit system, decide whether the IOMMU can provide a suitable low IOVA, whether SG is supported, whether SWIOTLB is enabled, or whether a DMA32/CMA pool is required. A 64-bit BAR does not imply 64-bit DMA capability.

### Validation matrix

| Test | Expected evidence |
|---|---|
| DMA mask setup | Return code and supported width recorded |
| SG mapping | Returned mapped nents, addresses and lengths obey descriptor limits |
| CMA pressure | Allocation success/failure, CMA bitmap/counters and migration diagnostics |
| NUMA placement | numa_maps/numastat and device node recorded |
| Runtime suspend/reset | DMA stopped before clocks/power disappear; descriptors reclaimed once |
| Memory hot-remove | No DMA access to pages being migrated/offlined; pin and migration failures handled |
| Remove/unbind race | IRQ/work/DMA quiesced before mappings, pins and memory are released |

See [Lesson 13 lab files](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints/README.md).


## DMA API, IOMMU and DMAengine ownership contract (Lesson 14)

### Address and allocation rules

- Treat dma_addr_t as an opaque device-visible address. Do not dereference it or derive it with virt_to_phys().
- Set/check streaming and coherent DMA masks before allocation. Record max mapping size, max segment size, segment boundary, descriptor address width and alignment.
- Use coherent DMA allocation or dma_pool for descriptors/control structures. Use streaming DMA mapping for payloads when appropriate.
- Coherent visibility does not replace descriptor ordering: publish fields before ownership/doorbell with dma_wmb(); after observing device completion/ownership, use dma_rmb() before reading other device-written fields.
- Streaming cache ownership is managed with dma_map_*/dma_sync_*/dma_unmap_* and the correct direction. Do not access a buffer while the device owns it.

### DMAengine client rules

- Request a channel, then obtain its DMA mapping device with dmaengine_get_dma_device(chan). The v7.4-rc5 helper returns the per-channel device when chan_dma_dev is set; otherwise it returns the provider device. Do not blindly use the peripheral's struct device or chan->device->dev.
- DMA API direction and DMAengine transfer direction are distinct enums: receive maps RAM with DMA_FROM_DEVICE and prepares DMA_DEV_TO_MEM; transmit maps with DMA_TO_DEVICE and prepares DMA_MEM_TO_DEV.
- For SG, program hardware with mapped_nents and sg_dma_address()/sg_dma_len(); unmap/sync with original nents.
- Keep the mapping and callback context alive until completion or termination is synchronized. After dmaengine_submit(), the descriptor belongs to the DMAengine provider; do not reuse the descriptor pointer.
- dmaengine_terminate_sync() may sleep and cannot be called in atomic/callback context. After terminate_async(), call dmaengine_synchronize() before freeing buffers/callback state. Do not issue new work between async termination and synchronize.

### Per-channel IOMMU and teardown

Some providers can attach a separate DMA mapping device/domain to a channel. The helper dmaengine_get_dma_device() exists specifically to choose the correct mapping device. This is conditional: chan_dma_dev must be set by the provider; do not assume every channel has its own IOMMU domain.

The proposed DMA channel bus/FSL eDMA per-channel IOMMU series is still review material at the 2026-11-30 checkpoint. The submitter reports local i.MX95 bind/unbind and per-channel IOMMU tests using a local DT overlay; treat that as author-reported, not mainline CI. Include controller unbind and IOMMU-group release in the test plan. Never assign dev->bus after device_register() as a workaround. The bus/IOMMU association must be established before registration so bus reference accounting and IOMMU probe/release notifications are balanced.

### Audio/DSP validation checklist

1. Test 48/96 kHz mono/stereo/multichannel; calculate bytes/s from channels × sample container bytes × sample rate.
2. Verify DMA mask, mapped IOVA width, descriptor alignment, max segment and ring boundary.
3. Record original SG count and mapped count separately.
4. Verify period callback context and worst-case period deadline; separate DMA completion latency from scheduler wake-to-run latency.
5. Race stop/hw_free/runtime suspend/remove against active DMA; prove peripheral request source stopped, DMA terminated, callback/IRQ synchronized, mapping unmapped and buffer freed in that order.
6. Force IOMMU fault and SWIOTLB path only on a disposable test setup; capture requester ID, IOVA, access type and mapping lifetime.

See [Lesson 14](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md) and its [lab](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine/README.md).


## Lesson 15 — DMAengine provider, cyclic audio and teardown invariants

Use [Lesson 15](lessons/00-foundations/lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md) as the provider-side companion to Lesson 14's DMA API/client mapping work.

Provider review checklist:
1. Advertise only hardware-supported directions, widths, burst sizes, SG and cyclic capabilities.
2. Keep DMAengine transaction descriptors distinct from hardware LLIs/ring entries; document how many hardware entries implement one cookie.
3. Define the lock protecting submitted/issued/active/completed state and keep IRQ/tasklet/callback lock ordering explicit.
4. Report residue for the requested cookie, including queued work; for cyclic audio, report whole-buffer residue with documented granularity.
5. Never invoke a client callback under the provider spinlock. Treat virt-dma tasklet callbacks as atomic-context callbacks.
6. On termination, stop peripheral request generation and descriptor fetch before freeing hardware-visible state. Synchronize IRQs and callbacks before freeing the client buffer/substream.
7. For ASoC/ALSA, validate period cadence, pointer residue, in-flight bytes, XRUN behavior, suspend/resume and hw_free/close/remove races.

The Lesson 15 lab is a userspace state-machine model only. It passed six consecutive runs but is not a kernel provider, KUnit test or hardware DMA test. The DW v12 completion/termination/virt-dma series is proposed/review, not merged mainline at the 2026-12-01 checkpoint.


## Platform-device enumeration, probe and remove lifecycle (Lesson 16)

Pinned baseline: [Linux v7.4-rc5 platform driver documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/platform.rst).

### Enumeration and matching
- Firmware/platform code enumerates the device; the driver should not normally create its own platform_device or probe arbitrary physical addresses.
- Device Tree population creates platform devices for appropriate bus children; ACPI enumeration may create platform devices from namespace/static-table resources.
- platform_match() checks driver_override, OF, ACPI, platform_device_id and finally name.
- Prefer platform_driver_register() for normal devices. platform_driver_probe() is run-once, non-hotpluggable and incompatible with deferred probe.

### Probe checklist
1. Validate the compatible/HID and match data.
2. Acquire required clocks, regulators, resets and PM-domain dependencies; propagate -EPROBE_DEFER.
3. Obtain MMIO through devm_platform_ioremap_resource() or its named variant.
4. Obtain required/optional IRQs through platform_get_irq*(); never pass a negative IRQ to request_irq().
5. Configure DMA mask and IOMMU-aware resources before publishing DMA-capable interfaces.
6. Initialize locks/state, hardware and IRQ handling; only then register ALSA/ASoC, netdev, misc or other subsystem interfaces.
7. Use dev_err_probe() for probe errors and deferred-probe diagnostics.

### Firmware description checklist
- Compatible strings describe hardware programming compatibility, not driver names.
- reg ranges and parent ranges must describe the actual bus address translation.
- interrupts/interrupts-extended, clocks, resets, power-domains, dmas, iommus and interconnects must follow their provider bindings.
- Treat Device Tree binding properties as ABI. Validate YAML schemas and dtbs_check in a full source tree.
- Use device_property_*()/fwnode_property_*() when a property is common to OF and ACPI; retain bus-specific resource APIs where required.

### MMIO checklist
- Keep __iomem tokens separate from ordinary pointers; use Sparse.
- Use readl()/writel() for ordinary register accesses; document any relaxed accessor.
- Flush posted writes with a device readback only when required by the hardware protocol.
- Use managed resource wrappers so IORESOURCE_MEM_NONPOSTED and architecture-specific mapping rules are honored.

### Remove/unbind checklist
- Stop new subsystem requests and stream starts.
- Stop peripheral DMA requests, bus mastering and descriptor fetch.
- Mask/ack device interrupts; synchronize IRQ and deferred callbacks.
- Stop firmware/shared-memory consumers and synchronize IPC callbacks.
- Unregister subsystem interfaces and release references.
- Only then allow devres to unmap MMIO and release clocks/resets/regulators.
- Do not release a firmware-node reference on every driver unbind if the reference is owned by the registered device.

### Source case studies
- [Clock/power fixes merged after v7.4-rc5](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d): Exynos clock/power dependency deferral and Qualcomm shared PCIe/USB power-domain handling.
- [Virtio OF-node reference fix](https://github.com/torvalds/linux/commit/b31ad78b6fc87209556621f615020fc02390f005): pair the OF reference with device registration/unregistration.
- [ACPI static IRQ mapping deferral RFC v2](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html): proposed/review only, not a released platform API.

### Lab evidence
The [Lesson 16 lab](lessons/00-foundations/lesson-16-platform-driver-lab/README.md) compiles an illustrative OF/ACPI platform module with W=1 against 6.12.107 headers. It was not loaded on the 6.18.64 host; no real probe, MMIO, IRQ, PM, DMA or hardware result is claimed.


---

## Lesson 17 — Interrupt delivery and teardown checklist

Cross-link: [Lesson 17 — IRQ domains, threaded IRQs, MSI/MSI-X and teardown](lessons/00-foundations/lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md).

For every consumer driver, record:

- Firmware/controller trigger type and polarity; never infer a Linux virq from a datasheet hwirq.
- Whether the IRQ is shared, edge, level, per-CPU, wired or MSI/MSI-X.
- Device-specific status test and the exact acknowledgement semantics.
- Hard-IRQ work versus thread/workqueue work; identify every operation that can sleep.
- IRQF_ONESHOT and peripheral-source masking requirements.
- MSI vector allocation count, queue-to-vector mapping and CPU affinity policy.
- Teardown producer inventory: device source, DMA engine, IRQ thread, workqueue, timer, firmware callback and userspace release.
- Required order: stop producers, flush posted writes where required, synchronize IRQ/callbacks, unregister interfaces, release actions, free MSI vectors and only then free backing state.
- Lock-order review: never call disable_irq()/synchronize_irq() while holding a lock needed by the handler.
- Validation: shared-line not-ours path, interrupt storm, missing edge, level deassertion, CPU hotplug, suspend/resume, reset and repeated bind/unbind.

Capstone item 2 is now explicitly expected to include a threaded IRQ, a documented device-source mask/ack sequence and remove-path synchronization, not merely an IRQ number in the Device Tree.


---

## Lesson 18 — Power, clock, reset and runtime-PM lifecycle checklist

Cross-link: [Lesson 18 — Clocks, Resets, Regulators, Runtime PM and System Sleep](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md).

### Probe and ownership

- Identify which rails, clocks, resets, power domains, interconnect paths and firmware resources are owned by this device versus shared suppliers.
- Use devm_clk_get() plus explicit prepare/enable references when runtime PM owns clock gating. Do not combine devm_clk_get_enabled() with a second runtime-PM disable path for the same reference.
- Use regulator handles plus balanced enable/disable in runtime callbacks for runtime-gated rails. Treat optional absence, -EPROBE_DEFER and permanent provider errors distinctly.
- Choose exclusive/shared reset semantics deliberately. Do not assert a shared reset that another consumer needs.
- Set initial runtime-PM status to the real hardware state before enabling runtime PM.
- Use device links/fw_devlink/genpd for supplier ordering; do not duplicate a provider-owned power-domain collapse sequence in the consumer.

### Runtime suspend/resume

- Hold pm_runtime_resume_and_get() around MMIO and operations that require the block powered.
- Balance every successful get with a put; prefer resume_and_get() over get_sync() for checked acquisition.
- Mark last busy and use autosuspend only after DMA, firmware and subsystem requests are quiesced.
- Do not mark a device IRQ-safe if callbacks call sleepable regulator/clock-prepare/reset operations.
- Roll back partially acquired resources on resume failure. If suspend fails, restore a usable state or keep PM-core status consistent with actual hardware.

### Audio/DSP and PCIe integration

- Before gating audio/DSP resources: stop ALSA streams, stop DMA request generation, wait for DSP/firmware idle, drain mailbox/RPMsg callbacks, mask/ack device IRQ sources and save lost context.
- On resume: restore domain/rail/clock/reset sequence, verify PLL/ready state, restart firmware IPC, restore DMA and enable interrupt sources only after hardware is ready.
- For PCIe/USB shared domains, use provider/genpd voting and retention capabilities. A consumer must not unilaterally collapse a domain shared with PHYs, tunnels, boot firmware or another master.
- Add interconnect/OPP votes for throughput-sensitive windows; do not confuse a bandwidth vote with a runtime-PM usage reference.

### Remove/unbind

- Stop new subsystem operations before PM teardown.
- Stop DMA and firmware producers independently; synchronize IRQ/work/mailbox callbacks.
- Ensure no runtime-PM callback can access resources after devres release.
- Verify repeated autosuspend/resume, system sleep/wakeup, probe failure at each resource stage and repeated bind/unbind.

### Capstone acceptance criteria

A driver capstone using runtime PM must include a resource ownership table, hardware-specific resume/suspend sequence, error-unwind matrix, initial PM-state contract, supplier graph, wakeup policy, DMA/firmware quiescence proof, remove ordering and at least one fault-injection test for each power-on stage. Record real hardware results separately from model/build results.


---

## PCI/PCIe function-driver lifecycle and recovery checklist (Lesson 19)

### Probe ownership table

| Resource | Acquire/initialize | Required unwind |
|---|---|---|
| PCI function | **pci_enable_device_mem()** | **pci_disable_device()** |
| BAR regions | **pci_request_regions()** | **pci_release_regions()** |
| DMA addressability | **dma_set_mask_and_coherent()** | No separate release; preserve device-specific mask contract |
| BAR mapping | **pci_iomap()** / managed equivalent | **pci_iounmap()** / managed release |
| DMA descriptors/payloads | DMA API coherent or streaming mapping | Stop device DMA, then unmap/free |
| MSI/MSI-X vectors | **pci_alloc_irq_vectors()** | Mask source, synchronize/free handlers, then **pci_free_irq_vectors()** |
| Bus mastering | **pci_set_master()** | Stop/confirm DMA idle, then **pci_clear_master()** |
| Subsystem registration | ALSA/netdev/NVMe/DRM/etc. | Stop new requests and unregister before releasing backing resources |

### PCIe-specific rules

- Treat the SoC Root Complex controller as a platform driver and enumerated endpoint functions as PCI drivers.
- Keep controller resources (PHY, clocks, resets, power domains, iATU, host bridge windows) owned by the host-controller driver.
- Use PCI core resource APIs; never manually assign BARs or write all ones to a live BAR from a diagnostic tool.
- Do not equate BAR width with DMA mask width. Negotiate the DMA mask independently and use the DMA API.
- Set bus mastering only after DMA rings and the device state are ready; clear it only after DMA is stopped.
- Allocate MSI/MSI-X vectors through the PCI core and map vectors with **pci_irq_vector()**. Never derive Linux IRQ numbers from BDF or MSI-X table indices.
- On link-down, stop downstream config/MMIO accesses until the controller and link are recovered. AER/DPC and controller-specific outbound blockers may be involved.
- After reset, restore device-specific state; a reset may invalidate BAR decode, MSI/MSI-X, bus mastering, queue state and firmware state.
- For P2PDMA, prove the path/ACS/IOMMU mapping type and revoke importer mappings before provider BAR-backed memory is released.

### AER and reset recovery contract

- **error_detected()**: stop new requests, quiesce queues/DMA and avoid unsafe MMIO when channel is frozen; return an accurate recovery vote.
- **mmio_enabled()**: access only registers documented safe for the current recovery stage.
- **slot_reset()**: restore device-specific registers, queues, MSI/MSI-X, DMA descriptors and firmware handshake after reset.
- **resume()**: restart subsystem queues only after the PCI hierarchy and device are ready.
- Serialize controller link-down containment with Root Port reset. Do not allow an IRQ thread and reset worker to race over the same blocker/reset registers.

### Capstone acceptance additions

A PCIe capstone must include:
- a host-bridge resource/window map (ranges, bus numbers and DMA translation);
- a BDF/topology diagram and config-space capability inventory;
- BAR type/size/resource ownership table;
- DMA mask/IOMMU/MSI-X ownership table;
- link speed/width, MPS/MRRS and power-state assumptions;
- AER/DPC, reset and hotplug recovery state machine;
- a failure-unwind matrix and remove ordering;
- a validation plan for link-down, reset, suspend/resume, DMA completion ordering and repeated bind/unbind;
- a clear separation between userspace/sysfs/model evidence and physical-hardware results.


---

## USB interface-driver lifecycle and xHCI capstone

Use Lesson 20 as the USB track entry point. Keep USB function-driver ownership separate from HCD/xHCI hardware ownership.

### Probe and enumeration contract

- Match a usb_interface using a USB ID table; do not claim the entire usb_device for a single function unless the device architecture requires it.
- Read the active configuration/interface/alternate setting and validate endpoint descriptors before allocating URBs.
- Treat EP0 as the default control endpoint; do not assume a product has a fixed endpoint layout across revisions/alternate settings.
- Claim interfaces/alternate settings through USB core APIs. Do not write xHCI registers from a function driver.

### URB and DMA ownership

- Allocate URBs with usb_alloc_urb(); allocate transfer buffers using an appropriate USB/DMA API.
- If using usb_alloc_coherent(), preserve the DMA handle and use URB_NO_TRANSFER_DMA_MAP correctly.
- Anchor every asynchronous request that must be drained during disconnect.
- Check usb_submit_urb() return immediately; on failure unanchor and unwind only resources that are not in flight.
- Completion callbacks do not sleep. Inspect URB and per-iso-packet status, actual_length and shutdown errors.
- If resubmitting from completion, use an atomic-safe allocation flag and serialize the requeue gate with disconnect.
- Do not release the buffer, URB context or private object until all completions and deferred work have stopped.

### Disconnect, suspend and error recovery

- Mark the interface disconnected before accepting any new I/O.
- Prevent completion-time resubmission, then kill/poison anchored URBs from sleepable context.
- Remember usb_unlink_urb() is asynchronous; wait for completion before freeing callback state.
- Keep usb_kill_urb()/usb_poison_urb() out of hard IRQ/atomic context.
- Balance usb_autopm_get_interface()/put_interface() references around sleepable I/O.
- For USB Audio, stop ALSA/ASoC streaming and firmware/DSP consumption before freeing URB/DMA buffers.
- On S4 resume, revalidate endpoint/alternate-setting and bandwidth state; do not assume software accounting survived controller context loss.
- For SoC DWC3, assert resets and power down PHY while required clocks are still enabled; shutdown may not execute ordinary devres release.

### USB capstone acceptance criteria

A senior-level USB capstone must include:

1. USB topology and descriptor inventory for each supported configuration/interface/alternate setting.
2. Endpoint table with address, direction, transfer type, max packet size, interval and bandwidth assumptions.
3. URB state diagram covering allocate → anchor → submit → completion/requeue → unlink/kill/poison → free.
4. xHCI/HCD data-flow diagram separating command, transfer and event rings, IRQ, DMA and usbcore giveback.
5. Buffer/DMA ownership table distinguishing CPU pointer, DMA handle, mapping lifetime and callback owner.
6. Disconnect race proof: no completion path can submit after final drain; all callbacks/work are synchronized before private state is freed.
7. Runtime-PM/system-sleep graph covering interface usage references, PHY/clock/reset, wakeup and S4 reinitialization.
8. Fault-injection plan for submit failure, endpoint STALL, disconnect during probe, disconnect during completion, controller command timeout, suspend/resume and repeated bind/unbind.
9. USB Audio variant: per-iso-packet accounting, queued URB depth, ALSA period cadence, XRUN handling and DSP/mailbox stop acknowledgement.
10. Evidence table separating userspace model, module compile, usbmon/trace data, emulation and physical hardware results.


## I2C adapter/client lifecycle and capstone requirements

### Adapter-controller checklist

- Describe controller register map, clock source/divider, pinctrl, reset, IRQ, FIFO, DMA channels, IOMMU device, bus recovery GPIO/pinctrl and runtime-PM dependency.
- Register the adapter only after its transfer state, IRQ/completion and PM state are usable; remember client enumeration/probe can run during adapter registration.
- Advertise only supported I2C_FUNC_* capabilities and set adapter quirks for message count/length, combined transfers and repeated START.
- Implement exact return semantics: xfer returns completed message count or negative errno; never return zero for a successful non-empty transfer.
- Keep timeout policy aware of transfer length, bus frequency, stretching, user override and controller-specific safety margin.
- Ensure normal client transfer APIs are never called from hard IRQ context.

### Client-peripheral checklist

- Store unshifted 7-bit address from firmware; validate required adapter functionality.
- Use one combined i2c_transfer() when target requires register write plus repeated START read.
- Use SMBus helpers only when the peripheral's documented protocol matches SMBus semantics; bound block-read buffers.
- Prefer regmap for conventional register maps; use ASoC/IIO/hwmon/input/PM subsystem interfaces rather than private ABI.
- Coordinate client runtime PM, regulator/reset and IRQ lifecycle with adapter availability.

### I2C DMA and teardown acceptance criteria

1. Show PIO/DMA threshold and justify it with transfer size/latency measurements.
2. Prove I2C_M_DMA_SAFE and bounce-buffer handling; map/unmap using the exact DMA device associated with the channel.
3. Separate DMA completion from controller transaction completion (final byte, NACK, STOP and bus idle).
4. On timeout, terminate/synchronize DMA before unmapping or freeing the message buffer.
5. On adapter removal, stop new transfers, unregister adapter/clients, synchronize callbacks/IRQ, terminate DMA and only then release channels/MMIO/PM/clock state.
6. Include stuck-SDA/SCL recovery with explicit controller-versus-GPIO ownership and multi-master assumptions.
7. Include tests for NACK, arbitration loss, stretching, partial transfer, timeout, DMA mapping fault, late client-probe failure, suspend/resume and repeated bind/unbind.
8. For GMSL camera or codec systems, correlate logic-analyzer waveforms with I2C tracepoints and target reset/power sequencing.

The I2C track is part of the six-path curriculum and feeds the driver lifecycle capstone; it does not replace PCIe, USB, SPI, I3C or the audio/firmware integration tracks.


## SPI controller/peripheral lifecycle and capstone requirements (Lesson 22)

### Controller/provider probe

- Allocate the controller with the managed/non-managed SPI controller API appropriate to the driver lifetime; set controller data and document every private resource.
- Describe CS count and polarity, mode_bits, bits_per_word_mask, speed/transfer/message limits, lane/DTR/DQS capability and native SPI-MEM operations only when the hardware supports them.
- Acquire MMIO, IRQ, clocks, resets, regulators, pinctrl, power-domain/interconnect dependencies and optional TX/RX DMA channels before publishing the controller.
- Register the controller only after hardware is initialized and its error paths can safely unwind.

### Peripheral/client contract

- Use firmware child nodes with the correct compatible, CS index, maximum SCK, CPOL/CPHA, lane widths and CS GPIO/timing properties.
- Validate spi_setup() and reject unsupported modes/word sizes rather than silently changing target protocol behavior.
- Use spi_sync()/spi_async() and one atomic spi_message for CS-contiguous command/address/data phases. Async messages, transfers, buffers and callback context must outlive completion.
- Prefer the correct kernel subsystem (MTD/SPI-NOR, IIO, hwmon, input, DRM, ASoC) rather than exposing a private spidev ABI for a production device.

### Transfer and DMA ownership

- Define the PIO/DMA threshold from FIFO depth, controller setup overhead and measured transfer sizes; record the benchmark method.
- For full duplex, specify TX/RX channel pairing, descriptor order, peripheral config, callback context, residue/error handling and which event means the bus is truly idle.
- Map TX as DMA_TO_DEVICE and RX as DMA_FROM_DEVICE; use dmaengine_get_dma_device(chan) for channel-specific mapping and the same device/direction for unmap.
- On partial TX/RX map or descriptor failure, unwind only acquired mappings/descriptors. Do not leave stale mapped flags.
- Terminate and synchronize DMA before unmapping/freeing buffers or allowing the next message to reuse controller state.
- Distinguish transfer byte length, bytes per word, protocol word count, FIFO packing count, DMA burst width and descriptor length.

### SPI-MEM/flash acceptance

- Document command/address/dummy/data phases, bus widths, SDR/DTR, DQS, address width, maximum operation size and page/erase boundaries.
- Implement native mem_ops only for supported operations; ensure generic message fallback remains correct for unsupported operations.
- Validate SFDP-derived read/program/erase protocols, operation-size adjustment, CS continuity, DMA mapping, status polling and power-failure behavior.

### Runtime PM, remove and recovery

- Draw PM get/put ownership for queue-idle, preparation failure, mapping failure, transfer timeout and normal completion. Prove no usage-count underflow or leaked reference.
- Keep clocks/reset/interconnect/PM-domain access available while children unregister and may issue shutdown commands.
- Stop new messages, drain queued/in-flight work, terminate/synchronize DMA, synchronize IRQ/work/callbacks, unregister controller/children, then release clocks/resets/IRQs/MMIO in hardware-safe order.
- On timeout/reset, restore CS inactive, clear FIFO/IRQ state, reinitialize controller and report one message completion exactly once.

### SPI capstone acceptance criteria

1. Show logic-analyzer evidence for all required modes, bit order, CS setup/hold and command/read continuity on a documented target.
2. Validate 4-bit and 12-bit word storage/packing separately from FIFO width; include final partial-word handling.
3. Compare PIO and DMA across transfer sizes; justify the threshold using throughput, latency and CPU cost.
4. Exercise full-duplex ADC capture with independent TX/RX DMA channels and per-channel IOMMU mapping.
5. Exercise SPI-NOR native SPI-MEM and generic fallback, including page boundary, erase boundary, dummy cycles and maximum operation size.
6. Inject DMA map/descriptor failure, timeout, FIFO overflow and controller reset; prove exact unwind and one completion.
7. Test runtime suspend/resume, active-message protection, late client-probe failure, concurrent client unbind and controller removal.
8. For audio SoCs, keep codec register control (SPI) separate from sample transport (I2S/TDM/SoundWire); include DSP firmware and power sequencing where applicable.

The SPI capstone is part of the six learning paths and dedicated driver lifecycle track; it does not replace I3C, USB, I2C, PCIe, audio, firmware IPC or the SoC integration exercises.


## I3C controller/client/hub capstone acceptance criteria

1. Register a controller with complete ops and prove bus_init() publishes controller identity/capabilities through i3c_master_set_info().
2. Validate a mixed I2C/I3C bus using each legacy Target's LVR; document 7-bit address ownership, reserved slots, static addresses and firmware assigned-address requests. Reject collisions; do not assume 10-bit I2C children are represented by the I3C DT binding.
3. Exercise RSTDAA, static-address assignment and ENTDAA. Record PID/BCR/DCR and assigned dynamic address before and after reset/re-enumeration.
4. Verify CCC support and distinguish broadcast/direct CCCs from Target-private transfers.
5. Request IBI slots, enable IBI, inject bursts up to and beyond pool capacity, disable and drain callbacks, then free. Prove payload/callback lifetime and PM behavior on all failures.
6. Trigger Hot-Join from an unaddressed Target; prove the IRQ path queues work and DAA runs under the bus maintenance lock, not in hard IRQ context.
7. Verify HDR modes using the controller/bus/Target intersection; include pure, mixed-fast and mixed-limited cases.
8. For MIPI HCI, test short read lengths 1–9 with IOMMU on/off, use safe bounce-buffer handling for controller DWORD writes, and validate mapping/copy-back/unmap failure paths.
9. Suspend with active transfer and pending IBI; prove ring RUN/STOP clear, RING_STATUS_RUNNING poll, IRQ synchronization, IBI drain and ring ENABLE ordering.
10. For an I3C hub, reserve downstream assigned-address slots in the parent bus, prove parent/virtual-bus lock order and IBI forwarding, and test child/controller removal.
11. Keep controller Target-mode support separate from peripheral/client drivers. Linux v7.4-rc5 has the latter; the historical target-mode v9 proposal is not a mainline API.
12. Integrate the SoC control plane: I3C for sensor/PMIC/DSP configuration and events; mailbox/RPMsg for DSP IPC; shared memory/DMA or a higher-bandwidth interface for firmware/data; I2S/TDM/SoundWire/HDA for audio samples. Validate clocks, resets, regulators, interconnect votes, runtime PM and wakeup.

Do not sign off from the userspace model alone. Require physical bus captures, target/controller revision, firmware schema validation, IRQ/PM traces, IOMMU evidence and repeated bind/unbind/suspend tests.


## Audio PCM/ASoC lifecycle integration — Lesson 24

For a PCM-capable SoC audio path, extend the generic driver lifecycle checklist with these ownership boundaries:

1. **Card/DAI topology:** prove the machine/card driver pairs the intended CPU DAI and codec DAI; document protocol, polarity, mastership, TDM slots, slot width, channel masks and clock providers.
2. **PCM constraints:** advertise only supported rates, formats, channels, period sizes and buffer sizes. Distinguish significant sample bits, physical storage width, FIFO access width and TDM slot width.
3. **DMA configuration:** derive direction from playback/capture, map the correct peripheral FIFO address, bus width and maxburst, and use the DMA channel's mapping device when required by its IOMMU topology.
4. **Period and pointer contract:** prove period callback cadence, pointer units (frames), residue granularity, wrap behavior and XRUN handling. Never use descriptor-level residue as though it were byte-accurate.
5. **DAPM and power:** trace the active signal graph and ensure required supplies, clocks, amplifiers and codec widgets are enabled in the correct order. A RUNNING PCM does not prove the analog route is active.
6. **DSP/firmware:** separate PCM sample transport from control IPC. Track FE/BE state, topology, firmware readiness, shared-memory ownership, mailbox/RPMsg errors and recovery.
7. **Failure unwind:** inject errors at every hw_params/prepare stage. Make hw_free safe after partial failure and repeated hw_params; release only resources owned by the stream.
8. **Teardown:** stop new triggers, quiesce DMA, synchronize callbacks, release ASRC/DSP contexts, disable DAI/codec routes, drop runtime-PM references and only then free PCM/DMA state.
9. **Validation:** include playback and capture, channel mapping, S16/S24/S32, TDM, repeated start/stop, concurrent streams, suspend/resume, DSP reset, XRUN recovery, KASAN/KCSAN/lockdep and real pin-level clock/data capture where hardware is available.

Capstone additions: implement or review a DMAengine PCM client; prove cyclic period and residue behavior; inspect DAPM graph transitions; reproduce a repeated-hw_params ownership failure; and write a source-backed root-cause report for an audio XRUN or silent-path issue.

## SoundWire controller/Peripheral and audio lifecycle integration — Lesson 25

Add these requirements to the SoC audio driver lifecycle capstone:

1. **Topology and identity:** document controller ID, link ID, Peripheral 48-bit DEVID, firmware match data, assigned device number, Master/Peripheral port numbers and channel masks. Verify enumeration separately from driver binding.
2. **Capabilities:** record Master-supported clock frequencies/gears, default row/column/frame rate, dynamic frame/clock-scaling support, Peripheral port capabilities, data-port numbers, lane maps and multi-link support. Do not infer support from another revision or a marketing name.
3. **Stream ownership:** allocate one stream runtime and define which ASoC DAI owns the Master and Peripheral runtimes. Track CONFIGURED/PREPARED/ENABLED/DISABLED/DEPREPARED/RELEASED transitions; make repeated hw_params/hw_free and partial failure idempotent.
4. **Bandwidth:** calculate raw payload per stream, then inspect generic allocator row/column, per-rate grouping, hwidth, control-column reservation, lane selection, HSTART/HSTOP and transport parameters. Preserve aggregate bandwidth for already-running streams.
5. **Bank switching:** program the inactive bank, preserve existing active ports, run pre/post callbacks, wait for completion and coordinate all links. If a later link fails, restore every software bandwidth/lane snapshot but do not blindly rewind bank state already changed in hardware.
6. **Multi-link locking:** write an explicit lock order for bus_lock, msg_lock, controller SHIM lock, Peripheral sdw_dev_lock and DSP IPC locks. Test shared-SHIM SYNC arm/SYNCGO and avoid sleeping/firmware waits while holding a lock needed by callbacks.
7. **DSP/PCM data path:** distinguish SoundWire control messages from audio transport. Document PDI/ALH/SHIM/DSP ownership, firmware stream parameters, PCM DMA/FIFO path (if present), IOMMU mapping device and clock/interconnect dependencies.
8. **Runtime PM and clock stop:** prove the ClockStopNow completion, threaded IRQ/status clearing, frame-generator stop, hclk gating and wake/resume sequence. A completed command interrupt is not proof that every subsequent status access has finished or the frame generator has stopped.
9. **Failure unwind and removal:** stop new triggers, disable/deprepare ports, synchronize bank state, drain IRQ/work/deferred messages, remove runtimes, release DSP/PDI resources and only then gate clocks/free Master or Peripheral state.
10. **Validation matrix:** test one and multiple streams, 44.1/48/96 kHz, S16/S24/S32, playback/capture, all active channel masks, multi-link aggregation, second-link failure, repeated prepare/deprepare, DSP restart, clock-stop/resume, parity/bus-clash, bank-switch timeout and repeated bind/unbind. Require physical frame/control capture and real PCM measurements where hardware is available.

Senior capstone: inject a failure after link 0 has switched banks but before link 1 completes prepare. Produce a source-backed proof that software bandwidth reservations and lane assignments roll back, bank state remains consistent with hardware, active streams are preserved, and no DSP/IRQ callback can access freed state.



## HDA controller/codec/PCM lifecycle capstone — Lesson 26

1. **Controller ownership:** document PCI/platform resources, BAR/MMIO, DMA mask, CORB/RIRB allocation, stream descriptors, IRQs and reset/PM dependencies.
2. **Codec identity and topology:** record CAD, vendor/device/revision, NIDs, function groups, pin defaults, converter capabilities and board-specific routing. Keep CAD/NID/tag/substream namespaces separate.
3. **Verb path:** prove command serialization, CORB producer/consumer ownership, RIRB drain and solicited-response matching. Test timeout, codec absent, ring full/overrun and unsolicited event bursts.
4. **PCM stream:** validate stream descriptor allocation, stream tag, SDnFMT, converter format/stream ID, channel count and supported rate/format constraints.
5. **BDL/DMA:** validate 128-byte BDL base alignment, DMA mask, address+length overflow, entry length, IOC cadence, buffer lifetime and architecture-appropriate DMA ordering. Distinguish BDL entries from ALSA periods.
6. **Position/XRUN:** compare LPIB/position-buffer movement, IRQ cadence, PCM pointer units and residue granularity. Reproduce underrun/overrun without assuming position is byte-accurate.
7. **Signal route:** prove DAPM/widget power, selector, pin control, amp mute, external supply and physical link data. A RUNNING PCM is not proof of sound.
8. **Unsolicited events:** prove event enable, RIRB dispatch, workqueue lifetime, codec reference and jack-wakeup policy.
9. **PM/reset:** test active stream stop, verb drain, IRQ/work synchronization, ring context restore/reinit, codec re-sync, jack wake and clock/power sequencing.
10. **Teardown:** block new verbs/triggers, stop stream hardware and wait idle, synchronize IRQ/work, release tags, BDL and PCM memory, then unregister codec/controller. Inject failure after every acquisition.
11. **Validation:** run playback/capture, S16/S24/S32, multiple streams, repeated hw_params, XRUN recovery, codec event bursts, suspend/resume and repeated bind/unbind. Use ALSA status, kernel logs, tracepoints and physical pin capture where available.

Senior capstone: demonstrate that a codec unsolicited-response worker and PCM close cannot race controller removal into a freed codec, BDL or MMIO mapping. Provide a source-backed lock/lifetime graph and fault-injection matrix.


## DSP firmware / IPC / audio-offload lifecycle capstone — Lesson 27

1. **Remoteproc ownership:** record rproc object references separately from boot/power references; balance every successful boot with shutdown and every get with put.
2. **Firmware/resource table:** verify ELF class/machine/entry, segment DA ranges, resource-table bounds/version, carveout alignment/overlap, vring size/alignment/notify IDs and trace-buffer policy. Reject integer overflow and out-of-window addresses.
3. **Addressing/security:** document DSP DA, Linux PA, CPU VA and DMA/IOVA translations. Prove IOMMU/firewall isolation and restrict DSP access to explicitly assigned regions; treat remote-originated data as untrusted.
4. **RPMsg protocol:** define magic/version/length/type, endianness, sequence, boot epoch, capability negotiation, error namespace, timeout, cancellation and idempotency. Validate every inbound field before dispatch; keep RX callbacks bounded and avoid blocking send in IRQ context.
5. **Mailbox/virtqueue:** distinguish notification from payload. Prove descriptor/payload visibility before kick, completion visibility before consume, mailbox TX payload lifetime through completion and safe ring shutdown/IRQ drain.
6. **Cache/DMA ownership:** identify coherent/non-coherent regions and exact cache/DMA sync APIs; do not treat CPU barriers or mailbox interrupts as cache maintenance. Use the correct DMA mapping device and direction.
7. **Audio integration:** keep FE/BE, DSP control IPC, PCM sample DMA/shared buffers, DAI clocks/slots and codec routing distinct. A DSP START acknowledgement is not proof of DMA periods or physical audio.
8. **Crash recovery:** inject remote crash with outstanding request and active PCM. Advance boot epoch, reject stale responses, fail transactions, stop/quiesce DMA/DAI, preserve crash evidence, reload firmware, re-enumerate channels and re-negotiate before restart.
9. **Power/system integration:** document clock/reset/regulator/genpd/device-link and SCMI provider dependencies. Suspend only under an explicit stream retention/stop policy; ensure mailbox clocks and IRQ wake behavior are valid.
10. **Teardown:** block new commands, stop streams, drain virtqueues/IRQs/work/callbacks, destroy endpoints and release remote power/memory only after no asynchronous user can access the objects.
11. **Validation:** firmware version/resource-table audit, malformed messages, ring exhaustion, delayed/lost/duplicate responses, DSP reset during DMA, IOMMU fault, repeated boot/shutdown, suspend/resume, concurrent PCM streams and physical clock/data capture where available.

Senior capstone: construct a lock/lifetime graph proving that PCM close, RPMsg RX, DSP crash notification and remoteproc remove cannot deadlock or use freed state. Demonstrate epoch-based stale-response rejection and exact rollback after each partial acquisition.


## Lesson 28 integration — network-device lifecycle capstone
- Define netdev private-state ownership, registration publication and ndo_open partial-init flags.
- TX: SKB ownership on OK/BUSY, head/fragment DMA mapping, partial-failure unwind, descriptor barriers, completion and BQL.
- RX: buffer refill, descriptor ownership, NAPI budget, XDP action, GRO handoff and replenishment.
- PHY/PCS/phylink: interface mode, link transitions, reset/clock dependencies and MDIO management.
- Recovery: stop submissions, mask/synchronize IRQ, drain NAPI/work/timers, prove DMA idle, unmap/reclaim rings, then release netdev.
- Validation: queue exhaustion, mapping failure, IOMMU fault, RX burst, link flap, suspend/resume, AER/reset, XDP redirect and unbind under traffic.
- Evidence gate: userspace model does not substitute for physical DMA/NAPI/PHY/XDP testing.

## Lesson 29 capstone integration — filesystem and storage lifetime

Add these checks to the driver lifecycle/capstone review:
- Distinguish page-cache folio ownership from block bio/request and DMA-mapped SG ownership.
- Verify fsync/fdatasync error propagation and directory durability after namespace changes.
- Exercise filesystem writeback while a PCIe/NVMe controller resets or is removed.
- Drain filesystem workers, outstanding I/O, callbacks and references before releasing device-private state.
- Test mount namespace, bind-mount, open-file and mmap/GUP-pin lifetimes during unmount.
- Do not claim a userspace page-cache model validates VFS locking, filesystem crash consistency or hardware durability.

Next integration milestone: Lesson 30 block/blk-mq/NVMe request lifecycle and DMA ownership.


## Block/blk-mq/NVMe lifecycle integration — Lesson 30

1. **Queue limits:** prove logical/physical block size, max sectors/bytes, max segments, segment boundary, DMA alignment and discard/write-zeroes capabilities against actual command/descriptor limits.
2. **Ownership:** document bio → request → tag/hctx → driver command → completion ownership; prove exactly-once completion across normal IRQ, timeout, abort and reset.
3. **DMA:** use the correct DMA device/direction; program mapped SG count/lengths, not original input count; retain mappings until completion or proven hardware quiescence.
4. **PRP/SGL:** calculate first-page offset, PRP1 coverage, data slots and chain-pointer slots. Test aligned and unaligned maximum transfers.
5. **Queue lifecycle:** define freeze/quiesce/unquiesce lock order; synchronize queue membership with hctx lifetime; do not assume RCU retaining request_queue retains nested queue resources.
6. **Durability:** trace filesystem preflush/FUA through block and NVMe command; validate volatile cache, power-loss protection and delayed writeback error propagation. Successful write() is not a persistence proof.
7. **Recovery:** for AER/surprise removal stop submissions, freeze/quiesce, mask/synchronize IRQs/pollers, stop bus mastering, prove DMA idle, complete outstanding requests, unmap/free, then release namespace/controller state.
8. **Validation:** inject queue exhaustion, mapping failure, timeout, abort race, reset during completion, namespace removal during unquiesce, IOMMU fault, unaligned PRP boundary and repeated reconnect. Use KASAN/KCSAN/lockdep/fault injection where available.

Senior capstone: reproduce the blk-mq queue-removal race described by commit 495f22c5 on PREEMPT_RT or a deterministic model; prove the lock protects list removal and nested hctx lifetime. Separately calculate PRP capacity for nonzero first-page offsets and prove queue limits cannot exceed descriptor capacity.


## NVMe host/target/fabrics lifecycle integration — Lesson 31

1. **Role separation:** document host controller, target subsystem, namespace, port and transport ownership. Do not conflate TCP socket state with NVMe controller state.
2. **Queue generation:** prove old completions, pollers, IRQs and transport callbacks cannot act on a newly allocated queue/CID generation.
3. **DMA/PRP/SGL:** validate first-page offset, PRP1 coverage, chain slots, list-page boundaries, mapped SG count, DMA mask and queue limits. Keep mappings until completion or transport/hardware quiescence.
4. **Transport differences:** document PCIe BAR/DMA/MSI-X/reset, TCP socket/PDU/reconnect, RDMA QP/MR/CQ, or FC association/link event lifetimes separately.
5. **ANA/multipath:** validate namespace identity, ANA transitions, policy selection, inaccessible/persistent-loss handling and failover under outstanding I/O.
6. **Target backend:** stop new commands, drain inflight target requests and transport work, then release namespace/backend references. Configfs removal is not proof all commands completed.
7. **Security:** separate TLS channel protection, DH-HMAC-CHAP peer authentication and target host authorization. Test malformed credentials, failed handshake, secret rotation, reconnect and no-downgrade policy.
8. **Recovery:** freeze submissions, quiesce queues, stop transport/hardware, synchronize IRQ/poll/work/callbacks, complete each request exactly once, release DMA/MR resources, recreate queues and refresh Identify/ANA/security before resuming.
9. **Performance:** characterize p99 latency, queue depth, CPU/NUMA placement, transport CPU cost, reconnect time and failover interruption. Record workload, block size and path state.
10. **Validation:** inject timeout, duplicate/delayed completion, stale generation, IOMMU fault, PRP boundary, TCP disconnect, RDMA QP error, FC link loss, ANA change, target removal and auth failure. Userspace models do not substitute for transport/hardware testing.

Senior capstone: demonstrate that target namespace removal, NVMe/TCP reconnect, DH-HMAC-CHAP secret rotation and a late command completion cannot leak secrets, double-complete a blk-mq request or access freed queue/backend state.


## Graphics/GPU capstone extension — Lesson 32

Add a DRM/KMS pipeline exercise after the storage/NVMe capstones:
1. Model connector/bridge/encoder/CRTC/plane topology and framebuffer layout.
2. Implement atomic_check constraints for format, scaling, shared PLL and interconnect bandwidth.
3. Model nonblocking commit, framebuffer pinning, fence completion and vblank event lifetime.
4. Exercise prepare/arm failure rollback and prevent old BO release before scanout completion.
5. Design dma-buf sharing across camera/GPU/display with per-device mappings and explicit producer/consumer fences.
6. Design unplug/reset: stop new commits/jobs, quiesce DMA/scanout, mask and synchronize IRQs, drain work, resolve fences/events and release BOs only after references are gone.

Validation status for this lesson: userspace lifecycle model only; no DRM ioctl, KUnit/IGT/VKMS/QEMU or physical GPU/display validation is claimed.


## Rust/C driver lifecycle integration — Lesson 34

1. **Probe ownership:** enumerate each acquired resource and define its owner after every fallible step. Validate partial-probe failure points.
2. **Address stability:** identify C-retained pointers, intrusive nodes and self-references. Use supported pin-init only when the API requires a stable address.
3. **Callbacks:** specify execution context, reentrancy, unregister semantics and the barrier that drains in-flight callbacks before state release.
4. **Synchronization:** map process/IRQ/workqueue contexts; ensure lock and destructor behavior is legal in every context.
5. **DMA:** distinguish Rust object lifetime from DMA mapping lifetime and hardware ownership. Timeout is not a DMA-idle proof.
6. **Runtime PM:** coordinate worker lifetime and device power references; a live Rust reference does not imply clocks/power remain enabled.
7. **FFI boundary:** keep raw bindings/unsafe blocks small, document invariants and expose safe subsystem abstractions to leaf drivers.
8. **Validation:** test probe fault injection, callback-after-unregister, concurrent remove, suspend/resume, timeout/reset, IOMMU faults and repeated bind/unbind with KASAN/KCSAN/lockdep/DMA API debug where supported.

Senior capstone: design a Rust-facing mailbox or DMA abstraction for a C subsystem. Prove pointer stability, callback drain, error unwind, PM state, mapping lifetime and remove ordering. Rust type checking alone does not prove hardware lifecycle safety.


## Security and trust-boundary lifecycle integration — Lesson 35

1. **Authority:** document the target user namespace for each privileged operation; never equate UID 0 in a child namespace with host authority.
2. **Open versus operation checks:** define whether authorization occurs at open, each ioctl, or both, and specify revocation behavior for existing file descriptors and in-flight work.
3. **Ioctl ABI:** validate command, version, size, compat layout, reserved fields, pointer copies, overflow, alignment, offsets, enum values and device state before acting.
4. **Firmware IPC:** treat firmware as a separate trust boundary. Use kernel-owned handles and bounded shared-memory windows; validate every message and never forward arbitrary userspace physical/IOVA addresses.
5. **DMA isolation:** document DMA masks, IOMMU domain, allowed buffers, map/unmap lifetime and reset/quiescence guarantees. Authorization does not prove DMA containment.
6. **Observation surfaces:** inventory debugfs, sysfs, tracepoints, mmap, crash dumps and logs for secret or user-data exposure; apply consistent policy and redaction.
7. **Policy composition:** map DAC, capabilities, device-cgroup, seccomp and LSM decisions. Identify which layer owns each decision and how denial is diagnosed.
8. **Concurrency/revocation:** test policy changes, fd passing, concurrent ioctl/close, reset, remove, firmware crash and outstanding callbacks; define behavior of operations already in flight.
9. **Validation:** combine KUnit for internal helpers, kselftest for namespaces/seccomp/device ABI, syzkaller for ioctl parsing, audit evidence, sanitizers and IOMMU fault injection where available.

Senior capstone: threat-model a container-accessible DSP control device. Prove that a namespace-local privileged process cannot turn the driver into a host-authority confused deputy, escape its firmware memory window, or retrieve protected buffers through debug interfaces.


## eBPF observability and driver diagnostics

Use [Lesson 36 — eBPF architecture and observability](lessons/00-foundations/lesson-36-ebpf-verifier-btf-core-maps-tracing.md) before adding dynamic instrumentation to a driver-debug workflow.

Design rules:
- Prefer subsystem tracepoints when their event contract answers the question; use fentry/fexit or kprobes only when the required evidence is not exposed elsewhere.
- Correlate asynchronous DMA/firmware work with stable request IDs and reset generations, not recycled pointers alone.
- Aggregate high-rate IRQ/period/completion events in per-CPU maps; sample detailed events and count ring-buffer reservation failures.
- Never infer DMA quiescence from an observed event. Driver/hardware synchronization establishes ownership and teardown safety.
- Do not emit PCM payloads, keys, raw kernel pointers or firmware secrets. Treat maps, pinned links and BPF FDs as privileged resources with explicit lifetime/cleanup.
- Measure instrumentation overhead and event loss under load. Verifier acceptance proves constrained execution properties, not semantic correctness or complete observability.


## Lesson 37 integration — XDP/AF_XDP packet-buffer lifecycle

1. Document owner for each RX frame through DMA, XDP, skb, TX, redirect, AF_XDP and recycle; one owner at a time.
2. Validate DMA sync direction and non-coherent cache transitions. DMA address is not CPU pointer; UMEM mapping must outlive kernel/device references.
3. Redirect-capable NAPI must call xdp_do_redirect() then xdp_do_flush() before napi_complete_done().
4. Validate XSKMAP device/queue match, SPSC serialization, FILL starvation, completion drain, UMEM bounds and no duplicate frame publication.
5. On reset/remove stop submissions, synchronize IRQ/NAPI, stop bus mastering, drain descriptors and prove DMA idle before freeing pools/UMEM.
6. Check multi-buffer/metadata features; do not assume checksum/VLAN/hash/timestamp survives every redirect.
7. Measure per-queue drops, redirect errno, p99, NUMA, NAPI budget and cycles/packet. Generation IDs aid diagnosis but do not replace quiescence.


## Lesson 38 integration — sched_ext and scheduler lifecycle

1. Treat `select_cpu()` as a validated placement hint, not an unconditional binding.
2. Distinguish enqueue from dispatch; direct insertion into a local DSQ can skip enqueue callback.
3. Compare global, local/per-LLC and custom DSQs for contention, locality, imbalance and work conservation.
4. Implement cgroup weight/bandwidth semantics explicitly if the BPF scheduler claims to preserve those controls.
5. Test CPU hotplug, affinity restrictions, migration-disabled tasks, task exit and scheduler unload together.
6. Use sched_ext dump/events and scheduler tracepoints; instrumentation loss/overhead must be measured.
7. For audio/DSP and network workloads, measure p99/p99.9 runnable latency, deadline misses, IRQ affinity, migrations, CPU capacity and NUMA locality—not only throughput.
8. Prove safe abort/fallback and task/scheduler object lifetime before tuning performance.


## Lesson 39 integration — tracing and performance evidence

1. Trace semantic boundaries: request submit, descriptor publish, doorbell, IRQ, completion, timeout, reset and recovery.
2. For audio correlate DMA completion, IRQ/threaded IRQ, ALSA period notification, task wakeup/switch and next submission; do not equate a callback with analog output.
3. For firmware IPC distinguish firmware execution time from host scheduling/workqueue delay; use sequence and reset-generation IDs.
4. Select tracepoint before kprobe when semantic fields suffice; narrow function_graph scope and quantify observer effect.
5. Record trace clock, CPU migration, per-CPU buffer loss, filters, event rate and consumer lag. Missing trace event is not proof of missing hardware completion.
6. Report p50/p90/p99/p99.9/max with sample count and workload duration; avoid treating a short-run maximum as a worst-case bound.
7. Tracepoints and counters improve diagnosis but do not establish DMA quiescence or replace reset/teardown synchronization.


## Lesson 40 integration — testing and reliability evidence

1. KUnit tests production helpers and internal state invariants; do not duplicate algorithms in tests.
2. kselftest validates userspace ABI, ioctl, permissions, compat and lifecycle behavior; record SKIP separately from PASS.
3. Inject failure after every probe acquisition and prove reverse unwind, IRQ synchronization, work cancellation, PM balance and device quiescence.
4. Use KASAN/KCSAN/UBSAN/KFENCE/lockdep for their distinct CPU-side bug classes; none proves DMA engine bounds or device stop semantics.
5. Use syzkaller in disposable VMs for malformed ioctl and syscall state-space exploration; minimize and retain reproducible programs.
6. For PCIe/audio DMA, test reset generations, late completions, IOMMU faults, FLR/AER, runtime PM and hot-unplug; software models cannot prove endpoint behavior.
7. Combine mocked tests (fast and deterministic) with real hardware tests (integration evidence); explicitly state each layer's blind spots.
8. Every upstream fix should include a minimal reproducer, exact config/commit, root cause, regression test, honest test evidence and justified Fixes/stable tags.


## Lesson 41 integration — memory reliability and DMA ownership

1. Select memory APIs by guarantee: object allocation, physically contiguous pages, virtual contiguity and device DMA mapping are different requirements.
2. Document GFP context and reclaim recursion; preallocate bounded resources where latency-critical paths cannot sleep.
3. Track page pins and long-lived DMA mappings because they can constrain migration/compaction and increase system-wide fragmentation.
4. Separate CPU object lifetime, DMA mapping lifetime and endpoint transaction lifetime. Coherent memory does not eliminate ordering or quiescence requirements.
5. On reset, prove DMA quiescence, synchronize IRQ/NAPI/work, drain stale completions and advance queue generation before reusing buffers.
6. Correlate buddyinfo/pagetypeinfo, PSI, memcg counters, page_owner and kmem events; no single snapshot proves a leak or fragmentation cause.
7. Validate audio/DSP buffers under memory pressure, firmware restart, runtime PM, stream teardown and sustained soak. Measure latency and memory footprint together.


## Memory translation and accelerator-sharing design gate (Lesson 42)

Before a driver uses process memory or device-local memory, document:
- Whether the interface is explicit DMA mapping, pinned pages, HMM/device-private memory or SVA/PASID; do not mix their contracts.
- Who owns each mapping and reference, and how unmap/invalidation is synchronized with device work.
- Whether ATS/device translation caches exist and how invalidation completion is acknowledged.
- How migration, long-term pins, memcg pressure, NUMA locality and reset/FLR affect the allocation.
- The required order for stopping submissions, quiescing hardware, draining completions, invalidating device translations, unmapping IOMMU state and releasing pages.
- How tests prove CPU TLB correctness separately from device DMA/translation correctness.

**Lesson 42 reference:** [Advanced Memory Management: Page Tables, TLBs, NUMA, HMM and Device Memory](lessons/00-foundations/lesson-42-advanced-memory-management-page-tables-tlb-numa-hmm-device-memory.md). No hardware capability should be assumed without the target device and platform specification.


## Memory pressure and reclaim integration (Lesson 43)

Before selecting DMA pool strategy, document how buffers interact with reclaim, compaction and memcg:
- Bound long-lived coherent/streaming buffers and account them to the intended device/cgroup lifetime.
- Avoid allocating on period/IRQ-critical paths; define preallocation fallback and failure behavior.
- Track pins, DMA mappings, IOMMU mappings and outstanding device transactions separately.
- During reset/remove: stop producers, quiesce firmware/device DMA, drain IRQ/work, unmap and unpin before returning memory to allocators.
- Measure PSI, memcg events, direct/kswapd scans, refaults, compaction and audio/accelerator p99 latency together.
- Test memory.high/max, allocation failure, swap/writeback stalls, repeated reset and suspend/resume. KASAN/KCSAN do not prove DMA quiescence.

Reference: [Lesson 43](lessons/00-foundations/lesson-43-linux-memory-reclaim-compaction-mglru-memcg-psi.md).


## Lesson 44 integration — memcg, tenant quotas and device lifetime

1. Distinguish task membership, page/folio charge ownership, kernel-object accounting and device-context lifetime; do not assume they move together.
2. Document whether driver allocations are charged to the initiating task, a device-wide pool or a kernel context; expose bounded per-context quotas even when kernel accounting cannot follow tenant identity precisely.
3. Treat memory.high as reclaim/throttle pressure and memory.max as a hard charge boundary; provide deterministic setup failure rather than allocating in audio/IRQ-critical paths.
4. For shared pools, enforce queue/descriptor quotas and prevent one tenant monopolizing hardware slots; for per-context pools, account memory overhead and teardown complexity.
5. On task exit/cgroup migration/remove: stop submissions, revoke user access, quiesce firmware/device DMA, drain IRQ/work, unmap IOMMU, unpin pages and release context only after outstanding references drain.
6. Test cgroup OOM, allocation failure, memory.high, swap/writeback, reset, FLR, runtime PM and hot-unplug. Cgroup deletion and CPU sanitizers do not prove endpoint quiescence.
7. Correlate memory.events.local, PSI, pool occupancy, IOMMU faults, outstanding descriptors and audio p99/XRUNs. Never add overlapping memory.stat fields.

Reference: [Lesson 44](lessons/00-foundations/lesson-44-memory-cgroups-container-isolation-oom-accounting.md).


## Lesson 45 integration — memory accounting and object lifetime

1. Model task membership, charge attribution, allocator ownership, object references and device transaction ownership as separate lifetimes.
2. Do not infer a leak from post-exit page-cache/slab counters; distinguish dirty/writeback cache, references, per-CPU slab state and RCU-delayed free.
3. Maintain per-device/per-context pool occupancy, quota, outstanding descriptor, pinned-page, DMA/IOMMU mapping and firmware-handle counters; memcg is not a complete device resource ledger.
4. On close/remove/reset: reject submissions, revoke user access, quiesce endpoint/firmware, synchronize IRQ/work, drain completions, invalidate mappings, unpin pages and release objects only after final references drain.
5. Never hold a spinlock across firmware waits or synchronous work cancellation that needs the same lock; make teardown idempotent and generation-aware.
6. Compare shared bounded pools with per-context pools for memory footprint, allocation jitter, tenant fairness, fragmentation and teardown complexity.
7. Validate with KUnit state-machine tests, kselftest ABI/lifecycle tests, allocation fault injection, KASAN/KCSAN/lockdep, page_owner/kmem evidence and physical endpoint reset/hot-unplug tests. CPU sanitizers do not prove no late DMA.

Reference: [Lesson 45 — Kernel Memory Accounting, SLUB, Page Cache and Cgroup Lifecycle](lessons/00-foundations/lesson-45-kernel-memory-accounting-slab-page-cache-and-cgroup-lifecycle.md).


## Lesson 46 integration — page cache, writeback and storage lifecycle

1. Distinguish buffered write acceptance, block completion and durable persistence; define the application's fsync/fdatasync and recovery contract.
2. Trace filemap/folio dirtying through filesystem writepages/iomap, bio, blk-mq and NVMe completion; do not infer filesystem latency from block latency alone.
3. Direct I/O is not universally zero-copy or alignment-independent; query and honor target filesystem/device alignment and serialize overlapping mmap/buffered/direct access according to filesystem contract.
4. For audio capture and DSP logs, keep filesystem work out of IRQ context; use bounded producer/consumer queues, explicit backpressure and a documented durability policy.
5. On controller reset, freeze queues and drain/fail requests; propagate writeback errors and reject stale completions before request/tag reuse.
6. Validate dirty throttling, fsync tail latency, writeback errors, concurrent truncate/mmap/direct I/O, NVMe timeout/reset and power-loss semantics separately.
7. Combine KUnit/kselftest, filesystem/block fault injection, tracepoints, syzkaller filesystem coverage and real NVMe testing; no CPU sanitizer proves device persistence or DMA quiescence.

Reference: [Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md).


## Lesson 46 integration — page cache, writeback and storage lifecycle

1. Distinguish buffered write acceptance, block completion and durable persistence; define the application's fsync/fdatasync and recovery contract.
2. Trace filemap/folio dirtying through filesystem writepages/iomap, bio, blk-mq and NVMe completion; do not infer filesystem latency from block latency alone.
3. Direct I/O is not universally zero-copy or alignment-independent; query and honor target filesystem/device alignment and serialize overlapping mmap/buffered/direct access according to filesystem contract.
4. For audio capture and DSP logs, keep filesystem work out of IRQ context; use bounded producer/consumer queues, explicit backpressure and a documented durability policy.
5. On controller reset, freeze queues and drain/fail requests; propagate writeback errors and reject stale completions before request/tag reuse.
6. Validate dirty throttling, fsync tail latency, writeback errors, concurrent truncate/mmap/direct I/O, NVMe timeout/reset and power-loss semantics separately.
7. Combine KUnit/kselftest, filesystem/block fault injection, tracepoints, syzkaller filesystem coverage and real NVMe testing; no CPU sanitizer proves device persistence or DMA quiescence.

Reference: [Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md).


## Storage driver lifecycle extension — blk-mq and NVMe

Use [Lesson 47](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md) as the storage-driver lifecycle reference.

1. Define queue limits, DMA masks, segment constraints, queue depth and hardware queue topology from documented device capabilities.
2. Trace bio → request/tag → queue_rq → SQ publication/doorbell → CQE → exactly-once request completion.
3. Validate DMA address mapping, ordering, coherent queue memory versus streaming payload mappings, and IOMMU behavior.
4. Correlate blk-mq queue mapping, MSI-X affinity, CPU/NUMA locality and p99 latency.
5. Design timeout/abort/reset so dispatch freezes, IRQ/polling paths synchronize, outstanding requests terminate exactly once, DMA is quiesced and stale CQEs cannot target reused tags.
6. Exercise surprise removal, PCIe AER, runtime/system PM, controller reset, namespace removal and filesystem writeback error propagation.
7. Validate with KUnit state-machine tests, blktests, tracepoints, fault injection, lockdep/KASAN/KCSAN and physical hardware tests; userspace models do not prove DMA safety.

Reference: [Lesson 47 — blk-mq and NVMe recovery](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md).

## NVMe multipath lifecycle capstone extension

Use [Lesson 48 — NVMe Multipath and ANA](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md) to extend the storage capstone:

1. Model subsystem, controller, namespace, namespace-head and path identity independently.
2. Build a state table for optimized, non-optimized, inaccessible, persistent-loss and change ANA states.
3. Trace bio selection, no-path requeue, ANA refresh and requeue work in the exact target kernel.
4. Prove timer/work/SRCU/reference teardown before controller/path memory is released.
5. Test multiple paths to one namespace in a disposable NVMe-oF environment; verify checksums and bounded application latency through a controlled path failure.
6. Separately test reservation conflicts and ambiguous write completion; do not assume multipath provides exactly-once application semantics.

Reference: [Lesson 48 — NVMe multipath](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md).


## Capstone 11 — NVMe-oF host/target and transport lifecycle

Use [Lesson 49 — NVMe-oF transports and target architecture](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md) as the source map. In a disposable VM, configure an nvmet loopback namespace, then (where networking is available) a two-VM TCP target/host. Record host NQN, subsystem NQN, target port, host ACL, namespace backend and all queue/transport resources. Compare TCP with RDMA/FC conceptually or on supported lab hardware; never infer RDMA/FC correctness from a TCP loopback run.

Required ownership ledger: block request/bio, transport request, socket or RDMA work request/registered pages or FC exchange, controller/queue, target request, backend bio and namespace/configfs references. Exercise timeout during CONNECTING, target restart, auth renegotiation across admin/I/O queues, host disconnect and backend failure. Prove command-ID retirement, exactly-once request completion, parser/socket/CQ quiescence, lock order, key lifetime, DMA unmap/unpin and backend release ordering. Validate with KASAN/KCSAN/lockdep, protocol fuzzing, blktests and checksums in disposable storage. Hardware-dependent RDMA/FC, real fabric and firmware-backed backend tests must be separately recorded; do not claim them from a VM/TCP exercise.


## NVMe-oF security and tenant-isolation lifecycle extension

Use [Lesson 50 — NVMe-oF security and multi-tenant isolation](lessons/00-foundations/lesson-50-nvme-of-security-authentication-tls-isolation-multitenancy.md).

1. Keep peer authentication, host/subsystem authorization, transport confidentiality and namespace permission separate.
2. Verify DH-HMAC-CHAP does not imply encryption; document TLS/protection on every hop.
3. Enumerate controller-wide secret readers/writers across admin and I/O queues; establish lock order, call context, rotation and error cleanup.
4. Account controller, queue, pinned memory, network and backend resources by durable tenant identity through reconnect and partial failure.
5. Exercise unauthorized host, wrong secret, cross-tenant namespace attempt, key rotation race, target removal and reconnect storm.
6. For RDMA, prove work/CQ quiescence and registration invalidation before unpinning pages.
7. Validate with KASAN/KCSAN/lockdep, negative kselftests, KUnit, fuzzing and disposable VM experiments.

 
## Capstone 12 — NVMe-oF resilience and recovery review

Use Lesson 51 to produce a transport-neutral failure matrix for TCP, RDMA and FC. Include discovery loss, controller reset, queue timeout, target restart, one-path ANA transition, namespace removal and host shutdown. For each case specify: state transition, retry budget, request outcome certainty, callbacks to drain, DMA/registration lifetime, data-integrity oracle, observability and recovery-time objective.

Do not treat ping, TCP reconnect or controller LIVE as proof that namespace I/O is healthy. Do not replay an ambiguous write without command/protocol-specific justification. Validate with disposable targets and fault injection; mark transport and hardware-dependent checks explicitly.


## Capstone 13 — NIC RX/TX lifecycle and NVMe/TCP data-path integration

Use [Lesson 52 — Linux networking data path](lessons/00-foundations/lesson-52-linux-networking-data-path-napi-gro-rss-tcp-nvmeof.md).

1. Document NIC queue creation, DMA descriptor ownership, IRQ affinity, NAPI scheduling/poll and interrupt rearm for the actual selected driver.
2. Trace one NVMe/TCP flow through RSS, GRO, TCP receive and transport PDU parsing; identify which steps are generic and which are driver/transport-specific.
3. Establish CPU/NUMA mapping across NIC RX queue, MSI-X vector, NAPI CPU, RPS/RFS, NVMe queue and application.
4. Prove reset/remove ordering: stop hardware DMA, quiesce IRQ/NAPI/work, retire descriptors, release skb/page_pool references, unmap DMA and only then free memory.
5. Compare copy-based and scatter-gather/zero-copy approaches using measured CPU, DRAM, p99 latency, power and object lifetime.
6. Test backpressure and overload with bounded buffers, retransmission/loss, target pause and reconnect. Verify no double completion, stale DMA, unbounded retries or checksum mismatch.
7. For audio/SoC integration, correlate NIC softirq and interconnect/DRAM pressure with DMIC period deadlines and DSP DMA completion. Do not attribute XRUNs to networking without controlled A/B evidence.
8. Use KASAN/KCSAN/lockdep, tracepoints and disposable traffic tests. Hardware-dependent DMA and reset claims require the real NIC/platform and must be recorded separately.



## Capstone 14 — TCP congestion, pacing and NVMe/TCP deadline integration

Use [Lesson 53 — TCP internals and congestion control](lessons/00-foundations/lesson-53-linux-tcp-internals-congestion-control-pacing-nvmeof.md).

1. Trace one NVMe/TCP command across block request, transport request, socket write queue, TCP sequence space, qdisc, peer parser and response.
2. Maintain separate clocks/ownership for block timeout, NVMe timeout, transport timeout and TCP retransmission; prove cancellation and exactly-once completion.
3. Compare CUBIC and BBR with fq and the deployment default on a disposable veth/netem or two-VM topology. Measure throughput, RTT, retransmits, fairness and p50/p99/p99.9.
4. Include mixed RTT flows, competing traffic, loss/reordering, receiver backpressure and target pause; avoid replaying writes with ambiguous completion.
5. Correlate TCP/qdisc/socket state with NVMe/block completion and target backend time.
6. For SoC integration, run controlled DMIC/DSP load and correlate audio period deadlines, NIC IRQ/softirq, DRAM/interconnect and storage tail latency.
7. Validate timer/socket/request teardown with KASAN/KCSAN/lockdep and fault injection. Mark physical network and hardware tests separately.


## Capstone 15 — NIC TX queue, BQL and qdisc lifecycle

Use [Lesson 54 — qdisc, AQM, ECN and BQL](lessons/00-foundations/lesson-54-linux-qdisc-traffic-control-aqm-ecn-bql-backpressure.md).

1. Select one upstream NIC driver and map skb ownership from ndo_start_xmit through DMA mapping, descriptor publication, doorbell and completion/unmap.
2. Verify BQL sent/completed byte accounting, GSO skb byte semantics, queue stop/wake and queue reset call sites.
3. Draw reset/remove ordering: block submissions, stop hardware DMA, synchronize IRQ/NAPI/work, retire descriptors, unmap DMA, drain old completions, reset BQL and restart under a new queue generation.
4. Compare FIFO/fq/fq_codel and one shaping policy on a disposable veth or lab NIC; measure p50/p99/p99.9, fairness, throughput, drops/marks, CPU and power.
5. For ECN, prove negotiation and CE feedback; do not infer support from a sysctl alone.
6. Correlate qdisc/NIC queue delay with TCP/NVMe/TCP command completion and audio period deadlines. Include DRAM/interconnect counters when the SoC exposes them.
7. Validate with KASAN/KCSAN/lockdep, DMA API debugging, tracepoints and controlled link/reset fault injection. No production NIC experiments.


## Capstone 16 — Network device TX/RX ownership and teardown audit

Use [Lesson 55 — NIC TX/RX lifecycle](lessons/00-foundations/lesson-55-linux-network-device-tx-rx-driver-lifecycle-queue-correctness.md) with one selected upstream NIC driver.

1. Trace skb ownership from `ndo_start_xmit()` through DMA mapping, descriptor publication, completion and BQL accounting. Record every error-unwind branch and distinguish NETDEV_TX_BUSY from consumed/drop paths.
2. Trace RX allocation/page_pool, DMA sync, descriptor ownership, NAPI poll, GRO/XDP and final page release. Identify references that can outlive the ring descriptor.
3. Draw a queue stop/recheck/wake interleaving and prove that a completion cannot be lost between stop and wake.
4. Design reset/remove ordering: block submissions, stop bus mastering using device-defined semantics, synchronize IRQ/NAPI/work, retire descriptors, unmap DMA, drain skb/page_pool/XDP references and only then free ring/private memory.
5. Audit BQL sent/completed bytes, GSO accounting and queue-generation handling. Do not assume a software generation counter can reject stale hardware entries unless reset/descriptor semantics support it.
6. Validate state transitions with KUnit, kselftest, KASAN/KCSAN/lockdep, DMA API debugging and tracepoints. Use controlled NIC hardware for reset/DMA/hot-unplug; a userspace model does not prove device quiescence.
7. For SoC integration, correlate NIC IRQ/NAPI CPU placement and DRAM/interconnect contention with NVMe/TCP p99 and DMIC/DSP period deadlines. Use controlled A/B measurements; qdisc alone cannot guarantee firmware or memory-fabric QoS.


## Capstone 17 — AF_XDP, page_pool and zero-copy ownership audit

Use Lesson 56 with one upstream NIC driver supporting XDP and, where available, AF_XDP zero-copy.
1. Trace RX completion → DMA sync → xdp_buff → BPF action → redirect/XSK/stack; record each ownership transfer.
2. Draw FILL/RX/TX/COMPLETION SPSC ring ownership and memory ordering; use documented libbpf helpers.
3. Verify actual copy/zero-copy mode via socket options and driver capability; record chunk size, alignment, headroom, MTU and multi-buffer constraints.
4. Audit UMEM DMA mapping direction/length, IOVA lifetime, TX completion and exact frame reuse.
5. Audit page_pool/XDP RXQ/redirect teardown on unbind, reset, runtime suspend and hot-unplug. Do not free/recycle while DMA or downstream references remain.
6. Compare stack, XDP redirect, AF_XDP copy and driver zero-copy under identical load; report Mpps, cycles/packet, drops, refill starvation, p99/p99.9, memory, CPU and power.
7. Keep proposed provider series separate from v7.4-rc6 APIs; validate accepted code with KUnit, BPF selftests, sanitizers, DMA API debugging and hardware reset tests.
8. Under SoC DMIC/DSP load, correlate NIC IRQ/NAPI and DRAM/interconnect counters with audio period misses; software XDP cannot guarantee fabric QoS.


## Driver lifecycle/capstone extension — BPF/XDP production observability (Lesson 57)
1. Treat BPF program, link, maps, pinned objects, userspace FDs and netdevice attachment as distinct references/lifetimes.
2. Stage load/verify before attach; use canary, health gate, versioned maps and rollback. Do not assume pinning gives schema compatibility.
3. Choose map semantics intentionally: shared versus per-CPU counters, LRU eviction, ring-buffer loss/backpressure, and bounded cardinality.
4. Audit verifier/helper/kfunc and attach-type compatibility separately from CO-RE layout relocation; CO-RE does not prove semantic compatibility or NIC offload support.
5. On device removal or driver reset, coordinate XDP detach, userspace consumer shutdown, redirect drain, NAPI and DMA/page_pool lifetime. A BPF link lifetime does not quiesce bus mastering.
6. Validate policy and parser changes with verifier logs, BPF selftests, fuzzing, sanitizers, map exhaustion and attach/detach stress; record exact kernel/libbpf/clang versions.
7. For SoC diagnostics, correlate BPF events with IRQ/NAPI, DMA/IOMMU and interconnect counters; avoid per-packet event overhead that perturbs DMIC/DSP deadlines.

Lesson 57 labs are documented only; no verifier execution, BPF selftest, XDP attach or hardware test ran.


## Driver lifecycle/capstone extension — tracing and BPF observability (Lesson 58)
Use [Lesson 58 — BPF tracing and production observability](lessons/00-foundations/lesson-58-bpf-tracing-production-kernel-observability.md).
1. Prefer a semantic tracepoint; justify fentry/fexit or kprobe only when the required event is unavailable semantically.
2. Record target kernel build/config, tracefs format, BTF/function availability, architecture and exact attachment type.
3. Design bounded event records with schema version, monotonic timestamp, CPU, stable request/stream ID and explicit loss counters.
4. Compare ringbuf/perf output against per-CPU histograms; quantify event rate, memory, contention, consumer lag and observer effect.
5. Correlate IRQ/NAPI, scheduler, block/NVMe and ALSA XRUN without treating timestamp proximity as causality.
6. Audit link/program/map/FD/pin/consumer lifetime and partial-load rollback. Stress attach/detach, consumer crash and ring exhaustion.
7. Validate no-probe versus tracepoint/fentry/kprobe overhead; run tracing/BPF selftests and sanitizers on a disposable kernel. Lesson 58 labs are instructions only; no execution claimed.



## Driver lifecycle/capstone extension — production BPF telemetry pipeline (Lesson 59)

Use [Lesson 59 — BPF CO-RE production tooling and kernel telemetry pipeline](lessons/00-foundations/lesson-59-bpf-core-production-tooling-kernel-telemetry-pipeline.md).
1. Record a compatibility tuple: kernel release/config/BTF identity, architecture, clang/LLVM, bpftool, libbpf, BPF object hash and event schema version.
2. Trace skeleton open/configure/load/attach/destroy and implement cleanup for every partial failure; distinguish program, link, map, FD and bpffs pin references.
3. Define a fixed-width, versioned event ABI and fuzz the userspace decoder with truncated, oversized, unknown and malformed records.
4. Account separately for producer attempts/reservation failures/submissions, userspace decodes/queue drops and exporter persistence failures.
5. Compare shared ringbuf, sharded ringbuf, perf-event arrays and per-CPU aggregates; measure ordering, event rate, contention, retained memory and p99.
6. Implement canary activation, health gate, rollback and pinned-map schema migration; reconcile actual kernel objects after daemon crash/restart rather than trusting PID files.
7. Under NIC reset and audio/DSP load, verify telemetry detach does not substitute for IRQ/NAPI/DMA/page_pool quiescence; correlate timestamps only with stable IDs and documented clock domains.
8. Validate ring exhaustion, stalled consumers, partial attach, duplicate links, old/new schema matrix, decoder fuzzing, BPF selftests and observer-effect A/B. Lesson labs are instructions only; no execution claimed.



## Driver lifecycle/capstone extension — production eBPF operations (Lesson 60)

Use [Lesson 60 — Production eBPF Telemetry Operations and Fleet Deployment](lessons/00-foundations/lesson-60-production-ebpf-telemetry-operations-fleet-deployment.md).
1. Keep loader and collector privileges separate; derive required authority from target kernel, program/attach type, capabilities, LSM and lockdown.
2. Inventory actual FDs, links, maps and agent-owned bpffs pins; reconcile after crash without PID/name-based deletion.
3. Define map manifest with type, key/value sizes, flags, BTF identity and semantic schema version; plan dual-map migration and rollback.
4. Test BTF/helper/attach compatibility on vendor LTS and mainline configurations; capture verifier and policy/audit evidence.
5. Budget per-CPU map memory for possible CPUs, ring buffers, event rate, collector queues and spool; enforce per-tenant admission limits.
6. Stage canary, health gate, generation handover and rollback; preserve prior known-good generation until verified.
7. Inject failures after preflight/load/attach/pin/commit; test daemon crash/restart, concurrent cleanup and orphan reconciliation.
8. During NIC reset, PCIe recovery or audio runtime PM, ensure telemetry detach is not confused with hardware DMA/IRQ/NAPI/firmware quiescence. Labs documented only; no execution claimed.


## Driver lifecycle/capstone extension — BPF security and delegated authority (Lesson 61)
Use [Lesson 61 — BPF Security, LSM, Capabilities, Delegation and Multi-Tenant Isolation](lessons/00-foundations/lesson-61-bpf-security-lsm-capabilities-delegation-multi-tenant-isolation.md).
1. Draw the authority graph: loader credentials/user namespace, BPF command/program type, LSM admission, verifier, attach target and runtime policy.
2. Build an exact authorization matrix for each target kernel/config; do not assume CAP_BPF is universal or token attributes are portable.
3. Separate privileged package admission/loader from tenant collectors; document FD handoff, token scope and attach-target identity checks.
4. Define ownership and generation for tenant maps/links/pins; prevent cross-tenant read/write and event disclosure.
5. Implement policy updates using immutable generations and explicit activation; prove RCU/refcount lifetime and safe map-miss semantics.
6. Bound per-tenant map memory, program/link counts, event rate, collector queues and storage; identify which limits are kernel-enforced versus control-plane policy.
7. During PCIe reset, NIC removal or audio/DSP runtime PM, prove BPF detach does not substitute for device DMA/IRQ/NAPI/firmware quiescence.
8. Validate negative authorization, LSM stacking, token reuse/reopen, concurrent policy update/remove, daemon crash and BPF LSM selftests. Labs documented only; no execution claimed.


## Driver lifecycle/capstone extension — LSM policy and integrity boundary (Lesson 62)

Use [Lesson 62 — Linux LSM Architecture](lessons/00-foundations/lesson-62-linux-lsm-architecture-selinux-apparmor-landlock-ipe.md).
1. Inventory CONFIG_LSM, boot lsm=, active order, securityfs and policy revisions on the exact target kernel.
2. Trace the service-to-device access path through VFS hooks and the relevant LSM policy; test both open-time and post-open file operations.
3. Define which layer owns system MAC (SELinux/AppArmor), per-task restriction (Landlock), artifact integrity (IPE/IMA) and syscall reduction (seccomp).
4. For firmware_class, kernel module and DSP firmware, distinguish artifact provenance/integrity from ABI, chip revision, memory layout and boot handshake validation.
5. For ALSA/device nodes and PCIe control interfaces, review service domain, udev ownership, broker FDs, namespace and inherited task policy.
6. During reset/remove, prove LSM denial or policy unload is not mistaken for revoking existing FDs, stopping remote firmware or quiescing DMA. Keep hardware teardown independent: stop submissions, mask/synchronize IRQ, stop DMA/firmware, invalidate mappings, then free memory.
7. Validate staged policy updates, rollback, audit coverage, Landlock ABI and relevant SELinux/AppArmor/IPE selftests. Labs documented only; no execution claimed.


## Driver lifecycle/capstone extension — integrity and firmware trust (Lesson 63)

Use [Lesson 63 — Linux Integrity Architecture](lessons/00-foundations/lesson-63-linux-integrity-ima-evm-fsverity-dmverity-firmware-trust.md).
1. Identify the trust anchor for bootloader, kernel, initramfs, rootfs, modules and DSP firmware; record keyrings, revocation and rollback policy.
2. Choose dm-verity for immutable root block images and fs-verity for independently updated immutable files; authenticate the root digest with IMA/IPE or trusted userspace.
3. Distinguish IMA measurement from appraisal and EVM metadata protection; capture audit/measurement evidence for module and firmware operations.
4. Treat fs-verity enablement as a transaction: publish LSM/IPE integrity state only after filesystem success; inject xattr/metadata failure and verify no stale trusted state.
5. For DSP/remoteproc firmware, verify signature and signed manifest, chip stepping, ABI, version/rollback, memory map and load address before programming hardware.
6. Configure IOMMU permissions and DMA mappings before remote execution; complete reset/clock/boot and mailbox/RPMsg handshake before exposing services.
7. On any failure/reset/remove, stop submissions, halt remote processor, mask/synchronize IRQ/work, revoke DMA/IOMMU access, invalidate mappings and only then free buffers. Policy denial alone does not quiesce hardware.
8. Stress dm-verity resume/root-hash updates against IPE evaluation; test RCU lifetime, TPM unavailable/late, revoked keys, malformed signatures and recovery image trust.
9. Record verification outcome separately from hardware compatibility and runtime health. Never log private keys or sensitive firmware payloads.

## Driver lifecycle/capstone extension — Secure Boot and SoC trust chain (Lesson 64)

Use [Lesson 64 — Secure Boot, UEFI, TPM attestation and SoC trust](lessons/00-foundations/lesson-64-secure-boot-uefi-tpm-keyrings-soc-secure-boot.md).
1. Inventory trust edges for ROM, bootloader, UEFI db/dbx, shim/MOK, kernel keyrings, modules, kexec, rootfs and DSP firmware; identify verifier and key source at each edge.
2. Verify actual keyring lookup paths and target CONFIG/lockdown/distro policy; MOK enrollment does not imply every verifier trusts the certificate.
3. Separate signature authenticity, anti-rollback freshness, target stepping/ABI compatibility and runtime health.
4. Bind DSP digest, target, ABI, segment bounds, entry point and version floor in signed manifest; ensure exact immutable bytes verified are loaded.
5. Keep remote processor reset asserted during verification/staging; configure least-privilege IOMMU/DMA mappings before bus mastering.
6. Sequence clocks/regulators/reset, boot status and mailbox/RPMsg readiness; expose services only after successful bounded handshake.
7. On failure/reset/remove, block submissions, stop remote execution, mask/synchronize IRQs, drain work/callbacks, stop DMA, revoke IOMMU mappings after quiescence and only then release buffers.
8. Protect recovery/update agent and A/B commit against power loss and rollback; test revoked key and compromised signer recovery.
9. Validate module/kexec/keyring policy, TPM quote/event-log replay, disposable OVMF matrix, firmware crash and DMA reset. Labs documented only; no execution claimed.


## Driver lifecycle/capstone extension — keyrings and cryptographic accelerator integration (Lesson 65)

Use [Lesson 65 — Kernel Keyrings and Crypto API Internals](lessons/00-foundations/lesson-65-kernel-keyrings-crypto-api-asymmetric-pkcs7-x509.md).
1. Inventory required hash/signature/parser config and provider availability for early boot versus runtime; distinguish built-in algorithms from modules and fallback.
2. Trace module/firmware/IMA consumer call paths through parser, digest, signer selection, asymmetric verification and consumer-selected trusted keyring. Do not equate valid signature with trusted signer.
3. Review keyring restrictions, key references, revocation and rotation under concurrent verification; never cache a serial/pointer without the documented reference contract.
4. For a crypto accelerator, use the appropriate Crypto API transform and request model; define async callback ownership, queue backpressure, timeout, cancellation and transform lifetime.
5. On PCIe error/reset or runtime suspend, stop submissions, quiesce engine/DMA, synchronize IRQs and callbacks, complete/cancel requests exactly once, then release mappings and buffers.
6. For opaque hardware-held keys, separate provisioning/management authority from generic operations; never export private key material merely to fit a raw-key API.
7. For DSP firmware, ensure verified immutable bytes equal DMA-visible bytes; bind manifest to payload, target stepping, ABI, segment bounds and rollback floor before IOMMU mapping and remote boot.
8. Validate provider fallback, malformed signature, missing/untrusted/revoked key, key rotation, async reset, timeout, power transition and teardown races. Labs documented only; no execution claimed.


## Crypto accelerator lifecycle extension — Lesson 66

Treat a crypto accelerator request as a device I/O transaction, not a function call. The request owns its transform/request context, DMA mappings, descriptor cookie, PM reference, interconnect vote and terminal completion state until hardware is complete or quiesced.

Required review gates:
1. Validate algorithm-family contract, request lengths, SG shape, alignment and overflow before queue ownership transfer.
2. Record original SG count and mapped SG count; use DMA API addresses and correct direction.
3. Publish descriptor memory with correct DMA ordering before doorbell; synchronize output before CPU consumption.
4. Hold runtime-PM, clocks and interconnect bandwidth through actual in-flight DMA completion, not merely until queue dispatch returns.
5. Serialize timeout, IRQ completion and reset through one terminal-state transition; callback, unmap and PM put exactly once.
6. On PCIe fatal error/FLR or SoC reset, stop submissions and prove bus mastering/DMA quiescence before freeing buffers.
7. During remove, drain queue, synchronize IRQ and completion work, unregister algorithms only after no request can access device state, then release resources.
8. Validate queue saturation, dispatch failure, PM failure, delayed DMA, timeout, late IRQ, reset, suspend and hot-unplug.

Evidence to study: [QCE runtime-PM review posted 2026-12-07](https://lkml.rescloud.iu.edu/2612.0/17768.html), classified proposed/review; [v7.4-rc6 crypto_engine.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c); [QCE core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/core.c).

Capstone extension: implement a userspace request-state model with IRQ/timeout/reset races, then review an upstream accelerator driver. Hardware validation must be separately identified; no accelerator test is claimed by Lesson 66.

## Crypto provider registration and lifecycle capstone — Lesson 67

1. Separate semantic algorithm name, driver name, tfm and request.
2. Advertise only verified key/IV/auth/length/SG/context capabilities.
3. Treat priority as selection metadata, never performance proof.
4. Review template instance and child-transform references, autoload and failure unwind.
5. Define software fallback explicitly; prohibit unsafe replay for nonce/stateful/AEAD operations and opaque keys.
6. Test selected provider identity, not merely algorithm presence in /proc/crypto.
7. Prevent new selection during unregister and drain outstanding transforms/requests/callbacks before freeing device-private state.
8. Test built-in/module, autoload, provider absence, queue saturation, reset, PM, suspend and remove.

Capstone extension: compare generic, optimized software and hardware providers across realistic request sizes; report p50/p99 latency, throughput, CPU cycles/byte, energy/op, PM transitions, failures and recovery. Lesson 67 labs are documented only; no benchmark or hardware test is claimed.



## Crypto template and composed-algorithm lifecycle capstone — Lesson 68

1. Draw ownership graph: template -> instance -> child spawn -> child tfm -> request.
2. Validate template arguments and child algorithm eligibility before expensive allocations.
3. Initialize every instance field/dependency before publication; unwind in exact reverse acquisition order.
4. Ensure parent tfm exit cannot race active child requests/callbacks; drain before child tfm release.
5. Preserve AEAD AAD/IV/nonce/tag/SG semantics; never expose unauthenticated plaintext as successful output.
6. Compare child composition with fused implementation for context memory, copies, latency, throughput, CPU/energy and maintainability.
7. Inject allocation failure at every stage, child unregister, queue saturation, async callback during teardown, runtime suspend and PCIe reset.
8. Add KUnit ownership/state tests, testmgr known-answer and negative vectors, kselftest/AF_ALG coverage, KASAN/KCSAN and lockdep where available.

Capstone review gate: prove one terminal completion per request, one release per reference, no partially published instance, no child freed while reachable, and no DMA-visible memory released before hardware quiescence. Lesson 68 labs are documented only; no kernel or hardware execution claimed.

## Crypto provider verification and regression capstone — Lesson 69

1. Establish a reproducible provider identity and environment record: kernel commit/config, architecture, compiler, algorithm and driver name, device revision and request shape.
2. Cover KAT plus negative vectors; do not substitute round trips for independent expected outputs.
3. Exercise in-place/out-of-place, fragmented/page-crossing/unaligned SG, key/IV/authsize boundaries and SIMD/context constraints as applicable.
4. Confirm testmgr is enabled: in pinned v7.4-rc6, CONFIG_CRYPTO_SELFTESTS gates alg_test(); CONFIG_CRYPTO_SELFTESTS_FULL enables slow/fuzz coverage and fuzz_iterations controls iterations.
5. Exercise poison/overrun and SG metadata checks; inspect the exact target testmgr implementation before relying on version-specific details.
6. Inject DMA-map failure, queue full, timeout/late IRQ, reset, suspend, firmware crash and remove; require exactly-once completion and DMA quiescence before unmap/free.
7. Run KUnit for isolated state/ownership logic, kselftest/AF_ALG for user-visible behavior, KASAN/KCSAN/lockdep and fuzzing where configured; report what actually ran.
8. Benchmark size/concurrency regimes with p50/p99, throughput, CPU cycles/byte, queue depth, PM transitions and energy/op; hardware is not assumed faster.
9. Keep logs secret-safe; never emit keys or plaintext.
10. Treat testmgr/selftests as engineering validation, not FIPS certification or proof of side-channel resistance.

Capstone gate: show that the tested implementation is the selected provider, the vector suite includes negative/boundary/SG cases, asynchronous failure paths complete exactly once, and reset/remove cannot free DMA-visible state early. Lesson 69 labs are documented only; no build/test/benchmark/hardware run is claimed.

## Crypto accelerator production qualification — Lesson 70

Qualification gates:
1. Measure provider-specific end-to-end latency/throughput by request-size and concurrency buckets; include PM, DMA, queue, IRQ and completion overhead.
2. Record p50/p95/p99, CPU cycles/byte, queue depth, PM/interconnect transitions and energy where measurable.
3. Threat-model timing/cache/queue/power/debug surfaces; never log keys or plaintext. Do not claim constant-time or key isolation from KAT/benchmark evidence.
4. Inject DMA-map failure, IOMMU fault, queue full, lost/duplicate IRQ, timeout, reset, firmware crash, suspend and remove.
5. Require generation validation, exactly-once terminal transition and proof of DMA quiescence before unmap/free.
6. Run KUnit for state/descriptor/unwind, kselftest/AF_ALG and testmgr for API/functional behavior, KASAN/KCSAN/lockdep and stress where configured.
7. Qualify fragmented/page-crossing SG, concurrency, hot reset, PCIe recovery and PM under hardware-specific conditions.
8. Report executed tests separately from planned tests and unsupported hardware cases.

Capstone gate: show selected provider identity; measured crossover; negative and SG coverage; no stale completion across reset; balanced PM/DMA ownership; recovery evidence; secret-safe telemetry. Lesson 70 labs are instructions only; no build, benchmark, side-channel, fault-injection, sanitizer or hardware run is claimed.


## Accelerator power / thermal / interconnect lifecycle capstone — Lesson 71

1. Draw the dependency/ownership graph for device, genpd, clocks, regulators, OPP/devfreq, ICC paths, thermal cooling and SCMI firmware resources.
2. Define a request-owned runtime-PM and bandwidth reference for asynchronous DMA; release only after final firmware/DMA completion or proven abort.
3. Serialize devfreq suspend/resume and target updates from governor, PM QoS, sysfs, cooling and OPP notifier paths; never touch powered-off registers.
4. Specify voltage/frequency transition ordering from regulator and clock provider contracts; inject regulator failure and PLL lock timeout.
5. Derive average/peak ICC votes from payload plus hardware-specific descriptor/burst traffic; test shared-client contention and vote failure.
6. Add queue-aware policy with hysteresis, bounded residency and thermal caps; compare fixed OPP, devfreq and workload QoS using p50/p99 latency, throughput and energy.
7. Test delayed mailbox completion, firmware crash, stale generation, runtime suspend, system suspend, thermal emergency and provider unbind.
8. Trace PM refs, OPP target, clock rate, regulator result, ICC votes, thermal state, SCMI latency, DMA ownership and queue depth.

Capstone gate: demonstrate no register access while suspended; no PM/ICC release while DMA can continue; no stale target overriding thermal limits; and explicit handling of every provider error. Lesson 71 labs are documented only; no kernel or hardware execution claimed. Proposed devfreq/shared-sync_state/SCMI series are review material, not assumed baseline APIs.


## Lesson 72 capstone extension — PM lifecycle and system-sleep correctness

Use Lesson 72 to add a full PM state machine to the driver capstone. Required states: operational, admission-closed, draining, firmware-quiesced, DMA-quiesced, runtime-suspended, system-suspended, resuming, recovering and removed. Define legal transitions and a single owner for each PM reference, DMA mapping, IRQ, work item, wakeup source and interconnect vote.

Required failure injections:
- system suspend while a DMA request is in flight;
- wake IRQ between noirq and resume;
- supplier/provider resume failure;
- firmware crash or missing mailbox acknowledgement;
- PCIe link/reset failure;
- repeated runtime suspend/resume racing with remove;
- audio/DSP stream resume with stale period/IPC generation.

Acceptance evidence must include PM trace timelines, balanced usage counts, proof of bus-master quiescence before unmap/free, synchronized IRQ/work teardown, wake-event accounting and recovery-generation checks. A timeout alone is not proof that hardware stopped. Do not mark the capstone validated until the target hardware and matching kernel have actually been exercised.


## Driver lifecycle/capstone extension — PM QoS, wakeup and hibernation (Lesson 73)

1. Inventory each PM QoS class/request and its owner; define add/update/remove points and prove no latency request leaks after failure, close or remove.
2. Separate device wake capability, enabled policy, physical wake route and event accounting. Document always-on controller, IRQ domain and retained power dependencies.
3. Draw the wake path from pin/device event through always-on logic and interrupt controller to PM core; ensure no powered-off functional MMIO is touched in the early wake handler.
4. Define freezer participation for each worker/kernel thread; prove no frozen task owns progress required by suspend, and never assume task freezing stops DMA or remote firmware.
5. For DSP/audio/crypto/PCIe, close request admission, drain/abort, obtain device/firmware quiescence, synchronize IRQ/work/callbacks and only then release DMA buffers or IOMMU mappings.
6. Compare s2idle and platform deep sleep using measured exit latency, residency, energy and wake reliability; do not infer platform support from a generic kernel interface.
7. For hibernation, qualify resume-device discovery, image storage availability, encryption/integrity policy, kernel/firmware compatibility, restore failure and normal-boot fallback.
8. Test QoS request leaks, wake IRQ during noirq, wake storms, freezer deadlocks, firmware timeout, PCIe link loss, corrupted image and repeated cycles. Collect PM/IRQ/scheduler trace evidence and balanced-reference accounting.
9. Keep the capstone's acceptance gate explicit: no DMA-after-free, no stale completion after reset, no unbalanced PM/QoS/wakeup reference, and a documented recovery route. Lesson 73 labs are documented only; no execution claimed.


## Lesson 74 capstone extension — power-policy and wakeup observability

1. Inventory every QoS request by class, owner, add/update/remove call site and teardown path; inject probe failure, stream close, reset and remove.
2. Map cpuidle state selection separately from driver entry and platform/firmware physical state. Capture per-CPU usage/time deltas with CPU online/offline awareness.
3. Correlate wakeup-source counters with IRQ, GPIO, PM callback and trace timestamps; identify always-on routing and status-clear order.
4. Test a wake event at each suspend/resume phase; ensure early handlers never touch inaccessible functional MMIO.
5. For DSP/audio, correlate period IRQ, mailbox activity, firmware generation, runtime-PM reference, QoS request and interconnect vote.
6. Compare global and per-device latency constraints using measured p50/p99 latency, idle residency, energy and fairness.
7. Use PM test modes only as phase-isolation tools; they do not qualify actual platform deep sleep.
8. Acceptance gate: no leaked QoS/wakeup/PM reference; no DMA-after-free; no unpowered MMIO; evidence distinguishes policy rejection, failed entry and immediate wake.

Lesson 74 labs are documented only; no kernel or hardware execution claimed.
## Lesson 75 capstone extension — CPUIdle and device/SoC coordination

1. Map each CPUIdle state to governor-visible latency/residency, driver entry and firmware/platform state; keep Linux index distinct from firmware encoding.
2. Document timer-stop and broadcast wakeup requirements; inject timer/IRQ activity at entry and exit boundaries.
3. Map CPU, cluster, package and device power domains. Identify shared cache/NoC, DSP/audio, PCIe and always-on dependencies.
4. Stress CPU hotplug against idle entry and coupled-state coordination; validate per-CPU state lifetime and participant masks.
5. Correlate per-CPU usage/time counters with scheduler, IRQ, timer, firmware and package-energy telemetry; never equate CPU counters with rail energy.
6. Test firmware rejection/early return, wake storms, IRQ affinity changes, runtime PM and system suspend.
7. Acceptance gate: no lost timer/wakeup event, no stale per-CPU state access, correct firmware mapping, audio/DSP data integrity and measured latency/energy evidence.

Lesson 75 labs are documented only; no build, firmware call, CPU hotplug stress, KUnit, kselftest, energy measurement or physical hardware run is claimed.



## Lesson 76 capstone extension — CPUHP-safe interrupt, queue and per-CPU state lifecycle

1. Inventory every per-CPU allocation, timer, work item, threaded IRQ, queue and callback; identify readers and ownership.
2. Define CPUHP migration ordering: stop admission, redirect producers, migrate IRQ/task placement, drain work/timers, synchronize callbacks, transfer state and rollback on failure.
3. Distinguish requested/effective IRQ affinity from task affinity and cpuset placement; account for managed IRQ and irqchip constraints.
4. For PCIe/NVMe, coordinate MSI-X vectors with blk-mq queue mapping, NAPI/work and completion CPUs; test CPU offline during reset and queue teardown.
5. For audio/SoundWire/DMIC/DSP, preserve period ordering and mailbox sequence while moving threaded IRQ/work; correlate jitter with CPU contention and NoC/cache locality.
6. Keep DMA ownership independent of CPU placement; prove device quiescence before unmapping/freeing descriptors or buffers.
7. Define NOHZ/housekeeping/RCU policy per duty (tick, timer, workqueue, scheduler, RCU, managed IRQ); do not assume one housekeeping CPU serves every role.
8. Validate repeated CPUHP/affinity changes, timer rearm, RCU progress, hotplug rollback, firmware completion and driver remove/reset races with tracing, lockdep, KCSAN and targeted KUnit/kselftest.
9. Acceptance gate: no stranded work, stale per-CPU access, lost interrupt, DMA-after-free, queue-order violation or unbounded housekeeping saturation; measure p99 latency, throughput, energy and recovery.

Lesson 76 labs are documented only; no build, hotplug, IRQ mutation, trace, KUnit, kselftest or hardware run is claimed.


## Lesson 77 capstone extension — scheduler placement and device completion locality

1. Draw the full pipeline from device interrupt to hard/threaded IRQ, NAPI/workqueue, DMA completion, scheduler wakeup, consumer task and userspace completion.
2. Record effective IRQ affinity, task affinity/cpuset, CPU capacity, frequency/thermal pressure and CPUHP constraints separately.
3. For audio/SoundWire/DMIC, measure period IRQ-to-callback and callback-to-userspace latency; correlate DMA residue, DSP mailbox sequence, migrations and XRUNs.
4. For PCIe/NVMe, map MSI-X vectors, blk-mq queues, completion CPUs, application CPUs and NUMA memory; test cross-CPU wakeups and queue locality.
5. For DSP/accelerators, separate scheduler delay from firmware queueing, DMA transfer and NoC contention. CPU migration never transfers device ownership.
6. Compare EAS, capacity-first and explicit affinity/cpuset placement using controlled workload, warm-up, thermal starting condition and repeated runs.
7. Capture p50/p95/p99 latency, throughput, migrations, context switches, cache misses, CPU frequency, thermal state, energy and fairness; identify which measurements are unavailable.
8. Stress CPU hotplug, cpuset changes, IRQ affinity changes, runtime PM, device reset and remove while requests are outstanding; synchronize per-CPU state and async callbacks.
9. Acceptance gate: no DMA-after-free, stale completion, lost period, stranded work or unbalanced PM reference; report scheduler and device latency separately and retain a reproducible configuration.

Lesson 77 labs are documented only; no build, perf, affinity, NUMA, audio/PCIe/DSP hardware or energy test is claimed.


## Lesson 78 capstone extension — end-to-end scheduler and device latency observability

1. Define distinct timestamps for device completion, IRQ entry, threaded IRQ/NAPI/work, completion publication, task runnable, switch-in and userspace consumption.
2. Use scheduler tracepoints first; inspect runtime event format and preserve trace settings. Keep captures bounded and report event loss.
3. Correlate audio/DMIC/SoundWire DMA period, ALSA callback, DSP mailbox sequence and consumer wake; do not label scheduler delay as hardware latency.
4. For PCIe/NVMe, join MSI-X/vector, blk-mq queue/tag, block request, task wake and userspace completion; include reset generation to prevent stale joins.
5. Compare tracepoint, function-graph, perf sampling/counters and BPF aggregation; quantify observer overhead and drop bias.
6. Respect per-CPU buffers and clock domains; timestamp sorting alone does not prove cross-CPU causality.
7. Test tracing during CPU hotplug, driver reset/remove, IRQ concurrency and request reuse; event state must not outlive its referenced objects.
8. Acceptance gate: bounded overhead, explicit lost-event accounting, no trace-object UAF/deadlock, reproducible p50/p99/p99.9 and independent corroboration.

Lesson 78 labs are documented only; no build, tracefs/perf/BPF execution, KUnit, kselftest, sanitizer or hardware run is claimed.


## Lesson 79 capstone extension — pressure and bounded latency telemetry

1. Define independent intervals for hardware completion, IRQ, DMA/firmware completion, runnable-to-running and userspace consumption.
2. Capture PSI scope and time window; never treat PSI as a per-device or per-request diagnosis.
3. Discover PMU events on the target; record CPU model, event encoding, enabled/running time, multiplexing, frequency and thermal conditions.
4. Use bounded BPF map histograms for high-rate aggregates; use ring buffers only for selected forensic records and count reserve/drop failures.
5. Key asynchronous requests by stable ID plus reset generation; clean up on completion, timeout, cancellation, reset and remove.
6. For audio/SoundWire/DMIC, correlate DMA period, IRQ, ALSA callback, DSP mailbox and userspace consumer. For PCIe/NVMe, correlate MSI-X, blk-mq tag, block completion and task wake.
7. Validate histogram counts against independent trace/perf data; report p50/p95/p99, total observations, loss, overhead and reproducibility metadata.
8. Stress reset, hot-unplug, ID reuse, map capacity, producer bursts and consumer stalls. Use KUnit for bucket/key helpers and KASAN/KCSAN/lockdep on test builds.
9. Acceptance gate: bounded overhead/memory, explicit loss accounting, no stale generation join, no unbounded map growth and no claims of causality from pressure counters alone.

Lesson 79 labs are documented only; no build, perf, PSI workload, BPF, KUnit, kselftest, sanitizer or hardware execution is claimed.


## Lesson 80 integration — BPF observability in the driver lifecycle capstone

Add a bounded observability plane to the capstone without making BPF a correctness dependency:

1. Prefer subsystem tracepoints for semantic boundaries; use fentry/kprobes only where target-kernel support and internal-function fragility are explicitly accepted.
2. Correlate DMA submit/complete, IRQ, ALSA period, DSP IPC and PCIe queue completion with device-instance and reset-generation identifiers. Never use a DMA address or raw pointer as durable identity.
3. Compare per-CPU histogram aggregation against selected ring-buffer records. Bound keys, map memory and event rate; count map update and ring-buffer reservation failures.
4. Define attachment/link ownership, module unload, device remove, reset, CPU hotplug and userspace shutdown behavior. Telemetry loss must not block driver teardown or change device operation.
5. Validate overhead and data quality independently: disabled/attached/recording modes, event loss, p50/p95/p99, CPU cost, generation reuse and fault injection. Lesson labs are instructional; no results are claimed.


## Lesson 81 capstone extension — BPF observer lifecycle and recovery

1. Maintain an explicit ownership manifest for map/program/link IDs, bpffs paths, schema version, kernel/BTF identity and active generation.
2. Keep correctness state in the driver; telemetry maps are bounded, lossy observers and must never gate DMA completion, IRQ service or ALSA period acknowledgement.
3. Use per-CPU maps for high-rate aggregation where memory permits; use ring-buffer records selectively and count reservation failures independently.
4. Treat a bpffs pin as a kernel reference, not a reboot backup or schema guarantee. Reconcile stale pins after service crash and never delete unowned objects.
5. Upgrade by preparing a new generation, validating attach and event flow, switching, draining old readers and only then cleaning old links/maps. Roll back idempotently on partial failure.
6. Add device/firmware reset generation plus request sequence to SoundWire/DMIC/DSP and PCIe/NVMe event correlation. Do not use DMA addresses or raw pointers as durable IDs.
7. Stress collector death, duplicate supervisor start, schema mismatch, module unload, device reset, CPU hotplug, ring-buffer pressure and partial cleanup.
8. Acceptance gate: bounded memory/rate, explicit event-loss reporting, no cross-generation joins, no telemetry-induced driver stall, least-privilege read path and repeatable rollback.

Lesson 81 labs are instructional only; no BPF build/load, attach/pin lifecycle, KUnit, kselftest, sanitizer, benchmark or hardware test is claimed.

## Lesson 82 integration — production-safe BPF deployment for the driver capstone

1. Treat BPF as an optional observer. Driver correctness, DMA completion, IRQ acknowledgement, ALSA period delivery and firmware recovery must continue when BPF is unavailable, denied, overloaded or detached.
2. Define a compatibility profile using target architecture/endianness, kernel config/release, BTF identity, program type, attach target, helper/kfunc set, libbpf/toolchain and security policy. Do not use uname alone.
3. Keep a privileged, small loader/supervisor separate from the narrow collector/exporter. Do not expose loader authority or export credentials to components that do not need them.
4. Version map and event schemas. Include device-instance ID, request sequence and reset generation; never use raw DMA addresses or kernel pointers as durable correlation keys.
5. Roll out a candidate generation while the known-good link remains attached. Validate load, attach, collector decode, heartbeat, freshness and loss before switching; drain old readers before retirement.
6. Make cleanup and rollback idempotent. Reconcile actual FDs/pins/links after service crash; never unlink an object based only on a familiar bpffs pathname.
7. Test missing BTF, relocation failure, verifier rejection, attach denial, schema mismatch, collector crash, ring-buffer pressure, CPU hotplug, device reset/remove and partial upgrade failure.
8. Measure observer-disabled, attached-idle and full-rate overhead. Record event loss and exporter backpressure. Never block a hardware critical path on telemetry.
9. Acceptance gate: least privilege, bounded memory/CPU, visible health and loss, generation-safe correlation, safe rollback, and a documented no-BPF fallback. No Lesson 82 runtime or hardware tests are claimed.


## Lesson 83 capstone extension — scheduler policy must not own device correctness

1. Trace the pipeline separately: hardware completion -> IRQ/threaded IRQ/NAPI -> DMA/ALSA/block completion -> task wakeup -> scheduler runnable-to-running -> userspace consumption.
2. Record scheduler class, task affinity/cpuset, IRQ affinity, CPU capacity/frequency/thermal pressure and NUMA placement as separate variables.
3. Compare global DSQ and per-CPU DSQ designs; account for queue contention, locality, fairness, load balance, hotplug and migration-disabled tasks.
4. For SoundWire/DMIC/DSP, measure IRQ-to-period callback, runnable-to-running and firmware mailbox response independently. Do not attribute an XRUN to scheduling until DMA residue and firmware sequence evidence are checked.
5. For PCIe/NVMe, correlate MSI-X vector, blk-mq queue/tag, completion CPU and application CPU; test queue remapping during CPU hotplug and device reset.
6. Preserve a documented scheduler fallback path before experiments. Never enable a broad scheduler policy on a remote-only production target without out-of-band recovery.
7. Test policy changes, fork/exit storms, CPU offline/online, RT contention and scheduler abort. Use tracepoints/perf and report observer overhead.
8. Acceptance gate: no runnable task starvation, no unexpected RT regression, no DMA-after-free, stale firmware completion, lost ALSA period or telemetry-induced scheduler contention. Labs remain unexecuted until a target is explicitly tested.


## Lesson 84 capstone extension — typed instrumentation must respect driver lifetime

1. Select semantic tracepoints for stable hardware events; use fentry/fexit only after runtime target BTF/prototype and attach capability checks. Treat kprobe fallback as explicitly fragile.
2. Build a generation-aware correlation record for DMA submit/complete, IRQ vector, firmware response, ALSA period and userspace wakeup. Never export kernel pointers or durable DMA addresses as IDs.
3. Stress concurrent link close/detach while target functions execute. Verify trampoline image and BPF program reclamation only after required quiescence/reference barriers.
4. Test module unload with active links, device reset/remove during observer execution, CPU hotplug and collector restart. A BTF-visible driver-private pointer is not a lifetime guarantee.
5. Test iterator reads while devices are added/removed and userspace interrupts/reopens the stream. Define duplicate/skip semantics and reference/RCU ownership.
6. Compare no observer, attached-idle and sampled modes. Include p99 completion/period latency, CPU overhead and event loss; do not block IRQ/DMA progress on telemetry.
7. Acceptance gate: no use-after-free, no module text execution after unload, no recursive deadlock, bounded observer overhead, explicit fallback and idempotent detach/cleanup. Lesson 84 labs remain unexecuted.


## Lesson 85 capstone extension — safe kernel object introspection

1. Use BPF iterators for low-rate inventory only after inspecting target-specific RCU/reference/lock rules; BTF visibility is not lifetime.
2. Separate object allocation from device-operational lifetime. A referenced PCIe object can be offline; never touch MMIO after remove/reset invalidates hardware access.
3. For coherent output, acquire a valid reference, copy bounded scalar state under subsystem synchronization, then format after releasing hot locks.
4. Define partial-read, seek/restart and concurrent mutation semantics; live traversal is not automatically a snapshot.
5. Enforce namespace and reader authorization separately from privileged BPF loading. Never export pointers, DMA addresses, firmware buffers or secrets.
6. Correlate audio/DSP/PCIe records with device instance, reset generation and request sequence.
7. Test hot-unplug, reset, concurrent mutation, short reads, seek/reopen, slow readers, namespace isolation and allocation failure. Use KASAN/KCSAN/lockdep.
8. Acceptance: no UAF, no MMIO after teardown, no cross-namespace disclosure, bounded memory, no lock held across userspace faults and no cross-generation join. Labs remain unexecuted.


## Observability and latency evidence (added Lesson 86)

Every capstone driver should define a minimal tracing contract before performance claims:
- Trace semantic state transitions (submit, doorbell, IRQ, completion, recovery, PM transition) with stable IDs and units.
- Correlate queue/stream/request sequence plus device/reset generation; never rely on raw pointers or timestamps alone.
- Separate device completion, IRQ delivery, deferred processing, framework notification and userspace scheduling.
- Record trace clock, buffer sizing, per-CPU overruns/loss and instrumentation state with every experiment.
- Compare tracing disabled/enabled to quantify observer overhead; avoid extending runtime-PM residency or adding sleep/allocation/unsafe locks to IRQ callbacks.
- Preserve cleanup: restore tracer/filter/event state and detach instrumentation before module/device teardown.

See [Lesson 86](lessons/00-foundations/lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md).


## Lesson 87 capstone extension — reproducible tracing and performance regression evidence

1. Require a falsifiable hypothesis and manifest before enabling instrumentation; record kernel/config, CPU, firmware, workload, PM/thermal state, affinity, trace clock, event formats and buffer policy.
2. Preserve raw trace and loss/overrun counters. Treat missing records as ambiguous until event enablement, CPU/instance scope and buffer loss are excluded.
3. Correlate DMA submit/completion, IRQ, deferred work, ALSA/block notification, task wakeup and userspace consumption using stable request sequence plus device/reset generation.
4. For audio/SoundWire/DMIC/DSP, separate device completion, firmware mailbox response, ALSA period callback and scheduler runnable-to-running. For PCIe/NVMe, include queue/tag, MSI-X/vector and reset/abort generation.
5. Compare observer-disabled, attached-idle and recording modes. Function graph is a temporary call-path instrument; perf is statistical CPU attribution; semantic tracepoints are preferred for durable event contracts.
6. Control thermal starting state, CPU governor/frequency, affinity, PM residency and workload order. Randomize A/B order, repeat sufficiently and justify p99 confidence rather than trusting a small sample.
7. Test parser correctness for PID/request reuse, migration, duplicate wakeups, missing events, reset and sequence wrap. Never join solely on PID, pointer, IOVA or timestamp proximity.
8. Validate cleanup after signal interruption, partial capture, device reset/remove and module unload. Tracing failure must not block DMA, IRQ, audio period, block completion or teardown.
9. Acceptance gate: raw evidence retained, observer overhead/loss reported, percentile uncertainty stated, root-cause stage independently corroborated and reproducible manifest supplied. Lesson 87 labs remain unexecuted.

## Lesson 88 — Performance evidence and SoC measurement

Extend the driver capstone with a measurement manifest and evidence table:
1. Record CPU/SoC model, PMU identity, kernel/config, firmware, perf version and supported event list.
2. Separate wall time, task CPU time, device wait, IRQ/deferred work, DMA completion and userspace wakeup.
3. Report event raw count, enabled/running time, scaled count and multiplexing percentage; do not hide unsupported events.
4. Record CPU/IRQ affinity, frequency policy/residency, thermal state, interconnect/devfreq and available energy telemetry.
5. Randomize A/B order, retain raw repetitions and report p50/p99 with sample count and uncertainty.
6. Treat uncore counters as shared unless attribution is explicitly supported. Join device records with request sequence and reset generation, never queue slot alone.
7. Do not use PMU IPC as a substitute for PCM correctness, DMA completion, DSP response or end-to-end latency.

Failure-first capstone: a driver patch improves IPC but worsens audio p99 or NVMe tail latency after thermal soak. Require independent device-stage timestamps, PM/thermal/affinity evidence, event multiplexing audit and repeated randomized runs before assigning root cause. Lesson 88's experiments remain unexecuted.

 
## Performance and latency capstone extension (Lesson 89)
For every driver capstone, define the request population and end-to-end deadline; record offered load, achieved throughput, queue occupancy, rejection/drop/timeout counts and latency distribution. Use stable request identity across tag reuse, reset and firmware restart. Separate DMA ownership handoff, IRQ, deferred work, framework callback and consumer stages. Define backpressure behavior for process and IRQ contexts, and document runtime-PM/thermal state. Do not sum stage percentiles or report p99 without sample/loss/clock metadata. Validation must include queue saturation, reset with outstanding work, delayed completion, trace loss and runtime suspend/resume.


## Lesson 90 capstone extension — scheduling, IRQ routing and real-time deadlines

1. Define end-to-end device-to-consumer deadline and timestamp boundaries: device, IRQ, threaded/deferred handler, framework callback, task wakeup, task running, application action.
2. Record IRQ/vector, managed-affinity status, queue/stream ID, CPU mask, task policy/priority and hotplug events. Distinguish affinity hints from enforced routing.
3. Test queue/vector locality against IRQ concentration. Report per-CPU IRQ rate, runqueue delay, cache locality and end-to-end tail latency.
4. Bound hard-IRQ work; justify threaded IRQ/workqueue/kthread selection by sleepability, priority, throughput and lifecycle.
5. On PREEMPT_RT audit spinlock_t versus raw_spinlock_t, lock ordering, IRQ-thread priorities and PI-aware wait paths. Do not convert all locks to raw locks.
6. Inject CPU offline during affinity change, reset with active IRQ thread, delayed completion, IRQ storm, runtime PM and teardown with queued work. Verify source masking, synchronize/free IRQ, cancel work, terminate DMA and retire references in safe order.
7. Preserve trace clock, event formats, per-CPU loss and observer overhead. Correlate scheduler/IRQ events with DMA sequence and reset generation.
8. Acceptance requires non-RT and target PREEMPT_RT validation where supported, lockdep, KCSAN/KASAN, KUnit state-machine coverage and hardware integration evidence. Lesson 90 labs remain unexecuted.

## Lesson 91 capstone extension — PREEMPT_RT lock/IRQ migration gate

1. For every lock, record caller contexts (hard IRQ, threaded IRQ, softirq, task, timer, teardown), owner and protected state. Do not infer context from function name alone.
2. Separate device-source acknowledgement from IRQ-thread work. Document irqchip flow, level/edge semantics, `IRQF_ONESHOT`, re-enable point and error recovery.
3. Justify every `raw_spinlock_t` with a bounded atomic hardware/IRQ requirement and maximum hold-time analysis. Do not use raw locks to silence RT warnings.
4. Audit waits under locks, especially firmware mailbox/RPMsg, runtime-PM resume and synchronous framework callbacks. Completion must not require a lock held by the waiter.
5. Validate priority inheritance assumptions; a priority boost cannot fix lock cycles, device latency or firmware stalls.
6. Teardown order: prevent new submissions, mark stopping/generation, mask device source, synchronize/free IRQ thread, cancel deferred work, stop/terminate DMA, drain/abort requests, then release mappings and references. Adapt ordering to the hardware protocol.
7. Test reset, hot-unplug, CPU offline, runtime suspend/resume and firmware crash while IRQ thread/work is active. Keep DMA ownership and request generations explicit.
8. Acceptance: RT and non-RT build/config test, lockdep, KCSAN/KASAN, KUnit state-machine tests, kselftest/integration, and measured end-to-end tail latency. Lesson 91 labs remain unexecuted.


## Lesson 92 capstone extension — lock graph and deadlock acceptance gate

1. Maintain a lock inventory: class/object, owner, protected invariant, acquisition context, order rank, IRQ/RT semantics and release site.
2. Record callback boundaries (PM, bus, ASoC, mailbox, workqueue, reset/remove) and whether they can re-enter.
3. For each report preserve the full splat, both acquisition stacks, config, commit and reproducer; draw the dependency cycle before editing.
4. Use subclasses only for a proven hierarchy; document invariant and test reverse/error/teardown paths.
5. For multi-object reservations follow subsystem ww_mutex contract; verify -EDEADLK unwind, backoff and retry lifetime.
6. Stress reset/remove with active IRQ/work, runtime PM, firmware timeout/crash, CPU hotplug and queue saturation.
7. Separate lock correctness from DMA ownership, cache coherency, device stop and object lifetime.
8. Acceptance: lockdep/PROVE_LOCKING, KCSAN/KASAN, KUnit, kselftest/integration and actual PCIe/audio/firmware hardware validation. Lesson 92 labs remain unexecuted.

 
## Lesson 93 capstone extension — lifetime and asynchronous ownership gate

1. Enumerate every discovery/ownership root: bus registry, fd, sysfs, IRQ, timer, workqueue, DMA request, firmware endpoint and callback.
2. For each root specify acquisition, release, execution context and whether it can outlive remove/reset.
3. Separate logical stopping/generation from refcount and RCU reachability; none substitutes for hardware quiescence.
4. For RCU lookup that escapes the read-side section, acquire a durable nonzero reference before unlock; unlink before waiting for pre-existing readers and dropping registry ownership.
5. Define fd behavior after hot-unplug; software object may survive while hardware access returns a terminal error.
6. Before DMA memory retirement prove bus-master quiescence; reject stale completions using request identity plus reset generation.
7. Drain IRQ, work, timer, firmware and RCU callbacks before module text/data unload. Final release must be legal in its execution context.
8. Acceptance: open/remove stress, reset with outstanding I/O, delayed firmware reply, callback backlog, KASAN/KCSAN/refcount debugging, KUnit state machine and kselftest/integration. Lesson 93 labs remain unexecuted.

## Lesson 94 capstone extension — DMA ownership and hardware-quiescence acceptance gate

1. Inventory every DMA allocation/mapping: device, CPU pointer, DMA address, size, direction, mapping type, owner and unmap/free site. Check DMA mask setup and every mapping-error path.
2. For each streaming buffer, draw CPU/device ownership transitions and pair map/unmap or sync-for-device/sync-for-CPU exactly. For SG, distinguish original input nents from mapped segment count.
3. For every descriptor, document field publication, ownership-bit transition, DMA barrier, doorbell/MMIO ordering, completion observation and reuse condition. Check device-specific specifications.
4. Teardown must prevent submissions, mark stopping/generation, execute device-specific stop/abort/reset, establish DMA quiescence, synchronize IRQs, drain deferred completion, retire mappings and only then free memory. IRQ masking, synchronize_irq(), work cancellation and timeout are not proof of DMA stop.
5. IOMMU fault evidence must include requester ID, domain/PASID, IOVA, access, timestamp, queue/request identity and reset generation.
6. Test reset with outstanding DMA, stale completion after tag reuse, runtime/system PM, hot-unplug, firmware crash, map failure and IOMMU fault. Include non-coherent platforms when available.
7. Acceptance: DMA API debug, IOMMU fault triage, lockdep, KASAN/KCSAN, KUnit state-machine/unwind coverage, kselftest/integration and actual hardware evidence. Lesson 94 labs remain unexecuted.


## Lesson 95 capstone extension — PCIe queue and reset-safety acceptance gate

1. Record the endpoint identity, BAR layout, DMA mask, requester ID/domain, vector count, queue topology and reset mechanisms supported by public device documentation.
2. Build a queue ownership table: producer/consumer, phase, descriptor owner, payload mapping/direction, tag, generation and completion state.
3. Prove publication ordering and doorbell semantics from device specification plus DMA/MMIO API contract. Separate cache sync, DMA memory ordering and MMIO ordering.
4. Test reduced MSI-X vector allocation, shared-vector demultiplexing, CPU hotplug and affinity migration. No hard-coded vector count or permanent CPU assumption.
5. Draw reset state machine for timeout, FLR, AER, surprise removal and runtime PM. Identify exactly-once request completion owner.
6. Establish hardware DMA quiescence before unmap/free. synchronize_irq(), work cancellation and clearing bus master are not individually sufficient proof of device stop.
7. Capture RID/domain/PASID, IOVA, access, queue/tag/generation and timestamp for IOMMU fault correlation.
8. Validate partial probe unwind, stale completion after tag reuse, reset with outstanding requests, late IRQ, firmware crash and hot-unplug.
9. Acceptance: source review, lockdep, KASAN/KCSAN, DMA API debug, IOMMU fault triage, KUnit state-machine tests, kselftest/integration and sacrificial hardware evidence. Lesson 95 labs remain unexecuted.


## Lesson 96 capstone extension — PCIe error containment and surprise-removal gate

1. Register and review the `pci_error_handlers` contract for the target kernel; document each callback's context and permitted operations.
2. Model correctable, non-fatal, fatal, DPC-triggered and permanent-failure paths separately. Record hierarchy and multifunction reset scope.
3. Freeze submissions before request disposition; ensure timeout, IRQ and recovery have one terminal owner per request.
4. Gate config/MMIO after channel failure or surprise removal. Record which accesses remain legal in each callback phase.
5. Prove DMA quiescence from device/platform guarantees; do not infer it from DPC, IRQ masking, synchronize_irq(), work cancellation or host timeout alone.
6. Coordinate sibling functions, shared firmware engines, PASID/IOMMU domains and upper-layer state.
7. Test recovery-worker lock graphs, delayed work, IRQ races, runtime PM and CPU hotplug.
8. Acceptance: source review against target kernel, lockdep, KASAN/KCSAN, KUnit callback/state matrix, kselftest/integration and sacrificial-hardware AER/DPC/FLR/hot-unplug evidence. Lesson 96 labs remain unexecuted.


## Lesson 97 capstone extension — PCIe Root Complex / host-controller integration gate

1. Identify whether the platform uses firmware-configured ACPI/ECAM or a DT-described host controller. Record exact firmware tables/binding and kernel version.
2. Draw Host Bridge, Root Complex, Root Port, RCiEP and endpoint topology; identify which object Linux discovers through firmware/platform probing versus PCI bus scan.
3. Decode every outbound `ranges` and inbound `dma-ranges` tuple. Record CPU physical, PCI bus and DMA address domains, offsets and the controller ATU window programmed for each.
4. Trace probe dependencies: clocks, regulator, reset, PHY, power domain, controller registers, config accessor, translation windows, INTx/MSI domains, link and `pci_host_probe()`.
5. Decide whether generic ECAM, DesignWare/Cadence common core plus glue, or a custom controller is justified. Document reuse evidence and maintenance cost.
6. Establish native versus firmware-first AER/DPC ownership from ACPI `_OSC`/platform evidence. Do not program service registers owned by firmware.
7. Audit host bridge/root bus/ECAM/config access/resource-tree/SR-IOV PF-VF references independently. Invalidation, in-flight access drain and final free are distinct lifetime steps.
8. Test config reads/writes, BAR resource translation, INTx, MSI/MSI-X, IOMMU DMA, runtime/system PM, link retrain, remove/reprobe and concurrent config access.
9. Acceptance: matching DT schema/build, source review, lockdep/KASAN/KCSAN, KUnit for translation/unwind/lifetime, kselftest/integration, QEMU where modeled and physical platform evidence. Lesson 97 labs remain unexecuted.




## Lesson 98 — USB xHCI queue and transfer lifecycle capstone

Add the following acceptance criteria to a host-controller or USB client-driver review:

1. Trace URB submission to HCD enqueue and xHCI transfer-ring publication using the exact target-kernel source.
2. Document ring producer/consumer ownership, segment wrap, cycle-bit handling and doorbell ordering; do not treat the cycle bit as a lock.
3. Separate coherent TRB-ring allocation from streaming transfer-buffer DMA mapping and synchronization.
4. Prove completion-event-to-TD/URB lookup cannot resolve stale request state after cancellation or reset.
5. Define exactly-once URB completion across normal completion, unlink, endpoint halt, disconnect and controller reset.
6. Prove DMA quiescence and synchronize IRQ/event processing and callbacks before freeing ring or payload memory.
7. Validate runtime-PM and system-sleep transitions with outstanding transfers and wakeup enabled/disabled.
8. For USB audio, correlate ALSA periods, isochronous packet status/length, feedback, URB completion latency and CPU/IRQ scheduling.
9. For dual-role controllers, specify the host↔device state transition, endpoint/request drain, PHY/clock/reset ownership and error rollback.
10. Acceptance evidence: KUnit for isolated ring/state helpers, KASAN/KCSAN/lockdep, usbmon/trace correlation, bind/unbind and disconnect stress, and physical controller evidence. Lesson 98 labs remain unexecuted.


## Lesson 99 capstone extension — USB gadget / UDC dual-role lifecycle gate

1. Identify gadget function, composite, UDC core, UDC controller driver and platform glue boundaries for the exact target kernel.
2. Trace configfs function creation, descriptor composition, UDC binding and host-visible enumeration; verify descriptor/interface/endpoint consistency.
3. Document EP0 setup/data/status state, SETUP preemption, delayed status and request retirement rules.
4. For every endpoint request, record allocation, queue ownership, DMA mapping, completion/dequeue, giveback and final free. Define exactly one terminal owner.
5. Prove role-switch ordering: stop submissions, drain host/gadget traffic, quiesce DMA, synchronize IRQ/work/callbacks, transition controller/PHY/VBUS/clock/power and rollback safely.
6. Model runtime/system PM with queued requests and wakeup enabled/disabled; ensure references span real hardware activity without leaking on lost completion.
7. Validate reset failure, disconnect, unbind, UDC removal and firmware crash; quarantine memory if DMA quiescence cannot be established.
8. Acceptance: source review against target version, configfs descriptor review, KASAN/KCSAN/lockdep, KUnit state/request tests, usbmon/trace correlation, repeated bind/unbind and role-switch stress, plus physical UDC/PHY/DMA/wakeup evidence. Lesson 99 labs remain unexecuted.

## Lesson 100 capstone extension — USB Type-C / PD / UCSI lifecycle gate

1. Identify the actual policy owner: TCPM/TCPCI in OS or autonomous firmware/PPM through UCSI; never run competing policy engines.
2. Model CC attach/detach, orientation, power role, data role and VCONN as distinct state dimensions.
3. Trace PD Source_Capabilities → Request → Accept → supply transition → PS_RDY and define timeout/hard-reset recovery.
4. Audit UCSI command IDs, shared buffers, notification work, timeout and remove ordering; prove every waiter terminates before transport memory is freed.
5. Separate orientation switch, alternate-mode mux, retimer, USB role switch, regulator and USB controller ownership; define rollback for partial hardware failure.
6. Include firmware ownership, probe dependencies, power budget and regulator/PHY/clock sequencing in the SoC dependency graph.
7. Validate lost PPM notification, late completion, partner detach mid-negotiation, PD hard reset during DP mode, regulator failure, stuck TCPC alert and power-loss resume.
8. Acceptance evidence: pinned source review, KUnit state/PDO tests, KASAN/KCSAN/lockdep, attach/detach and suspend/resume stress, trace correlation and measured VBUS/CC/PHY behavior on approved hardware. Lesson 100 labs remain unexecuted.


## Lesson 101 — USB4 / Thunderbolt platform NHI lifecycle gate

1. Identify the target kernel's actual core/NHI/ICM module split; do not assume the proposed CONFIG_USB4_PCI split exists.
2. Document the NHI transport contract and identify PCI-only assumptions in core APIs, resource handling and init/exit.
3. Trace IRQ/event-ring ownership, DMA ordering, deferred work and router/domain references.
4. Prove probe unwind after every acquisition stage and ensure no event can publish a partially initialized domain.
5. Model router disconnect/reset while control transactions and tunnel setup are active; define stale completion handling and exactly-once teardown.
6. For platform NHI, audit firmware resources, MMIO, IRQs, DMA requester/IOMMU mapping, clocks, resets, power domains, PHY and interconnect votes.
7. Separate authorization, tunnel setup, PCI enumeration and IOMMU isolation; validate each independently.
8. Acceptance evidence: exact source review, KUnit for pure state/unwind helpers, KASAN/KCSAN/lockdep, fault injection, repeated topology change, PM stress, IOMMU evidence and real hardware link/tunnel measurements. Lesson 101 labs remain unexecuted.


## Lesson 102 — USB4 connection-manager and topology lifecycle gate

1. Separate physical link, router topology, authorization and tunnel/data-path state in design and logs.
2. Document whether software CM or firmware/ICM owns each operation; never write registers behind firmware ownership.
3. Trace NHI event → domain/router reconciliation → capability/configuration → authorization → tunnel/path → child enumeration in the exact target tree.
4. Give each async request a response class, timeout, target reference, generation rule and exactly-once completion.
5. Prove stale-response rejection after reset/disconnect and drain IRQ/work/firmware callbacks before freeing objects.
6. Validate PCIe adapter state before path programming; separate authorization, tunnel activation, PCI enumeration, BAR/resources, MSI and IOMMU requester mapping.
7. For platform NHI, audit module dependencies, exports, MMIO/IRQ/DMA, wake IRQ, clocks/resets/PHY/power and reverse-order probe unwind.
8. Measure link training by phase; do not apply proposed timeout values globally without evidence.
9. Acceptance: pinned call graph, KUnit state/unwind tests, lockdep/KASAN/KCSAN, staged fault injection, connect/disconnect/reset and PM stress, physical link/tunnel/PCIe/IOMMU evidence. Lesson 102 labs remain unexecuted.


## Lesson 103 capstone extension — USB4 bandwidth admission and QoS gate

1. Build the physical router/path graph and annotate each edge with direction-specific capacity, negotiated link state and shared adapter constraints.
2. Record the provenance and units of every capacity/demand value; distinguish protocol payload from line rate and observed application throughput.
3. Implement checked arithmetic and all-or-nothing reservations; prove no edge/direction exceeds capacity under concurrent requests.
4. Give every allocation a topology/link generation. Define reconciliation when a hop retrains, resets or disappears.
5. Make command timeout recovery state-aware: reconcile before retry; distinguish desired, reserved, programmed and operational state.
6. Compare strict reservation and statistical sharing with explicit latency, throughput, power and starvation criteria.
7. Validate DP + PCIe + USB3 coexistence, including audio isochronous deadlines, NVMe tail latency, PM and hotplug.
8. Separate USB4 fabric resource accounting from internal SoC NoC/interconnect bandwidth votes.
9. Acceptance evidence: unit/KUnit arithmetic and rollback tests, concurrent stress, KCSAN/lockdep, fault injection at every programming stage, trace correlation and named hardware measurements. Lesson 103 labs remain unexecuted.


## Lesson 104 capstone extension — observability and performance evidence gate

1. Inventory available trace events/functions on the exact target kernel; record config, trace clock, filters, CPU mask, buffer size and dropped-event statistics.
2. Build a cross-layer timeline from connector attach through NHI event, router/CM reconciliation, tunnel activation, PCI/USB enumeration and application completion.
3. Distinguish measured runtime observations from source facts, engineering hypotheses and proposed experiments.
4. Measure throughput, p50/p95/p99/p99.9 latency, jitter, retries, errors, CPU/IRQ utilization, thermal/frequency state and recovery time under repeatable workloads.
5. Correlate USB audio XRUN/URB completion with PCIe/NVMe tail latency, scheduler/IRQ events and platform clock/interconnect telemetry.
6. Prove trace loss, timestamp clock domain and instrumentation overhead are accounted for; avoid printk in hot paths.
7. Validate timeout/late completion, reset, hot-unplug and PM races with KUnit state tests, kselftest integration, KASAN/KCSAN/lockdep and safe fault injection.
8. Never inject arbitrary router config writes or disconnect live DMA without a proven quiescence and recovery plan.
9. Acceptance: reproducible scripts, exact kernel/config/topology/firmware record, trace and raw data, falsifiable hypotheses, test results and explicit unverified gaps. Lesson 104 labs remain unexecuted.



## Lesson 105 capstone extension — external PCIe/USB4 security and DMA-isolation gate

1. Keep device identity, user authorization, PCIe enumeration, requester identity and IOMMU confinement as distinct state/evidence items.
2. Record Thunderbolt domain security and `iommu_dma_protection` plus per-device authorization only when exposed; absence of an attribute is not proof of protection or lack thereof.
3. Map BDF/requester IDs through bridges and inspect actual IOMMU group membership/ACS topology; do not assume one PCI function equals one independent isolation unit.
4. Trace DMA API mappings and ownership for every ring and payload. Never substitute CPU physical addresses for DMA addresses.
5. During reset/revocation/removal, stop submissions, synchronize IRQ/work/completions, prove DMA quiescence or quarantine memory, retire requests exactly once, then unmap/free.
6. Treat deauthorization as potential PCI hot-remove. Include mounted NVMe/filesystem writeback and user-visible data-loss consequences in policy.
7. Audit NHI requester identity separately from downstream endpoint requesters and include firmware/DT/ACPI IOMMU associations, power domains, wake IRQ and interconnect votes.
8. Compare strict user authorization, firmware policy and conditional auto-authorization with explicit threat assumptions; do not blindly copy a udev example.
9. Acceptance evidence: pinned source call graph, IOMMU group/topology inventory, KUnit policy/lifetime tests, KASAN/KCSAN/lockdep, controlled IOMMU fault test on approved hardware, reset/hot-unplug/PM stress and complete raw evidence. Lesson 105 labs remain unexecuted.



## Lesson 106 capstone extension — firmware update trust and recovery gate

1. Keep repository metadata authenticity, payload integrity, device compatibility, image-format validation, controller authentication and post-boot health as separate acceptance criteria.
2. Trace the exact userspace-to-kernel-to-controller update path; record firmware target identity (host router, downstream router or retimer), hardware revision and route.
3. Validate offsets, alignment, section bounds and device IDs before flash writes. Unsupported vendor/layout must fail closed.
4. Separate write completion from authentication, activation/reset and health verification. Do not equate a timeout with success without path-specific evidence.
5. Audit runtime-PM references, topology mutex lifetime, asynchronous work, device references and expected NHI disappearance.
6. Do not claim A/B rollback or power-fail safety from bank names alone; require vendor boot-ROM semantics and approved interruption testing.
7. Acceptance evidence: parser/state-machine tests, negative malformed-image tests, fault injection at each transition, concurrency/suspend/rescan stress, recovery procedure, post-boot link/tunnel health, and explicit unverified limitations.
8. For SoC integration, include NHI DMA/IRQ shutdown, clocks/resets/power domains, wake sources, IOMMU context, interconnect vote and downstream audio/storage/display disruption. Lesson 106 labs remain unexecuted.

## Firmware/IPC lifecycle capstone extension — Lesson 107

The driver lifecycle track now includes a remote-processor service lifecycle gate: firmware identity/version validation; resource-table and reserved-memory review; reset/clock/regulator sequencing; mailbox callback context; RPMsg endpoint and transaction ownership; SCMI dependency handling; DMA quiescence; restart epochs; crash coredump; and remove/unbind synchronization. A capstone must demonstrate that old firmware cannot complete a new request or access buffers after restart. Required evidence: trace timeline, KUnit state/epoch tests, fault-injected timeout/crash/remove races, DMA/IOMMU teardown review and explicit platform-specific hardware quiescence assumptions. Lesson 107's C11 model is not a substitute for those tests.



## Lesson 108 capstone extension — DSP crash recovery and audio restoration

1. Define a single recovery coordinator and a monotonic firmware generation; every RPMsg/control completion must match both generation and live transaction identity.
2. Treat DMA quiescence as an independent proof. Record which hardware block owns bus mastering, what status/reset guarantees stop descriptor fetch, and whether the reset domain includes the DMA engine.
3. Quiesce new PCM/control submissions, synchronize IRQs, drain work/callbacks and retire requests exactly once before reclaiming any DSP-visible memory.
4. Distinguish coherent allocation from ownership/order correctness; document DMA API mapping type, sync transitions, IOVA domain, IOTLB completion and cache maintenance.
5. Re-negotiate firmware protocol/service capabilities after restart; never reuse cached endpoint, stream or descriptor identity without generation validation.
6. Restore clocks, resets, regulators and interconnect votes before DAI/PCM restart; define whether policy is explicit userspace restart, full teardown or transparent reconstruction.
7. Acceptance evidence: KUnit state/epoch tests, malformed/late/duplicate response tests, KASAN/KCSAN/lockdep, fault injection at every recovery phase, suspend/remove/crash stress, IOMMU fault correlation and raw audio/DMA traces.
8. A userspace state-machine model is policy documentation only. Capstone completion requires target SoC evidence that DMA cannot access reclaimed buffers after reset and that ALSA period/XRUN behavior is correct. Lesson 108 labs remain unexecuted.



 
## Lesson 109 capstone extension — DMA ownership and recovery

1. Document CPU VA, CPU PA, DMA address and IOVA separately; never infer one from another.
2. Record DMA mask, mapping type/direction, SG mapped count, IOMMU domain and map/unmap lifetime.
3. Specify descriptor state transitions, wrap/cycle protocol, ownership bit and DMA/MMIO ordering.
4. Define streaming sync transitions and cache-line alignment/sharing constraints.
5. Identify the actual bus master and prove its idle/reset/isolation semantics before buffer reuse.
6. Synchronize IRQ, callback and work lifetimes before unmap/free; audit termination context for deadlocks.
7. For ALSA cyclic DMA, correlate period time, callback latency, XRUN semantics and interconnect/power votes.
8. Acceptance evidence: KUnit ring/epoch/error tests, DMA API debugging, IOMMU fault correlation, KASAN/KCSAN/lockdep, reset/suspend/hot-unplug stress and target-hardware proof of quiescence. Lesson 109 labs remain unexecuted.


## Lesson 110 capstone extension — DMAengine provider scheduling and teardown

1. Map each client-visible virtual channel to provider state and document whether it owns a dedicated physical engine or competes for a shared engine.
2. Define request compatibility, arbitration, maximum non-preemptible quantum, fairness, priority inversion bounds and starvation counters.
3. Trace prep → submit(cookie) → issue_pending → hardware descriptor → IRQ/status → cookie completion → callback. Distinguish cookie identity from hardware slot/tag.
4. Document callback execution context and keep callback context alive until provider synchronization and client work draining are complete.
5. Prove the provider terminate/synchronize contract: no hardware descriptor access and no callback running/scheduled after synchronize returns.
6. Audit runtime-PM references, clock/reset sequencing, IRQ synchronization and shared physical IRQ teardown; never sleep under provider spinlocks.
7. Add KUnit coverage for cookie wrap, duplicate completion, virtual-channel reassignment, terminate with pending/active work, callback re-entry and stale generation.
8. Acceptance evidence: DMAengine test-client where supported, lockdep/KASAN/KCSAN, fault injection, multi-client starvation measurements, runtime suspend/resume and target-hardware reset/idle proof. Lesson 110 lab is instructional only and has not been compiled or executed.


## DMAengine provider implementation checkpoint — Lesson 111

Complete [Lesson 111 — virt-dma provider implementation](lessons/00-foundations/lesson-111-dmaengine-virt-dma-provider-implementation.md) before implementing a controller provider. Extend the lifecycle ledger with:
- descriptor allocation and hardware descriptor allocation;
- payload mapping ownership and failure unwind;
- cookie assignment versus hardware completion identity;
- submitted/issued/active/completed/reclaimable state;
- physical-engine reservation and virtual-channel fairness;
- residue accuracy and cyclic-period semantics;
- IRQ/work/callback synchronization;
- runtime-PM ownership at controller/engine/channel granularity;
- reset generation and stale completion handling.

Capstone acceptance criteria: a provider state machine with KUnit coverage for duplicate completion, allocation/map failure, terminate during IRQ, callback re-entry, reset with pending descriptors and remove with queued work. Run DMAengine test-client only on a known safe channel. Record actual config, hardware, logs and test results; expected output is not evidence. A memcpy pass does not validate cyclic audio, reset or teardown.



## Lesson 112 capstone extension — reliability evidence gate

1. Separate KUnit logic proof, DMATEST data-path proof, kselftest orchestration, fault-injection error-path evidence and HIL hardware evidence.
2. Record descriptor state, cookie, hardware tag, reset generation, mapping ownership, PM reference and channel reservation as independent fields.
3. Validate duplicate/late completion, lost IRQ, stale generation, allocation/map failure, terminate during callback, reset with pending work and remove with queued work.
4. Measure distributions: submit-to-start, start-to-IRQ, IRQ-to-callback, cyclic period jitter, worst-case arbitration wait and per-client fairness.
5. Never stress a production DMA channel or claim hardware quiescence from a software model. Identify provider, channel, SoC revision, firmware, kernel config and isolation plan.
6. Acceptance evidence includes KUnit results, safe DMATEST output, lockdep/KASAN/KCSAN where available, fault-injection logs, trace timelines and HIL proof of idle/reset/IOMMU semantics. Lesson 112 labs remain unexecuted.


## Lesson 113 capstone extension — performance and QoS evidence gate

1. Define workload matrix (PCM cyclic, SPI, storage, DSP, CPU/memory background traffic) and preserve kernel/config, SoC revision, firmware, clocks and thermal state.
2. Capture submit/start/completion-IRQ/callback timestamps, channel/cookie/hardware tag/reset generation and per-client bytes/queue depth. State which boundaries are not observable on the target.
3. Report throughput plus p50/p99/p99.9/max latency, cyclic jitter, deadline misses, fairness and sample count. Do not claim a hard bound from a finite stress run.
4. Separate controller arbitration from downstream NoC/DRAM contention using counters and one-variable-at-a-time controls.
5. Compare fixed priority, round-robin and weighted-credit policies only where hardware/provider semantics permit; bound non-preemptible transfer quantum and quantify starvation.
6. Record interconnect average/peak votes, failed vote behavior, runtime-PM transitions, clock state and power cost. A vote is intent, not automatically a deadline guarantee.
7. Acceptance evidence: repeatable raw traces/CSV, data-integrity checks, no XRUN/deadline regression under the defined workload, fair-service analysis and HIL confirmation. Lesson 113 arithmetic/analysis labs remain unexecuted.


## Lesson 114 capstone extension — interconnect and QoS lifecycle

1. Inventory every consumer path, DT name, provider node/route and shared node; validate against the target SoC binding, not copied IDs.
2. Record average/peak units and conversion formula, aggregation semantics and provider mapping to clocks/QoS/firmware votes.
3. Keep ICC vote, DMA quiescence, runtime-PM reference and clock/reset state as separate resources with explicit acquire/unwind/release order.
4. Test concurrent consumers, start/stop races, provider set failure, partial hardware programming, suspend/resume vote restoration and path release.
5. Trace requested votes, provider operating point, DMA queue/service/IRQ/callback timing, audio period jitter and competing traffic; document unobservable boundaries.
6. A successful `icc_set_bw()` is not a latency guarantee. Prove target hardware behavior with documented counters/readback and controlled HIL workload.
7. Acceptance evidence: DT schema validation, KUnit arithmetic/state tests, fault injection, lockdep/KASAN/KCSAN where available, repeatable trace data and target-board power/performance results. Lesson 114 lab remains unexecuted.


## Provider-side clock/power capstone extension — Lesson 115

1. Model shared PLL/mux relationships truthfully; test sibling rate constraints.
2. Calculate only encodable rates within legal parent, VCO and documented tolerance limits.
3. Keep provider callbacks within CCF context rules; use bounded lock waits and truthful rollback/error behavior.
4. Treat CCF prepare/enable, genpd state, regulator supply, reset, runtime-PM and ICC vote as separate lifetimes.
5. Test rate changes racing with stream start/stop, suspend, provider removal and reset; inject partial PLL programming and lock timeout where safe.
6. Acceptance evidence: KUnit rate-table/overflow/failure tests, lockdep, trace correlation, measured output clock, sibling-client concurrency and target-board suspend/resume. Lesson 115 lab is instructional and unexecuted.


## Provider power/reset lifecycle extension — Lesson 116

Lesson 116 adds provider-side reset and generic power-domain lifecycle to the capstone checklist. For every provider capstone, document: firmware reset-ID translation and bounds; shared/exclusive reset ownership; callback context and lock ordering; provider unregister synchronization; genpd parent/child graph; context-retention/loss behavior; power-off proof; DMA bus-master quiescence; IRQ/work drain; firmware IPC epoch invalidation; reverse-order unwind; and recovery validation. A successful reset callback or genpd power-off return must not be treated as proof of DMA safety unless the hardware contract establishes it.

Validation additions: KUnit for translation/state/error paths; fault injection for registration, reset and power timeouts; PM freezer/runtime-suspend stress; KASAN/KCSAN/lockdep; trace correlation; physical reset/clock/power-good measurements where available. Mark model-only and hardware-dependent evidence separately.


## Regulator-provider capstone extension — Lesson 117

For a regulator-provider capstone, record voltage selector encoding and legal range, min/max constraint intersection, coupled-rail relationships and sequencing, enable accounting, ramp/settling time, status/readback trustworthiness, regmap/I2C error behavior, notifier semantics, provider unregister synchronization and board-level fault handling. Keep regulator state distinct from clock rate, genpd state, reset state, ICC vote and DMA quiescence.

Required tests: selector bounds and overflow; simultaneous consumer requests; coupled-rail transitions; enable/disable balance; partial register update; I2C NACK/timeout; brownout notification; suspend/resume; provider removal with pending work; rollback failure. KUnit proves pure policy/state logic; KASAN/KCSAN/lockdep address memory/race/lock defects; only controlled hardware measurements establish ramp, settling, power-good and brownout behavior. Lesson 117 labs are instructional and unexecuted.


## Firmware-managed performance control capstone — Lesson 118

Use [Lesson 118](lessons/00-foundations/lesson-118-scmi-performance-protocol-internals-opps-fastchannels-dvfs.md) to add a firmware-managed performance domain to the driver lifecycle capstone.

Required ownership ledger:
- Linux consumer owns its OPP/CPUFreq or device performance request.
- SCMI protocol core owns transfer objects, sequence tracking and response routing.
- Transport owns channel signaling/shared-memory protocol state.
- Firmware owns platform arbitration and physical clock/voltage programming where specified.
- DMA engine and IOMMU own their independent buffer/mapping lifecycle; a DVFS request does not quiesce DMA.

Capstone tests: shared-domain policy consistency, OPP/level translation, async transition observation, firmware limit notification, fast-channel rate limiting, timeout/reset with an in-flight request, and audio deadline behavior under thermal throttling. Keep protocol control-plane tests separate from PCM/DMA data-plane validation. Never infer physical frequency or rail state from a successful request return alone.


## SCMI transport reliability capstone extension — Lesson 119

Add a transport reliability review to the driver lifecycle capstone. Maintain an ownership table for protocol client, SCMI transfer/token, channel, shared-memory region, mailbox IRQ/callback, firmware operation and physical resource. For each transaction define one terminal state and the exact point at which transfer/token reuse is safe.

Required failure cases: timeout racing response IRQ; late response after timeout; firmware restart with multiple outstanding requests; stale shared-memory status; non-coherent payload visibility; mailbox callback during remove; xfer-pool exhaustion; non-idempotent retry; suspend/resume channel loss. Reject the assumption that timeout equals remote cancellation or that a mailbox interrupt proves protocol success.

Validation: KUnit terminal-state/token/response validation; KCSAN timeout/IRQ races; KASAN callback teardown; lockdep lock ordering; injected send failure/timeout/malformed response/firmware restart; trace request-to-response tail latency; HIL verification of memory coherency and mailbox behavior. Keep SCMI control-plane validation separate from DMA/PCM data-plane correctness. Lesson 119 model/source/trace labs are instructional and unexecuted.


## SCMI discovery and event-lifecycle capstone extension — Lesson 120

For every SCMI notification consumer, record the discovered protocol version, domain/attribute bounds, supported commands/events, local registration state, firmware subscription state, callback context and teardown synchronization. Keep requested/effective/limited resource state distinct. Define coalescing/backpressure policy and stale-event handling across firmware restart. Never treat a notification as proof of physical clock/voltage transition without protocol-defined readback or independent measurement.

Acceptance evidence: KUnit for version/attribute parsing, subscription rollback, event-source validation, coalesced reconciliation and generation rejection; KCSAN/KASAN/lockdep for callback/remove races; injected event storm, partial subscription failure and firmware restart; trace correlation with thermal, OPP, ICC, DMA and ALSA; target firmware validation of event reliability/order semantics. Lesson 120 labs remain instructional and unexecuted.


## SCMI sensor telemetry capstone extension — Lesson 121

For each sensor consumer, maintain a telemetry contract: protocol/version, sensor ID/descriptor, units and scale, legal range, sampling/update behavior, validity/error status, timestamp clock domain, maximum acceptable age, notification/buffer capability, callback context and firmware-session recovery. Keep acquisition time distinct from Linux receive time. Do not equate a sensor event with a thermal trip or a policy decision with a physical clock/rail change.

Required failure cases: stale sample after resume; timestamp reset/wrap after firmware restart; notification callback racing remove; event storm and bounded queue overflow; malformed descriptor/reading; transient transport timeout; unsupported optional capability; thermal hysteresis oscillation; sensor update delay while audio DMA is active.

Acceptance evidence: KUnit descriptor/scale/range/freshness/timestamp policy tests; KCSAN/KASAN/lockdep for callback and teardown; fault injection for malformed data, timeout, event storm and restart; trace correlation from sample acquisition/receive through thermal policy and cooling-device update; HIL sensor calibration and thermal response. Validate audio XRUN and DMA correctness independently from sensor telemetry. Lesson 121 labs are instructional and unexecuted.


## Thermal policy and cooling-device lifecycle capstone — Lesson 122

Extend the driver lifecycle review across sensor provider, thermal zone, trip descriptors, governor, thermal instances, cooling provider and physical actuator. Maintain an ownership/lifetime table for zone registration, sensor callbacks, governor work, instance links, cooling-device registration and sysfs exposure. Explicitly test valid empty-trip zones, provider unregister, delayed actuator completion, governor switch, suspend/resume, event storms and provider errors.

For CPU/DSP/GPU/NoC systems, separate CPUFreq/devfreq limits from DSP firmware performance caps and interconnect bandwidth votes. Correlate thermal sample age, trip state, governor target, cooling-device state, actual frequency/power and DMA/ALSA deadlines. A cooling state update does not prove physical cooling or audio deadline compliance.

Acceptance evidence: KUnit for trip/instance bounds and state mapping; kselftest for exposed interfaces; KASAN/KCSAN/lockdep for callback/remove/work races; fault injection for empty trips, provider failure and stale sensors; trace latency from sample to actuator; HIL calibration for sensor and actuator response. Lesson 122 labs remain instructional and unexecuted.


## CPUFreq cooling and scheduler-capacity lifecycle capstone — Lesson 123

Extend the thermal lifecycle into CPUFreq policy and scheduler capacity. Track cooling-state mapping, policy min/max constraints, shared/related CPU masks, driver target path, transition completion/readback, architecture thermal-pressure source and scheduler-visible capacity. Explicitly model CPU hotplug, policy teardown, firmware clamps, fast-switch context and stale pressure recovery.

Failure cases: hotplug during cooling update; policy unregister with deferred work; firmware accepts a request but clamps the operating point; scheduler pressure lags the cap; pressure remains after cooling clears; CPU throttling coincides with DSP audio XRUNs because the true bottleneck is NoC/ICC or DMA. Do not equate MHz with capacity or CPU capacity with system throughput.

Acceptance evidence: KUnit for mapping/bounds model; kselftest for policy interfaces; KCSAN/lockdep for hotplug/update races; KASAN for provider teardown; fault injection for transition failure and firmware clamp; trace correlation of thermal trip, QoS limit, transition, scheduler capacity and task placement; HIL characterization with DSP clock, ICC/NoC, DMA latency and ALSA deadlines. Lesson 123 labs are instructional and unexecuted.



## CPUFreq driver transition and recovery capstone — Lesson 124

Implement or audit a per-policy CPUFreq driver against the exact target kernel. Document shared CPU masks, policy lifetime, supported callback mode, frequency/OPP table, transition latency, voltage/clock/ICC dependencies, readback authority and suspend/resume behavior. Compare a sleepable target_index path with fast_switch and firmware-autonomous setpolicy. Inject failures at every sequencing step; test firmware timeout followed by late completion, thermal clamp, CPU hotplug during policy update, suspend during transition and remove with pending work. Acceptance evidence: KUnit for table/rollback/resume state helpers; lockdep/KCSAN for policy/hotplug concurrency; KASAN for async teardown; kselftest for policy limits; trace correlation of target, transition, actual clock, scheduler capacity and audio period completion. Never claim a synthetic model proves hardware behavior.


## Scheduler-driven DVFS and deadline analysis

Complete [Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md) before tuning a latency-sensitive driver based on CPU frequency. Record PELT/update cadence, governor rate limits, policy membership, thermal/QoS caps, driver transition mode and measured-frequency semantics. For audio/DSP, correlate scheduler wakeup/run latency with DMA progress, DSP firmware response and interconnect bandwidth; CPU utilization alone is not a deadline proof.



## Scheduler placement, affinity and CPU-hotplug lifecycle — Lesson 126

For each latency-sensitive driver worker or IRQ thread, document the effective CPU mask, cpuset constraints, IRQ affinity, scheduler class/priority, migration-disable regions, CPUFreq policy membership, NUMA/cache locality and behavior when allowed CPUs disappear. Treat affinity as a constraint, not a permanent CPU reservation. Compare pinning, cpuset partitions and scheduler-managed placement using measured tail latency and throughput.

Failure cases: IRQ-thread affinity update races CPU offline; task migration stopper chooses a destination that becomes unavailable; device remove races wakeups or threaded IRQ; long migrate_disable section obstructs hotplug; RT worker starves recovery/housekeeping; pinned worker overloads one CPU; migration increases remote NUMA access. For PCIe/NVMe and networking, correlate MSI-X queue affinity, NAPI/softirq placement and completion worker scheduling. For audio, correlate IRQ-to-thread wakeup, sched_wakeup-to-switch, DMA completion, DSP service, ICC/NoC bandwidth and ALSA period deadlines.

Acceptance evidence: scheduler tracepoint timeline and p50/p95/p99/max wakeup latency; kselftest/stress for affinity changes during CPU hotplug and cpuset updates; KCSAN/lockdep/KASAN where relevant; syzkaller regression coverage for migration/affinity races; lockdep-safe device teardown proving IRQ/work producers are quiesced before state release. The userspace affinity lab in Lesson 126 is instructional and unexecuted; it does not prove scheduler internals or hardware deadlines.


 
## Scheduler topology, NUMA and EAS platform-integration capstone — Lesson 127

Audit the platform topology contract end-to-end: firmware/DT/ACPI CPU and NUMA descriptions, architecture capacity/frequency-invariance callbacks, scheduler domains/root domains, Energy Model performance-domain CPU masks and cost tables, CPUFreq policy boundaries and schedutil behavior. Maintain an ownership/lifetime diagram for EM provider registration, root-domain associations, RCU readers, topology rebuild, CPU hotplug, cpuset partition updates and provider unregister.

Failure-first cases: EM unregister racing topology rebuild; one EM performance domain intersecting multiple exclusive root domains; hotplug while EAS evaluates wakeup candidates; thermal/QoS clamp invalidating predicted OPP; bad power units or characterization causing ranking inversion; NUMA page locality degrading after task migration; audio worker placed on an energy-efficient CPU but missing deadlines because DSP/DMA/NoC service dominates.

Compare EAS, capacity-only balancing, cpuset isolation and firmware placement. Acceptance evidence: validate EM tables against calibrated power across OPP/load/temperature; verify runtime EAS eligibility; stress CPU hotplug and cpuset partitions; collect scheduler wakeup/migration trace and p50/p95/p99/max latency; use KUnit for model helpers where available, kselftest for cpuset/NUMA, KASAN/KCSAN/lockdep for provider/topology lifetime, and HIL for CPU/DSP/DMA/ICC/NoC/ALSA correlation. Lesson 127 labs are instructional and unexecuted.


## NUMA memory locality and device-pinned buffer capstone — Lesson 128

Audit the entire locality/ownership chain for registered I/O buffers: userspace VMA and memory policy, folio node, pin owner and lifetime, IOMMU/IOVA mapping, PCIe device/root-port locality, queue/IRQ affinity, completion worker CPU, and task/cpuset placement. Treat task migration and page migration as separate operations. Do not infer physical NUMA location from dma_addr_t.

Failure-first cases: task moves but pinned pages remain remote; buffer unpin races teardown; page migration races secondary-MMU invalidation; cpuset/hotplug removes the preferred CPU; memory pressure prevents destination allocation; shared buffers produce mixed per-thread locality; NUMA scans increase fault/CPU overhead; audio XRUNs persist despite local memory because DSP/DMA/NoC service dominates.

Compare automatic hinting-fault balancing, explicit mempolicy/cpuset, first-touch, queue/IRQ affinity and proposed accessed-bit sampling for non-migratable mappings. Acceptance evidence: record topology and distance matrix; verify pin/unpin ownership; correlate task CPU, folio node, IOMMU/device queue and completion latency; measure p50/p95/p99/max; test cpuset/hotplug and memory pressure; use KASAN/KCSAN/lockdep and KUnit/kselftest where supported; validate secondary-MMU behavior in a controlled KVM/VFIO environment. Lesson 128 labs are instructional and unexecuted.


## Memory tiering and DAMON policy integration capstone — Lesson 129

Design an end-to-end memory policy for a multi-tier SoC/server. Keep DAMON's sampled access signal separate from DAMOS eligibility and from the VM operation that performs reclaim/migration. Document region granularity, sampling/aggregation lag, quota and watermark hysteresis, filters, action-set support, node tier/demotion graph, memory hotplug and rollback.

Failure-first cases: hot/cold phase inversion; reclaim of a refault-heavy file cache; dirty writeback saturating NVMe; pinned PCIe DMA buffers misclassified as movable; node-offline invalidating a destination; KVM secondary-MMU stale translations; policy teardown racing worker activity; DSP/audio buffers faulting or moving near a period deadline.

Compare normal MGLRU/reclaim, DAMON proactive reclaim, NUMA balancing/tiering, application mempolicy and static DMA/audio pools. Acceptance evidence: scheme tried/applied/quota stats; pgscan/pgsteal/pgdemote/pgpromote/refault counters where present; PSI; writeback and NVMe queue latency; task and folio locality; p50/p95/p99/max; energy; audio XRUN count. Use KUnit/kselftest, KASAN/KCSAN/lockdep, memory pressure, hotplug and controlled KVM/VFIO tests where available. Lesson 129 labs are instructional and unexecuted.


## Memory-pressure, cgroup and device-lifetime capstone — Lesson 130

Build a resource budget for audio/DSP, networking, GPU and PCIe/NVMe services under cgroup v2. Document memory.current/stat/events/pressure, min/low/high/max and swap boundaries at every ancestor. Distinguish task exit from DMA/firmware quiescence.

Failure-first cases: memory.high stalls an audio worker; memory.max invokes cgroup OOM while a DMA queue is active; pinned buffers prevent reclaim; writeback saturates NVMe; OOM victim exit races work/IRQ callbacks; child protection exceeds ancestor budget; PSI-driven userspace policy oscillates CPU/DSP performance.

Compare fixed high/max limits, protected low/min budgets and PSI-driven userspace control. Acceptance evidence: memory.events and PSI deltas, reclaim/refault/writeback, block latency, task wakeup tails, DMA completion and audio XRUN correlation. Use cgroup selftests, KASAN/KCSAN/lockdep, fault injection and controlled device teardown. Lesson 130 labs are instructional and unexecuted.


## User-page pinning, notifier and DMA teardown capstone — Lesson 131

Design the ownership state machine for a process buffer consumed by PCIe/RDMA, a GPU userptr path or a remote DSP. Keep these objects separate: mm/VMA, pinned page/folio references, SG table, DMA mapping/IOVA, device descriptors, completion work, notifier registration and device references.

Required invariants:
- Every successful pin has exactly one matching unpin; partial pin results are handled by acquired count.
- Device-written pages receive dirty accounting when required.
- No DMA descriptor is published until the mapping and notifier sequence are validated.
- No page is unpinned or IOVA released until hardware and device-side translation caches can no longer access it.
- Notifier unregister waits for callbacks/work to drain; remove/reset cannot free callback state early.
- Long-term pin budgets are explicit and observable; DAX and other unsupported page types are rejected according to the target kernel contract.

Failure-first cases: munmap/mremap during active DMA; fork/COW and read-only pin exclusivity; partial GUP result followed by SG allocation failure; IOMMU map failure after pin; reset or hot-unplug during completion; firmware crash with a remote DSP holding a descriptor; stale ATS/PASID translation; memory hot-remove blocked by long-term pins; cgroup OOM while a device owns buffers.

Compare bounce buffers, per-request short pins, long-term registered buffers and SVA/PASID. Acceptance evidence: exact pin/unpin and map/unmap counts; notifier sequence/retry outcomes; IOMMU fault counters; queue/fence completion; dirty/writeback accounting; per-mm/device pin budget; KASAN/KCSAN/lockdep; GUP/MM selftests; stress with fork/unmap/THP split; RDMA/VFIO/GPU HIL; audio p99/p99.9 and XRUN counts under pressure. Lesson 131's userspace mlock observer ran, but no kernel pin, DMA or hardware validation is claimed.
