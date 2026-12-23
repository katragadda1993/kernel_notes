# Complete Curriculum: Linux Kernel Programming from Basics to Advanced

Each module should contain a lesson, kernel-source walkthrough, lab, debugging exercise and review questions. Track completion in [PROGRESS.md](PROGRESS.md).

## Stage 0 — Systems foundations
1. OS responsibilities; user mode vs kernel mode
2. CPU privilege levels, traps, exceptions, interrupts and system calls
3. Boot flow: firmware, bootloader, kernel, initramfs and userspace
4. x86-64 and ARM64 architecture basics
5. C refresh: pointers, structs, unions, bit operations and undefined behavior
6. ELF, linker, symbols, sections, relocation and calling conventions
7. Endianness, alignment, cache lines, barriers and atomics
8. Shell, Git, Make, GCC/Clang, GDB and cross-compilation
Lab: inspect an ELF binary and trace a system call.

**Completed lesson:** [Lesson 01 — The User/Kernel Boundary](lessons/00-foundations/lesson-01-user-kernel-boundary.md) covers OS protection, CPU privilege states, system calls, exceptions and interrupts. Its x86-64 lab was built and run; arm64 and strace validation remain outstanding.

**Completed lesson:** [Lesson 02 — Linux Boot and Early Initialization](lessons/00-foundations/lesson-02-linux-boot-and-early-init.md) covers the bootloader handoff, x86/arm64 entry paths, start_kernel(), initcalls, initramfs and PID 1. The archive/chroot lab passed; QEMU boot remains unverified.

**Completed lesson:** [Lesson 03 — C, ELF, Linker and Kernel Build Foundations](lessons/00-foundations/lesson-03-c-elf-kernel-build.md) covers kernel C types/annotations, structure layout, bit masks, ELF sections/symbols/relocations, linker scripts, Kconfig and Kbuild. The x86-64 ELF lab and an external module compile passed; see PROGRESS.md for exact toolchain and compatibility limits.

## Stage 1 — Kernel architecture and environment
1. Kernel source tree and subsystem ownership
2. Mainline, stable, LTS and vendor kernels
3. Kconfig, Makefiles, configuration fragments and generated headers
4. Configure, build, install and boot a kernel safely
5. Kernel command line, initramfs and root filesystem
6. Coding style, documentation and source navigation
7. Out-of-tree modules and module lifecycle
8. printk, dmesg and dynamic debug
Lab: build and boot a kernel in QEMU; load a hello module.

**Completed lesson:** [Lesson 02 — Linux Boot and Early Initialization](lessons/00-foundations/lesson-02-linux-boot-and-early-init.md) introduces the boot and initramfs path; a full QEMU kernel boot remains a follow-up validation.

**Completed lesson:** [Lesson 03 — C, ELF, Linker and Kernel Build Foundations](lessons/00-foundations/lesson-03-c-elf-kernel-build.md) introduces the compiler/object/linker/Kbuild path and a safe external-module build.

**Completed lesson:** [Lesson 04 — Linux Kernel Source Tree, Configuration and Reproducible Builds](lessons/00-foundations/lesson-04-kernel-tree-config-reproducible-builds.md) covers source ownership, MAINTAINERS, Kconfig dependencies, config fragments, Kbuild output trees, ARCH/toolchain selection and build provenance. Its audit helper was syntax-checked and exercised against a mock fixture; a real full kernel build remains unverified.

## Stage 2 — Kernel C and essential APIs
1. Kernel coding conventions and GNU C
2. Kernel types: size_t, phys_addr_t, dma_addr_t and __iomem
3. Allocation: kmalloc, kzalloc, kcalloc, vmalloc and devm
4. Error pointers, errno and cleanup patterns
5. Lists, rbtrees, xarrays, IDR and IDA
6. refcount_t, kref and object lifetime
7. Completions, wait queues and poll
8. Workqueues, timers and delayed work
9. Per-CPU data and CPU hotplug awareness
Lab: build a module with managed resources, asynchronous work and robust error unwinding.

**Completed lesson:** [Lesson 05 — Kernel Runtime Essentials: Modules, Parameters, Logging and Safe Teardown](lessons/00-foundations/lesson-05-kernel-runtime-modules-logging-debugging.md) covers module load/unload, validated parameters, printk/pr_*/dev_* logging, dynamic debug, delayed-work lifetime, error unwinding and safe teardown. The external module compiled against 6.12.107 headers; runtime insertion was not attempted because the host kernel is 6.18.57.

**Completed lesson:** [Lesson 06 — Kernel Memory Allocation and GFP Context](lessons/00-foundations/lesson-06-memory-allocation-gfp.md) covers kmalloc/kzalloc/kcalloc, kmem_cache, alloc_pages, vmalloc/kvmalloc, GFP context, buddy/SLUB roles, DMA allocation boundaries and allocator observability. Its module compiled against 6.12.107 headers and its read-only observer ran on the 6.18.57 host; module runtime was not attempted because the versions differ. The deeper page allocator, reclaim, compaction and VM internals remain in Stage 3/13.

**Completed lesson:** [Lesson 07 — Kernel Object Lifetime, References and Error Unwinding](lessons/00-foundations/lesson-07-object-lifetime-references-error-unwinding.md) covers ERR_PTR conventions, refcount_t/kref, device/kobject references, devres lifetime, RCU lookup, asynchronous callback ownership and probe/remove failure unwind. Its delayed-work module compiled against 6.12.107 headers but was not loaded on the 6.18.57 host; see PROGRESS.md for exact limits.

## Stage 3 — Core kernel internals
1. Process creation, fork/exec and task_struct
2. Scheduler classes, run queues and context switching
3. Virtual memory, page tables and page faults
4. Page allocator, slab allocators, GFP flags and reclaim
5. VFS: file, inode, dentry and mount concepts
6. System calls and safe user/kernel data transfer
7. Hard IRQ, softirq and threaded IRQ contexts
8. Preemption, RCU, seqlocks and read/write synchronization
9. Lock ordering, deadlocks and lockdep
10. Races, use-after-free and reference leaks
Lab: trace a system call and diagnose a deliberately introduced race.

**Completed lesson:** [Lesson 08 — Execution Contexts and Synchronization](lessons/00-foundations/lesson-08-execution-contexts-synchronization.md) covers process, hard-IRQ, threaded-IRQ, softirq, workqueue and timer contexts; mutex/spinlock/raw-spinlock selection; IRQ/BH exclusion; wait queues and completions; PREEMPT_RT semantics; and CPU/DMA memory ordering. The lab module compiled and linked with W=1 against 6.12.107 headers and passed modinfo/readelf inspection. It was not loaded on the 6.18.57 host because the kernel/header versions differ.

**Completed lesson:** [Lesson 09 — Task State, Process Creation and Scheduler Fundamentals](lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals.md) covers task_struct, task/process/thread identity, PID/TID/TGID, task and exit states, fork/clone/clone3, TASK_NEW publication, wakeup, per-CPU runqueues, scheduling classes, EEVDF and context switching. Its userspace lab built with GCC 14.2.0 and passed six consecutive runs, observing S/Z states, COW/shared memory and pthread TGID/TID behavior. Kernel scheduler tracepoints were not exercised because tracefs/perf tools were unavailable.

**Completed lesson:** [Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults.md) covers mm_struct, VMAs and Maple Tree, the five-level software page-table hierarchy, TLB behavior, x86/arm64 fault entry, handle_mm_fault(), demand-zero allocation, COW, file-backed faults, mprotect/munmap and the distinction between CPU page tables and IOMMU mappings. Its mmap/mincore/getrusage/fork-COW/mprotect lab built with GCC 14.2.0 and passed six consecutive runs on Linux 6.18.57 x86-64. The lab does not inspect private kernel PTEs or exercise major file-backed I/O faults.

## Stage 4 — Driver model and user interfaces
1. Linux device model: device, driver, bus and class
2. Character devices and major/minor numbers
3. file_operations: open, read, write, poll, ioctl, mmap and release
4. sysfs, procfs, debugfs and configfs
5. udev, devtmpfs and device-node lifecycle
6. Platform devices and platform drivers
7. Device Tree: nodes, properties, phandles and bindings
8. ACPI enumeration and firmware-described devices
9. devres, probe ordering and deferred probe
10. remove, shutdown and hot-unplug safety
Lab: create a character driver and a simple platform driver.

**Completed lesson:** [Lesson 16 — Platform Driver Model, Device Tree/ACPI Resources, MMIO, Probe Deferral and Device/Driver Binding](lessons/00-foundations/lesson-16-platform-driver-device-tree-acpi-mmio-probe-deferral.md) covers platform-device enumeration versus driver binding, OF/ACPI match order, resource translation, managed MMIO mapping, clocks/resets/PM domains, supplier links, -EPROBE_DEFER, devres ordering and safe unbind. Its illustrative external module compiled with W=1 against 6.12.107 headers and passed modinfo/readelf inspection; it was not loaded on the 6.18.64 host. The schematic DTS was not compiled or schema-validated because dtc/dt-schema were unavailable.

## Stage 5 — Register-level hardware programming
1. MMIO vs port I/O; map and unmap registers
2. readl/writel, relaxed accessors and endianness
3. Register fields, reserved bits and read-modify-write hazards
4. Posted writes, readback and ordering
5. Interrupt status/ack registers and interrupt storms
6. Shared IRQs, threaded IRQs, MSI and MSI-X
7. Polling, timeout and recovery design
8. Reset sequencing and device readiness
9. Hardware state machines and safe teardown
10. regmap and register-level debug
Lab: implement a mock register-backed driver and document its register sequence.

**Completed lesson:** [Lesson 17 — Interrupt Subsystem: IRQ Domains, irqchip, Threaded IRQs, MSI/MSI-X, Affinity and Safe Teardown](lessons/00-foundations/lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md) covers hwirq/virq mapping, hierarchical IRQ domains, irqchip and flow handlers, request_threaded_irq(), shared IRQs, IRQF_ONESHOT, MSI/MSI-X vector allocation, affinity, tracing and synchronized teardown. Its illustrative external module compiled with W=1 against 6.12.107 headers and passed MODPOST/link/modinfo/readelf checks; it was not loaded on the 6.18.64 host. The deterministic userspace model passed six checks and six runs; no real irqdomain, MSI-X or hardware test is claimed.

## Stage 6 — DMA and high-speed interconnects
1. CPU virtual, physical and device DMA addresses
2. DMA masks; coherent vs streaming mappings
3. dma_alloc_coherent, dma_map_* and dma_sync_* APIs
4. Scatter-gather lists, descriptor rings and ownership
5. Cache coherency, barriers, descriptor ordering and doorbells
6. DMAengine provider/client architecture
7. Cyclic DMA, completion and residue
8. PCIe enumeration, config space, BARs and resources
9. PCIe DMA, MSI/MSI-X, reset, AER and hotplug
10. IOMMU, IOVA and DMA isolation
Lab: implement a DMAengine client and trace descriptor ownership end to end.

## Stage 7 — Peripheral buses
1. I2C adapter/client model, transfers, retries and errors
2. SPI controller/device model, modes, chip select and queues
3. I3C model, dynamic address assignment and transfers
4. GPIO descriptors, pinctrl and interrupt mapping
5. regmap, regcache and volatile registers
6. Firmware nodes and common device properties
7. Bus recovery, timeouts and suspend/resume
8. Enumeration and device removal
Lab: write a mock I2C or SPI client and exercise error paths.

## Stage 8 — Power and platform integration
1. Common Clock Framework: providers, consumers and rates
2. Reset controller framework and reset ordering
3. Regulators and voltage sequencing
4. Runtime PM, usage counts and autosuspend
5. System suspend/resume and wakeup sources
6. devfreq, OPP tables and performance states
7. Thermal framework and cooling devices
8. Interconnect bandwidth requests
9. Pin states and low-power states
10. Probe dependencies and power-domain sequencing
Lab: add runtime PM to a driver and test repeated suspend/resume.

**Completed lesson:** [Lesson 18 — Clocks, Resets, Regulators, Runtime PM, System Sleep and Device Power Sequencing](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md) covers CCF prepare/enable and rate control, regulator constraints/shared rails, reset ownership, genpd/device links, runtime-PM usage/autosuspend, system sleep/wakeup, DMA/firmware quiescence and audio/DSP/PCIe examples. Its userspace sequencing model passed 17 assertions and six additional runs; the illustrative external module compiled with W=1 against 6.12.107 headers but was not loaded on the 6.18.64 host. No hardware PM behavior is claimed.

## Stage 9 — Audio and DSP driver engineering
1. ALSA architecture: cards, PCM, controls and components
2. PCM lifecycle: hw_params, prepare, trigger, pointer and mmap
3. Periods, buffers, constraints, timestamps and XRUNs
4. ASoC machine, codec, CPU DAI and component drivers
5. DAPM widgets, routes and power sequencing
6. DMA-backed audio and cyclic transfers
7. SoundWire enumeration, banks, ports and stream lifecycle
8. HD Audio controller, CORB/RIRB, stream descriptors and BDL
9. I2S/TDM framing, clocks, slots and codec integration
10. DSP firmware loading, IPC/mailbox and memory windows
11. Audio PM, clocking, latency and glitch debugging
12. Audio tracepoints, loopback tests and end-to-end validation
Lab: trace an ALSA PCM stream from userspace through DMA to hardware.

## Stage 10 — Networking, storage, USB and graphics
1. Network device model, NAPI, SKB and DMA rings
2. Ethernet MAC/PHY, phylink, MDIO and offloads
3. USB architecture, URBs, endpoints and xHCI
4. Block layer, requests, bios and blk-mq
5. NVMe queues, doorbells, interrupts and timeout recovery
6. SCSI and storage error handling
7. DRM/KMS, GEM/TTM and display pipelines
8. GPU memory, fences, DMA-BUF and synchronization
9. Device reset, firmware loading and recovery
10. Performance counters and subsystem tracing
Lab: trace one packet, USB transfer, block request or display commit.

## Stage 11 — Testing, debugging, security and performance
1. KUnit and test fixtures
2. kselftest and subsystem test suites
3. Sparse, Smatch, Coccinelle and compiler diagnostics
4. KASAN, KCSAN, UBSAN, KFENCE and kmemleak
5. lockdep, DEBUG_ATOMIC_SLEEP and fault injection
6. ftrace, trace-cmd, perf and function-graph tracing
7. Crash dumps, vmcore, crash utility and pstore
8. syzkaller concepts and reproducer minimization
9. Capabilities, namespaces and LSM overview
10. Input validation, ioctl design and DMA isolation
11. Latency, throughput, CPU and power profiling
12. Regression testing and git bisect
Lab: reproduce and fix a race or error-path bug with a regression test.

## Stage 12 — Upstream-quality engineering
1. MAINTAINERS, subsystem docs and contribution guidelines
2. Find maintainers and inspect recent commit history
3. Minimal patches and logical patch series
4. Commit messages, Signed-off-by and patch formatting
5. checkpatch, builds and subsystem tests
6. Review lifetime, locking, ABI and error-path correctness
7. Submit patches using the subsystem's accepted workflow
8. Respond to review and revise patches
9. Stable backports, Fixes tags and regression handling
10. Capstone: implement, test, document and submit a driver improvement

## Recommended path for hardware engineers
Prioritize Stages 0–6, then Stage 8 and Stage 9. Continue through other subsystems while practicing upstream contribution. Do not skip synchronization, memory lifetime, DMA semantics or error unwinding.

## Lesson cadence
Break stages into focused 45–90 minute lessons. A lesson is complete only when its lab, expected output, failure cases and knowledge check are present. Link to exact upstream source revisions rather than copying large source files.


## Stage 13 — Architecture, boot and advanced memory
1. x86-64 and ARM64 exception entry, privilege levels and context switching
2. SMP boot, CPU hotplug, topology, NUMA and cache locality
3. TLB shootdowns, page-table locking and memory barriers
4. Buddy allocator, SLUB internals, reclaim, compaction and huge pages
5. Page cache/folios, dirty/writeback, readahead, reclaim, workingset/MGLRU, swap, memcg/PSI and OOM
6. Early boot, initcalls, linker sections and initramfs handoff
7. Boot-time failures, early console and panic triage
Lab: trace a page fault and allocation path on a pinned kernel revision.

Completed foundation lessons: [Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults.md); [Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom.md); [Lesson 12 — Page Allocator Internals, Buddy Allocation, Per-CPU Page Lists, SLUB and Compaction](lessons/00-foundations/lesson-12-page-allocator-internals-buddy-pcp-slub-compaction.md).

## Stage 14 — Firmware and heterogeneous SoC integration
1. remoteproc lifecycle, firmware loading and crash recovery
2. RPMsg endpoints, virtio transport and shared-memory vrings
3. Mailbox controller framework and interrupt-driven IPC
4. SCMI protocols, transports and firmware-owned resources
5. Shared memory, cache maintenance, IOMMU and DSP/accelerator access
6. Power domains, interconnect bandwidth and device dependencies
7. Secure firmware loading, authentication and version compatibility
8. Debugging host/firmware ownership, timeouts and reset races
Lab: build a host-side mock or QEMU-based IPC exercise; document what requires real hardware.

## Stage 15 — eBPF and modern observability
1. BPF architecture, bytecode, maps, helpers and program types
2. Verifier model, BTF, CO-RE and kfuncs
3. Tracepoints, fentry/fexit, kprobes, uprobes and perf events
4. bpftrace and libbpf-based tooling
5. sched_ext architecture and BPF-defined scheduling policy
6. BPF performance, safety boundaries and production rollout
Lab: instrument a driver or kernel subsystem without modifying its source.

## Stage 16 — Virtualization and device assignment
1. KVM, VM exits, vCPU lifecycle and virtual interrupts
2. virtio, vhost and virtqueue descriptor ownership
3. VFIO, IOMMU groups and device assignment
4. SR-IOV, PF/VF lifecycle and isolation
5. Guest/host memory mapping and DMA translation
6. Virtualized device reset, migration and error recovery
Lab: trace a virtio or VFIO data path in a VM.

## Stage 17 — VFS, filesystems, storage and advanced networking
1. VFS operation tables, inode/dentry lifetime and mount namespaces
2. VFS/page-cache integration, writeback, direct I/O and filesystem consistency
3. Block multiqueue, blk-mq scheduling and NVMe queue lifecycle
4. TCP/IP receive/transmit paths, NAPI and SKB lifetime
5. XDP, AF_XDP, zero-copy and NIC queue scaling
6. RSS, RPS/RFS, IRQ affinity and NUMA-aware networking
7. Lock contention, batching and high-throughput networking
Lab: trace one I/O or packet end-to-end and measure the bottleneck.

## Stage 18 — Rust for Linux and current kernel engineering
1. Rust-for-Linux architecture, bindings and safe abstractions
2. Driver support boundaries, pinning, ownership and FFI
3. C/Rust interoperability and review expectations
4. Stable API reality, subsystem interfaces and backport constraints
5. Kernel CI, regression tracking and bisect workflows
6. AI-assisted patch generation/review: evidence, validation and maintainer expectations
7. Maintainer workflows, patch series quality and long-term maintenance
Lab: inspect a merged Rust or core-kernel change and compare its C and Rust boundaries.

## Cross-cutting capstone projects
- Character driver with robust lifetime and concurrent access
- Platform/Device Tree driver with MMIO, IRQ and runtime PM
- DMAengine client with descriptor ownership and coherency tests
- PCIe device lifecycle and AER/reset recovery analysis
- Mock I2C/SPI driver with fault injection
- ALSA PCM driver/path analysis with XRUN and latency diagnosis
- remoteproc/RPMsg mailbox IPC design review
- Driver teardown race and use-after-free investigation
- Kernel performance regression bisect and trace-based root cause
- Small upstream-quality patch with tests and review response

## Trend-driven learning rule
The curriculum is a stable foundation, not a frozen syllabus. Each run must inspect current mainline and linux-next activity, identify relevant merged changes, and add focused lessons when the change materially affects kernel architecture, APIs, drivers, performance, security or engineering practice. Do not turn every commit into a lesson; prioritize impact and explain why.


**Completed lesson:** [Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom.md) covers address_space/XArray, folios, dirty/writeback, readahead, kswapd/direct reclaim, workingset/MGLRU, swap, memcg, PSI and OOM. Its bounded userspace observer passed six runs; no real pressure, swap or OOM was induced.

**Completed lesson:** [Lesson 12 — Page Allocator Internals, Buddy Allocation, Per-CPU Page Lists, SLUB and Compaction](lessons/00-foundations/lesson-12-page-allocator-internals-buddy-pcp-slub-compaction.md) covers nodes/zones, allocation orders, migration types, buddy split/coalesce, PCP batching, current SLUB sheaves/barn, reclaim/compaction and DMA allocation constraints. Its deterministic model passed six runs and the read-only observer parsed /proc/buddyinfo and /proc/slabinfo; actual kernel high-order allocation, compaction and hardware DMA were not exercised.


**Completed lesson:** [Lesson 13 — NUMA, Memory Policy, Memory Hotplug, CMA and Device DMA Constraints](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints.md) covers NUMA topology and task/VMA policies, cpuset precedence, v7.4-rc4 allocation placement, memory add/online/offline/remove, ZONE_MOVABLE and pinning, CMA/MIGRATE_CMA, reserved-memory integration, DMA masks/segments, IOMMU versus physical contiguity and driver/audio/PCIe examples. Its userspace NUMA probe, read-only topology observer and DMA constraint model passed the recorded checks on Linux 6.18.57 x86-64. No multi-node, real hotplug, CMA allocation or DMA hardware test is claimed.

**Completed lesson:** [Lesson 14 — DMA API and IOMMU: Coherent vs Streaming Mapping, Scatter-Gather, SWIOTLB, Cache Ownership and DMAengine](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md) covers CPU virtual/physical versus DMA/IOVA addresses, DMA masks, coherent and streaming mappings, cache ownership, DMA barriers, SG mapped/original counts, IOMMU, SWIOTLB, DMAengine client/cyclic transfers and termination lifetime. Its GCC 14.2.0 userspace model passed six runs; no real DMA/IOMMU/SWIOTLB hardware test is claimed.

**Completed lesson:** [Lesson 15 — DMAengine Provider Internals, virt-dma, Cyclic DMA, Descriptor Rings, Residue and Audio PCM Integration](lessons/00-foundations/lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md) covers provider capability registration, descriptor/cookie lifecycle, virt-dma lists and callbacks, hardware IRQ completion, queued/cyclic residue, ALSA PCM periods/pointers and safe termination/synchronization. Its GCC 14.2.0 userspace state-machine lab passed six tests and six consecutive runs; no real kernel provider, IRQ, ALSA or DMA hardware test is claimed.

**Completed lesson:** Lesson 17 — Interrupt Subsystem: IRQ Domains, irqchip, Threaded IRQs, MSI/MSI-X, Affinity and Safe Teardown.

**Completed lesson:** [Lesson 18 — Clocks, Resets, Regulators, Runtime PM, System Sleep and Device Power Sequencing](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md).

**Completed lesson:** [Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md).

---

**Completed lesson:** [Lesson 19 — PCI/PCIe Architecture, Enumeration, Configuration Space, BARs, AER, Reset and Recovery](lessons/00-foundations/lesson-19-pci-pcie-architecture-enumeration-config-bars-aer-recovery.md). Covers Root Complex/Root Port/switch/endpoint topology, BDF and config space, host bridge scanning/resource assignment, BARs, address translation, MSI/MSI-X, MPS/MRRS, DMA/IOMMU/P2PDMA, AER/DPC, reset and recovery. Its read-only sysfs observer and deterministic userspace model passed the recorded checks; no physical PCIe hardware test is claimed.

**Completed lesson:** [Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md).


## Lesson 20 completion — USB host stack and xHCI

Completed **Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown** using Linux v7.4-rc5 source links. Topics include USB enumeration and interface matching, Chapter 9 descriptors, control/bulk/interrupt/isochronous transfers, URB lifetime and anchors, xHCI command/transfer/event rings, cycle-bit ownership, HCD DMA mapping, USB Audio packet handling, runtime PM and disconnect recovery.

The lab includes a userspace URB/ring state model, a read-only USB observer and a compile-only USB interface-driver module. The recorded host/model/module validation and hardware limitations are in the lesson and lab validation log. Six learning paths and the dedicated driver lifecycle/capstone track remain unchanged.

**Completed in this update:** Lesson 21 — I2C/SMBus Controller, Adapter and Client Drivers, Repeated-Start Transfers, Fault Handling and Runtime PM. See the completion section below.


## Lesson 21 completion — I2C/SMBus adapter and client drivers

Completed [Lesson 21 — I2C/SMBus: Adapter and Client Drivers, Transfers, DMA, Recovery and Lifetime](lessons/00-foundations/lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md) against Linux v7.4-rc5 source. The lesson covers open-drain electrical behavior, 7-bit addressing, START/repeated START/STOP, arbitration and clock stretching, adapter/client enumeration, Device Tree, muxes, raw I2C versus SMBus, functionality and adapter quirks, transfer call paths, timeout/error policy, DMA-safe buffers, per-channel IOMMU mapping, bus recovery, runtime PM and teardown.

The companion C model validates two-message register reads, short positive message counts, NACK/arbitration/timeout errno, 10-bit capability and adapter message-count quirks. GCC 14.2.0 strict-warning build passed; seven checks, six additional runs and ASan/UBSan passed. It is a userspace model only; no physical I2C, DMA, IOMMU or power test is claimed.

**Next sequential lesson:** Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux I3C Controller/Target Drivers.


## Lesson 22 completion — SPI controller, peripheral and SPI-MEM engineering

Completed [Lesson 22 — SPI Controller and Peripheral Drivers, SPI-MEM, Transfers, DMA, Chip Select, Modes and Runtime PM](lessons/00-foundations/lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md) against Linux v7.4-rc5 source. Coverage includes CPOL/CPHA, CS timing, message atomicity, Device Tree target enumeration, controller/client APIs, synchronous/asynchronous lifetime, transfer_one/transfer_one_message completion, FIFO and PIO/DMA policy, per-channel DMA/IOMMU mapping, sub-byte word storage, SPI-MEM/SPI-NOR, runtime-PM accounting, failure recovery and controller deregistration.

The lab includes a C11 transfer/message planner, a compile-only SPI client module and a read-only sysfs observer. GCC 14.2.0 strict-warning build passed; ten assertions and six additional consecutive executions passed; ASan/UBSan passed. The example module compiled with Kbuild W=1, MODPOST and link against 6.12.107+deb13-amd64 headers, and modinfo/readelf inspection passed. The running host was 6.18.64, so the module was not loaded. No SPI sysfs bus was exposed, and no physical SPI, DMA/IOMMU, flash, audio, PM, DT schema or arm64 test is claimed.

Six learning paths and the dedicated driver lifecycle/capstone track remain intact. The next bus topic is I3C.


## Lesson 23 completion — I3C architecture and bus-management drivers

Completed [Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux Controller/Target Drivers](lessons/00-foundations/lesson-23-i3c-architecture-daa-ccc-ibi-hotjoin-hdr-controller-target-drivers.md) against Linux v7.4-rc5. The lesson traces controller registration and bus initialization, mixed I2C/I3C bus-mode selection, PID/BCR/DCR discovery, address-slot ownership, RSTDAA/SETDASA/ENTDAA, CCCs, IBI slot/callback lifetime, Hot-Join work, HDR capability intersection, DesignWare and MIPI HCI controller paths, hub virtual buses, DMA/IOMMU short-read handling, suspend ring ordering and target-mode API status.

The companion C11 state model covers address allocation, PID uniqueness/order, maintenance exclusion, CCC errors, IBI slot exhaustion/drain, Hot-Join, HDR capability intersection and shutdown. GCC 14.2.0 strict-warning build passed; 29 checks, six additional executions, ASan/UBSan and GCC -fanalyzer passed. The read-only observer passed shell syntax but the container exposed no I3C sysfs bus. No kernel module, full kernel build, dt-schema, physical I3C, DAA/IBI/HDR, hub, DMA/IOMMU or PM hardware validation is claimed.

The six learning paths and dedicated driver lifecycle/capstone track remain intact. I3C controller Target mode is explicitly separated from an I3C peripheral/client driver: the former is not present in the v7.4-rc5 mainline baseline.

**Next sequential lesson:** Lesson 25 — SoundWire architecture, manager/slave drivers, enumeration, stream configuration, bandwidth allocation, bank switching, interrupts and audio integration.


## Lesson 24 completion — ALSA PCM and ASoC audio pipeline

Completed [Lesson 24 — ALSA PCM and ASoC Audio Pipeline](lessons/00-foundations/lesson-24-alsa-pcm-asoc-dmaengine-dapm-xrun-tracing-teardown.md) against Linux v7.4-rc5 source. Coverage includes PCM state and userspace path, frames/periods/buffer geometry, DAI links, CPU/codec DAIs, machine/card registration, DMAengine cyclic descriptors, period callbacks, residue-based pointers, DAPM, DPCM/DSP routing, BCLK/TDM slot calculations, XRUNs, tracing, lock ordering, repeated hw_params and teardown.

The companion C11 model passed 15 checks, six additional executions, ASan/UBSan and GCC -fanalyzer. It validates arithmetic and selected ring/state accounting only. No ALSA kernel module, physical audio, codec, DSP, DMA, I2S/TDM, SoundWire/HDA, runtime PM, KUnit or full kernel build is claimed.

The six learning paths and dedicated driver lifecycle/capstone track remain in place.

**Next sequential lesson:** Lesson 25 — SoundWire architecture, manager/slave drivers, enumeration, stream configuration, bandwidth allocation, bank switching, interrupts and audio integration.

## Lesson 25 completion — SoundWire architecture and stream engineering

Completed [Lesson 25 — SoundWire Architecture, Enumeration, Streams, Bandwidth Allocation, Bank Switching and Audio Integration](lessons/00-foundations/lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md) against Linux v7.4-rc5. Coverage includes Manager/Master/Peripheral/Slave roles, 48-bit DEVID enumeration, device-number assignment, Master/Peripheral port runtimes, stream state transitions, generic bandwidth allocation, frame shape and lanes, inactive-bank programming, synchronized multi-link BankSwitch, ASoC/DSP/PDI/ALH integration, lock ordering, clock-stop/IRQ races and teardown.

The companion C11 model passed 14 checks, six additional consecutive executions, ASan/UBSan with leak detection and GCC -fanalyzer. It validates selected bandwidth/lane/rollback/bank-state invariants only. No kernel module, full kernel build, KUnit/kselftest, physical SoundWire, DSP, DMA, IOMMU, clock-stop or runtime-PM hardware test is claimed. See the [lab README](lessons/00-foundations/lesson-25-soundwire-lab/README.md) and [validation log](lessons/00-foundations/lesson-25-soundwire-lab/validation.log).

The six learning paths and dedicated driver lifecycle/capstone track remain intact. The next audio bus/controller topic is HDA.

**Next sequential lesson:** Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management.



## Lesson 26 completion — Intel HDA controller and codec internals

Completed [Lesson 26 — Intel HDA Architecture, Codec Verbs, CORB/RIRB, BDL, DMA and Power](lessons/00-foundations/lesson-26-hda-architecture-controller-codec-verbs-corb-rirb-bdl-dma.md) against Linux v7.4-rc5 source. Coverage includes controller/codec separation, CAD/NID, verb command/response, CORB/RIRB rings, solicited/unsolicited responses, stream descriptors/tags, SDnFMT, BDL DMA, LPIB/position, PCM/XRUN, runtime PM and safe teardown.

The companion C11 model passed eight ring/BDL checks with GCC 14.2.0 strict warnings and ASan/UBSan. This is a userspace model only; no kernel module, HDA hardware, codec, DMA, IRQ, ALSA PCM or power test is claimed. See the [lab README](lessons/00-foundations/lesson-26-hda-lab/README.md) and [validation log](lessons/00-foundations/lesson-26-hda-lab/validation.log).

**Next sequential lesson:** Lesson 27 — DSP firmware and IPC: remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload lifecycle.


## Lesson 27 completion — DSP firmware and IPC

Completed [Lesson 27 — DSP Firmware and IPC: remoteproc, RPMsg, Mailbox, Shared Memory, SCMI and Audio Offload](lessons/00-foundations/lesson-27-dsp-firmware-remoteproc-rpmsg-mailbox-shared-memory-scmi-audio-offload.md). It covers AMP architecture, remoteproc firmware/resource tables and carveouts, virtio/RPMsg endpoints, mailbox notifications, shared-memory cache/order contracts, IOMMU isolation, DSP audio control/data separation, SCMI, crash epochs, recovery and teardown. The C11 userspace model passed ten strict-warning checks and ASan/UBSan; this is not a hardware or kernel-framework test.

**Next sequential lesson:** Lesson 28 — Linux networking foundations: net_device, NAPI, SKB lifecycle, DMA rings, ethtool, PHY/phylink, RSS and XDP.


## Stage 14 — Networking and packet processing
1. net_device registration and ndo lifecycle
2. SKB layout, headroom, fragments and ownership
3. NAPI scheduling, poll budget and interrupt moderation
4. TX/RX descriptor rings, DMA API, barriers and BQL
5. MAC/PCS/PHY, MDIO and phylink
6. Multiqueue, RSS, IRQ affinity and scaling
7. GRO/GSO/TSO and checksum/VLAN offloads
8. Native/generic XDP, redirect and AF_XDP
9. Runtime PM, reset recovery and safe unregister
Lab: inspect a NIC with ip/ethtool/interrupt and NAPI tracing; run the Lesson 28 userspace ring ownership model. Physical NIC testing is a separate validation requirement.

**Completed lesson:** [Lesson 28 — Linux networking: net_device, NAPI, SKB lifecycle, DMA rings, PHY/phylink, RSS and XDP](lessons/00-foundations/lesson-28-linux-networking-net-device-napi-skb-dma-rings-phy-phylink-rss-xdp.md). The C11 userspace ownership model passed 18 checks in normal and ASan/UBSan runs. No kernel or physical NIC test is claimed.

## Next sequential lesson
**Lesson 29 — VFS and filesystem fundamentals: inode/dentry/path, file operations, page cache, writeback, mount namespaces and filesystem driver lifecycle.**

## Stage 15 — VFS and filesystem engineering

1. VFS object model: superblock, inode, dentry, mount, path and open file.
2. Pathname lookup, dcache, negative dentries, RCU-walk and ref-walk.
3. file_operations, inode_operations, dentry_operations and super_operations.
4. Buffered read/write, direct I/O and mmap fault paths.
5. Page cache, folios, dirty tracking, readahead and invalidation.
6. Writeback, fsync/fdatasync, directory durability and error propagation.
7. Mount namespaces, propagation, bind mounts and unmount lifetime.
8. Filesystem registration, probe/mount failure unwind and teardown.
9. Filesystem/block/NVMe boundary, hot removal and crash consistency.
Lab: Lesson 29 bounded userspace folio/page-cache model plus safe read-only mount/descriptor inspection. No real filesystem or durability validation is claimed.

**Completed lesson:** [Lesson 29 — VFS and Filesystem Engineering](lessons/00-foundations/lesson-29-vfs-filesystem-inode-dentry-page-cache-writeback-mount-namespaces.md). The C11 userspace model passed 18 strict-warning assertions and 18 ASan/UBSan assertions. It is not a VFS emulator or filesystem durability test.

## Next sequential lesson
**Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance.**


## Stage 16 — Block layer, blk-mq and storage drivers

1. bio/bio_vec/request ownership and completion.
2. blk-mq software contexts, hardware contexts, tags, dispatch and schedulers.
3. Queue limits, splitting/merging, segment boundaries and DMA alignment.
4. DMA SG mapping, IOMMU translation, NVMe PRP/SGL descriptor geometry.
5. Flush/FUA, write-cache semantics and filesystem durability.
6. Timeout, abort, freeze/quiesce, reset, AER and surprise removal.
7. NVMe admin/I/O SQ/CQ, phase tags, MSI-X and polling.
8. SCSI/UFS/virtio-blk/device-mapper contrasts.

**Completed:** [Lesson 30 — Block layer and blk-mq](lessons/00-foundations/lesson-30-block-layer-blk-mq-bio-request-nvme-dma-flush-fua.md). Seven strict-warning C11 assertions and seven ASan/UBSan assertions passed. Userspace model only.

**Next:** Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance.


## Stage 17 — NVMe advanced host, target and fabrics

1. NVMe command set versus transport; host, target and transport roles.
2. PCIe admin/I/O queues, SQ/CQ/CID, doorbells, MSI-X and polling.
3. PRP/SGL geometry, DMA/IOMMU ownership and queue-limit correctness.
4. NVMe/TCP, RDMA and FC transport setup, data movement and recovery.
5. Linux NVMe target subsystem, configfs, ports, hosts, namespaces and backend lifetime.
6. ANA states, multipath policy, namespace identity and path failover.
7. TLS, DH-HMAC-CHAP, host authorization, secret lifetime and reconnect policy.
8. Controller reset, queue generation, stale completions, callback/worker teardown and performance characterization.

**Completed:** [Lesson 31 — NVMe advanced host, target and fabrics](lessons/00-foundations/lesson-31-nvme-advanced-host-target-fabrics.md). The C11 userspace lifecycle model passed seven strict-warning checks and seven ASan/UBSan checks. It is not an NVMe/fabrics emulator or hardware test.

**Next:** Lesson 32 — DRM/KMS graphics architecture, GEM/TTM, PRIME/dma-buf, atomic modesetting, fences, IRQs and GPU recovery.


## Completed graphics lesson

**Lesson 32 — [DRM/KMS Graphics Architecture and GPU Driver Engineering](lessons/00-foundations/lesson-32-drm-kms-graphics-gpu-driver-engineering.md)** covers DRM/KMS objects, atomic state/check/commit, GEM versus TTM, dma-buf/fence synchronization, vblank/page-flip events, GPU/display lifetime, SoC clocks/interconnects/IOMMU and reset/unplug. The userspace lifecycle model passed 12 assertions in normal and ASan/UBSan runs; no kernel or physical graphics hardware test is claimed. See its [lab](lessons/00-foundations/lesson-32-drm-kms-lab/README.md).

**Next sequential lesson — Lesson 33:** Virtualization and device assignment: KVM, virtio/vhost, VFIO/IOMMU groups, SR-IOV, guest DMA, interrupt remapping, reset and migration boundaries.


## Stage 19 — Virtualization and device assignment

1. KVM userspace ABI, VM/vCPU lifecycle, exits and architecture-specific execution.
2. Virtio split/packed rings, descriptor ownership, notification suppression and barriers.
3. vhost kernel backend, eventfd, memory tables and IOTLB invalidation.
4. VFIO groups, device cdev, iommufd/IOAS, DMA mappings and interrupt remapping.
5. SR-IOV PF/VF lifecycle, resource partitioning, reset/error domains and firmware ownership.
6. Guest DMA, nested translation, migration boundaries and recovery.

**Completed:** [Lesson 33 — Linux Virtualization, Virtio, VFIO, IOMMU Isolation and SR-IOV](lessons/00-foundations/lesson-33-virtualization-kvm-virtio-vfio-iommu-sriov.md). The deterministic C11 userspace lifecycle model passed 10 assertions in normal and ASan/UBSan builds. It is not a KVM/VFIO/IOMMU emulator or hardware test.

**Next:** Lesson 34 — Rust for Linux: ownership, pinning, synchronization, device drivers, bindings and C interoperability.


## Stage 20 — Rust for Linux: language, abstractions and driver engineering

1. Bindings, C helpers, safe abstractions and leaf drivers.
2. Ownership, borrowing, lifetimes, RAII, Result/error conversion and allocation constraints.
3. Pin, Unpin, PhantomPinned and in-place initialization for address-stable objects.
4. FFI, callback registration, C layout/ABI, unsafe contracts and subsystem abstraction design.
5. Kernel synchronization, IRQ/workqueue contexts, lock guards and destructor constraints.
6. Driver lifecycle, resource ownership, DMA/IOMMU, runtime PM, reset and asynchronous teardown.
7. Toolchain/configuration, rustavailable, sample modules, KUnit and validation.
8. Upstreaming strategy, API coverage, no-duplicate-driver rule and C/Rust coexistence.

**Completed:** [Lesson 34 — Rust for Linux](lessons/00-foundations/lesson-34-rust-for-linux-ownership-pinning-drivers-ffi.md). Source baseline v7.4-rc5. Labs are documented; no kernel build or Rust module execution is claimed.

**Next:** Lesson 35 — Linux security architecture: credentials, capabilities, namespaces, LSM, seccomp, BPF LSM and driver attack surfaces.


## Stage 21 — Linux security architecture (Lesson 35)

1. DAC, task credentials, immutable cred publication and RCU lifetime.
2. Capability sets, exec transitions and user-namespace-relative authority.
3. User, mount, PID, network, IPC, UTS, cgroup and time namespaces; isolation versus authorization.
4. LSM hook sites, security_* wrappers, policy composition, SELinux/AppArmor and BPF LSM.
5. Seccomp filter model, actions, syscall ABI/architecture checks and pointer-validation limits.
6. Driver attack surfaces: ioctl parsing, compat ABI, mmap, debugfs, firmware mailbox, DMA/IOMMU and reset/teardown.
7. Threat modeling, audit/debug, KUnit, kselftest, syzkaller and security regression validation.

**Completed:** Lesson 35 — Linux Security Architecture. Companion C11 userspace policy model passed strict-warning compilation and four expected policy decisions in normal and ASan/UBSan runs. No kernel security integration or hardware test is claimed.

**Next:** Lesson 36 — eBPF architecture, verifier, BTF, CO-RE, maps, tracing and security/observability boundaries.


**Completed lesson:** [Lesson 36 — eBPF Architecture: Verifier, BTF, CO-RE, Maps and Tracing](lessons/00-foundations/lesson-36-ebpf-verifier-btf-core-maps-tracing.md) covers the eBPF execution model, verifier state, maps/ring buffers, BTF/CO-RE, libbpf lifecycle, tracing attachment trade-offs, driver observability, security and failure-first design. The lab documents environment discovery and a safe tracepoint workflow; no BPF object was compiled or attached in this run.

**Next:** Lesson 37 — eBPF networking and XDP: skb/XDP paths, redirect/devmap/cpumap, AF_XDP, offload and packet-path validation.


## Stage 22 — eBPF networking and XDP (Lesson 37)

1. Generic/native/hardware XDP and packet path.
2. XDP actions and frame ownership.
3. devmap/cpumap/XSKMAP and redirect flush ordering.
4. AF_XDP UMEM, FILL/RX/TX/COMPLETION, SPSC rings.
5. Copy/zero-copy, multi-buffer, metadata, RSS/NUMA and queue steering.
6. Reset, DMA ownership, observability and driver teardown.

**Completed:** [Lesson 37 — eBPF Networking and XDP](lessons/00-foundations/lesson-37-ebpf-networking-xdp-af-xdp-redirect-offload.md). Seven strict-warning C11 ownership assertions passed normally and under ASan/UBSan. Not kernel/XDP/DMA/NIC validation.

**Completed:** [Lesson 38 — sched_ext and programmable Linux scheduling](lessons/00-foundations/lesson-38-sched-ext-programmable-linux-scheduling.md). Covers BPF struct_ops callbacks, DSQs, cgroup semantics, topology, CPU hotplug, task lifetime, fallback and scheduler observability. Lab commands are documented; no build/load/benchmark was executed.

**Next:** Lesson 39 — Linux tracing and performance engineering.


## Stage 23 — sched_ext and programmable Linux scheduling (Lesson 38)

1. sched_ext architecture and BPF struct_ops callback lifecycle.
2. select_cpu, enqueue, dispatch and DSQ ownership.
3. Global/local/custom queues, slices, fairness and cgroup semantics.
4. CPU hotplug, affinity, migration-disabled tasks and scheduler unload.
5. Fallback, abort diagnostics and scheduler observability.
6. Performance validation for latency-sensitive audio/network and batch workloads.

**Completed:** [Lesson 38 — sched_ext](lessons/00-foundations/lesson-38-sched-ext-programmable-linux-scheduling.md). No kernel build, scheduler load, KUnit, kselftest or hardware benchmark is claimed.

**Next:** Lesson 39 — Linux tracing and performance engineering.


## Stage 24 — Linux tracing and performance engineering (Lesson 39)

1. Trace architecture, tracepoints, tracefs and per-CPU buffers.
2. ftrace function/function_graph tracing and instrumentation trade-offs.
3. perf stat, perf record, PMU sampling and perf sched timelines.
4. Runnable-to-running latency, CPU migration, clock domains and event loss.
5. Cross-layer audio/DMA/PCIe/firmware latency correlation.
6. Observer effect, reproducible experiments, p99/p99.9 and safe production observability.

**Completed:** [Lesson 39 — Linux Tracing and Performance Engineering](lessons/00-foundations/lesson-39-linux-tracing-performance-ftrace-perf-tracepoints.md). Commands and experiments are documented; no kernel build, tracefs/perf run, benchmark, KUnit/kselftest or hardware test is claimed.

**Next:** Lesson 40 — Kernel testing and reliability engineering.
\n\n## Stage 25 — Kernel testing and reliability engineering (Lesson 40)\n\n1. Test pyramid and invariant-driven validation: unit logic, KUnit, kselftest, fault injection, sanitizers, fuzzing and hardware.\n2. KUnit suites, fixtures, cleanup, assertions and deterministic internal tests.\n3. kselftest for syscall/ioctl/driver ABI, PASS/FAIL/SKIP and compat behavior.\n4. Fault injection for allocation, probe unwind, IRQ, DMA, firmware timeout and PM failure paths.\n5. KASAN, KCSAN, UBSAN, KFENCE, lockdep, DEBUG_OBJECTS and kmemleak: detection scope and blind spots.\n6. syzkaller/KCOV, corpus/reproducer minimization, git bisect, regression tests and upstream-quality evidence.\n7. Driver reliability matrix across reset, hot-unplug, runtime PM, firmware recovery, DMA and stress/soak.\n\n**Completed:** [Lesson 40 — Kernel Testing and Reliability Engineering](lessons/00-foundations/lesson-40-kernel-testing-reliability-kunit-kselftest-fault-injection-sanitizers-syzkaller.md). Documentation and commands published; no kernel build, KUnit/kselftest, sanitizer kernel, syzkaller or hardware run is claimed.\n\n**Next:** Lesson 41 — Advanced kernel memory debugging and VM reliability.

## Stage 26 — Advanced kernel memory debugging and VM reliability (Lesson 41)

1. memblock boot reservations and handoff to the buddy allocator.
2. Buddy orders, zones, NUMA placement, migratetypes, PCP lists and fragmentation.
3. SLUB object lifecycle; kmalloc, kmem_cache, alloc_pages, vmalloc and kvmalloc guarantees.
4. GFP execution-context contracts, reclaim recursion and allocation failure handling.
5. Reclaim, compaction, MGLRU, memcg, PSI, swap and OOM evidence.
6. page_owner, kmem tracepoints, slabinfo, vmallocinfo and memory-debug configurations.
7. DMA/IOMMU ownership, pinned pages, reset generations and safe teardown.

**Completed:** [Lesson 41 — Advanced Kernel Memory Debugging and VM Reliability](lessons/00-foundations/lesson-41-advanced-kernel-memory-debugging-vm-reliability.md). Contains a 60-minute agenda, source archaeology, five non-obvious failure scenarios, safe observation labs and beginner-to-staff exercises. No kernel or hardware validation is claimed.

**Next:** Lesson 42 — Advanced Memory Management: page tables, TLB shootdowns, huge pages, NUMA, migration, HMM and device memory.

## Stage 27 — Advanced memory management: page tables, TLBs, NUMA, HMM and device memory (Lesson 42)

1. Virtual-address translation, VMA policy, multi-level page tables, demand faults and COW.
2. Huge-page trade-offs: TLB reach, fragmentation, compaction, split/collapse and tail latency.
3. TLB coherence, shootdowns, MMU gather, page-table lifetime and SMP correctness.
4. NUMA placement, memory policies, automatic balancing, page migration and pinning constraints.
5. HMM, device-private memory, MMU notifiers, SVA/PASID, ATS/PRI and DMA API boundaries.
6. Device memory design, invalidation, accelerator teardown and cross-domain ownership.

**Completed:** [Lesson 42 — Advanced Memory Management](lessons/00-foundations/lesson-42-advanced-memory-management-page-tables-tlb-numa-hmm-device-memory.md). Includes five failure-first scenarios and a bounded userspace fault-observation lab. No kernel build, execution, HMM/SVA, NUMA migration or hardware validation is claimed.

**Next:** Lesson 43 — Linux memory reclaim, compaction and MGLRU deep dive: workingset/refault, writeback, memcg protection, PSI and latency-sensitive workload behavior.


## Stage 28 — Memory reclaim, compaction and MGLRU (Lesson 43)

1. Reclaim versus compaction, writeback, swap and OOM; allocation slow path and GFP constraints.
2. MGLRU generations, aging, refault feedback and comparison with classic active/inactive LRU.
3. Memcg-local reclaim, memory.high/max, PSI and host-versus-container pressure.
4. Read-only VM observation: vmstat, meminfo, buddyinfo, pagetypeinfo, PSI and reclaim/compaction tracepoints.
5. DMA pins, long-lived audio/DSP pools, accelerator memory and memory-pressure-safe teardown.
6. Validation design using KUnit, kselftest, fault injection, tracing, stress and tail-latency measurement.

**Completed:** [Lesson 43 — Linux Memory Reclaim, Compaction and MGLRU](lessons/00-foundations/lesson-43-linux-memory-reclaim-compaction-mglru-memcg-psi.md). Read-only observer lab added. Shell syntax and one-second execution passed in this environment; memory PSI was unavailable in the container and no reclaim stress or kernel/hardware test was performed.

**Next:** Lesson 44 — Memory cgroups, container memory isolation, OOM behavior and memory accounting internals.


## Stage 29 — Memory cgroups, container isolation and OOM (Lesson 44)

1. cgroup v2 hierarchy and memory charge attribution; task membership versus page/object ownership.
2. memory.min/low/high/max, effective protection, ancestor constraints and overcommit.
3. memory.current/peak/stat/events/events.local/pressure and swap accounting; avoid overlapping counter sums.
4. memcg reclaim, allocation context/GFP constraints, direct reclaim and memcg-local OOM versus global OOM.
5. Kernel memory, page cache, socket/slab accounting caveats and task migration.
6. Containerized audio/DSP/PCIe accelerator quotas, bounded pools, firmware handles, DMA/IOMMU isolation and teardown.
7. Validation in disposable cgroup-v2 environments with KUnit, kselftest, fault injection, PSI, OOM and hardware lifecycle matrices.

**Completed:** [Lesson 44 — Memory Cgroups, Container Isolation, OOM and Memory Accounting](lessons/00-foundations/lesson-44-memory-cgroups-container-isolation-oom-accounting.md). Labs are documented; no cgroup limits or OOM experiments were run. Interview bank: Questions 1–566.

**Next:** Lesson 45 — Kernel memory accounting, slab/page-cache ownership and cgroup lifecycle edge cases.


## Stage 30 — Kernel memory accounting, SLUB, page cache and cgroup lifecycle (Lesson 45)

1. Task membership versus memcg charge ownership, allocator ownership, references and device transaction ownership.
2. Page-cache folio lifecycle across lookup/insertion, shared mappings, dirty/writeback, reclaim and final release.
3. SLUB per-CPU/partial slab state, live objects versus slab pages, memcg accounting and RCU-delayed free.
4. Socket/kernel allocations and accounting boundaries; why counters overlap and are not a PID ownership ledger.
5. Driver/firmware resource graph: context, request, page pin, DMA/IOMMU mapping, descriptor, firmware handle and charge lifetime.
6. Shared bounded pool versus per-context pool trade-offs; reset, close, hot-unplug and OOM races.
7. Read-only page-cache/slab/cgroup observation labs and KUnit/kselftest/fault-injection/hardware validation design.

**Completed:** [Lesson 45 — Kernel Memory Accounting, SLUB, Page Cache and Cgroup Lifecycle](lessons/00-foundations/lesson-45-kernel-memory-accounting-slab-page-cache-and-cgroup-lifecycle.md). Labs are documented but were not executed. No kernel build, cgroup stress, KUnit/kselftest, DMA or hardware validation is claimed. Interview bank: Questions 1–576.

**Next:** Lesson 46 — Page cache, writeback, direct I/O, folio lifecycle and filesystem memory interactions.


## Stage 31 — Page cache, writeback, direct I/O and filesystem memory (Lesson 46)

1. Buffered read/write paths through VFS, address_space, XArray and folio cache.
2. Dirty folios, writeback workers, dirty throttling, readahead and asynchronous error reporting.
3. fsync/fdatasync, filesystem ordering, flush/FUA and durability versus write() completion.
4. Direct I/O alignment, page pinning/mapping, cache coherency with mmap/buffered I/O and filesystem-specific fallbacks.
5. iomap, bio, blk-mq, NVMe queue submission/completion and reset/error propagation.
6. Audio capture, DSP logs and firmware dump pipelines with bounded queues, backpressure and explicit durability policy.
7. KUnit/kselftest, block/filesystem fault injection, tracing and concurrent buffered/direct/mmap validation.

**Completed:** [Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md). Includes five failure-first scenarios, source-pinned call paths, buffered/direct trade-offs and three bounded labs. No fio, trace-cmd, kernel build, filesystem fault injection, KUnit/kselftest, NVMe reset or power-loss test ran. Interview bank: Questions 1–586.

**Next:** Lesson 47 — Block Layer and NVMe: blk-mq, queue/tag lifecycle, DMA, IRQs, timeout and recovery.


## Lesson 47 — Block Layer and NVMe: blk-mq, DMA, Completion and Recovery

[Lesson 47](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md) covers bio/request boundaries, blk-mq contexts/tags, NVMe SQ/CQ, DMA address domains, MSI-X/polling, timeout/abort/reset, stale completions, PCIe surprise removal and power/interconnect backpressure. Includes safe observational labs and disposable-file fio instructions. No kernel build, fio, trace-cmd, KUnit, blktests, kselftest, NVMe reset or hardware test is claimed. Interview bank: Questions 1–596.

**Next:** Lesson 48 — NVMe multipath, namespaces, reservations, ANA and fault-tolerant storage.

## Stage 13 — NVMe multipath and fault-tolerant storage

**Completed lesson:** [Lesson 48 — NVMe Multipath, Namespaces, ANA, Reservations and Fault-Tolerant Storage](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md) covers subsystem/controller/namespace/path identity, namespace heads, ANA states, path selection/requeue, SRCU and timer/work lifetime, persistent reservations, ambiguous write completion and failover. Labs are read-only or require a disposable dual-path target; no hardware failover test is claimed. Interview bank: Questions 1–606.

**Next:** Lesson 49 — NVMe-oF transports and target architecture (TCP/RDMA/FC, connect/queue lifecycle, authentication, target namespaces, configfs and security).


## Stage 14 — NVMe over Fabrics: transports, target and security (Lesson 49)

1. NVMe-oF host/target roles, subsystem NQN, controller, port, namespace and queue lifecycle.
2. TCP capsule/PDU and socket path; RDMA work requests, CQ and registered-memory lifetime; Fibre Channel exchange/LLDD lifecycle.
3. Fabrics Connect, discovery, admin/I/O queue creation, namespace exposure and disconnect/reconnect.
4. Linux nvmet configfs subsystem/namespace/port/host ACL configuration and backend request path.
5. DH-HMAC-CHAP authentication, controller-wide key lifetime, NQN authorization and transport confidentiality boundaries.
6. Timeout during CONNECTING, request/socket/parser lifetime, R2T bounds, RDMA CQ/device removal, target configfs removal and backend DMA ownership.
7. Read-only inventory, disposable loopback and two-VM TCP labs; tracing, KASAN/KCSAN/lockdep, fuzzing and performance comparison.

**Completed:** [Lesson 49 — NVMe over Fabrics: TCP, RDMA, Fibre Channel and Target Architecture](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md). Source baseline v7.4-rc6. Labs are documented only; no nvmet target, nvme-cli connection, TCP/RDMA/FC, auth, kernel build, KUnit/blktests or hardware test ran. Interview bank: Questions 1–616.

**Next:** Lesson 50 — NVMe-oF security, authentication, TLS/network isolation, discovery and multi-tenant resource governance.


## Stage 15 — NVMe-oF security, authentication and tenant isolation (Lesson 50)

1. Separate transport admission, DH-HMAC-CHAP peer authentication, host NQN/subsystem authorization, namespace permission and resource quotas.
2. Explain why CHAP does not encrypt subsequent I/O; validate confidentiality on every hop and exact transport support.
3. Inspect nvmet configfs subsystem/namespace/port/host ACL paths and controller/queue lifetime.
4. Audit controller-wide secret readers/writers, cross-queue synchronization, key rotation and secret erasure.
5. Compare shared target with ACL/quotas, separate instances and hybrid per-tenant controller/queue budgets.
6. Threat-model discovery, reconnect, namespace unlink, proxy termination, RDMA registered-page lifetime and resource exhaustion.
7. Validate negative authorization, concurrent rotation, transport loss and fairness with KASAN/KCSAN/lockdep, fuzzing and disposable VM tests.

**Completed:** [Lesson 50](lessons/00-foundations/lesson-50-nvme-of-security-authentication-tls-isolation-multitenancy.md). Source baseline v7.4-rc6. Labs documented only; no target/auth/TLS, build, KUnit, blktests, RDMA/FC or hardware validation. Interview bank: Questions 1–626.

**Next:** Lesson 51 — NVMe-oF operational resilience and performance: discovery, reconnect/backoff, queue topology, multipath, observability and SLOs.

 
## Stage 14 — NVMe-oF operations and networked storage reliability

**Completed:** [Lesson 51 — NVMe-oF Operational Resilience, Recovery and Performance Engineering](lessons/00-foundations/lesson-51-nvme-of-operational-resilience-performance-observability.md). Covers discovery/controller/queue/namespace lifecycle, bounded retry and backoff, timeout budgets, ANA/multipath, queue/NUMA locality, tail-latency methodology, observability and failure recovery.

**Next:** Lesson 52 — Linux Networking Data Path for NVMe-oF: NAPI, GRO/GSO, RSS/RPS/XPS, qdisc, TCP congestion, socket memory and zero-copy trade-offs.


## Stage 16 — Linux networking data path for NVMe-oF (Lesson 52)

1. Trace NIC RX DMA, descriptor ownership, IRQ/MSI-X, NAPI scheduling and poll-budget completion.
2. Explain RSS, IRQ affinity, RPS, RFS and XPS, including CPU/NUMA locality and queue topology.
3. Walk GRO, TCP stream reassembly and NVMe/TCP PDU parsing; never assume skb boundaries equal protocol messages.
4. Explain GSO/TSO/checksum offload and how packet observers interpret skb metadata.
5. Inspect page_pool recycling, streaming DMA synchronization, queue reset and buffer lifetime.
6. Compare copy, scatter-gather and zero-copy approaches; account for mapping, pinning, completion and cache costs.
7. Diagnose socket-memory pressure, retransmits, softirq saturation, p99 latency and shared NIC/NVMe/DMIC/DSP interconnect load.
8. Use read-only ethtool/procfs/nstat/ss labs and a disposable traffic/fault-injection plan.

**Completed:** [Lesson 52 — Linux Networking Data Path for NVMe-oF](lessons/00-foundations/lesson-52-linux-networking-data-path-napi-gro-rss-tcp-nvmeof.md). Source baseline v7.4-rc6. Labs documented; no traffic benchmark, kernel build, NIC reset, DMA teardown, KUnit, kselftest or physical device test ran. Interview bank: Questions 1–646.

**Next:** Lesson 53 — TCP internals and congestion control for NVMe-oF: socket lifecycle, ACK/retransmission, RTO, pacing, qdisc, BBR/CUBIC and end-to-end latency budgets.



## Stage 17 — TCP internals and congestion control for NVMe-oF (Lesson 53)

1. Trace TCP send queue, ACK/SACK processing, loss signals, retransmission timers and congestion-control callbacks.
2. Separate receiver rwnd, sender cwnd, pacing rate and qdisc/device queueing.
3. Compare Linux CUBIC and BBR implementations at the pinned source baseline; include mixed-flow fairness, RTT asymmetry, AQM and policer caveats.
4. Explain fq pacing interaction and the resource trade-off of internal pacing timers.
5. Separate TCP byte acknowledgment/retransmission from NVMe command completion, backend commit and durability.
6. Build a timeout/retry budget across application, block, NVMe, transport and TCP layers; prevent retry amplification and ambiguous-write replay.
7. Correlate TCP retransmission/RTT, socket pressure, qdisc backlog, host scheduling, target service time and p99/p99.9.
8. Include read-only socket/counter labs and disposable veth/netns/iperf3/netem validation plan.

**Completed:** [Lesson 53 — TCP Internals and Congestion Control](lessons/00-foundations/lesson-53-linux-tcp-internals-congestion-control-pacing-nvmeof.md). Source baseline v7.4-rc6. Labs documented; no kernel build, iperf3/netem run, NVMe-oF test, KUnit, kselftest or physical hardware test ran. Interview bank: Questions 1–656.

**Next:** Lesson 54 — qdisc, traffic control, AQM, ECN, BQL and network backpressure for NVMe-oF/audio latency.


## Stage 18 — qdisc, traffic control, AQM and network backpressure (Lesson 54)

1. Separate qdisc scheduling, AQM, shaping, policing and ECN; compare FIFO, fq, fq_codel, CoDel and RED.
2. Explain HTB/TBF rate/burst accounting and why a shaper can itself create queue delay.
3. Trace qdisc enqueue/dequeue into netdevice ndo_start_xmit and the driver TX descriptor/DMA path.
4. Explain BQL submitted/completed byte feedback and queue stop/wake correctness.
5. Audit reset, runtime PM and hot-unplug ordering so old completions cannot update reinitialized queue state.
6. Compare qdisc policy under NVMe/TCP bulk traffic and latency-sensitive audio/DSP; state that qdisc cannot guarantee DRAM/interconnect or firmware deadlines.
7. Include read-only qdisc/NIC/BQL inventory and disposable veth/network-namespace experiments; validate p50/p99/p99.9, fairness, drops/marks, CPU and power.

**Completed:** [Lesson 54 — Linux qdisc, Traffic Control, AQM, ECN, BQL and Backpressure](lessons/00-foundations/lesson-54-linux-qdisc-traffic-control-aqm-ecn-bql-backpressure.md). Source baseline v7.4-rc6. Labs documented only; no benchmark, kernel build, KUnit, kselftest, NIC reset or physical hardware test claimed. Interview bank questions 657–666 added.

**Next:** Lesson 55 — network device TX/RX driver lifecycle and queue correctness: skb ownership, ndo_start_xmit, DMA descriptor rings, BQL, NAPI, XDP, reset and generation-safe teardown.


## Stage 19 — Network device driver TX/RX lifecycle and queue correctness (Lesson 55)

1. Trace qdisc/net core dispatch into `ndo_start_xmit()`; define skb ownership for NETDEV_TX_OK versus NETDEV_TX_BUSY.
2. Map linear and fragmented skb data for DMA, record exact mapping metadata, check failures and publish descriptors with device-specific ordering.
3. Reclaim TX descriptors exactly once; integrate BQL sent/completed bytes and understand GSO accounting.
4. Prove queue stop/recheck/wake synchronization and distinguish ring-full backpressure from device failure.
5. Trace RX buffer/page-pool lifecycle, DMA sync, NAPI poll budgets, GRO and XDP references.
6. Design reset/remove/runtime-PM ordering that blocks submissions, stops bus mastering, synchronizes IRQ/NAPI/work, retires descriptors, unmaps DMA and only then releases memory.
7. Diagnose stale completions, partial SG mapping unwind, queue wake races, RX refill starvation and page lifetime under XDP/GRO.
8. Validate with KUnit state models, kselftest, KASAN/KCSAN/lockdep, DMA API debugging, tracepoints and controlled test hardware; userspace models do not prove bus-master quiescence.

**Completed:** [Lesson 55 — Linux Network Device TX/RX Driver Lifecycle and Queue Correctness](lessons/00-foundations/lesson-55-linux-network-device-tx-rx-driver-lifecycle-queue-correctness.md). Source baseline v7.4-rc6. Labs documented only; no build, NIC traffic test, DMA, reset, KUnit, kselftest or physical hardware test claimed. Interview questions 667–676 added.

**Next:** Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing.


## Stage 20 — XDP, AF_XDP, page_pool and zero-copy packet processing (Lesson 56)
1. Separate XDP generic/native/offload and trace driver RX/NAPI into BPF actions.
2. Explain PASS/DROP/TX/REDIRECT, redirect flush and buffers retained beyond poll.
3. Model AF_XDP FILL/RX/TX/COMPLETION SPSC rings, UMEM addressing, need-wakeup and ownership.
4. Compare copy, driver zero-copy and proposed page_pool memory-provider design; verify actual selected mode.
5. Audit DMA map/sync/unmap, IOMMU, alignment, headroom, multi-buffer and retained netmem.
6. Design bind/unbind, MTU/program change, reset, runtime PM and hot-unplug ordering.
7. Validate with BPF selftests, KASAN/KCSAN/lockdep, DMA API debugging, IOMMU faults and controlled hardware measurements.

Completed: Lesson 56. Questions 677–686 added. Labs documented only; no build, XDP/AF_XDP execution, selftest, benchmark, DMA/IOMMU or hardware validation claimed.
Next: Lesson 57 — BPF verifier, maps, CO-RE/BTF and production XDP observability/security.


## Stage 21 — BPF verifier, maps, BTF, CO-RE and production XDP (Lesson 57)
1. Explain verifier abstract states: register types, scalar bounds/tnum, pointer provenance, stack initialization, references, locks and control-flow pruning.
2. Trace BPF_PROG_LOAD through syscall, verifier, fixups and JIT; distinguish load success from attach and runtime policy correctness.
3. Compare HASH/ARRAY/PERCPU/LRU/LPM/DEVMAP/CPUMAP/RINGBUF/PROG_ARRAY semantics, concurrency, capacity and lifetime.
4. Explain BTF, .BTF.ext and CO-RE relocation; distinguish layout portability from semantic/helper/attach compatibility.
5. Build/inspect a libbpf object, verifier log and skeleton; deploy with staged attach, rollback and versioned maps.
6. Cover verifier rejection diagnosis, map exhaustion, ring-buffer backpressure, link/pin lifetime, hardware-offload limitations and privilege boundaries.
7. Connect XDP telemetry to NIC IRQ/NAPI, DMA/IOMMU, scheduler, DRAM/interconnect and audio/DSP latency.
8. Validate with BPF selftests, KASAN/KCSAN/lockdep, fuzzing, !CONFIG_NET build coverage and controlled hardware tests.

**Completed:** [Lesson 57 — BPF Verifier, Maps, BTF and CO-RE](lessons/00-foundations/lesson-57-bpf-verifier-maps-core-btf-production-xdp.md). Source baseline v7.4-rc6. Labs documented only; no build, verifier load, BPF selftest, XDP attach, benchmark or hardware test claimed. Questions 687–696 added.

**Next:** Lesson 58 — BPF tracing and observability: tracepoints, kprobes/fentry, BTF attach, ringbuf/perfbuf, bpftrace and production overhead.


## Stage 22 — BPF tracing and production kernel observability (Lesson 58)
1. Compare tracepoints, ftrace, fentry/fexit, kprobes/kretprobes and raw tracepoints by semantic stability, typed context, availability and overhead.
2. Trace libbpf attachment/link lifetime; distinguish BTF-assisted function attachment from CO-RE field relocation.
3. Compare ringbuf, perf-event transport, per-CPU counters and histograms; specify loss, ordering, capacity and snapshot semantics.
4. Inspect tracefs event formats and available functions on the target build.
5. Correlate scheduler wake/run, IRQ/softirq/NAPI, block completion and ALSA XRUN events using monotonic clocks and stable IDs where available.
6. Diagnose missing events, ring pressure, kretprobe instance limits, BTF/function mismatch, attach/detach races and observer effect.
7. Include staged deployment, rollback, map/link/FD/pin lifetime, permissions and bounded incident capture.
8. Validate with tracing/BPF selftests, KASAN/KCSAN/lockdep, attach/detach stress, consumer stalls and no-probe versus probe A/B.

**Completed:** [Lesson 58 — BPF Tracing and Production Kernel Observability](lessons/00-foundations/lesson-58-bpf-tracing-production-kernel-observability.md). Source baseline v7.4-rc6. Labs documented only; no trace capture, BPF load/attach, benchmark, selftest, KUnit or hardware validation claimed. Interview Questions 697–706 added.

**Next:** Lesson 59 — BPF CO-RE production tooling and kernel telemetry pipeline.



## Stage 23 — BPF CO-RE production tooling and kernel telemetry pipeline (Lesson 59)

1. Build a reproducible libbpf application from BPF ELF and generated skeleton; separate open/configure/load/attach/destroy phases.
2. Define versioned, fixed-width event records with explicit size, timestamp clock domain and stable correlation identifiers; reject malformed/unknown mandatory versions.
3. Compare shared ringbuf, sharded ringbuf, perf-event arrays and per-CPU aggregates for ordering, contention, memory, loss and fidelity.
4. Account independently for attempted, submitted, decoded, userspace-queued, exported and persisted records; ringbuf reservation failure is non-blocking.
5. Stage attach, health gate, canary, rollback and persistent-map schema migration; distinguish FD/link/pin/object references.
6. Design bounded callback/export queues, privilege separation, bpffs ownership and data minimization.
7. Correlate IRQ/NAPI, scheduler, block/NVMe and ALSA/DSP without treating timestamp proximity as proof of causality.
8. Validate partial-load cleanup, consumer stalls, ring exhaustion, daemon crash/restart, schema mismatch, decoder fuzzing and observer effect.

**Completed:** [Lesson 59 — BPF CO-RE Production Tooling and Kernel Telemetry Pipeline](lessons/00-foundations/lesson-59-bpf-core-production-tooling-kernel-telemetry-pipeline.md). Source baseline v7.4-rc6. Labs documented only; no build, BPF load/attach, selftest, decoder fuzz, benchmark or hardware validation claimed. Interview Questions 707–716 added.

**Next:** Lesson 60 — Production eBPF telemetry operations: privilege separation, bpffs ownership, map persistence/migration, service supervision, multi-kernel compatibility matrix, resource quotas, auditability and fleet rollout.



## Stage 24 — Production eBPF telemetry operations and fleet deployment (Lesson 60)

1. Separate privileged loader from unprivileged collector; derive minimum authority from actual target kernel BPF/LSM/lockdown policy.
2. Reconcile bpffs pins, FDs, maps and links after crash; never trust PID files or object names as ownership proof.
3. Define manifest identity for map type, sizes, flags, BTF, semantics and schema version; choose in-place, dual-map or reconstructible-state reset.
4. Build compatibility tuple across kernel build/config, architecture, BTF, helper/kfunc/attach availability, capabilities, libbpf, bpftool and clang.
5. Budget maps for possible CPUs, ringbuf pages, verifier complexity, event rate, collector queues and disk spool.
6. Implement canary state machine, health gates, old-generation retention, rollback and audit trail.
7. Validate vendor-LTS/BTF/lockdown matrices, daemon crash, partial load/attach, schema mismatch and concurrent cleanup.
8. Prove telemetry teardown does not substitute for NIC DMA/IRQ/NAPI, PCIe recovery or audio/DSP runtime-PM quiescence.

**Completed:** [Lesson 60 — Production eBPF Telemetry Operations and Fleet Deployment](lessons/00-foundations/lesson-60-production-ebpf-telemetry-operations-fleet-deployment.md). Source baseline v7.4-rc6. Labs documented only; no deployment, BPF load/attach, build, selftest, fuzz, benchmark or hardware validation claimed. Interview Questions 717–726 added.

**Completed:** [Lesson 61 — BPF Security, LSM, Capabilities, Delegation and Multi-Tenant Isolation](lessons/00-foundations/lesson-61-bpf-security-lsm-capabilities-delegation-multi-tenant-isolation.md). Questions 727–736 added. Labs documented only; no policy test or hardware validation claimed.

**Next:** Lesson 62 — Linux LSM architecture in depth: SELinux, AppArmor, Landlock, IPE, integrity, audit, stacking and policy lifecycle.


## Stage 25 — BPF security, LSM and delegated authority
1. Separate credentials/capabilities, BPF command checks, LSM admission, verifier safety, attach-target checks and runtime policy.
2. Compare CAP_BPF/CAP_PERFMON/legacy CAP_SYS_ADMIN behavior against the exact target kernel and program/attach type.
3. Study BPF LSM hook contracts, interaction with SELinux/AppArmor/Landlock/IPE, policy defaults and audit semantics.
4. Treat tokens/delegation as bounded kernel-supported authority, not generic sandboxing; probe availability and exact attributes.
5. Design tenant ownership for maps, links, pins, policy generations and event data; budget memory and event bandwidth.
6. Stress policy update/RCU lifetime, daemon restart, LSM stack changes and cross-tenant access.
7. Validate BPF LSM selftests, negative authorization matrices, KASAN/KCSAN/lockdep and audit evidence.

**Completed:** [Lesson 61 — BPF Security, LSM, Capabilities, Delegation and Multi-Tenant Isolation](lessons/00-foundations/lesson-61-bpf-security-lsm-capabilities-delegation-multi-tenant-isolation.md). Source baseline v7.4-rc6. Labs documented only; no BPF load/attach, policy test, KUnit, kselftest, fuzz, benchmark or hardware validation claimed. Interview Questions 727–736 added.

**Next:** Lesson 62 — Linux LSM architecture in depth: SELinux, AppArmor, Landlock, IPE, integrity, audit, stacking and policy lifecycle.


## Stage 26 — LSM architecture and policy composition

1. Trace LSM initialization, CONFIG_LSM, boot-time lsm=, hook registration and dispatch.
2. Walk VFS access checks through inode/file/mmap hooks; distinguish open-time authorization from operations on existing file descriptors.
3. Compare SELinux labels/types, AppArmor profiles/path mediation, Landlock task-scoped monotonic restrictions and IPE integrity properties.
4. Understand LSM stacking: hook-specific contracts, denial aggregation, side effects, audit and ordering.
5. Inspect policy deployment/reload, audit, namespace/mount/idmap context and object lifetime.
6. Integrate MAC/integrity policy with firmware_class, kernel modules, ALSA device nodes, PCIe control interfaces and DSP services without confusing policy with DMA quiescence.
7. Validate Landlock/SELinux/AppArmor/IPE tests, policy update races, RCU/security-blob lifetime and KASAN/KCSAN/lockdep.

**Completed:** [Lesson 62 — Linux LSM Architecture: SELinux, AppArmor, Landlock, IPE, Stacking and Policy Lifecycle](lessons/00-foundations/lesson-62-linux-lsm-architecture-selinux-apparmor-landlock-ipe.md). Source baseline v7.4-rc6. Questions 737–746 added. Labs documented only; no kernel build, policy enforcement, LSM selftests, KUnit, sanitizer, QEMU or hardware validation claimed.

**Next:** Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity, module/firmware signatures, keyrings and measured/verified boot.


## Stage 27 — Linux integrity architecture (Lesson 63)

1. Separate IMA measurement, IMA appraisal, EVM metadata protection, fs-verity per-file Merkle verification, dm-verity block verification, module/firmware signature verification and TPM measured boot.
2. Trace IMA policy hooks and measurement/appraisal; understand PCR extension, event log and remote verifier responsibilities.
3. Explain EVM HMAC/signature coverage and why metadata integrity complements content appraisal.
4. Compare fs-verity and dm-verity trust anchors, read paths, update granularity and recovery.
5. Trace fs-verity enablement commit point and LSM integrity notification; reproduce failure/retry reasoning from upstream ordering fix.
6. Design module/DSP firmware trust with keyrings, signed manifest, chip/ABI validation, anti-rollback, IOMMU mapping and IPC handshake.
7. Validate TPM late-init, missing/revoked keys, xattr failure, Merkle corruption, root-hash lifetime, firmware mismatch and recovery.
8. Measure boot impact, IMA digest cost, TPM command rate, page-in verification and dm-verity read amplification.

**Completed:** [Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity and Firmware Trust](lessons/00-foundations/lesson-63-linux-integrity-ima-evm-fsverity-dmverity-firmware-trust.md). Source baseline v7.4-rc6. Interview Questions 747–756 added. Labs documented only; no build, IMA/EVM, verity, TPM, module/firmware, KUnit, kselftest or hardware validation claimed.

**Next:** Lesson 64 — Secure Boot, UEFI trust, shim/MOK, kernel keyrings, module signing, kexec verification, measured boot, TPM attestation and end-to-end SoC secure boot.

## Stage 28 — Secure Boot, keyrings and hardware root of trust (Lesson 64)

1. Explain UEFI PK/KEK/db/dbx roles, revocation and update authority; do not conflate firmware variables with Linux keyrings.
2. Trace shim/MOK certificate propagation and verify which kernel keyrings each verifier consults.
3. Walk module signature verification; compare kexec_file_load() with legacy kexec paths under architecture/config/lockdown constraints.
4. Explain TPM PCR extension, event-log replay, quote nonce freshness and remote attestation.
5. Compare verified boot, measured boot, anti-rollback and recovery-chain trust.
6. Design signed SoC/DSP manifests binding digest, target stepping, ABI, segment bounds and version; verify exact bytes consumed.
7. Configure IOMMU/DMA permissions before remote execution; sequence clocks/reset, boot status and mailbox/RPMsg handshake.
8. Validate key rotation/revocation, late TPM, A/B power failure, firmware crash/reset and stale DMA/IRQ teardown.

**Completed:** [Lesson 64 — Secure Boot, UEFI Trust, Kernel Keyrings, TPM Attestation and SoC Secure Boot](lessons/00-foundations/lesson-64-secure-boot-uefi-tpm-keyrings-soc-secure-boot.md). Source baseline v7.4-rc6. Interview Questions 757–766 added. Labs documented only; no key enrollment, firmware-variable change, TPM quote, module load, QEMU/OVMF, kexec, firmware, KUnit, kselftest or hardware validation claimed.

**Next:** Lesson 65 — Kernel keyrings and cryptographic API internals: asymmetric keys, trusted keys, PKCS#7, X.509 parsing, crypto API, akcipher, hash, RNG, key rotation and verification call paths.


## Stage 29 — Kernel keyrings and cryptographic verification internals (Lesson 65)

1. Separate Crypto API transforms, key retention service, asymmetric key type, X.509/PKCS#7 parsers and consumer trust policy.
2. Trace digest calculation, signer identification, public-key verification, internal chain checks and external trust-anchor matching.
3. Compare shash/ahash, sig/akcipher, synchronous/asynchronous requests, software fallback and hardware implementations.
4. Understand key permissions, keyring links/restrictions, references, revocation and lifetime beyond userspace process lifetime.
5. Review module, kexec, IMA and firmware verification call paths; distinguish mathematical signature success from consumer authorization.
6. Evaluate opaque hardware-held keys and why provisioning/management may need a separate narrowly scoped UAPI while operations use generic transforms where possible.
7. Validate malformed ASN.1, unsupported algorithms, untrusted/revoked signers, provider absence, key rotation, async cancellation and accelerator reset.
8. For DSP firmware, bind immutable payload bytes to signed manifest, target stepping, ABI, segment bounds and rollback floor before IOMMU/DMA enable and IPC handshake.

**Completed:** [Lesson 65 — Linux Kernel Keyrings and Cryptographic API Internals](lessons/00-foundations/lesson-65-kernel-keyrings-crypto-api-asymmetric-pkcs7-x509.md). Source baseline v7.4-rc6. Questions 767–776 added. Labs documented only; no kernel build, crypto selftest, keyctl, module verification, hardware accelerator, firmware, KUnit, kselftest or physical hardware validation claimed.

**Next:** Lesson 66 — Linux Crypto API implementation and hardware accelerator driver engineering: shash/ahash, skcipher/aead, akcipher/sig/KPP, crypto_engine, async request lifecycle, DMA, queueing, fallback, runtime PM and accelerator reset/recovery.


## Stage 30 — Crypto API implementation and accelerator drivers

1. Crypto API algorithm, transform and request model
2. shash/ahash, skcipher, AEAD, akcipher, sig, KPP and RNG contracts
3. Algorithm registration, priorities, templates and provider selection
4. crypto_engine queue/pump/finalization lifecycle
5. DMA scatter-gather mapping, descriptor ownership and ordering
6. Async completion, backlog, queue-full and exactly-once callback
7. Runtime PM, clocks and interconnect votes across in-flight requests
8. Timeout, reset, PCIe recovery and remove-path quiescence
9. Software fallback versus hardware acceleration and measurable break-even
10. Crypto selftests, KUnit, fault injection, tracing and upstream review

**Completed lesson:** [Lesson 66 — Linux Crypto API Implementation and Hardware Accelerator Driver Engineering](lessons/00-foundations/lesson-66-linux-crypto-api-hardware-accelerator-driver-engineering.md). Labs are documented; execution and physical hardware validation are explicitly unverified. Next: Lesson 67 — algorithm implementation, provider selection, priorities, fallback and test infrastructure.

## Stage 30 — Crypto API provider selection and validation

**Completed:** Lesson 67 — Algorithm Implementation, Provider Selection and Fallback. Covers algorithm/driver identity, allocation and manager lookup, priority/eligibility, templates, fallback semantics, execution context, testmgr and provider validation. Questions 787–796 added. No build/test execution claimed.

**Next:** Lesson 68 — Crypto templates and composed constructions: instance/child-transform lifetime, parameter validation, AEAD composition, dependency/autoload behavior, registration unwind and security review.



## Stage 30 — Crypto templates and composed constructions

**Completed:** [Lesson 68 — Linux Crypto Templates and Composed Cryptographic Constructions](lessons/00-foundations/lesson-68-linux-crypto-templates-composed-constructions-aead-lifecycle.md). Covers template/instance/spawn/tfm/request ownership, child dependency acquisition, AEAD semantics, composed versus fused design, parameter validation, registration unwind, asynchronous completion, unregister and child lifetime, fault injection and test strategy. Questions 797–806 added. Labs documented only; no execution claimed.

**Next:** Lesson 69 — Crypto API test infrastructure, fuzzing, compliance, performance and provider regression engineering: testmgr vectors, negative testing, algorithm coverage, fuzzing, KUnit/kselftest, sanitizers, benchmarks, provider selection verification and regression matrices.

## Stage 30 — Crypto testing, fuzzing and provider regression engineering

**Completed:** [Lesson 69 — Crypto API Testing, Fuzzing, Compliance, Performance and Provider Regression Engineering](lessons/00-foundations/lesson-69-crypto-api-testing-fuzzing-compliance-performance-provider-regression.md). Covers testmgr gating, KAT/negative/differential testing, provider identity, fragmented/misaligned SG layouts, poison checks, randomized fuzzing, KUnit/kselftest/sanitizer strategy, async/DMA/timeout/reset faults, performance methodology and compliance boundaries. Questions 807–816 added. Labs documented only; no execution claimed.

**Next:** Lesson 70 — Crypto accelerator performance, side-channel analysis, hardware fault handling and production qualification: latency/throughput/energy, constant-time considerations, fault detection, key isolation, reset/recovery, production telemetry and qualification matrix.

## Stage 31 — Crypto accelerator production qualification

**Completed:** [Lesson 70 — Crypto Accelerator Performance, Side-Channel Analysis, Hardware Fault Handling and Production Qualification](lessons/00-foundations/lesson-70-crypto-accelerator-performance-side-channels-fault-handling-production-qualification.md). Covers end-to-end hardware/software break-even, constant-time versus system side channels, DMA/IRQ/timeout/reset/firmware fault models, generation-tagged exactly-once completion, teardown/quiescence ordering, KUnit/kselftest/sanitizer/fault-injection strategy and production qualification matrix. Questions 817–826 added. Labs documented only; no execution claimed.

**Next:** Lesson 71 — Hardware accelerator power, thermal and interconnect co-design: runtime PM, OPP/devfreq, interconnect bandwidth votes, autosuspend latency, QoS, thermal throttling, queue-aware power policy and recovery validation.


## Stage 32 — Hardware accelerator power, thermal and interconnect co-design (Lesson 71)

1. Separate runtime PM, genpd, OPP, devfreq, clocks, regulators, interconnect bandwidth and thermal cooling contracts.
2. Trace a coordinated performance transition; verify voltage/frequency ordering and provider-specific settle/lock behavior.
3. Model average/peak ICC demand from workload traffic, not only payload bitrate; account for descriptors, bursts and concurrent clients.
4. Keep PM, clock and bandwidth ownership across asynchronous DMA/firmware work until documented completion or proven quiescence.
5. Serialize devfreq target updates against runtime suspend; treat PM QoS, sysfs, thermal, OPP notifiers and governors as concurrent policy sources.
6. Compare fixed OPP, devfreq governor and workload-class QoS for latency, energy, fairness, thermal response and feedback stability.
7. Inspect SCMI clock discovery and shared provider sync_state proposals; keep RFC/review status distinct from released API.
8. Validate regulator/clock/ICC/SCMI errors, thermal cap during resume, firmware delayed DMA, queue pressure and suspend/resume with tracing, KUnit, kselftest and hardware tests.

**Completed:** [Lesson 71 — Hardware Accelerator Power, Thermal and Interconnect Co-design](lessons/00-foundations/lesson-71-hardware-accelerator-power-thermal-interconnect-co-design.md). Source baseline v7.4-rc6. Questions 827–836 added. Labs documented only; no kernel build, devfreq, thermal stress, SCMI measurement, KUnit, kselftest, sanitizer, benchmark or physical hardware validation claimed.

**Next:** Lesson 72 — Runtime PM and system sleep deep dive: PM core ordering, device links, wakeup sources, autosuspend, genpd, suspend-to-idle/deep, async suspend, noirq phases, firmware handoff and resume failure recovery.


## Completed lesson — Runtime PM and system sleep

**[Lesson 72 — Runtime PM and System Sleep: Device Links, Wakeup, GenPD and Recovery](lessons/00-foundations/lesson-72-runtime-pm-system-sleep-device-links-wakeup-genpd-recovery.md)** deepens Stage 8 with PM-core runtime meta-states and usage accounting, get/put semantics, autosuspend, system-sleep prepare/suspend/late/noirq/resume phases, device-link supplier ordering, wakeup-source races, genpd, firmware/DMA quiescence and recovery. Labs are documented; execution and hardware validation are explicitly unverified. Continue with PM QoS, freezer, suspend-to-idle/deep sleep, hibernation and firmware handoff.


## Stage 33 — PM QoS, wakeup policy, freezer and hibernation

**Lesson 73:** [PM QoS, Wakeup Latency, Freezer, Hibernation and Platform Sleep](lessons/00-foundations/lesson-73-pm-qos-wakeup-latency-freezer-hibernation-platform-sleep.md)

Competencies: distinguish latency constraints from wakeup policy; trace QoS aggregation; understand freezer semantics; compare s2idle/deep/hibernation; trace snapshot and restore; reason about firmware wake routing, image integrity, DMA quiescence and safe fallback. Includes beginner/intermediate/advanced/staff exercises and read-only/VM labs.

Six learning paths remain active: foundations/architecture; core kernel and concurrency; device/driver engineering; SoC buses/DMA/power; multimedia/firmware; advanced kernel operations/security/testing/upstream. Dedicated driver lifecycle/capstone continues across all paths.


## Stage 34 — Device power policy and wakeup debugging (Lesson 74)

1. Separate CPUIdle from system suspend and policy from hardware mechanism.
2. Trace PM QoS request creation, aggregation, consumer and balanced removal; identify the class before interpreting a value.
3. Compare cpuidle governor prediction with driver state entry and measured per-CPU residency.
4. Correlate wakeup-source counters, IRQs, GPIO/always-on routing and PM trace events; do not infer causality from counters alone.
5. Use tracefs and PM test stages on a disposable target; preserve existing tracing settings and use a known recovery route.
6. Distinguish policy rejection, failed entry, immediate wake and low residency.
7. Validate QoS teardown races, wake IRQ during power sequencing, CPU hotplug and async DSP/DMA ownership.
8. Measure energy, exit latency, residency and wake reliability before tuning policy.

**Completed:** [Lesson 74 — Device Power Policy and Wakeup Debugging](lessons/00-foundations/lesson-74-device-power-policy-wakeup-debugging-cpuidle-pm-trace.md). Questions 857–866 added. Labs documented only; no execution/hardware validation claimed.

**Next:** Lesson 75 — CPUIdle architecture, governors, PSCI/ACPI idle states, hierarchical idle, tick broadcast and core/package residency validation.
## Stage 35 — CPUIdle architecture and platform idle states (Lesson 75)

**Completed:** [Lesson 75 — CPUIdle Architecture, Governors and Platform Idle States](lessons/00-foundations/lesson-75-cpuidle-architecture-governors-platform-idle-states.md). Covers governor/core/driver contracts, target residency and exit latency, PSCI/ACPI/DT descriptions, timer broadcast, coupled/hierarchical idle, CPU hotplug, IRQ topology, residency measurement and firmware failure analysis. Questions 867–876 added. Labs documented only; no execution claimed.

**Next:** Lesson 76 — CPU hotplug, scheduler idle balance, tick/nohz, IRQ affinity and isolation, with workload placement and housekeeping trade-offs.



## Stage 36 — CPU hotplug, NOHZ, IRQ affinity and isolation (Lesson 76)

**Completed:** [Lesson 76 — CPU Hotplug, Scheduler Idle Balance, NOHZ, IRQ Affinity and Isolation](lessons/00-foundations/lesson-76-cpu-hotplug-nohz-irq-affinity-housekeeping-rcu-isolation.md). Competencies: CPUHP lifecycle/rollback; distinct CPU/task/IRQ masks; threaded IRQ affinity races; NOHZ_IDLE/NOHZ_FULL; housekeeping and RCU callback progress; per-CPU timer/work/resource migration; audio/PCIe/DSP placement. Questions 877–886 added. Labs documented only; no execution claimed.

**Next:** Lesson 77 — scheduler internals, EAS/NUMA topology, load balancing, sched domains and capacity-aware placement.


## Stage 37 — Scheduler internals, EEVDF, EAS, NUMA and capacity-aware placement (Lesson 77)

**Completed:** [Lesson 77 — Scheduler Internals, EEVDF, EAS, NUMA and Capacity-Aware Placement](lessons/00-foundations/lesson-77-scheduler-internals-eevdf-eas-numa-capacity-aware-placement.md).

Competencies: trace wakeup/enqueue/selection/migration; explain EEVDF eligibility and virtual deadlines; distinguish CPU capacity/utilization/frequency/thermal pressure; reason about EAS model constraints; coordinate CPU and memory locality; correlate IRQ, DMA, audio, DSP and PCIe completion placement; design reproducible latency/energy experiments.

Questions 887–896 added. Labs are read-only/instructional; no kernel build, perf recording, affinity change, NUMA migration, hardware validation or energy measurement claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 78 — Scheduler tracing and performance diagnosis: perf sched, ftrace scheduler events, PSI, runqueue latency, schedstat, perf counters, BPF observability and reproducible regression analysis.


## Stage 38 — Scheduler tracing and performance diagnosis (Lesson 78)

**Completed:** [Lesson 78 — Scheduler Tracing and Performance Diagnosis](lessons/00-foundations/lesson-78-scheduler-tracing-performance-diagnosis-perf-ftrace-psi-bpf.md).

Competencies: decompose device-to-userspace latency; interpret sched_wakeup/sched_switch; use tracefs and perf sched; distinguish PSI from per-task timelines; correlate per-CPU buffers with request IDs and clock domains; account for observer effect, lost events and BPF backpressure; diagnose audio/SoundWire, PCIe/NVMe and DSP/firmware completion pipelines.

Questions 897–906 added. Labs documented only; no execution claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 79 — PSI, perf counters and BPF-based latency aggregation: pressure attribution, CPU/memory/I/O stalls, histogram design, event loss and reproducible regression analysis.


## Stage 39 — PSI, perf counters and BPF latency aggregation (Lesson 79)

**Completed:** [Lesson 79 — PSI, perf Counters and BPF-Based Latency Aggregation](lessons/00-foundations/lesson-79-psi-perf-counters-bpf-latency-aggregation.md).

Competencies: distinguish PSI stall accounting from utilization and per-request timelines; interpret PMU event scope/multiplexing; design bounded shared/per-CPU BPF histograms; account for ring-buffer/map loss; correlate request generations across reset; validate p99 without selection bias; triangulate audio DMA/ALSA/DSP and PCIe/NVMe evidence.

Questions 907–916 added. Labs documented only; no execution claimed.

**Next:** Lesson 80 — eBPF verifier, BTF, CO-RE and safe kernel observability.


## Stage 40 — eBPF verifier, BTF, CO-RE and safe kernel observability (Lesson 80)

**Completed:** [Lesson 80 — eBPF Verifier, BTF, CO-RE and Safe Kernel Observability](lessons/00-foundations/lesson-80-ebpf-verifier-btf-core-safe-kernel-observability.md). Competencies: understand BPF load/verifier path; reason about register/stack/bounds/reference state; distinguish BTF, BTF.ext and CO-RE; select tracepoint/fentry/kprobe hooks; design bounded maps and event transport with explicit loss; handle module/device/firmware generations and teardown; assess BPF privilege and deployment constraints. Questions 917–926 added. Labs documented only; no BPF build/load/attach or hardware validation claimed.

**Next:** Lesson 81 — BPF maps, ring buffers, links, pinning and production lifecycle: map ABI, per-CPU versus shared contention, link ownership, bpffs, upgrades, rollback, memory accounting and service supervision.


## Stage 41 — BPF maps, event transport and production lifecycle (Lesson 81)

**Completed:** [Lesson 81 — BPF Maps, Ring Buffers, Links, Pinning and Production Lifecycle](lessons/00-foundations/lesson-81-bpf-maps-ringbuf-links-pinning-production-lifecycle.md).

Competencies: select map types by semantics and contention; compare shared/per-CPU aggregation; reason about ring-buffer/perf-buffer ordering and loss; track map/program/link FD and bpffs references; version map schemas; perform generation-based upgrades and rollback; reconcile stale pins after collector crash; handle module/device reset and CPU hotplug; separate privileged loading from read-only collection. Questions 927–936 added.

Labs documented only; no build, BPF map operation, attach/detach, pin/unpin, stress, KUnit, kselftest, sanitizer, benchmark or hardware execution claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 82 — BPF production deployment, CO-RE compatibility testing, capability boundaries and observability service reliability.

## Stage 42 — BPF production deployment and CO-RE compatibility (Lesson 82)

**Completed:** [Lesson 82 — BPF Production Deployment, CO-RE Compatibility and Service Reliability](lessons/00-foundations/lesson-82-bpf-production-deployment-core-compatibility-service-reliability.md). Competencies: distinguish BTF/CO-RE relocation from runtime feature compatibility; inspect kernel/BTF/attach/security constraints; design compatibility manifests; split privileged loader and collector; manage signed artifact provenance; stage and roll back generations; handle stale pins, schema drift, collector failure and event loss; define compatibility and performance validation across LTS/mainline targets. Questions 937–946 added. Labs are instructional only; no BPF build/load, verifier, attach, CI matrix or hardware run is claimed.

**Next:** Lesson 83 — BPF tracing and programmable scheduling at subsystem boundaries: sched_ext contracts, BPF trampolines, iterator semantics, verifier/JIT portability and production-safe scheduler experiments.


## Stage 39 — sched_ext, BPF scheduler contracts and JIT portability (Lesson 83)

**Completed:** [Lesson 83 — sched_ext, BPF Scheduler Contracts, JIT Portability and Production Safety](lessons/00-foundations/lesson-83-sched-ext-bpf-scheduler-contracts-jit-portability-production-safety.md).

Competencies: explain scheduler-class boundaries and struct_ops callback transitions; reason about direct dispatch and local/global/custom DSQs; evaluate BTF/JIT/architecture capability constraints; distinguish policy from core scheduler enforcement; design safe fallback and CPU-hotplug validation; separate runnable-task delay from IRQ/DMA/firmware latency. Includes global-versus-per-CPU queue trade-offs and audio/DSP/PCIe/NVMe integration.

Questions 947–956 added. Labs documented only; no build, BPF verifier load, sched_ext activation, hotplug, benchmark, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 84 — BPF trampolines, fentry/fexit, iterator programs and typed kernel instrumentation, including module lifetime, recursion, attach failure and tracing overhead.


## Stage 43 — BPF trampolines and typed kernel instrumentation (Lesson 84)

**Completed:** [Lesson 84 — BPF Trampolines, fentry/fexit, Iterators and Typed Kernel Instrumentation](lessons/00-foundations/lesson-84-bpf-trampolines-fentry-fexit-iterators-typed-instrumentation.md).

Competencies: distinguish tracepoint/fentry/fexit/kprobe semantics; validate BTF target prototypes and runtime attach capability; trace BPF link and trampoline lifecycle; explain executable image publication and deferred retirement; reason about RCU/percpu-reference protection, module unload, recursion, sleepability and iterator consistency; build a tracepoint-first/fentry-next fallback plan; correlate DMA/audio/PCIe/firmware stages without making telemetry critical to device progress.

Questions 957–966 added. Labs documented only; no BPF load/attach, iterator run, module churn, performance, KUnit, kselftest, sanitizer or hardware execution claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 85 — BPF iterators and kernel object introspection in depth: seq_file semantics, RCU, per-subsystem consistency, namespace filtering and safe export contracts.


## Stage 44 — BPF iterators and safe kernel object introspection (Lesson 85)

**Completed:** [Lesson 85 — BPF Iterators, seq_file, RCU and Safe Kernel Object Export](lessons/00-foundations/lesson-85-bpf-iterators-seq-file-rcu-namespaces-safe-export.md).

Competencies: seq_file partial-read/seek lifecycle; target-specific iterator lifetime; RCU/reference/snapshot consistency; namespace-safe export; hot-unplug and reset generation; live iterator versus snapshot versus trace stream. Questions 967–976 added. Labs documented only; no build, BPF load, iterator execution, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 86 — kernel tracing architecture: tracepoints, ftrace, perf, tracefs, filters, triggers, histograms and low-overhead driver latency analysis.


## Stage 8 — Observability, tracing and performance engineering

**Completed:** [Lesson 86 — Kernel Tracing: Tracepoints, ftrace, perf, tracefs and Driver Latency](lessons/00-foundations/lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md). Covers tracepoint contracts, dynamic ftrace/function graph, perf sampling, tracefs instances, event correlation, clock domains, per-CPU loss and observer overhead. Labs are documented only; no trace capture or performance result is claimed.

**Next:** Lesson 87 — practical tracing experiments, trace-cmd/perf/BPF comparison, tracepoint design and performance regression methodology.


## Stage 8 — Practical tracing experiments and regression methodology (Lesson 87)

**Completed:** [Lesson 87 — Practical Tracing Experiments and Performance Regression Methodology](lessons/00-foundations/lesson-87-practical-tracing-experiments-performance-regression-methodology.md).

Competencies: formulate falsifiable hypotheses; capture bounded tracefs/trace-cmd data; preserve event format, clock and loss metadata; parse scheduler wakeup-to-switch intervals with task lifetime safeguards; use perf for statistical CPU attribution; compare tracepoint/ftrace/BPF observer overhead; design repeated A/B experiments and tail-latency regression gates; correlate DMA/IRQ/ALSA/DSP/PCIe/NVMe events with request and reset generations. Questions 987–996 added. Labs documented only; no trace capture, perf, BPF, benchmark, KUnit, kselftest or hardware run claimed.

**Next:** Lesson 88 — PMU counter interpretation, multiplexing, frequency/thermal normalization and statistical benchmarking.

## Lesson 88 — PMU Performance Counters and Statistical Benchmarking

[Lesson 88](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md) covers generic and raw PMU events, perf_event_open(), counter scheduling and multiplexing, enabled/running time, cycles/instructions/IPC, x86 and Arm64 PMU source paths, CPU frequency/reference cycles, thermal/SoC DVFS interactions, shared uncore attribution, randomized A/B benchmarking and tail-quantile uncertainty. Driver examples correlate CPU measurements with DMA, IRQ, ALSA/DMIC, DSP, PCIe and NVMe stages. Labs are instructions only; no perf, PMU, benchmark, KUnit, kselftest or hardware validation was run.

**Next:** Lesson 89 — practical benchmark methodology: workload isolation, queueing, latency histograms, confidence intervals and reproducible performance regression triage.

 
## Performance engineering continuation (Lessons 87–89)
- [Lesson 87 — Practical tracing experiments and regression methodology](lessons/00-foundations/lesson-87-practical-tracing-experiments-performance-regression-methodology.md)
- [Lesson 88 — PMU counters, frequency, thermal effects and statistical benchmarking](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md)
- [Lesson 89 — Queueing, latency histograms, coordinated omission and regression detection](lessons/00-foundations/lesson-89-benchmark-engineering-queueing-latency-histograms-regression-detection.md)

Next sequential module: Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets. Keep the six established learning paths and the driver lifecycle/capstone; use queueing, deadline and measurement concepts across DMA, PCIe/NVMe, ALSA/ASoC, DSP and firmware IPC.


## Stage 8 — CPU scheduling, IRQ affinity and real-time driver latency (Lesson 90)

**Completed:** [Lesson 90 — CPU Scheduling, IRQ Affinity, Threaded Interrupts and Real-Time Latency Budgets](lessons/00-foundations/lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md).

Competencies: runnable/running distinction; wakeup-to-run path; hard IRQ, threaded IRQ, softirq and workqueue contexts; managed MSI-X affinity and CPU hotplug; PREEMPT_RT and priority inversion; end-to-end DMA/audio/PCIe/firmware deadline budgets. Questions 1017–1026 added. Labs documented only; no compile, tracing, perf, cyclictest, affinity mutation, CPU hotplug, RT kernel or hardware test claimed.

**Next:** Lesson 91 — PREEMPT_RT internals and lock/IRQ conversion audit: RT mutexes, PI, raw-spinlock boundaries, threaded IRQ lifecycle and migration validation.

## Stage 8 — PREEMPT_RT internals and driver migration (Lesson 91)

**Completed:** [Lesson 91 — PREEMPT_RT Internals: Lock Semantics, IRQ Threading and Driver Migration](lessons/00-foundations/lesson-91-preempt-rt-locking-irq-threading-driver-migration.md).

Competencies: explain RT lock semantics and priority inheritance; distinguish `spinlock_t` from `raw_spinlock_t`; audit threaded IRQ primary/thread function and teardown; identify sleep-in-atomic, lock-cycle and per-CPU assumptions; migrate DMA/audio/PCIe/firmware IPC paths without weakening ownership/lifetime guarantees. Questions 1027–1036 added. Labs documented only; no RT boot, build, trace, lockdep, KCSAN/KASAN, KUnit, kselftest or hardware validation claimed.

**Next:** Lesson 92 — lockdep, lock classes, lock ordering, ww_mutex and deadlock diagnosis in real driver call graphs.


## Stage 8 — Lockdep and driver deadlock diagnosis (Lesson 92)

**Completed:** [Lesson 92 — Lockdep, Lock Classes, Lock Ordering, ww_mutex and Driver Deadlock Diagnosis](lessons/00-foundations/lesson-92-lockdep-lock-classes-lock-ordering-ww-mutex-deadlock-diagnosis.md).

Competencies: interpret dependency cycles and IRQ usage reports; distinguish lock classes/instances/subclasses; audit ABBA and callback re-entry; use annotations only for proven nesting; understand ww_mutex acquisition/backoff for multi-object reservations; design lock ordering across DMA, PCIe, runtime PM, audio and firmware IPC; separate lock protection from device quiescence and object lifetime. Questions 1037–1046 added. Labs documented only; no lockdep reproduction, build, lockstat, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 93 — RCU, refcounting and object lifetime across driver teardown, hot-unplug and asynchronous completion.

 
## Stage 8 — RCU, reference counting and object lifetime (Lesson 93)

**Completed:** [Lesson 93 — RCU, Refcounting and Object Lifetime Engineering](lessons/00-foundations/lesson-93-rcu-refcounting-object-lifetime-driver-teardown.md).

Competencies: distinguish reachability, memory lifetime, logical validity and hardware ownership; use RCU/SRCU and refcount_t/kref appropriately; safely acquire durable references during RCU lookup; design remove/reset/module-unload paths across open fds, IRQs, work, DMA and firmware callbacks; validate with KASAN/KCSAN/refcount diagnostics, KUnit and kselftest. Questions 1047–1056 added. Labs documented only; no execution or hardware validation claimed.

**Next:** Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown as an end-to-end lifetime proof.

## Stage 8 — DMA ownership, coherency and IOMMU lifetime (Lesson 94)

**Completed:** [Lesson 94 — DMA Ownership, Cache Coherency, IOMMU Faults and Teardown](lessons/00-foundations/lesson-94-dma-ownership-cache-coherency-iommu-faults-and-teardown.md).

Competencies: distinguish CPU virtual/physical and device DMA/IOVA addresses; set DMA masks; choose coherent versus streaming mappings; pair direction, map/sync/unmap; use mapped SG counts correctly; order descriptor ownership with DMA barriers; separate cache maintenance from memory ordering and MMIO; triage IOMMU faults; prove DMA quiescence before reset/teardown/free; connect PCIe/NVMe, DMIC/ALSA, DSP/remoteproc and runtime PM. Questions 1057–1066 added. Labs are instructions only; no build, DMA API debug, IOMMU fault injection, KUnit, kselftest, sanitizer or hardware validation claimed.

**Next:** Lesson 95 — PCIe DMA queues, MSI-X completion, reset recovery and IOMMU isolation as a complete driver case study.


## Stage 9 — PCIe queueing, MSI-X, reset and IOMMU isolation (Lesson 95)

**Completed:** [Lesson 95 — PCIe DMA Queues, MSI-X Completion, Reset Recovery and IOMMU Isolation](lessons/00-foundations/lesson-95-pcie-dma-queues-msix-reset-recovery-iommu-isolation.md).

Competencies: follow PCI probe/resource/DMA/vector setup; distinguish BAR/MMIO and DMA/IOVA domains; design queue ownership and completion identity; handle partial MSI-X allocation and CPU affinity; correlate IOMMU faults with requester and generation; coordinate AER/FLR/device reset; prove DMA quiescence before retiring queue memory; validate through tracepoints, DMA API debugging, KUnit, kselftest and staged fault injection. Questions 1067–1076 added. Labs documented only; no build, QEMU, PCIe, IOMMU or hardware validation claimed.

**Next:** Lesson 96 — PCIe error containment, AER/DPC, surprise removal and recovery orchestration, unless upstream/repository inspection identifies a more urgent sequential gap.


## Stage 9 — PCIe error containment and recovery (Lesson 96)

**Completed:** [Lesson 96 — PCIe Error Containment, AER, DPC, Surprise Removal and Recovery Orchestration](lessons/00-foundations/lesson-96-pcie-aer-dpc-surprise-removal-recovery-orchestration.md).

Competencies: distinguish AER severity from DPC containment; follow PCI error-recovery callback phases/results; handle surprise removal and unsafe config/MMIO; coordinate reset scope across multifunction endpoints; account requests exactly once across IRQ/timeout/recovery; establish DMA/firmware quiescence; prevent recovery-worker deadlocks; validate with tracepoints, lockdep, KASAN/KCSAN, KUnit, kselftest and staged fault injection. Questions 1077–1086 added. Labs documented only; no AER/DPC, QEMU, FLR, hot-unplug or hardware validation claimed.

**Next:** Lesson 97 — PCIe Root Complex/platform integration, firmware-first error handling and host-controller recovery.


## Stage 9 — PCIe Root Complex and host-controller integration (Lesson 97)

**Completed:** [Lesson 97 — PCIe Root Complex, Host Controller Drivers, Firmware Discovery and Error Ownership](lessons/00-foundations/lesson-97-pcie-root-complex-host-controller-firmware-first-aer.md).

Competencies: distinguish Host Bridge/Root Port/RCiEP/Endpoint; compare ACPI firmware-configured and DT platform-driven discovery; review ECAM and `pci_ops`; decode outbound `ranges` and inbound `dma-ranges`; follow host probe through `pci_host_probe()`; reason about INTx/MSI domains; negotiate firmware-first/native AER/DPC ownership; and audit host bridge, bus, ECAM, resource-tree and SR-IOV lifetimes during removal/reprobe. Questions 1087–1096 added. Labs documented only; no build, DT schema, QEMU, PCIe, MSI, IOMMU or hardware validation claimed.

**Next:** Lesson 98 — USB host/device controller architecture, xHCI rings/TRBs, DMA, interrupts and reset/recovery.




## Stage 6 — USB controller internals and asynchronous transfer ownership (Lesson 98)

**Completed:** [Lesson 98 — USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery](lessons/00-foundations/lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md).

Competencies: distinguish USB core/HCD/xHCI and gadget/UDC responsibilities; explain command, transfer and event ring producer/consumer ownership; reason about TRB cycle bits and descriptor publication; trace URB submission, cancellation and completion; apply DMA mapping and ordering rules; inspect interrupter/event-ring flow; diagnose isochronous USB audio; and design reset, disconnect, runtime-PM and role-switch lifetime transitions. Questions 1097–1106 added. Labs documented only; no build, usbmon, xHCI, USB audio, role-switch or hardware validation claimed.

**Next:** Lesson 99 — USB gadget/UDC and DWC3 dual-role lifecycle, endpoint request queues, EP0, role-switch coordination, PHY/PM and teardown.


## Stage 6 — USB gadget, UDC and dual-role lifecycle (Lesson 99)

**Completed:** [Lesson 99 — USB Gadget Framework, UDC and DWC3 Dual-Role Lifecycle](lessons/00-foundations/lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md).

Competencies: distinguish host/HCD from peripheral/gadget/UDC; compose functions through configfs/composite; trace EP0 setup/data/status; manage endpoint request queue/giveback ownership; reason about DWC3 host/device/OTG integration; coordinate role-switch, PHY, clocks, resets and VBUS; prove DMA quiescence and callback/IRQ/work lifetime during disconnect, unbind, reset and PM. Questions 1107–1116 added. Labs documented only; no build, configfs bind, usbmon, role-switch, suspend/resume or hardware validation claimed.

**Next:** Lesson 100 — USB Type-C, USB Power Delivery, connector/role policy and UCSI/TCPM integration.

## Stage 6 — USB Type-C, PD, TCPM and UCSI policy integration (Lesson 100)

**Completed:** [Lesson 100 — USB Type-C, USB Power Delivery, UCSI, TCPM and Connector Policy](lessons/00-foundations/lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md).

Competencies: distinguish power and data roles; explain CC attach/orientation and Rp/Rd; model PD contract negotiation and failure; separate Type-C class, TCPM/TCPCI and UCSI ownership; trace notifications and command completion; coordinate role switch, orientation/mode mux and retimer; integrate regulator, VBUS/VCONN, PHY, DWC3 and firmware; reason about suspend/resume IRQs, lost PPM notifications and UCSI remove lifetime. Questions 1117–1126 added. Labs documented only; no PD analyzer, TCPC, VBUS, role swap, build, KUnit or hardware validation claimed.

**Next:** Lesson 101 — USB4/Thunderbolt router topology, tunnels, bandwidth allocation, retimers and NHI/ICM ownership.


## Stage 10 — USB4 fabric and platform NHI (Lesson 101)

**Completed:** [Lesson 101 — USB4/Thunderbolt Router Topology, Tunnels, NHI and Platform NHI](lessons/00-foundations/lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md).

Competencies: distinguish routers, ports, adapters, paths and tunnels; trace NHI events into domain/router discovery; compare PCI-attached and platform NHI; assess the proposed v4 platform-NHI series without treating it as merged; reason about PCI decoupling, module boundaries, DMA/IOMMU, link training, tunnel bandwidth, authorization, runtime PM and hot-unplug. Questions 1127–1136 added. Labs documented only; no build, USB4 link, tunnel, PCIe, DP, IOMMU, KUnit, kselftest or hardware validation claimed.

**Next:** Lesson 102 — connection-manager topology reconciliation, authorization and tunnel allocation/recovery.


## Stage 10 — USB4 Connection Manager and router lifecycle (Lesson 102)

**Completed:** [Lesson 102 — USB4 Connection Manager: Router Discovery, Authorization, Control Transactions, Tunnel Allocation and Recovery](lessons/00-foundations/lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md).

Competencies: distinguish physical/link, topology/control, policy/security and data-path planes; compare software CM and firmware/ICM ownership; trace domain/router discovery and configuration; separate command completion from notifications; model generation-safe transactions; validate identity versus authorization; trace tunnel path construction and PCIe adapter readiness; handle disconnect/reset/late completion; evaluate platform-NHI review and link timing proposals. Questions 1137–1146 added. Labs documented only; no build, tunnel, PCIe, IOMMU, KUnit, kselftest or hardware validation claimed.

**Next:** Lesson 103 — USB4 tunnel resource arbitration, bandwidth allocation, DP/PCIe/USB3 coexistence, fairness and backpressure.


## Stage 10 — USB4 bandwidth allocation and shared-fabric QoS (Lesson 103)

**Completed:** [Lesson 103 — USB4 Bandwidth Allocation, Tunnel Resource Arbitration and QoS](lessons/00-foundations/lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md).

Competencies: distinguish signaling rate, encoded/payload capacity, reservation and observed throughput; calculate per-hop/per-direction resource constraints; reason about DP, PCIe and USB3 demand; design all-or-nothing admission and reverse-order rollback; handle concurrent allocators, link-generation changes, ambiguous completion, hot-unplug and fairness; separate USB4 tunnel reservations from SoC NoC/interconnect votes. Questions 1147–1156 added. The C admission model is documented with deterministic expected output but was not executed; no kernel or hardware validation is claimed.

**Next:** Lesson 104 — USB4/Thunderbolt observability, tracepoints, performance characterization and fault-injection validation.


## Stage 12 — USB4/Thunderbolt fabric engineering and validation

**Completed Lesson 104:** [USB4/Thunderbolt Observability, Performance Characterization and Fault Injection](lessons/00-foundations/lesson-104-usb4-observability-performance-characterization-fault-injection.md). Learners build a cross-layer evidence chain across Type-C, NHI, router/CM, tunnel, PCIe/USB/ALSA, DMA/IOMMU and SoC power/interconnect telemetry. Labs discover tracefs events/functions, collect bounded traces and analyze latency distributions. No execution or hardware result is claimed.

**Next lesson:** Lesson 105 — USB4/Thunderbolt security, DMA isolation, authorization and threat modeling.



## Stage 10 — USB4/Thunderbolt security and DMA isolation (Lesson 105)

**Completed:** [Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling](lessons/00-foundations/lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md).

Competencies: distinguish physical attach, router identity, authorization, PCIe enumeration and IOMMU confinement; inspect Thunderbolt domain/device sysfs attributes; reason about requester identity, PCIe topology and IOMMU groups; audit DMA API ownership; design safe deauthorization/hot-remove and reset teardown; assess firmware trust, auto-authorization and SoC NHI integration. Questions 1167–1176 added. Labs documented only; no compile, execution, hardware or security validation claimed.

**Next:** Lesson 106 — USB4/Thunderbolt firmware trust, NVM update integrity, secure boot chain and recovery, subject to fresh upstream/repository inspection.



## Stage 13 — USB4 firmware lifecycle, integrity and recovery (Lesson 106)

**Completed:** [Lesson 106 — USB4/Thunderbolt Firmware Trust, NVM Update Integrity, Secure Boot and Recovery](lessons/00-foundations/lesson-106-usb4-firmware-trust-nvm-update-integrity-secure-boot-recovery.md).

Competencies: distinguish trusted metadata, payload integrity, image structure validation, device-side authentication, flash write, activation and health; trace fwupd/LVFS to kernel NVM paths; understand vendor-specific NVM callbacks, root/downstream authentication differences, runtime PM and topology locking; design interruption/recovery state machines and test power-failure assumptions. Questions 1177–1186 added. Labs are instructions only; no compile, execution, firmware or hardware result is claimed.

**Next:** Lesson 107 should progress to cross-subsystem firmware update reliability and system integration, then resume broader firmware/remoteproc/RPMsg/mailbox/SCMI curriculum as repository sequencing dictates.

## Completed lesson — Lesson 107: remoteproc, RPMsg, mailbox and SCMI

[Lesson 107 — Linux Firmware Architecture: remoteproc, RPMsg, Mailbox, SCMI and Secure Firmware Lifecycle](lessons/00-foundations/lesson-107-remoteproc-rpmsg-mailbox-scmi-firmware-ipc-lifecycle.md) connects remote processor lifecycle, ELF/resource-table handling, virtio/RPMsg channels, mailbox doorbells and SCMI management services. It includes DSP/ASoC control-versus-data-plane architecture, firmware restart epochs, DMA/IOMMU quiescence, crash recovery, failure-first scenarios, pinned v7.4-rc6 source walkthroughs and a C11 transaction-epoch lab. The lab is instructional only; no build/run, remote processor, mailbox, SCMI, DMA, audio or hardware validation is claimed. Interview bank additions: Questions 1187–1196.



## Advanced firmware/audio recovery module — Lesson 108

[Lesson 108 — DSP Firmware Crash Recovery, DMA Ownership and Audio Pipeline Restoration](lessons/00-foundations/lesson-108-dsp-firmware-crash-recovery-dma-ownership-audio-restoration.md) extends the firmware/IPC and audio paths. It covers DMA quiescence, remoteproc/RPMsg restart epochs, IRQ/work teardown, IOMMU/cache coherency and ALSA/ASoC restoration. Hardware-specific reset guarantees must be proven on the target SoC; see [PROGRESS.md](PROGRESS.md) for validation limits.



 
## DMA architecture module — Lesson 109

[Lesson 109 — Linux DMA API, DMAengine, Descriptor Rings, Coherency and IOMMU](lessons/00-foundations/lesson-109-linux-dma-api-dmaengine-descriptor-rings-coherency-iommu.md) connects CPU/device address spaces, coherent and streaming DMA, DMAengine clients, SG mapping, descriptor ownership/barriers, cyclic audio, IOMMU lifetime, reset and teardown. Labs are documented only; no compile/run or hardware validation is claimed. Interview questions 1207–1216 added.

**Next:** Lesson 110 — DMAengine provider internals, virtual channels, IRQ/tasklet completion and termination semantics.


## DMAengine provider internals — Lesson 110

[Lesson 110 — DMAengine Provider Internals: Virtual Channels, Completion, Termination and Recovery](lessons/00-foundations/lesson-110-dmaengine-provider-internals-virtual-channels-irq-completion-termination.md) deepens the DMA path from client APIs into provider operation tables, descriptor/cookie accounting, physical versus virtual channels, IRQ completion, callback context, runtime PM and terminate/synchronize semantics. Learners compare static channel assignment with work-conserving and priority scheduling, then connect the design to ASoC cyclic PCM, SPI, UART, PCIe reset and NoC bandwidth votes. Questions 1217–1226 added. The C11 scheduler model and expected output are documented only; no compile/run or hardware validation is claimed.

**Next:** Lesson 111 — DMAengine provider implementation lab: virt-dma helpers, descriptor queues, residue accounting, cyclic period callbacks and KUnit state testing, subject to fresh repository/upstream inspection.


## DMAengine provider implementation — Lesson 111

[Lesson 111 — DMAengine Provider Implementation: virt-dma, Descriptor Queues, Residue, Cyclic Callbacks and KUnit](lessons/00-foundations/lesson-111-dmaengine-virt-dma-provider-implementation.md) advances from client/provider contracts into provider implementation. Competencies: distinguish DMAengine cookie, provider descriptor and hardware identity; inspect virt-dma helpers and their lock/context contract; implement prep/submit/issue/completion/reclaim lifecycle; report truthful residue; preserve cyclic descriptors across period callbacks; serialize IRQ/terminate/reset; unwind DMA mappings and PM references; and plan KUnit, DMAengine test-client, fault-injection and trace validation. Questions 1227–1236 added. C11 state model and shell labs are documented only, not executed.

**Next:** Lesson 112 — DMAengine provider reliability lab: KUnit state machines, DMAengine test-client, fault injection, tracing and performance/recovery experiments.



## Lesson 112 — DMAengine reliability and validation

[Lesson 112](lessons/00-foundations/lesson-112-dmaengine-provider-reliability-testing-fault-injection-tracing.md) extends the DMA provider path into evidence-driven validation: KUnit invariants, DMATEST channel safety, kselftest orchestration, fault injection, trace timelines, latency distributions, fairness, cyclic audio and reset/remove races. Interview bank extends through Question 1246. Labs are instructional only; no compilation, DMATEST, KUnit, tracing, benchmark, sanitizer or hardware validation is claimed. Upstream status and classifications are recorded in UPSTREAM-TREND-WATCH.md. Six learning paths and driver lifecycle/capstone remain active.


## Lesson 113 — DMA performance characterization and bandwidth arbitration

[Lesson 113](lessons/00-foundations/lesson-113-dma-performance-characterization-multi-client-bandwidth-arbitration.md) advances from provider correctness/testing to measurable SoC behavior. Competencies: separate throughput, queue wait, service latency, IRQ/callback delay and cyclic jitter; quantify PCM payload/period budgets; understand DRAM/NoC/interconnect bottlenecks; compare fixed-priority, round-robin, weighted-credit and deadline-aware designs; reason about non-preemptible service quanta, starvation, runtime-PM and instrumentation overhead. Questions 1247–1256 added. Python labs are instructional; no execution, benchmark, trace capture or HIL test is claimed. Source baseline v7.4-rc6.

**Next:** Lesson 114 — Interconnect Framework, QoS Paths, Bandwidth Voting and Runtime-PM Coupling, subject to fresh repository/upstream inspection.


## Lesson 114 — Interconnect Framework, QoS and bandwidth voting

[Lesson 114](lessons/00-foundations/lesson-114-linux-interconnect-framework-qos-bandwidth-voting-runtime-pm.md) connects DMA performance measurements to shared SoC fabric policy. Competencies: named DT paths, `icc_get()/of_icc_get()`, `icc_set_bw()`, average/peak kB/s semantics, shared-node aggregation, provider callbacks, tags, enable/disable/put lifecycle, provider-specific QoS mapping, runtime-PM/clock sequencing, error rollback and observability. Includes audio/DSP/PCIe/storage examples, concurrency and failure-first analysis, Python vote model and pinned v7.4-rc6 source links. Questions 1257–1266 added. Lab is instructional; no execution, dtbs_check, KUnit, trace or hardware validation claimed.

**Next:** Lesson 115 — clocks, resets and regulators: dependency graphs, bulk APIs, error unwind and runtime/system PM sequencing, after fresh repository/upstream inspection.


## Lesson 115 — CCF provider internals and rate negotiation

[Lesson 115](lessons/00-foundations/lesson-115-common-clock-framework-provider-rate-negotiation-genpd-integration.md) extends beyond consumer-side sequencing already covered in Lesson 18. Competencies: provider clk_ops contracts; round_rate versus determine_rate; parent selection and propagation; shared PLL topology; bounded lock waits and partial-programming rollback; provider lifetime; CCF/genpd/runtime-PM ownership; KUnit rate-table testing and physical clock measurement. Questions 1267–1276 added. Python divider planner is instructional and unexecuted; no kernel/provider/KUnit/PLL/audio/PCIe validation claimed. Sources pinned to v7.4-rc6.

**Next:** Lesson 116 — reset-controller provider and genpd internals, shared-domain collapse voting and recovery, subject to fresh inspection.


## Lesson 116 — Reset-controller providers and genpd internals

[Lesson 116](lessons/00-foundations/lesson-116-reset-controller-provider-genpd-internals-shared-domain-recovery.md) advances from CCF provider internals into reset-controller provider registration, firmware ID translation, shared/exclusive reset semantics, SRCU-protected unregister lifetime, generic power-domain initialization, device attachment and subdomain dependencies. It connects DSP/SRAM/DMA reset recovery with runtime PM, interconnect, clocks and firmware IPC. Questions 1277–1286 added. C11 model and source inspection commands are instructional and unexecuted; no kernel build, KUnit, PM stress, reset waveform or physical SoC validation is claimed. Sources pinned to v7.4-rc6.

**Next:** choose a distinct provider/power-performance topic such as OPP/devfreq performance-state coordination or firmware-controlled power domains, after inspecting the current lesson ledger and upstream checkpoint.


## Advanced provider engineering additions (Lessons 115–117)

- **Lesson 115 — CCF provider internals:** shared clock topology, rate negotiation, callback context and genpd interaction.
- **Lesson 116 — Reset-controller providers and genpd internals:** reset ownership, provider lifetime, domain dependency graphs and DMA-safe recovery.
- **Lesson 117 — Regulator provider internals:** selector/range mapping, request aggregation, coupled rails, ramp/settling semantics, notifier and fault recovery.

These lessons intentionally extend consumer fundamentals into provider implementation. They do not imply that every board/PMIC has the same electrical constraints; validate against the exact PMIC datasheet and board schematic.


## SCMI performance protocol deep dive — Lesson 118

[Lesson 118 — SCMI Performance Protocol Internals: OPP Mapping, Fast Channels, DVFS and Firmware Arbitration](lessons/00-foundations/lesson-118-scmi-performance-protocol-internals-opps-fastchannels-dvfs.md) advances beyond Lesson 107's firmware-framework overview. It follows scmi_perf_proto_ops, firmware performance-domain discovery, opaque level/OPP mapping, CPUFreq shared-domain policy, asynchronous freq_set(), limits notifications and fast-channel contracts. It connects DSP/audio deadlines with thermal caps and interconnect bandwidth. Questions 1297–1306 added. The Python model and tracing labs are instructional only; no execution or SCMI hardware test is claimed.

**Next:** Lesson 119 — SCMI transport internals and reliability: shared-memory channel state, mailbox signaling, transfer IDs/sequences, timeout/recovery, concurrency, protocol discovery and fault injection, subject to fresh repository/upstream inspection.


## Lesson 119 — SCMI transport internals and reliability

[Lesson 119](lessons/00-foundations/lesson-119-scmi-transport-internals-shmem-mailbox-timeouts-recovery.md) deepens Lessons 107 and 118 at the transport boundary. Competencies: SCMI transfer/token lifecycle, channel ownership, shared-memory publication and coherency, mailbox signaling, response validation, timeout-versus-cancellation semantics, late-response ambiguity, IRQ/timeout double-finalization, firmware restart, bounded backpressure and teardown synchronization. Includes audio DSP/DMA recovery, C11 terminal-state model, pinned v7.4-rc6 source map, trace strategy and KUnit/fault-injection matrix. Questions 1307–1316 added. Model/source/trace labs are instructional; no execution, kernel build, firmware, KUnit, sanitizer, trace or hardware validation claimed.

**Next:** Lesson 120 — SCMI protocol discovery, notifications and multi-agent event semantics, subject to fresh inspection and non-duplication check.


## Lesson 120 — SCMI discovery, notifications and multi-agent event semantics

[Lesson 120](lessons/00-foundations/lesson-120-scmi-protocol-discovery-notifications-multi-agent-events.md) advances from transport reliability into runtime capability discovery and asynchronous state changes. Competencies: Base protocol discovery, version/attribute/command support separation, notification subscription and rollback, callback context, multi-agent requested/effective/limited state, event ordering/coalescing, stale events after firmware restart, and client teardown. Includes DSP/audio thermal-cap example, C11 reconciliation model, KUnit/sanitizer/fault-injection plan and v7.4-rc6 pinned source map. Questions 1317–1326 added. Labs are instructional and unexecuted; no build, KUnit, firmware, trace or hardware validation is claimed.

**Next:** Lesson 121 — SCMI sensor protocol and telemetry: sensor discovery, asynchronous readings/events, timestamps, buffering and policy integration, subject to fresh repository/upstream inspection.


## Lesson 121 — SCMI sensor telemetry, timestamping and event-driven monitoring

[Lesson 121](lessons/00-foundations/lesson-121-scmi-sensor-protocol-telemetry-timestamping-event-driven-monitoring.md) extends the SCMI sequence from protocol discovery/events into sensor data semantics. Competencies: sensor descriptors and IDs, units/scaling/range validation, synchronous versus asynchronous/buffered readings, firmware versus Linux timestamp domains, freshness, thermal policy integration, bounded telemetry/backpressure, callback/remove lifetime and firmware restart. Includes DSP/audio thermal integration, C11 freshness/hysteresis model, v7.4-rc6 source-navigation labs, KUnit/sanitizer/fault-injection and hardware validation matrix. Questions 1327–1336 added. Labs are instructional and unexecuted; no build, firmware, thermal, trace or physical sensor validation is claimed.

**Next:** Lesson 122 — Linux thermal framework internals: thermal zones, trip points, governors, cooling-device state, polling/notification integration and sensor-to-policy latency, subject to fresh repository/upstream inspection.


## Lesson 122 — Linux thermal framework internals

[Lesson 122](lessons/00-foundations/lesson-122-linux-thermal-framework-zones-trips-governors-cooling-devices.md) connects SCMI sensor telemetry (Lesson 121) to Linux policy and actuation. Competencies: thermal zones/trips/hysteresis, governors (step-wise and power allocator), thermal instances, cooling-device state mapping, CPUFreq/devfreq cooling, empty-trip safety, callback/work lifetime, provider errors, suspend/resume and thermal response observability. Includes DSP/audio/NoC failure analysis, C hysteresis model, source archaeology and KUnit/sanitizer/HIL validation plan. Questions 1337–1346 added. Labs instructional and unexecuted; no build or hardware validation claimed.

**Next:** Lesson 123 — CPUFreq cooling, thermal pressure and scheduler capacity: frequency caps, shared policies, frequency invariance, capacity signals and deadline-aware CPU/DSP interaction, subject to fresh inspection.


## Lesson 123 — CPUFreq cooling, thermal pressure and scheduler capacity

[Lesson 123](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md) connects thermal cooling policy (Lesson 122) to CPUFreq policy constraints and scheduler capacity. Competencies: shared CPUFreq policies, cooling-state mapping, policy versus requested/observed frequency, thermal pressure, frequency invariance, architecture-specific capacity accounting, CPU hotplug/lifetime and CPU/DSP/NoC deadline diagnosis. Includes C normalized-capacity model and v7.4-rc6 source archaeology commands. Questions 1347–1356 added. Labs are instructional and unexecuted; no kernel build, KUnit, hotplug stress, trace, benchmark or physical hardware validation claimed.

**Next:** Lesson 124 — CPUFreq driver internals and transition mechanisms: governor/driver boundary, fast-switch versus deferred target, policy constraints, transition notifications, shared-policy lifetime and failure recovery, subject to fresh repository/upstream inspection.



## Lesson 124 — CPUFreq driver internals and transition mechanisms

[Lesson 124](lessons/00-foundations/lesson-124-cpufreq-driver-internals-transitions-policy-lifecycle.md) covers the governor/core/driver boundary, per-policy lifecycle, target_index/fast_switch/adjust_perf/setpolicy contracts, OPP/clock/regulator sequencing, async firmware transitions, suspend/resume stale-cache recovery, hotplug, teardown and audio/DSP deadline correlation. Includes source archaeology of upstream commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7. Questions 1357–1366 added. Labs are instructional and unexecuted; no kernel build or hardware validation claimed.

**Next:** Lesson 125 — CPUFreq governors and scheduler-driven performance control: schedutil update paths, rate limits, utilization signals, frequency invariance and deadline-aware experiments, subject to fresh inspection.


## Stage 15 — CPU performance and scheduler-driven DVFS

- **Completed:** [Lesson 123 — CPUFreq Cooling, Thermal Pressure and Scheduler Capacity](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md).
- **Completed:** [Lesson 124 — CPUFreq Driver Internals](lessons/00-foundations/lesson-124-cpufreq-driver-internals-transitions-policy-lifecycle.md).
- **Completed:** [Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md): PELT, schedutil, update-util, rate limiting, frequency invariance, policy constraints and CPU/DSP/NoC deadline observability.
- Next: Lesson 126, selected after inspecting then-current progress and avoiding overlap.



## Scheduler internals deep dive — Lessons 125–126

- [Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md): PELT, schedutil, frequency invariance and DVFS feedback.
- [Lesson 126 — CPU Scheduling Internals: Runqueues, Wakeups, Migration and Load Balancing](lessons/00-foundations/lesson-126-cpu-scheduling-runqueues-wakeups-migration-load-balancing.md): runqueues, wakeup-to-switch path, EEVDF, affinity, scheduler domains, hotplug and tail-latency validation.

Lab status is tracked separately in PROGRESS.md; Lesson 126's userspace affinity lab is documented but unexecuted.


 
## Lesson 127 — Scheduler domains, NUMA and Energy-Aware Scheduling

[Lesson 127](lessons/00-foundations/lesson-127-scheduler-domains-numa-energy-aware-scheduling.md) advances from runqueues/wakeup/migration into scheduler topology, root domains, NUMA locality and the Energy Model. Competencies: sched_domain/group/root_domain semantics; EM performance-domain registration and lifetime; EAS eligibility; fair wakeup placement and energy estimation; schedutil/frequency-invariance assumptions; cpuset partition interaction; thermal/firmware model mismatch; CPU/DSP/DMA/NoC deadline analysis. Includes v7.4-rc6 source map, topology/NUMA inspection labs, failure-first concurrency cases, model calibration and KUnit/kselftest/trace/HIL strategy. Questions 1387–1396 added. Labs instructional and unexecuted; no kernel or hardware validation claimed.

**Next:** Lesson 128 — NUMA balancing, memory locality and task/page migration: automatic NUMA balancing, hinting faults, task placement, page migration, memory-tiering interactions, cpuset/mempolicy constraints and latency-sensitive DMA/audio workloads, subject to fresh repository/upstream inspection.


## Lesson 128 — NUMA balancing, memory locality and task/page migration

[Lesson 128](lessons/00-foundations/lesson-128-numa-balancing-memory-locality-task-page-migration.md) covers automatic NUMA hinting faults, task versus folio migration, memory policies, DMA-pinned/hugetlb/DAX mappings, secondary MMUs, TLB correctness, memory tiering and PCIe/VFIO/RDMA/io_uring/audio/DSP integration. Includes read-only topology inspection and a bounded C page-touch experiment, failure-first migration cases and a review of the proposed non-migratable-memory sampling series. Questions 1397–1406 added. Labs are instructional and unexecuted; no kernel or hardware validation claimed.

**Next:** Lesson 129 — selected after fresh repository and upstream inspection.


## Lesson 129 — Memory tiering, DAMON and proactive reclamation

[Lesson 129](lessons/00-foundations/lesson-129-memory-tiering-damon-proactive-reclaim.md) covers DAMON monitoring versus DAMOS policy/action, sampling and aggregation, access patterns, quotas, watermarks, filters, tried/applied statistics, DAMON_RECLAIM, MGLRU interaction, memory-tier promotion/demotion, hotplug, DMA pins, secondary MMUs, NVMe and audio/DSP integration. Includes read-only topology/counter labs and a bounded userspace page-touch experiment. Questions 1407–1416 added. Labs are instructional and unexecuted; no kernel or hardware validation claimed.

**Next:** Lesson 130 — selected after fresh repository and upstream inspection.


## Stage 16 — Memory resource control and pressure observability

- **Completed:** [Lesson 130 — Memory Cgroups, PSI, Reclaim and OOM Management](lessons/00-foundations/lesson-130-memory-cgroups-psi-reclaim-oom-management.md). Covers hierarchical cgroup v2 memory controls, charge/reclaim paths, PSI, cgroup OOM, asynchronous lifetime and device/DSP integration. Includes bounded page-touch source at labs/memcg_touch.c. Labs are instructional and unexecuted.
- Next: Lesson 131 — selected after fresh repository and upstream inspection; likely continue resource-control observability or move to a distinct VM subsystem without duplicating memcg/PSI.


## Stage 17 — User-memory registration and device translation lifetime

**Completed:** [Lesson 131 — GUP, FOLL_PIN, Long-Term Page Pins and DMA Lifetime](lessons/00-foundations/lesson-131-gup-foll-pin-longterm-dma-mm-notifiers.md). Deepens the brief GUP/MMU-notifier references in Lesson 42 into the full page-pin ownership contract: FOLL_GET versus FOLL_PIN/FOLL_LONGTERM, pin/unpin pairing, partial results, dirty unpin, folio pin accounting, GUP-fast PTE batching, interval-notifier invalidation, DMA/IOMMU mapping, ATS/PASID, RDMA and device teardown. Adds a bounded mlock/VmLck observer at labs/pin_observe.c. The C observer compiled and ran with GCC 14.2.0 on Linux 6.18.64 x86-64; it does not exercise FOLL_PIN or DMA. No kernel build, GUP selftest, notifier stress, KUnit, RDMA, IOMMU or hardware test is claimed. Questions 1427–1436 added.

**Next:** Lesson 132 — selected after fresh repository/upstream inspection. Candidate areas include MMU notifier/SVA and IOMMUFD lifecycle internals or device-side translation invalidation, provided the lesson does not repeat Lesson 131.
