> **Current status — 2026-12-07 11:15 IST:**** Lessons 01–43 are present in the lesson ledger/repository. Lesson 43 covers reclaim, compaction, MGLRU, memcg, PSI and DMA-pool behavior under memory pressure. Interview bank currently contains 556 numbered questions. Six learning paths and the driver lifecycle/capstone track remain active. See [PROGRESS.md](PROGRESS.md) and [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md).

# Linux Kernel Programming Masterclass

A practical, source-driven path from foundations to advanced Linux kernel and hardware-driver engineering.

## Current progress
Lessons 01–42 are recorded in the progress ledger; each lesson's content and lab-validation status is tracked separately in [PROGRESS.md](PROGRESS.md). The syscall and ELF labs ran on x86-64; the BusyBox initramfs/chroot self-test passed; Lesson 03's external module and Lesson 05's runtime module compiled against 6.12.107 headers but were not loaded into the 6.18.57 host. Lesson 04's audit helper passed syntax and mock-fixture checks only. Lesson 05's module metadata and ELF sections were inspected; runtime workqueue/dynamic-debug behavior and init-failure injection remain unverified. Lesson 06's allocation module compiled against 6.12.107 headers, and the read-only memory observer ran on the 6.18.57 host; the module was not loaded because the kernel/header versions differ. Lesson 07's kref/delayed-work module compiled and passed modpost/link against 6.12.107 headers, but was not loaded on the 6.18.57 host. Runtime cancellation and failed-init injection remain unverified. Lesson 08's synchronization module compiled and linked with W=1 against 6.12.107 headers and passed modinfo/readelf inspection; it was not loaded on the 6.18.57 host because the versions differ. Runtime, lockdep, PREEMPT_RT, arm64 and hardware behavior remain unverified. Lesson 09's userspace fork/task-state lab built with GCC 14.2.0 and passed six consecutive runs, observing S and Z states, COW/shared-memory behavior and pthread TGID/TID identity. perf, trace-cmd, bpftrace, strace and scheduler tracefs events were unavailable, so kernel scheduler tracing was not run. Lesson 10's demand-paging/COW userspace lab built with GCC 14.2.0 and passed six consecutive runs on Linux 6.18.57 x86-64, observing 0/2048 resident pages immediately after mmap(), 2048/2048 after write-touch, a 2048 minor-fault delta and one child COW minor fault. mincore()/getrusage() are observational interfaces, not a kernel PTE dump. Lesson 11's bounded page-cache/memory observer built with GCC 14.2.0 and passed six consecutive 16 MiB runs on Linux 6.18.57 x86-64; it observed anonymous/file residency and advisory DONTNEED behavior without inducing pressure, swap or OOM. Lesson 12's deterministic buddy model built with GCC 14.2.0 using -Wall -Wextra -Werror and passed six consecutive split/coalesce/fragmentation runs; its read-only observer parsed three zones and 12 slab caches. No pressure, compaction, SLUB debugging or hardware DMA was induced. Lesson 13's NUMA probe, topology observer and DMA-constraint model passed their recorded checks; no real hotplug/CMA/DMA hardware test was performed. Lesson 14's GCC 14.2.0 userspace DMA model passed six runs, demonstrating SG coalescing, synthetic IOVA versus high physical addresses, a 32-bit mask, boundary rejection and streaming ownership. Lesson 15's GCC 14.2.0 provider-state model passed six tests and six consecutive executions, covering queued-cookie residue, queue completion, cyclic whole-buffer wrap, invalid period geometry, termination callback suppression and ring capacity. Lesson 16's illustrative platform-driver module compiled with W=1 against 6.12.107+deb13-amd64 headers and passed modinfo/readelf inspection; it was not loaded on the 6.18.64 host because the header and running-kernel versions differ. The Lesson 16 DT fragment was not compiled because dtc/dt-schema were unavailable. Lesson 17's illustrative threaded-IRQ module compiled with W=1 against 6.12.107+deb13-amd64 headers; MODPOST/link, modinfo and readelf checks passed. It was not loaded on the 6.18.64 host because the header and running-kernel versions differ. The deterministic IRQ state model passed six checks and six consecutive runs, and the read-only /proc interrupt/affinity observer ran. No real irqdomain, irqchip, MSI-X or hardware test is claimed. These labs do not prove hardware behavior. No full v7.4-rc5 build, arm64 cross-build, Sparse run or QEMU kernel boot is claimed. Lesson 19's read-only PCI sysfs observer and deterministic BAR/MPS/throughput model built with GCC 14.2.0 and passed strict-warning checks, six consecutive runs, ASan/UBSan model execution and GCC -fanalyzer observer compilation. The container exposed only 64-byte PCI config reads and no PCIe/AER capabilities or negotiated-link attributes; no physical PCIe hardware, AER, reset, DMA, IOMMU or P2PDMA test is claimed. Lesson 20's xHCI/URB model passed six checks and six consecutive runs with ASan/UBSan; its illustrative module compiled against 6.12.107 headers but was not loaded on the 6.18.64 host. No physical USB/xHCI/audio transfer or suspend/resume test is claimed. Lesson 21's I2C model passed seven checks, six additional runs and ASan/UBSan. No kernel module, physical I2C bus, waveform, DMA/IOMMU or power-management hardware test is claimed. See [PROGRESS.md](PROGRESS.md).

## Learning philosophy
- Understand the concept, then inspect the implementation in kernel source.
- Build and run every lab in a disposable Linux VM, QEMU, or development board.
- Explain both how an API works and why the design exists.
- Treat concurrency, object lifetime, error handling, power management, and hardware ordering as core topics.
- Never call a suspected issue a confirmed bug without reproducible evidence.

## Start here
1. [Complete curriculum](CURRICULUM.md)
2. [Lesson format and engineering standards](LESSON-STANDARD.md)
3. [Linux kernel and driver interview question bank](INTERVIEW-QUESTION-BANK.md) — 456 interview questions, continuously expanding.
4. [Progress ledger](PROGRESS.md) — lesson completion and validation status.
5. [Lesson 01: User/kernel boundary](lessons/00-foundations/lesson-01-user-kernel-boundary.md) — privilege, syscalls, exceptions and IRQs.
6. [Lesson 02: Linux boot and early initialization](lessons/00-foundations/lesson-02-linux-boot-and-early-init.md) — x86/arm64 entry, initcalls, initramfs and PID 1.
7. [Lesson 03: C, ELF, linker and Kbuild](lessons/00-foundations/lesson-03-c-elf-kernel-build.md) — kernel C types, ELF relocations, linker scripts and module build.
8. [Lesson 04: Source tree, configuration and reproducible builds](lessons/00-foundations/lesson-04-kernel-tree-config-reproducible-builds.md) — MAINTAINERS, Kconfig, fragments, O= trees and toolchains.
9. [Lesson 05: Kernel runtime, modules, logging and safe teardown](lessons/00-foundations/lesson-05-kernel-runtime-modules-logging-debugging.md) — module lifecycle, parameters, dynamic debug, workqueue lifetime and error unwinding.
10. [Lesson 06: Memory allocation and GFP context](lessons/00-foundations/lesson-06-memory-allocation-gfp.md) — kmalloc, SLUB, buddy allocator, vmalloc, GFP masks and DMA allocation boundaries.
11. [Lesson 07: Object lifetime, references and error unwinding](lessons/00-foundations/lesson-07-object-lifetime-references-error-unwinding.md) — ERR_PTR, kref/refcount_t, devres, RCU, asynchronous callbacks and probe/remove ownership.
12. [Lesson 08: Execution contexts and synchronization](lessons/00-foundations/lesson-08-execution-contexts-synchronization.md) — process/IRQ/softirq context, mutexes, spinlocks, wait queues, completions, PREEMPT_RT and memory ordering.
13. [Lesson 09: Task state, process creation and scheduler fundamentals](lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals.md) — task_struct, PID/TID/TGID, fork/clone, task states, wakeups, runqueues, scheduling classes and EEVDF. [Lab files](lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals/README.md).
14. [Lesson 10: Virtual memory, address spaces, page tables and page faults](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults.md) — mm_struct, VMAs, Maple Tree, PGD-to-PTE translation, TLBs, x86/arm64 fault paths, demand-zero allocation, COW, mprotect and CPU-MMU versus IOMMU translation. [Lab files](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults/README.md).
15. [Lesson 11: Page cache, reclaim, swap, memory pressure and OOM](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom.md) — address_space/XArray, folios, dirty/writeback, kswapd/direct reclaim, workingset/MGLRU, swap, memcg, PSI and OOM. [Lab files](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom/README.md).
16. [Lesson 12: Page allocator, buddy, PCP, SLUB and compaction](lessons/00-foundations/lesson-12-page-allocator-internals-buddy-pcp-slub-compaction.md) — nodes/zones, orders, migration types, buddy split/coalesce, PCP batching, current SLUB sheaves/barn, compaction, fragmentation and DMA allocation choices. [Lab files](lessons/00-foundations/lesson-12-page-allocator-internals/README.md).
17. [Lesson 13: NUMA, memory policy, memory hotplug, CMA and device DMA constraints](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints.md) — NUMA topology and policies, memory online/offline lifecycle, ZONE_MOVABLE, CMA, DMA masks, IOMMU/SG and device memory constraints. [Lab files](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints/README.md).
18. [Lesson 14: DMA API and IOMMU — coherent/streaming, SG, SWIOTLB and DMAengine](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md) — DMA address domains, masks, coherent versus streaming ownership, cache sync versus barriers, SG mapped/original counts, IOVA/IOMMU, SWIOTLB bounce buffers, DMAengine cyclic audio and safe termination. [Lab files](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine/README.md).
19. [Lesson 15: DMAengine provider internals, virt-dma, cyclic DMA and audio PCM](lessons/00-foundations/lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md) — provider capability registration, transaction/LLI ownership, virt-dma queue lifecycle, IRQ callback context, queued/cyclic residue, ALSA period/pointer integration and safe terminate/synchronize/remove. [Lab files](lessons/00-foundations/lesson-15-dmaengine-provider-lab/README.md).
20. [Lesson 16: Platform driver model, Device Tree/ACPI, MMIO and probe deferral](lessons/00-foundations/lesson-16-platform-driver-device-tree-acpi-mmio-probe-deferral.md) — platform-device enumeration, match order, firmware resources, devm MMIO, clocks/resets, supplier dependencies, deferred probe and remove lifetime. [Lab files](lessons/00-foundations/lesson-16-platform-driver-lab/README.md).
21. [Lesson 17: Interrupt subsystem — IRQ domains, threaded IRQs, MSI/MSI-X, affinity and safe teardown](lessons/00-foundations/lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md) — hwirq/virq mapping, irqchip/flow handlers, shared IRQs, IRQF_ONESHOT, PCI vector lifecycle, affinity and synchronized remove. [Lab files](lessons/00-foundations/lesson-17-interrupt-subsystem-lab/README.md).
22. [Lesson 18: Clocks, resets, regulators, runtime PM, system sleep and device power sequencing](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md) — CCF prepare/enable and rate control, regulator constraints, reset ownership, genpd/device links, runtime-PM usage/autosuspend, system sleep/wakeup, audio/DSP/PCIe sequencing and safe teardown. [Lab files](lessons/00-foundations/lesson-18-power-management-lab/README.md).
23. [Upstream merge and trend watch](UPSTREAM-TREND-WATCH.md) — mainline, linux-next, merge windows, subsystem trends and weekly engineering analysis.
24. [Driver engineering track](DRIVER-ENGINEERING-TRACK.md) — end-to-end hardware-driver lifecycle and capstone projects.
25. [Kernel source archaeology](SOURCE-ARCHAEOLOGY.md) — learn why designs exist through commits, reviews and mailing-list history.
26. [Lesson 19: PCI/PCIe architecture, enumeration, BARs, AER and recovery](lessons/00-foundations/lesson-19-pci-pcie-architecture-enumeration-config-bars-aer-recovery.md) — Root Complex/endpoint roles, config space, resource windows, DMA/IOMMU, MSI-X, link recovery and P2PDMA. [Lab files](lessons/00-foundations/lesson-19-pci-pcie-lab/README.md).
27. [Lesson 20: USB 3.x, xHCI, URBs, endpoints, DMA rings, runtime PM and teardown](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md) — USB descriptors and interface binding, four transfer types, URB lifecycle, xHCI command/transfer/event rings, cycle-bit ownership, DMA mapping, isochronous audio, runtime PM and disconnect safety. [Lab files](lessons/00-foundations/lesson-20-usb-lab/README.md).

## Curriculum map
| Stage | Focus |
|---|---|
| 0 | Systems and C foundations |
| 1 | Kernel architecture, source tree, build and boot |
| 2 | Kernel C, modules, logging and debugging |
| 3 | Memory, processes, scheduling, synchronization, NUMA policy, hotplug and CMA |
| 4 | Kernel interfaces and driver fundamentals |
| 5 | Platform drivers, Device Tree, MMIO and interrupts |
| 6 | DMA, PCIe, USB, I2C, SPI and I3C |
| 7 | Clocks, resets, pinctrl, regulators and power management |
| 8 | ALSA, ASoC, SoundWire, HDA and DSP-facing drivers |
| 9 | Networking, storage, IOMMU and graphics |
| 10 | Tracing, sanitizers, static analysis and testing |
| 11 | Performance, reliability, security and power optimization |
| 12 | Upstream contribution and patch review |
| 13 | Architecture-specific internals, advanced memory and boot internals |
| 14 | Firmware, heterogeneous SoCs, remoteproc, RPMsg, mailbox and SCMI |
| 15 | eBPF, observability and programmable scheduling (sched_ext) |
| 16 | Virtualization, KVM, virtio, VFIO and SR-IOV |
| 17 | Security, VFS/filesystems and advanced storage/networking |
| 18 | Rust for Linux, modern kernel engineering and upstream trend analysis |

## Learning paths
1. Linux foundations and kernel internals
2. Device-driver engineering
3. Hardware and SoC integration
4. Debugging, observability and performance
5. Security, virtualization and systems subsystems
6. Kernel architecture, upstream engineering and source archaeology

## Target repository structure
- labs/: progressively harder, runnable examples
- notes/: architecture and source walkthroughs
- exercises/: debugging tasks and assignments
- references/: kernel documentation and specifications

## Environment policy
Use a supported LTS kernel for repeatable labs. Record the exact kernel release, commit, compiler, architecture, configuration and hardware used. Use a VM or non-production board for experiments. Never load untrusted modules on a production machine.

## Completion criteria
Every lesson should include working code or a source walkthrough, build/run instructions, expected output, failure modes, debugging steps, exercises, a knowledge check and references.

## License
The repository's existing top-level license governs contributions unless a file states otherwise. Preserve notices and license terms when referencing or adapting upstream code.


## Latest completed lesson

**[Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md)**

The lesson follows USB enumeration through usbcore/HCD/xHCI, explains interface binding, URB submission/completion/cancellation, transfer-ring and event-ring ownership, DMA direction, USB Audio isochronous traffic, runtime PM and disconnect teardown. The userspace lifecycle/ring model passed six tests and six consecutive runs; a compile-only interface module built against 6.12.107 headers. No physical USB/xHCI hardware validation is claimed.

**Next:** Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux I3C Controller/Target Drivers.


## Latest completed lesson — Lesson 21

**[I2C/SMBus: Adapter and Client Drivers, Transfers, DMA, Recovery and Lifetime](lessons/00-foundations/lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md)**

The lesson traces raw combined I2C and SMBus calls through the adapter algorithm, covers Device Tree/client enumeration, controller quirks, repeated START, timeout/error semantics, clock stretching, DMA-safe buffers, per-channel IOMMU mapping, bus recovery and teardown. Its GCC 14.2.0 userspace model passed seven checks, six additional runs and ASan/UBSan. No physical I2C or kernel-module validation is claimed. See [PROGRESS.md](PROGRESS.md) and the [lab README](lessons/00-foundations/lesson-21-i2c-lab/README.md).




## Latest completed lesson — Lesson 22

**[SPI Controller and Peripheral Drivers, SPI-MEM, Transfers, DMA, Chip Select, Modes and Runtime PM](lessons/00-foundations/lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md)**

The lesson covers CPOL/CPHA, CS timing and message atomicity, controller/client separation, spi_sync/spi_async lifetime, transfer_one completion, PIO/DMA selection, per-channel IOMMU mapping, sub-byte word packing, SPI-MEM/SPI-NOR, runtime-PM balance and safe controller deregistration. The companion C11 model passed ten assertions, six additional runs and ASan/UBSan. The illustrative SPI client module compiled with Kbuild W=1 against 6.12.107 headers; it was not loaded on the 6.18.64 host. No physical SPI bus or hardware validation is claimed. See [lab files](lessons/00-foundations/lesson-22-spi-lab/README.md) and [PROGRESS.md](PROGRESS.md).

**Next:** Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux I3C Controller/Target Drivers.


## Latest completed lesson — Lesson 23

**[I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux Controller/Target Drivers](lessons/00-foundations/lesson-23-i3c-architecture-daa-ccc-ibi-hotjoin-hdr-controller-target-drivers.md)**

The lesson covers mixed I2C/I3C buses, PID/BCR/DCR discovery, address-slot ownership, DAA, CCCs, IBI slot/callback lifetime, Hot-Join, HDR capability intersection, DesignWare and MIPI HCI controller paths, hub virtual buses, DMA/IOMMU short-read safety, suspend ordering and the distinction between peripheral/client drivers and controller Target mode. The userspace model passed 29 checks, six repeated runs, ASan/UBSan and GCC -fanalyzer. No physical I3C or kernel-module validation is claimed; see the [lab validation log](lessons/00-foundations/lesson-23-i3c-lab/validation.log).

**Next:** Lesson 24 — ALSA PCM and ASoC audio pipeline.


## Latest completed lesson — Lesson 24

**[ALSA PCM and ASoC Audio Pipeline: PCM Lifecycle, DAI Links, DMAengine PCM, DAPM, Clocking, XRUNs, Tracing and Teardown](lessons/00-foundations/lesson-24-alsa-pcm-asoc-dmaengine-dapm-xrun-tracing-teardown.md)**

The lesson traces PCM open/hw_params/prepare/trigger/period/pointer/XRUN/close, ASoC card/DAI/component/machine-driver roles, DAI clock and TDM slot configuration, generic DMAengine cyclic PCM, residue-based pointers, DAPM graph power, DPCM/DSP routing, concurrency and safe teardown. The companion C11 userspace accounting model passed 15 checks, six additional consecutive executions, ASan/UBSan and GCC -fanalyzer. It is not a kernel driver or hardware emulator; no physical ALSA/codec/DSP/DMA/I2S/TDM/SoundWire/HDA test is claimed. See [lab README](lessons/00-foundations/lesson-24-alsa-pcm-lab/README.md), [validation log](lessons/00-foundations/lesson-24-alsa-pcm-lab/validation.log) and [PROGRESS.md](PROGRESS.md).

**Next:** Lesson 25 — SoundWire architecture, bus enumeration, manager/slave drivers, stream configuration, bandwidth allocation, bank switching, interrupts and audio integration.

## Latest completed lesson — Lesson 25

**[SoundWire Architecture, Enumeration, Streams, Bandwidth Allocation, Bank Switching and Audio Integration](lessons/00-foundations/lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md)**

The lesson traces SoundWire Manager/Master and Peripheral enumeration, 48-bit Device IDs, device-number assignment, Master/Peripheral port runtimes, stream states, frame/clock/lane allocation, inactive-bank programming, synchronized multi-link bank switching, ASoC/DSP/PDI/ALH integration, runtime PM, clock-stop/IRQ races and safe teardown. The companion C11 model passed 14 checks, six additional executions, ASan/UBSan and GCC -fanalyzer. It is a userspace state model, not a controller emulator; no physical SoundWire, codec, DSP, DMA, IOMMU or power-management hardware validation is claimed. See the [lab README](lessons/00-foundations/lesson-25-soundwire-lab/README.md), [validation log](lessons/00-foundations/lesson-25-soundwire-lab/validation.log) and [PROGRESS.md](PROGRESS.md).

**Next:** Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management.



## Lesson 26 — Intel HDA controller and codec engineering

[Lesson 26 — HDA architecture, codec verbs, CORB/RIRB, BDL, DMA and power](lessons/00-foundations/lesson-26-hda-architecture-controller-codec-verbs-corb-rirb-bdl-dma.md) covers HDA controller/codec separation, CAD/NID, codec verbs, command/response rings, stream descriptors/tags, SDnFMT, BDL/DMA ownership, position reporting, unsolicited responses, ALSA PCM, runtime PM and teardown. Its userspace C11 ring/BDL model built with GCC 14.2.0 strict warnings and passed eight checks plus ASan/UBSan. No HDA hardware or kernel module test is claimed. The question bank now contains 386 questions.

[Lesson 26 lab](lessons/00-foundations/lesson-26-hda-lab/README.md) · [Progress ledger](PROGRESS.md) · [Upstream checkpoint](UPSTREAM-TREND-WATCH.md)

**Next sequential lesson:** Lesson 27 — DSP firmware and IPC: remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload lifecycle.


## Completed lesson — Lesson 27: DSP firmware and IPC

[Lesson 27 — remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload](lessons/00-foundations/lesson-27-dsp-firmware-remoteproc-rpmsg-mailbox-shared-memory-scmi-audio-offload.md) introduces heterogeneous AMP SoCs, remote firmware lifecycle, ELF/resource-table/carveout validation, virtio vrings, RPMsg endpoint/message ownership, mailbox notification, DMA/cache/IOMMU contracts, DSP-backed ASoC integration, SCMI separation, crash recovery and teardown. The accompanying host-side C11 model and ASan/UBSan run passed; no DSP hardware validation is claimed.

**Next:** Lesson 28 — networking foundations, net_device, NAPI, SKB lifecycle, DMA rings, PHY/phylink, RSS and XDP.


## Latest lesson
**Lesson 28 — [Linux networking: net_device, NAPI, SKB lifecycle, DMA rings, PHY/phylink, RSS and XDP](lessons/00-foundations/lesson-28-linux-networking-net-device-napi-skb-dma-rings-phy-phylink-rss-xdp.md)**

Lab: [lesson-28-networking-lab](lessons/00-foundations/lesson-28-networking-lab/README.md). The C11 model passed 18 checks in normal and ASan/UBSan runs. It is not NIC or kernel validation.

Next: **Lesson 29 — VFS and filesystem fundamentals**.

## Latest completed lesson — Lesson 29

**[VFS and Filesystem Engineering: inode, dentry, path lookup, file operations, page cache, folios, writeback and mount namespaces](lessons/00-foundations/lesson-29-vfs-filesystem-inode-dentry-page-cache-writeback-mount-namespaces.md)**

The lesson traces openat/read/write/mmap/fsync through VFS and filesystem operations, distinguishes superblock/inode/dentry/mount/path/file lifetimes, explains RCU-walk/ref-walk, folio-aware page cache, dirty/writeback state, durability, mount namespaces and unmount/device-removal ordering. The companion C11 userspace model passed 18 strict-warning checks and 18 ASan/UBSan checks. It is not a VFS emulator; no kernel, filesystem, fsync durability, block/NVMe or hardware test is claimed. See the [lab README](lessons/00-foundations/lesson-29-vfs-lab/README.md), [validation log](lessons/00-foundations/lesson-29-vfs-lab/validation.log) and [progress ledger](PROGRESS.md).

**Next:** Lesson 30 — Block layer and blk-mq: bio/request lifecycle, queue limits, schedulers, DMA mapping, flush/FUA, timeouts and NVMe host drivers.


## Latest completed lesson — Lesson 30

**[Block layer and blk-mq: bio/request lifecycle, queue limits, DMA, flush/FUA, timeouts and NVMe](lessons/00-foundations/lesson-30-block-layer-blk-mq-bio-request-nvme-dma-flush-fua.md)**

The lesson traces bio → request → blk-mq hctx/tag → driver dispatch → DMA/PRP/SGL → completion. It covers queue limits, flush/FUA, NVMe SQ/CQ, timeout/reset, namespace removal, PCIe AER and source archaeology for queue-removal and PRP-list fixes. The companion C11 userspace model passed seven strict-warning checks and seven ASan/UBSan checks; it is not a blk-mq/NVMe emulator or hardware test. See the [lab README](lessons/00-foundations/lesson-30-block-lab/README.md) and [validation log](lessons/00-foundations/lesson-30-block-lab/validation.log).

**Next:** Lesson 31 — NVMe advanced host/target and fabrics.


## Current next lesson
**Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance.**


## Latest completed lesson — Lesson 31

**[NVMe Advanced Host, Target and Fabrics](lessons/00-foundations/lesson-31-nvme-advanced-host-target-fabrics.md)**

Covers NVMe PCIe host lifecycle, fabrics common/transport split (TCP/RDMA/FC), target subsystem/configfs, namespaces, ANA/multipath, PRP/SGL limits, TLS/DH-HMAC-CHAP, reconnect, queue generation, recovery and performance. The companion C11 userspace model passed seven strict-warning checks and seven ASan/UBSan checks. It is not an NVMe emulator; no kernel build, target interoperability, physical NVMe, fabrics, DMA/IOMMU or performance test is claimed. See [lab README](lessons/00-foundations/lesson-31-nvme-fabrics-lab/README.md) and [validation log](lessons/00-foundations/lesson-31-nvme-fabrics-lab/validation.log).

**Next:** Lesson 32 — DRM/KMS graphics architecture: GEM/TTM, PRIME/dma-buf, atomic modesetting, display pipelines, fences, IRQs and GPU recovery.


## Latest completed lesson — Lesson 33

**[Lesson 33 — Linux Virtualization, Virtio, VFIO, IOMMU Isolation and SR-IOV](lessons/00-foundations/lesson-33-virtualization-kvm-virtio-vfio-iommu-sriov.md)**

Covers KVM VM/vCPU execution, virtio split/packed queues, vhost, VFIO group and cdev/iommufd flows, IOMMU isolation, guest DMA, interrupt remapping, SR-IOV PF/VF lifecycle, reset and migration constraints. The C11 userspace lifecycle model passed 10 assertions in normal and ASan/UBSan builds. No actual VM, device assignment or hardware validation is claimed. [Lab](lessons/00-foundations/lesson-33-virtualization-lab/README.md).


## Latest completed lesson — Lesson 34

**[Lesson 34 — Rust for Linux: ownership, pinning, FFI, synchronization and driver engineering](lessons/00-foundations/lesson-34-rust-for-linux-ownership-pinning-drivers-ffi.md)**

Covers bindings/abstractions/leaf-driver architecture, ownership and borrowing, RAII/error unwinding, pinning and in-place initialization, C interoperability, asynchronous callbacks, execution-context constraints, DMA ownership, mixed C/Rust lifecycle and failure-first design challenges. Source baseline Linux v7.4-rc5. No kernel Rust module build or hardware validation is claimed.

**Next:** Lesson 35 — Linux security architecture: credentials, capabilities, namespaces, LSM, seccomp, BPF LSM and driver attack surfaces.


## Latest completed lesson — Lesson 35

**Lesson 35 — Linux Security Architecture: Credentials, Capabilities, Namespaces, LSM, Seccomp and BPF LSM**

Covers immutable credentials, capability sets and user-namespace scope, namespace isolation, LSM hook dispatch, BPF LSM, seccomp limits, driver/ioctl/firmware attack surfaces, failure-first threat modeling and security validation. The companion C11 userspace policy model passed strict-warning compilation and four expected decisions in normal and ASan/UBSan runs. It is not a Linux security subsystem test. See lessons/00-foundations/lesson-35-linux-security-lab/README.md.

**Next:** Lesson 36 — eBPF architecture, verifier, BTF, CO-RE, maps, tracing and security/observability boundaries.


## Latest lesson

[Lesson 36 — eBPF Architecture: Verifier, BTF, CO-RE, Maps and Tracing](lessons/00-foundations/lesson-36-ebpf-verifier-btf-core-maps-tracing.md) is the latest sequential lesson. Interview bank: 486 questions expected after the Lesson 36 addition (verify the numbered range in the bank). The lab is a documented environment/tracepoint workflow; no BPF program load or kernel/hardware test is claimed. See [progress](PROGRESS.md) and [upstream trend watch](UPSTREAM-TREND-WATCH.md).


## Latest lesson — Lesson 37

[Lesson 37 — eBPF Networking and XDP](lessons/00-foundations/lesson-37-ebpf-networking-xdp-af-xdp-redirect-offload.md) covers generic/native/hardware XDP, packet path, action ownership, redirect maps, AF_XDP UMEM/SPSC rings, copy/zero-copy, metadata, multi-buffer, queue steering, reset and teardown. Its C11 model passed seven strict-warning assertions normally and under ASan/UBSan; it is not kernel/XDP/DMA/NIC validation.

**Next:** Lesson 38 — sched_ext and programmable scheduling.


## Latest lesson — Lesson 38

[Lesson 38 — sched_ext and Programmable Linux Scheduling](lessons/00-foundations/lesson-38-sched-ext-programmable-linux-scheduling.md) covers BPF struct_ops, scheduler callbacks, dispatch queues, cgroup semantics, topology, CPU hotplug, task lifetime, abort/fallback and production observability. The hands-on lab uses the upstream v7.4-rc5 scx_simple example; this run did not build or load a BPF scheduler. Interview bank now targets Questions 1–506; verify exact contents in the bank.

**Next:** Lesson 39 — Linux tracing and performance engineering.


## Latest completed lesson — Lesson 39

[Lesson 39 — Linux Tracing and Performance Engineering](lessons/00-foundations/lesson-39-linux-tracing-performance-ftrace-perf-tracepoints.md) covers tracepoints, ftrace/function_graph, perf sampling/counters/scheduler timelines, runnable latency, observer effect, event loss, clock domains and cross-layer DMA/audio/PCIe/firmware investigations. The lesson provides bounded tracefs/perf commands and reproducible experiment methodology. No tracing/perf experiment or kernel/hardware test is claimed as executed.

Interview question bank: Questions 1–516 after Lesson 39. See [progress](PROGRESS.md) and [upstream trend watch](UPSTREAM-TREND-WATCH.md).

**Latest completed lesson — Lesson 40**\n\n[Lesson 40 — Kernel Testing and Reliability Engineering](lessons/00-foundations/lesson-40-kernel-testing-reliability-kunit-kselftest-fault-injection-sanitizers-syzkaller.md) covers KUnit, kselftest, fault injection, KASAN/KCSAN/UBSAN/KFENCE/lockdep, syzkaller, git bisect, driver reliability matrices and honest evidence reporting. No kernel build, KUnit, kselftest, fuzzing or hardware test is claimed. Interview bank: Questions 1–526.\n\n**Next:** Lesson 41 — Advanced kernel memory debugging and VM reliability.


## Latest completed lesson — Lesson 41

[Lesson 41 — Advanced Kernel Memory Debugging and VM Reliability](lessons/00-foundations/lesson-41-advanced-kernel-memory-debugging-vm-reliability.md) covers memblock-to-buddy lifecycle, allocator orders/zones/PCP/migratetypes, SLUB, allocation APIs/GFP context, reclaim/compaction/MGLRU/memcg/PSI/OOM, page_owner, kmem tracing, debug configurations and DMA/IOMMU lifetime. Labs are documented; no kernel build, memory pressure stress, page_owner boot, trace capture or hardware validation is claimed. Interview bank: Questions 1–536.

**Next:** Lesson 42 — Advanced Memory Management: page tables, TLB shootdowns, huge pages, NUMA, migration, HMM and device memory.


Latest lesson: [Lesson 42 — Advanced Memory Management](lessons/00-foundations/lesson-42-advanced-memory-management-page-tables-tlb-numa-hmm-device-memory.md). Next: Lesson 43 — reclaim, compaction and MGLRU.


Latest lesson: [Lesson 43 — Linux Memory Reclaim, Compaction and MGLRU](lessons/00-foundations/lesson-43-linux-memory-reclaim-compaction-mglru-memcg-psi.md). The read-only observer lab passed shell syntax validation and one bounded execution; memory PSI was unavailable in the container. See [PROGRESS.md](PROGRESS.md) for exact validation limits.


## Latest completed lesson — Lesson 44

[Lesson 44 — Memory Cgroups, Container Isolation, OOM and Memory Accounting](lessons/00-foundations/lesson-44-memory-cgroups-container-isolation-oom-accounting.md) covers cgroup v2 hierarchy, memory charge ownership, memory.min/low/high/max, reclaim and memcg OOM, local/hierarchical events, PSI, swap and driver/DMA lifetime. The bounded cgroup lab is documented for a disposable delegated environment; no limits, OOM or hardware tests were run. Interview bank: Questions 1–566.

**Next:** Lesson 45 — Kernel memory accounting, slab/page-cache ownership and cgroup lifecycle edge cases.


## Latest completed lesson — Lesson 45

[Lesson 45 — Kernel Memory Accounting, SLUB, Page Cache and Cgroup Lifecycle](lessons/00-foundations/lesson-45-kernel-memory-accounting-slab-page-cache-and-cgroup-lifecycle.md) distinguishes task membership, memcg charge ownership, allocator state, object references and device transaction lifetime. Covers page-cache folios, SLUB object/slab accounting, RCU-delayed frees, socket/kernel allocation boundaries, shared versus per-context DMA pools, reset/close/hot-unplug and source-pinned v7.4-rc6 call-path study. Labs are observational and documented; no kernel build, cgroup stress, KUnit/kselftest, DMA or hardware test was run. Interview bank: Questions 1–576.

**Next:** Lesson 46 — Page cache, writeback, direct I/O, folio lifecycle and filesystem memory interactions.


## Latest completed lesson — Lesson 46

[Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md) covers buffered read/write, folio cache lifecycle, dirty accounting/writeback throttling, fsync durability, O_DIRECT alignment/coherency, iomap, bio/blk-mq/NVMe, mmap/truncate races and storage reset/error propagation. Labs document fio, VM counters and block tracepoints; no fio/trace-cmd/kernel/filesystem/hardware test is claimed.

**Next:** Lesson 47 — Block Layer and NVMe: blk-mq queues, request/tag lifetime, DMA, interrupts, timeouts, reset and error recovery.


## Latest completed lesson — Lesson 47

[Lesson 47 — Linux Block Layer and NVMe: blk-mq, DMA, Completion and Recovery](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md) covers bio/request boundaries, blk-mq queue contexts/tags, NVMe SQ/CQ, DMA address domains, MSI-X/polling, timeout/abort/reset, stale completion protection, PCIe removal and power/backpressure. Labs are documented; no kernel build, fio, trace-cmd, KUnit, blktests, kselftest, NVMe reset or physical-device test is claimed. Interview bank: Questions 1–596.

**Next:** Lesson 48 — NVMe multipath, namespaces, reservations, ANA and fault-tolerant storage.

## Latest checkpoint — 2026-12-07 16:12 IST

[Lesson 48 — NVMe Multipath, Namespaces, ANA and Fault-Tolerant Storage](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md) is the latest lesson. It covers namespace/path identity, ANA, SRCU/requeue ordering, reservations and failover lifetime. Interview bank: Questions 1–606. Six learning paths and driver lifecycle/capstone remain active. No NVMe failover hardware test or kernel build is claimed; see [PROGRESS.md](PROGRESS.md).


## Latest completed lesson — Lesson 49 (2026-12-07 17:15 IST)

[Lesson 49 — NVMe over Fabrics: TCP, RDMA, Fibre Channel and Target Architecture](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md). Covers fabrics host/target, NQN/subsystem/controller/port/namespace, TCP/RDMA/FC data paths, nvmet configfs, DH-HMAC-CHAP, cross-queue authentication lifetime, timeout/reconnect races and transport teardown. Interview bank: Questions 1–616. Labs are documented, not executed; no kernel build, nvmet setup, TCP/RDMA/FC, auth or hardware validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).

**Next:** Lesson 50 — NVMe-oF security, authentication, TLS/network isolation, discovery and multi-tenant resource governance.


## Current verified checkpoint — 2026-12-07 18:15 IST

[Lesson 50 — NVMe-oF Security, Authentication, TLS and Multi-Tenant Isolation](lessons/00-foundations/lesson-50-nvme-of-security-authentication-tls-isolation-multitenancy.md) is the latest sequential lesson. Interview bank: Questions 1–626. Mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; latest linux-next listing next-20261204. Labs documented only. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md) and [upstream trend watch](UPSTREAM-TREND-WATCH.md).

 
## Authoritative continuation — 2026-12-07 19:19 IST

**Latest lesson:** [Lesson 51 — NVMe-oF Operational Resilience, Recovery and Performance Engineering](lessons/00-foundations/lesson-51-nvme-of-operational-resilience-performance-observability.md). Interview bank now extends through Question 636. Current upstream checkpoint: mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; linux-next next-20261204. See [PROGRESS.md](PROGRESS.md) for the reconciliation note: older top-level status paragraphs in this README and the progress ledger contained stale lesson pointers. The six learning paths and driver lifecycle/capstone track are retained.

Lesson 51 is content-complete; its NVMe-oF discovery/transport/fio/fault-injection labs are documented but were not executed. No kernel build, KUnit, kselftest or physical NVMe-oF validation is claimed.


## Current verified checkpoint — 2026-12-07 20:15 IST

[Lesson 52 — Linux Networking Data Path for NVMe-oF](lessons/00-foundations/lesson-52-linux-networking-data-path-napi-gro-rss-tcp-nvmeof.md) is the latest sequential lesson on main. Interview bank extends through Question 646. Source baseline Linux v7.4-rc6; current kernel.org status: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261204. Six learning paths and driver lifecycle/capstone track remain active. Networking labs are documented only; no traffic benchmark, NIC reset, kernel build, KUnit, kselftest or physical NIC/audio/DSP test is claimed. See PROGRESS.md and UPSTREAM-TREND-WATCH.md.



## Current verified checkpoint — 2026-12-07 21:10 IST

[Lesson 53 — Linux TCP Internals and Congestion Control for NVMe-oF](lessons/00-foundations/lesson-53-linux-tcp-internals-congestion-control-pacing-nvmeof.md) is the latest sequential lesson on main. Interview bank extends through Question 656. Source baseline Linux v7.4-rc6; kernel.org status mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261204. Labs are documented only; no build, iperf3/netem, NVMe-oF, KUnit, kselftest or hardware validation is claimed. See PROGRESS.md and UPSTREAM-TREND-WATCH.md.


## Current verified checkpoint — 2026-12-07 22:14 IST

[Lesson 54 — Linux qdisc, Traffic Control, AQM, ECN, BQL and Backpressure](lessons/00-foundations/lesson-54-linux-qdisc-traffic-control-aqm-ecn-bql-backpressure.md) is the latest sequential lesson on main. Questions 657–666 were added to the interview bank. Source baseline Linux v7.4-rc6; current kernel.org status mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261204. Labs documented only; no qdisc benchmark, kernel build, KUnit, kselftest, NIC reset or hardware validation is claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-07 23:10 IST

[Lesson 55 — Linux Network Device TX/RX Driver Lifecycle and Queue Correctness](lessons/00-foundations/lesson-55-linux-network-device-tx-rx-driver-lifecycle-queue-correctness.md) is the latest sequential lesson on `main`. Questions 667–676 were appended to the interview bank. Source baseline Linux v7.4-rc6. Covers skb ownership, `ndo_start_xmit()`, DMA mapping/descriptor publication, BQL, queue stop/wake, RX/NAPI/page_pool, reset/remove and runtime-PM lifetime. Labs are documented only; no build, traffic benchmark, DMA/reset, KUnit, kselftest or hardware validation is claimed. Latest kernel.org snapshot: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261204. See [PROGRESS.md](PROGRESS.md), [CURRICULUM.md](CURRICULUM.md), [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md) and [DRIVER-ENGINEERING-TRACK.md](DRIVER-ENGINEERING-TRACK.md).


## Latest verified continuation — 2026-12-08 00:10 IST

Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing is the latest sequential lesson on main. Interview additions: Questions 677–686. Source baseline Linux v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, latest listed linux-next next-20261204. AF_XDP page-pool provider series remains proposed/review. Labs documented only; no build, XDP/AF_XDP, selftest, benchmark, DMA/IOMMU, reset or hardware validation claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 01:12 IST

[Lesson 57 — BPF Verifier, Maps, BTF, CO-RE and Production XDP](lessons/00-foundations/lesson-57-bpf-verifier-maps-core-btf-production-xdp.md) is the latest sequential lesson on main. Interview additions: Questions 687–696. Source baseline Linux v7.4-rc6. Kernel.org: mainline v7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, latest listed linux-next next-20261204. BPF-next verifier-pass, cancellation and many-main-program work remains development-tree work, not v7.4-rc6 functionality. Labs documented only; no build, verifier load, BPF selftest, XDP attach, benchmark or hardware validation claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Current verified checkpoint — 2026-12-08 02:12 IST

[Lesson 58 — BPF Tracing and Production Kernel Observability](lessons/00-foundations/lesson-58-bpf-tracing-production-kernel-observability.md) is the latest sequential lesson on main. Interview Questions 697–706 were added; older mixed-format entries remain preserved. Six learning paths and the dedicated driver lifecycle/capstone track remain active. Labs are documented only; no trace capture, BPF load/attach, selftests, benchmark or hardware validation is claimed. See [PROGRESS.md](PROGRESS.md), [CURRICULUM.md](CURRICULUM.md), [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md) and [DRIVER-ENGINEERING-TRACK.md](DRIVER-ENGINEERING-TRACK.md).



## Latest verified continuation — 2026-12-08 03:14 IST

[Lesson 59 — BPF CO-RE Production Tooling and Kernel Telemetry Pipeline](lessons/00-foundations/lesson-59-bpf-core-production-tooling-kernel-telemetry-pipeline.md) is the latest sequential lesson on `main`. Interview Questions 707–716 were appended. Source baseline Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Current kernel.org front page: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; CDN archive index still displays next-20261204, discrepancy recorded in UPSTREAM-TREND-WATCH.md. Labs are documented only; no build, BPF load/attach, selftest, decoder fuzz, benchmark, KUnit or hardware validation is claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 04:13 IST

[Lesson 60 — Production eBPF Telemetry Operations and Fleet Deployment](lessons/00-foundations/lesson-60-production-ebpf-telemetry-operations-fleet-deployment.md) is the latest sequential lesson on `main`. Interview Questions 717–726 were appended. Source baseline Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Current kernel.org front page: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; CDN index discrepancy is documented in UPSTREAM-TREND-WATCH.md. Labs documented only; no build, BPF load/attach, service rollout, selftest, fuzz, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 05:12 IST

[Lesson 61 — BPF Security, LSM, Capabilities, Delegation and Multi-Tenant Isolation](lessons/00-foundations/lesson-61-bpf-security-lsm-capabilities-delegation-multi-tenant-isolation.md) is the latest sequential lesson on `main`. Interview Questions 727–736 were appended. Source baseline Linux v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 marked EOL. The BPF fixes pull and RCU inode-storage fix are merged mainline context, not a new feature claim. BPF LSM policy-object kfunc discussion remains proposed/review; next-tree signing documentation is not baseline behavior. Labs documented only; no build, BPF load/attach, policy test, KUnit, kselftest, fuzz, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 06:18 IST

[Lesson 62 — Linux LSM Architecture: SELinux, AppArmor, Landlock, IPE, Stacking and Policy Lifecycle](lessons/00-foundations/lesson-62-linux-lsm-architecture-selinux-apparmor-landlock-ipe.md) is the latest sequential lesson on main. Interview Questions 737–746 were appended. Source baseline Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org status: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 marked EOL. The Landlock capability-mediation series remains proposed/review, not baseline API. Labs documented only; no policy enforcement, kernel build, LSM selftest, KUnit, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified checkpoint — 2026-12-08 07:18 IST

[Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity and Firmware Trust](lessons/00-foundations/lesson-63-linux-integrity-ima-evm-fsverity-dmverity-firmware-trust.md) is the latest sequential lesson on main. Interview additions: Questions 747–756. Source baseline Linux v7.4-rc6. Kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261207; 5.15.227 and 5.10.276 are EOL. Labs documented only; no kernel build, IMA/EVM, fs-verity/dm-verity, TPM, module/firmware, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver track](DRIVER-ENGINEERING-TRACK.md).

## Latest verified continuation — 2026-12-08 08:16 IST

[Lesson 64 — Secure Boot, UEFI Trust, Kernel Keyrings, TPM Attestation and SoC Secure Boot](lessons/00-foundations/lesson-64-secure-boot-uefi-tpm-keyrings-soc-secure-boot.md) is latest on main. Interview Questions 757–766 added. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 EOL. No new mainline merge since prior 07:18 checkpoint confirmed. Labs documented only; no key enrollment, TPM, QEMU/OVMF, module, kexec, firmware, KUnit or hardware validation. Six learning paths and driver lifecycle/capstone remain active.


## Latest verified continuation — 2026-12-08 09:19 IST

[Lesson 65 — Linux Kernel Keyrings and Cryptographic API Internals](lessons/00-foundations/lesson-65-kernel-keyrings-crypto-api-asymmetric-pkcs7-x509.md) is latest on main. Interview Questions 767–776 added. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. KEYCTL_PKEY opt-in factoring v3 remains proposed/review, not assumed shipped. Labs documented only; no kernel build, crypto selftest, keyctl, module verification, QEMU, accelerator, firmware, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 10:14 IST

[Lesson 66 — Linux Crypto API Implementation and Hardware Accelerator Driver Engineering](lessons/00-foundations/lesson-66-linux-crypto-api-hardware-accelerator-driver-engineering.md) is the latest sequential lesson on main. Interview Questions 777–786 were added. Source baseline Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207; 5.15.227 and 5.10.276 EOL. QCE runtime-PM patch v15 posted 2026-12-07 remains proposed/review, not assumed merged. Labs documented only; no kernel build, crypto selftest, QCE hardware, DMA/IRQ/PM, KUnit, kselftest or physical hardware validation. Six learning paths and driver lifecycle/capstone remain active. This dated continuation supersedes older top-of-file lesson/count summaries; historical notes are retained. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Latest verified continuation — 2026-12-08 11:17 IST

Lesson 67 — Linux Crypto API Algorithm Implementation, Provider Selection and Fallback is latest on main. Interview Questions 787–796 added. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 EOL. No new mainline merge after 10:14 checkpoint established. QCE v15 PM lifetime series remains proposed/review. Labs documented only; no build, provider test, testmgr, benchmark, KUnit, kselftest, sanitizer or accelerator hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.



## Latest verified lesson — 2026-12-08 12:17 IST

[Lesson 68 — Crypto Templates and Composed Constructions](lessons/00-foundations/lesson-68-linux-crypto-templates-composed-constructions-aead-lifecycle.md) is latest on main. Interview bank through Question 806. Source baseline v7.4-rc6. Upstream checkpoint records Dec 7 mainline commits 36727e3, 13781ef and 266bb18; crypto-specific new merge not confirmed. Kernel.org: 7.4-rc6 mainline, 7.3.8 stable, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Labs documented only; no build/test/hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Latest verified continuation — 2026-12-08 13:18 IST

[Lesson 69 — Crypto API Testing, Fuzzing, Compliance, Performance and Provider Regression Engineering](lessons/00-foundations/lesson-69-crypto-api-testing-fuzzing-compliance-performance-provider-regression.md) is latest on main. Interview bank through Question 816. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: 7.4-rc6 mainline, 7.3.8 stable, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Dec 7 Linus commits 36727e3, 13781ef and 266bb18 remain latest visible and were already checkpointed; no new crypto-specific merge verified. Labs documented only; no kernel build, testmgr, AF_ALG, fuzz, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Latest verified continuation — 2026-12-08 14:16 IST

[Lesson 70 — Crypto Accelerator Performance, Side-Channel Analysis, Hardware Fault Handling and Production Qualification](lessons/00-foundations/lesson-70-crypto-accelerator-performance-side-channels-fault-handling-production-qualification.md) is latest on main. Interview bank through Question 826. Kernel.org: 7.4-rc6 mainline, 7.3.8 stable, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Latest verified Linus commits remain Dec 7 36727e3, 13781ef and 266bb18; no new crypto-specific merge verified. Lesson 70 labs are documented only; no build, benchmark, side-channel, fault-injection, KUnit, kselftest, sanitizer, energy or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 15:12 IST

[Lesson 71 — Hardware Accelerator Power, Thermal and Interconnect Co-design](lessons/00-foundations/lesson-71-hardware-accelerator-power-thermal-interconnect-co-design.md) is latest on main. Interview bank through Question 836. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Devfreq suspended-target v7, shared clock/ICC/genpd sync_state v4 and SCMI lazy clock discovery RFC remain proposed/review; RTD1625 clock v17 remains review. Labs documented only; no build, devfreq, thermal, SCMI, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 16:11 IST

[Lesson 72 — Runtime PM and System Sleep: Device Links, Wakeup, GenPD and Recovery](lessons/00-foundations/lesson-72-runtime-pm-system-sleep-device-links-wakeup-genpd-recovery.md) is latest on `main`. Interview bank extends through Question 846. Source baseline Linux v7.4-rc6. Labs documented only; no kernel build, runtime/system PM, suspend/resume, wakeup, firmware, PCIe/audio, KUnit, kselftest or physical hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 17:10 IST

[Lesson 73 — PM QoS, Wakeup Latency, Freezer, Hibernation and Platform Sleep](lessons/00-foundations/lesson-73-pm-qos-wakeup-latency-freezer-hibernation-platform-sleep.md) is latest on main. Interview bank through Question 856. Source baseline Linux v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No new mainline merge after 16:11 checkpoint confirmed. Lesson covers PM QoS, wakeup sources, freezer, s2idle/deep sleep, hibernation image/restore and SoC wake/recovery. Labs documented only; no build, suspend/resume, hibernation, QEMU, wake IRQ, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver track](DRIVER-ENGINEERING-TRACK.md).



## Latest Linux Kernel Masterclass checkpoint — 2026-12-08 18:15 IST

[Lesson 74 — Device Power Policy and Wakeup Debugging in Practice](lessons/00-foundations/lesson-74-device-power-policy-wakeup-debugging-cpuidle-pm-trace.md) is the latest sequential lesson on `main`. Interview bank extends through Question 866. Source baseline Linux v7.4-rc6. Upstream checkpoint includes merged tracing (530b129), scheduler/CPU-hotplug (bb8d40b), x86 SEV (55b5356), VFS (96a5c14) and FireWire (d14d00a) merges already present in the v7.4-rc6 baseline; none are new post-17:10 checkpoint deltas. Kernel.org lists 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Labs documented only; no build, PM QoS mutation, suspend/resume, wake IRQ, cpuidle benchmark, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.
## Latest Linux Kernel Masterclass checkpoint — 2026-12-08 19:18 IST

[Lesson 75 — CPUIdle Architecture, Governors and Platform Idle States](lessons/00-foundations/lesson-75-cpuidle-architecture-governors-platform-idle-states.md) is latest on `main`. Interview bank through Question 876. Covers governor/core/driver separation, PSCI/ACPI/DT, target residency/exit latency, timer broadcast, coupled idle, CPU hotplug and residency validation. Kernel.org: 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No new mainline merge after 18:15 checkpoint confirmed. Labs documented only; no build, cpuidle experiment, firmware, hotplug, KUnit, kselftest, energy or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.


## Latest verified lesson — 2026-12-08 20:18 IST

[Lesson 76 — CPU Hotplug, Scheduler Idle Balance, NOHZ, IRQ Affinity and Isolation](lessons/00-foundations/lesson-76-cpu-hotplug-nohz-irq-affinity-housekeeping-rcu-isolation.md) is latest on main. Interview bank through Question 886. Covers CPUHP lifecycle, task/IRQ affinity, NOHZ, housekeeping, RCU callbacks, per-CPU lifetime and audio/PCIe/DSP migration. Source baseline Linux v7.4-rc6. Kernel.org: 7.4-rc6 mainline, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Scheduler CPUHP/affinity merge bb8d40b is in the baseline; no later mainline delta after 19:18 independently confirmed. Labs documented only; no build, hotplug, IRQ mutation, tracing, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified continuation — 2026-12-08 21:19 IST

[Lesson 77 — Scheduler Internals, EEVDF, EAS, NUMA and Capacity-Aware Placement](lessons/00-foundations/lesson-77-scheduler-internals-eevdf-eas-numa-capacity-aware-placement.md) is latest on `main`. Interview bank through Question 896. Source baseline Linux v7.4-rc6. Covers scheduler wakeup/migration, EEVDF, asymmetric capacity, EAS, NUMA locality and SoC completion placement. Labs documented only; no kernel build, perf, affinity mutation, NUMA migration, KUnit, kselftest, sanitizer, hardware or energy validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest Linux Kernel Masterclass checkpoint — 2026-12-08 22:11 IST

[Lesson 78 — Scheduler Tracing and Performance Diagnosis](lessons/00-foundations/lesson-78-scheduler-tracing-performance-diagnosis-perf-ftrace-psi-bpf.md) is latest on `main`. Interview bank extends through Question 906 (10 added for this lesson). Source baseline Linux v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest indexed linux-next next-20261207; 5.15.227/5.10.276 EOL. No new mainline merge after 21:19 IST checkpoint independently verified; existing tracing/scheduler/perf/BPF merges were reconciled as historical baseline. Labs documented only; no build, perf, tracefs, BPF, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver track](DRIVER-ENGINEERING-TRACK.md).


## Latest verified continuation — 2026-12-08 23:14 IST

[Lesson 79 — PSI, perf Counters and BPF-Based Latency Aggregation](lessons/00-foundations/lesson-79-psi-perf-counters-bpf-latency-aggregation.md) is latest on `main`. Interview bank through Question 916. Source baseline Linux v7.4-rc6. Kernel.org at checkpoint: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207; 5.15.227/5.10.276 EOL. Post-22:11 merged mainline commits include userfaultfd cleanup 266bb18 and myri10ge arm64 build fix 36727e3; no new PSI/perf/BPF merge verified. Labs documented only; no build, PSI workload, perf, BPF, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified lesson — 2026-12-09 00:16 IST

[Lesson 80 — eBPF Verifier, BTF, CO-RE and Safe Kernel Observability](lessons/00-foundations/lesson-80-ebpf-verifier-btf-core-safe-kernel-observability.md) is latest on `main`. Interview bank through Question 926. Source baseline Linux v7.4-rc6. Covers verifier state, BTF/BTF.ext, CO-RE limits, attach mechanisms, map/ring-buffer lifetime and loss, security, module/device reset and hardware-driver correlation. Kernel.org at checkpoint: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. New mainline EROFS merge a881f0a88e12fc971c84ea699875540ecc3681e0; BPF global-variable BTF series remains proposed/review. Labs documented only; no BPF build/load, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest verified lesson — 2026-12-09 01:13 IST

[Lesson 81 — BPF Maps, Ring Buffers, Links, Pinning and Production Lifecycle](lessons/00-foundations/lesson-81-bpf-maps-ringbuf-links-pinning-production-lifecycle.md) is latest on `main`. Interview bank through Question 936. Source baseline Linux v7.4-rc6. Covers map selection, per-CPU aggregation, ring/perf buffers, link and bpffs ownership, schema versioning, upgrade/rollback and collector recovery. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No new relevant upstream merge after the 00:16 checkpoint verified. Labs documented only; no BPF build/load, attach, pin/unpin, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Current status — 2026-12-09 02:13 IST

Lessons 01–82 are recorded in the sequential progress ledger. Latest: [Lesson 82 — BPF Production Deployment, CO-RE Compatibility and Service Reliability](lessons/00-foundations/lesson-82-bpf-production-deployment-core-compatibility-service-reliability.md). Interview bank contains 946 numbered questions. Six learning paths and the dedicated driver lifecycle/capstone remain active. Current indexed upstream checkpoint: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261208. See [PROGRESS.md](PROGRESS.md) and [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md).


## Latest completed lesson — 2026-12-09

[Lesson 83 — sched_ext, BPF Scheduler Contracts, JIT Portability and Production Safety](lessons/00-foundations/lesson-83-sched-ext-bpf-scheduler-contracts-jit-portability-production-safety.md) is the latest sequential lesson on `main`. Interview bank: Questions 1–956. Six learning paths and the driver lifecycle/capstone track remain active. Source baseline Linux v7.4-rc6. Labs documented only; no build, verifier load, scheduler activation, CPU hotplug, benchmark, KUnit, kselftest or hardware validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).

**Next:** Lesson 84 — BPF trampolines, fentry/fexit, iterator programs and typed kernel instrumentation.


## Latest Linux Kernel Masterclass lesson — 2026-12-09 04:14 IST

[Lesson 84 — BPF Trampolines, fentry/fexit, Iterators and Typed Kernel Instrumentation](lessons/00-foundations/lesson-84-bpf-trampolines-fentry-fexit-iterators-typed-instrumentation.md) is the latest sequential lesson on `main`. Interview bank extends through Question 966. Source baseline Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Covers BTF attach contracts, trampoline image lifetime, fentry/fexit, iterator consistency, module unload and driver observability. Labs documented only; no BPF load/attach, iterator execution, module stress or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest Linux Kernel Masterclass lesson — 2026-12-09 05:15 IST

[Lesson 85 — BPF Iterators, seq_file, RCU and Safe Kernel Object Export](lessons/00-foundations/lesson-85-bpf-iterators-seq-file-rcu-namespaces-safe-export.md) is latest on main. Interview bank extends through Question 976. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers seq_file partial reads, target-specific iterator lifetime, RCU/refcount/snapshot distinctions, namespace security, hot-unplug and safe driver diagnostics. Labs documented only; no BPF build/load, iterator execution, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest completed lesson — 2026-12-09 06:16 IST

[Lesson 86 — Kernel Tracing: Tracepoints, ftrace, perf, tracefs and Driver Latency](lessons/00-foundations/lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md) is the latest sequential lesson on main. Interview bank extends through Question 986. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers tracepoint contracts, dynamic ftrace, function graph, perf sampling, tracefs instances, cross-CPU correlation, buffer loss and DMA/PCIe/audio/firmware latency. Labs documented only; no tracefs, perf, BPF, kernel build, KUnit, selftest, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest completed lesson — 2026-12-09 07:19 IST

[Lesson 87 — Practical Tracing Experiments and Performance Regression Methodology](lessons/00-foundations/lesson-87-practical-tracing-experiments-performance-regression-methodology.md) is latest on main. Interview bank extends through Question 996. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers falsifiable experiment design, bounded trace capture, perf sampling, observer effect, cross-CPU correlation, reset generations and tail-latency regression methodology. Labs are instructions only; no tracefs/ftrace/perf/BPF execution, benchmark, KUnit, kselftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

**Next:** Lesson 88 — PMU counter interpretation, multiplexing, CPU frequency/thermal normalization and statistical benchmarking.

## Latest lesson — Lesson 88

[PMU Performance Counters, Frequency, Thermal Effects and Statistical Benchmarking](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md) covers perf_event_open(), generic/raw PMU events, multiplexing, cycles/instructions/IPC, frequency and thermal effects, shared uncore attribution, statistical A/B methodology and audio/DSP/PCIe/NVMe examples. Questions 997–1006 added. Labs are instructions only; no PMU or hardware experiment claimed.

**Next:** Lesson 89 — practical benchmark methodology and reproducible performance regression triage.

 
## Authoritative progress — 2026-12-09 09:13 IST
Latest sequential lesson: [Lesson 89 — Benchmark engineering: queueing, latency histograms and regression detection](lessons/00-foundations/lesson-89-benchmark-engineering-queueing-latency-histograms-regression-detection.md). Interview bank contains Questions 1–1016. The dated sequential ledger in [PROGRESS.md](PROGRESS.md) is authoritative; older summary paragraphs below are historical snapshots. Six learning paths and the driver lifecycle/capstone remain active. Next: Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets.


## Latest verified continuation — 2026-12-09 10:12 IST

[Lesson 90 — CPU Scheduling, IRQ Affinity, Threaded Interrupts and Real-Time Latency Budgets](lessons/00-foundations/lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md) is latest on main. Interview bank through Question 1026. Source baseline Linux v7.4-rc6. Covers scheduler wakeup/runqueue path, hard/threaded IRQ, managed MSI-X affinity, CPU hotplug race, PREEMPT_RT, priority inversion and end-to-end driver latency. Labs instructions only; no build, trace, perf, cyclictest, affinity change, CPU hotplug, RT kernel or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.

## Latest verified masterclass checkpoint — 2026-12-09 11:13 IST

[Lesson 91 — PREEMPT_RT Internals: Lock Semantics, IRQ Threading and Driver Migration](masterclass/lessons/00-foundations/lesson-91-preempt-rt-locking-irq-threading-driver-migration.md) is latest sequential lesson on main. Interview bank extends through Question 1036. Source baseline Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Labs documented only; no RT build/boot, lockdep, tracing, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See masterclass/PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

**Next:** Lesson 92 — lockdep, lock classes, lock ordering, ww_mutex and deadlock diagnosis in real driver call graphs.

## Latest verified masterclass checkpoint — 2026-12-09 11:13 IST

[Lesson 91 — PREEMPT_RT Internals: Lock Semantics, IRQ Threading and Driver Migration](lessons/00-foundations/lesson-91-preempt-rt-locking-irq-threading-driver-migration.md) is latest sequential lesson on main. Interview bank extends through Question 1036. Source baseline Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Labs documented only; no RT build/boot, lockdep, tracing, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

**Next:** Lesson 92 — lockdep, lock classes, lock ordering, ww_mutex and deadlock diagnosis in real driver call graphs.


## Latest verified masterclass checkpoint — 2026-12-09 12:19 IST

[Lesson 92 — Lockdep, Lock Classes, Lock Ordering, ww_mutex and Driver Deadlock Diagnosis](lessons/00-foundations/lesson-92-lockdep-lock-classes-lock-ordering-ww-mutex-deadlock-diagnosis.md) is latest sequential lesson on main. Interview bank extends through Question 1046. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Labs documented only; no lockdep reproduction, lockstat, kernel build, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

**Next:** Lesson 93 — RCU, refcounting and object lifetime across driver teardown, hot-unplug and asynchronous completion.

 
## Latest lesson — Lesson 93

[Lesson 93 — RCU, Refcounting and Object Lifetime Engineering](lessons/00-foundations/lesson-93-rcu-refcounting-object-lifetime-driver-teardown.md) is published. The interview bank now contains Questions 1–1056. Six learning paths and the dedicated driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).

## Latest sequential lesson — Lesson 94

[Lesson 94 — DMA Ownership, Cache Coherency, IOMMU Faults and Teardown](lessons/00-foundations/lesson-94-dma-ownership-cache-coherency-iommu-faults-and-teardown.md) is latest on main. Interview bank extends through Question 1066. Source baseline Linux v7.4-rc6. Covers DMA address spaces, coherent/streaming mapping, sync and direction, descriptor ordering, IOMMU faults, hardware quiescence and PCIe/audio/DSP integration. Labs documented only; no build, DMA API debug, IOMMU fault injection, KUnit, selftest, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — Lesson 95 (2026-12-09 15:13 IST)

[Lesson 95 — PCIe DMA Queues, MSI-X Completion, Reset Recovery and IOMMU Isolation](lessons/00-foundations/lesson-95-pcie-dma-queues-msix-reset-recovery-iommu-isolation.md) is latest on main. Interview bank extends through Question 1076. Source baseline Linux v7.4-rc6. Covers PCI probe/BAR/DMA setup, descriptor ownership, MSI-X topology, IOMMU requester attribution, AER/FLR/reset and DMA quiescence. Labs documented only; no build, QEMU, PCIe, IOMMU, KUnit, kselftest or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — Lesson 96 (2026-12-09 16:17 IST)

[Lesson 96 — PCIe Error Containment, AER, DPC, Surprise Removal and Recovery Orchestration](lessons/00-foundations/lesson-96-pcie-aer-dpc-surprise-removal-recovery-orchestration.md) is latest on main. Interview bank extends through Question 1086. Source baseline Linux v7.4-rc6. Covers AER severity, DPC containment, PCI error callbacks, surprise removal, reset scope, DMA quiescence and upper-layer recovery. Labs documented only; no build, QEMU, AER/DPC, FLR, hot-unplug, KUnit, kselftest or physical hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — Lesson 97 (2026-12-09 17:12 IST)

[Lesson 97 — PCIe Root Complex, Host Controller Drivers, Firmware Discovery and Error Ownership](lessons/00-foundations/lesson-97-pcie-root-complex-host-controller-firmware-first-aer.md) is latest on main. Interview bank extends through Question 1096. Source baseline Linux v7.4-rc6. Covers Host Bridge/Root Port/RCiEP topology, ACPI versus DT discovery, ECAM/`pci_ops`, outbound/inbound translation, host probe ordering, INTx/MSI domains, firmware-first/native AER/DPC ownership and host-bridge/ECAM lifetime. Labs documented only; no build, DT schema, QEMU, PCIe, MSI, IOMMU, KUnit, kselftest or physical hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.




## Latest sequential lesson — Lesson 98 (2026-12-09 18:18 IST)

[Lesson 98 — USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery](lessons/00-foundations/lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md) is latest on main. Interview bank extends through Question 1106 (10 new questions). Source baseline Linux v7.4-rc6. Covers USB core/HCD/xHCI architecture, command/transfer/event rings, TRB cycle-bit ownership, DMA ordering, URB lifecycle, interrupters, USB audio/isochronous transfers, controller reset, disconnect and runtime-PM teardown. Labs are documented only; no build, usbmon, controller, audio, role-switch or physical hardware validation claimed. Six learning paths and dedicated driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — Lesson 99 (2026-12-09 19:15 IST)

[Lesson 99 — USB Gadget Framework, UDC and DWC3 Dual-Role Lifecycle](lessons/00-foundations/lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md) is latest on main. Interview bank extends through Question 1116. Source baseline Linux v7.4-rc6. Covers configfs/composite gadget composition, UDC request ownership, EP0 control stages, DWC3 dual-role sequencing, PHY/clock/power integration and teardown/PM races. Labs documented only; no build, gadget bind, usbmon, role-switch, KUnit, kselftest or hardware validation claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Latest sequential lesson — Lesson 100 (2026-12-09 20:14 IST)

[Lesson 100 — USB Type-C, USB Power Delivery, UCSI, TCPM and Connector Policy](lessons/00-foundations/lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md) is latest on main. Interview bank extends through Question 1126. Source baseline Linux v7.4-rc6. Covers CC/orientation, independent power/data roles, PD contracts, TCPM/TCPCI versus UCSI ownership, Type-C class, mux/retimer, USB role switch, regulator/firmware integration, suspend/resume and command/notification lifetime. Labs documented only; no build, PD analyzer, TCPC, VBUS, role-swap, KUnit, kselftest or hardware validation claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — Lesson 101

[Lesson 101 — USB4/Thunderbolt Router Topology, Tunnels, NHI and Platform NHI](lessons/00-foundations/lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md) is the latest lesson. Interview bank: Questions 1–1136. The authoritative progress and upstream checkpoint are in [PROGRESS.md](PROGRESS.md) and [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md). The v4 platform-NHI series is proposed/review only. Labs are instructional; no build or hardware validation is claimed.


## Latest sequential lesson — Lesson 102 (2026-12-09 22:12 IST)

[Lesson 102 — USB4 Connection Manager: Router Discovery, Authorization, Control Transactions, Tunnel Allocation and Recovery](lessons/00-foundations/lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md). Interview bank extends through Question 1146. Source baseline Linux v7.4-rc6. Covers software CM versus ICM, topology reconciliation, identity/configuration, authorization, async transaction generations, tunnel path setup, PCIe adapter readiness and disconnect/reset recovery. UUID and platform-NHI series remain review-stage. Labs documented only; no build or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest checkpoint — 2026-12-09 23:19 IST

[Lesson 103 — USB4 Bandwidth Allocation, Tunnel Resource Arbitration and QoS](lessons/00-foundations/lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md) is the latest sequential lesson. Interview bank extends through Question 1156. Kernel.org snapshot: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261208. Labs are documented, not executed. Six learning paths and driver lifecycle/capstone remain active; see PROGRESS.md and UPSTREAM-TREND-WATCH.md.


## Latest sequential lesson — 2026-12-10 00:11 IST

[Lesson 104 — USB4/Thunderbolt Observability, Performance Characterization and Fault-Injection Validation](lessons/00-foundations/lesson-104-usb4-observability-performance-characterization-fault-injection.md) is latest on main. Interview bank extends through Question 1166. Source baseline Linux v7.4-rc6. Covers tracefs/ftrace discovery, dynamic debug, sysfs/debugfs boundaries, NHI/router/tunnel-to-application timelines, USB audio/NVMe correlation, statistical latency, hot-unplug/reset/PM races, KUnit/kselftest and safe fault injection. Labs documented only; no build, trace, benchmark, sanitizer or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).

**Next:** Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling, subject to fresh inspection.


## Current verified checkpoint — 2026-12-10 01:16 IST

[Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling](lessons/00-foundations/lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md) is the latest sequential lesson on `main`. The interview bank has been inspected through Question 1166 and extended with Questions 1167–1176. Six learning paths and the driver lifecycle/capstone track remain active. Labs are documented only; no kernel build, C execution, IOMMU security test or hardware validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Latest masterclass checkpoint — 2026-12-10 02:16 IST

[Lesson 106 — USB4/Thunderbolt Firmware Trust, NVM Update Integrity, Secure Boot and Recovery](masterclass/lessons/00-foundations/lesson-106-usb4-firmware-trust-nvm-update-integrity-secure-boot-recovery.md) is the latest sequential lesson on `main`. Interview bank now extends through Question 1186. Six learning paths and the driver lifecycle/capstone remain active. Official release/RC and linux-next status plus source-evidence classifications are recorded in [UPSTREAM-TREND-WATCH.md](masterclass/UPSTREAM-TREND-WATCH.md). Pinned v7.4-rc6 Thunderbolt sources were inspected; no firmware update, build, C lab, power-cut, recovery, KUnit, kselftest or physical hardware validation is claimed. See [progress](masterclass/PROGRESS.md), [curriculum](masterclass/CURRICULUM.md) and [driver engineering track](masterclass/DRIVER-ENGINEERING-TRACK.md).


## Latest masterclass checkpoint — 2026-12-10 03:18 IST

[Lesson 107 — Linux Firmware Architecture: remoteproc, RPMsg, Mailbox, SCMI and Secure Firmware Lifecycle](lessons/00-foundations/lesson-107-remoteproc-rpmsg-mailbox-scmi-firmware-ipc-lifecycle.md) is the latest sequential lesson on `main`. Interview bank extends through Question 1196. The lesson is source-driven with a C11 transaction-epoch lab; no kernel build, lab execution, remote processor boot, mailbox/RPMsg/SCMI transaction, DMA/audio or physical hardware validation is claimed. Upstream status and the no-material-delta comparison are recorded in [UPSTREAM-TREND-WATCH.md](UPSTREAM-TREND-WATCH.md). Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).



## Latest sequential checkpoint — 2026-12-10 04:14 IST

[Lesson 108 — DSP Firmware Crash Recovery, DMA Ownership and Audio Pipeline Restoration](lessons/00-foundations/lesson-108-dsp-firmware-crash-recovery-dma-ownership-audio-restoration.md) is the latest sequential lesson. The authoritative dated ledger at the end of [PROGRESS.md](PROGRESS.md) reconciles older stale summary lines. Interview bank now contains Questions 1–1206. Six learning paths and the driver lifecycle/capstone track remain active. Lesson 108 hardware and lab validation is explicitly outstanding.



 
## Latest authoritative lesson — 2026-12-10 05:19 IST

[Lesson 109 — Linux DMA API, DMAengine, Descriptor Rings, Coherency and IOMMU](lessons/00-foundations/lesson-109-linux-dma-api-dmaengine-descriptor-rings-coherency-iommu.md) is latest on main. Interview bank extends through Question 1216. The dated sequential ledger in PROGRESS.md is authoritative where historical summary counts are stale. Labs are instructional only; no compile, kernel build or DMA/IOMMU/audio hardware validation is claimed. Six learning paths and driver lifecycle/capstone remain active.


## Latest sequential lesson — 2026-12-10 06:10 IST

[Lesson 110 — DMAengine Provider Internals: Virtual Channels, Completion, Termination and Recovery](lessons/00-foundations/lesson-110-dmaengine-provider-internals-virtual-channels-irq-completion-termination.md) follows Lesson 109. Interview bank extends through Question 1226. Six learning paths and the driver lifecycle/capstone track remain active. The C11 lab is documented but not executed; no kernel, DMA hardware, KUnit or sanitizer validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Latest sequential lesson — 2026-12-10 07:16 IST

[Lesson 111 — DMAengine Provider Implementation: virt-dma, Descriptor Queues, Residue, Cyclic Callbacks and KUnit](lessons/00-foundations/lesson-111-dmaengine-virt-dma-provider-implementation.md) is latest on `main`. Interview bank extends through Question 1236. Source baseline Linux v7.4-rc6. Covers virt-dma helper roles, descriptor/cookie/hardware identity, prep/submit/issue/completion/reclaim, residue, cyclic periods, IRQ/terminate/reset races, PM, KUnit and DMAengine test-client validation. Labs documented only; no compile, kernel build, DMAengine test, KUnit or hardware validation claimed. Upstream checkpoint includes mainline workqueue, cgroup freezer, sched_ext, Xen and arm64 fixes; no newer DMAengine-specific merge was verified. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.



## Latest sequential lesson — 2026-12-10 08:18 IST

[Lesson 112 — DMAengine Provider Reliability, KUnit, Fault Injection and Trace-Based Validation](lessons/00-foundations/lesson-112-dmaengine-provider-reliability-testing-fault-injection-tracing.md) is latest on main. Interview bank extends through Question 1246. The lesson separates KUnit state logic, DMATEST, kselftest, fault injection and HIL evidence; includes trace-based latency/fairness methodology and failure-first reset/IRQ/PM/audio cases. All labs are instructional; no compile, test, trace, benchmark, sanitizer or hardware result is claimed. Source baseline Linux v7.4-rc6. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential lesson — 2026-12-10 09:19 IST

[Lesson 113 — DMA Performance Characterization and Multi-Client Bandwidth Arbitration](lessons/00-foundations/lesson-113-dma-performance-characterization-multi-client-bandwidth-arbitration.md) is latest on main. Interview bank extends through Question 1256. It separates throughput, queue wait, hardware service, IRQ/callback delay and cyclic jitter; compares arbitration designs and links DMAengine/interconnect/ftrace sources pinned to v7.4-rc6. Python labs are instructional only; no benchmark, trace, execution or hardware validation is claimed. Upstream checkpoint: no newly verified merge since 08:18; kernel.org release labels remain as recorded in UPSTREAM-TREND-WATCH.md. Six learning paths and driver lifecycle/capstone remain active.


## Latest sequential lesson — 2026-12-10 10:17 IST

[Lesson 114 — Linux Interconnect Framework: QoS Paths, Bandwidth Voting and Runtime-PM Coupling](lessons/00-foundations/lesson-114-linux-interconnect-framework-qos-bandwidth-voting-runtime-pm.md) is latest on `main`. Interview bank extends through Question 1266. Six learning paths and driver lifecycle/capstone remain active. The lesson uses v7.4-rc6 pinned sources; its Python model is instructional and was not executed. No kernel build, DT validation, KUnit, provider firmware, trace, benchmark or physical NoC/QoS validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Latest sequential lesson — 2026-12-10 11:18 IST

[Lesson 115 — CCF Provider Internals, Rate Negotiation and genpd Integration](lessons/00-foundations/lesson-115-common-clock-framework-provider-rate-negotiation-genpd-integration.md) is latest on main. Interview bank extends through Question 1276. It extends Lesson 18 consumer sequencing with provider clk_ops, shared PLL topology, rate propagation and callback context. Sources pinned to v7.4-rc6. Python lab is instructional and unexecuted; no kernel/provider/KUnit/clock/audio/PCIe/hardware validation claimed. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest masterclass lesson — 2026-12-10 12:15 IST

[Lesson 116 — Reset-controller Providers and genpd Internals](lessons/00-foundations/lesson-116-reset-controller-provider-genpd-internals-shared-domain-recovery.md) is latest on main. Interview bank extends through Question 1286. The lesson covers provider registration/translation, shared reset semantics, SRCU lifetime, genpd subdomains and DSP/DMA recovery. The C11 model and source labs are instructional and unexecuted; no kernel build, KUnit, PM, reset waveform or hardware validation is claimed. See PROGRESS.md and UPSTREAM-TREND-WATCH.md.


## Latest sequential masterclass lesson — 2026-12-10 13:19 IST

[Lesson 117 — Regulator Provider Internals: Voltage/Current Constraints, Coupling, Notifications and Fault Recovery](lessons/00-foundations/lesson-117-regulator-provider-internals-voltage-current-coupling-fault-recovery.md) is latest on `main`. Interview bank extends through Question 1296. This provider-side lesson builds on consumer power basics and the CCF/reset/genpd provider lessons. Sources are pinned to Linux v7.4-rc6. Python and source-inspection labs are instructional and were not executed; no kernel build, KUnit, PMIC, voltage, brownout or physical SoC validation is claimed. Six learning paths and the driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Latest sequential masterclass lesson — 2026-12-10 14:12 IST

[Lesson 118 — SCMI Performance Protocol Internals: OPP Mapping, Fast Channels, DVFS and Firmware Arbitration](lessons/00-foundations/lesson-118-scmi-performance-protocol-internals-opps-fastchannels-dvfs.md) is latest on main. Interview bank extends through Question 1306. This lesson advances beyond Lesson 107's SCMI overview into performance-domain discovery, OPP mapping, CPUFreq sharing, asynchronous requests, fast-channel limits and firmware notifications. Python/source/trace labs are instructional and were not executed. No kernel build, firmware, KUnit, CPUFreq, audio/DSP or physical hardware validation is claimed. Six learning paths and the driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential masterclass lesson — 2026-12-10 15:16 IST

[Lesson 119 — SCMI Transport Internals: Shared Memory, Mailbox Signaling, Timeouts and Recovery](lessons/00-foundations/lesson-119-scmi-transport-internals-shmem-mailbox-timeouts-recovery.md) is latest on `main`. Interview bank extends through Question 1316. It advances beyond Lesson 107's SCMI overview and Lesson 118's Performance protocol into transfer/token lifecycle, shared-memory ordering/coherency, mailbox signaling, timeout-versus-cancellation, late responses, firmware restart, backpressure and teardown. Labs are instructional and unexecuted; no kernel build, KUnit, sanitizer, firmware/transport, trace, DSP/audio or physical hardware validation is claimed. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver lifecycle/capstone](DRIVER-ENGINEERING-TRACK.md).


## Latest sequential masterclass lesson — 2026-12-10 16:11 IST

[Lesson 120 — SCMI Protocol Discovery, Notifications and Multi-Agent Event Semantics](lessons/00-foundations/lesson-120-scmi-protocol-discovery-notifications-multi-agent-events.md) is latest on `main`. Interview bank extends through Question 1326. It covers Base protocol/version/attribute/command discovery, notification subscription and rollback, callback context/lifetime, multi-agent requested/effective/limited state, event ordering/coalescing, firmware restart and DSP/audio thermal constraints. C11/source/trace labs are instructional and unexecuted; no kernel build, KUnit, sanitizers, firmware, trace or physical hardware validation is claimed. Upstream checkpoint: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209; no new post-15:16 SCMI/mainline delta established. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Latest sequential masterclass lesson — 2026-12-10 17:17 IST

[Lesson 121 — SCMI Sensor Protocol: Telemetry, Timestamping and Event-Driven Monitoring](lessons/00-foundations/lesson-121-scmi-sensor-protocol-telemetry-timestamping-event-driven-monitoring.md) is latest on main. Interview bank extends through Question 1336. It covers sensor descriptors/units/ranges, synchronous and asynchronous telemetry, timestamp clock domains, freshness, thermal policy integration, bounded queues, callback lifetime and firmware restart. C11/source labs are instructional and unexecuted; no kernel build, KUnit, firmware, thermal, trace, audio or physical sensor validation is claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest sequential masterclass lesson — 2026-12-10 18:14 IST

[Lesson 122 — Linux Thermal Framework Internals: Zones, Trips, Governors and Cooling Devices](lessons/00-foundations/lesson-122-linux-thermal-framework-zones-trips-governors-cooling-devices.md) is latest on main. Interview bank extends through Question 1346. The lesson connects SCMI sensor telemetry to thermal zones/trips, governors, thermal instances, cooling-device state and CPUFreq/devfreq providers; covers empty-trip safety, callback/work lifetime, event storms, actuator failure and DSP/audio/NoC validation. Labs are instructional and unexecuted; no kernel build, KUnit, kselftest, sanitizer, thermal calibration or physical hardware validation is claimed. Kernel.org checkpoint 18:14 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. See PROGRESS.md and UPSTREAM-TREND-WATCH.md. Six learning paths and driver lifecycle/capstone remain active.




## Latest sequential masterclass lesson — 2026-12-10 19:14 IST

[Lesson 123 — CPUFreq Cooling, Thermal Pressure and Scheduler Capacity](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md) is latest on main. Interview bank extends through Question 1356. It connects thermal cooling to shared CPUFreq policies, policy constraints, scheduler thermal pressure, frequency invariance, CPU hotplug and CPU/DSP/NoC deadline analysis. C capacity model and source labs are instructional and unexecuted; no kernel build, KUnit, hotplug stress, trace, benchmark, firmware/audio or physical hardware validation is claimed. Upstream checkpoint: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. See PROGRESS.md and UPSTREAM-TREND-WATCH.md. Six learning paths and driver lifecycle/capstone remain active.



## Latest sequential masterclass lesson — 2026-12-10 20:10 IST

[Lesson 124 — CPUFreq Driver Internals: Policy Lifecycle, Transitions and Recovery](lessons/00-foundations/lesson-124-cpufreq-driver-internals-transitions-policy-lifecycle.md) is latest on main. Interview bank extends through Question 1366. It covers governor/core/driver separation, per-policy lifecycle, target_index/fast_switch/adjust_perf/setpolicy contracts, OPP/clock/regulator and firmware sequencing, resume stale-cache recovery and teardown. C model and source inspection are instructional and unexecuted; no kernel build, KUnit, kselftest or hardware validation is claimed. Kernel.org checkpoint 20:10 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. See PROGRESS.md and UPSTREAM-TREND-WATCH.md. Six learning paths and driver lifecycle/capstone remain active.


## Current authoritative checkpoint — 2026-12-10 21:17 IST

[Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](masterclass/lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md) is the latest sequential lesson on main. Interview bank extends through Question 1376. Mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; latest listed linux-next next-20261209. Labs are documented but not executed. Six learning paths and the driver lifecycle/capstone remain active. See [progress](masterclass/PROGRESS.md), [curriculum](masterclass/CURRICULUM.md), [upstream trend watch](masterclass/UPSTREAM-TREND-WATCH.md) and [driver engineering track](masterclass/DRIVER-ENGINEERING-TRACK.md).



## Current authoritative checkpoint — 2026-12-10 22:18 IST

[Lesson 126 — CPU Scheduling Internals: Runqueues, Wakeups, Migration and Load Balancing](lessons/00-foundations/lesson-126-cpu-scheduling-runqueues-wakeups-migration-load-balancing.md) is the latest sequential lesson on main. Interview bank extends through Question 1386. Kernel.org status: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261209. The Dec 10 cgroup and sched_ext fixes are recorded as merged mainline; the Dec 6 scheduler affinity/hotplug fix is linked as prior checkpoint context. Lesson 126's userspace affinity lab is documented but unexecuted. Six learning paths and the driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream trend watch](UPSTREAM-TREND-WATCH.md) and [driver track](DRIVER-ENGINEERING-TRACK.md).


 
## Latest sequential masterclass lesson — 2026-12-10 23:18 IST

[Lesson 127 — Scheduler Domains, NUMA and Energy-Aware Scheduling](lessons/00-foundations/lesson-127-scheduler-domains-numa-energy-aware-scheduling.md) is latest on main. Interview bank extends through Question 1396. Covers scheduler topology, NUMA versus EM performance domains, EAS eligibility and wakeup placement, EM lifetime, schedutil assumptions, cpuset/hotplug races and CPU/DSP/DMA/NoC validation. Labs are instructional and unexecuted; no kernel build, KUnit, kselftest, power, trace, firmware or hardware validation is claimed. Upstream checkpoint 23:18 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, latest listed linux-next next-20261209; no material post-22:18 delta positively established. Six learning paths and driver lifecycle/capstone remain active. See [progress](PROGRESS.md), [curriculum](CURRICULUM.md), [upstream watch](UPSTREAM-TREND-WATCH.md) and [driver track](DRIVER-ENGINEERING-TRACK.md).


## Current verified checkpoint — 2026-12-11 00:11 IST

[Lesson 128 — NUMA Balancing, Memory Locality and Task/Page Migration](lessons/00-foundations/lesson-128-numa-balancing-memory-locality-task-page-migration.md) is the latest sequential lesson. Interview bank extends through Question 1406. Source baseline v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, latest listed linux-next next-20261209. Lesson labs are documented but not executed; no kernel build or NUMA/device hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md and UPSTREAM-TREND-WATCH.md.


## Current authoritative checkpoint — 2026-12-11 01:16 IST

[Lesson 129 — Memory Tiering, DAMON and Proactive Reclamation](lessons/00-foundations/lesson-129-memory-tiering-damon-proactive-reclaim.md) is the latest sequential lesson on main. Interview bank extends through Question 1416. Source baseline Linux v7.4-rc6. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261209. Lesson labs are instructional and unexecuted; no kernel build, DAMON activation, KUnit, kselftest or physical hardware validation is claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md and UPSTREAM-TREND-WATCH.md.


## Latest authoritative masterclass checkpoint — 2026-12-16 05:16 IST

[Lesson 130 — Memory Cgroups, PSI, Reclaim and OOM Management](lessons/00-foundations/lesson-130-memory-cgroups-psi-reclaim-oom-management.md) is the latest sequential lesson on main. Interview bank extends through Question 1426. Source baseline Linux v7.4-rc7. Kernel.org: mainline 7.4-rc7, stable 7.3.9, LTS 6.18.68/6.12.122/6.6.165/6.1.195, latest linux-next next-20261215. Labs are instructional and unexecuted; no kernel build, cgroup stress, OOM injection, PSI trigger, KUnit or device hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Latest completed checkpoint — 2026-12-23 05:48 IST

[Lesson 131 — GUP, FOLL_PIN, Long-Term Page Pins and DMA Lifetime](lessons/00-foundations/lesson-131-gup-foll-pin-longterm-dma-mm-notifiers.md) is the latest sequential lesson on main. Interview bank extends through Question 1436. Source baseline Linux v7.4; the v7.5 MM and IOMMUFD merge-window changes are separately classified in UPSTREAM-TREND-WATCH.md. The bounded mlock/VmLck observer compiled and ran on Linux 6.18.64 x86-64 with GCC 14.2.0; it does not test FOLL_PIN or DMA. No kernel build, GUP selftest, notifier, IOMMU, RDMA or physical hardware test is claimed. Six learning paths and driver lifecycle/capstone remain active. See PROGRESS.md, CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.
