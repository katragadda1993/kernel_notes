# Current authoritative status — 2026-12-09 15:13 IST 
 
- Sequential lesson ledger: **Lesson 95** is latest; next is Lesson 96. 
- Interview bank: **Questions 1–1076**.
- Six learning paths and dedicated driver lifecycle/capstone remain active.
- Older top-level summaries below are historical snapshots; use dated sequential entries at the end as authoritative.

---

# Current authoritative status — 2026-12-09 08:11 IST

- Sequential lesson ledger: **Lesson 88** is the latest published lesson; next is Lesson 89.
- Interview bank: **Questions 1–1006**; latest addition 997–1006.
- The dated lesson entries near the end of this file are the current sequential record. Older top-level checkpoint summaries below are historical snapshots and must not be used as the current lesson number.
- Six learning paths and the dedicated driver lifecycle/capstone track remain active.
- Latest lesson: [Lesson 88 — PMU counters and statistical benchmarking](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md).

---

## Checkpoint — 2026-12-06 17:10 IST

- Added Lesson 33: KVM, virtio/vhost, VFIO groups and iommufd, IOMMU isolation, SR-IOV, guest DMA, interrupts, migration boundaries and failure-first teardown.
- Added a deterministic C11 userspace lifecycle model. GCC strict-warning build/run passed 10 assertions; GCC AddressSanitizer + UndefinedBehaviorSanitizer build/run also passed 10 assertions.
- This is a userspace ownership/IOVA-gating model only. No KVM VM, vhost, VFIO assignment, IOMMU, SR-IOV, interrupt-remapping, migration, full kernel build, KUnit, QEMU or physical-device test was run.
- Interview bank extended with Questions 447–456; current total is 456, assuming existing continuous 1–446 remain unchanged.
- Next sequential lesson: Lesson 34 — Rust for Linux: ownership, pinning, synchronization, device drivers, bindings and C interoperability.

## Checkpoint — 2026-12-05 17:10 IST (repository reconciliation)

- Verified on `main`: Lesson 31 source and its validation log exist; Lesson 32 did not exist before this run. Created Lesson 32 DRM/KMS plus its userspace lab and validation record.
- The top-level progress summary and some historical “Next lesson” pointers in this file were stale/inconsistent with the actual lesson files and interview bank. Do not treat those older pointers as authoritative. The current sequential next topic is Lesson 33, recorded in the curriculum.
- Lesson 32 lab: GCC 14.2.0, strict C11 warnings; normal build/run and ASan/UBSan build/run both passed 12 assertions. This is a userspace lifecycle model only.
- Not performed: full kernel build, KUnit, kselftest, QEMU GPU/display, physical DRM/KMS, DMA/IOMMU, vblank IRQ or scanout validation.
- Current verified interview bank: 446 questions, 1–446 continuous numbering; questions 437–446 added with Lesson 32.
- Six learning paths and the dedicated driver lifecycle/capstone track are retained.

# Masterclass Progress

Last updated: 2026-12-03 10:13 IST

## Overall status

The foundation lessons now cover privilege/syscall entry, boot/initramfs, C/ELF/Kbuild fundamentals, source-tree/configuration/build workflow, module runtime/logging/teardown, allocation/GFP context, object lifetime, synchronization, task/process/scheduler, virtual memory/page faults, page cache/reclaim/swap/memory pressure/OOM, page allocator/PCP/SLUB/compaction, NUMA policy, memory hotplug, CMA and device DMA constraints, DMA API address domains, coherent/streaming ownership, SG mapping, IOMMU/SWIOTLB, DMAengine provider descriptors, virt-dma, cyclic audio residue and callback/termination lifetime, platform-device enumeration, OF/ACPI matching, MMIO resource mapping, supplier deferral and safe platform-driver unbind, IRQ-domain mapping, generic flow handlers, threaded IRQs, MSI/MSI-X, affinity, interrupt tracing and synchronized IRQ teardown, plus CCF clocks, regulator/reset ownership, runtime-PM usage/autosuspend, system sleep/wakeup, genpd and device-link ordering, PCI/PCIe Root Complex and endpoint roles, BDF/configuration space, BAR/resource assignment, MSI/MSI-X, MPS/MRRS, DMA/IOMMU/P2PDMA, AER/DPC and reset/recovery, USB 3.x/xHCI/URB and DMA-ring lifetime, and I2C/SMBus adapter/client transfers, repeated START, quirks, DMA-safe buffers, timeout and bus recovery, plus SPI controller/peripheral separation, CPOL/CPHA, CS/message semantics, controller callbacks, PIO/DMA, SPI-MEM, sub-byte packing and runtime-PM/teardown, plus I3C DAA/CCC/IBI/Hot-Join/HDR and ALSA PCM/ASoC DAI links, DMAengine cyclic PCM, DAPM, DPCM/DSP routing, clocking, XRUNs and audio teardown. A lesson is marked content-complete only when its source walkthrough, lab, debugging exercise, exercises, knowledge check and references are present. Lab validation is reported separately from content completeness.

## Lesson ledger

| Lesson | Stage | Topic | Content | Lab validation | Source baseline |
|---|---:|---|---|---|---|
| [01 — User/kernel boundary](lessons/00-foundations/lesson-01-user-kernel-boundary.md) | 0 | Privilege, syscalls, exceptions and IRQs | Complete | Built and ran on x86-64 with GCC; strace unavailable in the authoring environment; arm64 branch not cross-compiled | v7.4-rc4 |
| [02 — Linux boot and early initialization](lessons/00-foundations/lesson-02-linux-boot-and-early-init.md) | 0/1 | Firmware handoff, x86/arm64 entry, start_kernel, initcalls, initramfs and PID 1 | Complete | bash -n passed; BusyBox initramfs built; chroot self-test and gzip/cpio checks passed. CAP_MKNOD denied device-node creation; QEMU unavailable, so full kernel boot is unverified | v7.4-rc4 |
| [03 — C, ELF, linker and Kbuild](lessons/00-foundations/lesson-03-c-elf-kernel-build.md) | 0/1 | Kernel C types/annotations, layout, ELF sections/symbols/relocations, linker scripts, Kconfig/Kbuild and module build | Complete | x86-64 userspace lab built/run at -O0/-O2; readelf/objdump/nm inspected; external .ko built against 6.12.107 headers. Not loaded because host is 6.18.57; Sparse, full v7.4-rc4 build and arm64 build unverified | v7.4-rc4 |
| [04 — Source tree, configuration and reproducible builds](lessons/00-foundations/lesson-04-kernel-tree-config-reproducible-builds.md) | 1 | Source tree, MAINTAINERS, Kconfig, fragments, Kbuild outputs, architecture/toolchain selection and build provenance | Complete | bash -n passed; audit helper control flow tested against a minimal mock fixture. This is not a real Linux source-tree audit. Full v7.4-rc4 Kconfig merge/build, arm64 cross-build and QEMU boot not performed | v7.4-rc4 |
| [05 — Kernel runtime, modules, logging and safe teardown](lessons/00-foundations/lesson-05-kernel-runtime-modules-logging-debugging.md) | 2 | Module lifecycle, parameters, printk/pr_*/dev_*, dynamic debug, delayed work, error unwinding and safe unload | Complete | External module built against 6.12.107+deb13-amd64 headers; modinfo and readelf inspected. Not loaded because host runs 6.18.57. Runtime workqueue, dynamic debug, init-failure injection, Sparse, v7.4-rc4 build, arm64 and hardware remain unverified | v7.4-rc4 |

| [06 — Memory allocation and GFP context](lessons/00-foundations/lesson-06-memory-allocation-gfp.md) | 2/3 | kmalloc family, vmalloc/kvmalloc, kmem_cache, buddy/SLUB overview, GFP context, DMA distinction and memory observability | Complete | Module compiled, modpost/link passed against 6.12.107+deb13-amd64; modinfo/readelf inspected. Read-only memory-observe.sh passed syntax and ran on 6.18.57. Module not loaded because headers do not match host; runtime GFP/timer/workqueue, memory pressure/fault injection, Sparse, v7.4-rc4, arm64 and hardware remain unverified | v7.4-rc4 |
| [07 — Kernel object lifetime, references and error unwinding](lessons/00-foundations/lesson-07-object-lifetime-references-error-unwinding.md) | 2/4 | ERR_PTR, refcount_t/kref, device/kobject refs, devres, RCU, async callback lifetime and probe/remove unwind | Complete | External module compiled, modpost/link passed against 6.12.107+deb13-amd64; modinfo/readelf inspected. Not loaded because host runs 6.18.57. Runtime cancellation, failed-init injection, KASAN/KCSAN, lockdep, Sparse, arm64 and hardware remain unverified | v7.4-rc4 |
| [08 — Execution contexts and synchronization](lessons/00-foundations/lesson-08-execution-contexts-synchronization.md) | 3 | Process/hard-IRQ/threaded-IRQ/softirq/workqueue contexts; mutex, spinlock/raw_spinlock, IRQ/BH exclusion, wait queues, completions, PREEMPT_RT and memory ordering | Complete | External module compiled, MODPOST/link passed with W=1 against 6.12.107+deb13-amd64; modinfo/readelf inspected. Not loaded because host runs 6.18.57. Runtime wakeup/cancellation, lockdep, sanitizers, Sparse, PREEMPT_RT, arm64 and hardware remain unverified | v7.4-rc4 |
| [09 — Task state, process creation and scheduler fundamentals](lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals.md) | 3 | task_struct, PID/TID/TGID, task/exit states, fork/clone/clone3, TASK_NEW, wakeup, per-CPU runqueues, scheduling classes, EEVDF and context switching | Complete | Userspace lab built with GCC 14.2.0 using -O2 -g -Wall -Wextra -Werror -pthread; six consecutive runs passed and observed S/Z states, COW/MAP_SHARED and pthread TGID/TID. perf, trace-cmd, bpftrace, strace and scheduler tracefs events unavailable, so kernel scheduler trace was not run | v7.4-rc4 |
| [10 — Virtual memory, address spaces, page tables and page faults](lessons/00-foundations/lesson-10-virtual-memory-address-spaces-page-tables-page-faults.md) | 3 | mm_struct, VMAs/Maple Tree, page-table hierarchy, TLB, x86/arm64 fault paths, demand-zero, COW, mprotect/munmap and CPU-MMU versus IOMMU | Complete | Userspace mmap/mincore/getrusage/fork-COW/mprotect lab built with GCC 14.2.0 and passed six consecutive runs on Linux 6.18.57 x86-64. Observed 0/2048 resident immediately after mmap, 2048/2048 after write-touch, 2048 minor-fault delta and child COW delta 1. No kernel PTE inspection or major file-backed I/O test is claimed | v7.4-rc4 |
| [11 — Page cache, reclaim, swap, memory pressure and OOM](lessons/00-foundations/lesson-11-page-cache-reclaim-swap-memory-pressure-oom.md) | 3/13 | address_space/XArray, folios, dirty/writeback, readahead, kswapd/direct reclaim, workingset/MGLRU, swap/zswap/zram, memcg, PSI and OOM | Complete | GCC 14.2.0 userspace observer passed six 16 MiB runs on Linux 6.18.57 x86-64; observed anon/file residency and DONTNEED behavior. No real pressure, swap, PSI, memcg OOM or hardware test | v7.4-rc4 |
| [12 — Page allocator, buddy, PCP, SLUB and compaction](lessons/00-foundations/lesson-12-page-allocator-internals-buddy-pcp-slub-compaction.md) | 3/13 | Nodes/zones, allocation orders, migration types, buddy split/coalesce, PCP lists, SLUB sheaves/barn, slow path, compaction and DMA memory choices | Complete | GCC 14.2.0 C model built with -Wall -Wextra -Werror and passed six runs. Python 3.13 observer passed syntax/JSON validation and parsed 3 zones plus 12 slab caches on Linux 6.18.57 x86-64. No real high-order allocation, pressure, compaction, SLUB debug, CMA or hardware DMA test | v7.4-rc4 |
| [13 — NUMA, memory policy, hotplug, CMA and DMA constraints](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints.md) | 3/13 | NUMA nodes/distances, task/VMA policies, cpuset precedence, memory add/online/offline/remove, ZONE_MOVABLE/pinning, CMA/MIGRATE_CMA, reserved memory, DMA masks, segment constraints and IOMMU/SG | Complete | GCC 14.2.0 C probe built with -Wall -Wextra -Werror; mbind to node 0 succeeded before first-touch and numa_maps reported N0=2048. Python topology observer and DMA model passed; see Lesson 13 detail. No multi-node, hotplug, CMA allocation or hardware DMA test | v7.4-rc4 |

| [14 — DMA API and IOMMU](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md) | 6 | DMA address domains, masks, coherent/streaming mappings, cache sync/barriers, SG mapped/original nents, IOMMU/IOVA, SWIOTLB, DMAengine client/cyclic/termination | Complete | GCC 14.2.0 C userspace model built with -Wall -Wextra -Werror; six consecutive runs passed. Demonstrated five input SG entries to three synthetic IOVA segments, 32-bit mask reachability, boundary rejection and ownership transitions. No real DMA/IOMMU/SWIOTLB/DMAengine hardware test | v7.4-rc5 |
| [15 — DMAengine provider, virt-dma, cyclic and audio PCM](lessons/00-foundations/lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md) | 6 | Provider registration/capabilities, descriptor lifecycle, virt-dma queues/cookies, IRQ callbacks, residue, cyclic DMA, ALSA PCM pointer and safe termination | Complete | GCC 14.2.0 C userspace provider-state model built with -Wall -Wextra -Werror; six tests passed and executable passed six consecutive runs. No kernel provider, real IRQ/virt-dma, DMA hardware, ALSA or IOMMU test | v7.4-rc5 |
| [16 — Platform driver model, Device Tree/ACPI, MMIO and probe deferral](lessons/00-foundations/lesson-16-platform-driver-device-tree-acpi-mmio-probe-deferral.md) | 4/5 | Platform-device enumeration and matching, OF/ACPI resources, managed MMIO, clocks/resets/PM domains, -EPROBE_DEFER, device links and remove lifetime | Complete | External module built with W=1 against 6.12.107+deb13-amd64 headers using GCC 14.2.0; MODPOST/link passed; modinfo confirmed OF/ACPI aliases and readelf confirmed ELF64 x86-64 ET_REL. Not loaded on Linux 6.18.64 because build headers differ. DTS not compiled/schema-checked (dtc/dt-schema unavailable); Sparse, v7.4-rc5 build, arm64 and hardware remain unverified | v7.4-rc5 |
| [17 — Interrupt subsystem: IRQ domains, threaded IRQs, MSI/MSI-X and teardown](lessons/00-foundations/lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md) | 5/6 | hwirq/virq, hierarchical irq_domain, irq_chip, generic flow handlers, shared/threaded IRQs, IRQF_ONESHOT, MSI/MSI-X vector allocation, affinity, tracing and safe teardown | Complete | GCC 14.2.0 external module built with W=1 against 6.12.107+deb13-amd64 headers on Linux 6.18.64; MODPOST/link passed; modinfo/readelf verified OF alias and ELF64 x86-64 ET_REL. Module not loaded because headers differ from running host. Deterministic C model passed six checks and six consecutive runs; read-only IRQ observer passed sh -n and ran, showing host PCI-MSIX entries. No real irqdomain, irqchip, MSI-X, CPU-affinity, PREEMPT_RT, arm64 or hardware test | v7.4-rc5 |
| [18 — Clocks, resets, regulators, runtime PM and system sleep](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md) | 8/driver lifecycle | CCF prepare/enable and rate changes, regulator constraints/shared rails, reset ownership, genpd/device links, runtime-PM usage/autosuspend, system sleep/wakeup and SoC power sequencing | Complete | GCC 14.2.0 userspace power-sequence model passed 17 assertions and six additional consecutive runs. External platform module compiled with W=1 against 6.12.107+deb13-amd64 headers; MODPOST/link, modinfo and readelf passed. Module not loaded on Linux 6.18.64 because headers differ. Observer passed sh -n but was not run against a selected device. No runtime callbacks, clock/regulator/reset/genpd, system-sleep, wake IRQ, DMA, audio, PCIe, arm64, Sparse, lockdep or hardware test | v7.4-rc5 |

| [19 — PCI/PCIe architecture, enumeration, configuration space, BARs, AER and recovery](lessons/00-foundations/lesson-19-pci-pcie-architecture-enumeration-config-bars-aer-recovery.md) | 6 | Host bridge/Root Complex, BDF/configuration space, bus scanning, BAR/resource assignment, MSI/MSI-X, MPS/MRRS, DMA/IOMMU/P2PDMA, AER/DPC, reset and link recovery | Complete | GCC 14.2.0 C model and read-only sysfs observer built with -Wall -Wextra -Werror; six consecutive runs passed; ASan/UBSan model run and GCC -fanalyzer observer build passed. Host exposed four PCI sysfs entries but only 64-byte config reads, no PCIe/AER extended capabilities or link attributes. No physical PCIe, AER, reset, DMA, IOMMU or hardware test | v7.4-rc5 |
| [20 — USB 3.x, xHCI, URBs, endpoints, DMA rings and teardown](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md) | 6 | USB enumeration/interface binding, descriptors, URB lifecycle/anchors, xHCI command/transfer/event rings, TRB cycle bits, DMA, isochronous audio, runtime PM and disconnect teardown | Complete | GCC 14.2.0 userspace URB/ring model: six tests and six additional runs passed; ASan/UBSan passed. External module compiled with W=1 against 6.12.107 headers but was not loaded on 6.18.64 host. No physical USB/xHCI/audio or suspend/resume hardware test | v7.4-rc5 |
| [21 — I2C/SMBus adapter/client drivers, transfers, DMA and recovery](lessons/00-foundations/lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md) | 6 | I2C electrical/protocol model, adapter/client enumeration, raw combined transfers, SMBus emulation, quirks, timeout/retry, bus recovery, DMA-safe buffers, IOMMU mapping device and PM/lifetime | Complete | GCC 14.2.0 userspace model: seven checks, six additional runs and ASan/UBSan passed. No kernel module, physical I2C adapter, bus waveform, DMA/IOMMU, recovery or PM hardware test | v7.4-rc5 |
| [22 — SPI controller/peripheral, SPI-MEM, DMA, CS, modes and runtime PM](lessons/00-foundations/lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md) | 7 | Controller/client model, CPOL/CPHA, message atomicity, transfer callbacks, FIFO/PIO/DMA, per-channel IOMMU mapping, sub-byte words, SPI-MEM/SPI-NOR, runtime PM and teardown | Complete | GCC 14.2.0 C11 model: ten assertions and six additional consecutive runs passed; ASan/UBSan passed. External SPI client module compiled with Kbuild W=1, MODPOST/link, modinfo and readelf against 6.12.107+deb13-amd64 headers; not loaded on 6.18.64 host. No SPI sysfs bus or physical controller/target was exposed; no waveform, DMA/IOMMU, flash/audio, PM, DT schema, arm64 or full v7.4-rc5 build | v7.4-rc5 |

## Coverage notes

- Stage 0 items 1–2 are introduced by Lesson 01.
- Lesson 02 covers Stage 0 boot flow and the boot/initramfs/root-filesystem topics in Stage 1.
- x86-64 and arm64 boot paths are source-reviewed at the same v7.4-rc4 tag.
- Lesson 03's userspace ELF lab was compiled and executed at -O0 and -O2 with GCC 14.2.0; both produced the expected output. readelf, objdump and nm inspection confirmed the ELF64 relocatable object, custom section, symbols and relocations.
- The external hello module compiled against Debian kernel headers 6.12.107+deb13-amd64. The running host kernel was 6.18.57, so the .ko was inspected but intentionally not loaded. This is not a v7.4-rc4 kernel build.
- The BusyBox initramfs lab was built in the authoring container. Its /init self-test ran inside chroot, and gzip integrity plus cpio archive listing passed.
- The container denied CAP_MKNOD, so /dev/console and /dev/null could not be created. QEMU is not installed; a full kernel boot was not attempted.
- Lesson 04's audit helper passed bash -n and was executed against a deliberately minimal mock source/output fixture. It reported the fixture's mock version/config as expected. The fixture does not validate actual kernel Kconfig/Kbuild behavior.
- The authoring environment has kernel headers (6.12.107/6.12.63) but no full kernel source checkout. No real v7.4-rc4 defconfig/fragment merge, full kernel build, arm64 cross-build or QEMU boot was performed.
- Lesson 05's external module built successfully with Kbuild against /usr/src/linux-headers-6.12.107+deb13-amd64. modinfo showed all three parameter definitions and the 6.12.107 vermagic. readelf showed .init.text, .exit.text, .modinfo and __param. The running host is 6.18.57, so insertion/removal was deliberately not attempted. Runtime workqueue behavior, dynamic-debug control and injected init failure remain unverified.
- Lesson 06's allocation module compiled and linked successfully against 6.12.107+deb13-amd64 headers. modinfo confirmed the module description, GPL license, parameters and 6.12.107 vermagic; readelf identified an ELF64 x86-64 relocatable object. The module was not loaded because the running host is 6.18.57. The read-only memory-observe.sh passed syntax validation and ran on 6.18.57, reading available /proc and /sys allocator snapshots. No memory-pressure/fault-injection or runtime timer/workqueue allocation result is claimed.
- Lesson 07's kref/delayed-work module compiled, completed modpost and linked against 6.12.107+deb13-amd64 headers. modinfo confirmed its parameters and vermagic; readelf confirmed an ELF64 x86-64 relocatable module. It was not loaded because the running host is 6.18.57. Runtime cancellation, failed-init path, refcount debugging, KASAN/KCSAN, lockdep, Sparse, arm64 and real hardware are unverified.
- Sparse is not installed. No full v7.4-rc4 build, arm64 cross-build, QEMU boot or hardware validation is claimed.
- Lesson 08 lab build: make -C /tmp/lesson08 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 W=1. Kbuild compile, MODPOST and link passed; modinfo/readelf inspection passed. Running host is 6.18.57, so module insertion was not attempted. The lab does not register a real IRQ; hard-IRQ and PREEMPT_RT behavior are source/theory only.

## Lesson 17 lab validation detail

- Build command: `make clean all check` with `KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64`.
- Compiler: GCC 14.2.0. Host: Linux 6.18.64 x86-64. Build headers: 6.12.107+deb13-amd64.
- External module build used W=1; compile, MODPOST and link passed. modinfo confirmed GPL license, fictional OF alias and 6.12.107 vermagic; readelf identified ELF64 x86-64 ET_REL.
- The module was not loaded because the build headers do not match the running host kernel. Register offsets and compatible string are fictional.
- The deterministic userspace C state model passed six checks and six consecutive runs: shared IRQ not-ours path, oneshot masking, latched event drain, no source re-enable during teardown and independent vector state.
- The read-only IRQ observer passed `sh -n` and ran on Linux 6.18.64, reading /proc/interrupts, /proc/softirqs and IRQ affinity lists. The observed PCI-MSIX lines belonged to host virtio devices, not the lab module.
- No actual IRQ delivery, irqdomain allocation, irqchip, MSI/MSI-X, affinity change, PREEMPT_RT, arm64, full v7.4-rc5 build or hardware test was performed.

## Definition of done

- Lesson and code are committed to main.
- Source links are pinned to a kernel tag or commit.
- Lab commands and expected output are documented.
- Any execution that was not performed is explicitly marked unverified.
- At least 10 non-duplicate interview questions are added for every full lesson.
- Upstream status and trend checkpoints are dated and distinguish merged code from proposals.

## Lesson 05 runtime validation detail

- Build command: make KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 clean all.
- Result: Kbuild compile, modpost and link succeeded. modinfo confirmed lesson05_runtime, version 1.0, parameter descriptions and vermagic 6.12.107+deb13-amd64.
- readelf -S confirmed .init.text, .exit.text, .modinfo and __param sections.
- The host kernel is 6.18.57, so the module was not loaded. No runtime log, dynamic-debug, workqueue cancellation or injected-init-failure result is claimed.

## Lesson 06 allocation validation detail

- Build command: make -C /tmp/lesson06 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 clean all.
- Result: Kbuild compiled lesson06_alloc.o, completed modpost and linked lesson06_alloc.ko.
- modinfo confirmed the module name, GPL license, description, parameters and 6.12.107 vermagic.
- readelf -h identified an ELF64 little-endian x86-64 relocatable module.
- memory-observe.sh passed shell syntax validation and ran on the 6.18.57 host, reading memory/buddy/slab snapshots.
- Module insertion was not attempted because the host is 6.18.57 while the module was built against 6.12.107 headers. No runtime allocation, GFP context, timer/workqueue, pressure, failure-injection, Sparse, v7.4-rc4, arm64 or hardware test is claimed.

## Lesson 07 lab validation detail

- Build command: `make -C /tmp/lesson07 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 clean all`.
- Result: Kbuild compiled lesson07_lifetime.o, completed modpost and linked lesson07_lifetime.ko.
- modinfo confirmed GPL license, module description, delay_ms/fail_after_queue parameters and 6.12.107+deb13-amd64 vermagic.
- readelf -h identified an ELF64 little-endian x86-64 relocatable module.
- Running host is 6.18.57. Module insertion was deliberately not attempted because the module was built against 6.12.107 headers.
- No runtime callback/cancellation, failed-init injection, refcount underflow/use-after-free, KASAN/KCSAN, lockdep, Sparse, arm64 or hardware result is claimed.

## Lesson 08 lab validation detail

- Build command: make -C /tmp/lesson08 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 W=1.
- Result: Kbuild compiled lesson08_sync.o, completed MODPOST and linked lesson08_sync.ko; no compiler warning appeared in the captured W=1 output.
- modinfo confirmed module metadata, parameters and 6.12.107+deb13-amd64 vermagic.
- readelf -h identified an ELF64 little-endian x86-64 relocatable module.
- Running host is 6.18.57. The module was not loaded because the build headers do not match the running kernel.
- No runtime wakeup/cancellation, lockdep, KASAN/KCSAN, Sparse, PREEMPT_RT, arm64 or hardware result is claimed.

## Lesson 09 lab validation detail

- Build command: make clean all in the Lesson 09 lab directory.
- Compiler: GCC 14.2.0; flags -O2 -g -Wall -Wextra -Werror -pthread.
- Result: build passed; six consecutive executions reached PASS.
- Each run asserted that the child was observed in /proc state S while blocked and Z after exit but before waitpid reaped it.
- COW private variable, MAP_SHARED visibility, waitpid reaping and pthread TGID/TID behavior were observed.
- Host kernel: 6.18.57, x86-64.
- perf, trace-cmd, bpftrace, strace and mounted scheduler tracefs events were unavailable; no kernel scheduler trace or wake-to-run measurement is claimed.
- This is a userspace semantic lab; no kernel module, full v7.4-rc4 build, arm64 test or hardware scheduler test was performed.

## Lesson 10 lab validation detail

- Build command: `make clean all` in the Lesson 10 lab directory.
- Compiler: GCC 14.2.0; flags -O2 -g -Wall -Wextra -Werror -std=c11.
- Host: Linux 6.18.57 x86-64; runtime page size 4096 bytes.
- Result: build passed; six consecutive executions reached PASS.
- Observed immediately after mmap(): mincore reported 0/2048 pages resident.
- After writing one byte per page: mincore reported 2048/2048 resident and getrusage minor-fault delta was 2048 in the captured runs.
- After fork(), the child write reported one minor fault in the captured runs; the parent retained its original byte, demonstrating MAP_PRIVATE COW isolation.
- mprotect() changed the second page to read-only; the lab performed a read only and did not intentionally trigger SIGSEGV.
- mincore() reports residency, not exact PTE contents or PFNs. getrusage() is process fault accounting and can vary across systems.
- No kernel page-table walk, major file-backed fault, swap-in, THP, arm64, full v7.4-rc4 build or hardware test was performed.

## Lesson 11 lab validation detail

- Build command: make clean all in the Lesson 11 lab directory.
- Compiler: GCC 14.2.0; flags -O2 -g -Wall -Wextra -Werror -std=c11.
- Host: Linux 6.18.57 x86-64; base page size 4096 bytes; temporary file on overlayfs.
- Result: build passed; six consecutive 16 MiB runs completed successfully.
- Each run observed 4096/4096 anonymous pages resident and 4096/4096 file-cache pages resident after touching one byte per page.
- The captured run showed 4367 minor faults and zero major faults. After unmapping and issuing POSIX_FADV_DONTNEED, mincore observed 0/4096 file pages resident in this container.
- POSIX_FADV_DONTNEED is advisory and mincore is a residency snapshot; these are not portable eviction guarantees or PFN/PTE inspection.
- The container had no swap and /proc/pressure/memory was unavailable. No intentional global memory pressure, swap-out/in, memcg OOM, PSI stall, kernel reclaim trace, KASAN/lockdep, arm64 or hardware validation was performed.
- The lab reads cgroup v2 files when available but does not modify cgroup limits or VM sysctls.

## Lesson 12 lab validation detail

- Build: gcc -O2 -g -Wall -Wextra -Werror -std=c11 -o buddy_model buddy_model.c.
- Host: Linux 6.18.57 x86-64; GCC 14.2.0; Python 3.13.0; runtime page size 4096 bytes.
- C buddy model passed six consecutive executions. It demonstrated 32 pages free with largest block order 0, so order-3 failed; after freeing the remaining pages, coalescing restored order 6 and order-3 succeeded.
- Python syntax compilation passed. Observer emitted valid JSON and parsed 3 node-0 zones plus 12 slab caches.
- /proc/pagetypeinfo and /proc/zoneinfo were available; /proc/allocinfo and page-owner debugfs stacks were unavailable.
- The C model is educational only; it does not implement Linux's buddy allocator. The observer is a non-atomic read-only snapshot.
- No real high-order kernel allocation under pressure, compaction, SLUB debugging, page-owner instrumentation, CMA, NUMA hardware, DMA hardware, arm64 or full v7.4-rc4 build was performed.

## Lesson 13 lab validation detail

- Build: make clean all in the Lesson 13 lab directory.
- Compiler/runtime: GCC 14.2.0, Python 3.13.5; Linux 6.18.57 x86-64; 4 KiB pages.
- C flags: -O2 -g -Wall -Wextra -Werror -std=c11.
- Result: C NUMA policy probe built and ran. mbind(MPOL_BIND) to online node 0 succeeded before first touch; the 8 MiB mapping touched 2,048 pages and /proc/self/numa_maps reported bind:0 and N0=2048.
- Read-only topology observer parsed one online node (node 0), CPU list 0-4, distance 10, 48 memory blocks and memory block size 8,000,000 bytes on this host. Sample memory blocks included valid_zones=none and DMA32.
- The host did not expose CmaTotal/CmaFree in /proc/meminfo or CMA debugfs areas. No CMA allocation was attempted.
- DMA model accepted a 256 KiB range below the 32-bit mask, rejected a range beginning at 4 GiB, and split the valid range into four 64 KiB segments under a modeled 64 KiB boundary and 128 KiB maximum segment size.
- make check passed; Python syntax compilation passed; topology observer output parsed as valid JSON.
- The topology observer is read-only. The DMA model is educational and does not invoke the kernel DMA API.
- No multiple-node test, automatic NUMA migration test, memory hot-add/offline/remove, actual CMA allocation, IOMMU/SWIOTLB, DMA hardware, non-coherent cache, arm64 or full v7.4-rc4 kernel build was performed. Hotplug sysfs writes were deliberately not attempted.

## Lesson 14 lab validation detail

- Build command: make clean all check in the Lesson 14 lab directory.
- Compiler: GCC 14.2.0; flags -O2 -g -Wall -Wextra -Werror -std=c11.
- Host: Linux 6.18.57 x86-64.
- Result: C userspace model built and passed six consecutive runs.
- The model started with five SG entries backed by illustrative physical addresses above 4 GiB and produced three synthetic low IOVAs. It verified a 32-bit DMA mask can accept the synthetic IOVA while rejecting the physical address, checked a modeled 64 KiB boundary and rejected mapped_nents as the unmap count.
- The ownership model exercised DEVICE -> CPU -> DEVICE -> CPU -> UNMAPPED for a reusable DMA_FROM_DEVICE mapping.
- This is an educational model only. It does not invoke dma_map_sg(), program an IOMMU, exercise cache maintenance/barriers, SWIOTLB, DMAengine, interrupts or hardware.
- No kernel module, full v7.4-rc5 build, arm64, non-coherent board, PCIe/audio DMA or real IOMMU fault test was performed.

## Lesson 15 lab validation detail

- Build command: make clean all check in the Lesson 15 lab directory.
- Compiler: GCC 14.2.0; flags -O2 -g -Wall -Wextra -Werror -std=c11.
- Host: Linux 6.18.57 x86-64.
- Result: deterministic C userspace provider-state model built successfully and passed all six tests; the executable also passed six consecutive runs.
- The model checked active and queued cookie residue, completion/queue advancement, cyclic whole-buffer residue wrap (12 KiB, 8 KiB, 4 KiB, 16 KiB, ...), invalid period geometry, termination callback suppression and descriptor-ring capacity.
- The model does not include kernel headers or call DMAengine/virt-dma. It does not test locks, IRQs, real descriptor memory, DMA hardware, IOMMU, ALSA, runtime PM or provider remove.
- No full v7.4-rc5 build, arm64 build, Sparse, lockdep, KUnit or hardware audio/PCIe DMA test was performed.

## Next lesson

Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown.

## Lesson 16 lab validation detail

- Build command: `make -C /usr/src/linux-headers-6.12.107+deb13-amd64 M=/tmp/lesson16 W=1 modules`.
- Compiler: GCC 14.2.0. Host: Linux 6.18.64 x86-64. Build headers: 6.12.107+deb13-amd64.
- Kbuild compile, MODPOST and module link passed; no warning appeared in the captured W=1 output.
- modinfo confirmed GPL license, description, OF alias example,lesson16-platform-demo, ACPI alias EXM0001 and 6.12.107 vermagic.
- readelf identified ELF64, x86-64, relocatable object.
- Module was not loaded because host kernel 6.18.64 does not match the 6.12.107 build headers; firmware identifiers/register layout are fictional.
- The example DTS is schematic and was not compiled or schema-validated because dtc/dt-schema were unavailable. Sparse was unavailable.
- No runtime probe, resource mapping, MMIO read, clock/reset, IRQ, PM, DMA, arm64, v7.4-rc5 full build or hardware test is claimed.

## Lesson 18 lab validation detail

- Build command: make KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 all check.
- Host: Linux 6.18.64 x86-64. Compiler: GCC 14.2.0. Build headers: 6.12.107+deb13-amd64.
- The userspace C model compiled with -O2 -g -Wall -Wextra -Werror -std=c11, passed 17 assertions and printed SUMMARY: 0 failure(s). Six additional consecutive executions also passed.
- The model covers supplier reference accounting, regulator/clock/reset sequencing, failure unwind at four resume stages, multiple usage references, autosuspend, active-DMA gating, system suspend and an independent wake IRQ.
- The external platform module compiled with Kbuild W=1, completed MODPOST and linked. modinfo confirmed GPL license, fictional OF alias and 6.12.107 vermagic; readelf identified ELF64 x86-64 ET_REL.
- runtime_pm_observer.sh passed sh -n. It was not run against a selected device.
- The module was not loaded because build headers do not match the running 6.18.64 kernel. The compatible string/register semantics are fictional.
- No real PM callback, clock, regulator, reset controller, genpd, system sleep, wake IRQ, DMA, firmware IPC, audio, PCIe, arm64, Sparse, lockdep, KASAN/KCSAN or full v7.4-rc5 build was performed.

## Lesson 19 lab validation detail

- Host: Linux 6.18.64 x86-64; compiler: GCC 14.2.0.
- make clean all check built both C programs with -O2 -g -Wall -Wextra -Werror -std=c11.
- The deterministic model passed BDF range checks, illustrative 32-bit/64-bit BAR mask arithmetic, MPS path minimum and Gen3 x4 encoded throughput.
- Six consecutive executions of the model plus read-only sysfs observer passed.
- The model also passed an AddressSanitizer/UndefinedBehaviorSanitizer run; the observer compiled with GCC -fanalyzer without diagnostics.
- The observer inspected four host PCI entries. The environment exposed virtio-pci functions and only 64-byte configuration reads; PCIe/AER capabilities and link speed/width attributes were unavailable. This is an environment limitation, not a physical-link result.
- No config writes, BAR sizing writes, BAR mappings, resets, link retraining, AER injection, physical PCIe/NVMe/DSP/FPGA, DMA, IOMMU or P2PDMA test was performed. No full v7.4-rc5 build or arm64 build was performed.

## Lesson 20 — USB 3.x, xHCI, URBs, DMA rings, runtime PM and teardown

**Status:** completed and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md)  
**Lab:** [lesson-20-usb-lab](lessons/00-foundations/lesson-20-usb-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected usbcore URB submission/cancel/giveback, hub enumeration, xHCI PCI probe/PM, xHCI run/stop, transfer enqueue/dequeue, ring allocation, event dispatch and TRB publication ordering.
- Coverage: USB topology and descriptors, interface-driver binding, control/bulk/interrupt/isochronous transfers, URB ownership and anchors, xHCI command/transfer/event rings, Link TRBs/cycle bits, DMA/cache ownership, runtime PM, USB Audio/DSP integration, disconnect and teardown.
- Interview bank: added questions 317–326 (four fundamentals, three source/API, two debugging and one staff-level architecture/design scenario).
- Userspace model: GCC 14.2.0, -O2 -g -Wall -Wextra -Werror -std=c11; six tests passed and six additional consecutive executions passed.
- Sanitizers: ASan/UBSan run passed with leak detection enabled.
- External USB interface module: Kbuild W=1 compile, MODPOST and link passed against 6.12.107 headers. It was not loaded because the running host kernel is 6.18.64.
- Observer: shell syntax passed and runtime observer ran; USB sysfs, debugfs usbmon and xHCI tracepoints were unavailable.
- No physical USB transfer, xHCI hardware, USB Audio stream, disconnect fault injection, runtime PM/S4, arm64 or full v7.4-rc5 kernel build was performed.

## Lesson 21 — I2C/SMBus adapter/client drivers, transfers, DMA and recovery

**Status:** content-complete and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md](lessons/00-foundations/lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md)  
**Lab:** [lesson-21-i2c-lab](lessons/00-foundations/lesson-21-i2c-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected I2C public structures, core transfer/registration/recovery, SMBus emulation, i.MX and DesignWare controller paths, fault-code documentation and I2C v7.4 pull messages.
- Coverage: open-drain electrical model, START/repeated START/STOP/ACK/NACK, arbitration and stretching, 7-bit/10-bit addressing, adapter/client split, DT enumeration, muxes, raw I2C versus SMBus, functionality/quirks, transfer return semantics, dynamic timeout, DMA-safe buffers, per-channel IOMMU device, bus recovery, runtime PM and teardown.
- Interview bank: added questions 327–336 (four fundamentals, three API/implementation, two debugging and one senior/staff architecture scenario).
- Userspace C model: GCC 14.2.0, -O2 -g -Wall -Wextra -Werror -std=c11; seven checks passed and six additional consecutive runs passed.
- Sanitizers: ASan/UBSan run passed with no diagnostic.
- Limitations: no kernel module build/load, physical adapter/target, SDA/SCL waveform, logic-analyzer capture, clock-stretching, multi-master, bus recovery, DMA/IOMMU, runtime PM, suspend/resume, arm64 or full v7.4-rc5 build was performed.
- Upstream checkpoint 2026-12-02 13:18 IST: mainline head remained 693c2e04e3f1; no new merge after the 00:14 checkpoint. v7.4 I2C part 1/2 changes are merged baseline. linux-next next-20261201 tag confirmed but contents could not be inspected because the browse endpoint returned HTTP 403. Recent Rockchip atomic polling, R-Car DMA cleanup and IMG-SCB PM cleanup threads remain proposals/review, not released functionality.




## Lesson 22 — SPI controller/peripheral, SPI-MEM, DMA and teardown

**Status:** content-complete and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md](lessons/00-foundations/lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md)  
**Lab:** [lesson-22-spi-lab](lessons/00-foundations/lesson-22-spi-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected SPI public structures, message core, generic transfer_one_message path, core DMA map/unmap, SPI-MEM native/fallback execution, DesignWare/i.MX/GENI/Cadence controllers, SPI-NOR and controller Device Tree binding.
- Coverage: SPI electrical signals, CPOL/CPHA, CS setup/hold and cs_change, controller/client split, DT enumeration, spi_sync/spi_async lifetime, transfer_one completion, PIO/DMA policy, per-channel DMA/IOMMU device, sub-byte word storage, SPI-MEM/SPI-NOR, runtime-PM accounting, timeout recovery and controller/client unregister ordering.
- Interview bank: added questions 337–346 (four fundamentals, three API/implementation, two debugging and one senior/staff architecture scenario).
- Userspace C model: GCC 14.2.0, -O2 -g -Wall -Wextra -Werror -std=c11; ten assertions passed and six additional consecutive runs exited successfully.
- Sanitizers: ASan/UBSan run passed with leak detection enabled; SUMMARY: 0 failure(s).
- External module: compile-only SPI client built with Kbuild W=1, MODPOST and link against 6.12.107+deb13-amd64 headers. modinfo confirmed OF and SPI aliases; readelf confirmed ELF64 x86-64 relocatable object.
- Observer: sh -n passed. Runtime reported SPI sysfs bus unavailable; no controller/target was visible.
- Limitations: module not loaded because running host is 6.18.64 and build headers are 6.12.107. No physical SPI target, SCK/CS/MOSI/MISO waveform, FIFO, DMA/IOMMU, SPI-NOR, audio codec/ADC, runtime PM, suspend/resume, controller unbind, dtc/dt-schema, Sparse, KUnit, arm64 or full v7.4-rc5 build was performed.
- Upstream checkpoint 2026-12-02 14:11 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193 and linux-next next-20261201. Latest visible Linus mainline commit remains 693c2e04e3f1 (2026-12-01 16:59:52 UTC); no newer merge after the 13:18 IST checkpoint. linux-next tag confirmed, but object browse returned HTTP 403, so individual linux-next changes are unverified. SPI v7.4, rc1/rc3/rc4 fixes and DMA API changes are merged mainline baseline, not new post-checkpoint merges.




## Lesson 23 — I3C architecture, DAA, CCCs, IBI, Hot-Join, HDR, hubs and controller/client drivers

**Status:** content-complete and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-23-i3c-architecture-daa-ccc-ibi-hotjoin-hdr-controller-target-drivers.md](lessons/00-foundations/lesson-23-i3c-architecture-daa-ccc-ibi-hotjoin-hdr-controller-target-drivers.md)  
**Lab:** [lesson-23-i3c-lab](lessons/00-foundations/lesson-23-i3c-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected drivers/i3c/master.c, include/linux/i3c/master.h, include/linux/i3c/device.h, drivers/i3c/device.c, DesignWare I3C, MIPI I3C HCI core/DMA, I3C hub core, generic/DesignWare Device Tree bindings and I3C API documentation.
- Coverage: I2C/I3C mixed bus, PID/BCR/DCR, static/dynamic addresses, address-slot ownership, RSTDAA/SETDASA/ENTDAA, broadcast/direct CCCs, controller/client split, IBI request/enable/disable/free, Hot-Join work, HDR capability intersection, HCI DMA/rings, I3C hubs, target-mode mainline status, runtime PM, locking, error paths and teardown.
- Interview bank: added questions 347–356 (four fundamentals, three source/API, two debugging and one senior/staff architecture/design scenario).
- Userspace C model: GCC 14.2.0, -O2 -g -Wall -Wextra -Werror -pedantic -std=c11; 29 checks passed, six additional consecutive executions passed.
- Sanitizers/static analysis: ASan/UBSan with leak detection passed; GCC -fanalyzer compile passed; no diagnostics.
- Observer: shell syntax passed; runtime reported that I3C sysfs is not exposed in this container.
- Limitations: no kernel module build/load, full v7.4-rc5 build, arm64 cross-build, KUnit/kselftest, dtc/dt-schema, physical I3C controller/target, SDA/SCL capture, DAA/CCC/IBI/Hot-Join/HDR, mixed I2C/I3C, hub, DMA/IOMMU, runtime PM or suspend/resume test was performed. The C lab is a state model, not a wire-level or controller emulator.
- Upstream checkpoint 2026-12-02 15:16 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193, EOL 5.15.227/5.10.276 and linux-next next-20261201. Latest visible Linus mainline head remains 693c2e04e3f1 (2026-12-01 16:59:52 UTC); no new merge after the 14:11 IST checkpoint. linux-next tag confirmed, but object browse returned HTTP 403, so individual linux-next changes remain unverified. The I3C v7.4 pull and related HCI fixes are merged baseline, not new post-checkpoint merges. I3C target-mode v9 (March 2024) remains a historical proposal and its target API is absent from v7.4-rc5.

## Current next sequential lesson

**Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management.**


## Lesson 24 — ALSA PCM and ASoC audio pipeline

**Status:** content-complete and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-24-alsa-pcm-asoc-dmaengine-dapm-xrun-tracing-teardown.md](lessons/00-foundations/lesson-24-alsa-pcm-asoc-dmaengine-dapm-xrun-tracing-teardown.md)  
**Lab:** [lesson-24-alsa-pcm-lab](lessons/00-foundations/lesson-24-alsa-pcm-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected PCM native state/ioctl path, PCM buffer/period logic, PCM DMAengine helpers, ASoC PCM/DAI orchestration, DAPM, generic DMAengine PCM component, simple-card and public PCM/ASoC structures.
- Coverage: ALSA PCM states, frames/samples/periods/buffers, hw_params/prepare/trigger/period/pointer/XRUN/stop, ASoC card/component/CPU DAI/codec DAI/machine driver, DAI format/sysclk/TDM slots, generic DMAengine cyclic descriptors, residue granularity, DAPM widgets/routes, DPCM/DSP front-end/back-end, clock calculations, runtime and teardown lifetime.
- Interview bank: added questions 357–366 (four fundamentals, three source/API, two debugging and one senior/staff audio architecture question).
- Userspace C model: GCC 14.2.0, -O2 -g -Wall -Wextra -Werror -std=c11; 15 checks passed, six additional consecutive runs passed.
- Sanitizers/static analysis: ASan/UBSan with leak detection passed; GCC -fanalyzer compile passed; no diagnostic emitted.
- Limitations: model only; no kernel module, ALSA device, physical codec/CPU DAI/DSP, DMAengine/IOMMU, I2S/TDM clock, SoundWire/HDA, audio loopback, acoustic measurement, runtime PM, KUnit/kselftest, arm64 or full v7.4-rc5 build was performed.
- Upstream checkpoint 2026-12-02 18:10 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193, EOL 5.15.227/5.10.276 and linux-next next-20261201. Latest visible Linus mainline head remains 693c2e04e3f1 (2026-12-01 16:59:52 UTC); no new merge after the 15:16 IST checkpoint. linux-next tag confirmed but browse endpoint inaccessible (HTTP 403), so individual snapshot changes remain unverified. The sound-7.4-rc5 pull and its ALSA/ASoC fixes are merged baseline, not new post-checkpoint merges.
- Next sequential lesson: Lesson 25 — SoundWire architecture, manager/slave drivers, enumeration, stream configuration, bandwidth allocation, bank switching, interrupts and audio integration.

## Current next sequential lesson

**Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management.**

## Lesson 25 — SoundWire architecture, enumeration, streams, bandwidth allocation, bank switching and audio integration

**Status:** content-complete and committed directly to main on 2026-12-02.  
**Lesson:** [lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md](lessons/00-foundations/lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md)  
**Lab:** [lesson-25-soundwire-lab](lessons/00-foundations/lesson-25-soundwire-lab/README.md)

- Source baseline: Linux v7.4-rc5. Inspected SoundWire summary/stream/locking/error documentation, public sdw.h structures/APIs, bus enumeration, stream state and bank-switch code, generic bandwidth allocator, Cadence Master, Intel Master/ASoC DAI and controller synchronization.
- Coverage: two-wire multi-drop architecture, Manager/Master/Peripheral/Slave roles, 48-bit DEVID and device-number assignment, bus status/enumeration, Master/Peripheral port runtimes, stream states and APIs, frame row/column, clock gear, lane mapping, per-rate grouping, HSTART/HSTOP, banked register programming, multi-link synchronized BankSwitch, ASoC/DSP/PDI/ALH integration, locks, runtime PM, clock-stop/IRQ ordering and safe teardown.
- Interview bank: added questions 367–376 (four fundamentals, three source/API, two debugging and one staff-level multi-link audio architecture trade-off).
- Userspace C model: GCC 14.2.0, C11, -O2 -g -Wall -Wextra -Werror -pedantic; 14 checks passed, six additional consecutive executions passed.
- Sanitizers/static analysis: ASan/UBSan with leak detection passed; GCC -fanalyzer compile passed without diagnostics.
- Limitations: userspace state model only; no kernel module, full v7.4-rc5 build, arm64, KUnit/kselftest, physical SoundWire Manager/Peripheral, waveform/frame capture, enumeration, clock-stop, IRQ, bank switch, DSP, DMAengine, IOMMU or runtime-PM hardware validation. The model does not implement the complete row/column/port allocator.
- Upstream checkpoint 2026-12-02 22:16 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193, EOL 5.15.227/5.10.276 and linux-next next-20261202. Latest visible Linus mainline head remains 693c2e04e3f1 (2026-12-01 16:59:52 UTC); no new merge after the 18:10 IST checkpoint. linux-next tag is new, but its object browse returned HTTP 403, so individual next-20261202 changes remain unverified. The Qualcomm IRQ-before-clock-gating fix 6c067677 is merged mainline baseline; multi-link bandwidth rollback and asynchronous PM series remain proposed/review; SDCA port constraints are in sound.git for-7.5, not confirmed in mainline.
- Source archaeology: pinned v7.4-rc5 source, GitHub commit history/search, merge message and lore review were used. The connector does not expose line-level git blame in this workflow; no line-level blame run is claimed.

## Current next sequential lesson

**Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management.**



## Lesson 26 — Intel HDA controller, codec verbs, CORB/RIRB, BDL, DMA and power

**Status:** content-complete; lesson and companion lab committed directly to main on 2026-12-03.  
**Lesson:** [lesson-26-hda-architecture-controller-codec-verbs-corb-rirb-bdl-dma.md](lessons/00-foundations/lesson-26-hda-architecture-controller-codec-verbs-corb-rirb-bdl-dma.md)  
**Lab:** [lesson-26-hda-lab](lessons/00-foundations/lesson-26-hda-lab/README.md)

- Source baseline: Linux v7.4-rc5. Pinned source walkthrough covers include/sound/hdaudio.h, sound/hda/hdac_bus.c, hdac_controller.c, hdac_stream.c and sound/pci/hda/hda_intel.c.
- Coverage: HDA link/controller/codec topology, CAD/NID, codec verbs, CORB/RIRB, solicited and unsolicited responses, stream descriptors/tags, SDnFMT, BDL, DMA address/alignment/ownership, LPIB/position, ALSA PCM, XRUNs, runtime PM, context loss and safe teardown.
- Interview bank: added questions 377–386 (four fundamentals, three source/API, two debugging and one staff-level architecture question).
- Userspace C model: GCC 14.2.0; strict C11 build with -Wall -Wextra -Werror -pedantic passed. Seven named PASS checks and summary of eight checks; ASan/UBSan with leak detection passed.
- Limitations: model only. No HDA kernel module/Kbuild, full kernel build, PCI HDA controller, codec, CORB/RIRB hardware, BDL DMA, IRQ, ALSA PCM, DSP, physical audio, runtime PM, suspend/resume, arm64 or board test.
- Upstream checkpoint 2026-12-03 10:13 IST: kernel.org search/index reports mainline 7.4-rc5 (2026-11-29), stable 7.3.7 (2026-11-30), LTS 6.18.66 and 6.12.120 (2026-11-30); older LTS versions remain listed in the release index. Repository's last confirmed linux-next tag is next-20261202; kernel.org's accessible page/index is lagging and the next tree browse endpoint returned HTTP 403, so no newer snapshot contents are claimed. GitHub repository-scoped mainline commit search found new merges after prior head 693c2e04e3f1, including vhost d06ce6f1, UML fixes 0810bd27, MMC fixes 0df89587, media fixes 3f963696, keys fixes 305f5f74 and DRM RCU fix a4e3ddc. These are merged mainline development commits, not a claim that 7.4-rc6 is a published release. No new HDA-specific merge was identified in the inspected latest commit window.
- Source archaeology: pinned v7.4-rc5 source files and merge/commit messages reviewed. GitHub connector exposes repository commit search and file fetch but not local git blame; no line-level git blame run is claimed.
- Next sequential lesson: Lesson 27 — DSP firmware and IPC: remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload lifecycle.


## Lesson 27 — DSP firmware and IPC: remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload

**Status:** lesson and lab committed directly to main on 2026-12-03; host-side model executed in this run.  
**Lesson:** [lesson-27-dsp-firmware-remoteproc-rpmsg-mailbox-shared-memory-scmi-audio-offload.md](lessons/00-foundations/lesson-27-dsp-firmware-remoteproc-rpmsg-mailbox-shared-memory-scmi-audio-offload.md)  
**Lab:** [lesson-27-firmware-ipc-lab](lessons/00-foundations/lesson-27-firmware-ipc-lab/README.md)

- Source baseline: Linux v7.4-rc5. Pinned walkthrough covers remoteproc core/API and resource-table documentation, RPMsg core/virtio transport, mailbox client/controller API and SCMI implementation.
- Coverage: AMP vs SMP, lifecycle/control/notification/data planes, ELF/resource tables/carveouts, DA/PA/IOVA/VA distinction, virtio vrings, RPMsg endpoints and TX/RX ownership, mailbox notification, shared-memory ordering/cache coherency, IOMMU isolation, audio FE/BE and DSP offload, SCMI separation, crash epochs, timeout/idempotency and safe teardown.
- Interview bank: added questions 387–396 (four fundamentals, three source/API, two debugging and one staff-level architecture scenario).
- Userspace C11 model: GCC strict-warning build executed; ten checks passed, summary 0 failures. ASan/UBSan build with leak detection executed; ten checks passed, summary 0 failures and no sanitizer diagnostic.
- Limitations: model only. No kernel module/Kbuild, full v7.4-rc5 build, firmware ELF/resource-table load, physical DSP boot, remoteproc crash recovery, RPMsg virtio transport, mailbox interrupt, IOMMU/cache-coherency, SCMI hardware, ALSA/ASoC, DMA or audio test was performed.
- Upstream checkpoint 2026-12-03 22:15 IST: kernel.org reports mainline 7.4-rc5 (2026-11-29), stable 7.3.7 (2026-11-30), LTS 6.18.66/6.12.120 (2026-11-30), 6.6.163/6.1.193 (2026-11-23), EOL 5.15.227/5.10.276 (2026-12-01), linux-next next-20261202 (2026-12-02). GitHub mainline commit search since previous 10:13 IST checkpoint found vhost merge d06ce6f1 (used-ring bounds and revert of incomplete wrap fix), UML merge 0810bd27 (NAPI cleanup state and uninitialized FD fixes), MMC merge 0df89587 (DMA scatterlist restoration, truncated SG and remove/completion fixes), media merge 3f963696 (vb2 buffer publication/removal and ISP stream-start locking), keys merge 305f5f74 (SRCU/RCU callback lifetime), and DRM merge a4e3ddc (i915 VMA kfree_rcu). No newer merge than d06ce6f1 (2026-12-03 01:16:28 UTC) was returned by the inspected commit search. These are merged mainline development commits; no claim that a newer 7.4-rc release was published. linux-next next-20261202 remains the latest confirmed tag; individual objects were not inspected due browse access failure. No new remoteproc/RPMsg/SCMI merge was established in this checkpoint; an AMD MBV BRAM RPMsg patch series found in October and late-November remoteproc topics are treated as proposal/review evidence only unless independently confirmed merged.
- Source archaeology: remoteproc/RPMsg framework docs, v7.4-rc5 source links, commit messages and remoteproc mailing-list topic index inspected. No local git blame or checkout-based log is claimed.

## Current next sequential lesson

**Lesson 28 — Linux networking foundations: net_device, NAPI, SKB lifecycle, DMA rings, ethtool, PHY/phylink, RSS and XDP**.


## Lesson 28 — Linux networking: net_device, NAPI, SKB, DMA rings, PHY/phylink, RSS and XDP

**Status:** content-complete; lesson and lab committed directly to main on 2026-12-03.
**Lesson:** [lesson-28-linux-networking-net-device-napi-skb-dma-rings-phy-phylink-rss-xdp.md](lessons/00-foundations/lesson-28-linux-networking-net-device-napi-skb-dma-rings-phy-phylink-rss-xdp.md)
**Lab:** [lesson-28-networking-lab](lessons/00-foundations/lesson-28-networking-lab/README.md)

- Source baseline: Linux v7.4-rc5; pinned walkthrough covers net_device lifecycle, NAPI core/API, SKB, DMA API, PHY/phylink, XDP/AF_XDP, RSS/scaling and offloads.
- Coverage: registration/open/stop/unregister, ndo_start_xmit ownership, SKB linear/fragments/headroom, NAPI IRQ/poll/complete, TX/RX DMA rings and barriers, BQL, MAC/PCS/PHY/MDIO/phylink, RSS/IRQ affinity, GRO/GSO/TSO, native/generic XDP, AF_XDP prerequisites, PM and teardown.
- Interview bank: questions 397–406 added (four fundamentals, three API/implementation, two debugging and one staff-level multiqueue SoC NIC design).
- Userspace C11 model: GCC strict-warning build and run completed; 18 checks passed. ASan/UBSan with leak detection completed; 18 checks passed with no sanitizer diagnostic.
- Limitations: userspace model only. No kernel module/Kbuild, full kernel build, KUnit/kselftest, real NIC, DMA/IOMMU, IRQ/NAPI, PHY/PCS, XDP verifier, AF_XDP, throughput benchmark or SoC hardware test.
- Next sequential lesson: Lesson 29 — VFS and filesystem fundamentals: inode/dentry/path, file operations, page cache, writeback, mount namespaces and filesystem driver lifecycle.

## Lesson 29 — VFS and filesystem engineering

**Status:** lesson and lab committed directly to main on 2026-12-04; host-side C model executed in this run.  
**Lesson:** [Lesson 29](lessons/00-foundations/lesson-29-vfs-filesystem-inode-dentry-page-cache-writeback-mount-namespaces.md)  
**Lab:** [lesson-29-vfs-lab](lessons/00-foundations/lesson-29-vfs-lab/README.md)

- Source baseline: Linux v7.4-rc5. Pinned walkthrough covers VFS documentation, path lookup, fs/namei.c, fs/open.c, fs/read_write.c, mm/filemap.c, fs/super.c, mount namespaces and blk-mq documentation.
- Coverage: superblock/inode/dentry/mount/path/file distinctions, RCU-walk/ref-walk, openat/read/write/mmap/fsync call paths, filesystem operation tables, page-cache folios, dirty/writeback, durability, direct-I/O distinctions, namespace/mount references, locking, unmount and storage-device removal.
- Interview bank: questions 407–416 added (four fundamentals, three source/API, two debugging and one staff-level filesystem/NVMe removal architecture scenario).
- Userspace C11 model: GCC 14.2.0 strict-warning build and execution passed 18 assertions; ASan/UBSan with leak detection passed all 18, both runs SUMMARY: 0 failure(s).
- Build note: first strict optimized compile exposed GCC's array-bounds warning for a constant invalid test index. The test was changed to pass a volatile runtime index, then both strict and sanitizer builds passed. This initial compile failure is recorded rather than hidden.
- Limitations: userspace state model only. No kernel module/Kbuild, full kernel build, KUnit/kselftest, real VFS, mount namespace, filesystem image, ext4/XFS/Btrfs/FUSE, page-cache instrumentation, writeback I/O, fsync crash-consistency, block/NVMe, DMA/IOMMU or physical storage test.
- Upstream checkpoint 2026-12-04 05:15 IST: kernel.org still lists mainline 7.4-rc5 (2026-11-29), stable 7.3.7 (2026-11-30), LTS 6.18.66/6.12.120 (2026-11-30), 6.6.163/6.1.193 (2026-11-23), EOL 5.15.227/5.10.276 (2026-12-01); latest indexed linux-next is next-20261202. New mainline activity since the previous repository checkpoint includes pmdomain merge 1ec0c472 (device-link/genpd lifetime and provider cleanup; MediaTek mt8183 audio-domain initialization), LSM merge 6f459d7 (release copy-up credentials when a later hook fails), clock merge 19cc08c (Qualcomm shared PCIe power-domain voting, USB retention and Exynos audio clock deferred-probe/runtime-PM ordering), and filesystem changes including XFS fixes merge f802b65 and dcache alias fix a522dd8. These are merged mainline development commits, not assertions that they are in the v7.4-rc5 tag. linux-next next-20261202 is confirmed; no next-20261203 snapshot was visible and individual linux-next objects were not fully inspected.
- Source archaeology: v7.4-rc5 VFS/path lookup/filemap/superblock source and exact XFS/dcache/LSM/pmdomain/clock commit diffs were inspected. GitHub connector does not provide a local checkout or line-level git blame; no local git log/blame is claimed.
- Next sequential lesson: Lesson 30 — Block layer and blk-mq: bio/request lifecycle, queue limits, schedulers, DMA mapping, flush/FUA, timeouts and NVMe host drivers.

## Current next sequential lesson

**Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance.**


## Lesson 30 — Block layer and blk-mq

**Status:** lesson and companion lab committed directly to main on 2026-12-04; host-side C model executed.  
**Lesson:** [Lesson 30](lessons/00-foundations/lesson-30-block-layer-blk-mq-bio-request-nvme-dma-flush-fua.md)  
**Lab:** [lesson-30-block-lab](lessons/00-foundations/lesson-30-block-lab/README.md)

- Source baseline: Linux v7.4-rc5. Coverage: bio/bio_vec, blk-mq request/tag/hctx lifecycle, queue limits, NVMe PCI queue/PRP/SGL paths, DMA mapping, flush/FUA, timeout/reset and PCIe removal.
- Interview bank: questions 417–426 added: four fundamentals, three API/implementation, two debugging and one staff-level architecture scenario.
- Host-side C11 model: GCC strict-warning build passed; seven checks passed. ASan/UBSan with leak detection passed all seven.
- Checks: bio segment accounting, zero-length rejection, DMA alignment/queue limits, bounded ring backpressure, completion ownership/wrap, LBA range overflow and flush/FUA intent representation.
- Limitations: userspace model only. No kernel module/Kbuild, full kernel build, KUnit/kselftest, real block device, NVMe/PCIe, DMA/IOMMU, IRQ/poll completion, power-cut durability, filesystem crash consistency, benchmark or hardware test.
- Upstream checkpoint 2026-12-04 19:15 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193, EOL 5.15.227/5.10.276; latest visible linux-next is next-20261203. Selected mainline development changes: blk-mq queue removal takes quiesce_lock (495f22c5) to prevent unquiesce running hctx after namespace removal; mpt3sas PRP cap accounts for chain pointer and unaligned first-page offset (dd6ff53a); NVMe merge a904dcf3 includes TLS callback lifetime, subsystem-lock deadlock, gendisk leak, ANA teardown, queue binding rollback, target range overflow and short-I/O fixes; SCSI merge 4f069ab1 separates RPMB child lifetime from devres and serializes route/teardown; ext4 inode allocation 06954d44 addresses sibling-directory inode-table contention with measured workload evidence. These are mainline development commits, not a claim of a new released 7.4 version. linux-next next-20261203 is identified but object-level changes were not inspected.
- Source archaeology: exact commit messages/diffs inspected for 495f22c5, dd6ff53a, a904dcf3, 4f069ab1 and 06954d44. GitHub connector has no local checkout/line-level blame; no local git log/blame is claimed.
- Next: Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance.


## Lesson 31 — NVMe advanced host, target and fabrics

**Status:** lesson and lab committed to main on 2026-12-05; userspace model compiled and executed in this run.  
**Lesson:** [Lesson 31](lessons/00-foundations/lesson-31-nvme-advanced-host-target-fabrics.md)  
**Lab:** [lesson-31-nvme-fabrics-lab](lessons/00-foundations/lesson-31-nvme-fabrics-lab/README.md)

- Source baseline: Linux v7.4-rc5. Coverage: PCIe host queues, fabrics common/transport split (TCP/RDMA/FC), target core/configfs, namespace export, ANA/multipath, TLS/DH-HMAC-CHAP, reconnect, queue generation, recovery and performance.
- Interview bank: questions 427–436 added: four fundamentals, three source/API, two debugging and one staff-level secure multipath/recovery design.
- Host-side C11 model: GCC 14.2.0 strict-warning build passed; seven checks passed. ASan/UBSan with leak detection passed all seven without diagnostics. An initial compile correctly failed -Werror=misleading-indentation; formatting was corrected and both final builds rerun successfully.
- Checks: controller state transitions, exactly-once completion, stale epoch rejection, duplicate completion rejection, reset generation invalidation, namespace range overflow/bounds, ANA eligibility model and TLS/authentication reconnect gates.
- Limitations: userspace model only. No Kbuild/module, full kernel build, KUnit/kselftest, physical/QEMU NVMe, PCIe, DMA/IOMMU, TCP/RDMA/FC target, TLS handshake, DH-HMAC-CHAP, multipath failover or performance benchmark.
- Upstream checkpoint 2026-12-05 06:11 IST: kernel.org lists mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120/6.6.163/6.1.193, EOL 5.15.227/5.10.276; latest linux-next tag next-20261204. Linus merges inspected: 0d72e70d (IPC permission revocation recheck and OCFS2/JBD2 teardown) and 47cee946 (sound-7.4-rc6 pull: PCM mmap/buffer lifetime, OSS linking, timestamps, ASoC PLL restart and device fixes). These are merged development changes, not released 7.4-rc6 functionality. No new NVMe-specific commit after the previous checkpoint was sufficiently verified.
- Source archaeology: v7.4-rc5 host/target/fabrics source map pinned in lesson; merge messages reviewed for 0d72e70d and 47cee946. GitHub connector has no local checkout/line-level blame; no local git log/blame is claimed.
- **Correction:** Lesson 31 was listed as next in earlier docs, but its expected lesson file was absent (404) on main at start of this run. It is now created; no prior Lesson 31 implementation was overwritten.

## Current next sequential lesson
**Lesson 32 — DRM/KMS graphics architecture: GEM/TTM, PRIME/dma-buf, atomic modesetting, display pipelines, fences, IRQs and GPU recovery.**


## Lesson 34 — Rust for Linux: ownership, pinning, FFI and drivers

**Status:** Lesson committed to main on 2026-12-06.  
**Lesson:** [Lesson 34](lessons/00-foundations/lesson-34-rust-for-linux-ownership-pinning-drivers-ffi.md)

- Source baseline: Linux v7.4-rc5. Coverage: bindings vs abstractions, ownership/borrowing, RAII, Result, Pin/Unpin, pin-init, FFI, callback lifetime, synchronization contexts, module lifecycle, DMA ownership and upstream strategy.
- Interview bank: questions 457–466 added: four fundamentals, three source/API, two debugging and one staff-level architecture scenario.
- Validation: lesson content and source references reviewed; no kernel checkout, Kbuild, rustavailable, kernel module build, KUnit or hardware test was executed. Lab commands are documented, not claimed results.
- Key distinction: pinning guarantees address stability under its contract, not object lifetime, mutual exclusion, power state or DMA quiescence.
- Upstream checkpoint 2026-12-06 18:11 IST: kernel.org reports mainline 7.4-rc5, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261204. Linus mainline mirror shows merged BPF fixes f675d60c (module-link/inode-storage lifetime, skb metadata, buildid validation), block fixes b95a6d49 (NVMe transport teardown/reconnect, DMA-BUF bounds, MMIO resume, fabrics bounds), and FireWire fixes d14d00a5 (allocation retry and UAF/error-path fixes). These are merged mainline changes, not a new stable release. No Rust-specific merge was verified.
- Next: Lesson 35 — Linux security architecture: credentials, capabilities, namespaces, LSM, seccomp, BPF LSM and driver attack surfaces.


## Checkpoint — 2026-12-07 03:18 IST — Lesson 35 Linux security architecture

- Reconciled main: Lesson 34 exists; Lesson 35 did not exist at either expected path. Created the next sequential lesson rather than trusting stale top-level README pointers.
- Added Lesson 35 covering credential immutability/publication, capability sets and user-namespace scope, namespaces, LSM hook dispatch/stacking, BPF LSM, seccomp, driver/ioctl/firmware attack surfaces, source paths, debugging and five out-of-the-box threat scenarios.
- Added a C11 userspace layered-policy model and lab README. GCC strict C11 build passed; normal execution produced the five expected decisions. ASan+UBSan build and execution also completed with no diagnostics. This is a teaching model only—not Linux credential, LSM, seccomp or namespace validation.
- Interview bank extended with Questions 467–476: four fundamentals, three source/API, two debugging and one staff-level authorization-design scenario. Prior bank ended at 466; current expected range is 1–476, pending final fetch verification.
- No full kernel build, KUnit, kselftest, namespace/seccomp integration test, LSM policy load, BPF LSM attach, syzkaller run, driver ioctl test or hardware/firmware test was performed.
- Next: Lesson 36 — eBPF architecture, verifier, BTF, CO-RE, maps, tracing and security/observability boundaries.


## Checkpoint — 2026-12-07 04:12 IST — Lesson 36 eBPF architecture

- Added [Lesson 36 — eBPF verifier, BTF, CO-RE, maps and tracing](lessons/00-foundations/lesson-36-ebpf-verifier-btf-core-maps-tracing.md).
- Content includes verifier state model, BPF program/attach distinctions, map concurrency, ring-buffer loss, CO-RE limitations, libbpf lifecycle, tracepoint/fentry/kprobe selection, DMA/audio/PCIe/firmware examples, security and five non-obvious engineering challenges.
- Interview questions 477–486 added. Previous bank ended at 476; after update the intended continuous range is 1–486.
- Lab is an environment-discovery and tracepoint workflow; no BPF program was compiled or attached. No verifier, KUnit, kselftest, kernel build or hardware test is claimed.
- Upstream checkpoint 2026-12-07 04:12 IST: kernel.org mainline 7.4-rc5, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261204. New mainline merges include BPF fixes f675d60, x86 SEV 55b53566, scheduler bb8d40b8, perf 7ec04510, locking 0086c6d, parisc 3056a4a, VFS 96a5c14 and FireWire d14d00a. See UPSTREAM-TREND-WATCH.md for classification and limitations.
- Next: Lesson 37 — eBPF networking and XDP.


## Checkpoint — 2026-12-07 05:15 IST — Lesson 37 XDP/networking

- Reconciled main: Lesson 36 latest; Lesson 37 absent. Added sequential Lesson 37 and lab.
- C11 model passed seven strict-warning assertions normally and under ASan/UBSan. Userspace ownership model only; no BPF load, kernel, veth, AF_XDP socket, physical NIC, DMA or offload test.
- Interview Questions 487–496 added; fetch-back verification follows. Next: Lesson 38 sched_ext.
- kernel.org 2026-12-07: mainline 7.4-rc5; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261204. Merged development changes: [e52523b](https://github.com/torvalds/linux/commit/e52523bdef238da29c42b6eff1dce00b09685fe3) fixes stale skb checksum metadata in bpf_redirect_neigh; [f675d60](https://github.com/torvalds/linux/commit/f675d60) BPF fix merge includes skb transport metadata/lifetime corrections; [7e3dc305](https://github.com/torvalds/linux/commit/7e3dc305a86e40ce1f9cd926ecd06d339468f5cb) fixes dma-buf synchronization semantics in io_uring zcrx. These are merged development-tree changes, not a claim all are in released stable. No later linux-next tag visible.


## Checkpoint — 2026-12-07 06:11 IST — Lesson 38 sched_ext

- Reconciled repository main: Lessons 36 and 37 were present; progress and curriculum identified Lesson 38 as next. Added Lesson 38 without replacing prior lessons.
- Lesson covers sched_ext BPF struct_ops lifecycle, select_cpu/enqueue/dispatch, DSQs, cgroup semantics, affinity, CPU hotplug, task lifetime, fallback, observability, audio/network examples and five failure-first scenarios.
- Lab instructions use the upstream v7.4-rc5 scx_simple example. This run did not build the kernel/tools, load a BPF scheduler or execute hardware/workload tests; commands are documented, not claimed executed.
- Interview questions 497–506 added. Previous bank ended at 496; intended continuous range is 1–506.
- Upstream checkpoint: kernel.org lists mainline 7.4-rc5 (2026-11-29), stable 7.3.8 (2026-12-06), LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261204. Source: https://www.kernel.org/.
- **Merged mainline:** [sched_ext fixes merge 1f9c740f15dae336d5dea23faf51e451e7e9f55b](https://github.com/torvalds/linux/commit/1f9c740f15dae336d5dea23faf51e451e7e9f55b), v7.4-rc5 fixes: scheduler logging kfunc format-string length/TOCTOU issue and exiting-task reference to a scheduler that could be freed. This reinforces bounded kernel logging and scheduler/task lifetime requirements.
- Trend interpretation: recent sched_ext hardening focuses not only on BPF verifier properties but also on kernel object lifetime and safe diagnostics. One merge is evidence of concrete fixes, not proof of a broad trend. No newer linux-next tag was visible. No local git checkout/blame was available; no git log/blame is claimed.
- Next: Lesson 39 — Linux tracing and performance engineering.


## Checkpoint — 2026-12-07 07:12 IST — Lesson 39 tracing and performance

- Reconciled main branch before writing: progress/curriculum identified Lesson 39 as next; interview bank ended at 506; last upstream checkpoint was 2026-12-07 06:11 IST. Existing lessons 36–38 and the six learning paths were preserved.
- Added [Lesson 39 — Linux Tracing and Performance Engineering](lessons/00-foundations/lesson-39-linux-tracing-performance-ftrace-perf-tracepoints.md). Covers tracepoints, ftrace/function_graph, perf sampling/counters/perf sched, wakeup-to-run latency, trace clocks, per-CPU buffers, event loss, observer effect, driver/firmware correlation and experiment design.
- Interview questions 507–516 added with answer checkpoints, difficulty and cross-links. Bank numbering now 1–516; target 500+ is exceeded by actual numbered entries.
- Lab is command-driven and environment-dependent. No tracefs/perf experiment, kernel build, perf profile, eBPF attachment, KUnit/kselftest, hardware or benchmark run is claimed in this run.
- Upstream checkpoint 2026-12-07 07:12 IST: kernel.org lists mainline 7.4-rc5 (2026-11-29), stable 7.3.8 (2026-12-06), LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261204 (2026-12-04). No newer linux-next snapshot visible. Source: https://www.kernel.org/ and https://cdn.kernel.org/.
- No later trace/perf-specific merge was confidently verified since the prior checkpoint. Existing sched_ext, BPF, scheduler and storage fixes remain context only; no unrelated change was relabelled as a tracing merge. This is a no-material-new-tracing-delta checkpoint, not a claim of no kernel activity.
- Source archaeology uses pinned v7.4-rc5 documentation/source links. Connector did not provide a local checkout for git log/blame; no local git log/blame is claimed.
- Next: Lesson 40 — Kernel testing and reliability engineering: KUnit, kselftest, fault injection, sanitizers, syzkaller, regression bisect and reproducible test design.


## Checkpoint — 2026-12-07 08:11 IST — Lesson 40 testing and reliability

- Reconciled main before writing: Lesson 39 is latest; curriculum/README point to Lesson 40; interview bank ends at 516. Added Lesson 40 as the next sequential lesson; no prior lesson overwritten.
- Added Lesson 40 on KUnit, kselftest, fault injection, sanitizers, lockdep, syzkaller, git bisect and driver reliability matrices. Includes five failure-first cases (probe unwind/IRQ, remove/open-fd, stale DMA completion across reset, runtime-PM/workqueue cancellation and CPU-sanitizer DMA blind spot).
- Interview questions 517–526 added; exact range 1–526 verified by prior bank endpoint plus this ten-question addition.
- No kernel source checkout or local git log/blame available. Source archaeology uses pinned v7.4-rc5 docs and syzkaller public docs. No build, KUnit, kselftest, sanitizer-enabled kernel, fault injection, syzkaller, bisect or hardware test was run; lesson supplies reproducible procedures, not test claims.
- Upstream status checked 2026-12-07 08:11 IST: mainline 7.4-rc5 (2026-11-29), stable 7.3.8 (2026-12-06), LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261204 (2026-12-04). Source: https://www.kernel.org/ and https://cdn.kernel.org/.
- Mainline activity visible on Dec 5 includes merges b95a6d4 (block), 29217cb (io_uring), f53e8e1 (watchdog), c612a7d (hwmon), 0fbf78f (CIFS), and 8e5ca83 (live update fixes), as listed by Linus tree history: https://github.com/torvalds/linux/commits. These are merged mainline commits, but no specific testing-framework change was established from the listing; do not label them testing trends.
- **No material test-framework-specific delta verified** since 07:12 checkpoint. The lesson's test methodology is grounded in v7.4-rc5 documentation. No newer linux-next snapshot visible. Proposed/review items not promoted to merged status.
- Next: Lesson 41 — Advanced kernel memory debugging and VM reliability.

## Checkpoint — 2026-12-07 09:18 IST — Lesson 41 memory debugging and VM reliability

- Reconciled main before writing: Lesson 40 was the latest sequential lesson; curriculum identified Lesson 41 as next. Interview bank ended at Question 526. Six learning paths and the driver lifecycle/capstone track remain in place.
- Added [Lesson 41 — Advanced Kernel Memory Debugging and VM Reliability](lessons/00-foundations/lesson-41-advanced-kernel-memory-debugging-vm-reliability.md). Covers memblock-to-buddy lifecycle, zones/orders/PCP/migratetypes, SLUB, kmalloc/vmalloc/kvmalloc, GFP context, reclaim/compaction/MGLRU/memcg/PSI/OOM, page_owner, kmem events, debug configurations and DMA/IOMMU lifetime. Includes five non-obvious challenges, practical labs, exercises, answer checkpoints and v7.4-rc5 source links.
- Interview questions 527–536 added. Bank now has intended continuous numbering 1–536; fetch-back verification required.
- Lab commands and expected output are documented. No kernel build, allocator stress, page_owner boot, trace capture, fault injection, KUnit, DMA/IOMMU or hardware test was run. The 64 MiB userspace touch example is a proposed bounded exercise, not an executed result.
- Upstream checkpoint 2026-12-07 09:18 IST: kernel.org lists mainline 7.4-rc5 (2026-11-29), stable 7.3.8 (2026-12-06), LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261204 (2026-12-04). Sources: https://www.kernel.org/ and https://cdn.kernel.org/.
- **Merged mainline:** [scheduler urgent merge bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6, fixes race between set_cpus_allowed_ptr() and CPU hotplug and includes preparatory fallback/forced-affinity refactoring. This is scheduler behavior, not an MM allocator change; relevant to memory locality/NUMA placement as an integration concern.
- **Proposed/review (not merged):** linux-mm archive Dec 6 includes mm/mincore swap-slot correctness, shmem folio lock allocation behavior, memory-failure races on free HugeTLB folios, list_lru XArray leak/memcg accounting, vmalloc free-path optimization, multi-page zram/zsmalloc compression, MGLRU reclaim report and KHO preserved-memory reservation fixes. Threads: https://lore-kernel.gnuweeb.org/linux-mm/topics_new.html and https://lore-kernel.gnuweeb.org/linux-mm/. These are patches/reports unless merge/release is independently confirmed; not presented as released behavior.
- **linux-next:** latest visible archive tag remains next-20261204. A linux-next build regression reported Dec 5 is a test signal, not proof of a mainline regression.
- Engineering observations: memory debugging requires correlating page/folio lifetime, memcg accounting and device ownership; large-folio/hugetlb paths increase the importance of compound-folio correctness; allocator snapshots need context because PCP and concurrent reclaim obscure single-point conclusions. These are interpretations, not claims that proposals are accepted.
- Source baseline links pinned to v7.4-rc5. Connector supplied no local checkout; no local git log/blame claimed. Proposed/review and linux-next remain distinct from merged mainline/stable.
- Next: Lesson 42 — Advanced Memory Management: page tables, TLB shootdowns, huge pages, NUMA, migration, HMM and device memory.

## Checkpoint — 2026-12-07 10:19 IST — Lesson 42 advanced memory management

- Reconciled main before writing: Lesson 41 was latest; curriculum identified Lesson 42 as next. Interview bank ends at Question 536. Six learning paths and driver lifecycle/capstone track remain present.
- Added [Lesson 42 — Advanced Memory Management: Page Tables, TLBs, NUMA, HMM and Device Memory](lessons/00-foundations/lesson-42-advanced-memory-management-page-tables-tlb-numa-hmm-device-memory.md). Covers page-table walk, demand faults/COW, huge-page trade-offs, TLB shootdown and deferred lifetime, NUMA placement/migration, MMU notifiers, HMM, SVA/PASID/ATS/PRI boundaries and DMA memory contracts. Includes five failure-first scenarios, read-only environment discovery and bounded userspace fault-observation lab.
- Interview questions 537–546 added (4 fundamentals, 3 API/implementation, 2 debugging, 1 architecture trade-off). Numbering is continuous after 536; the full bank should be re-counted independently when needed.
- Lab source and commands are published. No compilation, execution, kernel build, page-table inspection, KUnit, trace capture, NUMA migration, HMM, SVA, IOMMU or hardware test was run in this automation. The expected minor-fault behavior is explicitly workload-dependent.
- Release checkpoint 2026-12-07 10:19 IST: kernel.org lists mainline 7.4-rc5 (2026-11-29), stable 7.3.8 (2026-12-06), LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261204 (2026-12-04). Sources: https://www.kernel.org/ and https://cdn.kernel.org/.
- No newer linux-next snapshot was visible. No page-table/TLB/NUMA/HMM-specific Linus merge with patch-level rationale was confidently verified since the 09:18 checkpoint; no new MM trend is asserted. The latest clearly verified adjacent merge remains scheduler CPU-hotplug/affinity commit bb8d40b86d3f662f4ada53fcc36853d0f879821a from prior checkpoint, not an MM implementation change. Linux-mm discussions previously recorded remain proposed/review until merge is independently confirmed.
- Source links are pinned to v7.4-rc5. No local source checkout was available for git log/blame; no local archaeology is claimed. Architectural examples are labelled generic and target architecture details must be checked.
- Next: Lesson 43 — reclaim, compaction and MGLRU deep dive.


## 2026-12-07 11:15 IST — Lesson 43: reclaim, compaction and MGLRU

- Reconciled main before authoring: Lessons 01–42 exist; Lesson 42 is the latest lesson; curriculum and progress both designate Lesson 43 as next. Interview bank ended at Question 546. The six learning paths and driver lifecycle/capstone track are retained.
- Added [Lesson 43 — Linux Memory Reclaim, Compaction and MGLRU](lessons/00-foundations/lesson-43-linux-memory-reclaim-compaction-mglru-memcg-psi.md) plus a read-only observer at [lesson-43-reclaim-lab/reclaim-observer.sh](lessons/00-foundations/lesson-43-reclaim-lab/reclaim-observer.sh). Covers reclaim vs compaction/writeback/swap/OOM, MGLRU generations/refault feedback, memcg, PSI, tracing, DMA pin pressure and audio/accelerator integration. Includes five failure-first cases, alternatives, validation plan and exercises.
- Lab validation actually performed in this environment: `sh -n` passed; `sh lesson-43-reclaim-lab/reclaim-observer.sh 1` completed. The container exposed no `/proc/pressure/memory`, so script correctly reported PSI unavailable. Observed no scan/steal/refault/compaction counter delta during the one-second idle sample. This validates script execution only; it is not a reclaim stress test or proof that reclaim is absent. No memory pressure was induced and no kernel/hardware test was run.
- Interview questions 547–556 added: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off; answer checkpoints and Lesson 43 cross-link included. Prior endpoint was 546, so intended numbering is continuous 1–556.
- Upstream checkpoint: mainline tag **v7.4-rc6**, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364), dated Dec 6. Stable **7.3.8**; LTS **6.18.67, 6.12.121, 6.6.164, 6.1.194** (Dec 6). Latest linux-next snapshot independently visible remains **next-20261204** (Dec 4); no Dec 7 snapshot confirmed. Sources: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux and https://www.kernel.org/.
- **Merged mainline — MM fixes merge:** [92d2746e2e6169138918209a813a4dbc14eaa473](https://github.com/torvalds/linux/commit/92d2746e2e6169138918209a813a4dbc14eaa473), Andrew Morton MM hotfixes merged for v7.4-rc6. The merge message lists DAMON watermark/walk fixes, swapoff handling of unmapped large swap-in folios, DAX cachestat correctness, HMM device-private PMD subpage offset correction, asynchronous mm drop from VMA read path, HugeTLB memcg charging, memcg ID cleanup, freezable kdamond and vmap drain workqueue changes. Particularly relevant subcommit: [65f208e1e60850d6cb812661289d67ac12da37cd](https://github.com/torvalds/linux/commit/65f208e1e60850d6cb812661289d67ac12da37cd) fixes a race where a large swap-in folio is no longer fully mappable after a concurrent MADV_DONTNEED; swapoff previously could map the large folio and a later fault hit a kernel BUG. The helper now rejects/drops that unmappable folio and falls back to smaller swap-in. Validation evidence in commit includes a reproducer and a deterministic hypervisor; stable is Cc'd, but do not claim a particular stable branch has the fix until its changelog confirms it. Driver relevance: HMM/device-private mappings and page lifetime need folio/subpage correctness; accelerator integrations must not assume base-page-only semantics.
- **Merged mainline — slab/kvfree_rcu fixes:** [b51cf74eaf619ad60b5334d112c12e40eb6eb664](https://github.com/torvalds/linux/commit/b51cf74eaf619ad60b5334d112c12e40eb6eb664), slab fixes merged for v7.4-rc6. The merge explains that kvfree_rcu boot parameters were silently ignored after implementation moved from RCU to slab in 6.14; it restores the rcutree parameter prefix and enforces a minimum 1 ms refill delay to avoid a possible memory-pressure deadlock when set to zero. This changes parameter compatibility and a reclaim-sensitive workqueue behavior; validate boot command lines and memory-pressure teardown on target branches before backporting.
- **Merged mainline — scheduler/CPU hotplug:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6, fixes affinity update vs CPU-hotplug race. Not an MM patch; relevant to CPU/IRQ locality during memory pressure and NUMA experiments.
- **Merged mainline — tracing:** [530b1298053f061019cf07dc73e77ddd1448e96d](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d), trace-v7.4-rc5 merge visible in Linus history before rc6. Treat as tracing subsystem integration, not a reclaim algorithm change.
- **linux-next:** latest snapshot confirmed in the available archive is next-20261204. **Proposed/review:** earlier linux-mm discussions recorded in the 09:18 checkpoint (MGLRU report, shmem/HugeTLB/list_lru/zram/vmalloc) remain proposals/reports unless a specific accepted commit is confirmed; this checkpoint does not promote them.
- Evidence-backed observations: (1) large-folio correctness now spans swapoff, HMM offsets and memcg accounting; a repeated set of fixes supports a folio-granularity correctness concern, not a claim that all large-folio paths are defective. (2) reclaim-related deadlocks can arise in deferred freeing/workqueue scheduling, not only vmscan selection. (3) DAMON policy walkers and hibernation/freezer interaction show that memory-management control loops must respect system-sleep lifecycle. These are scoped engineering interpretations based on the cited merge description, not broad performance claims.
- Source archaeology: exact merge descriptions and subcommit diff inspected through Linus tree history and commit objects. No local kernel clone was available; no git log/blame command is claimed. Pinned implementation baseline for lesson is v7.4-rc6. No full kernel build, MGLRU benchmark, cgroup stress, KUnit, kselftest, fault injection, HMM, DMA or physical hardware test was run.
- Next: Lesson 44 — memory cgroups, container memory isolation, OOM behavior and memory accounting internals.


## Checkpoint — 2026-12-07 12:16 IST — Lesson 44 memory cgroups and OOM

- Reconciled `main` before authoring: Lesson 43 is the latest sequential lesson; curriculum and progress identify Lesson 44 as next. Interview bank ends at Question 556. The six learning paths and driver lifecycle/capstone track are present. Recent repository commits were inspected; no Lesson 44 existed.
- Added [Lesson 44 — Memory Cgroups, Container Isolation, OOM and Memory Accounting](lessons/00-foundations/lesson-44-memory-cgroups-container-isolation-oom-accounting.md). Covers cgroup v2 hierarchy, memory.min/low/high/max, memory.current/peak/stat/events/local/pressure/swap, charge/reclaim/OOM boundaries, task/page ownership, kernel memory caveats, audio/DSP/PCIe integration and shared versus per-context device pools. Includes nine source/API/debug/design questions in the lesson knowledge check, five failure-first scenarios, exercises and a validation matrix.
- Added interview questions 557–566 (4 fundamentals, 3 source/API, 2 staff debugging, 1 architecture trade-off), with answer checkpoints and cross-links. Previous endpoint 556; intended numbering is 1–566. File update/fetch-back verifies content, but this connector did not execute a full semantic duplicate scan.
- Lab: documented a bounded disposable-VM cgroup experiment and read-only inspection commands. No cgroup limits were changed, no memory pressure/OOM experiment was run, and no KUnit/kselftest/kernel/hardware test is claimed.
- Upstream checkpoint 2026-12-07 12:16 IST: kernel.org mainline v7.4-rc6 (Dec 6); stable 7.3.8 (Dec 6); LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194 (Dec 6); linux-next next-20261204 (Dec 4). Sources: https://www.kernel.org/ and https://kernel.org/releases.html. No newer linux-next snapshot was confirmed.
- Since the 11:15 checkpoint, no later Linus merge or linux-next snapshot was independently verified in this run. **No material new MM/memcg delta** is asserted. The following recent merged-mainline briefing items remain useful context, not new since-11:15 discoveries: (1) MM fixes merge [92d2746e](https://github.com/torvalds/linux/commit/92d2746e2e6169138918209a813a4dbc14eaa473), including large-folio swapoff/HMM/memcg/DAMON fixes; (2) large swap-in folio race [65f208e1](https://github.com/torvalds/linux/commit/65f208e1e60850d6cb812661289d67ac12da37cd), which now rejects a no-longer-fully-mappable folio and retries smaller; (3) slab/kvfree_rcu merge [b51cf74e](https://github.com/torvalds/linux/commit/b51cf74eaf619ad60b5334d112c12e40eb6eb664), including reclaim deadlock prevention and boot-parameter compatibility; (4) BPF fixes merge [f675d60](https://github.com/torvalds/linux/commit/f675d60), including skb transport-header correctness; (5) I2C fixes merge [9d6d8bd](https://github.com/torvalds/linux/commit/9d6d8bd) and block/io_uring fixes merges [b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4), [29217cb](https://github.com/torvalds/linux/commit/29217cb) visible in Linus history on Dec 5–6. These are merged into mainline development, not automatically present in all stable/LTS branches.
- **Trend observations (bounded interpretation):** (a) folio-granularity correctness crosses swapoff, HMM and memcg; (b) reclaim progress depends on deferred freeing/workqueue behavior as well as vmscan; (c) device memory lifetime remains orthogonal to task/cgroup lifetime. Evidence: cited MM/slab merges and cgroup-v2 ABI. These do not prove a new universal kernel trend.
- Source archaeology: read prior checkpoint, v7.4-rc6 cgroup-v2 documentation/source links, merge descriptions and Linus history. No local clone was available; no local git log/blame command is claimed. Current source implementation baseline v7.4-rc6. Proposed/review items remain separate; no new patch is promoted.
- Next: Lesson 45 — kernel memory accounting, slab/page-cache ownership and cgroup lifecycle edge cases.


## Checkpoint — 2026-12-07 13:15 IST — Lesson 45 memory accounting and object lifetime

- Re-read the previous checkpoint, curriculum, README, driver track and interview bank on `main`. Lesson 44 was the latest completed lesson; bank endpoint was Question 566. Six learning paths and the driver lifecycle/capstone track remain present.
- Added [Lesson 45 — Kernel Memory Accounting, SLUB, Page Cache and Cgroup Lifecycle](lessons/00-foundations/lesson-45-kernel-memory-accounting-slab-page-cache-and-cgroup-lifecycle.md). New scope: task membership versus charge ownership, page-cache folio lifetime, SLUB live objects versus slab pages, socket/kernel allocation accounting, RCU-delayed release, device/firmware resource ownership, teardown and validation. It deliberately does not repeat Lesson 43 reclaim algorithms or Lesson 44 cgroup controls.
- Added Questions 567–576: 4 fundamentals, 3 source/API, 2 staff debugging and 1 architecture trade-off, with answer checkpoints and cross-links. Prior bank endpoint 566; intended endpoint 576. Exact semantic duplicate scan not independently performed.
- Labs are observational shell exercises for page cache, slab and cgroup counters. No lab, kernel build, cgroup stress, KUnit/kselftest, fault injection, DMA or physical hardware test was executed in this run.
- Source baseline is v7.4-rc6 with pinned links to memcontrol.c, slub.c, filemap.c, vmscan.c, page_alloc.c, cgroup-v2 ABI and DMA API. Source archaeology workflow is documented; no local clone, git log or git blame execution is claimed.
- Upstream checkpoint at 13:15 IST: kernel.org lists mainline v7.4-rc6 (2026-12-06), stable 7.3.8 and LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194 (all 2026-12-06); linux-next next-20261204 (2026-12-04). Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Since the 12:16 checkpoint, no newer linux-next snapshot or additional relevant mainline merge was independently confirmed. **No material new MM/accounting delta** is asserted. Relevant existing merged-mainline context remains the 92d2746e MM fixes merge (large-folio swapoff/HMM/memcg/DAMON), 65f208e1 large swap-in folio mappability fix and b51cf74e slab/kvfree_rcu fixes. These are not newly discovered this run and are not asserted present in every stable/LTS branch.
- Trend interpretation (bounded): (1) folio-level charge/reclaim correctness must be reasoned across shared mappings and migration; (2) SLUB and RCU delay physical reuse beyond logical object release; (3) device transaction lifetime is orthogonal to task/cgroup/object accounting. These are architectural observations, not claims of a new upstream trend.
- linux-next remains an integration snapshot, not released functionality. Previously recorded proposed/review MM items remain unpromoted absent a verified merge. Kernel.org release status verified from current archive; no fresh maintainer thread with a new memory-accounting rationale was confirmed.
- Lesson file commit: 7b2ab36372008dbe61aa02d14d5c35b444316f79. No tests are claimed.
- Next: Lesson 46 — page cache, writeback, direct I/O, folio lifecycle and filesystem memory interactions (avoid duplicating generic reclaim).


## Checkpoint — 2026-12-07 14:12 IST — Lesson 46 page cache, writeback and direct I/O

- Re-read the previous 13:15 checkpoint, progress, curriculum, Lesson 45, interview bank, driver track and README on GitHub `main`. Latest completed lesson was 45; interview bank endpoint was 576. Added Lesson 46 without replacing prior material.
- Added [Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory Interactions](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md). New focus: buffered read/write, folio/XArray cache lifecycle, dirtying/writeback, dirty throttling, readahead, fsync durability, O_DIRECT alignment/coherency, iomap, bio/blk-mq/NVMe, mmap/truncate races and reset/error propagation. It avoids repeating Lesson 45's generic ownership/accounting treatment.
- Added Questions 577–586 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off), with answer checkpoints and cross-links. Previous endpoint 576; intended endpoint 586. Number sequence was extended; a full semantic duplicate scan was not run.
- Updated root README, masterclass README, curriculum, progress, interview bank, driver engineering track and this upstream watch. Six learning paths and driver lifecycle/capstone are retained.
- **Release status verified at 14:12 IST:** kernel.org lists mainline v7.4-rc6 (2026-12-06), stable 7.3.8 (2026-12-06), LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06), and linux-next next-20261204 (2026-12-04). Sources: [kernel.org current archive](https://www.kernel.org/) and [release lifecycle](https://www.kernel.org/releases.html).
- Compared Linus repository's latest visible commits with the prior checkpoint. The visible head remains v7.4-rc6 commit [292ac9b6](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364); relevant merge context remains [VFS fixes 96a5c140](https://github.com/torvalds/linux/commit/96a5c140c94b2ffddc7396ad04190161c6caa87a), [block/io_uring fixes 29217cb](https://github.com/torvalds/linux/commit/29217cb), [scheduler hotplug fixes bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), [BPF fixes f675d60](https://github.com/torvalds/linux/commit/f675d60c148fd68d967d27270c79c75ad665d9c1) and [locking fixes 0086c6d8](https://github.com/torvalds/linux/commit/0086c6d89f196036895781359a9e067f37fcb9c7). These are mainline merge context, not claims of new filesystem feature changes since 13:15.
- **Delta assessment:** no newer linux-next snapshot or additional relevant VFS/block/NVMe merge independently confirmed since 13:15. No new storage-specific change is asserted. Existing commits are context only, not a fresh 3–8 item change list. No linux-next/proposed item is described as released.
- **Bounded trend interpretation:** (1) folio-based page-cache lifecycle requires coordination across mmap, buffered I/O, truncate and writeback; (2) durability is an end-to-end contract spanning filesystem ordering, block flush/FUA and device cache behavior; (3) direct I/O trades page-cache overhead for stricter alignment, pinning and coherency obligations. These are architectural observations, not new trend claims.
- Source archaeology: inspected Lesson 45 and its checkpoint, repository commit history, current Linus commit listing and pinned v7.4-rc6 filemap/page-writeback/iomap/blk-mq source entry points. No local kernel clone, git blame or new lore maintainer rationale was available/claimed. Exact filesystem-specific call paths must be confirmed in the relevant filesystem source.
- **Validation:** lesson labs document fio, VM counters and trace-cmd. No fio, trace-cmd, kernel build, filesystem fault injection, KUnit/kselftest, NVMe reset or physical storage/power-loss test ran.
- Lesson commit: `58201fae77f7c5cef17597412543efa05c589566`.
- Next: Lesson 47 — Block Layer and NVMe: blk-mq queues, tags, DMA, IRQs, timeout, reset and recovery.


## Checkpoint — 2026-12-07 15:12 IST — Lesson 47 blk-mq and NVMe

- Re-read main before starting: latest completed lesson was 46, its source file exists, interview bank endpoint was 586, and last upstream checkpoint was 14:12 IST. Confirmed Lesson 47 did not exist before creation.
- Added [Lesson 47 — Linux Block Layer and NVMe: blk-mq, DMA, Completion and Recovery](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md). Focus: bio/request boundaries, blk-mq software/hardware contexts and tags, NVMe SQ/CQ, DMA address domains, MSI-X/polling, timeouts, abort, reset, stale completion, surprise removal, power and interconnect backpressure.
- Added Questions 587–596 (4 fundamentals, 3 source/API, 2 staff debugging and 1 architecture trade-off) with answer checkpoints and cross-links. Previous endpoint 586; new intended endpoint 596. Sequence is continuous; semantic duplicate detection was not automated.
- Updated README, masterclass README, curriculum, progress, upstream watch, interview bank and driver engineering track. Six learning paths and driver lifecycle/capstone remain documented.
- Release status verified 15:12 IST: kernel.org lists mainline v7.4-rc6 (2026-12-06), stable 7.3.8 (2026-12-06), LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06), and linux-next next-20261204 (2026-12-04). Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Compared with the 14:12 checkpoint. No newer linux-next snapshot is listed. No additional NVMe/blk-mq-specific Linus merge or maintainer pull/review with a verifiable exact commit was independently confirmed; no material new storage delta is asserted. Prior VFS/block/io_uring context remains context, not a new change list. Proposed/review work is not promoted to merged/released status.
- Bounded trend interpretation: (1) blk-mq queue topology, IRQ affinity and NUMA locality must be measured together; (2) queue depth trades throughput against tail latency and recovery drain complexity; (3) device DMA quiescence is separate from host request cancellation. These are engineering observations, not new trend claims.
- Source archaeology: inspected prior checkpoint, Lesson 46 and pinned v7.4-rc6 blk-mq/NVMe source entry points. No local kernel clone, git log/blame or new lore review rationale was available; lesson includes commands for that archaeology.
- Validation: labs are documented. No kernel build, fio, trace-cmd, NVMe reset, KUnit, blktests, kselftest, PCIe hot-remove or physical storage test was run.
- Lesson commit: 21b458be5a7c05f965ce417168a54008b723c62d.
- Next: Lesson 48 — NVMe multipath, namespaces, reservations, ANA and fault-tolerant storage (avoid repeating blk-mq fundamentals).

## Checkpoint — 2026-12-07 16:12 IST — Lesson 48 NVMe multipath and ANA

- Re-read main before authoring: Lesson 47 exists and is the latest completed lesson; interview bank ends at Question 596; previous upstream checkpoint is 15:12 IST. Confirmed Lesson 48 path did not exist before creation.
- Added [Lesson 48 — NVMe Multipath, Namespaces, ANA, Reservations and Fault-Tolerant Storage](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md). New focus: subsystem/controller/namespace/path identity, namespace heads, ANA states, path policy, requeue, SRCU and asynchronous lifetime, reservations, ambiguous write completion, failover and validation. Does not repeat Lesson 47 blk-mq fundamentals.
- Added Questions 597–606 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with answer checkpoints and cross-links. Previous endpoint 596; new endpoint 606. Numbering is continuous by construction; no automated semantic duplicate scan was run.
- Updated README, masterclass README, curriculum, progress, upstream trend watch, interview bank and driver engineering track. Six learning paths and dedicated driver lifecycle/capstone remain retained.
- Release status checked 16:12 IST: kernel.org lists mainline v7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06), and linux-next next-20261204. Sources: [kernel.org archive](https://www.kernel.org/) and [release lifecycle](https://www.kernel.org/releases.html).
- Previously merged-mainline NVMe work newly surfaced by deeper source search (the merge predates the 15:12 checkpoint, so it is not a new post-checkpoint change): [NVMe pull merge 9125f5e1](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d), dated 2026-12-03. Maintainer summary includes ANA timer teardown, delayed path removal and path activation latency fixes; PCIe resume when MMIO is slow to return; missed doorbell after passthrough; dma-buf size/SG bounds; NVMe/TCP polling socket lifetime and R2T length checks; FC reconnect/teardown; reservation-report fixes. Classified merged mainline, not assumed present in stable/LTS.
- Review rationale: [November 19 multipath review](https://lists.openwall.net/linux-kernel/2026/11/19/1363) explains per-namespace SRCU grace-period serialization. The reviewed approach overlaps grace periods while preserving the requirement that no-path bios reach requeue processing before it runs. [November 10 patch discussion](https://lists.openwall.net/linux-kernel/2026/11/10/2791) includes author-reported measurements, not reproduced here.
- Trend observations, deliberately scoped: (1) asynchronous lifetime/teardown recurs across ANA timers, FC reconnect and TCP polling socket use-after-release; (2) bounds/input validation recurs across dma-buf SG, R2T, fabrics timeout and reservation report paths; (3) recovery correctness includes slow MMIO restoration and doorbell publication, not just command timeout. Multiple related fixes in one pull indicate an emerging focus, not a proven multi-release trend.
- linux-next remains next-20261204, not released functionality. Proposed/review posts are historical rationale; merge classification comes from the later mainline pull. No claim that every v7.4-rc6 fix is backported.
- Source archaeology: inspected exact Linus merge commit and maintainer pull summary plus multipath review rationale. No local kernel clone, local git log/blame, complete lore archive session or physical NVMe multipath setup was available.
- Validation: read-only sysfs/nvme-cli/trace labs and disposable dual-path procedure documented. No kernel build, KUnit, blktests, nvme-cli execution, NVMe-oF target, dual-path hardware, failover injection or physical storage test ran.
- Lesson commit: 0c0d9b8cf4ed9877d815b51b8070dcc6f29fd00b.
- Next: Lesson 49 — NVMe-oF transports and target architecture (TCP/RDMA/FC, queue/connect lifecycle, authentication, target namespaces, configfs and security).


## Checkpoint — 2026-12-07 17:15 IST — Lesson 49 NVMe over Fabrics

- Re-read `main` before authoring. Verified Lesson 48 exists and is the latest sequential lesson; its checkpoint is 16:12 IST. Interview bank ended at Question 606. Confirmed the Lesson 49 destination did not exist before creation.
- Added [Lesson 49 — NVMe over Fabrics: TCP, RDMA, Fibre Channel and Target Architecture](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md). Covers host/target roles, NQN/subsystem/controller/port/namespace, Connect and I/O queue lifecycle, TCP/RDMA/FC transport differences, nvmet configfs, host ACLs, DH-HMAC-CHAP, security boundaries, target backend and transport teardown, request/queue/auth lifetime, observability and disposable loopback/TCP labs.
- Added Questions 607–616 (4 fundamentals, 3 source/API, 2 staff debugging, 1 architecture trade-off), with concise answer checkpoints and cross-links. Bank now ends at 616; the new numeric range is continuous. No automated semantic duplicate detector was run.
- Upstream status checked 17:15 IST: kernel.org reports mainline 7.4-rc6 (2026-12-06), stable 7.3.8 (2026-12-06), LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06). linux-next latest indexed snapshot is next-20261204 (2026-12-04); no newer snapshot was found. Sources: https://www.kernel.org/, https://www.kernel.org/releases.html, https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/.
- Compared with 16:12 checkpoint. Linus mainline still has the Dec 3 NVMe pull [9125f5e11f5f22500bda18311a09df4a6b13665d](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d); it predates the previous checkpoint and is not mislabeled as a new merge. Its maintainer summary includes TCP socket/request lifetime, R2T bounds, target header digest, PCIe resume/doorbell, dma-buf SG bounds, FC teardown and ANA fixes.
- **Proposed/review, not merged/released:** (1) [NVMe/TCP timed-out request UAF, v7 (Dec 5)](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/): timeout while CONNECTING can complete/free bio while send references/receive parser still refer to request; patch retires CID and detaches transport references under queue/socket locks. (2) [nvmet cross-queue auth-state serialization (Dec 5)](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/): controller-wide DH-HMAC-CHAP key replacement can race with another queue's AUTH command; proposed controller mutex. Author reports KASAN reproduction and AI-assisted drafting; one report is not an AI engineering trend. (3) [NVMe/TCP NIC-topology-aware queue scaling v6 (Dec 7)](https://lore.kernel.org/linux-nvme/): proposed queue topology/queue-info export; no accepted commit identified. (4) [nvme-fabrics sysfs mutex deadlock fix (Dec 7)](https://lore.kernel.org/linux-nvme/20261206-fix-krn-2026-0010-v1-1-2b3188ac1d78@windriver.com/): proposed lock nesting correction; verify lifetime/serialization before treating dropping a mutex as safe. (5) [nvme-pci dma-buf map memcg charging (Dec 7)](https://lore-kernel.gnuweeb.org/linux-nvme/topics_new.html): listed as a proposal; not merged functionality.
- **Trend interpretation, bounded confidence:** multiple independent recent NVMe reports touch asynchronous request/socket/queue lifetime, cross-queue shared authentication state, sysfs lock nesting and transport input/resource bounds. This supports a near-term review focus on lifetime/locking/bounds in fabrics, not yet a multi-release trend. Queue topology-aware scaling is a separate performance proposal. AI assistance appears explicitly in one patch report; no broad trend claim is made.
- Source archaeology: inspected v7.4-rc6 pinned host/target source entry points, the Dec 3 mainline merge summary, current linux-nvme lore topic index and the full Dec 5 TCP UAF and target-auth patch reports. Connector access does not provide a local kernel clone; no local git blame or full local build/test is claimed.
- Validation: lesson provides read-only inventory plus disposable nvmet loopback and two-VM TCP procedures. No kernel build, nvmet setup, nvme-cli execution, TCP/RDMA/FC data transfer, authentication exchange, network fault injection, KUnit, blktests or physical hardware test ran.
- Lesson commit: `786d34ba2bfee1cbef527ddf9d46e7ccd9df38f9`.
- Next sequential lesson: Lesson 50 — NVMe-oF security, authentication, TLS/network isolation, discovery and multi-tenant resource governance, avoiding repetition of transport fundamentals.


## Checkpoint — 2026-12-07 18:15 IST — Lesson 50 NVMe-oF security and tenant isolation

- Re-read main before authoring. Lesson 49 was latest; interview bank ended at 616. Lesson 50 destination was absent; create-file succeeded without overwriting prior work.
- Added [Lesson 50 — NVMe-oF Security, Authentication, TLS and Multi-Tenant Isolation](lessons/00-foundations/lesson-50-nvme-of-security-authentication-tls-isolation-multitenancy.md). Covers authentication versus authorization versus confidentiality, DH-HMAC-CHAP limits, NQN/ACL policy, configfs, secret lifetime and cross-queue synchronization, tenant quotas, transport boundaries and six failure scenarios.
- Added Questions 617–626: four fundamentals, three source/API, two staff debugging, one architecture trade-off. Bank endpoint 626; no semantic duplicate detector was run.
- Kernel.org at 18:15 IST: mainline v7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261204. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html. No release/snapshot delta from 17:15.
- No newer mainline NVMe security merge or linux-next snapshot independently verified. The [Dec 5 cross-queue authentication serialization report](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/) remains proposed/review, not merged/released. The [Dec 5 TCP timeout lifetime proposal](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/) also remains review context. Dec 3 NVMe merge predates last checkpoint and is not new.
- Bounded observations: recurring asynchronous lifetime/shared-state/locking review issues, separate identity/authz/confidentiality controls, and one disclosed AI-assisted patch (not an industry trend).
- Source archaeology: pinned v7.4-rc6 nvmet/configfs/host/key documentation and inspected Dec 5 auth report as proposal. No local kernel clone/git blame or independent KASAN reproduction.
- Validation: disposable-VM ACL, optional auth and per-hop confidentiality procedure documented. No build, nvmet setup, nvme-cli connection, CHAP/TLS, negative test, KUnit, blktests, fuzzing, RDMA/FC or hardware test ran.
- Lesson commit: 8a2a32c0b1dd21287ce8a080e99fc61f1032c50c. Next: Lesson 51 — NVMe-oF operational resilience/performance: discovery, reconnect/backoff, queue topology, multipath, observability and SLOs.

 
## Authoritative continuation checkpoint — 2026-12-07 19:19 IST

Repository inspection before this run:
- Branch requested and updated: main.
- Lesson 50 exists at the expected path; Lesson 51 did not exist and was created without replacing prior lessons.
- Interview bank ends at Questions 617–626; appended 627–636. The bank's visible numbered sequence now reaches 636; a full independent duplicate/gap scan was not run.
- The README and lesson 50 content describe Lesson 50 as latest, while this progress ledger's older top-level checkpoint still contains stale Lesson 33-era pointers. This checkpoint supersedes those stale pointers; historical rows below were not rewritten.
- Six learning paths and the driver lifecycle/capstone track remain in place.

### Lesson 51 — NVMe-oF operational resilience, recovery and performance engineering
- Source baseline: Linux v7.4-rc6, tag 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers discovery versus Connect/controller/queue/namespace lifecycle, bounded exponential backoff and jitter, retry budgets, timeout propagation, ANA and multipath, queue/CPU/NIC NUMA locality, p99/p99.9 methodology, observability, DMA/request lifetime and recovery.
- Added source walkthrough links for NVMe core, fabrics, TCP, RDMA, FC, multipath, nvmet and blk-mq, pinned to v7.4-rc6.
- Includes safe observational commands, a disposable-lab performance plan, failure-first scenarios, design trade-offs, KUnit/kselftest/fault-injection strategy and beginner/intermediate/advanced exercises.
- No kernel build, NVMe-oF connection/target, fio benchmark, fault injection, KUnit, kselftest or physical hardware test was performed. Commands are documented, not claimed executed.
- Next sequential lesson: Lesson 52 — Linux Networking Data Path for NVMe-oF: NAPI, GRO/GSO, RSS/RPS/XPS, qdisc, TCP congestion, socket memory and zero-copy trade-offs.


## Authoritative continuation checkpoint — 2026-12-07 20:15 IST

Repository inspection before this run:
- Requested branch: main. Lesson 51 was the latest lesson present at the expected path; Lesson 52 was absent. Lesson 52 was created as a new file; prior lesson files were not replaced.
- Interview bank ended at Question 636. Added Questions 637–646 for NAPI, RSS/RPS/RFS/XPS, TCP stream parsing, DMA ownership, NAPI completion races, offloads, p99 diagnosis, NIC reset/page-pool lifetime and audio/network placement. The prior bank's historical numbering was preserved.
- The old README and masterclass README still contained stale latest-lesson pointers; new dated continuation checkpoint appended rather than rewriting historical milestone paragraphs.
- Six learning paths and the driver lifecycle/capstone track remain retained.

### Lesson 52 — Linux Networking Data Path for NVMe-oF
- Source baseline: Linux v7.4-rc6, tag 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers NIC RX/TX data paths, NAPI poll/budget and interrupt rearm, GRO/GSO/TSO, RSS/RPS/RFS/XPS, TCP stream reassembly, NVMe/TCP PDU parsing, socket backpressure, page_pool, DMA ownership, zero-copy trade-offs and CPU/NUMA placement.
- Includes read-only NIC/queue/softirq/TCP inventory labs, optional disposable performance experiment, five failure-first scenarios, five non-obvious engineering challenges and beginner/intermediate/advanced/staff exercises.
- Validation limitation: lesson content and commands were published; no kernel build, traffic benchmark, trace capture, KUnit, kselftest, NIC reset, DMA teardown or physical NIC/audio/DSP test was executed.
- Lesson commit: 4497077e989775a430cb899719b8f3f3bcf74bbd. Next: Lesson 53 — Linux TCP internals and congestion control for NVMe-oF: socket lifecycle, ACK/retransmit, RTO, pacing, qdisc, BBR/CUBIC and end-to-end latency budgets.



## Authoritative continuation checkpoint — 2026-12-07 21:10 IST

Repository inspection:
- Branch: `main`; Lesson 52 was the latest sequential lesson before this run.
- Interview bank ended at Question 646; added Questions 647–656 (10 new, topic-specific questions).
- Previous upstream checkpoint: 20:15 IST, 2026-12-07.
- Six learning paths and driver lifecycle/capstone remain present.

### Lesson 53 — Linux TCP internals and congestion control
- Added [Lesson 53](lessons/00-foundations/lesson-53-linux-tcp-internals-congestion-control-pacing-nvmeof.md), source baseline Linux v7.4-rc6.
- Covers TCP send/ACK/timer paths, rwnd/cwnd/pacing/qdisc, CUBIC versus BBR, RTO/recovery, NVMe/TCP command deadline boundaries, socket/transport lifetime, observability and mixed audio/DSP/storage workload diagnosis.
- Includes read-only labs and a disposable veth/netns/iperf3 experiment plan; no results are fabricated.
- No kernel build, iperf3/netem run, NVMe-oF test, KUnit, kselftest or hardware test was executed.
- Lesson commit is recorded in GitHub history.

### Next
Lesson 54 — qdisc, traffic control, AQM, ECN, BQL and network backpressure for NVMe-oF/audio latency.


## Authoritative continuation checkpoint — 2026-12-07 22:14 IST

Repository inspection on `main` before authoring:
- Lesson 53 was the latest sequential lesson; Lesson 54 did not exist at its target path. Added Lesson 54 as a new file; no prior lesson was overwritten.
- Interview bank ended at Question 656. Added Questions 657–666 (10 topic-specific questions: four fundamentals, three source/API, two debugging and one design trade-off).
- Read the prior 21:10 IST upstream checkpoint and compared current kernel.org/mainline information.
- Six learning paths and the dedicated driver lifecycle/capstone track remain retained.

### Lesson 54 — qdisc, traffic control, AQM, ECN, BQL and backpressure
- Source baseline: Linux v7.4-rc6, tag `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers qdisc enqueue/dequeue, FIFO/fq/fq_codel/CoDel/RED, HTB/TBF, ECN, shaping versus policing, BQL and the NIC TX completion contract.
- Includes read-only interface/qdisc/BQL inventory, disposable network-namespace/veth experiment, failure-first debugging, BQL reset/old-completion race, runtime PM, audio/DSP contention, validation strategy and four exercise levels.
- Lesson commit: `1c32657e5d87123a6aacc979776100329970bb2c`.
- Interview questions 657–666 appended. No claim is made that the whole legacy bank has been re-counted or normalized.

### Validation honesty
- Lesson and lab commands are published.
- No qdisc lab, physical interface configuration, iperf/netem benchmark, kernel build, KUnit, kselftest, NIC reset, DMA, audio/DSP or physical hardware test was executed in this authoring run.
- veth lab is explicitly scoped to a disposable VM and includes cleanup.

### Next sequential lesson
**Lesson 55 — Linux network device TX/RX driver lifecycle and queue correctness:** ndo_start_xmit, skb ownership, DMA mapping, descriptor rings, BQL, NAPI completion, queue stop/wake, XDP interaction, reset/remove and generation-safe teardown.


## Authoritative continuation checkpoint — 2026-12-07 23:10 IST

Repository inspection before authoring:
- Requested branch: `main`; latest commit before this run was `8bf3cec511a0bfd1351882391f868036a935a96d` (Lesson 54 supporting updates).
- Read the prior upstream checkpoint and the curriculum/driver capstone ledgers. Lesson 55 was listed as next, but its lesson file did not exist at the required path. Capstone 15 already described the NIC TX/BQL lifecycle; this lesson expands that existing capstone into a source-guided end-to-end TX/RX driver lesson rather than duplicating qdisc/AQM content.
- Interview bank ended with Questions 657–666; appended 667–676. Ten new entries: four fundamentals, three source/API, two staff debugging and one architecture trade-off. Existing bank numbering and content were preserved.
- Six learning paths and dedicated driver lifecycle/capstone track remain retained.

### Lesson 55 — Linux network device TX/RX driver lifecycle and queue correctness
- Added [Lesson 55](lessons/00-foundations/lesson-55-linux-network-device-tx-rx-driver-lifecycle-queue-correctness.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers netdevice TX dispatch, skb ownership/NETDEV_TX_BUSY, DMA mapping and descriptor publication, BQL, stop/wake race, RX descriptors, NAPI/GRO/page_pool, reset/remove, runtime PM and stale completion lifetime.
- Includes generic call-path landmarks, ixgbe as one concrete implementation example, read-only NIC inventory, tracefs/source archaeology labs, failure matrix, KUnit/kselftest/fault-injection plan and beginner through staff exercises.
- Lesson commit: `60d6291906772ac286167e84a13d79276c3beedf`.

### Upstream checkpoint — 2026-12-07 23:10 IST
- kernel.org: mainline 7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 are marked EOL on the archive. Latest listed linux-next: next-20261204. Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- Linus mainline tag is `v7.4-rc6`, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. The 7.4-rc6 announcement asks maintainers to keep testing and prepare 7.5 pull requests early; it describes drivers, networking and selftests as prominent areas. https://lists.openwall.net/linux-kernel/2026/12/06/1496
- Merged mainline context in rc6 includes TCP fixes (CA module refcount, SYN_RECV race, tcp_metrics partially updated entry), skb checksum metadata fix in bpf_redirect_neigh, mlx5e ARFS NULL dereference, hinic firmware VLAN-filter probe tolerance, stmmac AXI burst-length initialization, r8169 RX overflow interrupt ordering, plus sched_ext locking/selftests and tracing fixes. Release-candidate contents are mainline merged, not automatically backported to stable/LTS.
- Proposed/review only: netdev list includes io_uring zcrx RX DMA alignment validation; e100 control-buffer-list use-after-free fix; Rust net/PHY callback access proposal; netxen series proposing DMA barriers, stats alignment, NAPI rearm, BQL, napi_alloc_skb/rx_copybreak and doorbell batching. Listing: https://lore-kernel.gnuweeb.org/netdev/topics_new.html. These are not described as merged or released.
- Trend observations: recurring NIC correctness work spans DMA ordering, interrupt rearm and callback lifetime; firmware capability handling should degrade only where the feature is optional (hinic); Rust networking abstractions remain under review and should be judged by actual merged API scope; NAPI/BQL improvements are proposals until accepted. No claim of a new industry trend from one patch series.
- Source baseline links in Lesson 55 pin netdevice, net/core/dev.c, DMA API, NAPI/page_pool docs and ixgbe implementation to v7.4-rc6. No local clone/git blame or independent hardware reproducer was available; code-path claims are separated from device-specific hypotheses.

### Validation honesty
- Lesson, source links and commands published.
- No kernel build/module load, NIC traffic benchmark, trace capture, DMA mapping test, NIC reset/hot-unplug, KUnit, kselftest or physical NIC/audio/DSP test was executed in this run. Lab commands are instructions only.

### Next lesson
**Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing:** attach modes, verifier constraints, redirect/devmap/cpumap, UMEM ownership, fill/completion rings, DMA/IOMMU constraints and teardown.


## Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing
- Added Lesson 56 at lessons/00-foundations/lesson-56-xdp-af-xdp-page-pool-zero-copy-packet-processing.md; documented source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers XDP modes/actions, RX/NAPI and redirect flush, AF_XDP FILL/RX/TX/COMPLETION rings, UMEM ownership, need-wakeup, copy versus driver zero-copy, page_pool, DMA/IOMMU, alignment/headroom/multi-buffer, reset/unbind/hot-unplug and validation.
- November 10 AF_XDP page-pool memory-provider series is explicitly proposed/review only, not v7.4-rc6 functionality.
- Lesson commit: dd895afb0134acdd9713f2472f1cb24c4683fc54. Interview additions: 677–686.

### Upstream checkpoint — 2026-12-08 00:10 IST
- kernel.org: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261204; 5.15.227 and 5.10.276 EOL. https://cdn.kernel.org/ and https://www.kernel.org/releases.html
- Merged mainline: net-7.4-rc6 merge 007722b8211f7b34fdf21b1e6a9c32497633ea29 includes NAPI timer cleanup on deletion, xen-netfront XDP RXQ unregister before page_pool destruction, bnxt page_pool recycle-ring sizing, ice/iavf RSS hash behavior and mlx5e ARFS NULL dereference fix. https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/007722b8211f7b34fdf21b1e6a9c32497633ea29
- Proposed/review: AF_XDP page-pool memory-provider series (2026-11-10), not baseline: https://lore.kernel.org/netdev/20261115131314.2d3ab96f@kernel.org/
- No build, XDP/AF_XDP execution, selftest, benchmark, DMA/IOMMU, reset/hot-unplug, KUnit, kselftest or hardware validation ran.


## Lesson 57 — BPF verifier, maps, BTF, CO-RE and production XDP (2026-12-08 01:12 IST)
- Repository inspected on main before authoring: Lesson 56 exists; Lesson 57 did not. Interview bank ended at 686. Last upstream checkpoint was 2026-12-08 00:10 IST.
- Added Lesson 57 pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers verifier abstract state/proofs, BPF_PROG_LOAD path, map semantics/concurrency, BTF/CO-RE, libbpf deployment, XDP production lifecycle, security, map migration, verifier failure diagnosis and silicon/SoC observability.
- Labs: kernel BTF/feature inventory, reproducible libbpf-bootstrap checkout/build workflow, intentional verifier rejection/fix, BPF selftests. Commands and expected observations documented; not executed.
- Interview bank appended Questions 687–696: 4 fundamentals, 3 source/API, 2 staff debugging, 1 architecture trade-off. Existing entries preserved.
- Six learning paths retained. Dedicated driver lifecycle/capstone track extended with BPF/XDP production deployment and lifecycle checks.

### Upstream checkpoint — 2026-12-08 01:12 IST
- kernel.org: mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest listed linux-next next-20261204; 5.15.227 and 5.10.276 EOL. Sources https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- Merged mainline: BPF fixes merge f675d60; adjacent merged fixes b940234 and 90224f1 address skb transport-header metadata around ESP offload/decapsulation.
- BPF-next only: verifier passes/equations (2bf3351 and 4bac3a5), many-main-program load preparation (8021b5d), cancellation semantics (c846c98), and sockmap correctness merge. These are not v7.4-rc6 functionality.
- Trends: verifier analysis precision/resource handling across multiple bpf-next commits; uniform cancellation semantics across runtime failure modes; packet metadata correctness across two merged fixes; multi-main loading preparation remains bpf-next.
- No verifier build/test, BPF selftest, BPF_PROG_LOAD, XDP attach, benchmark, KUnit or hardware test ran.

### Validation and next step
- Lesson, links, commands and question bank updates published. All labs remain unexecuted.
- Next: Lesson 58 — BPF tracing and observability (tracepoints, kprobes/fentry, BTF attach, ringbuf/perfbuf, bpftrace and production overhead).


## Lesson 58 — BPF tracing and production kernel observability (2026-12-08 02:12 IST)
- Inspected main: Lesson 57 present; Lesson 58 absent; interview bank ended at 696; last upstream checkpoint 01:12 IST.
- Added Lesson 58 pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers tracepoints, ftrace, fentry/fexit, kprobes/kretprobes, raw tracepoints, ringbuf/perf output, per-CPU aggregates, observer effect, deployment and teardown.
- Includes tracefs inventory, bounded bpftrace observation and audio/network correlation labs. Instructions only; not executed.
- Interview Questions 697–706 added: 4 fundamentals, 3 source/API, 2 staff debugging, 1 architecture trade-off.
- Upstream checkpoint updated 02:12 IST. Archive: v7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; official latest listed linux-next next-20261204.
- No build, trace capture, bpftrace, BPF load/attach, benchmark, tracing/BPF selftest, KUnit, sanitizers or physical audio/NIC/DMA experiment was run.
- Six learning paths and driver lifecycle/capstone track retained.
- Next: Lesson 59 — BPF CO-RE production tooling and telemetry pipeline.


## Lesson 59 — BPF CO-RE production tooling and kernel telemetry pipeline (2026-12-08 03:14 IST)

- Inspected `main` before authoring: Lesson 58 present; Lesson 59 absent; interview bank ended at 706; last upstream checkpoint 02:12 IST.
- Added [Lesson 59 — BPF CO-RE Production Tooling and Kernel Telemetry Pipeline](lessons/00-foundations/lesson-59-bpf-core-production-tooling-kernel-telemetry-pipeline.md), pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers generated skeleton lifecycle, open/configure/load/attach/destroy, versioned event ABI, shared/sharded/per-CPU transport trade-offs, loss accounting, bounded userspace consumption, privilege separation, staged rollout, rollback, map pin/schema migration and failure-first scenarios.
- Labs include pinned v7.4-rc6 source checkout, BTF/toolchain inventory, bpftool skeleton generation and documentation/source inspection. Commands are instructional; not executed.
- Added Interview Questions 707–716 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design), with answer checkpoints and cross-links.
- Six learning paths retained; driver lifecycle/capstone extended with BPF telemetry loader/consumer, link/map/pin lifetime and rollout/rollback checks.

### Upstream checkpoint — 2026-12-08 03:14 IST
- kernel.org front page: mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207. CDN archive listing still shows next-20261204; discrepancy recorded. https://www.kernel.org/ and https://cdn.kernel.org/
- Linus HEAD remains 292ac9b693fa0ccb541abb54c60a8507507ce364 (v7.4-rc6); no new mainline merge delta since 02:12 checkpoint. Existing trace-v7.4-rc5 merge 530b129 and BPF skb metadata fixes b940234/90224f1 are context, not new changes.
- Proposed/review leads from previous checkpoint remain unverified for status transition: tracefs backup-instance lifetime, kprobe-multi inlined-function attachment, weak typed ksyms without BTF, arm64 instruction-sync IPI reduction.
- Trend observations: event schema versioning across independent rollouts; multi-stage telemetry loss accounting; shared/sharded/per-CPU transport topology trade-offs; observer effect across kernel producer and userspace exporter.
- No kernel build, BPF load/attach, BPF selftest, decoder fuzz, benchmark, KUnit, sanitizers or physical hardware test ran.

**Next:** Lesson 60 — Production eBPF telemetry operations: privilege separation, bpffs ownership, map persistence/migration, service supervision, multi-kernel compatibility, quotas and fleet rollout.



## Lesson 60 — Production eBPF telemetry operations and fleet deployment (2026-12-08 04:13 IST)

- Inspected main before authoring: Lesson 59 exists; interview bank ends at Question 716; last upstream checkpoint is 2026-12-08 03:14 IST. Added Lesson 60 at `lessons/00-foundations/lesson-60-production-ebpf-telemetry-operations-fleet-deployment.md`.
- Covers least-privilege loader/collector split, bpffs pins and object references, crash reconciliation, map schema migration, compatibility tuple, capability/LSM/lockdown, resource budgets, auditability, staged rollout, health gates and rollback.
- Failure-first scenarios include daemon crash after pin, BTF/helper mismatch, stale map schema, rollout resource exhaustion and NIC/audio PM while telemetry detaches.
- Added Interview Questions 717–726: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/design; concise answer checkpoints and cross-links included.
- Six learning paths retained; driver lifecycle/capstone extended for BPF service ownership, pin reconciliation, migration, rollout and device-quiescence boundaries.
- Labs are documented only. No build, BPF load/attach, service deployment, fleet rollout, selftest, fuzz, benchmark or hardware validation ran.

### Upstream checkpoint — 2026-12-08 04:13 IST
- kernel.org front page: mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; linux-next next-20261207. CDN mirror still lists next-20261204; retain this index discrepancy. https://www.kernel.org/ and https://cdn.kernel.org/
- Linus HEAD remains v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. No material new mainline merge delta independently confirmed since 03:14.
- Relevant merged mainline context (not new in this checkpoint): trace merge 530b129 and BPF skb metadata fixes b940234/90224f1. These remain relevant to tracing correctness but are not presented as new changes.
- No new BPF subsystem PR/review status transition could be independently verified in this pass. Previous review leads remain proposed/review until their status is checked against an authoritative thread/merge.
- Trend observations: persistent object lifetime differs from daemon lifetime; map schema is an operational ABI; privilege separation and reconciliation are core production concerns; rollout must budget CPU-scaled map memory and downstream event/export queues.
- No evidence-backed AI-assisted kernel engineering trend was verified; no claim made.



## Lesson 61 — BPF security, LSM and multi-tenant isolation
- Added [Lesson 61](lessons/00-foundations/lesson-61-bpf-security-lsm-capabilities-delegation-multi-tenant-isolation.md) on the Linux v7.4-rc6 baseline.
- Covers command/load authorization, capabilities, LSM aggregation, BPF LSM, token/delegation caveats, object ownership, tenant isolation, policy generations, threat modeling and resource governance.
- Failure-first cases include load-vs-attach authorization, policy-map absence/update races, tenant resource exhaustion, kernel/LSM changes and device reset/PM interactions.
- Added Questions 727–736 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with answer checkpoints and cross-links.
- Six learning paths retained; driver lifecycle/capstone extended for privileged loader boundaries, attach authorization, policy generations, tenant resource ownership and device-quiescence separation.
- Labs are documented only. No build, BPF load/attach, BPF LSM policy, token delegation, audit-policy test, KUnit, kselftest, fuzz, benchmark or hardware validation ran.

### Upstream checkpoint — 2026-12-08 05:12 IST
- kernel.org front page: mainline v7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; linux-next next-20261207. 5.15.227 and 5.10.276 are marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/
- Linus HEAD remains v7.4-rc6, 292ac9b693fa0ccb541abb54c60a8507507ce364. No material new mainline merge delta since the 04:13 checkpoint was verified.
- Relevant merged mainline context: BPF fixes pull f675d60 (2026-12-06), including prevention of reopening BPF token inodes, rejection of raw-tracepoint/kprobe-multi links to modules still loading, inode-storage destruction after an RCU grace period, build-id file-read checks and skb metadata/checksum corrections. Pull rationale: https://lore-kernel.gnuweeb.org/bpf/20261206013621.3015100-1-alexei.starovoitov%40gmail.com/ . This is already merged in v7.4-rc6, not a new post-04:13 change.
- Specific security-relevant merged fix: [f6f85b59](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875) delays BPF inode-storage destruction until after an RCU grace period because an RCU path walk could still run a BPF LSM program on an inode after security_inode_free(). This is a concrete policy/object lifetime correction; do not generalize it to all BPF storage types.
- LSM framework v7.4 merge-window rationale: [Paul Moore's 2026-10-16 pull](https://lkml.iu.edu/2610.2/02930.html) describes namespace-related LSM hooks/object blobs/audit records and mount-idmap context. The message states there were no in-tree users for some new hooks at that point, with Landlock and future SELinux/BPF LSM use expected. Treat this as framework rationale, not proof that every LSM consumes every hook.
- Proposed/review leads, not promoted to mainline: [BPF LSM policy-object kfunc series](https://lists.openwall.net/linux-kernel/2026/09/09/2683) and [BPF LSM hook extension discussion](https://kernsec.org/pipermail/linux-security-module-archive/2026-September/059454.html). These are earlier review threads; no current status transition independently confirmed in this pass.
- BPF signing: [next documentation](https://docs.kernel.org/next/bpf/signing.html) describes signature verdict recording and LSM enforcement; it explicitly says signing does not replace capabilities or verifier checks. This is documentation on the next tree, not asserted as v7.4-rc6 behavior.
- Trend observations: (1) BPF object and inode-storage lifetime across RCU/LSM execution is a concrete recurring correctness boundary; (2) LSM hook extensibility is intended to support multiple security consumers but hook contracts must remain LSM-agnostic; (3) signed artifact provenance, authorization, verifier safety and runtime policy are separate controls. These are narrowly scoped observations, not a claim of a new broad BPF security feature.
- Compatibility/validation: compare command/program/attach type, capabilities, namespaces, LSM stack/order, lockdown, BTF/config and distribution backports. Validate BPF LSM selftests, negative permission matrix, RCU policy update/teardown races, token reuse/reopen, concurrent inode path walks, KASAN/KCSAN/lockdep and cross-tenant map/pin access. None ran in this authoring run.
- Source archaeology limits: no local kernel clone/git blame or hardware reproducer was available. Conclusions are bounded to pinned source paths, merge messages and review discussion; no proprietary hardware history inferred.

### Next lesson
Lesson 62 — Linux LSM architecture in depth: SELinux, AppArmor, Landlock, IPE, integrity, audit, stacking and policy lifecycle.


## Checkpoint — 2026-12-08 06:18 IST

- Inspected main before authoring: Lesson 61 is the latest sequential lesson; Lesson 62 did not exist. Read the prior upstream checkpoint (2026-12-08 05:12 IST), curriculum, interview bank, masterclass README, root README and driver lifecycle track.
- Added Lesson 62 — Linux LSM Architecture: SELinux, AppArmor, Landlock, IPE, Stacking and Policy Lifecycle, pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Lesson covers hook registration/dispatch, VFS call paths, LSM ordering/stacking, SELinux/AppArmor/Landlock/IPE policy models, audit, policy lifecycle, firmware/module/audio/PCIe examples, capability mediation proposal analysis, failure-first cases and staged validation.
- Added Questions 737–746 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with answer checkpoints and cross-links.
- Six learning paths retained; driver lifecycle/capstone extended with LSM policy, integrity, userspace/device boundary and hardware-quiescence requirements.
- Labs are documented only. No kernel build, LSM policy enforcement/reload, Landlock selftest, SELinux/AppArmor/IPE test, KUnit, KASAN/KCSAN, QEMU or physical hardware validation ran.
- Upstream snapshot at 06:18 IST: kernel.org mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. Linus HEAD remains 292ac9b693fa0ccb541abb54c60a8507507ce364.
- No new mainline LSM merge since the 05:12 checkpoint was verified. The November 17/18 Landlock capability-mediation series remains proposed/review in the evidence inspected; do not teach security_capable_lsm() as shipped v7.4-rc6 API.
- Next sequential lesson: Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity, module/firmware signatures, keyrings and measured/verified boot.


## Latest verified continuation — 2026-12-08 07:18 IST

[Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity and Firmware Trust](lessons/00-foundations/lesson-63-linux-integrity-ima-evm-fsverity-dmverity-firmware-trust.md) is the latest sequential lesson on main. Interview Questions 747–756 were appended. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 marked EOL. The fs-verity/IPE notification-order fix 28d74059 and stable backport 5f043642 are documented; IPE dm-verity root-hash RCU fix 2776e9c is tracked with target-tree inclusion to verify. Labs documented only; no build, IMA/EVM appraisal, fs-verity/dm-verity, TPM, module/firmware, KUnit, kselftest, fuzz or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. See CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.

## Lesson 64 — Secure Boot, UEFI, TPM attestation and SoC trust (2026-12-08 08:16 IST)

- Inspected main before authoring: Lesson 63 latest; interview bank ends at Question 756; previous upstream checkpoint 07:18 IST. Six learning paths and driver lifecycle/capstone retained.
- Added Lesson 64, pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers UEFI PK/KEK/db/dbx, shim/MOK, kernel keyrings, module signatures, kexec file verification, TPM PCR/event-log/quote, verified vs measured boot, anti-rollback and SoC/DSP trust.
- Includes source/API walkthroughs, read-only host labs, disposable OVMF exercise, TOCTOU/DMA/IOMMU/remoteproc lifecycle, trade-offs and validation plans.
- Added Questions 757–766: four fundamentals, three source/API, two debugging and one architecture/design; answer checkpoints and cross-links included.
- Labs documented only. No kernel build, key enrollment, firmware-variable change, TPM quote, module load, QEMU/OVMF, kexec, firmware load, KUnit, kselftest, fuzz or hardware validation ran.

### Upstream checkpoint — 2026-12-08 08:16 IST
- kernel.org: mainline 7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. https://www.kernel.org/ and https://cdn.kernel.org/
- Linus HEAD remains v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. No new Linus mainline merge after the 07:18 checkpoint observed.
- Existing merged v7.4-rc6 context includes trace 530b129, x86 urgent 55b5356, scheduler bb8d40b8, perf 7ec04510, locking 0086c6d, VFS 96a5c14, BPF f675d60 and block b95a6d4. These are not new since previous checkpoint and not new Secure Boot features.
- Stable/LTS versions are released status; linux-next next-20261207 is integration, not release. No UEFI/TPM-specific PR/review status transition independently confirmed in this pass.

### Evidence-backed trend observations
1. Trust is not transitive: firmware db/dbx, shim/MOK, kernel keyrings, module verifier, kexec and IMA/TPM have separate admission/measurement paths.
2. Authenticity is not freshness: anti-rollback requires protected monotonic policy; a signed old vulnerable image remains authentic.
3. Artifact trust is not device safety: DSP firmware still needs target/ABI/bounds validation, IOMMU/DMA setup, cache correctness, reset sequencing and IPC handshake.
4. Measured boot supplies evidence, not enforcement by itself.

No new AI-assisted kernel engineering trend evidenced. No local upstream clone/git blame or hardware boot specification was available; no proprietary ROM behavior inferred. Validation matrix covers key rotation/revocation, MOK propagation, module/kexec policy, TPM quote/event-log replay, A/B power failure, firmware mismatch and reset during DMA; none executed.

### Next lesson
Lesson 65 — Kernel keyrings and cryptographic API internals.


## Checkpoint — 2026-12-08 09:19 IST — Kernel keyrings and Crypto API internals

- Inspected main before authoring: Lesson 64 latest, interview bank through Question 766, previous upstream checkpoint 08:16 IST. Read curriculum, progress, upstream watch, interview bank, root/masterclass README and driver lifecycle track.
- Added Lesson 65, pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers Crypto API versus key retention versus format parsers; shash/ahash/sig/akcipher; PKCS#7/X.509; trust anchors; keyring restriction and lifetime; hardware crypto and opaque keys; firmware verification and DMA/IPC.
- Added Questions 767–776: four fundamentals, three source/API, two debugging, one architecture/design; answer checkpoints and cross-links included.
- Six learning paths retained; driver capstone extended for crypto accelerator request lifetime, reset, DMA and firmware trust.
- Labs are documented only. No kernel build, crypto selftest, keyctl, module verification, QEMU, hardware accelerator, firmware load, KUnit, kselftest, fuzz or physical hardware validation ran.
- Kernel.org 2026-12-08: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227/5.10.276 EOL; linux-next next-20261207. Linus HEAD remains prior verified v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364; no newer mainline merge independently established in this pass.
- KEYCTL_PKEY opt-in split v3 (2026-11-25) is proposed/review, not taught as shipped behavior. Existing PKCS#7 source distinguishes internal signature consistency from external trust-anchor policy. CMH hardware key management discussion illustrates opaque-key UAPI boundary; review status only.
- Next: Lesson 66 — Crypto API implementation and hardware accelerator driver engineering.


## Latest verified continuation — 2026-12-08 10:14 IST

[Lesson 66 — Linux Crypto API Implementation and Hardware Accelerator Driver Engineering](lessons/00-foundations/lesson-66-linux-crypto-api-hardware-accelerator-driver-engineering.md) is the latest sequential lesson on main. Repository was inspected before authoring: Lesson 65 was latest, interview bank ended at Question 776 and prior upstream checkpoint was 09:19 IST. Lesson 66 is pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. It covers Crypto API algorithm families, crypto_engine, async request lifecycle, DMA SG ownership, PM/interconnect lifetime, QCE, queue/backpressure, timeout/reset arbitration and driver validation. Added Questions 777–786 with answer checkpoints and cross-links. Six learning paths and driver lifecycle/capstone retained.

Upstream at 10:14 IST: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. Linus HEAD 292ac9b693fa0ccb541abb54c60a8507507ce364. No new mainline merge since 09:19 checkpoint independently verified. QCE runtime-PM lifetime v15 posted 2026-12-07 remains proposed/review; do not claim merged or shipped. Labs documented only; no kernel build, crypto selftest, QCE device, DMA/IRQ/PM, KUnit, kselftest, sanitizer, benchmark or hardware validation was executed.

## Latest verified continuation — 2026-12-08 11:17 IST

Lesson 67 — Linux Crypto API Algorithm Implementation, Provider Selection and Fallback is latest on main. Repository inspected before authoring: Lesson 66 latest, bank through Question 786, previous checkpoint 10:14 IST. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers algorithm versus driver identity, transform/request, allocation and manager lookup, registration, priorities, templates, fallback semantics, execution context and testmgr. Questions 787–796 added. Six learning paths and driver lifecycle/capstone retained.

Kernel.org 2026-12-08: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. Linus HEAD 292ac9b693fa0ccb541abb54c60a8507507ce364. No new mainline merge after 10:14 checkpoint established. QCE v15 runtime-PM review remains proposed/review. Labs documented only; no build, provider test, testmgr, benchmark, KUnit, kselftest, sanitizer or accelerator hardware validation executed.



## Latest verified continuation — 2026-12-08 12:17 IST

[Lesson 68 — Linux Crypto Templates and Composed Cryptographic Constructions](lessons/00-foundations/lesson-68-linux-crypto-templates-composed-constructions-aead-lifecycle.md) is latest on main. Repository was inspected before authoring: Lesson 67 latest, interview bank through Question 796, previous upstream checkpoint 11:17 IST. Added Questions 797–806 with difficulty, answer checkpoints and cross-links. Lesson covers template/instance/spawn/tfm/request ownership, child dependencies, AEAD composition, parameter validation, registration unwind, async completion, teardown, failure injection and test strategy. Source references pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

Upstream at 12:17 IST: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. Dec 7 mainline commits 36727e3 (myri10ge arm64 initialization/build fix), 13781ef (ath10k QCA6174 restart disconnect quirk) and 266bb18 (remove redundant userfaultfd waken state) were inspected and classified merged mainline. NVMe/block fixes merge b95a6d4 is prior v7.4-rc6 baseline context, not a new delta. No new crypto-specific merge confirmed. QCE runtime-PM v15 remains proposed/review.

Labs documented only; no kernel build, AF_ALG, testmgr, KUnit, kselftest, KASAN/KCSAN, fuzzing, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone retained. Next: Lesson 69 — crypto test infrastructure, fuzzing, compliance, performance and provider regression engineering.

## Latest verified continuation — 2026-12-08 13:18 IST

[Lesson 69 — Crypto API Testing, Fuzzing, Compliance, Performance and Provider Regression Engineering](lessons/00-foundations/lesson-69-crypto-api-testing-fuzzing-compliance-performance-provider-regression.md) is latest on main. Repository inspected before authoring: Lesson 68 latest, interview bank through Question 806, prior upstream checkpoint 12:17 IST. Lesson 69 is pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. It covers testmgr, KAT/negative/differential tests, provider identity, fuzzing, SG/poison checks, async/DMA/timeout/reset fault matrix, performance methodology and certification boundaries. Questions 807–816 added.

Kernel.org 2026-12-08: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; linux-next next-20261207. Linus history newest visible remains Dec 7 commits 36727e3, 13781ef and 266bb18, already recorded at 12:17; no new crypto-specific merge verified. Proposed/review changes are not represented as shipped.

Pinned testmgr source inspection found CONFIG_CRYPTO_SELFTESTS gating alg_test(), CONFIG_CRYPTO_SELFTESTS_FULL controls slow/fuzz coverage, fuzz_iterations is configurable, and vectors exercise in-place/out-of-place, fragmented/page-crossing/unaligned SG layouts with poison and SG-metadata checks. Labs documented only; no build, testmgr run, AF_ALG KAT, fuzzing, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone retained. Next: Lesson 70 — crypto accelerator performance, side-channel analysis, hardware fault handling and production qualification.

## Latest verified continuation — 2026-12-08 14:16 IST

[Lesson 70 — Crypto Accelerator Performance, Side-Channel Analysis, Hardware Fault Handling and Production Qualification](lessons/00-foundations/lesson-70-crypto-accelerator-performance-side-channels-fault-handling-production-qualification.md) is latest on main. Interview bank through Question 826. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Linus latest verified history remains Dec 7 commits 36727e3, 13781ef and 266bb18, already checkpointed; no new crypto-specific merge verified. Lesson includes performance model, side-channel threat model, async fault state machine, DMA quiescence, labs and qualification matrix. Labs documented only: no build, benchmark, side-channel, fault-injection, KUnit, kselftest, sanitizer, energy or hardware validation claimed. Six learning paths and driver lifecycle/capstone retained. Next: Lesson 71 — hardware accelerator power, thermal and interconnect co-design.


## Latest verified continuation — 2026-12-08 15:12 IST

[Lesson 71 — Hardware Accelerator Power, Thermal and Interconnect Co-design](lessons/00-foundations/lesson-71-hardware-accelerator-power-thermal-interconnect-co-design.md) is latest on main. Repository inspected before authoring: Lesson 70 latest, interview bank through Question 826, prior upstream checkpoint 14:16 IST. Lesson covers runtime PM, OPP/devfreq, clocks, regulators, interconnect average/peak votes, thermal cooling, SCMI provider discovery, queue-aware policy, suspend/target races and async DMA/firmware ownership. Added Questions 827–836 with difficulty, answer checkpoints and cross-links. Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

Upstream at 15:12 IST: kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227 and 5.10.276 EOL. Dec 6/7 Linus commits were reconciled but predate the 14:16 checkpoint; no Dec 8 mainline merge confirmed. New review activity: devfreq suspended-target v7, shared clock/ICC/genpd sync_state v4 and SCMI on-demand clock discovery RFC remain proposed/review; RTD1625 clock v17 remains review. Labs documented only; no kernel build, devfreq, thermal, SCMI, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 72 — Runtime PM and system sleep deep dive.


## Lesson 72 — Runtime PM and System Sleep (2026-12-08 16:11 IST)

[Lesson 72 — Runtime PM and System Sleep: Device Links, Wakeup, GenPD and Recovery](lessons/00-foundations/lesson-72-runtime-pm-system-sleep-device-links-wakeup-genpd-recovery.md) is the latest sequential lesson on `main`. Interview bank additions: Questions 837–846 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design). Source baseline Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Covers runtime-PM usage/reference semantics, system sleep phases, supplier/consumer device links, wakeup sources, genpd, async DMA/firmware lifetime, IRQ/noirq constraints and resume recovery. Labs documented only; no kernel build, runtime-PM transition, system suspend/resume, wakeup test, firmware handshake, PCIe/audio recovery, KUnit, kselftest, sanitizer or hardware validation claimed. Kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No new mainline merge after prior checkpoint independently confirmed. Six learning paths and driver lifecycle/capstone remain active. See CURRICULUM.md, UPSTREAM-TREND-WATCH.md and DRIVER-ENGINEERING-TRACK.md.


## Lesson 73 — PM QoS, Wakeup Latency, Freezer and Hibernation (2026-12-08 17:10 IST)

- Inspected live main before authoring: Lesson 72 latest, interview bank through Question 846, prior upstream checkpoint 16:11 IST.
- Added [Lesson 73](lessons/00-foundations/lesson-73-pm-qos-wakeup-latency-freezer-hibernation-platform-sleep.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers PM QoS request aggregation and policy consumers; wakeup capability/enablement/event distinctions; freezer task semantics; s2idle versus platform deep sleep; hibernation snapshot/image/restore; ACPI/PSCI/SCMI platform handoff; DSP/audio/PCIe examples; failure-first debugging and validation.
- Added Interview Questions 847–856 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with difficulty and answer checkpoints.
- Six learning paths and dedicated driver lifecycle/capstone retained. Labs documented only.
- Upstream at 17:10 IST: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207; 5.15.227 and 5.10.276 EOL. No new mainline merge after 16:11 checkpoint verified. Earlier devfreq, sync_state, SCMI and RTD1625 proposals remain review leads.
- No kernel build, PM QoS write, system suspend/resume, hibernation, QEMU, wake IRQ, KUnit, kselftest, sanitizer or physical hardware validation was executed.
- Next: Lesson 74 — Device Power Policy and Wakeup Debugging in Practice.


## Lesson 74 — Device Power Policy and Wakeup Debugging (2026-12-08 18:15 IST)

- Inspected live `main`: Lesson 73 latest; interview bank through Question 856; previous upstream checkpoint 17:10 IST.
- Added [Lesson 74](lessons/00-foundations/lesson-74-device-power-policy-wakeup-debugging-cpuidle-pm-trace.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers PM QoS request ownership, CPUIdle governor versus driver, state latency/residency, wakeup-source correlation, tracefs power events, staged PM test modes, immediate wake diagnosis and per-CPU residency.
- Added Interview Questions 857–866 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with answer checkpoints and difficulty labels.
- Upstream checkpoint: kernel.org 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Mainline merges 530b129 (tracing), bb8d40b (scheduler/CPU hotplug), 55b5356 (x86 SEV), 96a5c14 (VFS) and d14d00a (FireWire) were inspected and are already in v7.4-rc6, not new post-checkpoint merges. Shared provider sync_state and earlier devfreq/SCMI/clock proposals remain review leads.
- Labs documented only; no build, QoS mutation, suspend/resume, wake IRQ, cpuidle benchmark, KUnit, kselftest, sanitizer or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 75 — CPUIdle, PSCI/ACPI idle states, tick broadcast and residency validation.
## Lesson 75 — CPUIdle Architecture and Platform Idle States (2026-12-08 19:18 IST)

- Inspected live `main`: Lesson 74 latest; interview bank through Question 866; prior upstream checkpoint 18:15 IST.
- Added [Lesson 75](lessons/00-foundations/lesson-75-cpuidle-architecture-governors-platform-idle-states.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers governor/core/driver separation, state selection, target residency/exit latency, PSCI/ACPI/DT descriptions, coupled/hierarchical idle, timer broadcast, IRQ/topology/CPU-hotplug interactions, counter-delta labs and failure analysis.
- Added Questions 867–876 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design) with difficulty and answer checkpoints.
- Upstream at 19:18 IST: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No mainline merge after the 18:15 checkpoint independently verified; no new CPUIdle-specific merge established. Older Dec 6/7 merges remain historical baseline, not new deltas.
- Labs documented only; no build, cpuidle experiment, CPU hotplug stress, firmware call, KUnit, kselftest, energy or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone preserved. Next: Lesson 76 — CPU hotplug, scheduler idle balance, tick/nohz, IRQ affinity and isolation.



## Lesson 76 — CPU hotplug, NOHZ, IRQ affinity and isolation (2026-12-08 20:18 IST)

- Inspected live `main`: Lesson 75 latest; interview bank through Question 876; prior checkpoint 19:18 IST.
- Added [Lesson 76](lessons/00-foundations/lesson-76-cpu-hotplug-nohz-irq-affinity-housekeeping-rcu-isolation.md), pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers CPUHP state ordering, possible/present/online masks, task versus IRQ affinity, NOHZ_IDLE/NOHZ_FULL, housekeeping, RCU callback offload, per-CPU driver lifetime, hotplug rollback and audio/PCIe/DSP examples.
- Added Questions 877–886 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design).
- Upstream: kernel.org 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. Scheduler merge bb8d40b fixes task-affinity/CPUHP race and is already merged in baseline. No newer mainline delta confirmed after 19:18.
- Labs documented only; no build, hotplug, IRQ mutation, tracing, KUnit, kselftest, sanitizer or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone preserved. Next: Lesson 77 — scheduler internals, EAS/NUMA topology, load balancing and capacity-aware placement.


## Lesson 77 — Scheduler internals, EEVDF, EAS, NUMA and capacity-aware placement (2026-12-08 21:19 IST)

- Inspected live `main`: Lesson 76 latest; interview bank through Question 886; previous upstream checkpoint 20:18 IST.
- Added [Lesson 77](lessons/00-foundations/lesson-77-scheduler-internals-eevdf-eas-numa-capacity-aware-placement.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers scheduler wakeup/enqueue/pick/migration flow, per-CPU runqueues and scheduling classes, EEVDF eligibility/virtual deadlines, asymmetric CPU capacity, EAS and energy-model limits, NUMA CPU/page locality, IRQ/device completion placement, audio/PCIe/DSP/DMA examples and measurement methodology.
- Added Interview Questions 887–896 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/design), with difficulty and answer checkpoints.
- Upstream: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No newer mainline commit after the previous checkpoint was established. Reconciled merged Dec 6–7 perf cgroup refcount/permission fix (7ec0451), futex PI waiter/hash lifetime fix (0086c6d), parisc uaccess/BSS/IRQ fixes (3056a4a), BPF module/inode/packet metadata fixes (f675d60), and AI-generated BPF regression tests/fixes (3f3cec9, b940234). These are already merged in current mainline, not newly merged after 20:18. Earlier scheduler CPUHP race bb8d40b remains key lesson evidence.
- Labs documented only; no build, perf, affinity mutation, NUMA migration, KUnit, kselftest, sanitizer, audio/PCIe/DSP hardware or energy validation claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 78 — scheduler tracing and performance diagnosis with perf sched, ftrace, PSI, schedstat, BPF and reproducible regression analysis.


## Lesson 78 — Scheduler tracing and performance diagnosis (2026-12-08 22:11 IST)

- Inspected live `main`: Lesson 77 latest; interview bank through Question 896; prior upstream checkpoint 21:19 IST; repository head `9415bf37d93364cc0d4e96c3f749ba9b8ebf8a95`.
- Added [Lesson 78](lessons/00-foundations/lesson-78-scheduler-tracing-performance-diagnosis-perf-ftrace-psi-bpf.md), pinned to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers latency decomposition, scheduler tracepoints, tracefs/ftrace, perf sched, PSI, schedstat, BPF aggregation, cross-CPU clock/correlation, trace loss, observer effect, audio/DMIC/SoundWire, PCIe/NVMe and DSP/firmware IPC.
- Added Questions 897–906 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/trade-off).
- Upstream at 22:11 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest indexed linux-next next-20261207; 5.15.227/5.10.276 EOL. No new merge after 21:19 independently verified. Reconciled existing trace merge 530b129, scheduler/CPUHP  bb8d40b, perf 7ec0451, BPF f675d60 and AI-generated BPF regression tests 3f3cec9; these are not new deltas.
- Labs documented only. No build, perf, tracefs mutation, BPF, KUnit, kselftest, sanitizer, audio/PCIe/DSP hardware test or benchmark claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 79 — PSI, perf counters and BPF-based latency aggregation.


## Lesson 79 — PSI, perf counters and BPF latency aggregation (2026-12-08 23:14 IST)

- Inspected live `main`: Lesson 78 latest; interview bank through Question 906; prior upstream checkpoint 22:11 IST.
- Added [Lesson 79](lessons/00-foundations/lesson-79-psi-perf-counters-bpf-latency-aggregation.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers PSI some/full and triggers, PMU/perf event discovery and multiplexing, bounded BPF histograms, shared versus per-CPU maps, ring-buffer backpressure/loss, generation-aware request correlation and audio/PCIe/DSP examples.
- Added Questions 907–916 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/trade-off).
- Upstream: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; latest linux-next next-20261207; 5.15.227/5.10.276 EOL. New post-22:11 mainline commits: userfaultfd cleanup 266bb18 and myri10ge arm64 build fix 36727e3. No new PSI/perf/BPF merge verified.
- Labs documented only; no build, PSI workload, perf, BPF, KUnit, kselftest, sanitizer, benchmark or hardware test claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 80 — eBPF verifier, BTF, CO-RE and safe kernel observability.


## Lesson 80 — eBPF verifier, BTF, CO-RE and safe kernel observability (2026-12-09 00:16 IST)

- Inspected live `main` before authoring: Lesson 79 latest; interview bank through Question 916; previous checkpoint 2026-12-08 23:14 IST; repository head `53cf9a54c4ddb0bdbeb2e069f347b68ddded1434`.
- Added [Lesson 80](lessons/00-foundations/lesson-80-ebpf-verifier-btf-core-safe-kernel-observability.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Covers verifier state reasoning, BTF/BTF.ext, CO-RE, attach-point selection, map/ring-buffer bounds and loss, reference/lifetime rules, security, module/device reset, CPU hotplug and audio/PCIe/DSP correlation.
- Added Questions 917–926 (4 fundamentals, 3 source/API, 2 debugging, 1 architecture/trade-off) with answer checkpoints.
- Upstream: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207; 5.15.227/5.10.276 EOL. Linus mainline accepted EROFS fixes merge `a881f0a88e12fc971c84ea699875540ecc3681e0` after prior checkpoint; the pull fixes fsoffset alignment/metadata bounds, remount option preservation and rejects enabling inode_share on remount to avoid NULL dereference. BPF-next global-variable BTF series posted 2026-12-08 remains proposed/review, not merged or released.
- Labs are instructions only. No kernel/BPF build, verifier load, attach/detach, BTF/CO-RE runtime test, KUnit, kselftest, sanitizer, performance or hardware validation claimed. No local upstream clone/git blame or target firmware source available.


## Lesson 81 — BPF Maps, Ring Buffers, Links, Pinning and Production Lifecycle (2026-12-09 01:13 IST)

- Inspected live `main`: Lesson 80 latest; interview bank through Question 926; previous checkpoint 00:16 IST; prior head `2585d4279d11411258e92f6eff8a0b469dc4b845`.
- Added [Lesson 81](lessons/00-foundations/lesson-81-bpf-maps-ringbuf-links-pinning-production-lifecycle.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers map selection and memory/concurrency trade-offs, per-CPU aggregation, ring buffer versus perf buffer, BPF FD/pin/link references, bpffs object ownership, map-in-map generation swaps, schema migration, two-phase upgrade/rollback, collector crash recovery, CPU hotplug, module/device reset and security.
- Adds practical labs and a production lifecycle capstone for SoundWire/DMIC/DSP and PCIe/NVMe. Commands and expected interpretations are instructional; no execution result is claimed.
- Added Interview Questions 927–936: 4 fundamentals, 3 source/API, 2 staff debugging, 1 architecture/design.
- Upstream at 01:13 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261207; 5.15.227/5.10.276 EOL. No new relevant mainline merge after the 00:16 checkpoint verified; previous EROFS and BPF items remain historical baseline. No new trend claimed.
- Labs documented only; no kernel/BPF build, map/ring-buffer execution, attach/detach, pin/unpin, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone preserved. Next: Lesson 82 — BPF production deployment, CO-RE compatibility testing, capability boundaries and observability service reliability.

## Lesson 82 — BPF production deployment, CO-RE compatibility and service reliability (2026-12-09 02:13 IST)

- Inspected live main before authoring: Lesson 81 latest; interview bank through Question 936; previous checkpoint 01:13 IST; Lesson 81 and progress/trend/track files read before adding the next sequential lesson.
- Added [Lesson 82](lessons/00-foundations/lesson-82-bpf-production-deployment-core-compatibility-service-reliability.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers CO-RE limits, BTF and feature compatibility, kernel capability graphs, libbpf load/attach path, compatibility manifests, loader/collector privilege split, signed provenance, bpffs ownership, two-generation rollout/rollback, event schema, health/loss/freshness, failure injection and SoC audio/PCIe/firmware observer examples.
- Added Questions 937–946: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Upstream at 02:13 IST: kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261208. 5.15.227 and 5.10.276 are marked EOL. The new indexed linux-next date is a tree checkpoint, not released functionality.
- Linus history checked against the prior 01:13 checkpoint. No new BPF-specific merge or material BPF deployment API change was verified. The already recorded myri10ge arm64 build fix 36727e3 remains a useful portability baseline, not a new finding for this lesson. Existing BPF skb transport-header fixes and trace/scheduler/perf merges remain historical baseline.
- Labs are instructions only. No clang/BPF build, BTF dump, verifier load, attach/detach, bpffs mutation, CI matrix, KUnit, kselftest, sanitizer, performance or physical hardware validation was run.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 83 — BPF tracing and programmable scheduling at subsystem boundaries: sched_ext contracts, BPF trampolines, iterator semantics, verifier/JIT portability and production-safe scheduler experiments.


## Lesson 83 — sched_ext, BPF scheduler contracts and JIT portability (2026-12-09 03:17 IST)

- Inspected live `main`: Lesson 82 latest; interview bank through Question 946; previous upstream checkpoint 02:13 IST. Read existing Lesson 82, upstream watch, interview bank, curriculum and driver track before authoring.
- Added [Lesson 83](lessons/00-foundations/lesson-83-sched-ext-bpf-scheduler-contracts-jit-portability-production-safety.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers sched_ext class position, struct_ops callback transitions, direct dispatch, local/global/custom DSQs, verifier/JIT/BTF capability constraints, unstable API contract, scheduler abort/fallback, CPU hotplug, affinity changes, RT starvation, observer overhead and audio/DSP/PCIe/NVMe integration.
- Added Interview Questions 947–956: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints and difficulty labels.
- Upstream: kernel.org 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261208; 5.15.227/5.10.276 EOL. No new sched_ext-specific mainline merge after 02:13 independently verified. Existing Dec 6 scheduler/BPF merges and Dec 7 myri10ge/ath10k/userfaultfd commits are not presented as new changes.
- Labs are instructional only. No kernel/sched_ext build, BPF verifier load, scheduler enable/disable, CPU hotplug, perf, tracefs, KUnit, kselftest, sanitizer, benchmark or hardware validation claimed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 84 — BPF trampolines, fentry/fexit, iterators and typed kernel instrumentation.


## Lesson 84 — BPF trampolines, fentry/fexit, iterators and typed instrumentation (2026-12-09 04:14 IST)

- Inspected live `main`: Lesson 83 latest; interview bank through Question 956; previous upstream checkpoint 03:17 IST. Read Lesson 83, upstream watch, interview bank, curriculum, progress and driver capstone before authoring.
- Added [Lesson 84](lessons/00-foundations/lesson-84-bpf-trampolines-fentry-fexit-iterators-typed-instrumentation.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers BTF attach contracts, fentry/fexit/fmod_ret, trampoline publication and retirement, RCU/percpu-reference lifetime, module unload, iterator/seq_file consistency, recursion, sleepability, driver correlation and tracepoint/kprobe alternatives.
- Added Interview Questions 957–966: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/design trade-off, with answer checkpoints.
- Upstream check at 04:14 IST: kernel.org still lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL. Latest indexed linux-next remains next-20261208; no next-20261209 snapshot was verified. Linus history shows Dec 7 as newest visible entries; no post-03:17 mainline BPF/trampoline/iterator merge was established. Existing Dec 6 trace/BPF/scheduler merges are baseline, not new delta.
- The 7.4-rc6 BPF trampoline source was inspected. No fresh fentry/fexit feature merge or independently verified new lore review rationale was found. Do not assert an AI-assisted kernel engineering trend from isolated mentions.
- Labs are instructions only. No BPF build/load/attach, iterator execution, module unload stress, perf benchmark, KUnit, kselftest, KASAN/KCSAN/lockdep or hardware validation claimed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 85 — BPF iterators, seq_file semantics, RCU, namespace filtering and safe kernel object export.


## Lesson 85 — BPF iterators, seq_file, RCU and safe kernel object export (2026-12-09 05:15 IST)

- Inspected live main: Lesson 84 latest; interview bank through Question 966; previous checkpoint 04:14 IST. Read Lesson 84, progress, curriculum, interview bank, trend watch and driver capstone.
- Added Lesson 85, pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers seq_file partial-read/seek lifecycle, target-specific BPF iterator context, RCU versus references versus snapshots, namespace/security boundaries, hot-unplug, reset generations and driver diagnostic export.
- Added Questions 967–976: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off.
- Upstream at 05:15 IST: kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL. Latest indexed linux-next next-20261208. Linus history still shows Dec 7 as newest visible date. No post-04:14 BPF iterator/seq_file change verified; prior Dec 6 merges are baseline.
- No new iterator-specific PR/lore rationale verified. No AI-assisted engineering trend claimed.
- Labs are instructions only. No BPF build/load, iterator execution, selftests, KUnit, sanitizers, benchmark or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 86 — tracing architecture: tracepoints, ftrace, perf, tracefs, filters, triggers, histograms and driver latency analysis.


## Lesson 86 — Kernel tracing architecture (2026-12-09 06:16 IST)

- Inspected main before authoring: Lesson 85 is present and is the sequential predecessor; interview bank ends at Question 976; read the latest Lesson 84/85, progress, curriculum, driver track, README and upstream checkpoint.
- Added [Lesson 86](lessons/00-foundations/lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers tracepoint semantics, dynamic ftrace/function graph, perf sampling, tracefs instances, event correlation, per-CPU loss, clocks, observer overhead and DMA/PCIe/ALSA/DSP/firmware examples.
- Added Questions 977–986: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Upstream at 06:16 IST: kernel.org still indexes mainline 7.4-rc6 (Dec 6), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 are EOL. Latest indexed linux-next is next-20261208. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus public commit history still shows Dec 7 as newest visible date. Trace-v7.4-rc5 merge 530b129 and perf-urgent merge 7ec0451 entered the v7.4-rc6 history on Dec 6; these are baseline integration records, not new changes since 05:15. No newer trace/perf merge independently verified.
- No new trace-specific subsystem pull request or lore series with a verified diff and maintainer rationale was selected. No AI-assisted kernel engineering trend claimed.
- Labs are instructions only. No kernel build, tracefs run, ftrace/perf capture, trace-cmd/BPF run, selftest, KUnit, sanitizer, benchmark or hardware validation was executed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 87 — practical tracing experiments, trace-cmd/perf/BPF comparison, tracepoint design and performance regression methodology.


## Lesson 87 — Practical tracing experiments and performance regression methodology (2026-12-09 07:19 IST)

- Inspected live main before authoring: Lesson 86 is sequential predecessor; interview bank ends at Question 986; compared last upstream checkpoint 06:16 IST. Read progress, interview bank, curriculum, upstream watch, driver track and both READMEs.
- Added [Lesson 87](lessons/00-foundations/lesson-87-practical-tracing-experiments-performance-regression-methodology.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers hypothesis-driven experiments, trace-cmd/tracefs, scheduler latency parsing, perf attribution, benchmark design, observer effect, cross-CPU correlation, loss accounting, reset generations, audio/DSP and PCIe/NVMe timelines, cleanup and validation.
- Added Questions 987–996: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off with answer checkpoints.
- Upstream at 07:19 IST: kernel.org still indexes mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL. Latest indexed linux-next remains next-20261208; no next-20261209 verified.
- Linus public history's newest visible date remains Dec 7. Dec 6 trace merge 530b129 and perf merge 7ec0451 are baseline already present at 06:16, not new changes. No post-06:16 tracing/perf merge independently verified.
- No new tracing pull request/lore series with verified diff and maintainer rationale selected. No AI-assisted kernel engineering trend claimed.
- Labs are instructions only. No trace-cmd/tracefs capture, perf recording, BPF execution, parser run, benchmark, KUnit, kselftest, sanitizer, power measurement or hardware validation claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 88 — performance counter interpretation, PMU multiplexing, CPU frequency/thermal normalization and benchmark statistics for kernel engineers.

## Lesson 88 — PMU counters, frequency, thermal effects and statistical benchmarking (2026-12-09 08:11 IST)

- Inspected live `main` before authoring: Lesson 87 is present and is the sequential predecessor; interview bank ends at Question 996. Read the latest Lesson 87, progress, curriculum, interview bank, upstream watch, driver track and READMEs. The top-level summary in this long file is older than the dated lesson ledger; the sequential ledger/checkpoint is authoritative.
- Added [Lesson 88](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers PMU architecture, generic/raw events, `perf_event_open()`, enabled/running time and multiplexing, cycles/instructions/IPC, x86 and Arm64 source paths, CPU frequency/reference cycles, thermal and SoC DVFS interactions, shared uncore attribution, A/B randomization, tail quantile uncertainty and audio/DSP/PCIe/NVMe examples.
- Added Questions 997–1006: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with concise answer checkpoints.
- Upstream checkpoint 08:11 IST: kernel.org reports mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261208. 5.15.227 and 5.10.276 are marked EOL. Linus public history's newest visible commit date remains Dec 7; no post-07:19 relevant mainline merge was verified. Dec 6 trace/scheduler/perf/locking/VFS and Dec 7 myri10ge/ath10k/userfaultfd entries are prior baseline, not new changes.
- No new PMU/perf-specific subsystem proposal with a verified diff and maintainer rationale was selected. No trend was inferred from isolated activity.
- Labs are instructions only. No perf stat/record, PMU counter read, benchmark, thermal/power experiment, kernel build, KUnit, kselftest, sanitizer or physical-hardware validation was performed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 89 — benchmark methodology in practice: workload isolation, queueing, latency histograms, confidence intervals and reproducible performance regression triage.

 
## Lesson 89 — Benchmark engineering: queueing, latency histograms and regression detection (2026-12-09 09:13 IST)

- Inspected live main before authoring: Lesson 88 exists and is sequential predecessor; interview bank ends at Question 1006. Read Lesson 87/88, progress ledger, curriculum, interview bank, upstream watch, driver track and both READMEs. Current dated ledger is authoritative; older README summaries are historical/stale and were not treated as current.
- Added [Lesson 89](lessons/00-foundations/lesson-89-benchmark-engineering-queueing-latency-histograms-regression-detection.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers queueing terms and Little's Law, saturation/backpressure, open versus closed-loop workload, coordinated omission, histogram design, tail quantile uncertainty, identity across reset/tag reuse, DMA ownership, runtime PM, firmware generations, KUnit/kselftest/fault-injection validation and a deterministic C11 simulator.
- Added Interview Questions 1007–1016: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with concise answer checkpoints.
- Upstream checkpoint 09:13 IST: kernel.org reports mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 are marked EOL. Latest indexed linux-next is next-20261208 (2026-12-08). Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus public history still shows Dec 7 as newest visible commit date. The Dec 6 trace/sched/perf/locking/VFS merges and Dec 7 myri10ge/ath10k/userfaultfd commits were already in the previous checkpoint's baseline; no newer mainline merge after 08:11 was independently verified. The perf-urgent merge 7ec0451 is baseline, not new.
- No new perf/benchmark-related subsystem PR or lore series with independently verified diff plus maintainer rationale was selected. No AI-assisted kernel engineering trend claimed. No material upstream delta since 08:11; no inference that development stopped.
- Labs are instructions only. No compiler run, simulator run, perf/trace capture, kernel build, KUnit, kselftest, sanitizer, benchmark or physical hardware validation claimed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets for hardware pipelines.


## Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets (2026-12-09 10:12 IST)

- Inspected live main: Lesson 89 is sequential predecessor; interview bank ended at Question 1016. Read Lesson 89, progress, curriculum, interview bank, upstream watch, driver track and READMEs. Dated ledger is authoritative; older summaries are historical.
- Added [Lesson 90](lessons/00-foundations/lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers wakeup/runqueue/context-switch path, hard versus threaded IRQ, managed MSI-X affinity, CPU hotplug, PREEMPT_RT, lock semantics, priority inversion, end-to-end latency budgets, trace/cyclic jitter labs and failure-first DMA/audio/PCIe/firmware cases.
- Added Questions 1017–1026: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Inspected exact diff for merged scheduler-urgent merge [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a). It fixes a race between set_cpus_allowed_ptr() and CPU hotplug and restructures fallback/migration locking. Already present in v7.4-rc6 and previous upstream baseline; not a new delta.
- 10:12 IST upstream check: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 marked EOL; latest indexed linux-next next-20261208. Linus public history newest visible date remains Dec 7; no newer merge after 09:13 independently verified. No newer linux-next snapshot or new scheduler/IRQ/PREEMPT_RT PR/lore series with independently verified diff and maintainer rationale selected. No material delta does not mean development stopped.
- Labs are instructions only. No compile, trace-cmd, perf, cyclictest, affinity mutation, CPU hotplug, PREEMPT_RT, KUnit, kselftest, sanitizer or hardware validation performed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 91 — PREEMPT_RT internals, RT mutex/priority inheritance, raw-spinlock boundaries, threaded IRQ lifecycle and migration validation.

## Lesson 91 — PREEMPT_RT internals, lock semantics and driver migration (2026-12-09 11:13 IST)

- Inspected live `main` before authoring: Lesson 90 is the sequential predecessor; interview bank ends at Question 1026. Read Lesson 90, progress, curriculum, interview bank, upstream watch, driver track and READMEs. The dated sequential ledger is authoritative; older README summaries are historical snapshots.
- Added [Lesson 91](lessons/00-foundations/lesson-91-preempt-rt-locking-irq-threading-driver-migration.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers PREEMPT_RT motivation, `spinlock_t`/ `raw_spinlock_t`/local_lock/RT mutex semantics, PI limits, threaded IRQ registration and teardown, DMA/audio/PCIe/firmware IPC, runtime PM, CPU hotplug and migration audit.
- Added Questions 1027–1036: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Upstream checkpoint 11:13 IST: kernel.org still reports mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest indexed linux-next next-20261208. Public Linus history still shows Dec 7 as newest visible date. No newer mainline merge, linux-next snapshot or PREEMPT_RT proposal with independently verified diff and maintainer rationale was selected. Existing Dec 6 scheduler-urgent merge is baseline, not new.
- No new trend asserted. AI-assisted kernel engineering trend not established by repeated maintainer evidence.
- Labs are instructions only. No kernel clone/build, RT boot, trace capture, driver audit execution, lockdep, KCSAN/KASAN, KUnit, kselftest, CPU hotplug, hardware reset or physical hardware validation was performed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 92 — lockdep, lock classes, lock ordering, ww_mutex and deadlock diagnosis in real driver call graphs.


## Lesson 92 — Lockdep, lock classes, ww_mutex and driver deadlock diagnosis (2026-12-09 12:19 IST)

- Inspected live main: Lesson 91 was sequential predecessor; Lesson 92 did not exist; interview bank ended at Question 1036. Read upstream watch, progress, curriculum, interview bank, driver track and both READMEs before authoring.
- Added [Lesson 92](lessons/00-foundations/lesson-92-lockdep-lock-classes-lock-ordering-ww-mutex-deadlock-diagnosis.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers lockdep graph/classes/subclasses, IRQ-context dependencies, ABBA diagnosis, annotations, ww_mutex backoff, callback re-entry, DMA/PCIe/audio/firmware/runtime-PM teardown and PREEMPT_RT failure modes.
- Added Questions 1037–1046: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Upstream at 12:19 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest indexed linux-next next-20261208. Dec 8 mainline merges: ternary-nospec b83b037, EROFS a881f0a and probes cdbff99. No new next-20261209 verified.
- Labs documented only. No build, lockdep, lockstat, KUnit, kselftest, sanitizer, RT boot or hardware validation performed. No local upstream clone/git blame; exact b83b037 merge inspected through public diff.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 93 — RCU, refcounting and object lifetime across teardown, hot-unplug and asynchronous completion.

 
## Lesson 93 — RCU, refcounting and object lifetime engineering (2026-12-09 13:16 IST)

- Inspected live `main`: Lesson 92 is the sequential predecessor; Lesson 93 did not exist; interview bank ended at Question 1046. Read upstream watch, progress, curriculum, interview bank, driver track and READMEs.
- Added [Lesson 93](lessons/00-foundations/lesson-93-rcu-refcounting-object-lifetime-driver-teardown.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Covers RCU publication/read-side/grace periods, SRCU, refcount_t/kref, lookup-to-reference race, device state machine, open-fd hot-unplug, DMA reset, firmware generation, module unload and callback backlog.
- Added Questions 1047–1056: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with answer checkpoints.
- Upstream at 13:16 IST: kernel.org mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest indexed linux-next next-20261208. No new merge, next snapshot or RCU proposal with exact evidence independently verified since 12:19.
- Lesson labs are instructions only. No clone/build, userspace lifetime model execution, KASAN/KCSAN, lockdep, KUnit, kselftest, module unload, device reset or physical hardware validation performed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown as an end-to-end lifetime proof.

## Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown (2026-12-09 14:15 IST)

- Inspected live main before authoring: Lesson 93 was predecessor; Lesson 94 did not exist; interview bank ended at Question 1056. Read last upstream checkpoint, Lesson 93, progress/curriculum, interview bank and driver lifecycle track.
- Added [Lesson 94](lessons/00-foundations/lesson-94-dma-ownership-cache-coherency-iommu-faults-and-teardown.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Covers CPU physical vs DMA/IOVA addresses, DMA masks, coherent vs streaming mapping, direction and sync pairing, SG mapped count, descriptor ownership and DMA barriers, MMIO caveats, IOMMU fault triage, PCIe/NVMe, DMIC/ALSA, DSP/remoteproc, runtime PM and teardown proof.
- Added Questions 1057–1066: 4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture/trade-off, with concise answer checkpoints.
- Upstream at 14:15 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 marked EOL; latest indexed linux-next next-20261208. No Dec 9 linux-next snapshot or newer DMA/IOMMU mainline merge independently verified.
- Review-stage evidence: Dec 1 dma_shared_buf/dma_addr_list RFC; Dec 4 RISC-V IOMMU MSI remapping v8; Dec 4 AMD IOMMU v7.5 38-patch pull request and GCR3/PPR lifetime series. These are proposed/review, not released.
- No local full upstream clone; broad git blame/full pull constituent-diff audit unavailable. Lore archive inventories and visible series titles inspected; no unverified rationale asserted.
- Labs documented only. No build, dma-api-debug, IOMMU fault injection, KUnit, kselftest, sanitizer or physical hardware validation claimed.
- Six learning paths and driver lifecycle/capstone remain active. Next: Lesson 95 — PCIe DMA queues, MSI-X completion, reset recovery and IOMMU isolation as a full driver case study.


## Authoritative checkpoint — 2026-12-09 15:13 IST

- Inspected live main before authoring: Lesson 94 is the latest sequential lesson; Lesson 95 was absent; interview bank ended at Question 1066. Read Lesson 94, upstream watch, progress, curriculum, bank, driver engineering track and READMEs.
- Added [Lesson 95](lessons/00-foundations/lesson-95-pcie-dma-queues-msix-reset-recovery-iommu-isolation.md), pinned to Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Coverage: PCI enumeration/probe, BAR/MMIO versus DMA address domains, DMA masks, descriptor ownership/order, MSI-X vector topology/affinity, IOMMU requester attribution, AER/FLR/bus reset, queue generations, exactly-once completion, reset/remove and DMA quiescence, observability and fault injection.
- Added Questions 1067–1076: 4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture/trade-off, with answer checkpoints.
- Upstream checked 15:13 IST: kernel.org still indexes mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest linux-next next-20261208. No next-20261209 snapshot verified.
- Since 14:15 checkpoint: no newer Linus merge with exact PCIe/DMA diff and rationale independently verified; no new kernel.org release; targeted web searches did not return independently verifiable new PCIe/IOMMU PR or lore series. The Dec 1 dma-buf RFC and Dec 4 AMD IOMMU/RISC-V MSI proposals remain the previously recorded review-stage baseline, not new findings.
- Classification: no material upstream delta independently verified in this interval. This is a bounded evidence statement, not a claim that subsystem development stopped.
- Source baseline references are pinned to v7.4-rc6 PCI, MSI, AER, DMA API, NVMe PCI and IOMMU DMA source/documentation.
- Labs documented only. No kernel clone/build, lspci inspection, trace-cmd capture, QEMU run, DMA API debug, AER/FLR, IOMMU fault injection, KUnit, kselftest, KASAN/KCSAN or physical hardware validation performed.
- No local full upstream git clone was available for git log/blame and full maintainer-thread archaeology. No rationale is inferred from unverified subject lines.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 96 — PCIe error containment, AER/DPC, surprise removal and recovery orchestration (or a newly discovered higher-priority gap).


## Authoritative checkpoint — 2026-12-09 16:17 IST

- Inspected live `main` before authoring: Lesson 95 is latest sequential lesson; Lesson 96 absent; interview bank ended at Question 1076. Read Lesson 95, upstream trend watch, progress, curriculum, driver track, masterclass README and root README.
- Added [Lesson 96](lessons/00-foundations/lesson-96-pcie-aer-dpc-surprise-removal-recovery-orchestration.md), pinned to Linux v7.4-rc6 source documentation/API and commit baseline `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Coverage: AER severity, DPC containment, PCI error callback protocol, surprise removal, config/MMIO failure, multifunction reset scope, request exactly-once accounting, DMA quiescence, firmware epoch, recovery worker deadlocks, validation and staged fault injection.
- Added Questions 1077–1086: 4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture/trade-off, with answer checkpoints.
- Kernel.org checked at 16:17 IST: mainline 7.4-rc6 (Dec 6); stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 marked EOL; latest indexed linux-next next-20261208. No next-20261209 snapshot indexed.
- Since 15:13: no newer kernel.org release/indexed linux-next snapshot; no exact new PCIe AER/DPC mainline merge or relevant review series independently verified. Prior DMA-buf/IOMMU proposals remain review-stage and are not functionality.
- Source evidence: kernel.org release index and lifecycle page; v7.4-rc6 PCI error-recovery/AER docs and source paths. AER documentation describes correctable/non-fatal/fatal handling, reset requirements and hierarchy callback results. Do not infer every platform's DPC wiring from generic documentation.
- Source archaeology limit: no full local upstream clone and no verified new lore maintainer thread/merge-message evidence in this interval. This is a bounded no-new-delta statement, not proof that no development occurred.
- Labs are instructions and expected-output guidance only. No source checkout, git log, build, lspci, QEMU, AER/DPC injection, FLR, hot-unplug, DMA API debug, KUnit, kselftest, KASAN/KCSAN or physical hardware validation was executed.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Next: Lesson 97 — PCIe platform/Root Complex integration, firmware-first error handling and host-controller recovery, unless repository/upstream inspection finds a more urgent gap.


## Authoritative checkpoint — 2026-12-09 17:12 IST

- Inspected live `main` before authoring: Lesson 96 exists and is the latest sequential lesson; Lesson 97 was absent; interview bank ended at Question 1086. Read Lesson 96, the full current upstream-watch tail, progress/curriculum/driver-track/masterclass README/root README and recent repository commits.
- Added [Lesson 97](lessons/00-foundations/lesson-97-pcie-root-complex-host-controller-firmware-first-aer.md): Root Complex/Host Bridge/Root Port topology, ACPI versus DT discovery, ECAM and `pci_ops`, outbound `ranges`, inbound `dma-ranges`, probe ordering, MSI/INTx domains, firmware-first/native AER/DPC ownership and safe host bridge/ECAM removal.
- Pinned source baseline to Linux v7.4-rc6 (`292ac9b693fa0ccb541abb54c60a8507507ce364`). The v7.4-rc6 PCI host-controller guide is linked with the PCI ACPI, ECAM, DesignWare and PCI-core implementation paths.
- Added Questions 1087–1096: 4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture/trade-off, with answer checkpoints and cross-link.
- Upstream checkpoint compared with the previous 16:17 IST checkpoint: kernel.org still lists mainline 7.4-rc6 (2026-12-06), stable 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 are marked EOL. Latest indexed linux-next remains next-20261208 (2026-12-08).
- Linus mainline mirror latest visible commit is `b83b037f934ea2bca81cc159e11e6814bb435ac7` (merge `ternary-nospec`, 2026-12-08 18:18:20 UTC). It and the surrounding fs/arm64 nospec changes predate the 16:17 IST checkpoint; no newer Linus merge was found in the inspected 20-commit history. No new mainline PCI host-controller merge since the prior checkpoint was verified.
- Relevant review evidence: [PCI/ACPI v3 patch 12/13, posted 2026-12-07](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/20795.html) discusses root-bus/host-bridge references, ECAM invalidation, in-flight config accesses, resource-tree teardown and SR-IOV PF/VF lifetime. It is proposed/review, not merged functionality. [PCI/DPC ownership v3 series](https://lists.openwall.net/linux-kernel/2026/11/18/2976) also remains a review-stage ownership design; do not treat `native_dpc` behavior as changed in v7.4-rc6 based on this series.
- Source archaeology used the documented host-controller driver guide and exact review patch rationale/diff. No local full upstream clone or git blame was available; no proprietary SoC behavior is inferred.
- Labs are instructions only. No DT schema check, source build, QEMU, lspci, ECAM, config-space, MSI, IOMMU, host-bridge remove/reprobe, KUnit, kselftest or physical PCIe hardware test was executed.
- Six learning paths and the dedicated driver lifecycle/capstone remain active. Next: Lesson 98 — USB host/device controller architecture, xHCI rings, TRBs, DMA, interrupts and reset/recovery, unless repository/upstream inspection finds a higher-priority gap.




## Authoritative checkpoint — 2026-12-09 18:18 IST

- Sequential latest lesson: **Lesson 98 — USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery**.
- Previous verified lesson: Lesson 97 — PCIe Root Complex and Host Controller Engineering.
- Interview bank endpoint: **Question 1106**; Lesson 98 added Questions 1097–1106 (10 new topic-specific questions). Existing bank preserved.
- Six coherent learning paths and dedicated driver lifecycle/capstone track remain active.
- Source baseline: Linux **v7.4-rc6**; kernel.org checked 2026-12-09 reports stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261208.
- Upstream delta since 17:12 IST: **no material delta independently verified**. Do not repeat earlier PCI/ACPI proposals as new or claim new xHCI merges.
- Lesson 98 covers USB core/HCD/xHCI separation, command/transfer/event rings, TRBs and cycle-bit ownership, DMA ordering, URB submission/cancellation, event processing, MSI/interrupters, USB audio/isochronous traffic, DWC3 role distinction, runtime PM and reset/disconnect teardown.
- Validation status: labs are documented only. No kernel/module build, usbmon capture, xHCI runtime test, controller reset, USB audio, role switch, KUnit, kselftest or physical hardware test was executed.
- Latest lesson file: [lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md](lessons/00-foundations/lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md).
- Next: **Lesson 99 — USB gadget/UDC and DWC3 dual-role lifecycle, endpoint request queues, EP0 control transfers, role-switch coordination, PHY/PM and teardown**, subject to fresh repository/upstream inspection.


## Authoritative checkpoint — 2026-12-09 19:15 IST

- Sequential latest lesson: **Lesson 99 — USB Gadget Framework, UDC and DWC3 Dual-Role Lifecycle**.
- Previous lesson inspected: Lesson 98 — USB host/xHCI rings, TRBs, DMA and recovery.
- Interview bank prior endpoint: Question 1106. Lesson 99 adds Questions **1107–1116** (10 non-duplicate topic-specific questions: 4 fundamentals, 3 source/API, 2 debugging, 1 staff architecture trade-off).
- Six learning paths and dedicated driver lifecycle/capstone remain active.
- Source baseline: Linux **v7.4-rc6**, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Upstream checkpoint compared with 18:18 IST: kernel.org still lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261208. 5.15.227 and 5.10.276 are EOL.
- New mainline merge since the prior checkpoint: EROFS fixes merge `a881f0a88e12fc971c84ea699875540ecc3681e0`; its metadata-offset fix addresses out-of-bounds reads and remount option preservation. This is unrelated to USB. No USB gadget/UDC/DWC3 merge was verified. Mainline latest inspected history also contains probes fixes and wireless restart behavior; details/classification are in UPSTREAM-TREND-WATCH.md.
- No newer linux-next snapshot or relevant USB review series was independently verified; no USB trend is asserted.
- Lesson 99 covers configfs gadget composition, composite and UDC layering, EP0 setup/data/status, endpoint request queue/giveback lifetime, DWC3 dual-role integration, role-switch sequencing, PHY/clocks/resets/power, runtime PM, DMA quiescence and removal races.
- Labs are instructions only. No build, configfs gadget bind, gadget enumeration, usbmon, role switch, suspend/resume, KUnit, kselftest or physical USB gadget validation was executed.
- Lesson file: [lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md](lessons/00-foundations/lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md).
- Next lesson: **Lesson 100 — USB Type-C, USB Power Delivery, connector/role policy and UCSI/TCPM integration**, subject to fresh repository/upstream inspection.

## Authoritative checkpoint — 2026-12-09 20:14 IST

- Sequential latest lesson: **Lesson 100 — USB Type-C, USB Power Delivery, UCSI, TCPM and Connector Policy**.
- Previous lesson inspected: Lesson 99 — USB Gadget/UDC and DWC3 dual-role lifecycle.
- Interview bank prior endpoint: Question 1116. Lesson 100 adds Questions **1117–1126** (4 fundamentals, 3 source/API, 2 debugging, 1 staff architecture trade-off).
- Six learning paths and dedicated driver lifecycle/capstone remain active.
- Source baseline: Linux **v7.4-rc6** (292ac9b693fa0ccb541abb54c60a8507507ce364).
- kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261208; 5.15.227 and 5.10.276 EOL.
- Mainline comparison: latest inspected Linus history unchanged at b83b037f934ea2bca81cc159e11e6814bb435ac7; no new mainline merge independently verified since 19:15.
- Meaningful review activity: UCSI v4 silent PPM completion recovery; UCSI ACPI remove UAF; Cadence USB3 fast OTG timing after power-lost resume; related TCPCI/TCPM alert/current/PM reviews. All are **proposed/review**, not released behavior. Evidence in UPSTREAM-TREND-WATCH.md.
- Lesson 100 covers CC attach/orientation, power/data-role distinction, PD contract state, TCPM/TCPCI versus UCSI, Type-C class, mux/retimer, USB role switch, regulator/firmware ownership, SoC integration, PM, error recovery and teardown.
- Labs are instructions only. No kernel build, PD analyzer, TCPC I2C, VBUS measurement, role swap, suspend/resume, KUnit, kselftest or hardware validation was executed.
- Lesson file: [lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md](lessons/00-foundations/lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md).
- Next: **Lesson 101 — USB4/Thunderbolt router topology, tunnels, bandwidth allocation, retimers and NHI/ICM ownership**, subject to fresh repository/upstream inspection.


## Latest sequential lesson — Lesson 101 (2026-12-09 21:12 IST)

[Lesson 101 — USB4/Thunderbolt Router Topology, Tunnels, NHI and Platform NHI](lessons/00-foundations/lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md) is latest on main. Interview bank extends through Question 1136. Source baseline Linux v7.4-rc6. Covers routers/ports/adapters/paths/tunnels, NHI and connection-manager roles, PCI NHI versus platform NHI, proposed ARM64 SoC integration, DMA/IOMMU, link training, bandwidth, security authorization, PM and hot-unplug. The platform-NHI v4 series is explicitly proposed/review, not released. Labs documented only; no build or hardware validation claimed. Six learning paths and driver lifecycle/capstone remain active.

**Next:** Lesson 102 — USB4 router discovery and connection-manager internals: topology reconciliation, authorization, control-channel transactions, tunnel resource allocation and recovery, subject to fresh repository/upstream inspection.


## Authoritative checkpoint — 2026-12-09 22:12 IST

- Sequential latest lesson: **Lesson 102 — USB4 Connection Manager: Router Discovery, Authorization, Control Transactions, Tunnel Allocation and Recovery**.
- Previous lesson inspected: Lesson 101 — USB4/Thunderbolt router topology, tunnels, NHI and platform NHI.
- Interview bank prior endpoint: Question 1136. Lesson 102 adds Questions **1137–1146** (4 fundamentals, 3 source/API, 2 debugging, 1 staff architecture trade-off).
- Six learning paths and dedicated driver lifecycle/capstone remain active.
- Source baseline: Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Fresh kernel.org: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261208; 5.15.227 and 5.10.276 EOL.
- Upstream delta since 21:12: UUID v3 and platform-NHI/timing proposals remain review-stage; stable PCIe adapter Detect-state precondition commit 69a7b98770b7e80deec0465d97710611a0e51774 is released/stable evidence. No new mainline USB4 merge or newer linux-next snapshot independently verified.
- Lesson covers software CM versus ICM, topology, router identity/configuration, authorization, async transaction generations, tunnel paths, PCIe readiness, stale completion, disconnect/reset, platform-NHI, DMA/IOMMU and PM.
- Validation: no build, module load, tunnel allocation, enumeration, PCIe hotplug, IOMMU injection, PM, KUnit, kselftest or physical SoC experiment executed. Labs are instructions only.
- Lesson: [lesson-102](lessons/00-foundations/lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md).
- Next: **Lesson 103 — USB4 tunnel resource arbitration, bandwidth allocation, DP/PCIe/USB3 coexistence and fairness**, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-09 23:19 IST

- Sequential latest lesson: **Lesson 103 — USB4 Bandwidth Allocation, Tunnel Resource Arbitration and QoS**.
- Previous lesson inspected on main: Lesson 102 — USB4 Connection Manager, router discovery, authorization, tunnel allocation and recovery.
- Interview bank prior endpoint: Question 1146. Lesson 103 adds Questions **1147–1156** (4 fundamentals, 3 source/API, 2 debugging, 1 staff architecture trade-off).
- Six coherent learning paths and dedicated driver lifecycle/capstone remain active.
- Source baseline: Linux **v7.4-rc6**. Fresh kernel.org index checked 2026-12-09: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; linux-next next-20261208. 5.15.227 and 5.10.276 are marked EOL.
- Upstream comparison: previous dated checkpoint 22:12 IST. No newer linux-next snapshot was visible. No new USB4 bandwidth-arbitration mainline merge or maintainer-backed new review series was independently verified in this run. Earlier platform-NHI/UUID/link-timing proposals remain proposed/review and are not re-labelled as new activity. See UPSTREAM-TREND-WATCH.md.
- Lesson 103 covers per-hop/per-direction capacity, reservations versus measured throughput, DP/PCIe/USB3 demand, transaction/rollback invariants, concurrency, link retraining, ambiguous command timeout, hot-unplug, fairness and SoC NoC interaction.
- Lab is a deterministic userspace C model with documented expected output; it was not compiled or executed. No kernel build, USB4 tunnel, DP mode, PCIe/USB3 concurrent load, KUnit, kselftest, IOMMU or physical hardware test is claimed.
- Lesson file: [lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md](lessons/00-foundations/lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md).
- Next: **Lesson 104 — USB4/Thunderbolt observability, tracepoints, performance characterization and fault-injection validation**, subject to fresh repository/upstream inspection.


## Authoritative checkpoint — 2026-12-10 00:11 IST

- Sequential latest lesson: **Lesson 104 — USB4/Thunderbolt Observability, Performance Characterization and Fault-Injection Validation**.
- Previous lesson inspected on main: Lesson 103 — USB4 bandwidth allocation, tunnel resource arbitration and QoS.
- Interview bank before this run ended at Question 1156. Lesson 104 adds Questions **1157–1166** (4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture trade-off).
- Six coherent learning paths and the dedicated driver lifecycle/capstone track remain active.
- Source baseline: Linux **v7.4-rc6**, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Fresh kernel.org check on 2026-12-10 00:11 IST: mainline 7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; latest official linux-next next-20261208. 5.15.227 and 5.10.276 are marked EOL. [kernel.org](https://www.kernel.org/).
- Linus mainline history was rechecked: latest inspected merges include `b83b037f934ea2bca81cc159e11e6814bb435ac7` (ternary-nospec), `a881f0a88e12fc971c84ea699875540ecc3681e0` (EROFS fixes) and `cdbff996b9c6c0da838ae123222f7454a4888001` (probes fixes). No new USB4-specific mainline merge since prior checkpoint independently verified.
- Lesson 104 covers layered observability, tracefs discovery, dynamic ftrace/debug, sysfs/debugfs, cross-layer event timelines, performance distributions, USB audio/NVMe correlation, hot-unplug/reset/PM races, KUnit/kselftest, sanitizers and safe fault-injection boundaries.
- Labs are documented only. No kernel build, Python execution, trace capture, USB4/Thunderbolt/PCIe/USB audio test, KUnit, kselftest, KASAN/KCSAN run or hardware benchmark was performed.
- Lesson file: [lesson-104-usb4-observability-performance-characterization-fault-injection.md](lessons/00-foundations/lesson-104-usb4-observability-performance-characterization-fault-injection.md).
- Next: **Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling**, subject to fresh repository/upstream inspection.



## Authoritative checkpoint — 2026-12-10 01:16 IST

- Repository inspection on `main`: Lesson 104 exists and is the latest sequential lesson; Lesson 105 did not exist before this run. Prepared and published **Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling**. Next sequential lesson: 106.
- Interview bank was inspected at its actual end: Questions **1–1166** were present, with Lesson 104 ending at 1166. Added Questions **1167–1176** for Lesson 105 (4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture trade-off). Do not infer question count from stale summaries.
- Six coherent learning paths and the dedicated driver lifecycle/capstone track remain active.
- Release check: official kernel.org archive search result reports mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208**. A third-party index mentioned next-20261209, but that newer snapshot was not verified on the official kernel.org index and is not treated as official here. [kernel.org archive](https://cdn.kernel.org/).
- Security source baseline: Linux v7.4-rc6 tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Lesson distinguishes authorization, PCIe enumeration, requester identity and IOMMU DMA isolation; includes read-only inventory and C userspace logic model.
- Upstream briefing: released documentation describes Thunderbolt device authorization/deauthorization and IOMMU DMA protection as distinct mechanisms. Deauthorization can remove the PCIe tunnel, so storage can lose access. See [Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst) and [current documentation result](https://www.kernel.org/doc/html/v6.1/admin-guide/thunderbolt.html). No new security-specific USB4 mainline merge or maintainer-backed review series was independently verified in this run.
- Trend observations: (1) policy authorization and DMA confinement are separate controls (documented interface); (2) requester identity/topology defines meaningful IOMMU isolation boundaries (IOMMU/PCI architecture); (3) teardown correctness is part of security because stale DMA after timeout/reset can violate memory lifetime. These are architectural observations, not claims of new feature merges.
- Lesson file: [lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md](lessons/00-foundations/lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md).
- Validation: no kernel build, C compilation/execution, IOMMU attack test, physical USB4/Thunderbolt device, PCIe reset/hot-unplug, KUnit, kselftest, KASAN or KCSAN run. Labs are instructions only. No local git log/blame was run; exact release-pinned source links are provided for archaeology.
- Next: **Lesson 106 — USB4/Thunderbolt firmware trust, NVM update integrity, secure boot chain and recovery**, subject to fresh repository and upstream inspection.



### Upstream verification addendum — 2026-12-10 01:16 IST

After the checkpoint was written, the current Linus mainline mirror log and full GitHub commit diffs were inspected. Three full-SHA merges are confirmed: ternary-nospec `b83b037f934ea2bca81cc159e11e6814bb435ac7`, EROFS fixes `a881f0a88e12fc971c84ea699875540ecc3681e0`, and probes fixes `cdbff996b9c6c0da838ae123222f7454a4888001`. The first hardens selected fd-type checks against speculative type confusion; the second validates EROFS metadata offsets/remount behavior; the third fixes kprobe range boundaries and uprobe return-probe timer/SRCU lease behavior. Exact diffs and backport/validation notes are in the appended mainline-history addendum in UPSTREAM-TREND-WATCH.md. These are merged mainline changes, not new USB4 changes and not asserted as stable releases.


### Lesson 106 — 2026-12-10 02:16 IST

- **Completed:** [Lesson 106 — USB4/Thunderbolt Firmware Trust, NVM Update Integrity, Secure Boot and Recovery](lessons/00-foundations/lesson-106-usb4-firmware-trust-nvm-update-integrity-secure-boot-recovery.md).
- **Interview bank:** Questions **1–1186**; added 1177–1186 (four fundamentals, three source/API, two debugging, one staff architecture trade-off).
- **Coverage:** trust chain versus payload integrity versus device authentication; fwupd/LVFS workflow; vendor NVM validation; write/authentication/activation separation; runtime PM/domain locking; host versus downstream reset; power loss, safe mode, retimer lifecycle, observability and validation strategy.
- **Upstream:** official kernel.org status checked; latest listed linux-next is next-20261209. No new USB4-specific mainline firmware update merge was verified. Details and exact classifications are in UPSTREAM-TREND-WATCH.md.
- **Validation:** pinned v7.4-rc6 Thunderbolt admin guide, nvm.c and switch.c fetched and inspected. Labs documented only; no compilation/execution, firmware flash, power-cut, recovery, KUnit, kselftest or hardware validation. Local git log/blame and complete lore review archaeology unavailable.
- **Next:** Lesson 107 should move to cross-subsystem firmware update architecture and reliability, or return to the broader firmware/remoteproc/SCMI path after inspecting repository progression and upstream changes.

## Checkpoint — 2026-12-10 03:18 IST

- Inspected the existing Lesson 106 source, current sequential ledger, curriculum, driver track, interview bank and prior upstream checkpoint before continuing. No Lesson 107 file existed on main.
- Added [Lesson 107 — Linux Firmware Architecture: remoteproc, RPMsg, Mailbox, SCMI and Secure Firmware Lifecycle](lessons/00-foundations/lesson-107-remoteproc-rpmsg-mailbox-scmi-firmware-ipc-lifecycle.md).
- Coverage: remoteproc lifecycle/ELF resource tables, virtio-RPMsg channels/endpoints/backpressure, mailbox signaling, SCMI management plane, DSP/ASoC integration, DMA/IOMMU lifetime, restart epochs, crash recovery, security, observability and failure-first validation.
- Interview bank extended with Questions 1187–1196; previous recorded total 1186, new intended continuous range 1–1196.
- Lab is a single-threaded C11 transaction-epoch policy model. It is provided with build/run commands and expected output; it was not compiled or executed in this run.
- No kernel build, remoteproc boot, RPMsg transport, mailbox IRQ, SCMI transaction, DSP/audio, DMA/IOMMU, firmware crash/recovery, KUnit, kselftest or physical hardware test is claimed.
- Source links are pinned to Linux v7.4-rc6 tag commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Exact platform reset/quiescence and cache-coherency guarantees remain hardware-specific.
- Six learning paths and the dedicated driver lifecycle/capstone track remain active. Next sequential lesson: Lesson 108 — DSP firmware crash recovery, shared-memory DMA ownership and audio pipeline restoration.



## Authoritative checkpoint — 2026-12-10 04:14 IST

- Reconciled the repository rather than trusting stale summaries: Lesson 107 exists on `main`; the end of the dated ledger identifies Lesson 107 as latest and Lesson 108 as next. Several older top-of-file and README summaries still report earlier lesson numbers and are historical/stale.
- Added [Lesson 108 — DSP Firmware Crash Recovery, DMA Ownership and Audio Pipeline Restoration](lessons/00-foundations/lesson-108-dsp-firmware-crash-recovery-dma-ownership-audio-restoration.md). Next sequential lesson: Lesson 109, subject to fresh inspection.
- Interview bank inspected through Question 1196; added Questions **1197–1206** (4 fundamentals, 3 source/API, 2 debugging and 1 staff architecture trade-off). New intended total: 1206.
- Six learning paths and the dedicated driver lifecycle/capstone track remain active.
- Lesson source baseline: Linux v7.4-rc6 tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`; source links cover remoteproc, RPMsg, DMA API, ASoC and ALSA. Platform-specific DMA stop/reset guarantees are explicitly not generalized.
- Lesson includes ownership state table, restart epochs, full recovery state machine, IRQ/work teardown, DMA/IOMMU/cache-coherency failure modes, ASoC/ALSA restoration, alternative recovery designs, C11 policy model, trace strategy, KUnit/kselftest and fault-injection plan.
- **Validation:** no kernel build, C compilation/execution, DSP boot/crash, DMA/IOMMU test, PCM stream, KUnit, kselftest, KASAN, KCSAN or hardware test was run. Lab output is expected output only. Local git log/blame and complete lore archaeology were not available.
- Repository progress discrepancy noted: old top summaries claim Lesson 95/104; appended sequential record and existing Lesson 107 file establish 107 as the latest prior lesson. This checkpoint is the current authoritative record.
- Latest official kernel.org archive observed mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. The current Linus GitHub commit listing includes newer merges not reflected by the release-index RC label; see the dated trend-watch addendum for precise classification.
- [Lesson 108](lessons/00-foundations/lesson-108-dsp-firmware-crash-recovery-dma-ownership-audio-restoration.md).



 
## Authoritative checkpoint — 2026-12-10 05:19 IST

- Re-read the latest upstream checkpoint, Lesson 108, interview-bank tail, curriculum, driver lifecycle track and README on main before selecting the next lesson. Lesson 108 was the latest sequential lesson; Lesson 109 did not exist.
- Added [Lesson 109 — Linux DMA Architecture: DMA API, DMAengine, Descriptor Rings, Coherency and IOMMU](lessons/00-foundations/lesson-109-linux-dma-api-dmaengine-descriptor-rings-coherency-iommu.md).
- Interview bank was inspected through Question 1206; added Questions **1207–1216** with required 4 fundamentals, 3 API/implementation, 2 debugging and 1 architecture/design trade-off.
- Coverage: DMA address spaces; coherent and streaming mappings; DMAengine client lifecycle; scatter-gather; descriptor ownership and barriers; cyclic audio DMA; IOMMU mapping lifetime; PCIe/DSP reset; PM, IRQ and callback teardown; observability and fault injection.
- Lab programs are instructional source and expected invariants only. No C compilation/execution, kernel build, DMA hardware, IOMMU fault, DMAengine, ALSA playback/capture, KUnit, kselftest, KASAN/KCSAN or physical SoC validation was performed.
- Upstream release check at this checkpoint: kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. No newer official snapshot was visible. The Xen lifetime/concurrency mainline briefing from the 04:14 checkpoint remains the only selected material delta; no new DMA/IOMMU merge with sufficiently verified exact revision was selected in this interval.
- Source baseline is Linux v7.4-rc6. DMA API, DMAengine, IOMMU and ALSA links are pinned. Exact reset/idle, cache and IOTLB behavior remains provider/architecture/device specific.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Older summary headings in README/masterclass README are stale; this appended dated ledger is authoritative.
- Next sequential lesson: **Lesson 110 — DMAengine Provider Internals, Virtual Channels, IRQ/Tasklet Completion and Termination Semantics**, subject to fresh repository/upstream inspection.


## Authoritative checkpoint — 2026-12-10 06:10 IST

- Re-inspected main before continuing: Lesson 109 was the latest lesson; Lesson 110 did not exist. Read the current sequential ledger, Lesson 109, interview-bank tail, curriculum, trend-watch checkpoint, driver lifecycle track and README. Older README summaries are historical/stale; this appended ledger remains authoritative.
- Added [Lesson 110 — DMAengine Provider Internals: Virtual Channels, Completion, Termination and Recovery](lessons/00-foundations/lesson-110-dmaengine-provider-internals-virtual-channels-irq-completion-termination.md).
- Interview bank was inspected through Question 1216; added Questions **1217–1226** (4 fundamentals, 3 source/API implementation, 2 debugging and 1 architecture trade-off). Intended continuous total: **1226**.
- Coverage: provider/client split; dma_device operations; channel resource lifecycle; descriptor/cookie accounting; physical versus virtual channels; arbitration/fairness; IRQ callback context; asynchronous termination versus synchronize; PM, reset and client teardown; ALSA/SPI/UART/PCIe/NoC integration.
- Lab: deterministic C11 virtual-channel scheduling and termination model with build/run commands and expected output. It is instructional source only and was not compiled or executed.
- Upstream checkpoint: official kernel.org labels mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. No material new DMAengine/DMA API/IOMMU change was verified since 05:19. Exact status and classifications are in UPSTREAM-TREND-WATCH.md.
- Source baseline: Linux v7.4-rc6 provider/client guides, dmaengine.c and include/linux/dmaengine.h. Provider synchronize contract is distinguished from asynchronous terminate. Local git log/blame, full mainline merge comparison, complete subsystem pull-request and lore archaeology remain incomplete.
- **Validation:** no compile/run, kernel build, DMAengine test-client, physical DMA controller, cyclic PCM, SPI/UART, runtime-PM, reset, KUnit, kselftest, lockdep, KASAN or KCSAN test was performed. Expected output is not a result.
- Six learning paths and the dedicated driver lifecycle/capstone remain active.
- Next sequential lesson: **Lesson 111 — DMAengine Provider Implementation Lab: virt-dma helpers, descriptor queues, residue accounting, cyclic period callbacks and KUnit state testing**, subject to fresh repository/upstream inspection.


### Upstream correction/addendum — 2026-12-10 06:10 IST

Focused mainline history inspection after the initial Lesson 110 checkpoint found a previously unrecorded merged DMAengine fix pull: [bb13fcd7f4385fdf64340e5561a26bd951bc3d78](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), dated 2026-11-28. Exact changes include [R-Car descriptor unmapping](https://github.com/torvalds/linux/commit/0ca154b10168d8874b871edf5510640c51b326c3) on completion and reinitialization, [R-Car PM helper correction](https://github.com/torvalds/linux/commit/d3c108c095712a3b7eab292ef7ea9a57ff5cd5d7), STM32 MDMA PM reference unwind, and IDXD cdev minor-ID cleanup. These are merged-mainline classifications; stable/LTS backport status is not claimed. See the detailed old/new behavior and validation guidance in Lesson 110 and UPSTREAM-TREND-WATCH.md.


## Authoritative checkpoint — 2026-12-10 07:16 IST

- Re-inspected `main` before selecting the next sequential lesson: Lesson 110 was latest; interview bank ended at Question 1226; read the dated upstream checkpoint and existing progress/curriculum/driver track.
- Added [Lesson 111 — DMAengine Provider Implementation: virt-dma, Descriptor Queues, Residue, Cyclic Callbacks and KUnit](lessons/00-foundations/lesson-111-dmaengine-virt-dma-provider-implementation.md).
- Added interview Questions **1227–1236**: four fundamentals, three source/API/implementation, two debugging and one architecture trade-off, plus two staff-level extensions. Bank now extends through Question 1236 (continuous numbering recorded; no independent parser count run).
- Updated the upstream checkpoint with newly observed Linus mainline merge fixes dated 2026-12-09/10. The official kernel.org index remains mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209.
- Lesson 111 source baseline is v7.4-rc6 and links virt-dma implementation/header, DMAengine core/API and provider documentation. It covers descriptor/cookie/hardware identity, helper roles, residue, cyclic callback semantics, completion, failure unwind, IRQ/terminate/reset races, PM and KUnit/DMATEST validation.
- Lab commands and expected output are instructional. The C11 model was **not** compiled or executed. No kernel build, DMAengine test-client, KUnit, kselftest, DMA API debug, lockdep, KASAN/KCSAN, physical DMA, cyclic audio, SPI/UART, IOMMU, PM or reset validation was run.
- Six learning paths and the dedicated driver lifecycle/capstone track remain active. No previous lesson was overwritten.
- Upstream/source archaeology limits: GitHub mainline commit history was inspected; no local git log/blame was available. Full lore thread review and subsystem pull-request patch-by-patch review remain incomplete. No proprietary hardware behavior is inferred.
- Next sequential lesson: Lesson 112 should progress into DMAengine provider testing and reliability—KUnit state-machine tests, DMAengine test-client, fault injection and trace-based performance/recovery—after fresh repository/upstream inspection.



## Authoritative checkpoint — 2026-12-10 08:18 IST

- Re-inspected main before lesson selection: Lesson 111 was the latest sequential lesson; interview bank ended at Question 1236. Read the current upstream checkpoint, curriculum, driver lifecycle track and README. Added [Lesson 112 — DMAengine Provider Reliability, KUnit, Fault Injection and Trace-Based Validation](lessons/00-foundations/lesson-112-dmaengine-provider-reliability-testing-fault-injection-tracing.md).
- Added Questions **1237–1246**: four fundamentals, three source/API/implementation, two debugging scenarios and one architecture/design trade-off. See the interview bank for concise answer checkpoints.
- Lesson scope: layered test strategy; KUnit state-machine invariants; DMAengine test-client safety; kselftest orchestration; controlled fault injection; trace timelines; latency distributions; lost/late IRQ, IOMMU, PM, callback/remove and cyclic-audio failure scenarios.
- Source baseline Linux v7.4-rc6; links are release-pinned. Lab commands and expected output are instructional. No C compilation/execution, DMATEST, KUnit, kselftest, fault injection, trace capture, benchmark, sanitizer, kernel build or physical DMA/IOMMU/audio validation was performed.
- Upstream checkpoint: kernel.org currently lists mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. See UPSTREAM-TREND-WATCH.md for selected Linus mainline security/robustness merges. linux-next is an integration snapshot, not released functionality.
- Six learning paths and dedicated driver lifecycle/capstone remain active. No prior lesson was overwritten. Older summary counts are historical; this appended dated ledger is authoritative.
- Source archaeology remains partial: GitHub mainline history was inspected, but local git log/blame and full lore/subsystem-pull review were not completed. No proprietary hardware behavior is inferred.
- Next lesson: Lesson 113 should move to DMA performance characterization and bandwidth arbitration across audio, storage and peripheral clients, subject to fresh repository/upstream inspection.


## Authoritative checkpoint — 2026-12-10 09:19 IST

- Re-inspected `main` before lesson selection. Lesson 112 was latest; interview bank ended at Question 1246; read the previous upstream checkpoint and current curriculum/driver track.
- Published [Lesson 113 — DMA Performance Characterization and Multi-Client Bandwidth Arbitration](lessons/00-foundations/lesson-113-dma-performance-characterization-multi-client-bandwidth-arbitration.md).
- Added Questions **1247–1256** (4 fundamentals, 3 source/API or measurement implementation, 2 debugging scenarios, 1 architecture trade-off). The question bank now extends through 1256; numbering is sequential.
- Curriculum focus: throughput versus latency/tail jitter, DMA queue wait versus engine service versus IRQ/callback delay, DRAM/NoC contention, interconnect bandwidth votes, non-preemptible transfer quantum, fixed priority versus round-robin/weighted credits/deadline-aware admission, audio deadlines versus storage/SPI/DSP traffic.
- Official kernel.org index checked 2026-12-10: mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. See UPSTREAM-TREND-WATCH.md.
- Compared with the 08:18 checkpoint: no newer Linus mainline commit/merge was positively verified in the inspected public commit listing; no new DMAengine/DMA API/IOMMU/interconnect change was established. Existing ternary-nospec, EROFS, probes, block/io_uring and prior DMAengine fixes remain as previously classified. No new linux-next-only or proposed patch is promoted.
- Lesson links APIs/docs pinned to v7.4-rc6. Lab A arithmetic expected output is documented but not executed; Lab B requires actual trace CSV and was not run. No kernel build, DMA benchmark, trace capture, HIL, KUnit, kselftest, KASAN or KCSAN result is claimed.
- Source archaeology remains partial: repository files/history were inspected through GitHub file/commit interfaces, but local git log/blame and complete lore/subsystem pull-request review were unavailable. No proprietary SoC arbitration behavior is inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active. Older README summaries are historical; this dated ledger is authoritative. No prior lesson was overwritten.
- Next sequential lesson: **Lesson 114 — Interconnect Framework, QoS Paths, Bandwidth Voting and Runtime-PM Coupling**, subject to fresh repository and upstream inspection.


## Authoritative checkpoint — 2026-12-10 10:17 IST

- Re-inspected `main` before selecting the next lesson: Lesson 113 was latest; interview bank ended at Question 1256; Lesson 114 path did not exist. Read the last dated upstream checkpoint, curriculum, driver track and README.
- Published [Lesson 114 — Linux Interconnect Framework: QoS Paths, Bandwidth Voting and Runtime-PM Coupling](lessons/00-foundations/lesson-114-linux-interconnect-framework-qos-bandwidth-voting-runtime-pm.md). Baseline v7.4-rc6; covers path acquisition, average/peak units, request aggregation, provider callbacks, DT topology, runtime PM, clocks, error rollback, observability and DMA/audio/PCIe use cases.
- Added Questions **1257–1266**: four fundamentals, three API/source implementation, two debugging and one architecture trade-off, with concise answer checkpoints and staff-level emphasis.
- Kernel.org checked 2026-12-10: mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. See upstream watch. The kernel.org index does not prove mainline commits are in stable/LTS.
- Compared visible Linus history with 09:19 checkpoint: latest listed commits remain Dec 8-era; no newer mainline merge or interconnect-specific change was positively established. No new DMA/interconnect feature or linux-next proposal is invented. Existing workqueue, sched_ext, Xen and earlier security/filesystem/tracing/block items remain classified as previously recorded.
- Source baseline links point to v7.4-rc6 Interconnect core/header/docs. Lab arithmetic and commands are instructional; Python was not run. No kernel build, dtbs_check, KUnit, provider firmware, runtime-PM, trace, HIL, NoC counter or physical QoS validation was performed.
- Full linux-next diff scan, subsystem PR patch review, lore thread review, local git log/blame and target provider archaeology remain incomplete. No proprietary SoC behavior is inferred.
- Six learning paths and driver lifecycle/capstone remain active; no previous lesson overwritten. Next sequential lesson: **Lesson 115 — Clocks, Resets and Regulators: Consumer/Provider Dependencies, Bulk APIs and Runtime/System PM sequencing**, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-10 11:18 IST

- Re-inspected main: Lesson 114 latest; interview bank ended at 1266; Lesson 115 path absent. Read curriculum, trend watch, driver track, README and existing Lesson 18. Since Lesson 18 already covers consumer-side clocks/resets/regulators and PM sequencing, Lesson 115 deliberately advances to provider internals rather than repeating it.
- Published [Lesson 115 — CCF Provider Internals, Rate Negotiation and genpd Integration](lessons/00-foundations/lesson-115-common-clock-framework-provider-rate-negotiation-genpd-integration.md), sources pinned to v7.4-rc6. Covers clk_ops, round_rate/determine_rate, parent selection, shared PLL topology, bounded lock waits, partial-programming failure, provider lifetime, CCF/genpd ownership, DMA/IRQ quiescence, KUnit and a Python divider planner.
- Added Questions 1267–1276: 4 fundamentals, 3 source/API implementation, 2 debugging, 1 architecture trade-off.
- kernel.org checked 2026-12-10: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. linux-next is integration, not release.
- New Linus mainline history since 10:17 includes Dec 9 Xen fixes: [netback stale hash reset](https://github.com/torvalds/linux/commit/d369d8cad458e6d1cc66b92a3f9e03c7286b7b45), [multiqueue NAPI multicast serialization](https://github.com/torvalds/linux/commit/eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d), [pciback config-space bounds](https://github.com/torvalds/linux/commit/dfcc1c2997bae07570f819a21d1a6cf4c904e955), [blkback xenbus lifetime](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b), and [Xen event device reference](https://github.com/torvalds/linux/commit/d03e35d8317a1bf2d8c0878472c37fb0aa181307). Also [workqueue freeze/thaw liveness fix](https://github.com/torvalds/linux/commit/587aacc3f2b9c29cd9ded3f20b223f4357f50789) (Dec 8). These are present in Linus mainline history; Cc stable is not proof of backport to every stable/LTS tree.
- No new CCF/genpd-specific merge positively established. No linux-next-only or proposed patch promoted. Full linux-next diff scan, subsystem PR/lore review, local git log/blame and provider-specific archaeology remain incomplete.
- Evidence-backed observations: Xen batch addresses stale protocol state, cross-queue NAPI races, bounds validation and object lifetime; workqueue commit describes suspend/resume reproduction; CCF shared topology/callback context remain engineering concerns grounded in pinned interfaces, not a new feature trend.
- Python lab not executed. No kernel build, provider implementation, KUnit, lockdep, clock trace, PLL measurement, audio/PCIe or physical SoC test claimed. No proprietary behavior inferred. Six learning paths and driver lifecycle/capstone remain active. Next candidate: reset-controller provider and genpd internals.


## Authoritative checkpoint — 2026-12-10 12:15 IST

- Re-inspected `main` before lesson selection: Lesson 115 is latest; interview bank ends at Question 1276; Lesson 116 path did not exist. Read the previous checkpoint, curriculum, interview bank, driver lifecycle track and README. Lesson 115 confirms the prerequisite is provider internals; Lesson 18 consumer-side clock/reset/regulator sequencing could not be located at its expected filename, so no claim is made about that historical lesson's exact file path. Lesson 116 avoids repeating the already recorded consumer fundamentals.
- Published [Lesson 116 — Reset-controller Providers and genpd Internals: Shared Domains, Dependency Ordering and Recovery](lessons/00-foundations/lesson-116-reset-controller-provider-genpd-internals-shared-domain-recovery.md). Linux v7.4-rc6 source baseline. Covers reset_controller_dev/ops, firmware ID translation, shared/exclusive semantics, reset-core SRCU lifetime, genpd init/attachment/subdomains, callback constraints, DSP/DMA/SRAM recovery, failure ordering, KUnit/fault injection and a C11 state model.
- Added Questions **1277–1286**: 4 fundamentals, 3 API/source implementation, 2 debugging scenarios and 1 architecture trade-off. Answers include provider unregister lifetime, shared reset behavior and DMA quiescence.
- Kernel.org checked 2026-12-10: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, linux-next next-20261209. See UPSTREAM-TREND-WATCH.md. linux-next is integration, not released functionality.
- Compared with 11:18 IST: Linus mainline history shows Dec 10 merges [workqueue fixes 07aa4b0](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), [cgroup fixes 469d8be](https://github.com/torvalds/linux/commit/469d8be), [sched_ext fixes 1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396), [libcrypto fixes c19bf10](https://github.com/torvalds/linux/commit/c19bf10), and arm64 compat-vDSO fix [6718b91](https://github.com/torvalds/linux/commit/6718b91). These are merged mainline, not proof of stable backport. No new reset-controller/genpd feature merge was positively established. Existing Dec 9 Xen and Dec 8 ternary-nospec/workqueue findings remain prior items, not new deltas.
- Evidence-backed observation: the latest batch continues lifecycle/concurrency/security maintenance across workqueues, cgroups and sched_ext; this is not evidence of a new reset/genpd API trend. Reset framework source documents SRCU-protected controller detachment and shared-reset accounting; genpd header documents callback flags and dependency behavior. These are source observations, not new feature announcements.
- Full linux-next diff scan, subsystem PR and lore thread review, local git log/blame and provider-specific hardware archaeology remain incomplete. No linux-next/proposed patch is promoted. No proprietary hardware behavior inferred.
- C11 model and source grep commands are instructional and were not run. No kernel build, KUnit, lockdep, PM stress, reset waveform, firmware recovery, DMA/IOMMU or physical SoC test claimed.
- Six learning paths and dedicated driver lifecycle/capstone remain active; prior lessons preserved. Next lesson: continue with a distinct power-management/provider topic (OPP/devfreq/performance-state coupling or firmware-controlled power domains), subject to fresh inspection.


## Authoritative checkpoint — 2026-12-10 13:19 IST

- Re-inspected `main` before selection: Lesson 116 is latest; interview bank ends at Question 1286; Lesson 117 path was absent. Read Lesson 116, progress ledger, curriculum, interview bank, upstream checkpoint, driver engineering track and both READMEs. Existing curriculum already covers OPP/devfreq and interconnect/CCF/reset/genpd, so Lesson 117 advances to the previously unrecorded regulator-provider implementation layer rather than repeating consumer power sequencing.
- Published [Lesson 117 — Regulator Provider Internals: Voltage/Current Constraints, Coupling, Notifications and Fault Recovery](lessons/00-foundations/lesson-117-regulator-provider-internals-voltage-current-coupling-fault-recovery.md), pinned to Linux v7.4-rc6. Covers regulator_desc/ops, provider registration, voltage selector/range mapping, request aggregation, coupled rails, enable accounting, ramp/settling, notifier/fault handling, regmap/I2C errors, provider teardown and DSP/DMA recovery.
- Added Questions **1287–1296**: 4 fundamentals, 3 source/API implementation, 2 debugging and 1 architecture trade-off, with answer checkpoints and cross-links.
- Kernel.org checked 2026-12-10 13:19 IST: mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 marked EOL; latest official linux-next next-20261209. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html. linux-next is integration, not released functionality.
- Compared with 12:15 checkpoint: Linus history shows [fsnotify verify_file hardening 13de73a](https://github.com/torvalds/linux/commit/13de73abd1005327054d7f574099a7af6e52f7e6) and [nfsd lease/create fix merge e844957](https://github.com/torvalds/linux/commit/e844957d87c06463e4a63eae5a2544b9fec88b31). The fsnotify diff now obtains a type-verified struct file before reading private_data, rather than relying on an f_op comparison followed by a separate fd_file() dereference. The nfsd pull avoids breaking a lease while holding the parent lock and preserves O_EXCL/EEXIST semantics using nonblocking lookup behavior. Both are merged mainline; neither is a regulator feature. No new regulator-specific merge was positively established.
- Evidence-backed observations are deliberately narrow: (1) fd-type validation should return/use the verified object rather than re-dereference an untrusted handle (fsnotify commit); (2) filesystem lock scope and lease-breaking side effects need explicit ordering (nfsd merge). Two changes in one window are not asserted as a cross-release trend. No linux-next-only or proposed patch promoted.
- Regulator source links are pinned to v7.4-rc6. Python selector model and git-grep labs are instructional, not executed. No kernel build, PMIC test, KUnit, lockdep, voltage measurement, brownout injection, audio/DSP test or physical SoC validation is claimed.
- Full linux-next diff scan, regulator subsystem pull-request/lore review, local git log/blame and target PMIC/provider archaeology remain incomplete. No proprietary hardware behavior inferred. Six learning paths and dedicated driver lifecycle/capstone remain active; no prior lesson overwritten.
- Next candidate: Lesson 118 — firmware-controlled power/performance states and SCMI power/clock/voltage protocol integration, subject to checking existing firmware/SCMI lessons for duplication.


## Authoritative checkpoint — 2026-12-10 14:12 IST

- Re-inspected main before selection: Lesson 117 was latest; Lesson 118 path was absent; interview bank ended at Question 1296. Read Lesson 117, Lesson 107 (existing remoteproc/RPMsg/mailbox/SCMI overview), progress, curriculum, upstream checkpoint, driver track and READMEs.
- Published [Lesson 118 — SCMI Performance Protocol Internals: OPP Mapping, Fast Channels, DVFS and Firmware Arbitration](lessons/00-foundations/lesson-118-scmi-performance-protocol-internals-opps-fastchannels-dvfs.md). It deepens SCMI beyond Lesson 107: performance-domain discovery, scmi_perf_proto_ops, level/OPP translation, CPUFreq shared-domain masks, asynchronous frequency requests, limits notifications, fast-channel constraints, transport timeout and DSP/audio integration.
- Added Questions **1297–1306** (4 fundamentals, 3 source/API implementation, 2 debugging and 1 architecture trade-off), with answer checkpoints and cross-link.
- Kernel.org checked 2026-12-10: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261209. 5.15.227 and 5.10.276 are marked EOL. No newer linux-next snapshot was visible.
- Compared current Linus mainline history with the 13:19 IST checkpoint. The visible 7.4-rc6 merges for workqueue (07aa4b0), cgroup (469d8be), sched_ext (1746acc), libcrypto (c19bf10) and arm64 compat-vDSO (6718b91) were already recorded in the earlier Lesson 116 checkpoint and their commit metadata predates 13:19 IST. They are included as current briefing context, not falsely counted as new post-checkpoint changes.
- Found the SCMI shared-memory/protocol-table patch series dated 2026-11-16: https://lists.openwall.net/linux-kernel/2026/11/16/1904. It describes uninitialized reg_io_width selection and missing protocol-ID table handling. It predates the prior checkpoint; final merge/release status was not verified and it is not presented as released functionality.
- No new SCMI Performance-specific mainline merge, new linux-next snapshot or post-checkpoint proposal was positively established. **No material upstream delta** is recorded; no trend is invented.
- Source files inspected at v7.4-rc6: drivers/firmware/arm_scmi/perf.c, include/linux/scmi_protocol.h, drivers/cpufreq/scmi-cpufreq.c, drivers/firmware/arm_scmi/driver.c, drivers/firmware/arm_scmi/shmem.c and include/trace/events/scmi.h.
- OPP model, shell source inspection and tracing commands are instructional and were not executed. No kernel build, SCMI transport/firmware test, CPUFreq benchmark, KUnit, kselftest, trace capture, DSP/audio test, physical clock/rail measurement or hardware validation is claimed.
- GitHub source and repository files/history were inspected. Full local git log/git blame, complete SCMI subsystem PR review and full lore archaeology remain outstanding. No proprietary firmware behavior inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active; no prior lesson overwritten. Next candidate: **Lesson 119 — SCMI transport internals and reliability: shared-memory channel state, mailbox signaling, transfer IDs/sequences, timeout/recovery and fault injection**, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-10 15:16 IST

- Re-inspected `main` before selection: Lesson 118 is latest; Question 1306 is the interview-bank tail; Lesson 119 path was absent. Read the complete upstream checkpoint, interview-bank tail, progress, curriculum, driver engineering track, Lesson 118 and repository READMEs. Lesson 107 already introduces SCMI architecture; Lesson 118 covers Performance protocol semantics. Lesson 119 therefore focuses on transport transaction machinery, shared-memory publication, mailbox signaling, token lifetime, timeout, teardown and recovery.
- Published [Lesson 119 — SCMI Transport Internals: Shared Memory, Mailbox Signaling, Timeouts and Recovery](lessons/00-foundations/lesson-119-scmi-transport-internals-shmem-mailbox-timeouts-recovery.md).
- Added Questions **1307–1316**: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off, with concise answer checkpoints and lesson cross-link.
- Kernel.org checked 2026-12-10 15:16 IST: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**; linux-next **next-20261209** (2026-12-09). Kernel.org still marks 5.15.227 and 5.10.276 EOL. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Compared Linus mainline recent commit history with the 14:12 IST upstream checkpoint. The latest visible relevant merge commits (workqueue 07aa4b0, cgroup 469d8be, sched_ext 1746acc, Xen/XSA 544–547 a05103f, NFS lease fix e844957, crypto c19bf10 and arm64 compat-vDSO 6718b91) have commit timestamps before the 14:12 IST checkpoint and/or were already documented in prior checkpoints. They are not counted as new interval changes. **No material post-checkpoint upstream delta positively established.**
- linux-next mirror still identifies next-20261209; no next-20261210 snapshot was visible. No new SCMI transport pull request or post-checkpoint lore series was positively established in this run. No proposed patch is promoted to merged or released functionality.
- Lesson source baseline: Linux v7.4-rc6. Pinned source links cover SCMI core driver.c, shared-memory shmem.c, mailbox.c, common.h, public protocol header, mailbox client/controller APIs and SCMI trace events. Source behavior and general transport engineering interpretations are labelled separately; platform-specific cache and doorbell contracts must be verified against actual binding/firmware documentation.
- Labs include a C11 terminal-state model, pinned source grep commands and conditional tracefs inspection. They are instructional only. The C lab/source commands were not executed; no kernel build, KUnit, KCSAN, KASAN, lockdep, firmware crash, mailbox, shared-memory coherency, trace capture, DSP/audio or physical hardware validation is claimed.
- GitHub files and mainline commit metadata were inspected. Full local git log/blame, exhaustive linux-next diff, complete SCMI subsystem PR/lore archaeology and platform firmware review remain outstanding. No proprietary firmware behavior inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active; previous lessons were not overwritten. Next candidate: **Lesson 120 — SCMI protocol discovery, notifications and multi-agent event semantics**, subject to fresh inspection and non-duplication check.


## Authoritative checkpoint — 2026-12-10 16:11 IST

- Re-inspected `main` before lesson selection: Lesson 119 was latest, Lesson 120 path was absent, and the interview bank ended at Question 1316. Read the upstream checkpoint, Lesson 119, interview tail, curriculum, progress, driver lifecycle track and repository READMEs. Lessons 107/118/119 already cover SCMI overview, Performance protocol and transport transactions; Lesson 120 therefore focuses on Base discovery, version/attribute/command capability negotiation, notification lifecycle, multi-agent state, event ordering/coalescing and callback teardown.
- Published [Lesson 120 — SCMI Protocol Discovery, Notifications and Multi-Agent Event Semantics](lessons/00-foundations/lesson-120-scmi-protocol-discovery-notifications-multi-agent-events.md).
- Added Questions **1317–1326**: 4 fundamentals, 3 source/API implementation, 2 debugging and 1 architecture trade-off, with concise answer checkpoints and lesson cross-link.
- Kernel.org checked at 16:11 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67/6.12.121/6.6.164/6.1.194**, linux-next **next-20261209**. 5.15.227 and 5.10.276 remain marked EOL. Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- linux-next Gitiles confirms tag next-20261209, tag object 0e01c5826b375c5eb9268316519dc8a052d78556 and commit 15908e5a31434d8e401f705a065ad534c8a6b22a. Its integration log includes IOMMUFD, fwctl, KSPP, power sequencing and other subsystem trees; these are linux-next only, not mainline/released features.
- Mainline commit index shows Dec 10 workqueue 07aa4b0, cgroup 469d8be, sched_ext 1746acc, libcrypto c19bf10 and arm64 compat-vDSO 6718b91. All were already captured by the 15:16 IST checkpoint/context; no new post-15:16 mainline delta is claimed.
- No new SCMI-specific mainline merge or discovery/notification proposal since the prior checkpoint was positively established. No new trend is asserted from a single linux-next snapshot.
- Lesson sources are pinned to v7.4-rc6. The C11 reconciliation model, grep commands and trace/fault-injection plan are instructional; they were not executed. No kernel build, KUnit, KCSAN, KASAN, lockdep, firmware event/restart test, trace capture, DSP/audio or physical hardware validation is claimed.
- GitHub files and public upstream indexes were inspected. Full local git log/git blame, exhaustive linux-next SCMI diff, complete SCMI subsystem PR/lore archaeology and platform firmware contract review remain outstanding.
- Six learning paths and the dedicated driver lifecycle/capstone track remain active. No previous lesson was overwritten. Next candidate: **Lesson 121 — SCMI sensor protocol, asynchronous sensor events, timestamping and telemetry-to-policy integration**, subject to fresh inspection and non-duplication check.


## Authoritative checkpoint — 2026-12-10 17:17 IST

- Re-inspected `main` before selection: Lesson 120 was latest, Lesson 121 path was absent, and the interview bank ended at Question 1326. Read the upstream watch, Lesson 120, interview tail, progress, curriculum, driver engineering track and repository READMEs. Lessons 107/118/119/120 cover SCMI overview, performance, transport and discovery/events; Lesson 121 therefore focuses on Sensor protocol descriptors/readings, timestamp domains, buffered/event telemetry, freshness, thermal integration and policy observability.
- Published [Lesson 121 — SCMI Sensor Protocol: Telemetry, Timestamping and Event-Driven Monitoring](lessons/00-foundations/lesson-121-scmi-sensor-protocol-telemetry-timestamping-event-driven-monitoring.md).
- Added Questions **1327–1336**: four fundamentals, three source/API, two debugging and one architecture/trade-off, with answer checkpoints and lesson cross-link.
- Kernel.org checked 2026-12-10 17:17 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**; 5.15.227 and 5.10.276 marked EOL. Latest visible linux-next **next-20261209**. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Mainline commit index was refreshed. Dec 10 visible merge groups remain workqueue 07aa4b0, cgroup 469d8be, sched_ext 1746acc, libcrypto c19bf10 and arm64 compat-vDSO 6718b91. They were already captured in the 16:11 checkpoint; no new post-16:11 merge is positively established. Dec 9 Xen/NFS merges likewise predate the prior checkpoint.
- linux-next mirror still shows next-20261209; no next-20261210 snapshot was visible. Its integration trees are not promoted to mainline/released. No new SCMI sensor-specific mainline merge or sensor PR/lore series was positively verified in this run. Full subsystem PR and lore review remains outstanding.
- Lesson sources are pinned to v7.4-rc6 SCMI and thermal trees, public protocol header and documentation. Firmware sensor IDs, unit/scaling, timestamp clock domain, notification guarantees and sampling behavior are platform/specification dependent.
- C11 freshness/hysteresis model and source-navigation commands are instructional and **not executed**. No kernel build, KUnit, KCSAN, KASAN, lockdep, firmware sensor test, thermal experiment, trace capture, audio test or physical calibration is claimed.
- Full local git log/blame, exhaustive linux-next SCMI sensor diff, full sensor/thermal maintainer mailing-list archaeology and target firmware specification review remain outstanding. No proprietary behavior inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: **Lesson 122 — Linux thermal framework internals: thermal zones, trips, governors, cooling-device state and sensor-to-policy latency**, subject to fresh inspection and non-duplication check.


## Authoritative checkpoint — 2026-12-10 18:14 IST

- Re-inspected `main`: Lesson 121 latest; Lesson 122 path absent; interview bank ended at Question 1336. Read the last upstream checkpoint and Lesson 121 plus progress, curriculum, driver track and README files before selecting the next topic. Lessons 18 and 107/118–121 cover PM/power, SCMI performance/transport/discovery/sensors; Lesson 122 therefore focuses on thermal zones/trips/governors/cooling devices and sensor-to-actuator policy flow.
- Published [Lesson 122 — Linux Thermal Framework Internals](lessons/00-foundations/lesson-122-linux-thermal-framework-zones-trips-governors-cooling-devices.md).
- Added Questions **1337–1346**: 4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off, with answer checkpoints.
- Kernel.org at 18:14 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest visible linux-next next-20261209. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus log refreshed: newly visible post-17:17 merges include b83b037 (ternary-nospec), a881f0a (EROFS fixes), cdbff99 (tracing probes fixes), e844957 (NFSd) and a05103f (Xen XSA544). These are merged mainline; no new thermal-specific pull was positively established. linux-next remains next-20261209, not a release.
- Relevant released thermal correction: CVE-2026-143455 NULL dereference in power_allocator for a supported no-passive/no-active-trip configuration; fixed in mainline 7.4-rc1 and stable releases as listed in UPSTREAM-TREND-WATCH.md. This is source-backed and directly informs Lesson 122.
- Lesson source links pin v7.4-rc6 thermal core, governors, CPUFreq cooling, headers and docs. C hysteresis and source labs are instructional only and **not executed**. No kernel build, KUnit, kselftest, sanitizers, thermal test, physical measurement or audio validation is claimed.
- Full local git log/blame, exhaustive linux-next thermal diff, thermal subsystem pull-request/lore review and target board thermal-model/schematic validation remain outstanding. No proprietary behavior inferred.
- Six learning paths and driver lifecycle/capstone remain active. No previous lesson overwritten. Next candidate: Lesson 123 — CPUFreq cooling and thermal pressure, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-10 19:14 IST

- Re-inspected `main`: Lesson 122 was latest; interview bank ended at Question 1346; Lesson 123 path was absent. Read Lesson 122, last upstream checkpoint, progress, curriculum, interview bank, driver track and both README files before choosing the next sequential topic.
- Published [Lesson 123 — CPUFreq Cooling, Thermal Pressure and Scheduler Capacity](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md). It follows thermal zones/governors (Lesson 122) and focuses on CPUFreq policy constraints, shared policies, scheduler capacity, thermal pressure, frequency invariance, CPU hotplug and CPU/DSP/NoC deadline analysis.
- Added Questions **1347–1356**: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off, with answer checkpoints.
- Kernel.org checked 2026-12-10 19:14 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67/6.12.121/6.6.164/6.1.194**; latest visible linux-next **next-20261209**. Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html. No next-20261210 snapshot was visible.
- Rechecked Linus mainline top commit: [07aa4b02](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), merged workqueue fix for an unbound-workqueue pending pwq stall after freeze/thaw. Classification: merged mainline in 7.4-rc6 history; not evidence of a new thermal feature. The fix prevents a queued work item from waiting for an unrelated inactive item that may never complete. Driver impact: freeze/thaw and workqueue-dependent policy/telemetry paths should be stress-tested; backport only with its dependency/context and target stable status checked. [Exact commit](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f).
- The previously recorded b83b037 ternary-nospec, a881f0a EROFS, cdbff99 tracing, e844957 NFSd and a05103f Xen merges remain mainline context; they are not re-labelled as new in this interval. No new thermal-specific mainline merge or proposed thermal series was positively established. linux-next remains next-20261209, not released functionality.
- Trend observations: (1) workqueue freeze/thaw correctness matters to deferred policy/telemetry work (one concrete fix, not a claimed trend); (2) scheduler capacity, policy frequency and physical fabric throughput are separate observability dimensions (engineering interpretation); (3) no new repeated-evidence trend asserted.
- Lesson sources pin CPUFreq, thermal cooling, scheduler and arm64 source to v7.4-rc6. C capacity model and source commands are instructional only and **not executed**. No kernel build, KUnit, kselftest, hotplug stress, trace capture, benchmark, firmware/DSP/audio test or physical SoC validation is claimed.
- Full local git blame/archaeology, complete scheduler/CPUFreq subsystem PR and lore review, exhaustive linux-next thermal/scheduler diff and target-board topology/firmware validation remain outstanding. No proprietary behavior inferred.
- Six learning paths and the dedicated driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: Lesson 124 — CPUFreq driver internals and transition mechanisms (governors, fast-switch, deferred transitions, policy constraints and driver lifecycle), subject to fresh inspection.



## Authoritative checkpoint — 2026-12-10 20:10 IST

- Re-inspected `main`: Lesson 123 latest; interview bank ended at Question 1356; Lesson 124 path absent. Read the last dated upstream checkpoint, Lesson 123, interview-bank tail, curriculum, driver track, progress and READMEs before selecting the next sequential topic.
- Published [Lesson 124 — CPUFreq Driver Internals: Policy Lifecycle, Transitions and Recovery](lessons/00-foundations/lesson-124-cpufreq-driver-internals-transitions-policy-lifecycle.md). It covers governor/core/driver responsibilities, per-policy initialization and teardown, target_index/fast_switch/adjust_perf/setpolicy, OPP/clock/regulator and firmware sequencing, callback context, hotplug, async completion and resume recovery.
- Added Questions **1357–1366**: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off, with answer checkpoints.
- Kernel.org checked 2026-12-10 20:10 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67/6.12.121/6.6.164/6.1.194**; 5.15.227 and 5.10.276 are marked EOL; latest visible linux-next **next-20261209**. No next-20261210 tag visible. [Kernel archives](https://www.kernel.org/) · [release policy](https://www.kernel.org/releases.html) · [linux-next tags](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).
- Refreshed Linus mainline commit search. Latest relevant merge remains [07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), the unbound-workqueue freeze/thaw stall fix, already recorded at 19:14. Other recent merges visible in the same history include [469d8be](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36) (cgroup/freezer/task iteration fixes), [1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396) (sched_ext fork/class-change race fixes), [c19bf10](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789) (crypto dcache flush/link fixes), [6718b91](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb) (arm64 compat vDSO build fix), plus previously recorded NFSd and Xen security merges. These commits are in the current v7.4-rc6 mainline history, but the search timestamps place them before the 19:14 checkpoint; they are not represented as new interval activity. No new CPUFreq-specific mainline merge or next snapshot was positively established.
- **Released/stable review evidence:** [CPUFreq force-target-on-resume commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7](https://github.com/torvalds/linux/commit/342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7) fixes stale policy->cur suppressing a required .target() callback after suspend/resume for the relevant drivers without .get(). Commit diff and rationale inspected directly. The 6.18.67-rc1 stable review thread was found, but exact presence in each currently published stable tarball was not independently checked; therefore no blanket backport claim is made. [Stable review context](https://kernelthread.org/t/20261204100627.522266145%40linuxfoundation.org).
- Trend observations: (1) CPUFreq must distinguish cached software state from physical state across power transitions; concrete resume fix, not a broad trend claim. (2) fast-switch suitability is a context/serialization/hardware contract, not merely a latency optimization. (3) shared-rail firmware arbitration can make policy target and observed frequency diverge; engineering interpretation, no new feature claim. No new repeated-evidence trend asserted.
- Lesson sources pin CPUFreq driver docs, core, header, OPP and SCMI to v7.4-rc6. C state-machine and source-inspection labs are instructional and **not executed**. No kernel build, module load, KUnit, kselftest, suspend/resume, hotplug stress, firmware request, trace capture or DSP/audio HIL validation is claimed.
- Source archaeology performed: fetched exact upstream commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7 and inspected its unified diff, rationale, Fixes tag, report/review references and tested-by/reviewed-by metadata. Full local git blame, exhaustive CPUFreq linux-next diff, complete subsystem PR/lore review and target-board clock/voltage/firmware contract validation remain outstanding. No proprietary hardware behavior inferred.
- Six learning paths and the dedicated driver lifecycle/capstone remain active; no prior lesson overwritten. Next candidate: **Lesson 125 — CPUFreq governors and scheduler-driven performance control**, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-10 21:17 IST

- Lesson 125 is latest; next sequential lesson is 126. [Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md).
- Interview bank now extends through **Question 1376**; Lesson 125 added Questions 1367–1376.
- Lesson 125 distinguishes PELT, schedutil, policy limits, driver transition, actual hardware frequency and end-to-end throughput. It includes an illustrative C11 decay model and read-only sysfs/tracefs inspection commands.
- Validation: labs are documented with expected output but **not executed**. No build, KUnit, kselftest, trace, hotplug, firmware, audio or hardware validation is claimed.
- Upstream status at 21:17 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; EOL 5.15.227/5.10.276; latest listed linux-next next-20261209. No material new mainline delta after the 20:10 checkpoint was positively established. See UPSTREAM-TREND-WATCH.md.
- Six learning paths and driver lifecycle/capstone remain active. Historical summaries above may be stale; use the latest dated authoritative checkpoint.



## Authoritative checkpoint — 2026-12-10 22:18 IST

- Re-inspected `main` before authoring: Lesson 125 is latest; Lesson 126 path was absent. Interview bank ended at Question 1376. The latest dated progress checkpoint confirms Lesson 125 and supersedes older top-level snapshots.
- Published [Lesson 126 — CPU Scheduling Internals: Runqueues, Wakeups, Migration and Load Balancing](lessons/00-foundations/lesson-126-cpu-scheduling-runqueues-wakeups-migration-load-balancing.md).
- Added Questions **1377–1386** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off), each with answer checkpoints and lesson cross-link.
- Kernel.org checked 2026-12-10 22:18 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67, 6.12.121, 6.6.164, 6.1.194**; 5.15.227 and 5.10.276 marked EOL; latest listed linux-next **next-20261209**. No next-20261210 snapshot is listed. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus mainline history checked: [07aa4b0](https://github.com/torvalds/linux/commit/07aa4b0) workqueue fixes, [469d8be](https://github.com/torvalds/linux/commit/469d8be) cgroup/freezer fixes and [1746acc](https://github.com/torvalds/linux/commit/1746acc) sched_ext fixes appear in the Dec 10 mainline commit history. For scheduler-specific context, [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a) is the Dec 6 merged scheduler urgent fix for set_cpus_allowed_ptr()/CPU-hotplug migration race; it predates the previous checkpoint and is not a new interval change.
- The Dec 10 cgroup merge contains freezer/task-iteration correctness work; sched_ext merge addresses a fork/class-change enable/disable race. Both are **merged mainline** and are relevant adjacent scheduler lifecycle context, not a sched-core redesign. See the mainline history and exact merge commits in UPSTREAM-TREND-WATCH.md.
- Lesson 126 links are pinned to v7.4-rc6 scheduler core/fair/topology/header, EEVDF and scheduler documentation. The userspace pthread-affinity lab has commands and expected output shape but **was not executed**. No kernel build, KUnit, kselftest, perf trace, syzkaller, hotplug stress, sanitizers, firmware/audio or hardware validation is claimed.
- Six learning paths and driver lifecycle/capstone remain active. Previous lessons preserved. Next candidate: Lesson 127, chosen only after fresh repository inspection.


 
## Authoritative checkpoint — 2026-12-10 23:18 IST (Lesson 127)

- Re-inspected GitHub main before authoring: Lesson 126 exists and is latest; Lesson 127 path was absent. Interview bank ended at Question 1386. Six learning paths and driver lifecycle/capstone remain active.
- Published [Lesson 127 — Scheduler Domains, NUMA and Energy-Aware Scheduling](lessons/00-foundations/lesson-127-scheduler-domains-numa-energy-aware-scheduling.md). Covers sched_domain/group/root_domain, NUMA versus EM performance domains, topology rebuild/lifetime, EM registration, EAS eligibility and fair wakeup placement, schedutil feedback, shared-resource caveats and CPU/DSP/audio/NoC integration.
- Added Questions 1387–1396: 4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off.
- Kernel.org/CDN at 23:18 IST: mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 EOL; latest listed linux-next next-20261209. No next-20261210 snapshot visible. Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- Linus mainline history lists Dec 10 merges 07aa4b02 (workqueue), 469d8be (cgroup/freezer), 1746acc (sched_ext), c19bf10 (crypto) and 6718b91 (arm64 compat vDSO). All were already present at the 22:18 checkpoint; no material new mainline delta after 22:18 was positively established. Scheduler affinity/hotplug fix bb8d40b remains earlier context, not a new EAS feature.
- Source baseline pinned to v7.4-rc6: scheduler EAS/capacity docs, Energy Model docs, kernel/sched/topology.c, fair.c, energy.c, kernel/power/energy_model.c and include/linux/energy_model.h. Full relevant maintainer PR/lore search and exhaustive linux-next diff remain outstanding.
- Classification: listed release/stable status above; Dec 10 commits are merged mainline but pre-checkpoint; latest listed linux-next next-20261209; no new EAS/scheduler proposed series positively verified.
- Bounded observations: short-window workqueue/cgroup/sched_ext lifecycle fixes are not evidence of scheduler redesign; EAS depends on topology, EM quality and scale-invariant utilization; CPU energy prediction is not whole-SoC energy or deadline proof. Last two are documented architecture/engineering interpretation, not new features.
- Labs are instructional and not executed. No kernel build, KUnit, kselftest, trace, power measurement, hotplug/cpuset stress, NUMA experiment, firmware/DSP or physical SoC validation is claimed. No local git clone/log/blame was available; full local blame, exhaustive lore review and board EM calibration remain outstanding. No proprietary behavior inferred.
- Previous lessons preserved. Next candidate: Lesson 128 on NUMA balancing, memory locality and task/page migration, subject to fresh inspection.


## Authoritative checkpoint — 2026-12-11 00:11 IST (Lesson 128)

- Re-inspected GitHub main before authoring: Lesson 127 exists and is latest; Lesson 128 path was absent. The dated progress ledger and interview-bank tail, not stale top-of-file snapshots, establish sequence. Interview bank ended at Question 1396.
- Published [Lesson 128 — NUMA Balancing, Memory Locality and Task/Page Migration](lessons/00-foundations/lesson-128-numa-balancing-memory-locality-task-page-migration.md). Covers hinting faults, task versus folio migration, memory policy, DMA pins, hugetlb/DAX, secondary MMUs, TLB/lifetime correctness, NUMA observability and PCIe/VFIO/RDMA/io_uring/audio/DSP integration.
- Added Questions 1397–1406: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off. Each has an answer checkpoint and lesson cross-link.
- Kernel.org checked 2026-12-11 00:11 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; 5.15.227 and 5.10.276 marked EOL; latest listed linux-next next-20261209. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- New merged mainline since the 23:18 checkpoint: [ecdd76e78d56d51bf195362dadf8860d861b0a35](https://github.com/torvalds/linux/commit/ecdd76e78d56d51bf195362dadf8860d861b0a35), mm-core-7.4-rc7 fix for batched TLB flush generation counter overflow; and [15e8f9651c2027eaee7a0db01a8a219876f47287](https://github.com/torvalds/linux/commit/15e8f9651c2027eaee7a0db01a8a219876f47287), s390 fixes including malformed SCLP GDS parsing and identity-map holes in set_memory. Exact diffs and implications are recorded in UPSTREAM-TREND-WATCH.md.
- Proposed/review, not merged: Qiliang Yuan's [sched/numa 8-patch series](https://lore.kernel.org/linux-mm/20261206-feat-numab-series-v1-0-2af21ad24718@linux.dev/) proposes sampling access to pinned, hugetlb and DAX memory that ordinary NUMA balancing cannot migrate, then feeding locality information into task placement. Do not describe it as available kernel functionality. Author-reported VM results are not reproduced by this course.
- No new linux-next snapshot after next-20261209 is listed. The linux-next tree exposes next-20261209 as latest; no new 2026-12-10 snapshot confirmed.
- Lesson source baseline pinned to v7.4-rc6: NUMA policy docs, scheduler fair.c, mm/memory.c, mempolicy.c, migrate.c, rmap.c and page migration docs. Labs are instructional and not executed. No kernel build, KUnit, kselftest, NUMA migration stress, KVM/VFIO/RDMA, firmware, audio or physical SoC validation claimed.
- Six learning paths and driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: Lesson 129, selected only after fresh repository and upstream inspection.


## Authoritative checkpoint — 2026-12-11 01:16 IST (Lesson 129)

- Re-inspected GitHub `main` before authoring: Lesson 128 was latest; Lesson 129 path was absent. Dated progress ledger and interview-bank tail establish sequence. Interview bank ended at Question 1406.
- Published [Lesson 129 — Memory Tiering, DAMON and Proactive Reclamation](lessons/00-foundations/lesson-129-memory-tiering-damon-proactive-reclaim.md). Covers DAMON monitoring versus DAMOS policy, access patterns, quotas, watermarks, filters, scheme statistics, DAMON_RECLAIM, MGLRU interaction, tier promotion/demotion, DMA pins, hotplug, secondary MMUs, NVMe and audio/DSP integration.
- Added Questions 1407–1416: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off. Each has an answer checkpoint and lesson cross-link.
- Kernel.org checked 2026-12-11 01:16 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; 5.15.227 and 5.10.276 EOL; latest listed linux-next next-20261209. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Compared with 00:11 checkpoint: no later Linus mainline merge positively established from the inspected commit history. The Dec 10 workqueue, cgroup/freezer, sched_ext and crypto/arm64 merges remain already-merged context, not new changes for this interval.
- New **proposed/review only** MM discussion items from linux-mm topic index: [DAMON 32-bit region-merge overflow fix](https://lore.kernel.org/linux-mm/20261210/), [MGLRU reclaim scan-accounting fixes](https://lore.kernel.org/linux-mm/20261210/), [NUMA balancing v6 series on VMA scan filters and promotion](https://lore.kernel.org/linux-mm/20261210/). The archive index exposes these subjects and thread counts; exact patch status/individual commit IDs were not independently confirmed, so do not describe them as merged or released.
- Memory-tier design discussion: [December 9 memory hotness/promotion notes](https://lore-kernel.gnuweeb.org/linux-mm/20261209205032.95343-1-ravis.opensrc%40gmail.com/T/) records discussion of avoiding reclaim-interface overloading and considering a generalized migration interface for promotion/demotion/ordinary migration. This is discussion/meeting notes, not an accepted API.
- Kernel.org release classifications remain: 7.4-rc6 mainline pre-release; 7.3.8 stable; 6.18.67/6.12.121/6.6.164/6.1.194 longterm; linux-next next-20261209. No newer next snapshot visible.
- Evidence-backed bounded observations: (1) MM patch discussions continue to focus on reclaim accounting and scan correctness (multiple same-day threads); (2) NUMA tier promotion eligibility remains under active refinement (v6 series); (3) maintainers are discussing whether promotion/demotion should use a generalized migration interface rather than overload reclaim. These are review/discussion signals, not proof of merged behavior or a long-term trend.
- Source baseline pinned to v7.4-rc6: Documentation/mm/damon, admin-guide/mm/damon, mm/damon/core.c, sysfs.c, reclaim.c, mm/memory-tiers.c, mm/vmscan.c and mm/migrate.c. Full local git log/blame, complete PR series diffs and maintainer review remain outstanding.
- Labs (read-only topology/counter inspection and bounded userspace page-touch program) are instructional and not executed. No kernel build, KUnit, kselftest, DAMON scheme activation, memory-tier migration, CXL/NVMe, DMA, DSP/audio or physical SoC validation claimed.
- Six learning paths and driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: Lesson 130, selected only after fresh repository and upstream inspection.


## Authoritative checkpoint — 2026-12-16 05:16 IST (Lesson 130)

- Re-inspected GitHub `main`: Lesson 129 exists and is latest; Lesson 130 path was absent. Interview bank ended at Question 1416. Curriculum and driver lifecycle/capstone were reviewed before choosing the next topic.
- Published [Lesson 130 — Memory Cgroups, PSI, Reclaim and OOM Management](lessons/00-foundations/lesson-130-memory-cgroups-psi-reclaim-oom-management.md). Covers cgroup v2 memory controls (min/low/high/max/swap), hierarchical protection, memcg charging, direct/background reclaim, PSI, cgroup OOM, accounting caveats, asynchronous teardown and PCIe/DMA/DSP/audio integration.
- Added runnable bounded userspace lab source [memcg_touch.c](labs/memcg_touch.c). Source and commands are instructional; they were not executed.
- Added Questions 1417–1426: 4 fundamentals, 3 source/API, 2 debugging and 1 architecture trade-off, each with answer checkpoints and Lesson 130 cross-link.
- Kernel.org checked 2026-12-16 05:16 IST: mainline 7.4-rc7 (Dec 13); stable 7.3.9 (Dec 14); LTS 6.18.68, 6.12.122, 6.6.165 and 6.1.195 (Dec 14); 5.15.227 and 5.10.276 marked EOL; latest linux-next next-20261215 (Dec 15). Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus mainline history since prior 2026-12-11 checkpoint includes [741be8d29b7ed4f9410ff8e70589e93b816f150a](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/741be8d29b7ed4f9410ff8e70589e93b816f150a), Dec 14 virtio/vhost pull. Maintainer pull message cites a vDPA regression in -rc and older vhost/virtio bugs. Changes include vhost-vdpa mapping validation/zero-size unmap rejection, mlx5 vdpa workqueue/lock ordering and VQ cleanup, virtio balloon reported-page submission, and delayed virtqueue callback enable API. Classification: **merged mainline**, not stable release proof. Driver impact: DMA mapping validation, queue sizing/cleanup and callback notification behavior; validate IOTLB boundaries, queue teardown and lost/spurious wakeups. Backport individual fixes only after dependency and target-tree review.
- **Merged into the MM subsystem integration tree, not yet confirmed in Linus mainline:** [mm-stable 2026-12-13 review status](https://kernel.googlesource.com/pub/scm/linux/kernel/git/akpm/mm.git/%2B/refs/tags/mm-stable-2026-12-13-20-23). Its pull summary includes memory.high enforcement cleanup (remote charges/kernel threads), arithmetic overflow fixes in memory.high/memory.swap.high throttling, MGLRU accounting and memcg selftest error-path fixes, DAMOS core-filter selection, vmalloc/ioremap batching and userfaultfd fixes. Treat as **subsystem integration/pull candidate**, not released or mainline until a Linus merge is confirmed. Relevant risks: throttle bypass/over-throttle, incorrect charge attribution, reclaim accounting drift and changed mapping behavior. Validate with cgroup selftests, 32/64-bit arithmetic tests, PSI/latency and reclaim stress.
- **Proposed/review:** [Dec 14 linux-mm archive](https://lore-kernel.gnuweeb.org/linux-mm/?t=20261214160749) lists OOM teardown ordering proposals (MMF_OOM_SKIP/page-table release), assorted OOM fixes, MGLRU scan-accounting fixes, VMA locking API cleanup, userfaultfd lost-wakeup fixes, HugeTLB accounting selftests, mempolicy bitmap/memory-tier state fixes and virtio reported-page zeroing series. These archive subjects are not individually verified as accepted; do not claim availability. Review concerns include RCU visibility of OOM victims, scan budget correctness, wakeup ordering and page-pin lifetime.
- **Merged mainline, Dec 13:** [Linux 7.4-rc7](https://github.com/torvalds/linux/commit/0c2bc7e77f8a46125d6da37a048612fe7dd4be24) establishes the current source baseline; RC status is not a stable release.
- **linux-next:** next-20261215 is listed by kernel.org. linux-next is an integration snapshot, not released functionality. Exact next-only memcg patch inclusion was not independently diffed in this run.
- Evidence-backed observations (bounded): (1) Multiple MM integration and review items converge on memcg throttle arithmetic/accounting and MGLRU scan correctness; this is repeated evidence of active correctness work, not proof of redesign. (2) OOM teardown discussions emphasize ordering victim visibility against address-space teardown/RCU; review only. (3) virtio/vDPA mainline fixes emphasize mapping validation, queue resource unwind and callback/lock behavior; one pull is not by itself a long-term trend.
- Source baseline pinned to v7.4-rc7: Documentation/admin-guide/cgroup-v2.rst, Documentation/accounting/psi.rst, mm/memcontrol.c, mm/vmscan.c, mm/oom_kill.c, kernel/cgroup/cgroup.c, kernel/sched/psi.c and tools/testing/selftests/cgroup.
- No local git clone/log/blame was available; exact local blame and exhaustive subsystem PR/lore archaeology remain outstanding. Public Linus history, kernel.org, linux-next listing, MM subsystem pull status and linux-mm archive were inspected.
- Validation limits: memcg_touch.c and cgroup labs were not compiled or run. No kernel build, cgroup stress, OOM injection, PSI trigger, KUnit, cgroup selftest, DMA/PCIe/virtio/DSP/audio or physical hardware test is claimed. No hardware behavior inferred.
- Six learning paths and the driver lifecycle/capstone track remain active; earlier lessons preserved. Next candidate: Lesson 131, selected after fresh repository inspection.


## Authoritative checkpoint — 2026-12-23 05:48 IST (Lesson 131)

- Re-inspected GitHub main before authoring: Lesson 130 exists and is latest; Lesson 131 path was absent. The interview bank ended at Question 1426. Reviewed the last upstream checkpoint (2026-12-16 05:16 IST), curriculum and driver engineering track before selecting a non-duplicate advanced topic.
- Published [Lesson 131 — GUP, FOLL_PIN, Long-Term Page Pins and DMA Lifetime](lessons/00-foundations/lesson-131-gup-foll-pin-longterm-dma-mm-notifiers.md). Scope: FOLL_GET versus FOLL_PIN versus FOLL_LONGTERM; pin/unpin pairing; partial pin results; dirty unpin; pin accounting; GUP-fast and PTE-mapped large folios; MMU interval notifiers; DMA API/IOMMU/IOVA; SVA/PASID/ATS; RDMA/io_uring/GPU userptr; reset, invalidation and device teardown.
- Added [pin_observe.c](labs/pin_observe.c), a bounded userspace observer that contrasts mlock/VmLck with the system-wide FOLL_PIN counters. It explicitly does not claim to invoke GUP or DMA.
- Added Questions 1427–1436: 4 fundamentals, 3 source/API implementation, 2 debugging and 1 architecture trade-off, each with an answer checkpoint and Lesson 131 cross-link. Interview bank now contains 1,436 numbered questions.
- Kernel.org checked 2026-12-23 05:48 IST: mainline v7.4 released Dec 20; stable v7.3.10 (Dec 19); LTS v6.18.70 (Dec 20), v6.12.123, v6.6.166 and v6.1.196 (Dec 19); v5.15.227 and v5.10.276 EOL; latest listed linux-next next-20261221 (Dec 21). Sources: https://www.kernel.org/ and https://cdn.kernel.org/.
- **Merged mainline, v7.5 merge window:** [MM pull merge d544377548e72e2c9e3e1f30121799f77030d16b](https://github.com/torvalds/linux/commit/d544377548e72e2c9e3e1f30121799f77030d16b), Dec 22. The maintainer pull lists batching PTE-mapped large folios in GUP-fast, release semantics in set_page_refcounted(), memcg memory.high rework, TLB/reclaim ordering fixes and additional MGLRU work. This is merged into mainline development after v7.4; it is not a v7.4 stable backport claim. Pull evidence: https://lkml.iu.edu/2612.2/11342.html.
- **Merged mainline, IOMMUFD:** [9fc5f7c9f134ac982b8c2257167e808c90afbc49](https://github.com/torvalds/linux/commit/9fc5f7c9f134ac982b8c2257167e808c90afbc49), Dec 21/22. Adds opt-in advisory IOVA reservation interfaces for host-bridge PCIe MMIO/P2P windows and fixes object lifetime/UAF and pinned-page accounting/unmap error paths. Existing userspace behavior is unchanged unless it opts in. Exact pull summary: https://code.danielnagel.at/github-mirror/linux/commit/9fc5f7c9f134ac982b8c2257167e808c90afbc49.
- **Merged mainline, RDMA:** [c912c0c963de8cfd561de2f7711a06eb3a623f6c](https://github.com/torvalds/linux/commit/c912c0c963de8cfd561de2f7711a06eb3a623f6c), Dec 22. The maintainer pull describes mlx5 adversarial mode for confidential-computing guests under strict IOMMU and generalized completion actions. This is driver hardening evidence, not a claim that all devices or confidential guests are covered. Pull: https://lkml.iu.edu/2612.2/15428.html.
- **Proposed/RFC, not merged:** [folio-range GUP interface RFC](https://lists.openwall.net/linux-kernel/2026/11/18/3543) proposes returning folio ranges rather than page arrays for some pinning paths. It builds on the merged GUP-fast batching work but remains a design proposal; do not use it as an available API.
- Source baseline pinned to v7.4: Documentation/core-api/pin_user_pages.rst, mm/gup.c, include/linux/mm.h, include/linux/mm_types.h, mm/mmu_notifier.c, include/linux/mmu_notifier.h, mm/migrate.c, RDMA umem and tools/testing/selftests/mm/gup_test.c.
- Lab validation: gcc -O2 -Wall -Wextra -Werror -std=c11 pin_observe.c -o pin_observe; run ./pin_observe 4. Executed on Linux 6.18.64 x86-64 with GCC 14.2.0 and 4 KiB pages. 4 MiB mapping touched; RLIMIT_MEMLOCK 8 MiB; mlock succeeded and VmLck rose 0→4096 KiB; munlock returned it to 0; nr_foll_pin_acquired/released remained 0 in this run. This validates only the userspace observer. No kernel GUP, DMA, IOMMU, GUP selftest, RDMA, SVA, notifier, kernel build, KUnit, KASAN/KCSAN, or physical hardware test is claimed.
- Upstream evidence: kernel.org release status, Linus mainline history, the MM maintainer pull, IOMMUFD and RDMA pull/merge records, and the GUP-fast patch review were inspected. Full local git log/blame and exhaustive patch-by-patch review remain outstanding.
- Six learning paths and the driver lifecycle/capstone track remain active; previous lessons preserved. Next candidate: Lesson 132, selected after fresh repository and upstream inspection.
