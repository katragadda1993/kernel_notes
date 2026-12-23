# Linux Kernel and Device Driver Interview Question Bank

A growing practice bank from beginner to advanced. For each question, practise a concise explanation, then a deeper answer using architecture diagrams, kernel source references, trade-offs and debugging examples.

## How to answer driver questions
Always cover execution context, ownership and lifetime, synchronization, error paths, hardware ordering, power management, and how you would validate the behavior.

## 1. Linux and kernel fundamentals

1. What is the difference between user space and kernel space?
2. Describe the boot sequence from reset to the first userspace process.
3. What happens inside the kernel when a process calls read()?
4. What is a system call, and how does it differ from a hardware interrupt?
5. Which Linux interfaces are stable ABI, and are internal kernel APIs stable?
6. Compare built-in drivers and loadable modules.
7. What are initcalls, and why does initialization ordering matter?
8. What are Kconfig and Kbuild responsible for?

## 2. Kernel C, memory and lifetime

9. Explain GFP_KERNEL versus GFP_ATOMIC. Which contexts can sleep?
10. Compare kmalloc(), vmalloc() and page allocation.
11. Why is volatile not a synchronization primitive?
12. Explain virtual, physical and DMA addresses. Why may they differ?
13. What are ERR_PTR(), IS_ERR() and PTR_ERR()?
14. What is devm resource management? When is explicit cleanup still needed?
15. Explain kref and refcount_t. How do they protect object lifetime?
16. Give examples of use-after-free, double-free and memory leak in drivers.
17. Why must user pointers be accessed with copy_to_user()/copy_from_user()?
18. What do __user and __iomem annotations help detect?

## 3. Processes, scheduling and synchronization

19. What is task_struct?
20. Compare process context, softirq context and hard IRQ context.
21. Why can a mutex not be acquired in hard IRQ context?
22. Compare mutexes, spinlocks, rwlocks and semaphores.
23. Compare spin_lock_irqsave() and spin_lock_bh().
24. Give an example of a race between an interrupt handler and a worker thread.
25. How do lock ordering and lockdep help prevent deadlocks?
26. Explain wait queues versus completions.
27. Why use workqueues to defer interrupt processing?
28. What is RCU, and where is it useful?
29. What is a memory barrier? Why might descriptor writes need ordering before a device doorbell?
30. What are atomic operations, and what problems do they not solve?
31. What changes in driver assumptions can PREEMPT_RT introduce?

## 4. Device model and driver frameworks

32. Explain the Linux device model: bus, device, driver and class.
33. Walk through a platform driver's probe() sequence.
34. What causes -EPROBE_DEFER, and how should it be handled?
35. Compare platform, PCI and USB drivers.
36. How does a driver match a Device Tree node?
37. What is a Device Tree binding, and why is schema validation important?
38. Compare sysfs, procfs and debugfs.
39. When should an interface use ioctl, sysfs or an existing subsystem API?
40. Explain cdev, major/minor numbers and file_operations.
41. What must a remove() path do before freeing resources?
42. How do you handle hot-unplug when userspace still has an open file descriptor?
43. What is regmap, and when is it useful?
44. What is deferred probing, and what dependency cycles can it expose?

## 5. MMIO, registers and interrupts

45. What is MMIO, and why should a driver map resources using kernel I/O mapping helpers?
46. Why use readl()/writel() instead of ordinary pointer dereferences?
47. Compare readl() and readl_relaxed().
48. Explain posted writes and when readback may be needed.
49. What is a read-modify-write race on a hardware register?
50. How do write-one-to-clear status bits affect register handling?
51. Compare polling, hard IRQ and threaded IRQ designs.
52. What work belongs in a top-half interrupt handler?
53. Why must an interrupt source be acknowledged or masked correctly?
54. What are shared IRQ requirements?
55. Compare MSI/MSI-X with legacy INTx.
56. How do you safely free an IRQ while a device is being removed?
57. How would you debug an interrupt storm or missing interrupt?

## 6. DMA and DMAengine

58. Why is dma_addr_t not necessarily a physical address?
59. Compare coherent DMA allocations and streaming DMA mappings.
60. Explain dma_map_single(), dma_unmap_single() and DMA direction.
61. What do DMA_TO_DEVICE, DMA_FROM_DEVICE and DMA_BIDIRECTIONAL mean?
62. Why must dma_mapping_error() be checked?
63. What are DMA masks, and why configure them?
64. Explain cache coherency on non-coherent systems.
65. When are dma_sync_single_for_cpu() and dma_sync_single_for_device() required?
66. Explain scatter-gather DMA and the mapped-entry count.
67. What is a descriptor ring, and how does ownership move between CPU and device?
68. Why may a memory barrier be required before a DMA doorbell write?
69. Compare DMAengine provider and client drivers.
70. What are slave DMA and cyclic DMA? Give an audio example.
71. How do you terminate DMA safely during timeout or driver removal?
72. How would you debug DMA corruption that occurs only under load?
73. What role does an IOMMU play in DMA translation and isolation?

## 7. PCIe, USB and peripheral buses

74. Describe PCIe enumeration and driver binding.
75. What are BARs, and how does a driver request and map one?
76. Compare PCIe config space and device MMIO registers.
77. How are MSI/MSI-X vectors allocated and released?
78. What is PCIe AER, and how should a driver recover?
79. Compare FLR and a bus-level reset.
80. What is a USB URB? Explain submission and completion.
81. Compare USB control, bulk, interrupt and isochronous transfers.
82. Explain I2C adapter/client architecture and repeated-start transfers.
83. Compare SPI controller and SPI device drivers.
84. What distinguishes I3C from I2C at the bus-management level?
85. How should a bus driver handle timeout, NACK and controller recovery?

## 8. Clocks, resets and power management

86. Compare runtime PM and system suspend/resume.
87. What is a runtime PM usage counter, and how can it become unbalanced?
88. Why must clocks, regulators and resets be sequenced?
89. What can happen if a driver accesses MMIO while its power domain is off?
90. Explain autosuspend and bugs involving in-flight I/O.
91. How should IRQ wakeup be configured for system suspend?
92. How would you debug a device that works after cold boot but fails after resume?

## 9. ALSA, ASoC and audio drivers

93. Explain the ALSA PCM lifecycle from open to close.
94. What are PCM periods, buffer size and period size?
95. Explain hw_params(), prepare(), trigger() and pointer().
96. What causes an XRUN? Compare underrun and overrun.
97. Explain ASoC machine, CPU DAI, codec and platform components.
98. What is DAPM, and how does it manage audio power paths?
99. How does cyclic DMA support continuous audio?
100. How would you debug audio glitches that occur only at 96 kHz?
101. Explain SoundWire enumeration, banks, ports and stream lifecycle.
102. Compare SoundWire command/response handling with HD Audio CORB/RIRB.
103. Explain HD Audio BDL descriptors and stream position tracking.
104. How do BCLK, frame sync, slot width and sample rate interact in I2S/TDM?
105. How would you trace a PCM period from userspace through DMA to the codec?

## 10. Debugging, testing and upstream contribution

106. When would you use ftrace, tracepoints, dynamic debug and perf?
107. Compare KASAN, KCSAN, UBSAN, KFENCE and kmemleak.
108. What does Sparse detect? What does Smatch add?
109. Compare KUnit and kselftest.
110. How would you build a minimal reproducer for an intermittent driver hang?
111. Explain git bisect and reliable good/bad test criteria.
112. What is fault injection, and how can it expose error-path bugs?
113. What belongs in a high-quality kernel bug report?
114. What does checkpatch.pl check, and why is passing it not proof of correctness?
115. Explain MAINTAINERS, Fixes tags and Signed-off-by.
116. Describe the process of preparing and submitting an upstream kernel patch.

## 11. Scenario-based driver debugging

117. DMA completes, but the CPU reads stale data. What do you inspect?
   - DMA direction, mapping lifetime, sync calls, cache coherency, ownership transitions and barriers.
118. A driver works on x86 but fails on ARM64. Which assumptions do you challenge?
   - Address identity, coherency, alignment, endianness, ordering, DMA masks and MMIO semantics.
119. An interrupt arrives after remove() starts. How do you make teardown safe?
   - Stop hardware generation, mask source, synchronize IRQ, cancel work, terminate DMA and release resources in safe order.
120. Audio works at 48 kHz but glitches at 96 kHz. What do you measure?
   - Clocking, bandwidth, FIFO thresholds, period deadlines, DMA cadence, interrupt latency and bus contention.
121. Probe succeeds only on the second boot. What do you investigate?
   - Dependency readiness, reset/clock/regulator order, firmware state, deferred probe and stale hardware state.
122. A PCIe device disappears under load. How do you debug it?
   - AER logs, link state, PM, reset behavior, DMA/IOMMU faults, interrupt handling and recovery.
123. A warning appears only with lock debugging enabled. What does that suggest?
   - Locking contract violation, lock ordering or context misuse; inspect lockdep stacks and reproduce.
124. Memory leaks only when probe fails halfway through. How do you find the leak?
   - Enumerate acquisitions, inspect every failure edge, devres boundaries, references and fault injection.
125. The system hangs during suspend while a device is active. What ordering do you inspect?
   - Quiesce I/O, stop DMA, drain work, mask/synchronize IRQ, PM state, clocks, resets and wakeup.
126. A register read returns all ones. What possible causes do you test?
   - Device absent/unpowered/reset, wrong resource, bus error, access width, mapping or link failure.

## Interview answer framework

For each driver design question, answer these:
- Which context executes this code, and can it sleep?
- Who owns each object/resource, and when is it released?
- Which lock protects shared state?
- What happens on timeout, partial failure and device removal?
- What ordering does the hardware require?
- How do DMA mapping and cache synchronization work on this architecture?
- What happens during runtime suspend, system suspend and reset?
- How would you reproduce, instrument and validate the issue?

## Expansion rule for future lessons

Every new lesson should add at least 10 related interview questions: 4 fundamentals, 3 implementation/source questions, 2 debugging scenarios and 1 design/trade-off question. Include concise answer guidance and link the questions to the relevant lesson.

## 12. Lesson 01 — User/kernel boundary, system calls and entry paths (Questions 127–136)

**127. [Beginner | Fundamentals] What enforces the user/kernel privilege boundary?**  
Answer checkpoint: CPU privilege state, MMU/page-table permissions and controlled exception-entry mechanisms enforce it. A C convention alone is not a security boundary.

**128. [Beginner | Fundamentals] How does a system call differ from a hardware interrupt?**  
Answer checkpoint: A syscall is a deliberate synchronous request from the running program. A hardware IRQ is asynchronous and is raised by a timer or device. They have different entry causes and handling paths.

**129. [Intermediate | Fundamentals] What are the native x86-64 Linux syscall argument registers?**  
Answer checkpoint: RAX holds the number; RDI, RSI, RDX, R10, R8 and R9 hold arguments 0–5. RCX and R11 are used by SYSCALL for return RIP and flags.

**130. [Intermediate | Fundamentals] What are the native arm64 Linux syscall registers?**  
Answer checkpoint: X8 holds the syscall number; X0–X5 hold arguments; X0 carries the return value. SVC #0 causes the EL0→EL1 synchronous exception.

**131. [Intermediate | Source/API] Why does x86-64 entry assembly switch stacks even though SYSCALL has already entered kernel privilege?**  
Answer checkpoint: SYSCALL does not change RSP. Linux must save the user stack pointer and select a trusted per-task kernel stack before using the stack for kernel frames and C calls.

**132. [Advanced | Source/API] In v7.4-rc4, why is it inaccurate to say x86-64 dispatch always indexes sys_call_table[]?**  
Answer checkpoint: arch/x86/entry/syscall_64.c documents that the array is retained for tracing metadata; x64_sys_call() dispatches through a switch generated from syscall definitions.

**133. [Intermediate | Source/API] How does arm64 distinguish SVC from a page fault in the EL0 synchronous handler?**  
Answer checkpoint: el0t_64_sync_handler() reads ESR_EL1, decodes the exception class and routes SVC64 to el0_svc(), while abort classes use data/instruction-abort handlers.

**134. [Intermediate | Debugging] clock_gettime() is absent from strace. Does that prove the program did not read the clock?**  
Answer checkpoint: No. The vDSO can serve clock_gettime in userspace. Compare with an explicit syscall(SYS_clock_gettime, ...), and inspect the process ABI and tracing configuration.

**135. [Advanced | Debugging] A syscall returns ENOSYS on one target but works on another. What do you inspect first?**  
Answer checkpoint: Running architecture and ABI, syscall number/table for that kernel revision, compatibility mode, kernel configuration and seccomp filters. ENOSYS alone does not prove the feature is absent.

**136. [Advanced | Architecture/trade-off] Why does x86-64 use SYSRET only when the saved state satisfies strict conditions and otherwise fall back to IRET?**  
Answer checkpoint: SYSRET is a fast path with narrower assumptions about return RIP, flags and selectors. IRET handles more general saved state and is required for exceptional/compatibility cases; correctness wins over the fast path.


## 13. Lesson 02 — Linux boot and early initialization (Questions 137–146)

**137. [Beginner | Fundamentals] Why is a modern x86 bzImage more than a compressed vmlinux?**  
Answer checkpoint: It includes the x86 boot/setup protocol and decompressor code as well as the compressed kernel payload. The bootloader needs a defined handoff interface and boot parameters.

**138. [Intermediate | Fundamentals] What does the arm64 bootloader pass in x0 for the documented FDT boot path?**  
Answer checkpoint: The physical address of the DTB. x1–x3 are reserved and must be zero. The documented protocol also specifies CPU, MMU, interrupt and memory conditions.

**139. [Intermediate | Fundamentals] What is the practical difference between initrd and initramfs?**  
Answer checkpoint: The historical initrd is a block-device-style initial ramdisk image. Initramfs is a cpio archive unpacked into the initial rootfs; its /init program runs as early userspace.

**140. [Intermediate | Fundamentals] Compare rdinit=, init= and root=.**  
Answer checkpoint: rdinit= selects early userspace from initramfs; init= selects the final init executable after the normal root path is prepared; root= identifies the real root source for the kernel mount path.

**141. [Intermediate | Source/API] In v7.4-rc4, what are the major responsibilities of start_kernel() before rest_init()?**  
Answer checkpoint: Establish boot CPU state, call setup_arch(), parse the command line, initialize early memory/traps, scheduler, IRQ/timekeeping, console and core subsystems, then transition through rest_init().

**142. [Advanced | Source/API] How are initcall functions collected and ordered?**  
Answer checkpoint: Macros in include/linux/init.h place function pointers into named sections. The linker script keeps and orders those sections. init/main.c walks the resulting ranges. rootfs is a distinct subsection between fs and device ranges in this source revision.

**143. [Advanced | Source/API] Why does kernel_init_freeable() call wait_for_initramfs() before trying early userspace?**  
Answer checkpoint: populate_rootfs() may unpack the archive asynchronously. The wait ensures /init and its files are ready before the kernel checks and executes the early init path.

**144. [Intermediate | Debugging] The kernel prints “No working init found.” What do you inspect?**  
Answer checkpoint: Confirm the selected init path, executable bit, shebang interpreter, ELF ABI and dynamic loader, shared libraries, root mount, initramfs contents and rdinit=/init/init= overrides.

**145. [Advanced | Debugging] A SoC boots inconsistently after the bootloader jumps to arm64 Linux. What handoff-specific bug would you investigate?**  
Answer checkpoint: Verify all DMA-capable bus masters are quiesced, reserved-memory ranges are correct, the DTB is valid and correctly placed, cache/coherency state meets the boot protocol, and CPU/MMU/interrupt state is compliant.

**146. [Advanced | Architecture/trade-off] A storage or audio driver is required before the real root filesystem can mount. Should it be built-in or modular?**  
Answer checkpoint: Either compile the driver and its dependencies into the kernel, or include the module, firmware and dependency tooling in initramfs. Evaluate boot reliability, dependency ordering, update flexibility, image size and attack surface; a module only on the unavailable real root cannot load early enough.


## 14. Lesson 03 — C, ELF, linker and Kbuild (Questions 147–156)

**147. [Beginner | Fundamentals] Why does a driver use fixed-width kernel types such as u32 rather than assuming that unsigned long is 32 bits?**  
Answer checkpoint: unsigned long follows the target ABI and may be 32 or 64 bits. Hardware fields and wire formats have specified widths; fixed-width types make the intended width explicit. Endianness remains a separate concern.

**148. [Beginner | Fundamentals] What is the difference between a CPU physical address and a dma_addr_t?**  
Answer checkpoint: the DMA address is the device-visible address returned/managed by the DMA API and may be an IOVA translated by an IOMMU. Never derive it by casting a CPU pointer or phys_addr_t.

**149. [Intermediate | Fundamentals] Why can sizeof(struct) differ from the sum of its member sizes?**  
Answer checkpoint: the compiler inserts padding to satisfy member and overall alignment. Use sizeof() and offsetof() for the target ABI and enforce hardware layout with documented alignment/size checks.

**150. [Intermediate | Fundamentals] Why are C bitfields not a portable way to describe MMIO register bits?**  
Answer checkpoint: bitfield allocation order, packing and layout are implementation-defined. Use masks, shifts and kernel FIELD_PREP/FIELD_GET helpers, then use the proper MMIO accessors.

**151. [Intermediate | Source/API] What do __user and __iomem annotations tell the kernel developer and Sparse?**  
Answer checkpoint: they mark distinct address spaces and help catch invalid pointer use. They do not perform access or conversion; use copy_{to,from}_user() and readl()/writel() or the relevant APIs.

**152. [Intermediate | Source/API] Explain obj-y, obj-m and obj-$(CONFIG_FOO) in a Kbuild Makefile.**  
Answer checkpoint: obj-y contributes built-in objects, obj-m builds a module, and the configuration form maps y/m/n to built-in/module/omitted behavior. Composite objects use the corresponding <module>-y list.

**153. [Advanced | Source/API] What does a relocation entry in an ELF ET_REL object represent?**  
Answer checkpoint: it identifies a location, relocation type, symbol and addend that the linker or module loader must use to calculate/fix an address or value after placement is known.

**154. [Intermediate | Debugging] A module compiles but modpost reports an undefined symbol. What do you inspect?**  
Answer checkpoint: confirm the symbol is exported, the required config is enabled, the correct Module.symvers is used, symbol namespaces are imported where required, and the module is built against the intended configured output tree. A global C symbol is not automatically a module API.

**155. [Advanced | Debugging] A .ko is a valid ELF file but insmod reports Invalid module format. What are likely causes?**  
Answer checkpoint: check dmesg, vermagic, kernel release/config, architecture and ABI, symbol versioning, module signature policy and whether the module was built against the exact target kernel tree. Successful compilation is not load compatibility.

**156. [Advanced | Architecture/trade-off] When should a driver be built into vmlinux rather than shipped as a module?**  
Answer checkpoint: consider the boot dependency chain (especially root storage/filesystem), initramfs contents, firmware availability, recovery/update flexibility, image size, attack surface and deployment policy. A module needed before the real root is mounted must be built in or available from initramfs.


## 15. Lesson 04 — Source tree, Kconfig, Kbuild and reproducible builds (Questions 157–166)

**157. [Beginner | Fundamentals] What is the role of MAINTAINERS?**  
Answer checkpoint: It maps paths/subsystems to maintainers, reviewers, mailing lists, status and source trees. It is a routing guide that must be combined with subsystem documentation and current review practice.

**158. [Beginner | Fundamentals] What is the difference between Kconfig and Kbuild?**  
Answer checkpoint: Kconfig models selectable features, types and dependencies. Kbuild uses the effective configuration and directory Makefiles to compile and link selected objects.

**159. [Intermediate | Fundamentals] Why is ARCH=x86 used for an x86-64 kernel build?**  
Answer checkpoint: Kbuild's architecture identifier and source directory are x86. uname -m reports the machine ABI name and should not be copied blindly into ARCH.

**160. [Intermediate | Fundamentals] What does O= change in a kernel build?**  
Answer checkpoint: It selects a separate output tree for .config, generated headers, objects, vmlinux, modules and other artifacts, allowing clean per-architecture/per-configuration builds.

**161. [Intermediate | Source/API] What does olddefconfig do after a config fragment is merged?**  
Answer checkpoint: It resolves new/changed symbols using defaults and Kconfig dependency/choice rules without prompting. Inspect the final .config because requested fragment values may be constrained or overridden.

**162. [Intermediate | Source/API] How does merge_config.sh handle multiple fragments?**  
Answer checkpoint: It merges a base configuration and fragments in order; later assignments can override earlier values. It reports redefinitions and should be followed by olddefconfig plus a diff/inspection.

**163. [Advanced | Source/API] How would you use get_maintainer.pl when preparing a driver patch?**  
Answer checkpoint: Run it on the patch (or affected files) from the kernel source tree, inspect M/R/L/T and path matches in MAINTAINERS, then confirm the subsystem tree, documentation and recent review threads.

**164. [Intermediate | Debugging] CONFIG_MY_DRIVER=y is in a fragment, but it is absent from the final .config. What do you investigate?**  
Answer checkpoint: Confirm the symbol exists in this revision, type and depends on chain, choice constraints, architecture support, fragment order and merge warnings. Run olddefconfig and inspect the defining Kconfig entry.

**165. [Advanced | Debugging] An x86 build works, but the arm64 cross-build uses host tools or stale objects. What is the recovery plan?**  
Answer checkpoint: Use a fresh arm64 O= directory, set ARCH=arm64 and a verified CROSS_COMPILE or LLVM toolchain, inspect verbose commands and versions, and ensure no environment variable redirects Kbuild to another output tree.

**166. [Advanced | Architecture/trade-off] How would you design a reproducible kernel CI matrix for a SoC driver?**  
Answer checkpoint: Pin source revision/config fragments/toolchains; use separate output trees; combine fast compile/config checks with Sparse, KUnit, kselftest and hardware/QEMU tests. Gate on correctness-critical jobs, mark expensive coverage as scheduled/advisory, and archive configs, logs and artifact hashes.


## 16. Lesson 05 — Kernel runtime, modules, parameters and logging (Questions 167–176)

**167. [Beginner | Fundamentals] What is the difference between a loadable kernel module and a userspace shared library?**  
Answer checkpoint: A module executes in kernel privilege and uses kernel internal APIs. The module loader resolves kernel symbols, relocates sections, invokes init and manages references/unload. A userspace shared library is mapped into a process address space and follows the userspace ABI/runtime.

**168. [Beginner | Fundamentals] What happens if a module initialization function returns a negative errno?**  
Answer checkpoint: Loading fails. The init function must release every resource it acquired before returning; the module exit callback is not invoked for failed initialization.

**169. [Intermediate | Fundamentals] Why should asynchronous work be cancelled synchronously before freeing its context?**  
Answer checkpoint: The callback may still be running or may be queued to run later. cancel_delayed_work_sync() ensures pending/running execution is drained before the context or module code is released.

**170. [Intermediate | Fundamentals] What do module parameter permission bits control?**  
Answer checkpoint: They control access to the parameter's sysfs file when one is created. They do not replace validation, synchronization or the decision about which values can be supplied during module insertion.

**171. [Intermediate | Source/API] What is the purpose of module_param_cb() compared with module_param()?**  
Answer checkpoint: It supplies custom setter/getter operations, allowing validation, range checking and controlled updates rather than relying only on a standard type parser.

**172. [Intermediate | Source/API] Explain the difference between pr_debug() and dynamic debug.**  
Answer checkpoint: pr_debug() marks a debug callsite. Dynamic debug is a runtime mechanism that selectively enables eligible callsites by module/file/function/line/format when configured in the kernel.

**173. [Advanced | Source/API] Why does the lab use both a stop flag and cancel_delayed_work_sync()?**  
Answer checkpoint: The stop flag prevents a running callback from requeueing itself. Synchronous cancellation waits for pending or executing work to finish, establishing the lifetime boundary before memory is freed.

**174. [Intermediate | Debugging] A module compiles successfully but cannot be loaded on the target. What evidence should be collected first?**  
Answer checkpoint: Read the kernel log, inspect modinfo vermagic, target architecture, kernel config, symbol versions, module signature policy and the exact build tree. A successful .ko link is not proof of load compatibility.

**175. [Advanced | Debugging] A driver crashes intermittently during rmmod while a work item or IRQ is active. How do you reason about the fix?**  
Answer checkpoint: Stop new requests and hardware event production, set a stopping state, mask/synchronize IRQs, cancel work/timers synchronously, quiesce DMA and firmware ownership, then free buffers/context. Prove every asynchronous path is drained before release.

**176. [Advanced | Architecture/trade-off] Why is a module reference insufficient to prove a DMA buffer is safe to free?**  
Answer checkpoint: A module reference protects module code from unload while a user holds the reference. It does not prove the device or firmware has stopped bus mastering. Hardware must be quiesced and DMA mappings/ownership synchronized before memory is reclaimed.


## 16. Lesson 06 — Kernel memory allocation and GFP context (Questions 177–186)

**177. [Beginner | Fundamentals] Why does a GFP mask form part of the correctness contract for an allocation?**  
Answer checkpoint: It tells the allocator whether it may sleep, enter direct reclaim, perform I/O/filesystem work, use reserves or charge a memory cgroup. A mask incompatible with the caller's execution context can sleep in atomic context or cause reclaim recursion/deadlock.

**178. [Beginner | Fundamentals] Compare physical contiguity and virtual contiguity for kmalloc(), vmalloc() and kvmalloc().**  
Answer checkpoint: kmalloc returns a virtually and physically contiguous allocation; vmalloc maps potentially discontiguous pages into a contiguous kernel virtual range; kvmalloc may return either kind depending on whether its kmalloc attempt or vmalloc fallback succeeds.

**179. [Intermediate | Fundamentals] What does alloc_pages(gfp, order) request from the buddy allocator?**  
Answer checkpoint: A block of 2^order physically contiguous base pages. Higher orders are more vulnerable to external fragmentation and zone/watermark constraints.

**180. [Intermediate | Fundamentals] Why does Linux have both a buddy page allocator and SLUB?**  
Answer checkpoint: The buddy allocator manages physical page-frame blocks; SLUB efficiently allocates/frees typed objects carved from slab pages and size-class caches. They solve different granularity/performance problems.

**181. [Intermediate | Source/API] Why is GFP_KERNEL unsuitable in a timer callback or hard IRQ handler?**  
Answer checkpoint: GFP_KERNEL may enter direct reclaim and sleep. Timer and hard-IRQ contexts cannot sleep. Prefer preallocation; if a truly essential small atomic allocation is unavoidable, choose a nonblocking GFP mask and handle failure.

**182. [Intermediate | Source/API] What bug does kcalloc() or kmalloc_array() prevent compared with kmalloc(n * size, GFP_KERNEL)?**  
Answer checkpoint: They check multiplication overflow before allocation, preventing an undersized allocation followed by out-of-bounds indexing.

**183. [Advanced | Source/API] How do GFP_NOWAIT and GFP_ATOMIC differ?**  
Answer checkpoint: Both avoid sleeping/direct reclaim. GFP_ATOMIC may access emergency reserves and should be reserved for critical atomic paths; GFP_NOWAIT avoids that reserve behavior and is more likely to fail, so it needs a fallback.

**184. [Intermediate | Debugging] A warning says “sleeping function called from invalid context” after a driver adds kmalloc(GFP_KERNEL). How do you diagnose it?**  
Answer checkpoint: Trace the complete call path and execution context, including IRQ/softirq/timer and spinlock/IRQ-disabled regions. Move work to a sleepable thread/workqueue or preallocate/recycle objects; do not just replace every mask with GFP_ATOMIC.

**185. [Advanced | Debugging] A high-order page allocation fails even though /proc/meminfo shows substantial MemFree. What do you inspect?**  
Answer checkpoint: Requested order, zone/node, /proc/buddyinfo free blocks by order, /proc/pagetypeinfo, watermarks, migratetype, reclaim/compaction eligibility and fragmentation. MemFree is an aggregate and does not guarantee a suitably contiguous block.

**186. [Advanced | Architecture/trade-off] Design memory allocation for a PCIe audio engine with a descriptor ring and large streaming PCM buffers.**  
Answer checkpoint: Use the DMA API and device DMA mask. A coherent DMA allocation is a common choice for the descriptor ring; payloads use the ALSA/platform buffer path and streaming DMA mapping/SG as appropriate. Keep CPU pointers separate from DMA addresses, handle cache synchronization/ownership and quiesce DMA before freeing either allocation. Avoid vmalloc as a direct single-buffer DMA source.



## 17. Lesson 07 — Kernel object lifetime, references and error unwinding (Questions 187–196)

**187. [Beginner | Fundamentals] What does `kref_init()` establish?**  
Answer checkpoint: It initializes the embedded refcount to one. That initial reference belongs to the creator/owner and must be dropped exactly once with the matching release callback.

**188. [Beginner | Fundamentals] Why must a caller already hold a valid reference before calling `kref_get()`?**  
Answer checkpoint: Incrementing a refcount through a stale pointer is already a use-after-free. A raw lookup must be protected by a lock or a correct RCU protocol; `kref_get_unless_zero()` only helps after pointer memory is safely accessible.

**189. [Intermediate | Fundamentals] How does `refcount_t` differ from using `atomic_t` as a reference counter?**  
Answer checkpoint: refcount_t provides reference-specific overflow/underflow hardening and intentionally narrower memory-ordering semantics. It is not a general counter or a publication lock.

**190. [Intermediate | Fundamentals] Why does devres not replace kref for an object that can outlive device detach?**  
Answer checkpoint: Devres releases resources with the device's detach/failure lifecycle and does not reference-count the resource. An independently retained object needs an explicit lifetime model and must not be freed while open files/callbacks still use it.

**191. [Intermediate | Source/API] When should a driver use `ERR_PTR()`, `IS_ERR()` and `PTR_ERR()`?**  
Answer checkpoint: Pointer-returning APIs may encode a negative errno in a pointer. Test with IS_ERR before dereferencing, extract the error with PTR_ERR and preserve errors such as -EPROBE_DEFER. Treat NULL separately when the API defines it as “optional resource absent”.

**192. [Intermediate | Source/API] Does `get_device()` automatically keep private memory allocated by `devm_kzalloc()` alive after remove()?**  
Answer checkpoint: No. It protects the struct device's kobject/device release lifetime. Devres private data is still released on detach unless its lifetime is explicitly tied to a separately retained object or the device's final release design.

**193. [Advanced | Source/API] What is the difference between RCU and kref in a lockless object registry?**  
Answer checkpoint: RCU protects temporary traversal of a published pointer by pre-existing readers; kref allows a successfully acquired object to outlive the read-side critical section. Lookup plus get_unless_zero and writer removal/final reclamation must be paired correctly.

**194. [Intermediate | Debugging] A driver gets a KASAN use-after-free during remove() while a firmware callback and delayed work may still run. What is your investigation order?**  
Answer checkpoint: Stop new submissions/events, mark the object stopping, disable hardware sources, quiesce DMA/firmware, unregister callbacks, synchronize IRQs, cancel/flush work and timers, then drop each owner reference and free. Build an ownership ledger and prove every asynchronous producer is drained.

**195. [Advanced | Debugging] `cancel_delayed_work_sync()` returns false during teardown. Should remove() drop the callback's reference itself?**  
Answer checkpoint: Not if the callback was running or had already completed: the synchronous API waits for a running callback, and that callback owns its put. Only when cancellation returns true for a pending item that will not execute should the cancellation path drop the queued-work reference. Never double-put.

**196. [Advanced | Architecture/trade-off] Design lifetime for an audio DSP device whose PCM stream can remain open while the physical device is unbound.**  
Answer checkpoint: Separate the driver binding's devres resources from the stream/private state retained by open users. Stop new operations, mark the device dead, stop DMA and firmware access, unregister/disable callbacks, drain IRQ/work and detach the hardware. Keep the stream state alive with explicit references until each open user releases it; do not retain devm pointers or DMA buffers past detach.


## 18. Lesson 08 — Execution contexts and synchronization (Questions 197–206)

**197. [Beginner | Fundamentals] Why is “process context” not by itself proof that a function may sleep?**  
Answer checkpoint: The task may be inside a spinlock, have preemption/interrupt state constrained, or be executing a path with atomic-context rules. Trace the complete call path and held-lock/context state before using a mutex, wait or sleepable allocation.

**198. [Beginner | Fundamentals] What does `preempt_disable()` protect, and why is it not an inter-CPU lock?**  
Answer checkpoint: It prevents the current task from being preempted on its current CPU. Another CPU can still execute concurrently, and interrupts are not automatically disabled. Use a real lock or a documented atomic/RCU protocol for shared state.

**199. [Intermediate | Fundamentals] How do `spinlock_t` and `raw_spinlock_t` differ on PREEMPT_RT?**  
Answer checkpoint: On non-RT, spinlock_t has traditional spinning semantics. On PREEMPT_RT it is implemented with an RT-mutex-based mechanism and remains preemptible; raw_spinlock_t retains strict spinning/non-preemptible semantics. Raw locks belong only in narrowly justified low-level paths.

**200. [Intermediate | Fundamentals] When should a driver use a wait queue instead of a completion?**  
Answer checkpoint: A wait queue is predicate-based and suits repeated conditions/events such as queue-not-empty or DMA-progress state. A completion represents a one-shot or counted completion event such as firmware boot or command-done. Both require correct object lifetime and associated state publication.

**201. [Intermediate | Source/API] Why can `spin_lock_irqsave()` be needed in task context when an IRQ handler uses the same lock?**  
Answer checkpoint: On a non-RT kernel it prevents a local interrupt from preempting the task while the task owns the lock and then deadlocking when the handler takes that lock. It also acquires the lock for cross-CPU exclusion. Re-evaluate the pattern for PREEMPT_RT and true hard-IRQ handlers.

**202. [Intermediate | Source/API] What does pairing `smp_store_release()` with `smp_load_acquire()` guarantee?**  
Answer checkpoint: Writes before the release are published before the flag; reads after the acquire observe data published before that flag. It establishes a CPU-to-CPU publication relation for that protocol, not DMA cache maintenance or arbitrary MMIO ordering.

**203. [Advanced | Source/API] Why might a descriptor ring need `dma_wmb()` rather than only a spinlock or `smp_wmb()`?**  
Answer checkpoint: The device is a DMA observer, not just another CPU. The DMA barrier orders descriptor fields before the ownership handoff as required by the DMA API/device protocol. The driver must still use correct mappings/cache sync and the specified MMIO doorbell accessor.

**204. [Intermediate | Debugging] A driver reports “sleeping function called from invalid context” after adding a mutex. How do you investigate?**  
Answer checkpoint: Capture the stack and trace whether the call originated in hard IRQ, softirq, timer, spinlock-held or IRQ-disabled context. Move sleepable work to a threaded IRQ/workqueue or redesign with preallocation and a minimal atomic handoff; do not blindly replace the mutex with GFP_ATOMIC/spinlocks.

**205. [Advanced | Debugging] SoundWire playback intermittently fails after runtime clock stop, and a proposed IRQ re-arm change may affect peripheral wake. What do you test?**  
Answer checkpoint: Correlate IRQ entry/exit, status clearing, ClockStopNow completion and HCLK state. Verify the merged fix drains in-flight handlers before clock gating. Separately test peripheral-initiated alerts during clock stop against the proposed re-arm behavior; keep proposed code distinct from merged mainline until verified.

**206. [Advanced | Architecture/trade-off] Design synchronization for an audio DMA engine with a process-context PCM setup path, threaded IRQ, hard-IRQ primary handler, workqueue recovery and PREEMPT_RT support.**  
Answer checkpoint: Use a sleepable mutex for stream/configuration state in task/threaded contexts; keep the hard-IRQ primary minimal and avoid sleepable locks; use a narrow raw lock or atomic handoff only for state genuinely shared with a true hard IRQ; use a short spinlock for task/thread shared fast-path state as appropriate; use a wait queue/completion for predicates/one-shot completion; define lock order, descriptor DMA barriers, PM references and teardown that stops hardware and drains every producer before freeing state.


## Lesson 09 — Task state, process creation and scheduler fundamentals

**207. [Beginner | Fundamentals] Is a Linux task_struct allocated per process or per schedulable thread?**  
Answer checkpoint: One task_struct represents one schedulable task/thread. A multithreaded process has multiple task_struct objects in one thread group. The TGID identifies the group; each task has its own TID.

**208. [Beginner | Fundamentals] Why does TASK_RUNNING not prove that a task is currently executing on a CPU?**  
Answer checkpoint: TASK_RUNNING means runnable or running. A task may be queued and waiting on a per-CPU runqueue. Runqueue membership and current-CPU execution are separate scheduler bookkeeping states.

**209. [Intermediate | Fundamentals] Why is EXIT_ZOMBIE separate from task_struct->__state?**  
Answer checkpoint: __state describes execution/wait state; exit_state tracks exit/reaping lifecycle. A zombie has exited and notified its parent but remains represented until wait/reap or an autoreap path releases it.

**210. [Intermediate | Fundamentals] Compare fork(), pthread_create() and clone3() in terms of task creation and resource sharing.**  
Answer checkpoint: All create a task through clone-family kernel machinery, but flags/resource semantics differ. fork creates a new thread group and COW address space; pthread normally shares VM, signal handlers and thread group; clone3 exposes extensible explicit flags and arguments.

**211. [Intermediate | Source/API] Walk the v7.4-rc4 path from kernel_clone() to a runnable child.**  
Answer checkpoint: kernel_clone() calls copy_process(); copy_process() constructs the task/resources and calls sched_fork(); sched_fork() marks TASK_NEW; after successful construction/publication kernel_clone() calls wake_up_new_task(), which sets TASK_RUNNING, selects a CPU and activates the task on its runqueue.

**212. [Advanced | Source/API] Why does wake_up_new_task() select a CPU after most of copy_process() rather than trusting an early fork-time choice?**  
Answer checkpoint: The task's allowed CPU mask can change during creation and a selected CPU can go offline. Placement must use current affinity/hotplug constraints. The source comment in v7.4-rc4 states these reasons.

**213. [Advanced | Source/API] What synchronization and ordering does try_to_wake_up() need to coordinate?**  
Answer checkpoint: It must match the target task's sleep state, serialize with task/runqueue transitions, account for whether the task is already queued or executing, and handle local/remote CPU wakeup. The waiter and waker need a correct predicate-publication and state-setting memory-order protocol.

**214. [Advanced | Debugging] A task remains in D state and SIGKILL does not make it disappear. What do you inspect before calling it a deadlock?**  
Answer checkpoint: Capture /proc/PID/wchan and kernel stack, identify the blocking I/O/resource path, inspect device/firmware completion and timeout behavior, and correlate block/IRQ/driver traces. D state alone is not proof of deadlock.

**215. [Advanced | Debugging] An ALSA application gets XRUNs only under CPU load while DMA descriptors continue to advance. How do you isolate the failure?**  
Answer checkpoint: Trace period IRQ, snd_pcm_period_elapsed(), sched_wakeup and sched_switch for the audio TID; measure IRQ-to-wakeup and wake-to-run separately; inspect CPU affinity, cgroups, RT priority, IRQ placement and remaining buffer slack. Do not blame DMA if the device is consuming valid descriptors and the host refill thread is delayed.

**216. [Staff | Architecture/trade-off] Design scheduling for a periodic audio host thread that refills a DMA ring. Compare fair scheduling, SCHED_FIFO/RR and SCHED_DEADLINE.**  
Answer checkpoint: Start with measured execution time, period, buffer slack and worst-case latency. Fair scheduling offers proportional sharing but no hard deadline. FIFO/RR can reduce contention but may starve kernel/IRQ workers if priorities are wrong. Deadline reservations model runtime/deadline/period but require admission and accurate budgets. Also account for IRQ affinity, CPU capacity, power-state exit, firmware/codec timing and recovery behavior.


## 19. Lesson 10 — Virtual memory, address spaces and page faults (Questions 217–226)

**217. [Beginner | Fundamentals] What is the difference between a VMA and a present page-table entry?**  
Answer checkpoint: A VMA describes a half-open virtual range and its backing/permission policy. A PTE (or higher-level huge mapping) describes an actual translation and access attributes. A VMA can exist while pages remain nonresident and have no present PTE.

**218. [Beginner | Fundamentals] Why is a TLB miss not necessarily a page fault?**  
Answer checkpoint: A TLB miss can trigger a hardware page-table walk. If the walk finds a valid mapping, hardware fills the TLB and execution continues. A page fault/translation exception occurs when the mapping is absent, malformed or the access violates permissions.

**219. [Intermediate | Fundamentals] What does mm_struct own, and why can multiple tasks share it?**  
Answer checkpoint: It describes an address space, including the page-table root, VMA index, mmap_lock and accounting. Threads created with CLONE_VM share the same mm; fork normally creates a new mm whose pages can initially be shared via COW.

**220. [Intermediate | Fundamentals] Explain demand-zero allocation and copy-on-write.**  
Answer checkpoint: An anonymous VMA can be created without allocating every backing page. First access faults and the kernel may map a zero page or allocate a zero-filled folio. After fork, eligible pages are shared read-only; a write fault lets the kernel reuse an exclusive page or copy it for the writer.

**221. [Intermediate | Source/API] Trace an x86-64 user write fault from do_user_addr_fault() to the architecture-independent MM core.**  
Answer checkpoint: The exception path captures CR2/error-code information, validates user access, obtains a stable VMA through the VMA-lock fast path or mmap-lock fallback, and calls handle_mm_fault(). The core walks/allocates page-table levels and resolves the PTE/huge-page case.

**222. [Advanced | Source/API] What does do_wp_page() decide, and when does it call wp_page_copy()?**  
Answer checkpoint: It handles write-protection faults. For a private mapping it checks whether the anonymous folio can be safely reused exclusively; if not, it takes a reference and invokes the copy path to create a private writable page. Shared mappings follow a different path and should not be COW-copied as private data.

**223. [Advanced | Source/API] Why are mmap_lock, VMA locks, rmap locks and page-table locks not interchangeable?**  
Answer checkpoint: They stabilize different layers: address-space/VMA metadata, a particular VMA, reverse mappings from folios to VMAs, and page-table entries. Correct fault, reclaim, migration and unmap paths acquire the relevant locks in documented order and maintain references.

**224. [Intermediate | Debugging] A process gets SIGBUS after truncating a file that it has mmap()ed. How do you investigate?**  
Answer checkpoint: Identify the faulting address and VMA/file offset, compare the access with the current file size and filesystem/device errors, and inspect the mapping's backing fault path. Do not assume every mapped-file fault failure is SIGSEGV; SIGBUS can represent an invalid backing-store page.

**225. [Advanced | Debugging] A PCIe device reports IOMMU faults after userspace unmaps a buffer. Design the ownership audit.**  
Answer checkpoint: Validate the range, pin user pages for the required DMA lifetime, build/map the SG list with the DMA API, submit descriptors only after mapping, stop and drain DMA before unmapping and unpinning, and handle process exit, timeout, cancellation and reset. The CPU virtual address and device IOVA are separate.

**226. [Staff | Architecture/trade-off] Design a safe mmap() interface for an audio DMA ring that must survive file-descriptor close and device hot-unplug.**  
Answer checkpoint: Choose the correct coherent-buffer or I/O mapping helper and VMA attributes; maintain a reference for each VMA through vm_ops open/close; prevent new mappings during removal; stop DMA and synchronize callbacks; keep backing state valid until the last VMA closes; and never rely on devm alone for mappings that outlive remove(). Include cache-coherency, IOMMU and permission constraints.



## 20. Lesson 11 — Page cache, reclaim, swap, memory pressure and OOM (Questions 227–236)

**227. [Beginner | Fundamentals] Distinguish file page cache, anonymous memory and swap cache.**  
Answer checkpoint: File page cache stores filesystem contents in an inode's address_space mapping. Anonymous memory backs private heap/stack/mmap regions without a file source and normally needs swap backing before eviction. Swap cache is an in-memory coordination/cache layer for folios associated with swap entries; it is not the swap device itself.

**228. [Beginner | Fundamentals] What is a folio, and why is a folio not synonymous with a Transparent Huge Page?**  
Answer checkpoint: A folio is the MM object representing one or more physically contiguous base pages and their shared state. Large folios can be used in page cache as well as other mappings; THP is a separate policy/mechanism for transparent huge mappings. Check folio order, mapping and VMA context rather than inferring THP from folio size.

**229. [Intermediate | Fundamentals] Compare kswapd background reclaim with direct reclaim.**  
Answer checkpoint: kswapd is a per-node kernel thread woken around watermarks to replenish free memory proactively. Direct reclaim runs synchronously in an eligible allocation context through try_to_free_pages()/do_try_to_free_pages(); the allocating task can pay scan, unmap, writeback, swap and wait latency. GFP flags and constraints determine which paths are allowed.

**230. [Intermediate | Fundamentals] What is the operational difference between cgroup v2 memory.high and memory.max?**  
Answer checkpoint: memory.high is a throttle/reclaim boundary; crossing it triggers heavy reclaim and task throttling but does not itself invoke OOM. memory.max is the hard limit; if reclaim cannot make enough room, a memcg OOM can occur even while the host has available RAM.

**231. [Intermediate | Source/API] Trace a buffered file read cache miss through filemap_read() and the page-cache insertion path.**  
Answer checkpoint: VFS read_iter reaches filemap_read(), which obtains pages/folios through filemap_get_pages(). On a miss, readahead or filesystem read logic allocates/fills a folio and inserts it through filemap_add_folio() into the mapping's i_pages XArray. Insertion is not proof that disk I/O completed successfully; folio locking, completion and error cleanup still matter.

**232. [Advanced | Source/API] Walk direct reclaim from try_to_free_pages() to the folio eviction decision.**  
Answer checkpoint: try_to_free_pages() builds scan_control and calls do_try_to_free_pages(), which scans zones; shrink_node() iterates relevant memcgs/lruvecs and invokes shrink_lruvec() or MGLRU reclaim; inactive folios reach shrink_folio_list(), which handles references, mapping, unmap, dirty/writeback, swap and eventual release. Exact branches depend on GFP, memcg, NUMA and order.

**233. [Advanced | Source/API] How do workingset refault detection and MGLRU improve on a simple active/inactive LRU?**  
Answer checkpoint: Traditional workingset shadow entries retain eviction context so a quick refault can be recognized and activated. MGLRU groups folios into generations to estimate recency/aging and uses access information/tiering to select colder generations. It is a distinct reclaim implementation, not just a larger active list. Verify CONFIG_LRU_GEN and runtime state before assuming it is enabled.

**234. [Advanced | Debugging] An ALSA stream XRUNs during file-cache churn, but DMA descriptors and the hardware pointer continue to advance. How do you isolate the cause?**  
Answer checkpoint: Trace period IRQ, snd_pcm_period_elapsed(), host thread wakeup and actual run time; inspect direct reclaim, memory PSI, memcg memory.events/stat, writeback and swap counters. Separate host refill delay from DMA/FIFO failure and firmware/DSP scheduling. Measure remaining ring slack; do not blame the DMA engine solely from the XRUN.

**235. [Advanced | Debugging] A process is OOM-killed while the host reports several GiB of MemAvailable. What evidence distinguishes a memcg OOM from global OOM?**  
Answer checkpoint: Inspect the OOM log constraint/task_memcg, cgroup memory.max and memory.swap.max, memory.events (oom/max/oom_kill), memory.current and memory.pressure. A cgroup hard limit can fail independently of global free memory. Also distinguish an OOM kill from an allocation that simply returns -ENOMEM without invoking the OOM killer.

**236. [Staff | Architecture/trade-off] Design memory policy for a low-latency audio/DSP service in a shared cgroup. Compare larger preallocated rings, on-demand GFP_KERNEL allocation, GFP_NOWAIT fallback, memory.high and memory.max.**  
Answer checkpoint: Quantify working set, period deadline and buffer slack. Preallocation bounds critical-path latency but increases reserved footprint. GFP_KERNEL may enter direct reclaim and violate deadlines; GFP_NOWAIT avoids direct reclaim but must have a safe failure/reserve path. memory.high provides pressure/throttling visibility and memory.max is a hard containment boundary that can cause group OOM. Include swap/writeback, DMA pinning, recovery and observability in the design.


## 21. Lesson 12 — Page allocator, buddy, PCP, SLUB and compaction (Questions 237–246)

**237. [Beginner | Fundamentals] What does allocation order 4 mean on a 4 KiB base-page system?**  
Answer checkpoint: 16 contiguous base pages, or 64 KiB. It is a physical page-block order, not a generic byte count or slab object count.

**238. [Beginner | Fundamentals] Why can an order-3 allocation fail when a zone reports 32 free pages?**  
Answer checkpoint: Pages may be scattered, in an ineligible zone/node or in incompatible migration types. Eight contiguous pages in an eligible block are required, subject to watermarks and policy.

**239. [Intermediate | Fundamentals] What is the purpose of PCP lists, and how are they different from buddy free areas?**  
Answer checkpoint: PCP lists cache eligible free pages per CPU and batch movement to/from zone buddy lists to reduce lock contention. They are not zone->free_area[order] lists and not every order is PCP eligible.

**240. [Intermediate | Fundamentals] Explain the difference between reclaim and compaction.**  
Answer checkpoint: Reclaim tries to free pages by evicting/reclaiming contents. Compaction migrates movable pages to create larger contiguous free ranges. Pinned/unmovable pages can prevent compaction even when total free memory is substantial.

**241. [Intermediate | Source/API] Trace alloc_pages() through the v7.4-rc4 page allocator fast path.**  
Answer checkpoint: The public wrapper reaches __alloc_pages_noprof() and __alloc_frozen_pages_noprof(), prepares an allocation context and calls get_page_from_freelist(). The eligible zonelist is checked for cpuset/nodemask/watermark constraints; rmqueue() tries rmqueue_pcplist() when eligible and falls back to rmqueue_buddy().

**242. [Advanced | Source/API] How does the slow path decide whether to reclaim, compact or fail?**  
Answer checkpoint: __alloc_pages_slowpath() interprets GFP flags, order, costly-order status, __GFP_NORETRY/__GFP_RETRY_MAYFAIL, reserve policy and whether direct reclaim/compaction are allowed. It may wake kswapd, retry, reclaim, compact or enter OOM handling when permitted.

**243. [Advanced | Source/API] Describe the v7.4-rc4 SLUB sheaf-and-barn design and its relationship to the page allocator.**  
Answer checkpoint: Each CPU has main/spare/RCU-free sheaves containing object pointers; a per-NUMA-node barn batches full/empty sheaves; per-node partial slab lists manage slabs with free objects. slab_alloc_node() first tries the per-CPU sheaf path and then ___slab_alloc(), which obtains a partial or new slab. New slabs are backed by pages from the page allocator.

**244. [Intermediate | Debugging] A high-order allocation fails although MemAvailable is large. What evidence do you collect?**  
Answer checkpoint: Record order/GFP/node/nodemask/cpuset/context. Compare buddyinfo, pagetypeinfo, zone watermarks, migration types, PCP/zone constraints and compaction outcomes. Identify pinned/unmovable allocations and unnecessary contiguity requirements.

**245. [Advanced | Debugging] A SLUB cache grows continuously and slab objects are occasionally corrupted. How do you separate a leak from freelist corruption?**  
Answer checkpoint: Identify cache via slabinfo/sysfs, inspect active/total objects and cache merging, use targeted SLUB debug on a disposable system, correlate kmem alloc/free traces and page-owner evidence, and audit double-free/use-after-free, constructor assumptions, object lifetime and kmem_cache_destroy() ordering.

**246. [Staff | Architecture/trade-off] Design memory allocation for a multichannel audio DMA ring and PCIe descriptor queue under memory pressure.**  
Answer checkpoint: Separate CPU-only metadata from device-visible descriptors/payloads. Use kmem_cache/kmalloc for CPU metadata, dma_pool or coherent DMA allocation for small descriptors/rings, and streaming DMA/SG for payloads where supported. Set DMA masks, preallocate before the real-time path, avoid high-order allocations without a true contiguity requirement, and stop/drain DMA before unmap/free. Include IOMMU reachability, cache synchronization, NUMA locality, bounded -ENOMEM recovery and telemetry.


## Lesson 13 — NUMA, memory hotplug, CMA and device DMA constraints

**247. [Beginner | Fundamentals] What is a NUMA node, and why can remote memory access affect performance?**  
Answer checkpoint: A node is a CPU/memory locality domain. Remote access can have different latency and bandwidth. Inspect node distance and actual page placement; the distance value is relative, not nanoseconds. See [Lesson 13](lessons/00-foundations/lesson-13-numa-memory-policy-hotplug-cma-dma-constraints.md).

**248. [Beginner | Fundamentals] Compare task memory policy, VMA memory policy and cpuset memory restrictions. Which takes precedence?**  
Answer checkpoint: Task policy controls eligible future allocations for a task; VMA policy can override a virtual range; cpuset is an administrative allowed-node restriction and takes priority. Existing pages are not automatically relocated when a policy changes.

**249. [Intermediate | Fundamentals] Compare MPOL_BIND, MPOL_PREFERRED and MPOL_INTERLEAVE.**  
Answer checkpoint: BIND restricts eligible nodes for applicable allocation zones; PREFERRED tries one node and can fall back; INTERLEAVE distributes pages across a node mask. Allocation can still fail because of cpuset, zone, GFP or memory pressure constraints.

**250. [Intermediate | Fundamentals] What is the difference between CMA and an IOMMU?**  
Answer checkpoint: CMA supplies physically contiguous pages from a reserved/migratable area. An IOMMU translates device IOVAs to physical pages and can map scattered pages. Neither removes the need to obey DMA masks and the DMA API.

**251. [Intermediate | Source/API] Trace a NUMA-policy-aware VMA allocation in Linux v7.4-rc4.**  
Answer checkpoint: handle_mm_fault() reaches the anonymous fault/COW allocation path; vma_alloc_folio() obtains the VMA policy; alloc_pages_mpol() calls policy_nodemask() and passes a preferred node/nodemask into the page allocator. See mm/mempolicy.c and the Lesson 13 source links.

**252. [Advanced | Source/API] Describe the memory hotplug add, online, offline and remove sequence. Which locks and migration operations matter?**  
Answer checkpoint: add_memory_resource()/__add_memory_resource() add the resource and architecture mapping under device-hotplug and memory-hotplug serialization; online_pages() associates PFNs with a zone; offline_pages() isolates pageblocks and migrates movable pages under mem_hotplug_lock write mode; remove_memory() requires all memory blocks offline. get_online_mems()/put_online_mems() protect readers.

**253. [Advanced | Source/API] How can dma_alloc_coherent() reach CMA in the direct DMA backend, and what still validates the device address range?**  
Answer checkpoint: dma_alloc_attrs() dispatches to dma_direct_alloc(); the direct backend calls dma_alloc_contiguous(), which can select device-specific, per-NUMA or default CMA, then validates the physical range with dma_coherent_ok(). An IOMMU backend follows a different dispatch path. The DMA mask is not bypassed.

**254. [Intermediate | Debugging] mbind() reports success, but numa_maps shows pages on an unexpected node. What do you inspect?**  
Answer checkpoint: Confirm policy was installed before first-touch; inspect whether pages already existed, whether the mapping is MAP_SHARED file-backed, cpuset.mems.effective, the requested node mask, automatic NUMA balancing, task affinity and numa_maps policy/residency counts. Policy success does not prove every page was newly allocated there.

**255. [Advanced | Debugging] A PCIe DMA engine fails only for buffers above 4 GiB or when a transfer crosses a descriptor boundary. How do you isolate it?**  
Answer checkpoint: Verify hardware DMA width and dma_set_mask_and_coherent() result; inspect IOMMU/IOVA and dma-ranges; check coherent versus streaming mask; inspect mapped SG count, maximum segment size, segment boundary and descriptor length; check dma_mapping_error()/DMA API debug and IOMMU faults. Never truncate a CPU physical address.

**256. [Staff | Architecture/trade-off] Design an audio/DSP DMA ring on a multi-node SoC that supports memory hot-remove and has a 32-bit peripheral DMA engine.**  
Answer checkpoint: Separate CPU-only metadata, coherent descriptors and streaming payloads. Establish device NUMA locality, DMA mask and IOMMU/SG capabilities. Use CMA only for a real physical-contiguity requirement and verify addressability; otherwise prefer SG/IOMMU. Avoid unbounded long-term pins, preallocate before real-time streaming, and stop/drain DMA before unmap/unpin/free so hot-remove can migrate pages safely.


## Lesson 14 — DMA API, IOMMU, SWIOTLB and DMAengine (Questions 257–266)

**257. [Beginner | Fundamentals] Why are CPU virtual, CPU physical and DMA addresses different concepts?**  
Answer checkpoint: The CPU uses virtual addresses translated by the CPU MMU; RAM has physical addresses; devices issue bus/DMA transactions. An IOMMU or host bridge can translate a device-visible IOVA/bus address to physical RAM. A dma_addr_t is opaque to the CPU and must not be dereferenced.

**258. [Beginner | Fundamentals] When should a driver use dma_alloc_coherent() versus dma_map_single()/dma_map_sg()?**  
Answer checkpoint: Coherent allocation is appropriate for device-visible control structures such as descriptor rings/mailboxes. Streaming mapping is an ownership/mapping contract for payload buffers. Coherent memory still needs ordering barriers; streaming memory needs correct direction and sync/unmap transitions.

**259. [Intermediate | Fundamentals] Explain DMA_TO_DEVICE, DMA_FROM_DEVICE and DMA_BIDIRECTIONAL.**  
Answer checkpoint: They describe data flow relative to RAM. TO_DEVICE means the device reads RAM; FROM_DEVICE means the device writes RAM; BIDIRECTIONAL is for buffers genuinely used in both directions. Choose the narrow correct direction and do not let CPU and device race ownership.

**260. [Intermediate | Fundamentals] Why does dma_map_sg() return mapped_nents, while dma_unmap_sg() takes the original nents?**  
Answer checkpoint: The DMA backend may merge input scatterlist entries into fewer device-visible segments. Program descriptors using mapped_nents and sg_dma_address()/sg_dma_len(); unmap and SG sync operations use the original input count.

**261. [Intermediate | Source/API] Trace dma_map_sg() through the v7.4-rc5 generic DMA mapping layer. Which backends may handle the request?**  
Answer checkpoint: The client calls the generic DMA API with a struct device and direction. The DMA mapping layer dispatches through device DMA ops to direct mapping, IOMMU DMA mapping or SWIOTLB bounce handling as configured. The driver must use the returned DMA segments and must not branch on an assumed backend.

**262. [Advanced | Source/API] What does dmaengine_get_dma_device(chan) return, and why is it different from dmaengine_get_provider_device(chan)?**  
Answer checkpoint: The DMA-mapping helper returns the per-channel device when chan_dma_dev is set, otherwise the provider device. The provider-device helper identifies the DMA controller for channel/provider operations. Map/unmap/sync with the DMA device associated with the channel; do not blindly use chan->device->dev.

**263. [Advanced | Source/API] Why are dma_sync_single_for_cpu() and dma_wmb() not substitutes for one another?**  
Answer checkpoint: dma_sync_* transfers cache/ownership visibility for a streaming mapping on platforms requiring it. dma_wmb()/dma_rmb() order CPU accesses to device-visible descriptor memory. Coherent descriptor rings may need barriers even though they do not need streaming cache sync.

**264. [Intermediate | Debugging] A driver works on coherent x86 but corrupts receive buffers on a non-coherent ARM platform. What is your first investigation?**  
Answer checkpoint: Verify DMA_FROM_DEVICE direction, mapping lifetime, sync_for_cpu before CPU reads and sync_for_device before device reuse. Check cache-line sharing, buffer alignment and descriptor ownership barriers. Enable DMA API debugging where available and reduce to one aligned page.

**265. [Advanced | Debugging] Audio DMA works without IOMMU but faults with IOMMU enabled after runtime suspend/resume. How do you isolate it?**  
Answer checkpoint: Check the mapping device returned by dmaengine_get_dma_device(), channel IOMMU domain/requester ID, IOVA written to the descriptor, map lifetime, TLB invalidation/resume, DMA termination and runtime-PM reference balance. Capture fault address, access type and stream/requester ID; prove the engine is quiesced before unmap.

**266. [Staff | Architecture/trade-off] Design per-channel IOMMU isolation for an SoC DMA controller that feeds audio, SPI and UART clients. What device-model and teardown rules matter?**  
Answer checkpoint: Each DMA channel needing a distinct IOMMU context must have a correctly registered struct device/bus relationship before device_register(), with firmware description of real channel resources/stream IDs and balanced IOMMU probe/release notifications. Use dmaengine_get_dma_device(chan) for mapping, preserve provider-device semantics for channel discovery, and serialize channel unbind, domain removal, outstanding DMA, IRQ/callback completion and memory unmap. Do not assign dev->bus after registration; it can unbalance bus references and cause UAF. See the Lesson 14 v7 per-channel IOMMU review, which is proposal/review evidence rather than a merged feature.


## Lesson 15 — DMAengine Provider Internals, virt-dma, Cyclic DMA and ALSA PCM

Cross-link: [Lesson 15](lessons/00-foundations/lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md)

**267. [Beginner | Fundamentals] What is the responsibility split between a DMAengine provider and a client?**  
Answer checkpoint: The provider owns controller capabilities, channels, hardware descriptors, IRQ handling, residue, completion and termination. The client requests/configures a channel, maps its payload according to the DMA API, prepares/submits work and consumes callbacks/status. The DMAengine core mediates discovery and common transaction APIs.

**268. [Beginner | Fundamentals] Why are descriptor preparation, submission and issue-pending separate phases?**  
Answer checkpoint: Preparation constructs a transaction without starting it. Submit transfers descriptor ownership to the DMAengine provider/framework and assigns a cookie. Issue-pending makes submitted work eligible for hardware execution. This allows clients to queue several transactions before ringing the controller doorbell.

**269. [Intermediate | Fundamentals] How can one DMAengine transaction contain multiple hardware LLIs?**  
Answer checkpoint: A transaction is the client-visible unit identified by one descriptor/cookie and callback. The provider may split it into several hardware linked-list entries, segments or child descriptors to satisfy controller limits. The provider retires the transaction only when all required hardware work has completed or failed.

**270. [Intermediate | Fundamentals] What does residue mean for a cyclic DMA buffer?**  
Answer checkpoint: It is the number of bytes remaining in the whole cyclic buffer before wrap, not merely the remainder of the current period. At the ring boundary, the current position returns to zero and residue returns to the full buffer size. ALSA uses this to derive the PCM pointer.

**271. [Intermediate | Source/API] What state transition does vchan_issue_pending() perform, and what lock contract applies?**  
Answer checkpoint: It moves descriptors from the submitted list to the issued list and reports whether work is pending. The caller must hold the virtual channel lock. The provider then starts the next hardware descriptor if the channel is idle.

**272. [Intermediate | Source/API] What does vchan_cookie_complete() guarantee, and what must the provider establish first?**  
Answer checkpoint: With the virtual-channel lock held, it marks the transaction cookie complete, queues the descriptor for deferred callback processing and schedules the virt-dma bottom half. The provider must first establish real hardware completion and ensure device-written data/status is visible under the DMA mapping contract.

**273. [Advanced | Source/API] How should device_tx_status() handle a queued cookie and a NULL tx_state?**  
Answer checkpoint: It must report the requested cookie, not blindly inspect only the active channel descriptor. A queued but not started transaction normally has its full length as residue. The callback must tolerate tx_state == NULL, using a local temporary state if internal residue calculation still requires one, and populate caller state with dma_set_residue() when supplied.

**274. [Advanced | Debugging] ALSA playback position jumps backward at every period boundary although DMA continues. What do you inspect?**  
Answer checkpoint: Check whether the provider reports residue against the entire cyclic buffer or resets it relative to each period. Correlate buffer size, period size, residue, current DMA address, period IRQ count and callback count. A wrong whole-ring residue can make the PCM pointer appear to wrap too early and trigger false XRUN handling.

**275. [Staff | Debugging] A stream crashes after STOP/hw_free because a period callback touches freed PCM runtime state. How do you prove and fix the race?**  
Answer checkpoint: Distinguish asynchronous termination from synchronization. Stop the peripheral request source, stop descriptor fetch, mask/ack IRQs, terminate active and queued work, prevent new callbacks, synchronize IRQ/bottom-half/callback execution, then free the cyclic descriptor, buffer and substream state. Instrument callback entry/exit and teardown ordering; stress stop against period IRQs and runtime PM.

**276. [Staff | Architecture/trade-off] Design a multi-channel DMAengine provider for audio, SPI and UART. How do you balance virt-dma reuse against hardware-specific queues and residue requirements?**  
Answer checkpoint: Use virt-dma for common cookie/list/callback ownership only if its lock and lifecycle model fits the controller. Keep hardware LLP/descriptor state and controller-wide IRQ/reset handling explicit. Define lock ordering, callback context, residue granularity, per-channel isolation, cyclic period behavior and the stop/synchronize/remove sequence. Validate with queued-cookie status, error injection, callback/termination races, DMA API debug, KUnit and real peripheral loopback.



## Lesson 16 — Platform Driver Model, Device Tree/ACPI, MMIO and Probe Deferral

Cross-link: [Lesson 16](lessons/00-foundations/lesson-16-platform-driver-device-tree-acpi-mmio-probe-deferral.md)

**277. [Beginner | Fundamentals] What problem does the Linux platform bus solve, and who should enumerate a platform device?**  
Answer checkpoint: It models devices with limited bus infrastructure, common for directly addressed SoC peripherals. Firmware or platform setup enumerates the device; the driver binds later and implements probe/remove. A driver should not normally create the device it is meant to drive or guess its physical address.

**278. [Beginner | Fundamentals] What is the difference between a platform_device and a platform_driver?**  
Answer checkpoint: The device represents one enumerated hardware instance with struct device, resources and firmware-node information. The driver provides match data and callbacks. A device can remain registered across driver unbind/rebind, so device lifetime is not the same as one probe lifetime.

**279. [Intermediate | Fundamentals] Explain the platform bus match order in Linux v7.4-rc5.**  
Answer checkpoint: driver_override, OF match, ACPI match, platform_device_id table, then fallback device-name/driver-name comparison. A specific firmware match can therefore succeed even when the generated platform device name differs from the driver name.

**280. [Intermediate | Fundamentals] Why is a Device Tree binding an ABI rather than a private driver configuration file?**  
Answer checkpoint: Firmware, bootloaders and other software consume the hardware description. Compatible strings and properties must describe real hardware capabilities and stable resource relationships. Use specific compatibles, valid fallback strings and schema constraints; do not encode transient Linux implementation details.

**281. [Intermediate | Source/API] Trace of_platform_populate() to the platform driver probe callback.**  
Answer checkpoint: OF population walks available bus children, creates platform devices through of_platform_bus_create()/of_platform_device_create_pdata(), registers them with the device core, and driver attachment invokes platform_match() then platform_probe(). The platform wrapper applies OF clock defaults and attaches a PM domain before calling the driver's probe.

**282. [Intermediate | Source/API] What does devm_platform_ioremap_resource() do beyond calling ioremap()?**  
Answer checkpoint: It obtains the indexed IORESOURCE_MEM resource, reserves the region and delegates to devm_ioremap_resource() for managed mapping. It returns an __iomem token or ERR_PTR. The wrapper also allows resource flags such as IORESOURCE_MEM_NONPOSTED to select appropriate mapping behavior.

**283. [Advanced | Source/API] When should a platform driver return -EPROBE_DEFER, and how does the core retry it?**  
Answer checkpoint: Return it when a required supplier such as clock, reset, IRQ domain or power provider is not ready yet. The driver core records the device on a deferred list; successful supplier probing triggers retry work. Do not convert permanent errors or optional absence into deferral, and do not busy-wait in probe.

**284. [Advanced | Debugging] A DT-described audio controller matches its driver but remains deferred because devm_clk_get() returns -EPROBE_DEFER. How do you isolate the dependency chain?**  
Answer checkpoint: Verify the clock phandle/cell arguments and clock-names, inspect the clock provider's own probe result and parent clocks/power domains, check device-link suppliers and deferred-probe reason, and confirm the consumer propagates the error. A provider that never probes successfully cannot trigger a successful consumer retry.

**285. [Advanced | Debugging] Probe succeeds on one board, but readl() returns 0xffffffff or causes a bus fault on another board. What do you inspect before changing register code?**  
Answer checkpoint: Verify compatible specificity, translated reg/ranges, resource size and ownership, power-domain activation, clock/reset order, interconnect/firewall permissions, register offset/width/endianness and whether the block is powered. Read only a documented side-effect-free register; do not spray writes to unknown offsets.

**286. [Staff | Architecture/trade-off] Design an audio platform driver shared by Device Tree and ACPI systems with a power domain, clock/reset suppliers, IRQ, DMA and firmware-shared memory. How do you keep probe and remove correct?**  
Answer checkpoint: Use firmware match tables and common fwnode property APIs where semantics match; acquire translated resources through platform helpers; preserve -EPROBE_DEFER for unavailable suppliers; attach/resume the PM domain and sequence clock/reset according to hardware. Publish the ALSA/ASoC interface only after initialization. On remove, stop streams and peripheral requests, stop DMA, mask/ack IRQs, synchronize callbacks/firmware, unregister the subsystem, then allow devres to release mappings and power resources. Validate bind/unbind races, suspend/resume, error injection and DMA quiescence.


---

## Lesson 17 — Interrupt domains, threaded IRQs, MSI/MSI-X and teardown

Cross-link: [Lesson 17](lessons/00-foundations/lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md)

**287. [Beginner | Fundamentals] What is the difference between a hardware IRQ (hwirq) and a Linux virtual IRQ (virq)?**  
Answer checkpoint: hwirq belongs to a particular interrupt controller's numbering. An IRQ domain maps it to a Linux IRQ descriptor/virq used by generic request/free APIs. The numbers need not match.

**288. [Intermediate | Fundamentals] What is the role of an irq_domain, irq_chip and irq_desc?**  
Answer checkpoint: irq_domain maps controller/firmware interrupt specifiers and allocates IRQ resources; irq_chip implements controller operations such as mask/unmask/ack/EOI; irq_desc is the generic Linux descriptor holding state, flow handling and registered actions.

**289. [Beginner | Fundamentals] What does IRQ_WAKE_THREAD mean, and why is IRQF_ONESHOT useful?**  
Answer checkpoint: The primary hard-IRQ handler asks the IRQ core to wake thread_fn. IRQF_ONESHOT keeps the Linux IRQ line masked while the thread runs, preventing repeated delivery while a level-sensitive device cause is being serviced.

**290. [Intermediate | Fundamentals] How do MSI and MSI-X differ from legacy PCI INTx?**  
Answer checkpoint: INTx is pin-based and can be shared. MSI/MSI-X are device-generated memory-write messages. MSI-X provides independently programmable table entries and more flexible vector routing/affinity; the driver obtains Linux IRQs with pci_irq_vector().

**291. [Advanced | Source/API] Trace request_threaded_irq() registration and IRQ_WAKE_THREAD dispatch in Linux v7.4-rc5.**  
Answer checkpoint: request_threaded_irq() reaches __setup_irq() in kernel/irq/manage.c, which installs an irqaction and sets up a thread when needed. The generic event path in kernel/irq/handle.c sees IRQ_WAKE_THREAD and calls __irq_wake_thread() to wake the action's IRQ thread.

**292. [Advanced | Source/API] Why does hierarchical IRQ-domain allocation separate resource allocation from activation?**  
Answer checkpoint: __irq_domain_alloc_irqs() allocates descriptors and hardware resources; activation programs the hardware later. This allows failures during allocation to be rolled back before the interrupt is activated and preserves parent-domain relationships.

**293. [Advanced | Source/API] What is the safe allocation and release order for PCI MSI-X vectors and IRQ actions?**  
Answer checkpoint: Allocate vectors, obtain each Linux IRQ with pci_irq_vector(), then register the action. During teardown stop the device source, synchronize/free each action, and only then call pci_free_irq_vectors(). Do not free the vector mapping while an action still refers to it.

**294. [Advanced | Debugging] A shared GPIO IRQ handler reports every interrupt as handled, even when the event belongs to another device. What should be fixed?**  
Answer checkpoint: Read the device-specific pending/status bit before claiming the interrupt. Return IRQ_NONE when the source is not this device. Verify shared dev_id uniqueness and trigger/polarity compatibility.

**295. [Staff | Debugging] An audio DMA completion IRQ races stream close and the PCM runtime is freed while a callback is still pending. How do you prove teardown is safe?**  
Answer checkpoint: Stop the DMA producer and mask its device interrupt source, flush required MMIO writes, terminate/synchronize DMAengine according to its API, synchronize the IRQ/thread, cancel deferred work after all producers are quiesced, then unregister/free PCM and DMA state. IRQ synchronization alone does not stop DMA writes or firmware callbacks.

**296. [Staff | Architecture/design trade-off] Design IRQ routing for a SoC audio controller with a GIC parent, GPIO wake interrupt, DSP mailbox event and PCIe MSI-X DMA queues. How do you balance latency, affinity and lifetime?**  
Answer checkpoint: Keep controller translation in irqchip/IRQ domains and device service in consumers. Use firmware-described trigger/wake configuration, a short primary plus threaded service where sleeping is required, and MSI-X vectors aligned to queue/CPU/NUMA topology. Quiesce each producer independently, synchronize IRQ actions and callbacks, and restore controller/vector state after reset/resume. Validate edge/level, suspend wake, CPU hotplug, repeated bind/unbind and DMA/firmware races.


---

## Lesson 18 — Clocks, resets, regulators, runtime PM and system sleep

Cross-link: [Lesson 18](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md)

**297. [Beginner | Fundamentals] What is the difference between a clock's prepare reference and enable reference?**  
Answer checkpoint: Prepare may sleep and performs provider setup; enable is intended to be atomic-safe. clk_prepare_enable() composes both, and clk_disable_unprepare() reverses them. A hard IRQ must not call the sleepable prepare path.

**298. [Beginner | Fundamentals] Why can a regulator remain enabled after one consumer calls regulator_disable()?**  
Answer checkpoint: Supplies can be shared and the regulator core maintains consumer enable references and machine constraints. One consumer dropping its reference does not imply the rail can be switched off while another consumer still needs it.

**299. [Intermediate | Fundamentals] Why are shared and exclusive reset controls not interchangeable?**  
Answer checkpoint: An exclusive reset gives one consumer authority to assert/deassert according to the hardware contract. Shared reset users coordinate deassert references; one consumer must not assert a shared line while another consumer still needs the block.

**300. [Intermediate | Fundamentals] What does the runtime-PM usage counter represent, and what does it not prove?**  
Answer checkpoint: It tracks software usage references that prevent runtime suspend. It does not directly prove rails, clocks, reset or hardware state match the PM core's active/suspended status; probe must initialize status to the real hardware state.

**301. [Advanced | Source/API] Compare pm_runtime_resume_and_get() with pm_runtime_get_sync() on a failed resume.**  
Answer checkpoint: resume_and_get() increments usage only on success and undoes the increment if resume fails. get_sync() leaves the usage count incremented even on error, so the caller must balance with pm_runtime_put_noidle() on the failure path.

**302. [Advanced | Source/API] What does DEFINE_RUNTIME_DEV_PM_OPS() provide, and when should a driver avoid it?**  
Answer checkpoint: It wires runtime suspend/resume callbacks and uses pm_runtime_force_suspend()/pm_runtime_force_resume() for system sleep. Avoid it when system sleep requires a different wake, retention, firmware or context-save sequence; provide explicit system-sleep callbacks instead.

**303. [Intermediate | Source/API] Why should a runtime-gated clock normally be acquired with devm_clk_get() rather than devm_clk_get_enabled()?**  
Answer checkpoint: devm_clk_get_enabled() holds an enable reference for the bind lifetime and devres releases it on detach. If runtime suspend also disables/unprepares that reference, detach can double-balance it. Use a plain managed handle and let runtime-PM callbacks own balanced enable/disable.

**304. [Advanced | Debugging] A driver logs a clock-disable imbalance warning only after repeated runtime suspend/resume followed by unbind. How do you isolate it?**  
Answer checkpoint: Search for devm_clk_get_enabled() and explicit clk_disable_unprepare(), draw acquisition and devres LIFO release order, inspect runtime callback counts and confirm exactly one owner for each prepare/enable reference. Stress autosuspend and bind/unbind after fixing ownership.

**305. [Staff | Debugging] An audio/DSP block resumes but the first DMA period after idle is silent and the next stream start sometimes times out. What power/firmware/driver state do you inspect?**  
Answer checkpoint: Correlate runtime-PM transitions with genpd, regulator and clock state; verify actual MCLK/BCLK and PLL lock; check reset release and register context; wait for DSP/remoteproc mailbox handshake; verify DMA is restored and interrupt source unmasked. Prove no firmware callback or DMA access races suspend. An ALSA XRUN alone does not prove a PM failure.

**306. [Staff | Architecture/design trade-off] Design power sequencing for two PCIe controllers sharing a PHY/power domain, a USB controller requiring retention, and an audio/DSP consumer with a wake detector. Who owns collapse, retention and resume ordering?**  
Answer checkpoint: The shared domain/provider owns collapse voting and retention capability; consumers express dependencies through genpd, device links and resource frameworks. The audio path must stop DMA/firmware before dropping private clocks/rails, while the always-on wake source remains available. The provider must account for boot-firmware and other-master votes. Validate suspend/resume, reset, link retraining, wake IRQ and concurrent consumer transitions; do not let an individual consumer unilaterally power off a shared domain.


---

## Lesson 19 — PCI/PCIe architecture, BARs, AER and recovery

**307. [Beginner | Fundamentals] What does a PCI BDF such as 0000:5e:00.1 identify?**  
Answer checkpoint: Domain/segment 0000, bus 5e, device 00 and function 1. It identifies one PCI function within a PCI domain; it is not a Linux IRQ number or a physical address.

**308. [Beginner | Fundamentals] Why does a 64-bit memory BAR consume two BAR slots?**  
Answer checkpoint: The low BAR contains attributes and the lower address bits; the next BAR slot supplies the upper 32 address bits. The pair describes one 64-bit resource, so the next BAR index is not independent.

**309. [Intermediate | Fundamentals] What is the difference between a BAR resource address and a DMA address?**  
Answer checkpoint: A BAR describes an endpoint resource that the CPU maps for MMIO (or I/O port access). A DMA address is the device-visible address of host memory established by the DMA API and may be an IOVA. Never use a BAR address as a DMA buffer address.

**310. [Intermediate | Fundamentals] Distinguish LnkCap, LnkSta, MPS and MRRS.**  
Answer checkpoint: LnkCap advertises maximum link speed/width; LnkSta reports negotiated speed/width. MPS limits TLP payload size sent by a function; MRRS limits the requester's maximum read request size. None alone predicts application throughput.

**311. [Advanced | Source/API] Trace a DesignWare Root Complex from controller probe to endpoint function-driver probe.**  
Answer checkpoint: The host driver obtains resources and initializes the controller/iATU/MSI, starts and waits for the link, then calls pci_host_probe(). PCI core scans the root/subordinate buses, sets up functions, assigns resources, adds devices and the device model matches a pci_driver ID table before invoking its probe callback.

**312. [Advanced | Source/API] Why does a PCI driver call pci_enable_device_mem(), pci_request_regions(), dma_set_mask_and_coherent(), pci_alloc_irq_vectors() and pci_set_master()?**  
Answer checkpoint: Enable the function, claim MMIO resources, negotiate DMA addressability, allocate Linux IRQ vectors and finally enable PCI bus mastering when DMA resources/device state are ready. Every failure must unwind only resources already acquired.

**313. [Advanced | Source/API] What is the purpose of error_detected(), mmio_enabled(), slot_reset() and resume() in PCI error recovery?**  
Answer checkpoint: They let a driver quiesce/report recoverability, handle the MMIO-enabled stage, reinitialize after an upstream reset and restart normal operation. A frozen channel means normal MMIO/config access may be unsafe; callback sequence depends on severity and recovery votes.

**314. [Advanced | Debugging] An endpoint disappears after warm reset and the Root Port reports Completion Timeout AERs. What do you inspect first?**  
Answer checkpoint: Correlate Root Port and endpoint LnkCap/LnkSta, PERST#, refclk, PHY/PLL, controller power/reset, bus-number/resource state and AER/DPC status. After link-down, stop downstream config/MMIO polling; a controller-specific outbound blocker may be required. Do not treat clearing AER counters as recovery.

**315. [Staff | Debugging] NVMe behind an affected VMD reports a completion timeout even though the MSI handler ran. How do you distinguish an interrupt/DMA ordering erratum from a slow SSD?**  
Answer checkpoint: Check whether the completion queue entry is visible when the child MSI is demultiplexed, correlate the exact VMD/device IDs and erratum, inspect DMA/IOMMU and MSI routing, and compare with the documented child-configuration-read workaround. The VMD's own BAR read or a blind delay is not equivalent. Do not generalize the workaround to unaffected devices.

**316. [Staff | Architecture/design trade-off] Design recovery for a SoC PCIe Root Complex with shared PHY/power, an IOMMU, MSI-X, an NVMe endpoint and an FPGA DMA endpoint.**  
Answer checkpoint: The host-controller provider owns PHY/power/reset and link state; PCI core owns enumeration/resource/standard recovery; each function driver owns DMA queues and device quiescence. Serialize link-down containment with Root Port reset, prevent downstream accesses while link is down, stop DMA before freeing buffers, restore MPS/BAR/MSI-X/device state after reset, coordinate IOMMU/ACS and validate both endpoints across hot reset, suspend/resume and error injection. Cross-function/shared-domain ownership must be explicit.

Cross-link: [Lesson 19 — PCI/PCIe](lessons/00-foundations/lesson-19-pci-pcie-architecture-enumeration-config-bars-aer-recovery.md); [Lessons 14–18](README.md).


---

## Lesson 20 — USB 3.x, xHCI, URBs, DMA rings and teardown

**317. [Beginner | Fundamentals] Why do USB interface drivers normally bind to a usb_interface instead of owning the entire usb_device?**  
Answer checkpoint: A physical USB device can be composite and expose several independently managed functions/interfaces. The USB core owns device/configuration enumeration; interface drivers claim one interface and inspect its active alternate setting/endpoints. This permits different class/function drivers to bind to the same physical device.

**318. [Beginner | Fundamentals] Compare control, bulk, interrupt and isochronous USB transfers.**  
Answer checkpoint: Control is for setup/status and device management; bulk uses available bandwidth with retry/error handling; interrupt is periodically polled by the host for bounded-latency small data; isochronous is periodically scheduled for time-sensitive data and does not retry lost packets like bulk. An interrupt endpoint is not a direct CPU IRQ.

**319. [Intermediate | Fundamentals] What are the xHCI command, transfer and event rings, and what is a Link TRB?**  
Answer checkpoint: Command ring carries host commands, transfer rings carry endpoint TD work, and event rings carry controller-to-host completions/port events. A Link TRB connects transfer-ring segments and participates in wrap/cycle-state handling. One URB can map to multiple TRBs/TDs.

**320. [Intermediate | Fundamentals] What does the xHCI cycle bit protect against?**  
Answer checkpoint: It distinguishes entries owned by the current producer/consumer lap from stale entries left by a previous lap. The producer publishes payload fields before the ownership/control field; the consumer accepts only entries whose cycle state matches its current expected cycle.

**321. [Advanced | Source/API] Trace usb_submit_urb() through the HCD and xHCI completion path.**  
Answer checkpoint: usb_submit_urb() validates the URB/pipe and enters usb_hcd_submit_urb(); the HCD maps the transfer buffer if needed and invokes urb_enqueue(); xhci_urb_enqueue() builds TD/TRB state and rings the endpoint doorbell. The controller writes a Transfer Event TRB; xhci_irq()/event processing dispatches handle_tx_event(), resolves the TD and gives the URB back through usb_hcd_giveback_urb() to the driver's completion callback.

**322. [Advanced | Source/API] Compare usb_unlink_urb(), usb_kill_urb(), usb_poison_urb() and anchored-URB helpers.**  
Answer checkpoint: unlink requests asynchronous cancellation and completion still follows; kill waits for the callback to finish and temporarily blocks resubmission; poison kills and continues rejecting until unpoisoned. Anchors hold references and group URBs so a driver can drain/poison outstanding work. Kill/poison may sleep and cannot be called in hard IRQ context.

**323. [Advanced | Source/API] Why does usb_alloc_coherent() require the driver to retain both the CPU buffer and DMA handle, and what must be set in the URB?**  
Answer checkpoint: The CPU pointer and device-visible DMA address are different domains. Preserve the returned DMA handle, set urb->transfer_dma and URB_NO_TRANSFER_DMA_MAP when using the pre-mapped coherent buffer, and release with usb_free_coherent() using the same device/size/handle only after the URB and callback are idle. Do not derive DMA addresses from CPU pointers.

**324. [Advanced | Debugging] A USB interface disconnects while an URB completion callback is about to resubmit. Unbind hangs in usb_kill_urb(). What do you inspect and how do you prove teardown is safe?**  
Answer checkpoint: Inspect task stacks, URB status/anchor state, xHCI command/transfer traces, Stop/Reset Endpoint and Set TR Dequeue timeouts, endpoint state flags and controller liveness. Serialize the disconnected/resubmit gate, stop new I/O, drain/poison anchored URBs from sleepable context, wait for callbacks/work, and only then free transfer buffers/context. Do not assume unlink return means completion has finished.

**325. [Staff | Debugging] USB Audio works after cold boot but crackles after S4; xHCI reports periodic endpoint bandwidth errors. How do you isolate the issue?**  
Answer checkpoint: Inspect each isochronous packet status/actual_length, URB queue depth and completion latency, active alternate setting, endpoint interval/packet geometry, ALSA period/XRUN timing and xHCI resume state. Check whether root-hub/TT bandwidth accounting was cleared/rebuilt after S4; correlate with the xHCI bandwidth cleanup fix. Also inspect runtime-PM, PHY/clock and firmware state. Do not label every packet miss a bulk retry or assume one ALSA period equals one USB packet.

**326. [Staff | Architecture/design trade-off] Design a low-latency USB Audio/DSP stream with multiple isochronous URBs, ALSA periods, runtime PM and firmware IPC. How do you choose queue depth and teardown ownership?**  
Answer checkpoint: Derive packet size/interval from the active endpoint descriptor and sample format; queue enough URBs to cover scheduling and completion jitter without adding excessive latency. Keep per-packet accounting separate from ALSA period accounting. The USB interface driver owns URB/context lifetime, HCD owns xHCI rings, DMA API owns mapping/coherency, and DSP firmware owns only buffers explicitly shared/handshaken. Stop new submissions, stop/ack firmware DMA, drain URBs/callbacks, synchronize deferred work, then free buffers and release PM/clock/PHY references. Validate disconnect, suspend/resume, XRUN, endpoint halt and repeated bind/unbind.

Cross-link: [Lesson 20 — USB 3.x, xHCI and URB lifecycle](lessons/00-foundations/lesson-20-usb3-xhci-urbs-endpoints-dma-rings-runtime-pm-teardown.md); [Lessons 14–19](README.md).


## I2C/SMBus adapter and client drivers (Lessons 21)

**327. [Beginner | Fundamentals] Why are SDA and SCL open-drain, and what determines their rise time?**  
Answer checkpoint: Devices pull low or release the line; pull-ups create the high level. Pull-up resistance and total bus capacitance determine rise time. Check sink-current limits, voltage domains, level shifting and timing before changing pull-ups.

**328. [Beginner | Fundamentals] What is the difference between STOP and repeated START, and why does a register read commonly need a repeated START?**  
Answer checkpoint: STOP releases the bus; repeated START begins another address phase without releasing it. A register-index write followed by a read is commonly one combined transfer so the target retains its internal register pointer and other masters do not interleave between calls.

**329. [Beginner | Fundamentals] Why does Linux store a 7-bit I2C address such as 0x1a rather than the on-wire bytes 0x34/0x35?**  
Answer checkpoint: The R/W bit is transferred separately as the eighth bit after the seven address bits. Linux APIs and Device Tree use the unshifted 7-bit address; 0x34/0x35 are the write/read address bytes on the wire.

**330. [Intermediate | Fundamentals] Explain the difference between an I2C adapter driver and an I2C client driver.**  
Answer checkpoint: Adapter driver controls the controller, registers struct i2c_adapter and implements algorithm/capability/quirks. Client driver binds to a peripheral struct i2c_client and uses raw I2C/SMBus/regmap APIs. DT/ACPI enumerates both controller and child peripheral; a mux may create child adapters.

**331. [Intermediate | Source/API] What does i2c_transfer() return, and how must a client handle a positive short count?**  
Answer checkpoint: Negative errno indicates failure; non-negative return is the number of messages completed. For a two-message combined read, success requires exactly 2. A positive 1 is incomplete and should be converted to an appropriate error such as -EIO by the client helper.

**332. [Advanced | Source/API] Why must an adapter's functionality mask and i2c_adapter_quirks match the actual controller?**  
Answer checkpoint: The core uses I2C_FUNC_* to decide which protocol calls are legal and quirks to reject unsupported message counts, lengths, combined transfers or repeated-START patterns. Over-advertising causes unsupported operations to reach hardware; under-advertising blocks valid clients. Never silently rewrite a transaction.

**333. [Advanced | Source/API] Trace an SMBus byte-data read when the adapter has no native SMBus callback.**  
Answer checkpoint: i2c_smbus_read_byte_data() enters SMBus core, which validates and locks the adapter, then emulates the defined SMBus protocol using I2C messages and the adapter xfer callback. Native smbus_xfer is used when provided. Return convention differs from i2c_transfer(): SMBus helper returns value/zero/negative errno according to operation.

**334. [Advanced | Debugging] A codec at 7-bit address 0x1a returns -ENXIO even though a logic analyzer shows activity. What do you inspect?**  
Answer checkpoint: Verify the actual address byte and ACK phase, do not shift the DT reg value; inspect target rails/reset, pinmux, pull-up rail, level shifter, adapter/segment/mux selection, SCL timing and clock/power state. Distinguish address NACK from data NACK and do not infer a target ACK from START alone.

**335. [Staff | Debugging] An I2C adapter uses DMAengine and a per-channel IOMMU domain. Reads intermittently fault during unbind. How do you isolate it?**  
Answer checkpoint: Confirm DMA mapping uses dmaengine_get_dma_device(chan), not the provider device by assumption. Check I2C_M_DMA_SAFE/bounce buffer ownership, map/unmap device and direction, DMA termination/synchronization, controller STOP completion, callback lifetime, channel release after adapter/client removal, and IOMMU fault IOVA/stream ID. Inject timeout after DMA start and late probe failure; prove no unmap/free occurs before DMA is idle.

**336. [Staff | Architecture/design trade-off] Design a camera-control I2C adapter for a SoC with a DMA-capable controller, IOMMU-backed DMAengine channels, an I2C mux and GMSL remote sensors. What must the architecture specify?**  
Answer checkpoint: Define adapter/mux topology and lock hierarchy; 7/10-bit capabilities and combined-message quirks; SCL stretch/timing and timeout budget; PIO/DMA threshold and per-channel mapping device; bus-recovery ownership and multi-master assumptions; runtime-PM/reset ordering; error/retry policy; and probe-failure/remove sequence. Validate sensor init, remote link loss, repeated START, clock stretching, DMA timeout, suspend/resume and repeated bind/unbind.

Cross-link: [Lesson 21 — I2C/SMBus adapter/client drivers](lessons/00-foundations/lesson-21-i2c-smbus-adapter-client-controller-dma-recovery.md); [Lessons 14–20](README.md).


## Lesson 22 — SPI controller/peripheral, SPI-MEM, DMA and lifetime (Questions 337–346)

**337. [Beginner | Fundamentals] What are the four basic SPI signals, and why is SPI commonly described as full duplex?**  
Answer checkpoint: SCK is the controller clock, MOSI is controller-to-target data, MISO is target-to-controller data and CS selects a target. Both shift directions operate on clock edges; a protocol may ignore one direction, but the electrical shift is commonly full duplex. Unlike I2C, SPI has no universal address/ACK phase.

**338. [Beginner | Fundamentals] Explain CPOL and CPHA and derive the sampling edge for all four SPI modes.**  
Answer checkpoint: CPOL selects idle clock level; CPHA selects leading versus trailing sampling edge. Mode 0 samples rising, mode 1 falling, mode 2 falling and mode 3 rising. The leading edge is the first transition away from idle. Confirm first-bit setup relative to CS.

**339. [Intermediate | Fundamentals] What is the difference between an SPI message and an SPI transfer?**  
Answer checkpoint: A message is an atomic sequence of transfers that cannot be interleaved by another bus message. Each transfer describes one segment's buffers, byte length, speed, word size, lane width and delay/CS behavior. Multiple transfers allow command/address/data phases to retain CS continuity.

**340. [Intermediate | Fundamentals] How many Linux buffer bytes represent five 4-bit SPI words? Why?**  
Answer checkpoint: Five bytes. Linux SPI buffers store each sub-byte word in a separate byte; the controller packs those words into its FIFO/register format. A 12-bit word occupies two storage bytes. Do not conflate protocol width, storage bytes, FIFO packing and DMA length.

**341. [Intermediate | Source/API] Trace spi_sync() from a peripheral driver to controller completion.**  
Answer checkpoint: The core validates the message, takes the bus lock for synchronous operation, uses a fast path or queues the message, the controller message pump obtains runtime PM/prepares hardware and maps DMA if needed, then invokes transfer_one()/transfer_one_message. Completion updates status/actual_length, invokes the message callback/wakes the synchronous waiter and releases resources/PM according to the core lifecycle.

**342. [Advanced | Source/API] What must a controller do when transfer_one() returns 1?**  
Answer checkpoint: It has started asynchronous work. The IRQ/DMA completion path must report errors in the transfer state and call spi_finalize_current_transfer() exactly once after the hardware transfer is complete. The generic core then proceeds to the next segment and eventually finalizes the message. A custom transfer_one_message() instead owns whole-message sequencing and must finalize the message itself.

**343. [Advanced | Source/API] How does spi_mem_exec_op() select a controller-native operation versus generic SPI transfers?**  
Answer checkpoint: It validates the operation and controller/target capabilities, tries mem_ops->exec_op when present and applicable, and otherwise constructs a generic spi_message containing command, address, dummy and data transfers. adjust_op_size bounds the operation to controller/FIFO/message limits. SPI-NOR uses this abstraction to share flash protocol logic across controllers.

**344. [Advanced | Debugging] A Qualcomm GENI controller times out on short 4-bit transfers but works at 8 bits. What source-level quantities do you compare?**  
Answer checkpoint: Compare bits_per_word, spi_bpw_to_bytes(), transfer.len, protocol word count, FIFO packing vectors, FIFO words per entry, residual accounting and DMA selection. Linux stores each 4-bit word in one byte; do not count two protocol words per buffer byte. Reproduce with a known loopback target and compare PIO/DMA, then inspect the controller packing registers and CS state.

**345. [Staff | Debugging] SPI DMA works with an identity-mapped channel but faults when per-channel IOMMU domains are enabled, sometimes only during failed-message cleanup. How do you debug it?**  
Answer checkpoint: Record TX/RX channel identity and dmaengine_get_dma_device(chan); prove map and unmap use the same device, direction and scatterlist state. Inject failure after TX map but before RX map; verify only successful mappings unwind. Ensure DMA completion/termination/synchronization precedes unmap/free, inspect IOVA/stream ID and check no direct chan->device->dev assumption remains.

**346. [Staff | Architecture/design trade-off] Design one SPI controller for a high-rate ADC, an audio codec control port and a boot SPI-NOR flash. How do you choose PIO/DMA, queue policy and SPI-MEM support?**  
Answer checkpoint: Define per-target CS/mode/speed/word size and timing; keep codec register messages short and atomic; use measured FIFO/PIO/DMA thresholds for sustained ADC transfers; map full-duplex TX/RX with the correct per-channel DMA device; specify queue latency/fairness and CS continuity; implement SPI-MEM native exec_op/dirmap only where hardware supports the exact flash protocol; coordinate clock/interconnect/runtime PM; and prove timeout, DMA partial failure, flash page boundary, reset and unregister behavior. Compare latency, throughput, power and complexity with reproducible measurements.

Cross-link: [Lesson 22 — SPI controller/peripheral and SPI-MEM](lessons/00-foundations/lesson-22-spi-controller-peripheral-spi-mem-dma-chip-select-modes-runtime-pm.md); [Lessons 14–21](README.md).


## Lesson 23 — I3C architecture, DAA, CCCs, IBI, Hot-Join and HDR (Questions 347–356)

**347. [Beginner | Fundamentals] What is the difference between a PID and an I3C dynamic address?**  
Answer checkpoint: PID is the Target's 48-bit Provisioned ID used during discovery/arbitration and to identify the device. The dynamic address is a 7-bit bus address assigned by the active Controller and can change after RSTDAA, reset, re-enumeration or DAA. Never persist a dynamic address as immutable device identity.

**348. [Beginner | Fundamentals] What is a Common Command Code, and how do broadcast and direct CCCs differ?**  
Answer checkpoint: CCCs occupy a protocol-defined namespace separate from the Target's private register protocol. Broadcast CCCs use the broadcast address and affect all applicable Targets (for example RSTDAA, ENTDAA, ENEC, DISEC); direct CCCs address one Target. A client register read is not automatically a CCC.

**349. [Intermediate | Fundamentals] Outline DAA and explain why Linux tracks address-slot ownership.**  
Answer checkpoint: Establish bus mode/timing, reset stale dynamic addresses as required, disable events during setup, reserve firmware-requested addresses, use a known static address for SETDASA where possible, then ENTDAA remaining Targets through PID arbitration. Linux must avoid reserved addresses and addresses occupied by legacy I2C or other I3C devices; duplicate PID and assigned-address conflicts must be reported rather than silently aliased.

**350. [Intermediate | Fundamentals] How do IBI and Hot-Join differ?**  
Answer checkpoint: IBI is an event request from an already-addressed Target that advertises IBI capability in BCR and may provide an MDB/payload. Hot-Join is a special request from a Target without a dynamic address; it causes the Controller to queue DAA work. Neither should run a full sleepable bus-management sequence in hard IRQ context.

**351. [Intermediate | Source/API] Trace i3c_master_register() through initial bus setup. Why must bus_init() call i3c_master_set_info()?**  
Answer checkpoint: Core validates controller ops, parses firmware nodes and I2C LVRs, derives bus mode, allocates work, runs i3c_master_bus_init(), invokes controller bus_init(), performs reset/event/address setup and DAA, then registers I3C children and the I2C adapter. The core rejects a controller that fails to publish its own device/capability information because identity and capability state would be incomplete.

**352. [Advanced | Source/API] Explain the IBI request/enable/disable/free lifecycle and the purpose of preallocated slots.**  
Answer checkpoint: request_ibi() allocates bounded slots/payloads and asks the controller to reserve hardware resources; enable_ibi() enables protocol/controller event delivery under PM/locking; IRQ/ring code queues a slot to the core workqueue; the client handler consumes payload; disable_ibi() disables new events and waits for pending callbacks; free_ibi() releases software/hardware state only when no callback or controller lookup can reference it. Preallocation avoids unbounded sleeping allocation in IRQ context.

**353. [Advanced | Source/API] Why must HDR support be the intersection of controller, bus and Target capabilities?**  
Answer checkpoint: Controller hdr_cap alone is insufficient. The bus mode can prohibit HDR (notably mixed-slow/limited buses with legacy I2C devices lacking the required spike filter), and the Target must advertise HDR capability in BCR and GETHDRCAP. v7.4-rc5 uses the same intersection for reported supported modes and transfer validation.

**354. [Advanced | Debugging] An I3C Target does not appear after boot on a mixed I2C/I3C bus. What do you inspect?**  
Answer checkpoint: Verify controller probe/resources/IRQ and bus_init/i3c_master_set_info; inspect I2C LVR and selected bus mode; confirm RSTDAA/DISEC/ENTDAA completion; check PID uniqueness, static address, assigned-address collisions and I2C address slots; inspect BCR/DCR/PID response, controller DAT/ring state and core device-registration work. Capture SDA/SCL and validate the Device Tree binding on hardware.

**355. [Staff | Debugging] MIPI I3C HCI corrupts a short read only for lengths not divisible by four, and the issue reproduces with the IOMMU disabled. What is the likely cause and validation plan?**  
Answer checkpoint: The controller writes full DWORDs, so a 1–3-byte tail can overwrite beyond the requested destination. This is a controller transfer-width issue, not an IOMMU issue. Use a bounce buffer for all such reads, copy back only requested bytes, and test lengths 1–9 with IOMMU on/off, SLUB redzones/KASAN, mapping/unmapping and failure injection. Also test suspend with pending IBI: stop RUN/STOP, poll RING_STATUS_RUNNING, synchronize IRQ, drain IBI ring, then disable ring.

**356. [Staff | Architecture/design trade-off] Design an SoC I3C subsystem for sensors, a PMIC, an I3C hub and DSP management. What belongs on I3C and what belongs on other links?**  
Answer checkpoint: Use I3C for discovery, configuration, low/medium-rate control/status and wake events where Target BCR/IBI support allows. Keep bulk firmware transfer on shared memory/DMA or an appropriate high-bandwidth transport; use mailbox/RPMsg for DSP command/response; keep audio sample data on I2S/TDM/SoundWire/HDA/USB rather than treating I3C as an audio streaming bus. Define mixed-bus LVR/electrical constraints, PID/address allocation, CCC support, IBI slot budgets, Hot-Join policy, hub parent/child lock/address ownership, HDR intersection, DMA/IOMMU mapping, runtime-PM/wakeup, recovery and teardown. Validate with bus captures, stress, suspend/resume, IBI bursts, hub removal and fault injection.

Cross-link: [Lesson 23 — I3C architecture and controller/client drivers](lessons/00-foundations/lesson-23-i3c-architecture-daa-ccc-ibi-hotjoin-hdr-controller-target-drivers.md); [Lessons 14–22](README.md).


## Lesson 24 — ALSA PCM and ASoC audio pipeline (Questions 357–366)

**357. [Beginner | Fundamentals] What is the difference between a PCM sample, frame, period and buffer?**  
Answer checkpoint: A sample is one channel's value at one instant; a frame contains one sample for each active channel; a period is a group of frames after which the PCM core is notified; the buffer is the ring containing one or more periods. ALSA PCM period and buffer parameters are expressed in frames, with helper APIs converting to bytes.

**358. [Beginner | Fundamentals] What responsibilities belong to the CPU DAI, codec DAI, machine driver and PCM platform component?**  
Answer checkpoint: CPU DAI configures the SoC digital audio port; codec DAI configures the codec digital interface; the machine/card driver connects board-specific CPU/codec components and describes clocks/routes; the PCM/platform component moves samples between system memory and a peripheral FIFO, often using DMAengine. A DSP may add FE/BE routing and firmware IPC.

**359. [Intermediate | Fundamentals] Why are ALSA period size and total buffer size different latency controls?**  
Answer checkpoint: Period duration is period_frames / sample_rate and determines the nominal notification granularity. Buffer duration is buffer_frames / sample_rate and bounds queued/available audio. Smaller periods can reduce notification granularity but increase interrupt/callback load; a larger buffer can absorb scheduling jitter but increases buffering latency. Neither value alone guarantees end-to-end acoustic latency.

**360. [Intermediate | Fundamentals] Why can a PCM stream be RUNNING while the speaker remains silent?**  
Answer checkpoint: PCM state proves the ALSA stream state, not the complete analog path. Check DAPM widget/route activation, codec mute and mixer controls, supplies, PLL/MCLK, CPU/codec DAI format, BCLK/LRCLK, DSP route/firmware and board amplifier enable.

**361. [Intermediate | Source/API] Trace the generic DMAengine PCM START-to-period-completion path.**  
Answer checkpoint: hw_params derives DMA slave configuration from PCM format and DAI DMA data; START prepares a cyclic descriptor over runtime DMA buffer/period bytes, installs callback, submits and issues pending. The callback advances the period position and calls snd_pcm_period_elapsed(). The PCM core updates runtime state and wakes userspace. The pointer callback may query dmaengine_tx_status() and residue.

**362. [Advanced | Source/API] How do physical sample width, frame bytes, BCLK and DMA bus width relate?**  
Answer checkpoint: Frame bytes equal channels times physical storage bytes per sample. BCLK is sample_rate times TDM slot count times slot width, not necessarily channels times significant bits. DMA bus width must match the FIFO/register access contract and controller packing; S24_LE commonly uses a 32-bit container while S24_3LE is packed to 3 bytes.

**363. [Advanced | Source/API] Why does ALSA need a buffer-access gate around read/write and hw_params/hw_free?**  
Answer checkpoint: hw_params/hw_free can replace runtime buffer/channel metadata. A concurrent read/write or ioctl using the old channel count against a newly allocated layout can cause inconsistent access or out-of-bounds indexing. The gate serializes buffer users with parameter/lifetime changes; linked substreams also require consistent lock ordering.

**364. [Advanced | Debugging] Playback works in S16_LE but produces noise or an XRUN in S24_LE. What is your debug sequence?**  
Answer checkpoint: Compare significant versus physical width, interleaved frame bytes, TDM slot width/count, DAI format and masks, FIFO packing, DMA source/destination width, maxburst, alignment and residue. Capture BCLK/LRCLK/SDATA, compare PIO and DMA if supported, inspect PCM hw_params/status and determine whether the error is data packing, clocking, FIFO starvation or pointer accounting.

**365. [Staff | Debugging] ASoC repeated hw_params followed by failed BE setup causes an ASRC context leak; a later close leaves a stale pointer. How do you prove and fix ownership?**  
Answer checkpoint: Enumerate every allocation/acquisition point and every failure edge. Associate the ASRC pair/context and DMA channels with one stream owner; release an old owned context before reacquisition or make repeated configuration idempotent; ensure failed hw_params followed by hw_free only releases resources actually owned; clear pointers after release; synchronize DMA callbacks before freeing. Test repeated hw_params, every partial failure, concurrent streams, close/reopen and runtime resume under KASAN/lockdep where available.

**366. [Staff | Architecture/design trade-off] Design a SoC audio path with stereo headset, eight-channel TDM amplifier, DMIC capture and DSP front-end PCMs. How do you partition the drivers and validate reliability?**  
Answer checkpoint: Use CPU DAI drivers for I2S/TDM/PDM ports, codec drivers for codec DAIs/controls/DAPM, a machine/card driver for board wiring/clock mastership, DMAengine PCM for memory/FIFO movement and DSP/ASoC FE-BE topology for processing/routing. Specify per-link rate/slot/channel constraints, DMA channels and IOMMU mapping device, period/buffer geometry, BCLK/MCLK, interconnect bandwidth and power dependencies. Validate DAPM paths, DMA residue, period cadence, XRUN recovery, suspend/resume, repeated hw_params, firmware restart, channel mapping, concurrent streams and teardown races. Compare latency, CPU/IRQ cost, power and throughput using measurements rather than assumed values.

Cross-link: [Lesson 24 — ALSA PCM and ASoC audio pipeline](lessons/00-foundations/lesson-24-alsa-pcm-asoc-dmaengine-dapm-xrun-tracing-teardown.md); [Lessons 14–18 and 20–23](README.md).

## Lesson 25 — SoundWire architecture, enumeration, bandwidth, bank switching and audio integration (Questions 367–376)

**367. [Beginner | Fundamentals] How does SoundWire differ from I2S when several audio peripherals share one link?**  
Answer checkpoint: SoundWire is a clocked two-wire multi-drop bus that carries control and scheduled audio payloads on the same link, with Manager-controlled frames, addressable Peripherals, ports and optional data lanes. I2S is normally a point-to-point synchronous audio interface with dedicated bit-clock/frame-sync and data lines; codec register control is usually on a separate bus. Do not describe SoundWire as merely I2S with fewer pins.

**368. [Beginner | Fundamentals] What are the Linux SoundWire Master, Manager, Peripheral and Slave objects?**  
Answer checkpoint: The hardware controller/Manager drives clock and bus scheduling. Linux represents its bus through struct sdw_bus and a Master device/controller driver. Each enumerated Peripheral is exposed as a Linux sdw_slave device and binds to an sdw_driver. The core owns common protocol and stream bookkeeping; controller and Peripheral drivers own hardware-specific register/port behavior.

**369. [Intermediate | Fundamentals] Explain CONFIGURED, PREPARED, ENABLED, DISABLED, DEPREPARED and RELEASED SoundWire stream states.**  
Answer checkpoint: CONFIGURED has Master/Peripheral runtimes and ports attached; PREPARED has bus/port/transport parameters programmed and the alternate bank switched; ENABLED has channels active; DISABLED has channels stopped but configuration retained; DEPREPARED releases the stream's bandwidth/port preparation; RELEASED follows removal of the Master/Peripheral runtimes. Check the legal transitions in the pinned v7.4-rc5 stream.c; do not equate these with ALSA PCM states.

**370. [Intermediate | Fundamentals] Why does SoundWire use banked registers and an inactive-bank update?**  
Answer checkpoint: Port and transport configuration can be written to the inactive register bank while existing streams continue on the current bank. A synchronized BankSwitch applies the new configuration at a defined boundary. Multi-link systems require coordinated pre/post-bank callbacks and synchronization; software must not restore stale bank state if hardware has already switched.

**371. [Intermediate | Source/API] Trace Peripheral enumeration from sdw_bus_master_add() to sdw_driver probe().**  
Answer checkpoint: The controller initializes Master properties/ops and registers the bus. The core creates firmware-described Peripheral objects; the controller reports PING/Slave status; the core reads six DEVID bytes at the enumeration address, decodes the 48-bit ID, matches firmware, assigns/programs a device number, observes attachment at that number, initializes the Peripheral, reads properties and registers the sdw_slave device. Driver matching then invokes probe. Separate an enumeration failure from an ID-table/firmware-match failure.

**372. [Advanced | Source/API] What do sdw_stream_add_master() and sdw_stream_add_slave() allocate, and how do port channel masks affect the runtime?**  
Answer checkpoint: They create/find Master and Peripheral runtimes for a stream, allocate port runtimes, record stream configuration (rate, channels, bps, direction/type) and associate each port number/channel mask. Multi-link streams require bus multi_link support and compatible Master runtimes. The channel mask affects payload bandwidth, port width and transport/slot allocation; it is not just a codec channel label.

**373. [Advanced | Source/API] Explain how the v7.4-rc5 generic bandwidth allocator derives frame and port parameters.**  
Answer checkpoint: It accumulates bus payload bandwidth, chooses a supported clock frequency/gear, derives a supported row/column frame shape, groups runtimes by rate/lane, calculates full_bw from curr_dr_freq / rate and rounds required hwidth up from frame columns times per-frame payload bits divided by full_bw. Lane 0 reserves the control column; secondary lanes have separate capacity and require a valid lane map connected to all Peripherals. The allocator then derives transport fields such as sample interval, block offset and HSTART/HSTOP. Raw sample payload alone is not the admission test.

**374. [Advanced | Debugging] A multi-link stream fails while preparing the second link; a later stream then reports insufficient bandwidth although the failed stream is gone. What do you inspect?**  
Answer checkpoint: Snapshot bus->params and lane_used_bandwidth for every link before prepare. Trace compute_params prepare/deprepare context, selected Master runtime, current stream state (including DEPREPARED re-prepare), every port runtime lane and every failure edge before/after do_bank_switch(). Verify all software reservations are rolled back and stale lanes cleared. Preserve curr_bank/next_bank if hardware may already have switched. Compare with the November 12 v3 review series; it is proposed, not v7.4-rc5 behavior.

**375. [Staff | Debugging] A Qualcomm SoundWire codec intermittently disappears or one speaker side is silent after runtime clock stop. How do you distinguish an IRQ race from a frame-generator stop race?**  
Answer checkpoint: Correlate ClockStopNow completion, threaded IRQ status-clear/CLK_STOP_FINISHED accesses, disable_irq()/enable_irq() ordering, hclk gating, frame-generator/link status, Peripheral attachment, parity/bus-clash/AUTO_ENUM_FAILED logs and the first post-resume bank/port transactions. The merged 6c067677 fix disables the IRQ before clock gating; a separate November 29 proposal adds a delay/poll for frame-generator stop on a reported v3.1.0 platform. Do not treat the latter as merged or generalize its single-platform result.

**376. [Staff | Architecture/design trade-off] Design a multi-link SoundWire audio path with a codec, two amplifiers, DSP/ALH/PDI and runtime PM. How do you allocate bandwidth and guarantee safe recovery?**  
Answer checkpoint: Define link/Peripheral identity, DAI/port/channel topology, sample-rate/format constraints, lane maps, frame/clock capabilities and multi-link synchronization. Separate PCM/DMA or DSP sample movement from SoundWire control transactions and bus-port scheduling. Allocate stream runtimes and aggregate per-link/per-lane payload, program inactive banks, synchronize the switch and validate all active streams. Define bus_lock/msg_lock/SHIM lock order, DSP IPC and PDI ownership, IRQ/clock-stop sequencing, device links and resume ordering. On partial failure restore every software reservation, clear stale lane assignments, preserve observed bank state and quiesce callbacks before removal. Validate concurrent streams, failed second-link prepare, bank-switch timeout, DSP restart, clock-stop/resume, repeated hw_params and physical bus/PCM captures.

Cross-link: [Lesson 25 — SoundWire architecture, enumeration, bandwidth, bank switching and audio integration](lessons/00-foundations/lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md); [Lessons 14–18 and 24](README.md).



## Lesson 26 — Intel HDA controller, codec verbs, CORB/RIRB, BDL and DMA (Questions 377–386)

**377. [Beginner | Fundamentals] What is the difference between CORB, RIRB and BDL?**  
Answer checkpoint: CORB is the controller-consumed codec command ring; RIRB is the controller-produced codec response ring; BDL is the table of DMA segments for one PCM stream. CORB/RIRB are control-plane rings; BDL describes sample data movement.

**378. [Beginner | Fundamentals] Distinguish codec address (CAD), node ID (NID), stream tag and ALSA substream number.**  
Answer checkpoint: CAD identifies a codec on the link; NID identifies a node inside that codec; stream tag associates a controller stream with a codec converter; ALSA substream is a software PCM instance. They are separate namespaces and must not be substituted.

**379. [Intermediate | Fundamentals] Why can the codec enumerate and answer verbs while playback remains silent?**  
Answer checkpoint: Codec control connectivity does not prove PCM DMA or routing. Check stream RUN, BDL, LPIB/position, stream tag, converter format/stream ID, DAPM/pin route, mute/amplifier and external power.

**380. [Intermediate | Fundamentals] Why must significant sample bits be distinguished from physical storage width?**  
Answer checkpoint: S24_LE generally uses a 32-bit container while S24_3LE uses packed 3-byte samples. Frame bytes and DMA memory layout use physical storage width; HDA link format/converter encoding follows the supported HDA sample-size/rate/channel rules. Validate controller packing and codec format together.

**381. [Intermediate | Source/API] Trace a synchronous codec verb from the bus API through CORB to its RIRB response.**  
Answer checkpoint: The caller builds a command for CAD/NID/verb/payload; bus serialization protects command submission; the controller writes the CORB entry and advances its producer pointer; hardware consumes it; RIRB interrupt/poll handling drains response entries, distinguishes unsolicited responses, matches the solicited result and wakes the waiter. Timeout and ring/codec errors must propagate.

**382. [Advanced | Source/API] What must a driver prove before freeing a BDL and PCM DMA buffer?**  
Answer checkpoint: Stop the stream descriptor using the controller-defined sequence; wait for the hardware idle/stop condition; mask/ack relevant interrupt sources; synchronize IRQ and deferred work/callbacks; ensure no further DMA fetch or period callback can reference the memory; then release tag, BDL and PCM buffer in ownership order. Clearing RUN alone is not proof of quiescence.

**383. [Advanced | Source/API] Explain how stream tag and SDnFMT connect the controller descriptor to the codec converter.**  
Answer checkpoint: Allocate a valid nonzero tag, program it in the controller stream descriptor and codec converter stream/channel field, and program matching stream format. SDnFMT encodes HDA-defined rate base/multiplier/divisor, sample-size code and channel count; use pinned HDA definitions/helpers rather than shifting ALSA enums.

**384. [Advanced | Debugging] A codec responds to verbs and LPIB advances, but playback is silent. What is your evidence-driven sequence?**  
Answer checkpoint: Confirm controller RUN and BDL base/length/IOC; inspect LPIB/position movement and DMA address/mask; verify tag and SDnFMT; read codec converter stream ID/format; trace widget power, selectors, pin control, amp mute and board amplifier supply. Capture link clocks/data where available. Do not infer an analog-path fault from PCM state alone.

**385. [Staff | Debugging] A controller removal hangs intermittently after a codec unsolicited response races with PCM close. How do you root-cause it?**  
Answer checkpoint: Build a lifetime graph for codec, bus, unsolicited worker, RIRB IRQ, PCM substream, stream descriptor, BDL and controller. Stop new verbs/PCM triggers; disable event sources; synchronize IRQ; cancel/flush work; stop hardware streams and wait idle; release codec references and stream resources only after all asynchronous users are drained. Use lockdep/KASAN/KCSAN and fault-inject each teardown boundary; verify lock order between verb, PCM, controller and PM paths.

**386. [Staff | Architecture/design trade-off] Design an HDA controller integration for playback/capture, jack wake, DSP offload and runtime PM. What state belongs in the controller, codec and machine layers?**  
Answer checkpoint: Controller owns BAR/registers, CORB/RIRB, stream descriptors, BDL/DMA, IRQ and controller PM/context; codec driver owns CAD/NID topology, verbs, converter, pin/amp controls, unsolicited events and codec power; board/machine policy owns routing/quirks and external amplifier/clock dependencies; DSP offload owns firmware/IPC and its buffers separately. Define tag/descriptor allocation, DMA masks, period/residue semantics, wake policy, context loss and resume re-sync. Validate simultaneous streams, codec event bursts, XRUN, suspend with jack wake, DSP restart, partial probe failure and repeated unbind under sanitizers/lockdep and physical pin capture.

Cross-link: [Lesson 26 — HDA controller, codec verbs, CORB/RIRB, BDL and DMA](lessons/00-foundations/lesson-26-hda-architecture-controller-codec-verbs-corb-rirb-bdl-dma.md); [Lessons 14–25](README.md).


## Lesson 27 — DSP firmware, remoteproc, RPMsg, mailbox, shared memory and SCMI (Questions 387–396)

**387. [Beginner | Fundamentals] What problem does remoteproc solve, and why is a DSP not simply another Linux CPU?**  
Answer checkpoint: remoteproc standardizes lifecycle operations such as firmware loading, power-on/off and crash handling across platform-specific remote processors. The DSP may run separate firmware/RTOS with its own address map, scheduling, locks and memory ownership; Linux SMP assumptions do not apply.

**388. [Beginner | Fundamentals] Distinguish remoteproc, RPMsg, virtio vrings and mailbox.**  
Answer checkpoint: remoteproc manages processor lifecycle/resources; RPMsg is a message bus/channel API; virtio vrings carry descriptors/buffers for compatible transports; mailbox/doorbell usually notifies the peer that shared state changed. They are layers, not synonyms.

**389. [Intermediate | Fundamentals] Why is shared memory not automatically coherent or safe?**  
Answer checkpoint: AP and DSP may have different caches, IOMMU mappings and address views. Explicit ownership transitions, DMA/cache synchronization, barriers, bounds checks and memory isolation are required. A notification interrupt does not flush caches.

**390. [Intermediate | Fundamentals] Why is SCMI not interchangeable with a private DSP RPMsg protocol?**  
Answer checkpoint: SCMI defines standardized system-control protocols such as clock, power, performance and sensor operations; RPMsg provides a channel-oriented messaging bus. SCMI has its own protocol/transport separation and must be used through the relevant provider/framework.

**391. [Advanced | Source/API] Explain the difference between rproc_boot()/rproc_shutdown() and rproc_get_by_phandle()/rproc_put().**  
Answer checkpoint: boot/shutdown balance remote power-use references; get/put balance the remoteproc object reference. A handle can remain valid after a power reference is dropped. Do not substitute one pair for the other.

**392. [Advanced | Source/API] Trace an RPMsg request from a client driver to the remote and back.**  
Answer checkpoint: client endpoint submits through RPMsg core, virtio transport obtains a TX buffer/descriptor, publishes ring state with required ordering and kicks the remote; remote consumes and returns buffers; RX notification causes virtqueue processing and address dispatch to the endpoint callback. Validate length, sequence and epoch before queueing expensive work.

**393. [Advanced | Source/API] What must a remoteproc platform driver validate before exposing firmware resource-table carveouts and vrings?**  
Answer checkpoint: ELF machine/class/segments/entry point; device-address translation; carveout bounds and alignment; resource-table version/length; vring alignment/count/size/notify IDs; reserved-memory ownership; DMA/IOMMU mapping and cache attributes. Reject overflow, overlap and unauthorized regions.

**394. [Advanced | Debugging] ALSA reports a DSP stream started, but no samples arrive and RPMsg START received an acknowledgement. How do you isolate the failure?**  
Answer checkpoint: correlate firmware boot epoch and stream state, FE/BE negotiation, DMA descriptors/periods/pointers, shared-buffer ownership and IOMMU faults, DAI/SAI/TDM/SoundWire/HDA clocks/slots, DSP route and codec power. Control acknowledgement alone proves neither DMA progress nor physical output.

**395. [Staff | Debugging] DSP crashes while an RPMsg request is outstanding and PCM playback is active. How do you prevent a stale response from completing a new stream after reboot?**  
Answer checkpoint: stop new submissions, advance a boot/session epoch, fail outstanding transactions, quiesce PCM/DMA/DAI, drain IRQ/work/callbacks, preserve crash evidence, reset and reload firmware, re-negotiate capabilities/channels, then reinitialize streams. Match responses by both sequence and epoch; do not blindly retry non-idempotent commands.

**396. [Staff | Architecture/design trade-off] Design a secure, recoverable DSP audio architecture using remoteproc, RPMsg, mailbox, shared memory, IOMMU and SCMI.**  
Answer checkpoint: separate lifecycle, control, notification and sample-data planes. Use remoteproc for firmware/power lifecycle, RPMsg for bounded versioned control/events, mailbox for notification, shared/DMA memory for explicitly owned buffers, IOMMU/firewall for isolation and SCMI/CCF/genpd for standardized system resources. Specify sequence/epoch, idempotency, timeouts, cache maintenance, lock order, crash policy, PCM recovery and teardown. Validate firmware/resource tables, ring exhaustion, delayed/lost notifications, reset during active DMA, suspend/resume and malformed remote messages.

Cross-link: [Lesson 27 — DSP firmware and IPC](lessons/00-foundations/lesson-27-dsp-firmware-remoteproc-rpmsg-mailbox-shared-memory-scmi-audio-offload.md); [Lessons 14–26](README.md).


## Lesson 28 — Networking, net_device, NAPI, SKB, DMA rings, PHY/phylink and XDP (Questions 397–406)

**397. [Beginner | Fundamentals] What is the role of struct net_device?**  
Answer checkpoint: Interface identity, operations, features, queues and state exposed to networking core; private hardware rings live in driver-private storage.

**398. [Beginner | Fundamentals] Why does Linux use NAPI?**  
Answer checkpoint: Interrupt notification plus bounded polling avoids interrupt-per-packet overhead and prevents unbounded hard-IRQ packet processing.

**399. [Intermediate | Fundamentals] Explain SKB linear data, headroom and fragments.**  
Answer checkpoint: Linear area holds initial headers/data; headroom permits prepend; fragments carry non-linear payload. Map every DMA segment correctly.

**400. [Intermediate | Fundamentals] Distinguish MAC, PCS, PHY and MDIO.**  
Answer checkpoint: MAC frame datapath; PCS coding/sub-layer; PHY line-side/link negotiation; MDIO management access, not packet transport.

**401. [Advanced | Source/API] What must ndo_start_xmit guarantee for NETDEV_TX_OK and NETDEV_TX_BUSY?**  
Answer checkpoint: OK means driver consumed/owns SKB; BUSY means it did not consume or partially publish it and stack retains ownership.

**402. [Advanced | Source/API] Explain NAPI budget and returning budget.**  
Answer checkpoint: Process no more than budget RX work units. Return budget when work may remain; complete NAPI only when drained, then re-enable interrupts using a race-safe device sequence.

**403. [Advanced | Source/API] Explain TX descriptor DMA publication ordering.**  
Answer checkpoint: Map with correct DMA device/direction; fill fields; use required ordering (commonly dma_wmb before ownership bit); ring doorbell. Completion establishes visibility before CPU consumes status/data.

**404. [Advanced | Debugging] RX counters rise but packets never reach tcpdump/application. What do you inspect?**  
Answer checkpoint: RX ownership and indices, DMA/IOMMU faults, NAPI schedule/poll, length/checksum validation, XDP action/redirect, GRO and stack drop counters.

**405. [Staff | Debugging] PCIe NIC hangs during AER recovery with NAPI and TX completion active. Prevent UAF and DMA-after-unmap.**  
Answer checkpoint: Stop new submissions; mask/synchronize IRQ; disable/drain NAPI; quiesce/reset DMA and prove idle; reclaim/unmap descriptors; drain work/timers; only then free rings. Reinitialize vectors and IOMMU mappings after recovery.

**406. [Staff | Architecture/design] Design a multiqueue 25-GbE SoC NIC with RSS, native XDP, optional AF_XDP, IOMMU and runtime PM.**  
Answer checkpoint: Balance queue count, CPU/IRQ affinity, RSS table, ring depth, NAPI budget/coalescing and latency. Define page/buffer ownership, DMA/IOMMU mapping, offload feature truth, AF_XDP zero-copy prerequisites, MAC/PCS/PHY clocks, interconnect votes, reset epochs and safe teardown. Validate ring exhaustion, memory pressure, link flap, IOMMU fault, suspend and active-traffic removal.

Cross-link: [Lesson 28 — Linux networking](lessons/00-foundations/lesson-28-linux-networking-net-device-napi-skb-dma-rings-phy-phylink-rss-xdp.md); Lessons 14, 17–20 and 27.


## Lesson 29 — VFS and filesystem engineering (Questions 407–416)

**407. [Beginner | Fundamentals] Distinguish inode, dentry, path and struct file.**  
Answer checkpoint: inode represents filesystem object metadata; dentry caches a name-to-inode relationship; path combines mount+dentry; struct file is an open file description with operations/position/private state. An inode is not a pathname.

**408. [Beginner | Fundamentals] What is a negative dentry and why is it useful?**  
Answer checkpoint: a cached name lookup that found no inode. It avoids repeated filesystem lookup for absent names; filesystem revalidation/invalidation rules still apply.

**409. [Intermediate | Fundamentals] What is the page cache and what does a folio represent?**  
Answer checkpoint: shared cached file data indexed through an inode address_space. A folio is a page-cache unit that may cover one or more base pages; do not assume one folio always equals PAGE_SIZE.

**410. [Intermediate | Fundamentals] Why does successful write() not necessarily mean durable storage?**  
Answer checkpoint: buffered write may only dirty page-cache folios. fsync/fdatasync and filesystem/device flush/FUA semantics are needed for persistence; namespace durability after create/rename may require directory fsync.

**411. [Advanced | Source/API] Trace openat() through VFS to filesystem operations.**  
Answer checkpoint: syscall openat/openat2 → do_sys_openat2/do_filp_open → path_openat/namei lookup → permission/mount/symlink handling → filesystem lookup/create and dentry/inode acquisition → file allocation/f_op->open → fd installation. Exact helper factoring is release-dependent.

**412. [Advanced | Source/API] Explain buffered read_iter versus direct I/O and mmap fault paths.**  
Answer checkpoint: buffered read commonly uses page-cache/filemap helpers and read_folio/readahead on miss; direct I/O uses filesystem/block direct-I/O paths and alignment constraints; mmap faults resolve file-backed VMAs through address_space and may populate PTEs. They are not interchangeable cache paths.

**413. [Advanced | Source/API] What must a filesystem implement or preserve when using address_space_operations and writeback?**  
Answer checkpoint: correct folio indexing/locking, dirty accounting, writepages mapping, redirty handling, writeback completion/error propagation and invalidation rules. Never clear a newer dirty event when completing older I/O.

**414. [Advanced | Debugging] An application reads back its buffered write correctly, but data disappears after power loss. What do you inspect?**  
Answer checkpoint: write vs fsync/fdatasync result, directory fsync after create/rename, filesystem journal/ordering, block flush/FUA propagation, volatile device write cache and power-loss guarantees. Cache visibility is not persistence.

**415. [Staff | Debugging] Unmount of a filesystem backed by a hot-removable PCIe NVMe device hangs or races device removal. How do you debug safely?**  
Answer checkpoint: inspect mount namespace references, cwd/root/open files, bind mounts, active writers, freeze and writeback, filesystem workers, outstanding bios/requests and NVMe reset/removal ordering. Stop new I/O, fail/complete outstanding requests correctly, preserve writeback errors, drain callbacks/work and release private state only after references and I/O are quiesced. Never force-free live inode/mapping/request state.

**416. [Staff | Architecture/design] Design a crash-consistent filesystem/storage stack for a removable NVMe device with buffered I/O, mmap, direct I/O and suspend.**  
Answer checkpoint: define inode/dentry/mount/file lifetimes, page-cache/direct-I/O coherency, write ordering and journal/CoW transaction boundaries, fsync and directory durability, block flush/FUA propagation, queue timeout/reset behavior, runtime/system PM, surprise removal and error reporting. Validate power-cut points, delayed writeback errors, dirty folios, GUP pins, concurrent rename/unlink, namespace references and device removal with fault injection.

Cross-link: [Lesson 29 — VFS and filesystem engineering](lessons/00-foundations/lesson-29-vfs-filesystem-inode-dentry-page-cache-writeback-mount-namespaces.md); [Lesson 30 — Block layer and blk-mq](lessons/00-foundations/lesson-30-block-layer-blk-mq-bio-request-nvme-dma-flush-fua.md).


## Lesson 30 — Block layer and blk-mq (Questions 417–426)

**417. [Beginner | Fundamentals] Distinguish bio, bio_vec and request.** Answer: bio describes block I/O; bio_vec describes a page/folio-backed segment; request is the dispatch/scheduling unit and may aggregate bios.

**418. [Beginner | Fundamentals] What does blk-mq hardware context represent?** Answer: software state representing a hardware dispatch queue with queue mapping/tag state; it is not necessarily the physical ring memory.

**419. [Intermediate | Fundamentals] Why can mapped DMA SG count differ from bio_vec count?** Answer: DMA mapping can merge adjacent segments or split for device/IOMMU constraints; program using the mapped count returned by the DMA API.

**420. [Intermediate | Fundamentals] Explain flush versus FUA.** Answer: flush orders earlier writes to nonvolatile media; FUA requests durability for a particular write where supported. Filesystem ordering and device power-loss guarantees still matter.

**421. [Advanced | Source/API] What is the ownership meaning of BLK_STS_RESOURCE from queue_rq()?** Answer: temporary resource shortage/backpressure, not completed I/O error; return according to blk-mq contract without retaining invalid request ownership.

**422. [Advanced | Source/API] How should a driver build DMA mappings from request payload?** Answer: build SG, map with correct device/direction, program using returned mapped count/lengths, unmap exactly once after completion or proven quiescence.

**423. [Advanced | Source/API] Why must queue limits match PRP/SGL construction capacity?** Answer: upper layers trust max sectors/segments/boundaries; over-advertising can overrun descriptor memory. Account for first-page offset and chain-pointer slots.

**424. [Advanced | Debugging] NVMe reset races namespace removal and KASAN reports UAF in blk_mq_run_hw_queues. What do you inspect?** Answer: tag-set queue membership, quiesce_lock coverage, hctx lifetime, RCU scope, reset/unquiesce and namespace-removal interleaving. RCU retaining request_queue does not retain nested hctx state.

**425. [Staff | Debugging] IOMMU reports an out-of-bounds DMA write near the end of a large request. How do you isolate it?** Answer: compare request size, first DMA/page offset, mapped SG count, PRP1 coverage, PRP-list data slots versus chain pointer, max transfer, DMA mask and IOVA size. Reproduce aligned and unaligned starts.

**426. [Staff | Architecture/design] Design safe PCIe NVMe AER recovery while requests, IRQ completions, reset work and namespace removal race.** Answer: stop submissions; freeze/quiesce; mask/synchronize IRQ/poll; establish single-completion ownership; stop/reset bus mastering and prove DMA idle; complete outstanding requests; unmap/free; remove namespace/tag-set under matching synchronization; release controller last. Validate PREEMPT_RT, IOMMU faults and surprise removal.

Cross-link: Lesson 30 block layer and blk-mq; Lessons 19, 20 and 29.


## Lesson 31 — NVMe advanced host, target and fabrics (Questions 427–436)

**427. [Beginner | Fundamentals] What changes between NVMe PCIe and NVMe/TCP?**  
Answer: NVMe command semantics remain, but transport setup, data movement, completion and recovery differ. TCP is not simply PCIe commands tunneled unchanged.

**428. [Beginner | Fundamentals] Distinguish NVMe host, target and transport.**  
Answer: Host initiates commands and exposes namespaces; target exports namespaces and services commands; transport carries commands/data/completions (PCIe, TCP, RDMA, FC).

**429. [Intermediate | Fundamentals] What does ANA communicate?**  
Answer: Asymmetric namespace accessibility/optimization per path. It is distinct from transport connectivity and does not guarantee a path is healthy or usable.

**430. [Intermediate | Fundamentals] Why is Fabrics Connect success insufficient to prove I/O readiness?**  
Answer: I/O queues must be created, controller identified, namespaces discovered/attached, ANA evaluated and security policy satisfied before block I/O.

**431. [Advanced | Source/API] Trace NVMe host request from blk-mq to completion.**  
Answer: queue dispatch → command/CID allocation → payload DMA mapping or transport data setup → SQ/capsule submission → doorbell/send → CQE/response → CID/status validation → unmap → blk-mq completion. Exact callbacks vary by transport.

**432. [Advanced | Source/API] How do PRP/SGL descriptor limits affect advertised queue limits?**  
Answer: Account for initial offset, PRP1 coverage, data entries, chain-pointer slots, list-page allocation, segment boundaries and controller limits. Upper layers must not submit requests the driver cannot describe safely.

**433. [Advanced | Source/API] Distinguish TLS, DH-HMAC-CHAP and target ACLs.**  
Answer: TLS protects/authenticates transport peers according to certificate policy; DH-HMAC-CHAP authenticates the NVMe host/controller using configured secrets; ACL/host NQN authorization controls subsystem access. None replaces the others.

**434. [Advanced | Debugging] TCP is connected but no namespace appears. What do you inspect?**  
Answer: Fabrics Connect response, controller state, Identify, namespace attachment/NSID, target subsystem/ACL, ANA state and host scan logs. Separate socket connectivity from NVMe readiness.

**435. [Staff | Debugging] After reset, a late completion arrives with a CID already reused. How do you prevent completing the wrong request?**  
Answer: Prove old queue/transport is quiesced before reuse, synchronize IRQ/poll/callback paths, drain old completions, maintain queue/controller generation where appropriate and ensure one completion owner. CID alone is not a lifetime proof across queue recreation.

**436. [Staff | Architecture/design] Design secure NVMe-oF multipath recovery across TCP and RDMA with target removal and secret rotation.**  
Answer: Separate controller/path/namespace state; stop submissions and quiesce queues; drain transport callbacks and outstanding requests; refresh ANA; recreate queue/association; re-authenticate without downgrade; enforce host ACLs; protect/rotate secrets; release target backend only after all references/requests drain. Validate loss, duplicate/delayed completions, partial connect, TLS/auth failure, ANA transitions, target removal and reconnect races.

Cross-links: [Lesson 30 — block layer/blk-mq](lessons/00-foundations/lesson-30-block-layer-blk-mq-bio-request-nvme-dma-flush-fua.md), [Lesson 31 — NVMe fabrics](lessons/00-foundations/lesson-31-nvme-advanced-host-target-fabrics.md), [driver lifecycle capstone](DRIVER-ENGINEERING-TRACK.md).


## Lesson 32 — DRM/KMS graphics and GPU driver engineering (Questions 437–446)

**437. [Beginner | Fundamentals] Distinguish DRM device, KMS objects and a framebuffer.**  
Answer: `drm_device` represents the device; planes/CRTCs/connectors describe display pipeline objects; framebuffer describes pixel format/layout and references backing storage rather than allocating it.

**438. [Beginner | Fundamentals] What is the purpose of atomic modesetting TEST_ONLY?**  
Answer: validate a proposed complete state without programming hardware, exposing impossible format/routing/clock/bandwidth combinations before commit.

**439. [Intermediate | Fundamentals] GEM versus TTM: what problem does each address?**  
Answer: GEM is common buffer-object infrastructure/handle model; TTM adds placement, resource management and eviction for drivers with complex memory domains. Neither should be confused with framebuffer metadata.

**440. [Intermediate | Fundamentals] What does a dma_fence communicate, and what does it not guarantee by itself?**  
Answer: asynchronous completion/dependency; it does not itself perform DMA cache maintenance or guarantee compatible mappings across devices.

**441. [Advanced | Source/API] Walk through an atomic commit from ioctl to hardware latch.**  
Answer: build atomic state, lock/duplicate objects, run driver atomic_check, prepare resources, commit tail modeset/plane/bridge operations, arm/latch hardware, signal completion/event and release old state only after safe fetch completion.

**442. [Advanced | Source/API] Why can importing one dma-buf into GPU and display produce different DMA addresses?**  
Answer: each attachment maps for a different device and IOMMU domain; SG layout/IOVA can differ. Use the attachment's mapped SG table and obey each device's DMA contract.

**443. [Advanced | Source/API] When is an old framebuffer safe to unpin after a nonblocking commit?**  
Answer: only after hardware can no longer fetch it and the relevant commit/fence/vblank completion has established that boundary; ioctl return is not proof of scanout completion.

**444. [Advanced | Debugging] Atomic commit succeeds but display is black. What evidence do you collect?**  
Answer: TEST_ONLY result, connector/bridge state, plane format/modifier/pitch/offset, clock/PLL and interconnect votes, power-domain state, IOMMU faults, register programming and vblank/IRQ activity.

**445. [Staff | Debugging] Camera→GPU→display shows intermittent corruption on a non-coherent SoC. How do you isolate it?**  
Answer: trace producer and consumer fences, per-device dma-buf attachment mappings, cache synchronization, format/modifier and stride, BO pin lifetime, scanout latch timing, IOMMU faults and runtime-PM transitions. Reproduce with controlled fences and known patterns.

**446. [Staff | Architecture/design] Design atomic modesetting for two CRTCs sharing a PLL and AXI bandwidth budget, including unplug/reset.**  
Answer: validate cross-CRTC constraints in atomic_check; reserve shared clock/interconnect resources transactionally; order prepare/enable/disable; use nonblocking commit workers without sleeping under inappropriate locks; retain framebuffer/BO references until hardware completion; on unplug stop new commits, quiesce scanout/jobs, synchronize IRQs/work, resolve fences/events and release resources after references drain.

Cross-links: [Lesson 32 — DRM/KMS](lessons/00-foundations/lesson-32-drm-kms-graphics-gpu-driver-engineering.md), [Lesson 14 — DMA/IOMMU](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md), [Lesson 18 — Power management](lessons/00-foundations/lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md), [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 33 — Virtualization, virtio, VFIO, IOMMU and SR-IOV (Questions 447–456)

**447. [Beginner | Fundamentals] Why is KVM not a complete virtual-machine monitor?**  
Answer checkpoint: KVM provides kernel APIs and hardware-assisted vCPU execution; the VMM constructs the machine, firmware, device models, memory policy, I/O backends and lifecycle.

**448. [Beginner | Fundamentals] Distinguish a virtio descriptor, available ring and used ring.**  
Answer checkpoint: Descriptor describes a buffer/chain; available ring publishes guest-owned work to backend; used ring returns completed buffers and lengths. Ownership transfers at publication/completion boundaries.

**449. [Intermediate | Fundamentals] What is an IOMMU group and why may it contain multiple PCI functions?**  
Answer checkpoint: It is the minimum isolation/assignment unit exposed by platform topology and IOMMU/ACS capabilities. Shared upstream paths or functions can prevent independent DMA isolation.

**450. [Intermediate | Fundamentals] Does SR-IOV guarantee that each VF can be reset and migrated independently?**  
Answer checkpoint: No. VFs may share PF firmware, power, queues, reset domains and internal state. Migration requires device-specific state save/restore and compatible destination support.

**451. [Advanced | Source/API] Trace the essential KVM userspace lifecycle from VM creation to vCPU execution.**  
Answer checkpoint: Open /dev/kvm, query API/capabilities, KVM_CREATE_VM, register memory, KVM_CREATE_VCPU, mmap kvm_run, configure architecture/interrupt state, loop KVM_RUN and handle exits in VMM. Details are architecture-specific.

**452. [Advanced | Source/API] Explain virtqueue publication ordering and completion reclamation.**  
Answer checkpoint: Populate descriptors and payload mappings, publish available entry/index using virtio-defined ordering, notify if event suppression requires it, observe used entry with matching barriers, validate ID/length, unmap and reclaim exactly once.

**453. [Advanced | Source/API] What is the difference between legacy VFIO group/container and device-cdev/iommufd models?**  
Answer checkpoint: Both provide device access with IOMMU-managed DMA; the older interface groups devices and attaches a container, while the newer cdev binds an individual VFIO device to an iommufd-managed IO address space. Do not mix ioctl sequences across interfaces.

**454. [Advanced | Debugging] A guest driver reports DMA timeout after VFIO assignment. What do you inspect?**  
Answer checkpoint: Device binding/group viability, IOMMU domain and IOVA permissions, guest memory registration, device DMA mask, bus mastering, interrupt remapping/MSI-X, reset state, descriptor publication and IOMMU/AER logs. Correlate guest and host traces.

**455. [Staff | Debugging] During VM shutdown, an IOMMU fault appears after guest memory has been unmapped. How do you find the race?**  
Answer checkpoint: Prove submissions stopped, synchronize IRQs, stop/reset the device and prove DMA idle, drain vhost/work/completions, then invalidate IOTLB/unmap and release pinned pages. Check stale descriptors, posted writes, reset guarantees and mapping reuse.

**456. [Staff | Architecture/design] Design a safely assignable and recoverable SR-IOV NIC VF for a guest with live migration requirements.**  
Answer checkpoint: Define PF/VF ownership, isolation/ACS/IOMMU group, queue and interrupt partitioning, reset/error domains, firmware state, migration save/restore, destination compatibility and rollback. If the device cannot export complete state, use virtio/paravirtual fallback rather than promise migration.

Cross-links: [Lesson 33 — Virtualization](lessons/00-foundations/lesson-33-virtualization-kvm-virtio-vfio-iommu-sriov.md); Lessons 14, 17, 19, 20, 30–32; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 34 — Rust for Linux: ownership, pinning, FFI and driver engineering (Questions 457–466)

**457. [Beginner | Fundamentals] What problem does Rust ownership solve in kernel code?**  
Answer checkpoint: It statically tracks who owns a value and when it may be dropped, reducing double-free/use-after-free and aliasing errors. It does not prove hardware quiescence, locking or abstraction correctness.

**458. [Beginner | Fundamentals] Distinguish generated bindings from safe kernel abstractions.**  
Answer checkpoint: Bindings expose C declarations/ABI; abstractions encapsulate unsafe operations and establish ownership, lifetime, synchronization and error contracts for safe callers.

**459. [Intermediate | Fundamentals] What does Pin guarantee, and what does it not guarantee?**  
Answer checkpoint: It prevents moving a !Unpin value through the pinned pointer under the pin contract. It does not keep the object alive, serialize access, keep hardware powered or stop DMA.

**460. [Intermediate | Fundamentals] Why are Result and RAII useful for driver probe failure paths?**  
Answer checkpoint: Result makes failure explicit; owned wrappers unwind resources. Drop context/order must still be legal and must not free resources before asynchronous users stop.

**461. [Advanced | Source/API] Explain bindings → abstractions → leaf-driver layering and where a missing API should be added.**  
Answer checkpoint: Bindgen/C helpers expose declarations, rust/kernel wraps them with sound abstractions, leaf drivers consume those APIs. Add and review a subsystem abstraction with a real user rather than bypassing it with raw bindings.

**462. [Advanced | Source/API] When is pin-init required for driver state?**  
Answer checkpoint: When initialization must occur at a stable final address, e.g. embedded intrusive nodes or registered callback state. It prevents a post-initialization move; it is not lifetime or synchronization.

**463. [Advanced | Source/API] What must a Rust wrapper document when C retains a callback pointer?**  
Answer checkpoint: Ownership, callback contexts, concurrency, reentrancy, pointer stability, unregister semantics, in-flight callback drain, error behavior and final release conditions.

**464. [Advanced | Debugging] KASAN reports callback use-after-free after remove. How do you approach it?**  
Answer checkpoint: Trace registration/unregister; identify callback sources and contexts; stop new events; synchronize IRQs and drain work/callbacks; verify reference ownership before releasing pinned state.

**465. [Staff | Debugging] A pinned Rust DMA ring is freed after timeout but the endpoint later writes to the old IOVA. What failed?**  
Answer checkpoint: Pin was mistaken for device quiescence. Timeout does not prove DMA stopped. Stop submissions, mask/synchronize interrupts, reset/stop device, establish DMA-idle guarantee, then unmap/free; quarantine if no safe proof exists.

**466. [Staff | Architecture/design] Should a mature C driver be rewritten in Rust to improve safety?**  
Answer checkpoint: Not automatically. Compare supported abstractions, safety benefit, maintainer capacity, duplicate-driver policy, hardware coverage and long-term maintenance. Prefer focused Rust users where an in-tree user justifies the abstraction.

Cross-links: [Lesson 34](lessons/00-foundations/lesson-34-rust-for-linux-ownership-pinning-drivers-ffi.md), Lessons 5–8, 14, 18, 20, 27 and 33; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 35 — Linux security architecture (Questions 467–476)

**467. [Beginner | Fundamentals] Distinguish DAC, capabilities, namespaces, LSM and seccomp.**  
Answer checkpoint: DAC checks object ownership/mode; capabilities grant specific privileged authority in a user-namespace context; namespaces scope resource views/ownership; LSM applies security policy at hooks; seccomp filters syscall invocations. They are complementary.

**468. [Beginner | Fundamentals] Why is UID 0 in a child user namespace not host root?**  
Answer checkpoint: UID mappings and capability authority are scoped to that user namespace. Operations on host-owned objects may require authority in the owning/initial namespace and object-specific permission.

**469. [Intermediate | Fundamentals] What are permitted, effective, inheritable, bounding and ambient capability sets?**  
Answer checkpoint: Permitted is the ceiling a thread may make effective; effective is currently used; inheritable participates in exec propagation; bounding limits capabilities gained across exec; ambient preserves selected capabilities across eligible exec transitions.

**470. [Intermediate | Fundamentals] Why can seccomp not safely validate an ioctl's pointed-to structure?**  
Answer checkpoint: Filters see syscall metadata and raw argument values, not safe general dereferences of mutable userspace pointers. The kernel ioctl path must copy and validate the structure, including sizes, offsets and state.

**471. [Advanced | Source/API] Explain prepare_creds(), commit_creds() and abort_creds().**  
Answer checkpoint: Prepare a private credential copy, update it before publication, then commit atomically; abort releases an uncommitted object. Published credentials are not mutated in place; readers rely on reference/RCU lifetime rules.

**472. [Advanced | Source/API] How does a subsystem reach an LSM policy decision?**  
Answer checkpoint: The operation invokes a security_* wrapper at a defined hook site; the LSM framework dispatches configured hooks and propagates hook-specific results. Inspect the actual caller and hook placement; not every operation follows one universal ordering.

**473. [Advanced | Source/API] What must a driver validate after seccomp permits ioctl?**  
Answer checkpoint: Command, ABI version, structure size, reserved fields, pointers copied safely, integer overflow, offsets, alignment, enum ranges, object ownership, device state, capability/LSM authorization and firmware/DMA bounds.

**474. [Advanced | Debugging] A container's ioctl returns EPERM although it works on the host. How do you isolate the cause?**  
Answer checkpoint: Check UID/GID maps, capability sets and target user namespace, device node/mount visibility, device-cgroup policy, seccomp action, LSM audit records and driver-specific checks. Do not grant broad CAP_SYS_ADMIN as a first response.

**475. [Staff | Debugging] A DSP firmware accepts an out-of-range address supplied through a container-visible ioctl. What boundary failed?**  
Answer checkpoint: Driver delegated authority to firmware without validating caller-owned offsets/handles and permitted DMA reach. Validate and copy the ioctl payload, translate kernel-owned handles, constrain firmware windows, enforce IOMMU/firewall isolation and audit malformed messages.

**476. [Staff | Architecture/design] Design revocable authorization for a privileged device fd passed into a container.**  
Answer checkpoint: Specify open-time versus per-operation checks, target user namespace, object ownership, LSM policy and revocation semantics. Use a narrow delegated handle or broker if appropriate; define behavior for already-running operations and policy changes, then test concurrent close/reset/revoke.

Cross-links: Lesson 35 security architecture; Lessons 5, 7, 14, 16–18, 27, 33–34; driver lifecycle track.


## Lesson 36 — eBPF architecture, verifier, BTF, CO-RE and observability (Questions 477–486)

**477. [Beginner | Fundamentals] What is the difference between a BPF program type and an attach type?**  
Answer checkpoint: Program type defines context and allowed operations/helpers; attach type identifies the hook/attachment contract. Compatibility is constrained by kernel support and target hook.

**478. [Beginner | Fundamentals] What does the eBPF verifier check?**  
Answer checkpoint: It performs abstract execution/state analysis for pointer types, bounds, stack initialization, control flow, helper arguments and reference lifetimes. It does not prove semantic correctness or policy intent.

**479. [Intermediate | Fundamentals] Explain BTF and CO-RE.**  
Answer checkpoint: BTF describes types; CO-RE relocation metadata lets a loader adapt field/type accesses to target BTF. It does not make internal fields stable ABI or guarantee semantic compatibility.

**480. [Intermediate | Fundamentals] Compare a per-CPU map with a shared hash map.**  
Answer checkpoint: Per-CPU maps reduce cross-CPU contention and allow local updates, but consume more memory and require aggregation; shared maps centralize state but need synchronization/atomic update design.

**481. [Advanced | Source/API] Trace an ELF CO-RE object from libbpf open through load and attach.**  
Answer checkpoint: Open ELF, configure maps, resolve target BTF relocations, create maps/load program via bpf() syscall, verifier/JIT path, then attach and retain link FD/pin. Cleanup links before dependent state is released.

**482. [Advanced | Source/API] Why can a verifier reject a program that appears bounds-checked to a human?**  
Answer checkpoint: Abstract state may not prove pointer provenance/range across paths, nullability, loop bounds, initialized stack or reference release. Inspect the verifier log and reduce the control-flow/state complexity.

**483. [Advanced | Source/API] When would you choose a tracepoint over fentry or kprobe?**  
Answer checkpoint: Prefer tracepoint when its named event contract supplies sufficient data and compatibility matters. fentry can reduce overhead with BTF/trampoline support; kprobe is flexible but more coupled to internal symbols and can be fragile.

**484. [Advanced | Debugging] A CO-RE program fails to load on an older distribution kernel. What do you inspect?**  
Answer checkpoint: Kernel BTF, field/type relocations, program/helper/kfunc availability, attach target, config, libbpf/clang compatibility and verifier log. Add feature probing and a fallback rather than assuming relocation solves all differences.

**485. [Staff | Debugging] Your DMA trace loses the events immediately before a device reset. How do you investigate?**  
Answer checkpoint: Count ring reservation failures and consumer lag, add per-CPU loss counters and low-volume aggregates, reduce event rate/size, correlate queue generation and reset epoch, and measure instrumentation overhead. Do not infer no event means no completion.

**486. [Staff | Architecture/design] Design production observability for high-rate ALSA/DMA without perturbing timing or exposing PCM data.**  
Answer checkpoint: Prefer existing tracepoints where adequate, aggregate latency/counters in per-CPU maps, sample detailed anomaly records into a bounded ring buffer, include stable device/queue/epoch IDs, count loss, redact payloads, and A/B measure overhead. Define detach and consumer shutdown lifetime.

Cross-links: [Lesson 36 — eBPF](lessons/00-foundations/lesson-36-ebpf-verifier-btf-core-maps-tracing.md); Lessons 14, 17, 19, 20, 27, 33 and 35; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 37 — eBPF networking, XDP, redirect and AF_XDP (Questions 487–496)

**487. [Beginner | Fundamentals] Compare XDP_SKB, XDP_DRV and XDP_HW.**  
Answer: generic runs after skb creation; native runs in driver RX before skb; offload runs a supported subset in NIC with device-specific constraints.

**488. [Beginner | Fundamentals] What ownership transition does XDP_REDIRECT represent?**  
Answer: driver hands frame to redirect target; it cannot recycle/reuse until ownership returns.

**489. [Intermediate | Fundamentals] Name the four AF_XDP rings.**  
Answer: FILL gives frames to kernel for RX; RX publishes received descriptors; TX posts frames; COMPLETION returns transmitted frames.

**490. [Intermediate | Fundamentals] Why are AF_XDP rings SPSC?**  
Answer: each assumes one producer and consumer; multiple threads need external serialization and each frame has one active owner.

**491. [Advanced | Source/API] Explain redirect sequence and flush point.**  
Answer: driver invokes xdp_do_redirect() then xdp_do_flush() before napi_complete_done(), completing bulk queues in required NAPI/RCU context.

**492. [Advanced | Source/API] What must driver do on XDP_PASS?**  
Answer: build skb safely, preserve supported metadata, transfer ownership once and not prematurely recycle buffer.

**493. [Advanced | Source/API] How does XSKMAP constrain AF_XDP redirect?**  
Answer: socket must match ingress device and queue; populated but incompatible entry is invalid and drops.

**494. [Advanced | Debugging] AF_XDP corruption only with shared UMEM—what inspect?**  
Answer: duplicate frame publication across FILL/TX or FILL rings, SPSC violations, descriptor bounds/headroom and missing serialization.

**495. [Staff | Debugging] Packets vanish during NIC reset despite normal XDP counters. How investigate?**  
Answer: correlate queue generation/descriptors/DMA; stop submissions, sync IRQ/NAPI, prove DMA idle, drain ownership and inspect FILL/redirect errors. Trace absence proves nothing about DMA.

**496. [Staff | Architecture/design] Design high-rate capture without zero-copy or multi-buffer.**  
Answer: compare copy AF_XDP, native XDP+cpumap, RSS/hardware filters and DPDK; quantify p99, CPU, drops, NUMA, operations and fallback.

Cross-links: Lessons 14, 17, 19, 20, 28, 33, 35–36; DRIVER-ENGINEERING-TRACK.md.


## Lesson 38 — sched_ext and programmable scheduling (Questions 497–506)

**497. [Beginner | Fundamentals] What does sched_ext make programmable?**  
Answer: Scheduling policy callbacks via BPF struct_ops; core scheduler still controls task execution and safety invariants.

**498. [Beginner | Fundamentals] What is a dispatch queue (DSQ)?**  
Answer: A scheduler-managed queue that bridges BPF placement decisions and core per-CPU execution queues.

**499. [Intermediate | Fundamentals] Is select_cpu() an unconditional CPU assignment?**  
Answer: No. It is a hint validated against affinity and CPU state; final execution is decided by core scheduling.

**500. [Intermediate | Fundamentals] Why does sched_ext need a fallback path?**  
Answer: A policy may abort, stall runnable tasks or be unloaded; the core restores fair scheduling to preserve system progress.

**501. [Advanced | Source/API] When can enqueue() be skipped after select_cpu()?**  
Answer: When select_cpu() directly inserts the task into the selected local DSQ; callback ordering must not be assumed for every wakeup.

**502. [Advanced | Source/API] Why implement cgroup callbacks in a BPF scheduler?**  
Answer: The policy must explicitly account for CPU weight/bandwidth changes if it intends to preserve operator-visible cgroup semantics.

**503. [Advanced | Source/API] What is the distinction between global and local DSQs?**  
Answer: Global queue enables shared work-conserving dispatch but may contend; local queues reduce dispatch locality cost but can strand work or imbalance CPUs.

**504. [Staff | Debugging] Audio period deadline misses appear only under sched_ext plus CPU saturation. What evidence do you gather?**  
Answer: Correlate sched_wakeup/sched_switch, period deadlines, IRQ affinity, CPU migrations, cgroup weights, frequency/capacity, cache/NUMA and tail latency. Compare fair scheduler and sched_ext with identical workload and instrumentation.

**505. [Staff | Debugging] Scheduler aborts during CPU hotplug. How isolate it?**  
Answer: Capture sched_ext dump/exit reason, CPU online transitions, DSQ offline/fallback counters, task affinity and dispatch events. Stress concurrent wakeup, migration and offline; verify queues drain and fallback restores progress.

**506. [Staff | Architecture/design] Design a production sched_ext policy for latency-sensitive work mixed with batch jobs.**  
Answer: Specify classes, service accounting, cgroup semantics, affinity/NUMA policy, bounded callback work, work stealing, starvation limits, hotplug and unload safety, fallback, observability and p99/p99.9 validation. Compare global FIFO, per-LLC queues and virtual-time accounting.

Cross-links: [Lesson 38 — sched_ext](lessons/00-foundations/lesson-38-sched-ext-programmable-linux-scheduling.md); Lessons 08, 09, 18, 36–37; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 39 — Linux tracing and performance engineering (Questions 507–516)

**507. [Beginner | Fundamentals] What is the difference between a tracepoint and a log message?**  
Answer: A tracepoint is a structured event hook with defined fields and can be enabled/filtered by tracing infrastructure; a log is formatted output chosen by code and is not a complete event history.

**508. [Beginner | Fundamentals] Why can per-CPU trace buffers still produce cross-CPU ordering ambiguity?**  
Answer: Each CPU records locally; timestamps may share a clock but concurrent events and clock conversion uncertainty do not automatically establish a causal total order.

**509. [Intermediate | Fundamentals] What does sched_wakeup to sched_switch-in measure?**  
Answer: For correctly correlated task events, runnable-to-running delay; it excludes work before wakeup and after the task starts running.

**510. [Intermediate | Fundamentals] Why is perf record statistical?**  
Answer: It samples execution at configured events/frequencies; it does not observe every instruction or function invocation.

**511. [Advanced | Source/API] When choose tracepoint over kprobe?**  
Answer: When an existing tracepoint provides the required semantic fields; it is less tied to internal function names, inlining and implementation changes.

**512. [Advanced | Source/API] What does function_graph tracing add over function tracing?**  
Answer: Call nesting and function-duration structure, but broad use can create high event volume and observer perturbation.

**513. [Advanced | Source/API] Why inspect lost-event counters and trace clock?**  
Answer: Loss makes event absence ambiguous; clock selection/domain mismatch can invalidate timestamp ordering and duration calculations.

**514. [Staff | Debugging] An audio stream glitches, but the trace shows prompt task wakeup. What next?**  
Answer: Correlate DMA completion, IRQ/threaded IRQ, period notification, task switch, next descriptor submission, runtime PM and DSP/codec pipeline. The callback timestamp is not necessarily analog output time.

**515. [Staff | Debugging] A PCIe timeout disappears when function_graph tracing is enabled. How proceed?**  
Answer: Treat this as observer perturbation. Repeat with no tracing, narrow tracepoints, perf sampling and stress; compare failure incidence, lock contention, IRQ latency and buffer loss. Do not conclude the bug is fixed.

**516. [Staff | Architecture/design] Design observability for DMA completion across reset without creating hot-path overhead.**  
Answer: Use bounded tracepoints and sampled detailed events, per-queue counters, request sequence/generation IDs, reset epochs and lost-event accounting. Synchronization and DMA quiescence remain driver/device responsibilities; trace records cannot prove ownership safety.

Cross-links: [Lesson 39 — tracing and performance](lessons/00-foundations/lesson-39-linux-tracing-performance-ftrace-perf-tracepoints.md); Lessons 08, 17, 19, 20, 28, 33, 36–38; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 40 — Kernel testing and reliability (Questions 517–526)

**517. [Beginner | Fundamentals] What is the key distinction between KUnit and kselftest?**  
Answer: KUnit exercises internal kernel code and invariants in-kernel; kselftest validates userspace-visible behavior and interfaces.

**518. [Beginner | Fundamentals] Why must a test distinguish PASS, FAIL and SKIP?**  
Answer: SKIP means prerequisites or target conditions were unavailable; it is not evidence the behavior passed.

**519. [Intermediate | Fundamentals] What does KASAN detect, and what is a critical blind spot for drivers?**  
Answer: It detects many CPU-side invalid memory accesses, but does not prove a device DMA engine stayed within bounds or obeyed ownership.

**520. [Intermediate | Fundamentals] What does coverage-guided fuzzing contribute?**  
Answer: It explores input sequences and state combinations that reach new code; coverage is a search signal, not a correctness proof.

**521. [Advanced | Source/API] Why should a KUnit test call the production helper rather than duplicate its logic?**  
Answer: Duplicated test logic can pass while the shipped implementation is wrong; test the actual code under test.

**522. [Advanced | Source/API] How should fault injection be used to validate probe unwind?**  
Answer: Force failure after each acquisition step, then verify reverse cleanup, IRQ synchronization, DMA quiescence, PM balance and absence of registered interfaces.

**523. [Advanced | Source/API] What evidence is needed before adding a Fixes tag?**  
Answer: Identify the actual introducing commit and show the regression/failure mechanism; do not guess based on nearby code history.

**524. [Staff | Debugging] KASAN and KCSAN are clean, but a PCIe device corrupts memory under load. What do you investigate?**  
Answer: DMA mapping direction/size, descriptor bounds, cache synchronization, IOMMU faults, bus mastering, reset/FLR ordering and device-side completion; CPU sanitizers do not validate DMA transactions.

**525. [Staff | Debugging] A driver passes normal probe/remove tests but leaks resources when allocation 4 fails after IRQ registration. How reproduce and prove cleanup?**  
Answer: Inject failures at each acquisition boundary in an isolated environment; inspect IRQ state, device masking, DMA idle, work cancellation, PM usage, interface registration and memory/resource accounting after every unwind path.

**526. [Staff | Architecture/design] Design a layered reliability strategy for an audio DMA driver with firmware IPC and PCIe transport.**  
Answer: KUnit for ring/state helpers, kselftest for ABI/stream behavior, fault injection for probe/PM/timeout paths, KASAN/KCSAN/lockdep for CPU memory/races/locking, fuzzing for ioctl/state exploration, and hardware tests for DMA, reset, clocks, firmware and real-time deadlines. Define explicit invariants and evidence limits per layer.

Cross-links: [Lesson 40 — Kernel testing and reliability](lessons/00-foundations/lesson-40-kernel-testing-reliability-kunit-kselftest-fault-injection-sanitizers-syzkaller.md); Lessons 08, 17, 19, 20, 28, 33, 36–39; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 41 — Advanced memory debugging and VM reliability (Questions 527–536)

**527. [Beginner | Fundamentals] Why can an order-8 allocation fail when MemAvailable is large?**  
Answer: It needs an eligible contiguous block of 256 base pages (assuming 4 KiB pages); fragmentation, zone/migratetype, watermarks and policy constraints can prevent it.

**528. [Beginner | Fundamentals] What is the difference between reclaim and compaction?**  
Answer: Reclaim frees reclaimable memory; compaction migrates movable pages to create larger contiguous free ranges.

**529. [Intermediate | Fundamentals] Why does kvmalloc not imply DMA suitability?**  
Answer: It may fall back to vmalloc, whose pages are not physically contiguous. Device memory must be mapped through the DMA API with correct lifetime and synchronization.

**530. [Intermediate | Fundamentals] What does page_owner record, and what does it not prove?**  
Answer: Page allocation provenance such as stack/order; it is not a complete object-level leak detector and instrumentation has overhead/early-allocation limitations.

**531. [Advanced | Source/API] Why should a driver avoid virt_to_phys() for general DMA?**  
Answer: CPU virtual, physical and device DMA addresses are distinct; IOMMU and bus translation may apply. Use dma_map_* or coherent DMA allocation APIs.

**532. [Advanced | Source/API] When might GFP_NOIO or GFP_NOFS be required?**  
Answer: When reclaim initiated by an allocation could recurse into I/O or filesystem paths whose resources/locks are already held; scope the restriction narrowly.

**533. [Advanced | Source/API] What can mm_page_alloc_zone_locked activity indicate?**  
Answer: Allocations reaching the zone-locked buddy path rather than only PCP fast paths; sustained high activity can indicate contention, but interpret with refill/drain and workload context.

**534. [Staff | Debugging] A device corrupts memory after repeated FLR cycles while KASAN stays clean. What is your investigation?**  
Answer: Validate DMA mask, mapping direction/size, descriptor ownership, IOMMU mapping invalidation, stale completions, queue generation, IRQ/NAPI/work synchronization and proof of endpoint DMA quiescence. CPU sanitizers do not validate device transactions.

**535. [Staff | Debugging] An order-6 allocation fails only after a long audio soak test. How isolate fragmentation from a leak?**  
Answer: Correlate buddyinfo/pagetypeinfo, page_owner, vmstat/PSI, memcg counters, pinned pages, CMA and allocation GFP/order over time. Repeat after workload teardown and compare retained stacks; distinguish global growth from cgroup pressure and unmovable pins.

**536. [Staff | Architecture/design] Design a memory strategy for a latency-sensitive DMA ring under memory pressure.**  
Answer: Bound and preallocate ring resources where justified; choose coherent versus streaming mappings by data path; minimize long-lived pins; size ring for measured jitter; use explicit ownership/generation and recovery; test allocation failure, reset, compaction and memcg interactions. Compare memory footprint, latency, fragmentation and portability.

Cross-links: [Lesson 41 — Advanced memory debugging and VM reliability](lessons/00-foundations/lesson-41-advanced-kernel-memory-debugging-vm-reliability.md); Lessons 08, 17, 19, 20, 28, 33, 36–40; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


**537. [Beginner | Fundamentals] What does a VMA represent, and does it guarantee that every page is resident?**
Answer: A VMA describes a virtual range, permissions and policy; pages may be populated lazily on demand faults.

**538. [Beginner | Fundamentals] Why does a PTE update require TLB invalidation?**
Answer: CPUs may retain stale cached translations. Architecture-correct invalidation is required before relying on the new mapping or reusing the old page.

**539. [Intermediate | Fundamentals] What is the principal trade-off of huge pages?**
Answer: Better TLB reach and lower page-table overhead versus fragmentation, compaction, allocation and migration costs.

**540. [Intermediate | Fundamentals] How does NUMA placement affect a DMA workload?**
Answer: CPU, IRQ, memory node and device/root-complex locality jointly affect access latency and bandwidth; CPU-local memory may not be device-local.

**541. [Advanced | Source/API] Why is MMU notifier coordination important for a device mirroring process mappings?**
Answer: CPU mapping changes must be communicated so the device can stop/revoke stale translations before memory is migrated or reused.

**542. [Advanced | Source/API] Why are GUP pins not interchangeable with ordinary page references?**
Answer: Pins express stronger access/lifetime constraints and can impede migration/reclaim; use pin_user_pages APIs for actual pin semantics and release correctly.

**543. [Advanced | Source/API] Why does SVA/PASID not replace the DMA API for every device buffer?**
Answer: SVA associates device requests with a process address space when supported; streaming/coherent DMA mapping, ownership, cache and device-specific quiescence contracts still matter.

**544. [Staff | Debugging] An accelerator accesses a page after userspace unmaps it. What sequence do you inspect?**
Answer: Inspect MMU notifier registration/invalidation, device stop protocol, ATS/device TLB invalidation, IOMMU unmap, outstanding request drain and only then page release. Determine which step is guaranteed by the subsystem and which requires hardware-specific evidence.

**545. [Staff | Debugging] p99 latency spikes during THP collapse on a NUMA audio host. How isolate the cause?**
Answer: Correlate compaction/migration tracepoints, THP events, scheduler/IRQ latency, memory policy, page pins, PSI and audio period deadlines. Compare controlled THP modes and base-page baseline without changing multiple variables at once.

**546. [Staff | Architecture/design] Design memory sharing for a PCIe accelerator that can cache process translations.**
Answer: Compare explicit DMA mappings with SVA/HMM where supported. Define invalidation, ATS/PASID, IOMMU, page migration, pinning, device quiescence, reset and teardown contracts. Evaluate latency, portability, isolation and complexity; never assume translation sharing removes lifetime obligations.

Cross-links: [Lesson 42 — Advanced Memory Management](lessons/00-foundations/lesson-42-advanced-memory-management-page-tables-tlb-numa-hmm-device-memory.md); Lessons 19, 20, 28, 33, 41; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 43 — Memory reclaim, compaction and MGLRU (Questions 547–556)

**547. [Beginner | Fundamentals] Why are reclaim and compaction different?**  
Answer: Reclaim frees eligible pages, potentially via writeback or swap. Compaction migrates movable pages to assemble contiguous free extents; it need not increase total free memory.

**548. [Beginner | Fundamentals] What does MGLRU use generations for?**  
Answer: Generations approximate recency so reclaim can age and select candidates using observed access/refault feedback; exact policy is more nuanced than one global FIFO.

**549. [Intermediate | Fundamentals] Why can memory PSI rise while MemAvailable looks healthy?**  
Answer: A task or memcg may stall on reclaim/writeback or hit a local memory limit even while the host has globally available pages.

**550. [Intermediate | Fundamentals] What does memory.high do in cgroup v2?**  
Answer: It is a throttling/reclaim boundary intended to apply pressure before the hard memory.max limit; it is not the same as an immediate OOM limit.

**551. [Advanced | Source/API] Which counters help distinguish direct reclaim from kswapd activity?**  
Answer: Compare pgscan_direct/pgsteal_direct with pgscan_kswapd/pgsteal_kswapd over a controlled interval, alongside PSI and memcg events. Counter availability varies by kernel.

**552. [Advanced | Source/API] Why can dirty file-backed pages delay allocation?**  
Answer: They may require writeback and waiting for I/O before becoming reclaimable; storage congestion can therefore turn memory pressure into allocation latency.

**553. [Advanced | Source/API] Why can long-term DMA pins affect compaction?**  
Answer: Pinned pages may be unmovable or constrained, reducing compaction's ability to create contiguous extents and increasing fragmentation pressure.

**554. [Staff | Debugging] PSI rises and audio XRUNs occur, but host MemAvailable remains high. How do you isolate the cause?**  
Answer: Inspect the audio process's memcg memory.current/high/max/events, PSI some/full, direct reclaim, writeback, swap and compaction tracepoints. Correlate with period deadlines and IRQ/scheduler traces; change one policy variable at a time.

**555. [Staff | Debugging] A high-order allocation fails after repeated accelerator resets. What evidence distinguishes fragmentation from leaked pins?**  
Answer: Compare buddyinfo/pagetypeinfo and compaction results with page_owner, pin/mapping accounting, memcg counters and driver pool references before/after teardown. Prove endpoint DMA quiescence and mapping invalidation; CPU sanitizers alone cannot rule out device writes.

**556. [Staff | Architecture/design] Choose between a preallocated coherent DMA pool and on-demand streaming mappings for a latency-sensitive audio/DSP pipeline.**  
Answer: A bounded pool reduces allocation/mapping jitter but consumes memory continuously and can constrain placement. On-demand mappings reduce idle footprint but add map/unmap, synchronization and allocation-failure latency. Size from measured queue/period requirements, minimize long-term pins and test reset, pressure and teardown.

Cross-links: [Lesson 43 — Reclaim, compaction and MGLRU](lessons/00-foundations/lesson-43-linux-memory-reclaim-compaction-mglru-memcg-psi.md); Lessons 11–13, 20, 41–42; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 44 — Memory cgroups, container isolation and OOM (Questions 557–566)

**557. [Beginner | Fundamentals] What is the difference between memory.low and memory.min?**  
Answer: low is best-effort reclaim protection; min is hard protection up to an effective boundary, still constrained by ancestor hierarchy and overcommit behavior.

**558. [Beginner | Fundamentals] Does memory.high invoke the OOM killer?**  
Answer: No. It applies reclaim pressure and throttling; it is intended as a pressure boundary, not a hard OOM limit.

**559. [Intermediate | Fundamentals] Why can a cgroup hit memory.max while the host has free memory?**  
Answer: The cgroup's own charge limit and reclaim domain can be exhausted independently of global free memory.

**560. [Intermediate | Fundamentals] What is the difference between memory.events and memory.events.local?**  
Answer: events is hierarchical and includes descendants; events.local reports events attributed locally to that cgroup.

**561. [Advanced | Source/API] Why must a driver not assume every failed allocation invokes memcg OOM?**  
Answer: Allocation context, GFP flags, order and retry eligibility determine whether reclaim/OOM is possible; atomic or non-retryable allocations can fail directly.

**562. [Advanced | Source/API] Which files help correlate cgroup memory pressure and swap?**  
Answer: memory.current, memory.stat, memory.events(.local), memory.pressure, memory.swap.current/max, interpreted using the target kernel's ABI documentation.

**563. [Advanced | Source/API] Why can task migration between cgroups complicate memory attribution?**  
Answer: Existing page-cache and kernel-object charges have ownership/lifetime rules that are not equivalent to simply reading current task membership.

**564. [Staff | Debugging] An audio service XRUNs while host MemAvailable is high. memory.events.local high increases. What do you investigate?**  
Answer: Correlate cgroup PSI, memory.high, direct reclaim, writeback, swap, pool allocation failures and period deadlines. Compare bounded preallocation with dynamic allocation and avoid changing several controls at once.

**565. [Staff | Debugging] A process exits but PCIe DMA continues into its former buffers. Why did memcg teardown not prevent it?**  
Answer: Cgroup/process lifetime is not endpoint transaction lifetime. Stop submissions, quiesce device/firmware, drain completions/IRQs/work, invalidate IOMMU mappings and only then unpin/free pages.

**566. [Staff | Architecture/design] Design memory quotas for a multi-tenant DSP device.**  
Answer: Compare shared bounded pools with per-context pools. Define accounting owner, quotas, queue limits, failure policy, firmware handles, DMA/IOMMU isolation, reset cleanup and cgroup migration semantics; measure memory overhead against latency and isolation.

Cross-links: [Lesson 44 — Memory cgroups and OOM](lessons/00-foundations/lesson-44-memory-cgroups-container-isolation-oom-accounting.md); Lessons 20, 28, 33, 41–43; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 45 — Kernel memory accounting, SLUB, page cache and cgroup lifecycle (Questions 567–576)

**567. [Beginner | Fundamentals] Why is current task cgroup membership not necessarily the owner of every page the task uses?**  
Answer: Charge attribution and object lifetime can persist independently of task membership; shared page-cache folios and kernel objects may outlive or be shared beyond the initiating task.

**568. [Beginner | Fundamentals] Why can page-cache usage remain after a process exits?**  
Answer: The page-cache folio belongs to a mapping and may remain cached, dirty, under writeback or referenced independently of the process.

**569. [Intermediate | Fundamentals] What is the difference between slab pages and live SLUB objects?**  
Answer: Slab pages are backing storage managed by a cache; only some slots may contain active objects, while per-CPU/partial state and delayed frees affect snapshots.

**570. [Intermediate | Fundamentals] Why are task membership, memcg charge, object reference and DMA ownership separate concepts?**  
Answer: They are maintained by different subsystems and have different release conditions; process exit or cgroup removal does not prove a device stopped accessing memory.

**571. [Advanced | Source/API] Which source files would you inspect to follow memcg charging, SLUB allocation and page-cache folio insertion?**  
Answer: Start at v7.4-rc6 mm/memcontrol.c, mm/slub.c and mm/filemap.c; follow actual callers and configuration-specific paths rather than assuming one universal charge sequence.

**572. [Advanced | Source/API] Why can memory.stat fields not safely be summed to compute total memory?**  
Answer: Fields may be hierarchical, overlapping or describe subsets and categories; consult the cgroup-v2 ABI definitions and compare the intended aggregate rather than double-counting.

**573. [Advanced | Source/API] What makes an RCU-delayed free differ from a leak?**  
Answer: Logical release may occur before a grace period and callback; verify callback progress and references over time before concluding storage is permanently retained.

**574. [Staff | Debugging] SLUB usage grows after every DSP reset but process RSS returns to baseline. How do you isolate a leak?**  
Answer: Track per-device object counts, cache active objects/slab pages, references, workqueue and RCU backlog, reset generations and allocation provenance. Compare after a proven quiescent drain, not immediately after reset.

**575. [Staff | Debugging] A task exits and cgroup memory drops, but PCIe DMA later corrupts a reused page. What invariant failed?**  
Answer: Device transaction lifetime was not drained before unmap/unpin/free. Stop submissions, quiesce endpoint/firmware, synchronize IRQ/work, drain completions, invalidate mappings and only then release the page.

**576. [Staff | Architecture/design] Choose shared device-wide pools or per-context pools for multi-tenant audio/DSP.**  
Answer: Shared bounded pools reduce allocation jitter and memory duplication but require strict quotas/fairness and explicit context ownership. Per-context pools improve isolation/teardown but cost memory and can fragment. A hybrid reserve plus per-context leases can balance both; validate reset, tenant exit and OOM paths.

Cross-links: [Lesson 45 — Memory accounting and lifecycle](lessons/00-foundations/lesson-45-kernel-memory-accounting-slab-page-cache-and-cgroup-lifecycle.md); Lessons 41–44; [driver lifecycle track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 46 — Page Cache, Writeback, Direct I/O and Filesystem Memory (Questions 577–586)

**577. [Beginner | Fundamentals] Why does a successful buffered write() not prove data reached persistent media?**  
Answer: It may only dirty page-cache folios; writeback and filesystem/device ordering happen later. Durability requires the appropriate fsync/fdatasync and storage flush semantics.

**578. [Beginner | Fundamentals] What is the role of a page-cache folio?**  
Answer: It represents cached file data in an address_space, potentially covering multiple base pages, and participates in lookup, dirtying, writeback and invalidation.

**579. [Intermediate | Fundamentals] Does O_DIRECT guarantee zero-copy, alignment independence or durability?**  
Answer: No. Alignment is filesystem/device/kernel dependent; mapping/pinning and copies may still occur; completion alone is not a durability guarantee.

**580. [Intermediate | Fundamentals] What is dirty throttling intended to control?**  
Answer: It limits dirtying producers when dirty memory grows faster than writeback can drain it, providing backpressure rather than allowing unbounded dirty cache growth.

**581. [Advanced | Source/API] Which source areas connect buffered file I/O to folio cache operations?**  
Answer: Start with v7.4-rc6 fs/read_write.c, mm/filemap.c and mm/readahead.c, then follow the target filesystem's read_iter/write_iter and address_space operations.

**582. [Advanced | Source/API] How does dirty page-cache data reach a block driver?**  
Answer: Filesystem writepages/iomap maps ranges, creates/submits bios, block layer/blk-mq dispatches requests, and the device driver submits hardware commands and completes requests.

**583. [Advanced | Source/API] Why inspect errseq and fsync paths when diagnosing lost writeback?**  
Answer: Writeback errors can be asynchronous and reported later to file descriptors; successful earlier write() does not mean later storage errors are impossible.

**584. [Staff | Debugging] A capture application has fast write() calls but occasional long fsync stalls. How do you isolate the cause?**  
Answer: Correlate dirty/writeback counters, writeback tracepoints, filesystem allocation/journal activity, block issue-to-complete latency, flush/FUA behavior and device cache state. Separate data submission from durability wait.

**585. [Staff | Debugging] NVMe resets while dirty folios are being written. What must be verified?**  
Answer: Queue freeze and request completion/error handling, filesystem writeback error propagation, retry/idempotency, stale completion rejection, fsync reporting and recovery of dirty state. Never claim persistence for failed I/O.

**586. [Staff | Architecture/design] Choose buffered or direct I/O for high-throughput DSP recording.**  
Answer: Buffered I/O offers cache/readahead and simpler integration but can add dirty throttling and durability latency. Direct I/O may reduce cache copies/pressure but imposes alignment, pinning and coherency rules. Benchmark end-to-end latency and define explicit fsync/backpressure policy; choose per workload rather than by throughput folklore.

Cross-links: [Lesson 46 — Page Cache and Writeback](lessons/00-foundations/lesson-46-page-cache-writeback-direct-io-filesystem-memory.md); Lessons 41–45; [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 47 — Block Layer and NVMe (Questions 587–596)

**587. [Beginner | Fundamentals] What problem does blk-mq solve compared with a single shared block request queue?**
Answer: Per-CPU software contexts and multiple hardware dispatch queues reduce shared queue contention and map to parallel devices; they do not guarantee lockless operation or one queue per CPU.

**588. [Beginner | Fundamentals] What is the relationship between a bio and a request?**
Answer: A bio describes block I/O; the block layer can merge/split bios and build requests. One bio does not necessarily equal one hardware command.

**589. [Intermediate | Fundamentals] What do NVMe submission and completion queues represent?**
Answer: The host publishes commands in an SQ and rings a doorbell; the controller posts CQEs with command identifiers/status. Identifiers correlate outstanding work.

**590. [Intermediate | Fundamentals] Why is an NVMe DMA address not a CPU physical address or namespace LBA?**
Answer: DMA addresses may be IOVAs translated by an IOMMU; CPU physical addresses describe RAM; namespace LBAs address logical blocks. Use the DMA API for device addresses.

**591. [Advanced | Source/API] What responsibilities belong to a blk-mq queue_rq callback?**
Answer: Dispatch according to the blk-mq contract, handle resource/busy conditions correctly, publish hardware work with required ordering and complete each accepted request exactly once.

**592. [Advanced | Source/API] Why do coherent NVMe queue allocations still require memory ordering?**
Answer: Coherency provides visibility properties, not ordering of command fields versus doorbell publication or CQE observation. Follow architecture and driver barrier/accessor contracts.

**593. [Advanced | Source/API] What must be correlated to understand NVMe completion latency?**
Answer: blk-mq queue/tag, SQ publication/doorbell, CQE/phase, IRQ or polling, CPU affinity, request completion and filesystem/application timestamps.

**594. [Staff | Debugging] A command times out, then its completion interrupt arrives while reset work runs. What must be protected?**
Answer: Serialize timeout, abort and completion state; prevent double completion/tag release; retain request/queue lifetime until callbacks and IRQs drain; reject stale completions after generation changes.

**595. [Staff | Debugging] After PCIe recovery, an IOMMU fault appears from an old NVMe queue address. What is the likely bug class?**
Answer: DMA was not quiesced before queue memory or IOVA reuse, or stale controller state survived reset. Verify bus-master stop/reset, IRQ synchronization, IOMMU invalidation and queue teardown.

**596. [Staff | Architecture/design] Should a high-throughput audio recorder use deep NVMe queues and polling by default?**
Answer: No. Deep queues may improve throughput but increase outstanding work, memory and tail latency; polling costs CPU/power. Measure deadlines, p99/p99.9, fsync latency, CPU cost and recovery drain time.

Cross-links: [Lesson 47 — blk-mq and NVMe recovery](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md); Lesson 46; PCIe/DMA/IRQ lessons; [driver engineering track](DRIVER-ENGINEERING-TRACK.md).

## Lesson 48 — NVMe Multipath, ANA and Fault-Tolerant Storage (Questions 597–606)

**597. [Beginner | Fundamentals] What is the difference between an NVMe subsystem, controller, namespace and path?**  
Answer: A subsystem groups storage resources; controllers provide host interfaces; namespaces expose logical block address spaces; paths are controller/transport routes to a namespace. A path is not the identity of the data.

**598. [Beginner | Fundamentals] What does ANA communicate?**  
Answer: Asymmetric Namespace Access reports path accessibility/preference states such as optimized, non-optimized, inaccessible, persistent loss and change. It does not replicate data or guarantee application-level availability.

**599. [Intermediate | Fundamentals] Why can a path be reachable but I/O still fail?**  
Answer: ANA accessibility is distinct from reservation status, controller health, transport status, namespace state and media errors. A reachable route can return reservation conflict or command failure.

**600. [Intermediate | Fundamentals] What is the role of a namespace head in Linux NVMe multipath?**  
Answer: It presents an aggregate block device over paths to the same namespace identity and coordinates path selection/requeue. Matching capacity alone is not sufficient to merge namespaces.

**601. [Advanced | Source/API] Why must namespace identity be checked before joining a path to an existing namespace head?**  
Answer: Distinct namespaces can have equal capacity but different data. Use protocol identity fields and kernel matching rules; never infer identity from model/capacity alone.

**602. [Advanced | Source/API] Why can SRCU grace-period placement affect ANA path activation latency?**  
Answer: Readers may have observed no usable path and must be visible to requeue processing before activation kicks it. Overlapping grace periods can reduce per-namespace serialization while preserving the ordering requirement.

**603. [Advanced | Source/API] What must be synchronized when removing an NVMe path?**  
Answer: Stop new dispatch, handle timers and ANA/requeue work, synchronize SRCU readers and callbacks, detach path references and preserve namespace-head lifetime until all users drain.

**604. [Staff | Debugging] ANA changes to optimized, but bios remain queued. What do you inspect?**  
Answer: ANA refresh completion, path eligibility, namespace-head membership, SRCU/requeue ordering, workqueue execution, timeout/removal policy and block issue events. Correlate timestamps rather than assuming a state value proves dispatch.

**605. [Staff | Debugging] A write times out on path A and is retried on path B. How do you reason about duplicate execution?**  
Answer: Timeout means completion may be unknown; the target may have executed the first command. Inspect command semantics, target behavior, retry policy and application idempotency/transaction protocol. Multipath does not provide exactly-once application semantics.

**606. [Staff | Architecture/design] Choose between fail-fast and bounded requeue during multipath recovery for a latency-sensitive capture system.**  
Answer: Bounded requeue tolerates transient path changes but can exceed audio buffer deadlines; fail-fast bounds stall but surfaces errors sooner. Evaluate timeout, queue depth, application buffering, p99/p99.9 latency, durability and recovery policy together.

Cross-links: [Lesson 48 — NVMe multipath and ANA](lessons/00-foundations/lesson-48-nvme-multipath-namespaces-ana-failover.md); [Lesson 47 — blk-mq/NVMe recovery](lessons/00-foundations/lesson-47-linux-block-layer-nvme-blk-mq-hardware-recovery.md); PCIe, DMA, SRCU and driver teardown lessons; [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 49 — NVMe over Fabrics, transports, target and security (Questions 607–616)

**607. [Beginner | Fundamentals] What is the difference between NVMe-oF host, target, subsystem, controller, port and namespace?**  
Answer: The host initiates connections and I/O; target accepts them; subsystem is the logical storage service/NQN; controller is a host-visible protocol instance; port supplies transport/address; namespace is the exported LBA space.

**608. [Beginner | Fundamentals] Why are TCP, RDMA and Fibre Channel separate NVMe-oF transports?**  
Answer: They have different framing, data movement, queue/resource and failure models. TCP uses socket/PDU processing, RDMA uses work requests and memory registration, FC uses exchanges and LLDD/fabric operations.

**609. [Intermediate | Fundamentals] Does DH-HMAC-CHAP encrypt NVMe-oF data?**  
Answer: No. It authenticates peers and may use a DH group for key establishment; confidentiality must be provided by an appropriate transport/network security mechanism.

**610. [Intermediate | Fundamentals] What is the purpose of configfs in nvmet?**  
Answer: It exposes target subsystem, namespace, port, host ACL and link configuration through a structured kernel configuration ABI. It does not itself guarantee a host is authorized or that backend I/O is durable.

**611. [Advanced | Source/API] Trace an NVMe-oF target Connect from configfs setup to a host-visible namespace.**  
Answer: Create nvmet subsystem/NQN and backend namespace, enable namespace, configure transport port/address, link subsystem to port, configure host ACL as required; host performs discovery/connect, target transport creates controller/queues and nvmet exposes Identify/namespace data.

**612. [Advanced | Source/API] Why is RDMA memory-registration lifetime part of request lifetime?**  
Answer: Work requests may reference registered pages after host request completion/timeout begins. Drain or invalidate outstanding operations according to the transport/device contract before unmapping, unpinning or reusing memory.

**613. [Advanced | Source/API] Why can a queue-local authentication lock be insufficient in nvmet?**  
Answer: Controller-wide DH-HMAC-CHAP keys can be shared by admin and I/O queues. Per-queue locks serialize only one queue; cross-queue key replacement/use needs controller-wide synchronization with a documented lock order.

**614. [Staff | Debugging] KASAN reports nvme_tcp_try_send_data() reading a freed bio after a timeout during CONNECTING. What do you inspect?**  
Answer: Whether timeout completion leaves send-list references, receive parser context or command ID pointing at the request; queue LIVE versus ALLOCATED state; command-ID generation; lock order; worker requeue and reconnect sequencing. Completion alone does not detach transport references.

**615. [Staff | Debugging] nvmet auth renegotiation on the admin queue races with an I/O queue and produces a key use-after-free. How do you prove the fix?**  
Answer: Enumerate all readers/writers of controller-wide keys, serialize setup and AUTH processing across queues, establish lock nesting and early-return unlock paths, then run concurrent AUTH/connect under KASAN/KCSAN/lockdep. A per-queue mutex alone is insufficient.

**616. [Staff | Architecture/design] Choose NVMe/TCP, RDMA or FC for a multi-tenant low-latency storage service.**  
Answer: Compare deployment, CPU cost, tail latency, queue/NUMA affinity, memory pinning/registration, NIC/HBA availability, failure recovery, security and operational skill. Benchmark identical backends and report p99/p99.9, CPU, memory and reconnect time; transport branding is not a performance proof.

Cross-links: [Lesson 49 — NVMe-oF transports and target architecture](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md); Lessons 47–48; DMA/IOMMU, PCIe, networking, authentication and driver teardown lessons; [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## Lesson 50 — NVMe-oF security, authentication, TLS and tenant isolation (Questions 617–626)

**617. [Beginner | Fundamentals] Does DH-HMAC-CHAP encrypt NVMe-oF data?**
Answer: No. It authenticates peers and can establish key material; later I/O confidentiality requires separately supported and configured protection.

**618. [Beginner | Fundamentals] How do authentication and authorization differ?**
Answer: Authentication establishes peer identity/knowledge; authorization decides which subsystem/namespaces that identity may access.

**619. [Intermediate | Fundamentals] Why is host NQN not a cryptographic credential by itself?**
Answer: It is an identity string for policy matching, not proof of secret possession or traffic encryption.

**620. [Intermediate | Fundamentals] Why does TLS on a gateway-to-host segment not prove end-to-end confidentiality?**
Answer: A proxy may terminate TLS and forward cleartext. Map and protect every hop.

**621. [Advanced | Source/API] Why can a queue-local mutex fail to protect controller-wide DH-HMAC-CHAP state?**
Answer: Admin and I/O queues can concurrently access controller-owned state; synchronization must cover every reader/writer with valid lock ordering and context.

**622. [Advanced | Source/API] What must be proven before freeing an old authentication key?**
Answer: No new readers can acquire it, in-flight AUTH users have dropped references, and temporary/derived state is erased on all paths.

**623. [Advanced | Source/API] Where should tenant quotas be enforced?**
Answer: At actual admission/allocation/dispatch points for controllers, queues, memory, bandwidth and backend I/O, not only in a management daemon.

**624. [Staff | Debugging] A denied host can discover a subsystem and then issue I/O. What do you audit?**
Answer: Discovery visibility versus Connect authorization, host NQN match, subsystem ACL, namespace enablement, reconnect and whether a request path survives denial.

**625. [Staff | Debugging] RDMA disconnect releases pinned pages while a completion can still arrive. Safe order?**
Answer: Stop submissions, drain/cancel device work, synchronize CQ processing, invalidate registration, then unpin/release pages.

**626. [Staff | Architecture/design] Design isolation for two tenants sharing one NVMe-oF target/backend.**
Answer: Combine identity/ACL, bounded queues, memory/I/O budgets, fair dispatch, network policy and lifecycle accounting; compare shared, separate and hybrid instances and measure p99/p99.9.

Cross-links: [Lesson 50](lessons/00-foundations/lesson-50-nvme-of-security-authentication-tls-isolation-multitenancy.md); Lessons 47–49; DMA/IOMMU, keyring, networking and driver teardown; [driver track](DRIVER-ENGINEERING-TRACK.md).

 
## Lesson 51 — NVMe-oF operational resilience and performance (Questions 627–636)

**627. [Beginner | Fundamentals] Why are discovery, controller connection and namespace availability separate states?**  
Answer: Discovery returns candidate subsystem/transport records; Connect creates a controller relationship and queues; namespace visibility and path accessibility depend on successful setup, authorization and ANA. A discovery record is not proof that I/O is usable.

**628. [Beginner | Fundamentals] Why is a reachable target IP insufficient evidence of a healthy NVMe-oF path?**  
Answer: Network reachability does not prove transport queue progress, target controller health, namespace accessibility, backend completion or absence of congestion.

**629. [Intermediate | Fundamentals] Why should reconnect backoff include jitter and a cap?**  
Answer: A shared outage can synchronize hosts into a reconnect storm. Jitter spreads attempts; a cap bounds recovery delay and retry rate. Arithmetic must saturate safely.

**630. [Intermediate | Fundamentals] What is the difference between a controller path failure and namespace removal?**  
Answer: One controller path can fail while another path to the same namespace remains valid. Namespace removal changes the underlying block-facing object and must not be inferred from one transport disconnect.

**631. [Advanced | Source/API] Which layers can independently impose timeouts on one NVMe-oF command?**  
Answer: Application, block request, NVMe controller/queue, transport, network retransmission and target/backend. Their semantics differ; restarting each timeout can exceed the end-to-end deadline.

**632. [Advanced | Source/API] Why is a generation/state check useful when request IDs or tags can be reused?**  
Answer: A late completion from an old queue/request must not be accepted as completion for a new request that reused the identifier. Queue lifetime and generation/ownership rules must be synchronized.

**633. [Advanced | Source/API] What measurements distinguish queue-depth saturation from CPU/NIC locality problems?**  
Answer: Correlate per-queue occupancy/service time, IRQ and softirq CPU placement, NUMA locality, scheduler delay, network drops/retransmits and target backend latency. A single average IOPS number cannot distinguish them.

**634. [Staff | Debugging] After a target restart, some writes time out and the host reconnects. Can all timed-out writes be replayed?**  
Answer: No. Determine whether each command was unsent, sent with ambiguous outcome, or committed remotely with completion lost. Replay only when command semantics and protocol recovery establish safety; validate data with sequence/checksum tests.

**635. [Staff | Debugging] p99 storage latency rises only while DMIC capture and DSP DMA are active. How do you investigate?**  
Answer: Correlate storage block issue/complete latency with audio XRUNs, interconnect/DRAM bandwidth, CPU frequency, IRQ affinity, network softirq saturation, NUMA placement and target backend latency. Use controlled A/B runs; do not assume transport is the cause.

**636. [Staff | Architecture/design] Design a resilient multi-path NVMe-oF policy for a latency-sensitive service.**  
Answer: Respect ANA eligibility, use bounded retry budgets/backoff+jitter, avoid retry amplification, account for locality and load with hysteresis, preserve request lifetime across timeout/reset/remove, and measure recovery time plus p99/p99.9 and data integrity. Compare round-robin with locality/load-aware selection under the same workload.

Cross-links: [Lesson 51 — NVMe-oF operational resilience](lessons/00-foundations/lesson-51-nvme-of-operational-resilience-performance-observability.md); Lessons 47–50; blk-mq, DMA/IOMMU, networking, IRQ affinity, audio/SoC interconnect and driver teardown; [driver engineering track](DRIVER-ENGINEERING-TRACK.md).


## 637–646. Networking data path, NAPI and NVMe/TCP — Lesson 52

**637. [Intermediate | Fundamentals] What problem does NAPI solve, and why is polling bounded by a budget?**  
Answer: NAPI reduces per-packet interrupt overhead under load by scheduling a poll cycle. The budget bounds work per poll so one RX queue does not monopolize softirq execution; exact driver completion/rearm rules must follow the NAPI contract.

**638. [Intermediate | Fundamentals] Distinguish RSS, RPS, RFS and XPS.**  
Answer: RSS hashes flows to NIC RX queues; RPS selects a software receive CPU; RFS steers toward the CPU consuming the flow; XPS maps transmit traffic to TX queues. They operate at different layers and can create extra handoffs if misaligned.

**639. [Intermediate | Fundamentals] Why is one skb not necessarily one NVMe/TCP PDU?**  
Answer: TCP is a byte stream. Segmentation, GRO, reassembly and socket buffering can split or coalesce data independently of NVMe/TCP PDU boundaries; parsers must maintain stream state.

**640. [Advanced | Source/API] What must a NIC driver establish before calling napi_gro_receive() for a DMA-backed RX buffer?**  
Answer: The descriptor completion/ownership transition and DMA API synchronization must make packet bytes CPU-visible; buffer bounds and metadata must be valid. Coherent descriptor memory does not remove ordering requirements.

**641. [Advanced | Source/API] What are the correctness obligations around napi_complete_done() and interrupt rearming?**  
Answer: The driver must avoid losing a completion racing with poll shutdown. Follow NAPI API contract and hardware interrupt semantics; inspect the specific device's mask, status-clear and rearm ordering rather than copying a generic sequence.

**642. [Advanced | Source/API] How do GRO and GSO/TSO reduce overhead, and what must a packet observer account for?**  
Answer: GRO aggregates compatible receive packets; GSO represents a large logical skb for later segmentation, with TSO offloading segmentation to hardware. Observers must interpret skb metadata/offload state and cannot equate skb count with wire packet count.

**643. [Staff | Debugging] NVMe/TCP p99 latency rises while average bandwidth is unchanged. Which evidence separates NAPI/softirq saturation from target delay?**  
Answer: Correlate per-queue IRQ/NAPI CPU time, softnet drops/time-squeeze, TCP retransmits and socket queueing with block issue/complete latency and target backend service time. Use synchronized timestamps and per-flow/queue distributions.

**644. [Staff | Debugging] After NIC reset, KASAN reports use-after-free in a recycled RX page. What teardown proof is required?**  
Answer: Stop device DMA and queue production, synchronize IRQ/NAPI/work, retire descriptors, ensure skb/page_pool references are returned, unmap DMA and only then free/reuse memory. Netdev unregister alone is not proof that hardware cannot DMA.

**645. [Staff | Architecture/design] For one NVMe/TCP flow plus latency-sensitive DMIC capture, compare RSS-only with RSS+RFS/RPS steering.**  
Answer: RSS-only minimizes cross-CPU handoff and may preserve locality but can concentrate one flow. RPS/RFS can move protocol work toward a consumer CPU but add IPIs/cache movement. Compare p99/p99.9, audio XRUNs, CPU, memory bandwidth and power under controlled identical load.

**646. [Advanced | Design trade-off] When can a copy-based transport path be preferable to zero-copy?**  
Answer: Small buffers, short latency deadlines or difficult reset/lifetime constraints can make copying cheaper and safer than pinning, mapping, completion tracking and cache maintenance. Decide from measured CPU/DRAM cost and lifetime complexity, not the zero-copy label.

Cross-links: [Lesson 52 — Linux networking data path](lessons/00-foundations/lesson-52-linux-networking-data-path-napi-gro-rss-tcp-nvmeof.md); Lessons 47–51; NAPI, DMA API, NVMe/TCP, IRQ/softirq, audio and driver teardown.



## 647–656. TCP internals, congestion control and NVMe/TCP — Lesson 53

**647. [Intermediate | Fundamentals] Distinguish TCP rwnd, cwnd, pacing and qdisc.**  
Answer: rwnd is receiver flow control; cwnd limits in-flight data under congestion control; pacing controls send timing; qdisc schedules/buffers packets locally. A flow may be limited by any one or several.

**648. [Intermediate | Fundamentals] Why does a TCP ACK not prove an NVMe write is durable?**  
Answer: ACK acknowledges TCP sequence-space bytes at the peer TCP stack. It does not prove NVMe command execution, backend completion, cache flush or persistent-media commit.

**649. [Intermediate | Fundamentals] What is the purpose of TCP retransmission timeout backoff?**  
Answer: It avoids repeatedly injecting traffic into a path that may be congested or unavailable. RTO recovery is TCP reliability behavior, distinct from block/NVMe/application retry policy.

**650. [Intermediate | Fundamentals] What information do CUBIC and BBR primarily use?**  
Answer: CUBIC grows cwnd as a function of time since congestion with loss/congestion feedback; BBR estimates bottleneck delivery bandwidth and propagation RTT from ACK feedback and derives pacing/cwnd. Actual behavior is version-specific.

**651. [Advanced | Source/API] Where would you inspect TCP ACK/loss processing, retransmission timers and congestion-control registration?**  
Answer: v7.4-rc6 net/ipv4/tcp_input.c, tcp_timer.c and tcp_cong.c respectively; follow the call graph and commit history rather than relying on function names alone.

**652. [Advanced | Source/API] Why can BBR's pacing behavior interact with fq qdisc configuration?**  
Answer: BBR sets a pacing rate; fq provides per-flow fair queueing/pacing support. Without fq, TCP may use internal pacing timers with different resource/scheduling costs. Verify exact kernel configuration and algorithm version.

**653. [Advanced | Source/API] How should an engineer correlate a TCP retransmission with an NVMe command timeout?**  
Answer: Use synchronized timestamps and identifiers across socket/TCP trace, NVMe command/queue ID, transport request and block request. Do not assume one retransmission maps to one command or that ACK means command completion.

**654. [Staff | Debugging] NVMe/TCP p99 rises while TCP retransmits remain near zero. What do you investigate?**  
Answer: qdisc/device queueing, pacing, rwnd/cwnd limitation, delayed ACK/receiver CPU, socket memory/backpressure, target parser/backend delay, host scheduling and interconnect contention. Use queue/service-time breakdowns rather than treating loss counters as a complete diagnosis.

**655. [Staff | Debugging] A block timeout occurs while TCP retransmission recovery is active. How do you prevent UAF or double completion?**  
Answer: Define ownership for block request, NVMe command, transport request, skb/socket and timers. Serialize state transitions, stop new submissions, cancel/synchronize asynchronous callbacks, drain references and complete the block request exactly once. Test with KASAN/KCSAN/lockdep and injected loss/disconnect.

**656. [Staff | Architecture/design] Choose a congestion-control and queueing policy for shared NVMe-oF plus latency-sensitive audio traffic.**  
Answer: Compare deployment defaults, CUBIC and BBR with appropriate qdisc/AQM and per-tenant shaping. Measure p99.9 storage latency, audio period misses/XRUNs, fairness, CPU, power and recovery under mixed RTT/loss. Prefer the simplest policy meeting measured SLOs; do not assume BBR or larger buffers are universally better.

Cross-links: [Lesson 53 — TCP internals and congestion control](lessons/00-foundations/lesson-53-linux-tcp-internals-congestion-control-pacing-nvmeof.md); Lessons 47–52; NVMe/TCP request lifetime, NAPI, qdisc, DMA, scheduler and audio/SoC interconnect.


## 657–666. qdisc, AQM, ECN, BQL and network backpressure — Lesson 54

**657. [Intermediate | Fundamentals] Distinguish scheduling, AQM, shaping and policing.**  
Answer: Scheduling selects the next packet; AQM manages persistent queueing and signals congestion; shaping delays packets to enforce a rate; policing measures traffic and drops/marks excess instead of smoothing it.

**658. [Intermediate | Fundamentals] Why can a large FIFO improve burst tolerance but worsen p99 latency?**  
Answer: It absorbs bursts and avoids immediate drops, but packets accumulate behind earlier traffic, increasing standing queue delay and head-of-line blocking.

**659. [Intermediate | Fundamentals] What does fq_codel combine?**  
Answer: Per-flow fair queueing with CoDel delay-based active queue management. It aims to share capacity among flows while controlling persistent sojourn time; it is not a hard real-time guarantee.

**660. [Intermediate | Fundamentals] How does ECN differ from drop-based congestion signaling?**  
Answer: With ECN negotiated and supported end-to-end, a congested queue can mark packets rather than discard them; endpoints feed the congestion signal back. Middleboxes, tunnels and offloads can affect the path.

**661. [Advanced | Source/API] Explain the BQL driver accounting contract.**  
Answer: The driver accounts bytes submitted to the TX queue and reports bytes completed when descriptors are reclaimed, using the netdev queue helpers appropriate to that kernel/driver. Incorrect counts cause starvation or excess device queueing.

**662. [Advanced | Source/API] Where do you trace qdisc dequeue into a NIC driver?**  
Answer: Start in net/core/dev.c and qdisc operations, follow the selected dequeue path to ndo_start_xmit(), then inspect the driver's descriptor mapping, doorbell, completion and queue stop/wake logic.

**663. [Advanced | Source/API] Why must a driver not blindly reset BQL counters during NIC reset?**  
Answer: Old DMA/IRQ/NAPI completions may still report bytes against reinitialized queue state. Quiesce submissions and hardware DMA, synchronize asynchronous contexts, retire descriptors, then reset accounting and restart with a valid queue generation.

**664. [Staff | Debugging] Throughput is high but p99 rises under a bulk NVMe/TCP flow. How do you isolate qdisc delay?**  
Answer: Capture qdisc backlog/sojourn and drops/marks, NIC TX queue stats, TCP RTT/retransmits, socket pressure and block/NVMe completion times. Compare controlled policies with identical flow mix and report p50/p99/p99.9.

**665. [Staff | Debugging] DMIC XRUNs coincide with a NIC queue backlog. Is fq_codel the fix?**  
Answer: Not necessarily. Correlate audio period deadlines, IRQ/softirq CPU placement, DRAM/interconnect contention, DSP DMA and packet queue delay. qdisc controls packet queues, not memory bandwidth or firmware scheduling. Use controlled A/B tests.

**666. [Staff | Architecture/design] Design a bounded QoS policy for NVMe/TCP bulk traffic sharing a SoC with audio.**  
Answer: Compare fq/fq_codel, per-class shaping, CPU/IRQ affinity and platform interconnect QoS. Measure throughput, p99.9, audio period misses, fairness, CPU, memory and power. State that software qdisc cannot alone guarantee hardware DMA deadlines.

Cross-links: [Lesson 54 — qdisc, AQM, ECN and BQL](lessons/00-foundations/lesson-54-linux-qdisc-traffic-control-aqm-ecn-bql-backpressure.md); Lessons 52–53; NAPI, DMA, NIC driver lifecycle, NVMe/TCP and audio/DSP.


## Lesson 55 — Network device TX/RX lifecycle and queue correctness (Questions 667–676)

**667. [Fundamental | Beginner] What does NETDEV_TX_OK mean, and who owns the skb afterward?**  
Answer: The driver consumed the skb. It must eventually free/release it exactly once, normally after hardware completion or a proven abort/quiescence path.

**668. [Fundamental | Intermediate] When may ndo_start_xmit() return NETDEV_TX_BUSY?**  
Answer: When it cannot accept the skb and has not consumed or partially submitted it. The stack may retry; mapping/descriptor state must be rolled back if any preparation occurred.

**669. [Fundamental | Intermediate] Why is coherent descriptor memory not enough to guarantee safe DMA publication?**  
Answer: Coherency addresses visibility, not ordering. Descriptor fields must become visible before ownership/doorbell according to the device contract; streaming packet buffers separately obey DMA map/sync rules.

**670. [Fundamental | Advanced] What does NAPI budget exhaustion indicate?**  
Answer: Polling used its allowed work budget; it does not prove the RX ring is empty. The poll must remain scheduled when work may remain.

**671. [Source/API | Advanced] What ownership transition should a driver document around dma_map_single() and completion?**  
Answer: CPU prepares packet; successful mapping establishes DMA address and device ownership protocol; descriptor publication gives hardware access; completion/quiescence ends device access; unmap/sync and release follow. Check mapping errors and preserve exact length/direction.

**672. [Source/API | Advanced] How do netdev_tx_sent_queue() and netdev_tx_completed_queue() relate to BQL?**  
Answer: They report bytes submitted to and completed by a TX queue, allowing dynamic outstanding-byte limits. They do not stop DMA or prove descriptor retirement; GSO/accounting semantics must match the networking core.

**673. [Source/API | Staff] Why can queue stop followed by a concurrent completion wake lose progress?**  
Answer: The producer may stop after completion has already woken the queue. A stop/recheck protocol under the chosen queue/ring synchronization ensures either producer sees capacity or completion observes a stopped queue and wakes it.

**674. [Debugging | Staff] TX timeout occurs after NIC reset, and an old completion appears to free a newly allocated skb. What do you inspect?**  
Answer: Queue freeze, hardware DMA quiescence, IRQ/NAPI/work synchronization, descriptor cookie/generation, ring reinitialization order and exact-once reclaim. A software epoch alone cannot distinguish stale hardware entries unless reset guarantees old descriptors are gone or hardware carries a generation/cookie.

**675. [Debugging | Staff] RX corruption appears only under load with page_pool and XDP enabled. How do you isolate it?**  
Answer: Audit DMA direction/sync, descriptor barriers, page-pool recycle, skb/XDP references, redirect completion, ring refill and reset paths. Use DMA API debugging, IOMMU faults, KASAN/KCSAN and controlled copybreak versus page-pool A/B tests.

**676. [Architecture/design | Staff] Choose a single global TX lock or per-queue locks for a multi-queue SoC NIC.**  
Answer: Global locking simplifies ordering but serializes CPUs and harms locality; per-queue locking scales but needs explicit reset coordination, lock order and queue ownership. Compare throughput, tail latency, cacheline contention, power, implementation complexity and maintainability; validate with multi-queue stress and lockdep.

Cross-links: [Lesson 55 — NIC TX/RX lifecycle](lessons/00-foundations/lesson-55-linux-network-device-tx-rx-driver-lifecycle-queue-correctness.md); Lessons 14, 17, 18, 52–54; Capstones 13 and 15.


## Lesson 56 — XDP, AF_XDP, page_pool and zero-copy (Questions 677–686)

**677. [Fundamental | Beginner] Difference between XDP and AF_XDP?** Answer: XDP is an early packet-processing hook/action model; AF_XDP is a socket interface exchanging frames with userspace through UMEM and rings.

**678. [Fundamental | Intermediate] Name the four AF_XDP rings.** Answer: FILL supplies free RX frames; RX publishes received frames; TX submits userspace frames; COMPLETION returns TX frames after the kernel/driver no longer needs them.

**679. [Fundamental | Intermediate] Why does zero-copy still require DMA synchronization?** Answer: It removes a payload copy, not device/CPU ownership transitions. DMA direction, cache maintenance, mapping lifetime and descriptor ordering still apply.

**680. [Fundamental | Advanced] What does NEED_WAKEUP coordinate?** Answer: It signals when userspace must explicitly kick a queue, avoiding needless syscalls and stalled progress. Ring ordering and documented helpers remain essential.

**681. [Source/API | Advanced] How verify AF_XDP selected zero-copy?** Answer: Query the supported socket option such as XDP_OPTIONS_ZEROCOPY after bind; do not infer mode from bind success or a request flag.

**682. [Source/API | Staff] Why can an XDP redirect buffer outlive NAPI poll?** Answer: Redirect batching and downstream references can retain frames. Flush and reference lifetime must be honored before recycling or destroying RX resources.

**683. [Source/API | Staff] What must be checked when binding UMEM?** Answer: Chunk size/alignment, headroom, frame layout, multi-buffer capability, queue support, DMA mapping and MTU/program reconfiguration constraints.

**684. [Debugging | Staff] IOMMU fault after AF_XDP TX completion: what inspect?** Answer: IOVA, map size/direction, descriptor address/length, completion semantics, unmap timing, queue reset and stale completions. Correlate frame IDs and IOMMU logs.

**685. [Debugging | Staff] RX corruption after interface removal with redirect enabled?** Answer: Audit DMA quiescence, IRQ/NAPI/redirect drain, XDP RXQ unregister, page_pool teardown, outstanding references and exact-once recycle. Use sanitizers and DMA API debugging.

**686. [Architecture/design | Staff] Copy mode, driver zero-copy or shared page_pool provider?** Answer: Compare portability/simplicity, CPU and memory bandwidth, driver-specific lifetime complexity and generic API risk. Measure cycles/packet, p99, retained memory and power; proposed provider work is not baseline API.

Cross-links: Lesson 56 (XDP/AF_XDP/page_pool), Lessons 17–18 and 52–55; DMA/IOMMU, NAPI, BPF and driver lifecycle.


## Lesson 57 — BPF verifier, maps, BTF and CO-RE (Questions 687–696)

**687. [Fundamental | Beginner] What safety properties does the BPF verifier establish?**  
Answer: It checks permitted control flow, pointer provenance/bounds, initialized stack, helper/kfunc contracts, references and program-type constraints. It does not prove policy correctness or hardware behavior.

**688. [Fundamental | Intermediate] Why is a map-value pointer not interchangeable with a scalar?**  
Answer: The verifier tracks pointer provenance and bounds; arithmetic and dereference are restricted to the referenced map value and lifetime.

**689. [Fundamental | Intermediate] What are BTF and CO-RE, and what do they not guarantee?**  
Answer: BTF describes types; CO-RE relocates selected object references against target BTF. It does not guarantee semantic compatibility, helper availability or driver/offload support.

**690. [Fundamental | Advanced] Why can a verifier reject a program that appears safe to a human?**  
Answer: The abstract state may not prove bounds, nullability, initialization or bounded control flow on every path; simplify branches and supply dominating checks.

**691. [Source/API | Advanced] Trace BPF_PROG_LOAD from userspace to verifier. What metadata matters?**  
Answer: Program type, expected attach type, instructions, license, BTF/func info, flags and verifier log settings; follow syscall dispatch into the pinned kernel's BPF load/verifier path.

**692. [Source/API | Staff] When is a PERCPU map preferable to a shared HASH for packet counters?**  
Answer: Per-CPU updates reduce cacheline contention; userspace must aggregate snapshots and account for memory proportional to CPUs and entries.

**693. [Source/API | Staff] Why does pinning a map not solve schema migration?**  
Answer: Pinning extends object reachability/lifetime, not semantic compatibility. Version key/value layouts and implement explicit migration or rollback.

**694. [Debugging | Staff] A CO-RE object loads on one distribution but fails on another. How diagnose?**  
Answer: Capture target BTF, relocation logs, libbpf version, object BTF and missing field/type semantics; distinguish absent BTF, relocation mismatch and unavailable helper/attach support.

**695. [Debugging | Staff] A production XDP event stream loses records and raises packet latency. What investigate?**  
Answer: Ring reservation failures, consumer lag, event size/rate, map contention, per-packet atomics, CPU placement and memory pressure. Sample/aggregate and expose loss counters.

**696. [Architecture/design | Staff] Choose global counters, per-CPU maps or ring-buffer events for high-rate telemetry.**  
Answer: Global counters are simple but contend; per-CPU maps scale but need aggregation; ring events preserve detail but can backpressure and perturb latency. Compare memory, fidelity, CPU cost, p99 and operational complexity.

Cross-links: Lesson 57 (verifier/BTF/CO-RE/production XDP), Lessons 55–56 (netdevice/XDP/AF_XDP), BPF/security/tracing and driver lifecycle.


## Lesson 58 — BPF tracing and production observability (Questions 697–706)

**697. [Fundamental | Beginner] When prefer a static tracepoint over a kprobe?** Answer: A tracepoint names a semantic event and exposes event fields; a kprobe follows an implementation symbol/instruction that can move or inline. Verify availability and format on the target kernel.

**698. [Fundamental | Intermediate] What does fentry/fexit use for typed attachment?** Answer: BTF function/type information and tracing infrastructure. It still depends on target BTF/function/attach availability and is not a stable cross-version function ABI.

**699. [Fundamental | Intermediate] Compare BPF ringbuf and perf-event output.** Answer: Ringbuf has shared multi-producer reservation ordering; perf-event output uses per-CPU channels. Both can lose data under pressure; ordering and CPU locality differ.

**700. [Fundamental | Advanced] Why is a per-CPU histogram not a globally atomic snapshot?** Answer: CPUs update independently and userspace reads them at different times. Aggregation reduces contention but produces a time-skewed observation.

**701. [Source/API | Advanced] How inspect a tracepoint context layout safely?** Answer: Read the target tracefs event format and use matching BPF context definitions. Never copy offsets from another kernel.

**702. [Source/API | Staff] What lifetime objects must a libbpf tracing deployment track?** Answer: Program, link, map, FD, pinned object, perf event and userspace consumer are separate references. Define ownership, close/unpin order, partial-load unwind and rollback.

**703. [Source/API | Staff] When use fentry rather than kprobe/kretprobe?** Answer: Prefer fentry/fexit when BTF and a suitable function boundary exist; verify semantics and measure overhead. Prefer tracepoints when semantic stability matters more.

**704. [Debugging | Staff] Ring-buffer events disappear during a network burst. What investigate?** Answer: Reservation failures, consumer lag, capacity, event size/rate, CPU scheduling and contention. Export loss counters and compare aggregation/sampling.

**705. [Debugging | Staff] Audio XRUNs appear only with detailed probes enabled. How prove observer effect?** Answer: A/B no-probe, tracepoint, fentry and kprobe runs; measure cycles, wake-to-run, IRQ/NAPI delay, loss and p99 period latency.

**706. [Architecture/design | Staff] Choose a detailed ring-buffer timeline or per-CPU histograms.** Answer: Timeline gives correlation but costs bandwidth and perturbs hot paths; histograms bound overhead but lose individual causality/global order. Aggregate by default and enable short filtered capture with loss accounting.

Cross-links: Lesson 58; Lessons 55–57; tracing, BTF, BPF, audio/DSP and driver lifecycle.


## Lesson 59 — BPF CO-RE production tooling and kernel telemetry pipeline (Questions 707–716)

**707. [Fundamental | Beginner] What are the distinct open, load and attach phases in a libbpf skeleton lifecycle?**  
Answer: Open parses/creates the userspace object and permits configuration; load creates maps and invokes kernel program loading/verifier; attach connects loaded programs to hooks and creates link/reference state.

**708. [Fundamental | Intermediate] Why is CO-RE relocation not equivalent to runtime API compatibility?**  
Answer: CO-RE adjusts supported type/field references using target BTF. It does not guarantee helper/kfunc, attach type, tracepoint semantics, permission or behavioral compatibility.

**709. [Fundamental | Intermediate] Why must a telemetry event carry an explicit version and size?**  
Answer: Producers and consumers can be upgraded independently. A versioned, length-checked header allows compatible decoding, safe rejection of unknown mandatory formats and bounded parsing.

**710. [Fundamental | Advanced] What does a BPF ring-buffer reservation failure mean?**  
Answer: The non-blocking reservation could not obtain space (for example capacity/consumer lag or reservation contention). Count it and apply a bounded sampling/aggregation policy; never spin in a hot hook.

**711. [Source/API | Advanced] What is the responsibility split between a generated skeleton and libbpf?**  
Answer: Skeleton gives object-specific typed fields and lifecycle wrappers; libbpf performs object/map/program/link operations. The skeleton is generated from a particular ELF and must be regenerated when its object interface changes.

**712. [Source/API | Staff] Why is destroying a skeleton not proof that a pinned map was removed?**  
Answer: Pins and other open references independently retain kernel objects. Define pin ownership, unpin policy and compatibility/migration; FD close only drops that reference.

**713. [Source/API | Staff] Design telemetry loss accounting across BPF producer and userspace exporter.**  
Answer: Separate attempted, reserved/submitted, decoded, userspace-queue accepted, exported and persisted counts. Expose reserve failures, consumer lag and downstream drops; avoid a single ambiguous lost counter.

**714. [Debugging | Staff] After a daemon upgrade, records decode as corrupted although BPF loads successfully. What do you inspect?**  
Answer: Compare producer/consumer schema versions, declared size versus actual sample length, alignment, endian assumptions, stale pinned maps, object build ID and partial rollout. Reject unknown mandatory versions and test old/new combinations.

**715. [Debugging | Staff] Telemetry drops and DMIC XRUNs rise during NVMe/TCP bursts. How isolate the observer effect?**  
Answer: A/B no instrumentation, tracepoint, fentry and kprobe; measure event rate, ring reservation failures, callback/export backlog, CPU/cache contention, IRQ-to-wakeup and audio period latency. Reduce event volume or use per-CPU aggregates.

**716. [Architecture/design | Staff] Choose shared ringbuf, sharded ringbufs or per-CPU aggregates for fleet telemetry.**  
Answer: Shared ringbuf simplifies cross-CPU reservation order but can contend and exhibit head-of-line effects; sharding scales but weakens global order and complicates merge; per-CPU aggregates bound overhead but lose event-level causality. Decide from required ordering, event rate, memory, p99 and operator needs.

Cross-links: Lesson 59 (libbpf deployment, schemas, transport, loss accounting and rollback), Lessons 57–58 (verifier, BTF/CO-RE and tracing), BPF/security and driver lifecycle.



## Lesson 60 — Production eBPF operations and fleet deployment (Questions 717–726)

**717. [Fundamental | Beginner] Why does a bpffs pin survive the process that created it?**  
Answer: A pin is a filesystem reference to a kernel BPF object. Closing the creating process's FD drops only that reference; other FDs/pins can retain the object. Pin lifetime is distinct from process lifetime.

**718. [Fundamental | Intermediate] Why is a PID file insufficient for BPF crash recovery?**  
Answer: A PID can be stale/reused and says nothing about kernel link/map references. Reconcile actual agent-owned pins, object/link state and generation metadata.

**719. [Fundamental | Intermediate] What does CO-RE not guarantee across vendor kernels?**  
Answer: It relocates supported type/field accesses using target BTF. It does not guarantee helper/kfunc availability, attach type, permissions, configuration or semantic compatibility.

**720. [Fundamental | Advanced] Why must map schema identity include more than key/value byte sizes?**  
Answer: Type, flags, BTF identity, max_entries, inner-map contract and semantic meaning affect compatibility. Equal-sized values can encode different semantics.

**721. [Source/API | Advanced] Explain BPF_OBJ_PIN and BPF_OBJ_GET ownership implications.**  
Answer: Pin creates a bpffs reference and get obtains an FD reference. Both affect reachability; permissions and mount/LSM context govern access. Neither provides a schema migration protocol.

**722. [Source/API | Staff] Design a loader/collector privilege boundary.**  
Answer: Privileged loader performs narrowly scoped preflight/load/attach/reconcile; collector gets only required map/link FDs or a constrained IPC stream. Audit FD transfer, restart and partial-failure cleanup.

**723. [Source/API | Staff] What belongs in a production BPF compatibility manifest?**  
Answer: Kernel build/release, architecture/config, BTF identity, helpers/kfuncs/attach types, LSM/lockdown/capability policy, libbpf/bpftool/clang versions, object hash and event/map schema versions.

**724. [Debugging | Staff] After daemon crash, stale pins remain and the new daemon sees unexpected map values. How recover?**  
Answer: Enumerate only owned pin roots; validate object type, generation, schema/BTF/flags and active links. Do not delete by PID/name alone. Migrate incompatible state to a new map or reset only reconstructible state.

**725. [Debugging | Staff] A canary rollout loads on one kernel but fails on a vendor LTS kernel. What evidence separates compatibility from permission failure?**  
Answer: Capture BTF and relocation logs, verifier log, helper/attach probe, config, credentials/capabilities, LSM/lockdown audit and exact object/tool versions. Do not infer from release string alone.

**726. [Architecture/design | Staff] Choose in-place map migration, dual-map migration or reset for a fleet schema change.**  
Answer: In-place only for genuinely compatible semantics/layout; dual-map gives safer rollback at memory/complexity cost; reset is only for reconstructible ephemeral state. Include CPU-scaled memory and independent producer/consumer rollout.

Cross-links: Lesson 60 (operations, pins, schema, security, fleet rollout), Lessons 57–59 (verifier, tracing, CO-RE pipeline), driver lifecycle and BPF security.


## Lesson 61 — BPF security, LSM, capabilities and multi-tenant isolation (Questions 727–736)

**727. [Fundamental | Beginner] Why does verifier acceptance not mean a BPF program is authorized?**  
Answer: The verifier checks safety properties of bytecode; credentials/capabilities, command/program-type checks, LSM policy and attach-target checks independently govern admission and use.

**728. [Fundamental | Intermediate] Compare CAP_BPF, CAP_PERFMON and CAP_SYS_ADMIN.**  
Answer: They represent distinct privilege domains. Exact BPF command and program-type checks vary by kernel revision/configuration; CAP_BPF is not a universal permission for every load or attach operation, and older paths may retain broader checks.

**729. [Fundamental | Intermediate] What does BPF LSM add to Linux security?**  
Answer: Verified BPF programs can implement policy at defined LSM hooks. It is a programmable LSM mechanism, not a replacement for verifier, capabilities, SELinux/AppArmor or the LSM framework.

**730. [Fundamental | Advanced] Why is a BPF token not a generic sandbox?**  
Answer: It delegates only authority represented by supported token attributes/checks. It does not automatically constrain every helper, attach target, map operation, resource budget or semantic behavior; verify exact target-kernel support.

**731. [Source/API | Advanced] Trace the conceptual BPF load authorization path.**  
Answer: bpf() command dispatch and command-specific permission checks, relevant LSM admission, program-type/expected-attach validation, verifier (bpf_check), allocation/JIT and FD publication. Exact ordering is command- and revision-specific; inspect kernel/bpf/syscall.c and verifier call sites.

**732. [Source/API | Staff] Why must load and attach authorization be reviewed separately?**  
Answer: Load creates executable BPF state; attach grants influence over a specific hook/target. A program may be loadable but not attachable to a particular device, cgroup, tracing target or LSM hook.

**733. [Source/API | Staff] How should a BPF LSM policy handle missing or stale map state?**  
Answer: Define fail-open/fail-closed semantics per hook and boot phase, validate policy generation, bound lookup/work and audit decisions. Never let accidental map absence silently become allow for a security-sensitive operation.

**734. [Debugging | Staff] A tenant can load a BPF program but attach fails with EPERM. What evidence do you collect?**  
Answer: Exact command/program/attach type, target identity, credentials and user namespace, effective capabilities, kernel config/version, active LSMs/order, lockdown, audit records, token attributes and verifier log. Do not label every EPERM a capability problem.

**735. [Debugging | Staff] A BPF LSM policy update intermittently allows an operation during rollout. How investigate?**  
Answer: Examine multi-key update windows, generation selection, RCU/refcount lifetime, in-flight hook semantics and default map-miss behavior. Use immutable policy generations with an explicit activation point and stress concurrent readers/updaters.

**736. [Architecture/design | Staff] Design multi-tenant BPF delegation without giving every tenant CAP_SYS_ADMIN.**  
Answer: Use a trusted package/admission plane, narrowly scoped supported delegation, attach-target validation, tenant-owned maps/links, bounded memory/event budgets, unprivileged collectors, audit and generation-safe rollback. Explicitly separate kernel-enforced constraints from control-plane policy.

Cross-links: Lesson 61 (BPF authorization, LSM, capabilities, tokens, policy and isolation), Lessons 57–60 (verifier, tracing, CO-RE and operations), Lesson 35 (security foundations) and driver lifecycle/capstone.


## Lesson 62 — Linux LSM architecture, SELinux, AppArmor, Landlock and IPE (Questions 737–746)

**737. [Fundamental | Beginner] What problem does the Linux Security Modules framework solve?**  
Answer: It provides common security hook points so MAC, sandbox and integrity systems can mediate kernel operations without hard-coding each policy engine into every subsystem. LSMs are built-in/configured and initialized, not ordinary unloadable modules.

**738. [Fundamental | Intermediate] How does LSM stacking combine access-control decisions?**  
Answer: For common integer-returning hooks, a denial remains a denial; a later allow does not grant authority denied by another LSM. Hook ordering can still affect side effects, audit and hook-specific behavior. Inspect the dispatcher and exact hook contract.

**739. [Fundamental | Intermediate] Compare SELinux, AppArmor, Landlock and IPE.**  
Answer: SELinux uses labels/types and policy; AppArmor uses profiles and path-aware mediation; Landlock lets tasks add scoped restrictions; IPE evaluates integrity properties such as verity/boot provenance. They solve different policy problems.

**740. [Fundamental | Advanced] Why is an LSM hook not necessarily called for every operation on an already-open file?**  
Answer: Authorization can occur at multiple lifecycle points. Open-time checks do not automatically revoke an existing file descriptor; later read/write/mmap/ioctl paths may have their own checks. Trace the actual VFS and subsystem call paths.

**741. [Source/API | Advanced] Trace how an LSM registers and dispatches a hook.**  
Answer: Inspect the module's hook array, security_add_hooks(), hook signatures in include/linux/lsm_hook_defs.h and wrappers/dispatch in security/security.c. Registration occurs during LSM initialization; hook lists are not ordinary runtime unload targets.

**742. [Source/API | Staff] Explain the distinction between security_inode_permission(), security_file_open() and security_file_permission().**  
Answer: They mediate different phases/objects in VFS access. Their invocation depends on the operation and cache/path semantics. Do not substitute one for another; inspect the exact v7.4-rc6 call sites and hook contracts.

**743. [Source/API | Staff] What is IPE's policy activation model and why is it not the same as SELinux policy reload?**  
Answer: IPE deploys policies through its securityfs interface and explicitly activates one policy; policy properties and integrity operations differ from SELinux labels/types and policy semantics. Use each module's documented lifecycle and rollback contract.

**744. [Debugging | Staff] A service gets EACCES after adding Landlock while SELinux reports allow. How isolate the cause?**  
Answer: Reproduce in the same task/domain and mount namespace; inspect inherited Landlock ruleset/ABI, DAC, active LSM list/order, AppArmor/SELinux audit, mount flags, object identity and exact syscall. One LSM's allow does not override another restriction.

**745. [Debugging | Staff] A signed DSP firmware image passes IPE but the DSP refuses to boot. What next?**  
Answer: Check chip revision, firmware ABI, segment/entry-point bounds, reserved memory, clock/reset sequence, mailbox handshake and device logs. Integrity provenance does not prove hardware compatibility or DMA safety.

**746. [Architecture/design | Staff] Design defense in depth for a multi-tenant SoC gateway with PCIe and audio DSP devices.**  
Answer: Combine system MAC for service/device access, Landlock task restrictions, seccomp for syscall surface, IPE/module/firmware integrity, IOMMU/device isolation and driver-level reset/DMA quiescence. Define audit, policy generation, staged rollout, failure behavior and recovery; do not treat any LSM as a hardware DMA firewall.

Cross-links: Lesson 62 (LSM architecture and policy lifecycle), Lesson 61 (BPF security/delegation), Lesson 35 (security foundations), Lessons 16–18 (device model/IRQ lifecycle), Lessons 27–30 (audio/firmware/power) and driver lifecycle/capstone.


## Lesson 63 — Linux integrity architecture (Questions 747–756)

**747. [Fundamental | Beginner] Distinguish IMA measurement from IMA appraisal.**  
Answer: Measurement records file/event digests and may extend TPM PCRs; appraisal evaluates a policy and can deny an operation. A measurement-only rule is not enforcement.

**748. [Fundamental | Intermediate] What does EVM protect, and why is it complementary to IMA?**  
Answer: EVM protects selected security-relevant metadata/xattrs (including integrity and MAC metadata) using HMAC or signatures. IMA addresses file content measurement/appraisal. Neither replaces the other.

**749. [Fundamental | Intermediate] Compare fs-verity and dm-verity.**  
Answer: fs-verity verifies individual immutable files via Merkle trees on supported filesystems; dm-verity verifies blocks of a read-only block device. Both require a trusted/authenticated root digest.

**750. [Fundamental | Advanced] Why is a TPM measurement not itself a policy decision?**  
Answer: PCR extension records what was measured; a relying-party verifier evaluates quote, nonce, event log and expected state. IMA appraisal/IPE or another enforcement mechanism makes local access decisions.

**751. [Source/API | Advanced] Trace FS_IOC_ENABLE_VERITY and explain the LSM notification commit point.**  
Answer: Filesystem enablement builds/persists verity metadata and transitions the inode to verity-protected state. Notify LSM integrity state only after success; earlier notification can leave stale trusted state if enablement fails.

**752. [Source/API | Staff] Explain how IMA, EVM and IPE can consume fs-verity information without being the same subsystem.**  
Answer: fs-verity provides per-file digest/read verification; IMA can measure/appraise its digest; EVM protects metadata; IPE can authorize based on fs-verity digest/signature properties. Their policy and trust-anchor responsibilities remain distinct.

**753. [Source/API | Staff] Why is RCU appropriate for the IPE dm-verity root-hash fix?**  
Answer: The policy evaluation reader already executes under an RCU read-side critical section; publishing a new pointer and deferring old-object reclamation until a grace period prevents concurrent readers dereferencing freed memory.

**754. [Debugging | Staff] IPE reports a signed fs-verity file as trusted after FS_IOC_ENABLE_VERITY failed. What is the likely class of bug?**  
Answer: Integrity notification occurred before the filesystem operation committed. Inspect enablement error paths, xattr-space failure, inode state and security_inode_setintegrity() ordering; test failure/retry.

**755. [Debugging | Staff] DSP firmware signature verifies but remoteproc boot fails. What evidence is needed?**  
Answer: Record digest/key/policy result, firmware version and target chip revision, ABI, memory layout, IOMMU mappings, reset/clock sequencing, boot status and mailbox/RPMsg handshake. Signature validity proves neither compatibility nor successful execution.

**756. [Architecture/design | Staff] Choose fs-verity, dm-verity, IMA appraisal and userspace verification for an immutable rootfs plus independently updated DSP models.**  
Answer: dm-verity for immutable root block image; fs-verity for individual model files on writable storage; authenticate fs-verity digest through IMA/IPE or trusted userspace; define firmware signature, rollback and chip/ABI checks. Compare update granularity, read cost, key management and recovery.

Cross-links: Lesson 63 (IMA/EVM/fs-verity/dm-verity/firmware trust), Lesson 62 (LSM/IPE), Lesson 61 (BPF/LSM authority), driver lifecycle/capstone (firmware verification and DMA-safe recovery).

## Lesson 64 — Secure Boot and SoC trust chain (Questions 757–766)

**757. [Fundamental | Beginner] What are UEFI PK, KEK, db and dbx?**  
Answer: PK establishes platform owner authority; KEK authorizes signature-database updates; db contains allowed image signatures/hashes; dbx contains revoked/forbidden signatures/hashes. Exact authenticated-variable semantics are defined by UEFI.

**758. [Fundamental | Intermediate] Secure Boot versus measured boot?**  
Answer: Secure Boot authorizes/rejects images before execution; measured boot extends measurements into TPM PCRs and records events. Measurement alone does not block execution; verification alone does not provide the same remote event history.

**759. [Fundamental | Intermediate] Does MOK enrollment make a certificate trusted by every Linux verifier?**  
Answer: No. Propagation into kernel keyrings is explicit and config/distribution dependent. Module signing, kexec, IMA appraisal and firmware verification can use different trust sources.

**760. [Fundamental | Advanced] Why does a valid DSP firmware signature not prove safe execution?**  
Answer: It proves authenticity under a key/policy, not chip stepping, ABI, segment bounds, rollback freshness, memory map, IOMMU isolation, cache visibility or successful boot/IPC handshake.

**761. [Source/API | Advanced] Trace module-signature verification during finit_module().**  
Answer: The loader parses module ELF/signature trailer, verifies against configured trusted keyrings/blacklist and applies enforcement before normal module initialization. Inspect kernel/module/main.c and target config.

**762. [Source/API | Staff] Why analyze kexec_file_load() separately from legacy kexec_load()?**  
Answer: Image formats, kernel-side file access, signature checks, architecture support, lockdown and distro policy differ. Secure Boot does not imply identical enforcement for every kexec route.

**763. [Source/API | Staff] How should a remote verifier validate a TPM quote?**  
Answer: Verify attestation-key signature and fresh nonce, selected PCRs/bank, replay event log, compare reconstructed PCRs with quote, then evaluate expected measurements, device identity and policy.

**764. [Debugging | Staff] A MOK-enrolled module is still rejected. What do you inspect?**  
Answer: Signer/hash algorithm, kernel config/enforcement, actual keyring contents, shim-to-kernel propagation, blacklist/revocation, lockdown and distro patches. Enrollment UI is not proof of verifier trust.

**765. [Debugging | Staff] DSP signature succeeds but remote processor times out after reset release. How investigate?**  
Answer: Preserve digest/key/policy result; inspect manifest, chip stepping/ABI, segment bounds, reserved memory, clocks/reset, IOMMU, cache sync, boot vector/status and mailbox handshake. Prove quiescence before freeing DMA-visible memory.

**766. [Architecture/design | Staff] Design anti-rollback for a multi-image Linux/DSP SoC.**  
Answer: Authenticate a manifest binding image digests, target/ABI/version; enforce protected monotonic version floor; stage A/B images; verify exact bytes; power-fail-safe commit; validate compatibility; protect recovery and define key rotation/revocation.

Cross-links: Lesson 64 (UEFI/Secure Boot/TPM/SoC trust), Lesson 63 (IMA/EVM/verity), Lesson 62 (LSM/IPE), Lessons 27–30 (audio/DSP/remoteproc/power), driver lifecycle/capstone.


## Lesson 65 — Kernel keyrings and Crypto API internals (Questions 767–776)

**767. [Fundamental | Beginner] Distinguish the Crypto API, key retention service and PKCS#7/X.509 parsers.**  
Answer: Crypto API supplies algorithm transforms; key retention stores typed key objects/keyrings and permissions/lifetime; parsers decode certificate/container formats. Consumer policy selects trust anchors and usage.

**768. [Fundamental | Intermediate] Why does successful PKCS#7 signature verification not prove the signer is trusted?**  
Answer: It proves mathematical consistency under a selected public key and validates internal chain relationships. The consumer must still match an acceptable trust anchor, usage and revocation/blacklist policy.

**769. [Fundamental | Intermediate] Compare shash, ahash, sig and akcipher transforms.**  
Answer: shash is synchronous hashing; ahash supports asynchronous hash requests; sig provides signature operations; akcipher handles asymmetric cipher operations. Their request, context, sleep and completion contracts differ.

**770. [Fundamental | Advanced] What is the difference between a key serial and cryptographic key identity?**  
Answer: A serial is a kernel handle scoped to key service lookup/lifetime; it is not a fingerprint or proof of trust. Identity encodings differ across X.509, PGP and other formats.

**771. [Source/API | Advanced] Trace PKCS#7 verification through digest, signer selection and public-key verification.**  
Answer: Inspect crypto/asymmetric_keys/pkcs7_verify.c: digest signed content/attributes, locate signer, validate signing-time rules where present, call public_key_verify_signature(), then validate internal chain. External trust-anchor matching is a separate consumer step.

**772. [Source/API | Staff] When would verify_signature() differ architecturally from crypto_sig_verify()?**  
Answer: verify_signature() operates through a kernel key object/asymmetric subtype and its public_key_signature metadata; crypto_sig_verify() uses an explicit signature transform with key setup and raw operation buffers. Do not substitute without matching algorithm encoding and policy contract.

**773. [Source/API | Staff] How do keyring restrictions affect key linking and why are builtin_trusted and builtin_and_secondary_trusted distinct?**  
Answer: They constrain which signer keys can authorize links. The latter can include secondary trusted roots; actual availability and ca_keys behavior depend on config/kernel. Inspect the target's key restriction implementation and docs.

**774. [Debugging | Staff] A module's signature verifies with OpenSSL but finit_module() rejects it. What do you inspect?**  
Answer: Module signature trailer/format, signer certificate, trusted/secondary keyrings, blacklist, usage restriction, digest/provider config, kernel config, lockdown, distro key enrollment and kernel logs. OpenSSL success alone does not establish kernel trust.

**775. [Debugging | Staff] A DSP firmware signature succeeds, but an accelerator reset causes intermittent verification hangs or stale DMA. How investigate?**  
Answer: Separate CPU verification from hardware offload; trace request ownership, callback completion, DMA map/unmap, reset generation, IRQ synchronization, runtime-PM references and key/transform lifetime. Quiesce engine and callbacks before freeing buffers.

**776. [Architecture/design | Staff] Design secure firmware verification using a hardware key that never leaves its secure datastore.**  
Answer: Use a generic crypto transform when its set-key contract can represent the operation. If opaque key handles/provisioning cannot be expressed, define a narrowly scoped management UAPI plus registered transforms for operations they can represent. Bind manifest, payload digest, target/ABI and rollback floor; isolate key-management privileges and test reset, revoke and power failure.

Cross-links: Lesson 65 (keyrings, crypto transforms, PKCS#7/X.509), Lesson 64 (Secure Boot/keyrings/TPM), Lesson 63 (IMA/EVM/verity), Lessons 27–30 (firmware/IPC/power), and driver lifecycle/capstone.


## Lesson 66 — Crypto API implementation and hardware accelerator drivers (Questions 777–786)

**777. [Fundamental | Beginner] What is the distinction between a Crypto API algorithm, transform and request?**  
Answer: An algorithm is a registered implementation/contract; a transform is a consumer's configured instance; a request carries one operation's buffers, parameters and callback state.

**778. [Fundamental | Intermediate] Why is crypto_engine not a DMA engine?**  
Answer: It queues generic asynchronous requests and invokes driver operations. The driver still maps SG data, programs descriptors, handles IRQ/completion, PM, reset and hardware lifetime.

**779. [Fundamental | Intermediate] Compare shash and ahash.**  
Answer: shash is synchronous and runs in caller context; ahash supports asynchronous requests and completion. Context, flags, scatterlist handling and callback lifetime differ.

**780. [Fundamental | Advanced] Why must runtime PM span asynchronous hardware completion?**  
Answer: The device may access registers, clocks and interconnect while DMA remains active after dispatch returns. Releasing PM at submit return can gate hardware prematurely.

**781. [Source/API | Advanced] Trace crypto_engine request dispatch and completion.**  
Answer: Inspect crypto/crypto_engine.c: transfer enqueues crypto_async_request; pump selects request and invokes do_one_request; driver completion calls matching crypto_finalize_*; engine completes consumer request and schedules more work.

**782. [Source/API | Staff] What ownership must a DMA-backed AEAD request retain?**  
Answer: Request/transform/device refs, SG mappings and direction, descriptor cookie, IV/AAD/tag buffers, PM and interconnect refs, deadline/work state and a single terminal-completion claim.

**783. [Source/API | Staff] How should an accelerator handle -ENOSPC and backlog?**  
Answer: Bound queue depth; honor the selected Crypto API backlog/retry contract; do not spin or drop requests. Preserve order where required and report completion exactly once.

**784. [Debugging | Staff] A QCE request hangs only when autosuspend is enabled. What do you inspect?**  
Answer: Correlate queue dispatch, runtime-PM usage, autosuspend, clocks/interconnect vote, DMA submit/completion and callback. Hold the PM reference through hardware completion and verify every failure path balances it.

**785. [Debugging | Staff] Timeout and IRQ completion race during PCIe reset, producing double callbacks. How fix and validate?**  
Answer: Use a serialized terminal-state transition/generation, stop submissions, quiesce bus mastering, synchronize IRQ/work, claim each request once, unmap and release PM exactly once; stress injected timeout/reset/late IRQ under KASAN/KCSAN.

**786. [Architecture/design | Staff] Choose between crypto_engine, a driver-owned multi-queue and software fallback.**  
Answer: Compare request-size distribution, throughput/tail latency, CPU cycles, energy, queue contention, ordering, retry semantics, memory, multi-channel capability, reset complexity and upstream maintainability. Benchmark rather than assume hardware is faster.

Cross-links: Lesson 66 (Crypto API, crypto_engine, DMA/PM accelerator lifecycle), Lesson 65 (keyrings and signature verification), Lessons 63–64 (integrity/Secure Boot), Lessons 27–30 (audio/DSP/remoteproc/power), and driver lifecycle/capstone.

## Lesson 67 — Crypto provider selection (Questions 787–796)

**787. [Fundamental | Beginner] Distinguish algorithm name, driver name, transform and request.** Answer: Algorithm name identifies requested semantics; driver name identifies implementation; tfm is configured per-consumer state; request represents one operation and its buffers/state.

**788. [Fundamental | Intermediate] What does provider priority mean?** Answer: It participates in choosing among eligible implementations; it is not a benchmark, security rating or guarantee that every request shape is supported.

**789. [Fundamental | Intermediate] What is a Crypto API template?** Answer: A template composes or parameterizes child algorithms into an instance; child references, configuration and teardown have their own lifetime.

**790. [Fundamental | Advanced] Distinguish selection fallback from retry after an in-flight hardware failure.** Answer: Selection may choose another eligible provider. Replay requires proof that output, nonce, state and side effects are safe; AEAD and opaque keys make blind replay unsafe.

**791. [Source/API | Advanced] Trace crypto_alloc_skcipher to the selected implementation.** Answer: Follow API wrapper, type/mask matching, core lookup and manager/larval/module request behavior in the pinned source; inspect selected tfm metadata. Do not assume every release has an identical internal call graph.

**792. [Source/API | Staff] Which registration and capability constraints must a hardware provider advertise?** Answer: Algorithm/driver identity, priority, flags, context sizing, key/IV/auth limits, semantics and request capabilities; validate SG, alignment and execution-context restrictions.

**793. [Source/API | Staff] How do you review template instance lifetime?** Answer: Trace allocation, child references/transforms, parameter validation, registration unwind, unregister and free. Ensure child providers cannot disappear while used.

**794. [Debugging | Staff] Generic and hardware providers appear in /proc/crypto, but hardware is not selected. What do you inspect?** Answer: Names, priorities, flags/type-mask constraints, config/autoload, registration errors and allocator arguments. Log selected tfm metadata.

**795. [Debugging | Staff] Hardware fails on fragmented large requests and software fallback differs. How investigate?** Answer: Check SG/alignment/length limits, mapped versus original SG counts, IV/nonce/tag semantics and partial output. Never replay blindly; use trusted vectors and protect unauthenticated plaintext.

**796. [Architecture/design | Staff] Choose high-priority hardware, explicit driver-name selection or size-aware dispatch.** Answer: Compare portability, workload distribution, latency, throughput, CPU/energy, PM/queue overhead, failure semantics, opaque-key policy and maintainability; measure rather than assume.

Cross-links: Lesson 67 (provider selection, templates, fallback and testmgr), Lesson 66 (crypto_engine, DMA/PM), Lesson 65 (keyrings), Lessons 63–64 (integrity/Secure Boot), driver lifecycle/capstone.


## Lesson 68 — Crypto templates and composed constructions (Questions 797–806)

**797. [Fundamental | Beginner] Distinguish a crypto template, instance, spawn, tfm and request.**  
Answer: Template is a factory; instance is a registered composed algorithm; spawn holds a child-algorithm dependency; tfm is configured per-consumer runtime state; request is one operation and callback lifetime.

**798. [Fundamental | Intermediate] Why is an instance not the same object as a transform?**  
Answer: Instance describes/registers an algorithm construction. Each consumer allocates a tfm with its own child transforms and runtime context. Their lifetimes and failure paths differ.

**799. [Fundamental | Intermediate] What does AEAD require beyond encrypting bytes?**  
Answer: Correct AAD authentication, nonce/IV rules, tag length/placement, SG offsets/lengths, and no trusted plaintext release on authentication failure.

**800. [Fundamental | Advanced] Why can a composed construction be less efficient than a fused implementation?**  
Answer: Child dispatch, nested request/context, copies, SG walking and async completion add overhead; fused code can exploit hardware but duplicates logic and narrows portability.

**801. [Source/API | Advanced] Trace a template from parameter parsing through child acquisition to instance registration.**  
Answer: Inspect the concrete template plus crypto/algapi.c and algapi.h. Identify parser, spawn acquisition, initialized fields, registration point, error unwind and matching drop/free path. Do not assume all templates use identical helpers.

**802. [Source/API | Staff] How do child algorithm references protect a composed instance?**  
Answer: Spawn/dependency APIs hold the required algorithm relationship; tfm init creates child runtime state. Verify exact reference and teardown behavior in target tree; unregister must prevent new use and drain existing users.

**803. [Source/API | Staff] What must a composed AEAD implementation propagate and validate?**  
Answer: Key and child key constraints, authsize, IV/nonce contract, AAD/data/tag lengths, SG layout, request flags, alignment/context size and async completion semantics.

**804. [Debugging | Staff] Template allocation intermittently returns ENOENT after module load. What do you inspect?**  
Answer: Requested name/type/mask, template registration, manager/larval/module autoload, child name availability, dependency registration errors and kernel logs. /proc/crypto listing alone does not prove the requested composed instance can be built.

**805. [Debugging | Staff] Unload races with a child async completion and causes UAF. How fix?**  
Answer: Stop new allocation/submission, retain spawn/tfm/request ownership, drain outstanding work, synchronize callback/work/IRQ paths, then release child tfms and instance references. Stress with KASAN/KCSAN and fault injection.

**806. [Architecture/design | Staff] Choose child composition or dedicated fused AEAD implementation.**  
Answer: Compare semantic reuse, provider flexibility, latency/throughput, CPU/energy, copies, context/memory, async complexity, portability and upstream review burden. Measure realistic message sizes; fused hardware is not automatically faster or safer.

Cross-links: Lesson 68 (templates, spawns, AEAD and lifetime), Lesson 67 (provider selection/fallback), Lesson 66 (crypto_engine/DMA/PM), Lesson 65 (keyrings), Lessons 63–64 (integrity/Secure Boot), driver lifecycle/capstone.

## Lesson 69 — Crypto API testing, fuzzing, compliance and provider regression (Questions 807–816)

**807. [Fundamental | Beginner] Why is a known-answer test stronger than an encrypt/decrypt round trip?**  
Answer: A round trip can pass when encrypt and decrypt share the same defect. A KAT compares output against an independently specified expected value.

**808. [Fundamental | Intermediate] What does CONFIG_CRYPTO_SELFTESTS change in testmgr?**  
Answer: In the pinned v7.4-rc6 source, without it alg_test() is a no-op; registration does not prove self-tests ran.

**809. [Fundamental | Intermediate] Why does testmgr construct fragmented and misaligned scatterlists?**  
Answer: Providers must obey the API for SG segmentation, offsets, alignment and in-place/out-of-place layouts, not just a contiguous happy path.

**810. [Fundamental | Advanced] Why does a passing testmgr result not establish FIPS certification or side-channel resistance?**  
Answer: It covers selected functional vectors/configurations. Certification has formal module, environment and process requirements; side-channel resistance needs separate analysis and testing.

**811. [Source/API | Advanced] How does testmgr detect output overruns in the pinned source?**  
Answer: It poisons bytes beyond expected output and verifies the poison remains intact; it also compares output against vectors and checks SG metadata integrity.

**812. [Source/API | Staff] Explain the significance of CONFIG_CRYPTO_SELFTESTS_FULL and fuzz_iterations.**  
Answer: Full/slow coverage is conditional; the pinned source exposes a fuzz iteration parameter in that configuration (default 100). Check Kconfig and runtime parameters for the target build.

**813. [Source/API | Staff] How would you prove a test exercised the hardware provider rather than a generic implementation?**  
Answer: Record selected transform driver identity, registration/config, request flags/shape and device telemetry; algorithm presence or a successful generic KAT is insufficient.

**814. [Debugging | Staff] A crypto provider passes contiguous KATs but corrupts fragmented input crossing a page boundary. What next?**  
Answer: Reproduce with testmgr SG layouts; inspect mapped versus original nents, DMA direction, offsets, alignment, descriptor lengths and synchronization; use poison/KASAN and IOMMU fault logs.

**815. [Debugging | Staff] A request passes tests but hangs only when timeout races a late IRQ during reset. How investigate?**  
Answer: Add deterministic fault injection for IRQ/timeout/reset order, generation-tag cookies, exactly-once terminal state, DMA quiescence and callback/refcount assertions; run KCSAN/KASAN/lockdep where supported.

**816. [Architecture/design | Staff] How should a project balance fast selftests, full fuzzing and hardware regression?**  
Answer: Fast KAT/negative coverage at registration/CI, slower randomized/fuzz coverage in dedicated test jobs, and device-specific stress/PM/reset/performance qualification on hardware. Bound boot-time cost while retaining reproducible coverage and explicit gaps.

Cross-links: Lesson 69 (testmgr, fuzzing, provider validation and performance), Lesson 68 (templates/AEAD), Lesson 67 (provider selection/fallback), Lesson 66 (DMA/PM/async accelerator), Lesson 65 (keyrings), driver lifecycle/capstone.

## Lesson 70 — Crypto accelerator production qualification (Questions 817–826)

**817. [Fundamentals | Intermediate] Why can hardware AES-GCM be slower than software for small buffers?**  
Answer: Submission, runtime-PM wakeup, DMA mapping, queueing, interrupt and completion overhead can exceed the engine's compute time. Measure end-to-end latency by size.

**818. [Fundamentals | Intermediate] Does constant-time source prove a crypto accelerator is side-channel safe?**  
Answer: No. Shared caches/interconnects, queue timing, power/EM, errors, debug interfaces and provider microarchitecture remain in scope. State an explicit threat model.

**819. [Fundamentals | Advanced] Why is a timeout not proof that DMA has stopped?**  
Answer: It is a software deadline, not a hardware ownership transition. Halt/reset using documented semantics, establish bus-master quiescence and synchronize IRQ/work before unmapping/freeing.

**820. [Fundamentals | Advanced] What does a production qualification matrix add beyond KATs?**  
Answer: It covers SG layouts, boundaries, concurrency, PM, reset, IOMMU, PCIe recovery, security, performance distributions and failure injection; KATs prove only selected functional vectors.

**821. [Source/API | Advanced] What responsibilities remain with a driver when using crypto_engine?**  
Answer: DMA mapping, descriptors, device programming, PM/interconnect lifetime, IRQ/error handling, timeout/reset, quiescence and exactly-once completion remain driver responsibilities.

**822. [Source/API | Staff] How would you measure the hardware/software crossover point correctly?**  
Answer: Verify selected provider, bucket sizes and concurrency; measure p50/p95/p99, throughput, CPU cycles/byte, queue depth, PM transitions and energy under controlled frequency/thermal conditions.

**823. [Source/API | Staff] What must be synchronized before freeing a request after PCIe reset?**  
Answer: Stop submissions, stop hardware, prove DMA quiescence, synchronize IRQs/work/callbacks, resolve every request once, unmap DMA and release PM before freeing state.

**824. [Debugging | Staff] Hardware passes contiguous tests but corrupts page-crossing scatterlists. What is your investigation?**  
Answer: Compare original and mapped nents, SG offsets, DMA direction, descriptor lengths/alignment, cache synchronization and IOMMU faults; reproduce with fragmented/page-crossing vectors and sanitizers.

**825. [Debugging | Staff] A late IRQ arrives after timeout and a new request reused the slot. What is the likely design defect?**  
Answer: Missing generation/cookie validation or premature slot reuse. Serialize terminal state, reject stale generation completions and prove callback/DMA lifetime before reuse.

**826. [Architecture/design | Staff] Should a platform use always-hardware, always-software or size-aware dispatch?**  
Answer: Decide from measured workload crossover, key portability, error semantics, queueing, power and maintenance cost. Size-aware policy adds complexity and must never replay partially executed stateful operations unsafely.

Cross-links: Lesson 70 (performance, side channels, fault recovery and qualification), Lesson 69 (testmgr/fuzzing), Lesson 68 (AEAD/template lifetime), Lesson 66 (DMA/PM/async), driver lifecycle/capstone.


## Lesson 71 — Hardware accelerator power, thermal and interconnect co-design (Questions 827–836)

**827. [Fundamental | Beginner] How are runtime PM, OPP/devfreq, interconnect and thermal cooling different?**  
Answer: Runtime PM controls device active/suspended lifetime; OPP describes valid performance states; devfreq selects device performance; interconnect votes describe shared-fabric demand; thermal cooling constrains allowed performance. They coordinate but are not interchangeable.

**828. [Fundamental | Intermediate] Why can a runtime-active accelerator still operate below its maximum frequency?**  
Answer: Thermal caps, QoS limits, governor policy, regulator constraints, firmware permissions or unavailable OPPs may restrict the selected state. Active only means the runtime-PM state is active.

**829. [Fundamental | Intermediate] What is the difference between average and peak interconnect bandwidth votes?**  
Answer: Average represents sustained traffic demand; peak represents burst requirement. Exact units and provider interpretation must be checked in the target framework/provider. A vote is not automatically a hard reservation.

**830. [Fundamental | Advanced] Why must an asynchronous request retain PM and bandwidth ownership after submit returns?**  
Answer: Hardware/firmware may continue DMA or fetch descriptors after the submit function exits. Release resources only after the documented completion or proven abort/quiescence point.

**831. [Source/API | Advanced] When should a driver use pm_runtime_resume_and_get() versus pm_runtime_get_if_active()?**  
Answer: Use resume_and_get when the caller may sleep and must ensure the device is active; get_if_active only acquires a reference if already active and avoids initiating a resume. Context and exact API contract matter.

**832. [Source/API | Staff] How should a devfreq driver handle target updates racing runtime suspend?**  
Answer: Serialize suspend state and target updates, prevent register access while powered down, define pending-update behavior and apply/re-evaluate constraints on resume. Do not rely on an unsynchronized driver-private boolean.

**833. [Source/API | Staff] What is the purpose of an interconnect path vote, and what evidence proves the vote is effective?**  
Answer: It communicates average/peak bandwidth demand to the provider. Verify path acquisition, units, provider aggregation, return errors and observable hardware/provider state; do not infer a physical reservation from a successful API call alone.

**834. [Debugging | Staff] A GPU gets an SError when userspace changes devfreq limits during runtime suspend. How investigate?**  
Answer: Trace sysfs/governor/PM-QoS/cooling/OPP notifier callers into ->target(), correlate runtime-PM state and register accesses, then serialize or defer updates. Compare against the proposed devfreq suspend/update series; do not assume it is merged.

**835. [Debugging | Staff] Audio underruns occur only when a DSP mailbox reports command completion. The driver drops its ICC vote immediately. What do you verify?**  
Answer: Establish whether mailbox completion means accepted, processed, DMA complete or buffer reusable. Trace firmware queue and DMA ownership; retain bandwidth/PM resources until the documented final completion event.

**836. [Architecture/design | Staff] Compare fixed OPP, devfreq governor and workload-class QoS for a shared DSP/crypto/DRAM fabric.**  
Answer: Compare latency determinism, energy, fairness, transition overhead, thermal response, feedback stability, complexity and debuggability. Avoid per-client over-voting; use bounded votes, hysteresis and measured workloads. State the arbitration contract across shared consumers.

Cross-links: Lesson 71 (runtime PM, OPP/devfreq, clocks/regulators, ICC and thermal), Lesson 70 (accelerator qualification), Lesson 66 (async DMA/PM ownership), SoC power path and driver lifecycle/capstone.


---

## Lesson 72 — Runtime PM and System Sleep (Questions 837–846)

**Cross-link:** [Lesson 72](lessons/00-foundations/lesson-72-runtime-pm-system-sleep-device-links-wakeup-genpd-recovery.md)

### Fundamentals

**837. [Beginner] How do runtime PM and system sleep differ?**  
Answer checkpoint: Runtime PM independently suspends an idle device while the system remains operational. System sleep coordinates the device hierarchy for a global sleep/hibernate transition; callbacks and wake policy may differ.

**838. [Intermediate] What does a successful runtime_suspend callback promise?**  
Answer checkpoint: The device must no longer process data or communicate with CPUs/RAM until resumed. “Suspended” is a software contract about accessibility/operation, not merely a label for a low clock frequency.

**839. [Intermediate] Why prefer pm_runtime_resume_and_get() over pm_runtime_get_sync() in new code?**  
Answer checkpoint: resume_and_get() undoes its usage-count increment on failure. get_sync() historically increments even when resume fails, so callers must explicitly balance the reference.

**840. [Advanced] How do device links affect PM ordering?**  
Answer checkpoint: Supplier/consumer links express dependencies used by driver core for probe and PM ordering, including runtime and system-sleep sequencing. They do not prove device-internal DMA or firmware work is quiescent.

### Source/API and implementation

**841. [Advanced] Trace a runtime-PM get from public API to callback dispatch.**  
Answer checkpoint: Start in include/linux/pm_runtime.h, follow the exported helper into drivers/base/power/runtime.c, inspect usage-count/state checks and request serialization, then callback selection/dispatch. State the pinned revision and distinguish helper semantics from subsystem PM-domain callbacks.

**842. [Advanced] Why does the PM core use prepare/suspend/late/noirq phases?**  
Answer checkpoint: Prepare freezes topology changes and coordinates runtime PM; ordinary suspend quiesces devices; late/noirq phases permit final ordering after IRQ handlers are disabled. Resume phases reverse the dependency ordering. Noirq code must obey strict atomic/context constraints.

**843. [Staff] A DMA request is submitted asynchronously. Where should its PM reference be released?**  
Answer checkpoint: The request object owns the reference until completion or cancellation after proven hardware quiescence. Submit-return is not completion. Timeout, reset and remove must arbitrate one release owner.

### Real-world debugging

**844. [Staff] A DSP driver never autosuspends after an error. How do you investigate?**  
Answer checkpoint: Audit every get/put path, especially failed get_sync, async request ownership, timeout/cancel/reset and firmware crash. Inspect runtime_usage, runtime_status, last_busy/autosuspend delay and PM tracepoints. Check active child/device-link references; do not force suspend to hide a leak.

**845. [Staff] A wake event is lost when an audio controller resumes. What race do you investigate?**  
Answer checkpoint: Determine whether the wake IRQ is in an always-on domain; inspect latched status and clear/enable ordering, parent power, IRQ routing, wakeup-source reporting and when normal IRQ delivery is enabled. Reproduce events at each resume phase.

### Architecture/design trade-off

**846. [Staff] Should system resume restore every device to full power or preserve prior runtime-suspended state?**  
Answer checkpoint: Full-power restore is simpler and safer where firmware may lose wake events, device state may be uncertain, children need the supplier, or hibernation/reset occurred. Preserving suspended state can reduce energy/latency on tightly kernel-controlled paths only when physical state and dependency conditions are known. Document platform assumptions and test both paths.



## 15. Lesson 73 — PM QoS, wakeup latency, freezer and hibernation (Questions 847–856)

**847. [Beginner | Fundamentals] What does a PM QoS latency constraint mean?**  
Answer checkpoint: It expresses the maximum acceptable latency for the relevant PM QoS class. Policy must avoid states whose exit latency violates the active aggregate constraint. It is not itself a wakeup capability or a throughput request.

**848. [Beginner | Fundamentals] Distinguish wakeup-capable, wakeup-enabled and a wakeup event.**  
Answer checkpoint: Capability describes hardware/platform ability; enabled is policy; an event is an observed signal accounted by the wakeup framework. The functional device may remain powered off while an always-on wake detector is active.

**849. [Intermediate | Fundamentals] Why does freezing userspace not stop a DMA engine?**  
Answer checkpoint: The freezer controls task execution, not bus masters or remote firmware. Drivers must stop submissions and establish device/firmware quiescence independently before releasing DMA-visible memory.

**850. [Intermediate | Fundamentals] Compare suspend-to-idle, platform deep suspend and hibernation.**  
Answer checkpoint: s2idle is software-coordinated idle; deep suspend hands more state control to platform/firmware mechanisms; hibernation saves a memory image to persistent storage and restores it during a later boot. Availability and semantics are platform dependent.

**851. [Intermediate | Source/API] Trace a PM QoS request from creation to policy effect and removal.**  
Answer checkpoint: Identify the exact QoS class, add/update/remove API, aggregate request state and policy consumer. Do not conflate CPU latency QoS, device resume latency, frequency QoS and bandwidth requests.

**852. [Advanced | Source/API] What is the difference between device wakeup configuration and calling pm_wakeup_event()?**  
Answer checkpoint: Device wakeup configuration establishes capability/policy and wake routing; pm_wakeup_event() reports an event to wakeup-source accounting. Correct hardware IRQ and always-on routing are still required.

**853. [Advanced | Source/API] Why must hibernation restore be treated as a separate boot/restore path rather than ordinary resume?**  
Answer checkpoint: A restore-capable kernel boots, locates and validates the image, reconstructs snapshot memory and returns to the saved context. Resume device/storage configuration, image compatibility and fallback boot all matter.

**854. [Advanced | Debugging] A system never reaches deep idle after an application exits. How do you investigate?**  
Answer checkpoint: Inspect active QoS requests and ownership, wakeup-source statistics, device runtime-PM references, pending work, cpuidle residency and policy. Find the request owner; do not globally override the constraint.

**855. [Staff | Debugging] The system freezes tasks, but DSP DMA continues and corrupts memory during hibernation. What is the required fix?**  
Answer checkpoint: Add a driver/firmware quiescence protocol: close admission, drain/abort requests, wait for documented completion or assert reset/disable bus mastering, synchronize IRQ/work, revoke IOMMU access only after device quiescence, then release buffers. Freezer alone is insufficient.

**856. [Advanced | Architecture/trade-off] When should a platform use global latency QoS versus per-device constraints?**  
Answer checkpoint: Use global constraints only for genuinely system-wide latency requirements; they can suppress deep idle for unrelated devices. Per-device requests improve ownership and scope but require balanced lifecycle and careful mapping to the policy consumer. Compare measured latency, residency, energy and SLA.


## 17. Lesson 74 — Device Power Policy and Wakeup Debugging (Questions 857–866)

**857. [Beginner | Fundamentals] What is the difference between a cpuidle governor and cpuidle driver?**  
Answer checkpoint: The governor selects a state based on predicted idle duration and constraints; the driver implements entry/exit for platform states. A selected logical state is not proof of physical residency.

**858. [Beginner | Fundamentals] Why are CPUIdle and system suspend different?**  
Answer checkpoint: CPUIdle handles per-CPU idle during normal system operation. System suspend coordinates device PM callbacks, dependencies and platform/firmware sleep entry. Their state spaces and ordering are not interchangeable.

**859. [Intermediate | Fundamentals] What does an active CPU latency QoS request do, and what does it not do?**  
Answer checkpoint: It constrains policy choices to meet a latency bound for the relevant consumer. It does not configure a wake IRQ, guarantee device resume or directly command a physical power state.

**860. [Intermediate | Fundamentals] Why can wakeup_sources show activity without proving which event aborted a particular suspend?**  
Answer checkpoint: Counters aggregate events and may span time windows. Correlate timestamped PM/IRQ trace events, device identity, event timing and platform logs; counters alone are evidence leads.

**861. [Advanced | Source/API] Trace CPUIdle state selection from governor to driver entry.**  
Answer checkpoint: Start at the governor's select callback and state constraints, follow cpuidle core validation/dispatch, then the driver enter callback and accounting. Pin exact source revision and distinguish prediction from actual residency.

**862. [Advanced | Source/API] How do you audit PM QoS request lifetime in a driver?**  
Answer checkpoint: Locate request initialization/add/update/remove; enumerate probe failure, open/close, runtime suspend, timeout, reset and remove. Ensure serialization and exactly one teardown owner; inspect the policy consumer of the specific QoS class.

**863. [Advanced | Source/API] What can /sys/power/pm_test prove?**  
Answer checkpoint: It can isolate selected suspend phases exposed by that kernel, helping locate software callback failures. It does not prove physical deep-state entry, wake routing or board firmware behavior.

**864. [Staff | Debugging] Deep CPUIdle residency collapses after an audio stream closes. How do you investigate?**  
Answer checkpoint: Compare per-CPU state usage/time deltas, pending period/timer IRQs, wakeup-source activity, QoS request ownership, runtime-PM references, DSP mailbox traffic and workqueue activity. Find the remaining owner; do not globally remove constraints.

**865. [Staff | Debugging] A wake IRQ arrives while the audio/DSP functional domain is off and the handler faults reading MMIO. What is the architectural correction?**  
Answer checkpoint: Route/latch the event through an always-on wake-capable block and defer functional register access until supplier power/clocks are restored. Verify IRQ polarity, parent routing, status-clear order and wake accounting against platform documentation.

**866. [Staff | Architecture/trade-off] Should a SoC use one global latency QoS constraint or per-device constraints?**  
Answer checkpoint: Global policy is simple but can suppress deep states for unrelated workloads. Per-device ownership scopes impact and improves diagnosis but adds lifecycle/aggregation complexity. Choose using measured latency, residency, energy, fairness and clear reference ownership.
## 18. Lesson 75 — CPUIdle Architecture and Platform Idle States (Questions 867–876)

**867. [Beginner | Fundamentals] Distinguish CPUIdle governor, core and driver.**  
Answer checkpoint: Governor chooses policy; core validates/dispatches/accounts; driver describes and executes platform state entry. Firmware/hardware determines actual physical behavior.

**868. [Beginner | Fundamentals] What is target residency and how does it differ from exit latency?**  
Answer checkpoint: Target residency is the approximate minimum useful idle duration for energy break-even; exit latency is wake-to-execution delay represented by the state. A governor must satisfy both prediction and latency constraints.

**869. [Intermediate | Fundamentals] Why can a CPUIdle state selection fail to produce physical residency?**  
Answer checkpoint: Driver/firmware can reject or return early; interrupts, timers, sibling coordination and shared-domain constraints may prevent the intended state. Counters are kernel accounting, not direct rail measurement.

**870. [Intermediate | Fundamentals] Why does a timer-stopping idle state need broadcast timer support?**  
Answer checkpoint: The local timer cannot provide its event while stopped. A broadcast source must deliver the required wake event and be synchronized with entry/exit.

**871. [Advanced | Source/API] Trace governor selection through CPUIdle core to driver entry in v7.4-rc6.**  
Answer checkpoint: Follow idle-loop call path, governor select callback, core validation/dispatch and driver enter callback. Record state index and distinguish it from platform firmware encoding.

**872. [Advanced | Source/API] How are PSCI CPUIdle states mapped to firmware CPU_SUSPEND parameters?**  
Answer checkpoint: Inspect the pinned PSCI driver and state description parsing. Do not assume Linux state index equals PSCI power-state parameter; validate affinity level, encoding and firmware return behavior.

**873. [Advanced | Source/API] What must a DT idle-state node describe, and what topology questions remain?**  
Answer checkpoint: Validate binding-required state properties and CPU references; inspect timer-stop, latency/residency and shared/coupled topology semantics. Schema validity alone does not prove silicon behavior.

**874. [Staff | Debugging] Deep idle selection increases, but package energy does not improve. What do you inspect?**  
Answer checkpoint: Correlate per-CPU residency with sibling CPUs, cluster/package coordination, memory/NoC, GPU/DSP, PCIe, always-on domains and rail telemetry. CPU state counters are not package energy evidence.

**875. [Staff | Debugging] CPU hotplug intermittently causes coupled idle failures. What race classes matter?**  
Answer checkpoint: Participant-mask updates, per-CPU state lifetime, governor notifications, concurrent entry/exit and stale CPU pointers. Stress online/offline against idle entry with hotplug-aware synchronization and tracing.

**876. [Staff | Architecture/trade-off] When should a SoC use firmware-mediated PSCI idle versus OS-managed platform entry?**  
Answer checkpoint: Compare firmware ownership of sequencing/shared domains and portability against observability, firmware latency and opaque decisions. Choose the documented platform contract; never duplicate sequencing or invent a state encoding.



## 19. Lesson 76 — CPU Hotplug, NOHZ, IRQ Affinity and Isolation (Questions 877–886)

**877. [Beginner | Fundamentals] Distinguish possible, present and online CPU masks.**  
Answer checkpoint: Possible is the kernel's possible CPU set; present reflects CPUs physically available to the system; online CPUs participate in normal scheduling. Exact platform discovery and hotplug support determine relationships.

**878. [Beginner | Fundamentals] How do task affinity and IRQ affinity differ?**  
Answer checkpoint: Task affinity constrains scheduler placement; IRQ affinity controls interrupt delivery subject to irqchip/managed-IRQ constraints. A threaded IRQ has a schedulable thread, but hardirq routing and thread placement are separate.

**879. [Intermediate | Fundamentals] What does NOHZ_FULL provide, and what does it not guarantee?**  
Answer checkpoint: It suppresses selected scheduler-tick activity for suitable isolated workloads. It does not eliminate device IRQs, IPIs, kernel entries, firmware noise, SMT/cache contention or shared-fabric interference.

**880. [Intermediate | Fundamentals] Why are housekeeping CPUs required?**  
Answer checkpoint: Some timers, work, scheduler, tick and RCU duties need execution elsewhere when CPUs are isolated. Housekeeping duties/masks are not one universal CPU0 designation.

**881. [Advanced | Source/API] Explain CPUHP callback ordering and rollback considerations.**  
Answer checkpoint: CPUHP executes registered state callbacks in ordered transitions; failure unwinds completed states according to framework semantics. Callback context depends on the selected state/API. Audit exact registration and teardown paths.

**882. [Advanced | Source/API] Trace IRQ affinity change into a threaded IRQ's task-affinity update.**  
Answer checkpoint: IRQ core marks affinity work and wakes the thread; the thread updates its task affinity through scheduler APIs. CPU hotplug can race with that update; inspect effective masks and scheduler fallback/locking.

**883. [Advanced | Source/API] How should per-CPU driver work be migrated before CPU offline?**  
Answer checkpoint: Stop new submissions, redirect producers, cancel/flush or migrate timers/work, synchronize IRQ/callback readers, transfer protected state and provide rollback. Never free per-CPU memory while callbacks can still reference it.

**884. [Staff | Debugging] An audio period IRQ is moved off an isolated CPU and p99 jitter increases. How do you investigate?**  
Answer checkpoint: Correlate IRQ delivery, threaded handler scheduling, ALSA period callback, DSP mailbox sequence, workqueue placement, CPU utilization, cache locality and shared NoC contention. Compare managed/unbound placement and dedicated/shared housekeeping using repeatable workload and energy measurements.

**885. [Staff | Debugging] CPU offline races with PCIe MSI-X affinity update and queue teardown. What must be serialized?**  
Answer checkpoint: Quiesce queue submissions/completions, coordinate IRQ effective affinity and threaded handler migration, stop/migrate NAPI/work, synchronize IRQs, preserve queue/CPU mappings and handle reset/hot-unplug generation. Do not release vectors or queue memory until all users are quiescent.

**886. [Staff | Architecture/trade-off] Compare dedicated housekeeping CPUs with shared housekeeping and explicit IRQ pinning.**  
Answer checkpoint: Dedicated CPUs reduce interference but consume capacity and can bottleneck; shared housekeeping improves utilization but introduces noisy-neighbor effects; explicit pinning improves locality but complicates hotplug and recovery. Compare tail latency, throughput, power, fairness, cache behavior and maintainability.


## 20. Lesson 77 — Scheduler Internals, EEVDF, EAS, NUMA and Capacity-Aware Placement (Questions 887–896)

**887. [Beginner | Fundamentals] What changed conceptually from the traditional CFS vruntime description to EEVDF?**  
Answer checkpoint: EEVDF separates eligibility (lag/service owed relative to virtual time) from ordering by virtual deadline. "Always pick the smallest vruntime" is not a complete description of current fair scheduling.

**888. [Beginner | Fundamentals] Distinguish CPU capacity, utilization, frequency and thermal pressure.**  
Answer checkpoint: Capacity is the scheduler's relative compute model; utilization estimates demand; frequency is an operating point; thermal pressure represents capacity unavailable due to thermal constraints. They interact but are not interchangeable.

**889. [Intermediate | Fundamentals] What is the role of a scheduling domain?**  
Answer checkpoint: It describes CPU topology and balancing relationships so scheduler load balancing can operate at appropriate levels. Domain topology is not a driver API and may differ with cpuset/isolation/configuration.

**890. [Intermediate | Fundamentals] Why can a task on a faster CPU run slower than on a smaller CPU?**  
Answer checkpoint: Migration cost, cold caches, remote NUMA memory, frequency ramp, thermal pressure, IRQ contention and shared LLC/NoC traffic can outweigh nominal capacity.

**891. [Advanced | Source/API] Trace a fair-task wakeup through scheduler core into fair placement in v7.4-rc6.**  
Answer checkpoint: Follow try_to_wake_up(), class-specific select_task_rq, runqueue locking/enqueue and reschedule decisions in core.c/fair.c. Conditional paths depend on task state, flags, affinity, class and CPU availability.

**892. [Advanced | Source/API] Explain EEVDF eligibility and virtual-deadline selection.**  
Answer checkpoint: Eligibility represents service/lag relative to virtual time; among eligible entities, virtual deadline orders selection. Weight and slice influence service and latency; group scheduling adds hierarchy.

**893. [Advanced | Source/API] What conditions make EAS useful, and what if the energy model is missing or inaccurate?**  
Answer checkpoint: EAS requires supported topology/capacity and energy-model data/configuration. It estimates modeled energy, not arbitrary board power. Missing/inaccurate data limits availability or decision quality; fallback behavior must be inspected.

**894. [Staff | Debugging] Audio p99 period latency worsens after moving a DMIC IRQ and ALSA worker to a big CPU. What do you measure?**  
Answer checkpoint: Correlate IRQ arrival, DMA completion/residue, period callback, task wakeup/switch, CPU migration, cache/NUMA locality, frequency/thermal pressure, DSP mailbox and NoC contention. Separate device completion latency from scheduler delay.

**895. [Staff | Debugging] An NVMe workload regresses after MSI-X vectors are pinned to CPUs different from blk-mq consumers. Explain likely mechanisms and validation.**  
Answer checkpoint: Cross-CPU wakeups, cache-line movement, queue mapping mismatch, softirq/NAPI contention and NUMA memory locality can raise tail latency. Capture effective IRQ affinity, queue maps, sched/irq/block traces, perf counters and p99 under controlled load.

**896. [Staff | Architecture/trade-off] Compare EAS, capacity-first placement and explicit cpuset/affinity partitioning for an audio-plus-accelerator SoC.**  
Answer checkpoint: EAS can reduce modeled energy but depends on model accuracy; capacity-first emphasizes performance with simpler policy; explicit partitioning provides predictability but reduces flexibility and complicates hotplug/thermal adaptation. Compare latency tails, throughput, fairness, energy, thermal response and maintainability.

Cross-link: [Lesson 77 — Scheduler Internals, EEVDF, EAS, NUMA and Capacity-Aware Placement](lessons/00-foundations/lesson-77-scheduler-internals-eevdf-eas-numa-capacity-aware-placement.md).


## 21. Lesson 78 — Scheduler Tracing and Performance Diagnosis (Questions 897–906)

**897. [Beginner | Fundamentals] What does `sched_wakeup` tell you, and what does it not tell you?**  
Answer checkpoint: It records a task becoming runnable through the tracepoint path. It does not prove the task ran immediately, that a device IRQ caused it, or that all earlier device service time is represented.

**898. [Beginner | Fundamentals] Distinguish wake-to-run delay from on-CPU execution time.**  
Answer checkpoint: Wake-to-run is the interval from runnable/wakeup event to switch-in; execution time is the time actually scheduled on CPU, requiring switch-in/out intervals and accounting for preemption and blocking.

**899. [Intermediate | Fundamentals] Why inspect each trace event's `format` file before writing filters or parsers?**  
Answer checkpoint: Field names, offsets, types and layouts are the runtime event schema; assumptions copied from another kernel/configuration can silently misparse data.

**900. [Intermediate | Fundamentals] What does PSI tell you that scheduler tracepoints do not?**  
Answer checkpoint: PSI summarizes time tasks are stalled under CPU, memory or I/O pressure for a scope. It is not a per-task causal timeline and cannot identify one driver or task by itself.

**901. [Advanced | Source/API] Trace a task from `try_to_wake_up()` to a context switch. Which source files and tracepoints would you inspect?**  
Answer checkpoint: Inspect `kernel/sched/core.c`, class-specific paths in `kernel/sched/fair.c`, `sched_wakeup`/related wake events and `sched_switch` in `include/trace/events/sched.h`. Conditional paths depend on state, affinity, class, flags and CPU availability.

**902. [Advanced | Source/API] Explain why per-CPU ring buffers and cross-CPU timestamps complicate causal reconstruction.**  
Answer checkpoint: Events are produced on different CPUs and buffers; sorting timestamps alone does not establish happens-before. Use task/request IDs, event semantics, clock discipline and explicit synchronization edges; account for lost/overwritten events.

**903. [Advanced | Source/API] When would you choose tracepoints, function-graph tracing, perf sampling or BPF aggregation?**  
Answer checkpoint: Tracepoints for semantic boundaries; function graph for narrowed call-path detail; perf sampling/counters for statistical CPU behavior; BPF for targeted aggregation/correlation. Compare overhead, event loss, verifier/attach constraints and observability needs.

**904. [Staff | Debugging] ALSA period jitter rises, but scheduler wake-to-run remains low. How do you avoid blaming the scheduler incorrectly?**  
Answer checkpoint: Correlate controller IRQ, DMA residue/period completion, threaded IRQ, ALSA callback, DSP mailbox and userspace consumption. The delay may be hardware service, bus/NoC contention, firmware or callback execution rather than runnable delay.

**905. [Staff | Debugging] A BPF latency histogram shows improved p99 after a driver reset, but ring-buffer drop counters rose sharply. Is the improvement credible?**  
Answer checkpoint: Not without accounting for missing samples and selection bias. Bound and report drops, increase capacity or aggregate in maps, repeat under controlled load and compare independent trace/perf counters.

**906. [Staff | Architecture/trade-off] Design observability for PCIe/NVMe completion from MSI-X through blk-mq to userspace.**  
Answer checkpoint: Correlate IRQ/vector/CPU, queue/tag/request identity, block issue/complete, task wakeup/switch and userspace completion. Choose tracepoint-first versus BPF aggregation; include generation for reset/reuse, privacy, bounded overhead, drop accounting and CPU/NUMA affinity evidence.

Cross-link: [Lesson 78 — Scheduler Tracing and Performance Diagnosis](lessons/00-foundations/lesson-78-scheduler-tracing-performance-diagnosis-perf-ftrace-psi-bpf.md).


## 22. Lesson 79 — PSI, perf Counters and BPF-Based Latency Aggregation (Questions 907–916)

**907. [Beginner | Fundamentals] What does PSI measure, and how does it differ from CPU utilization?**  
Answer checkpoint: PSI accounts time tasks are stalled on CPU, memory or I/O resources at a scope; utilization measures execution/busy time. They answer different questions and neither identifies a root cause alone.

**908. [Beginner | Fundamentals] Explain PSI `some` and `full`.**  
Answer checkpoint: `some` accounts periods when at least some non-idle tasks are stalled on the resource; `full` accounts periods when all non-idle tasks in scope are stalled, subject to documented per-resource accounting semantics.

**909. [Intermediate | Fundamentals] Why can cache-miss counts not prove DRAM bandwidth saturation?**  
Answer checkpoint: Misses may hit lower cache levels, be overlapped, or be satisfied without saturating memory channels. Use platform-specific PMU events, bandwidth counters where available, latency and workload evidence.

**910. [Intermediate | Fundamentals] What is the danger of reporting p99 from a lossy event stream?**  
Answer checkpoint: Missing events can be non-random and preferentially omit slow/bursty samples, biasing the tail. Report drops, bound loss and corroborate independently.

**911. [Advanced | Source/API] How does a PSI trigger differ from reading a pressure file periodically?**  
Answer checkpoint: A trigger requests notification for a configured stall threshold/window through a pollable FD; periodic reads are snapshots/cumulative averages and can miss short episodes. Handle FD lifetime and write errors.

**912. [Advanced | Source/API] Compare shared BPF hash aggregation with per-CPU maps for latency histograms.**  
Answer checkpoint: Shared maps simplify aggregation but contend; per-CPU maps reduce contention at memory and userspace merge cost. Bound keys and define overflow/saturation semantics.

**913. [Advanced | Source/API] What metadata must accompany perf counter results for reproducibility?**  
Answer checkpoint: CPU/PMU model, event encoding, kernel/tool versions, permissions, task/CPU scope, enabled/running time, multiplexing, sampling period, workload, frequency/thermal conditions and repetitions.

**914. [Staff | Debugging] PSI I/O pressure rises while NVMe device latency appears low. How do you investigate?**  
Answer checkpoint: Trace filesystem/block queueing, other devices, writeback, reclaim interactions and application wait. Separate issue-to-complete device time from time queued or stalled elsewhere.

**915. [Staff | Debugging] A BPF histogram reports better p99 after PCIe reset, but map update failures and ring-buffer drops increase. Can you accept the result?**  
Answer checkpoint: No. Establish loss bounds, count all observations/failures, add reset generation to keys, repeat with adequate capacity and corroborate using independent trace/perf data.

**916. [Staff | Architecture/trade-off] Design bounded observability for audio DMA periods and DSP mailbox completions on a shared SoC.**  
Answer checkpoint: Correlate stable request/generation IDs across IRQ, DMA period, ALSA callback and firmware IPC; aggregate histograms in per-CPU maps or selected ring records; bound memory/overhead, count drops, handle reset/remove lifetime and protect sensitive identifiers. Cross-link: [Lesson 79](lessons/00-foundations/lesson-79-psi-perf-counters-bpf-latency-aggregation.md).


## 23. Lesson 80 — eBPF verifier, BTF, CO-RE and safe kernel observability (Questions 917–926)

**917. [Beginner | Fundamentals] What does the eBPF verifier establish, and what does successful verification not establish?**  
Answer checkpoint: It checks safety properties modeled for the program type: register/stack state, bounds, control flow, pointer provenance, helper/kfunc contracts and references. It does not prove business correctness, low overhead, correct event semantics, absence of application-level races or portability of internal kernel functions.

**918. [Beginner | Fundamentals] Distinguish BTF, BTF.ext and CO-RE.**  
Answer checkpoint: BTF is type metadata; BTF.ext carries function/line information and CO-RE relocation records; CO-RE uses target BTF to adjust selected instruction operands/layout references. None guarantees helper, kfunc or semantic compatibility.

**919. [Intermediate | Fundamentals] Why can a CO-RE program load successfully but still report incorrect values on another kernel?**  
Answer checkpoint: Layout relocation can succeed while field meaning, locking, lifetime, attach timing or event semantics changed. CO-RE adapts selected layout references, not behavioral contracts.

**920. [Intermediate | Fundamentals] Compare tracepoint, fentry/fexit and kprobe attachment for observing a driver completion.**  
Answer checkpoint: Tracepoints offer named semantic events; fentry/fexit use BTF-backed function attachment where supported but target internal functions; kprobes are flexible but sensitive to symbol/optimization details. Select the narrowest supported semantic boundary and validate lifecycle.

**921. [Advanced | Source/API] Walk from a userspace BPF_PROG_LOAD request to verifier acceptance. Which pinned source areas should be inspected?**  
Answer checkpoint: Follow BPF syscall dispatch/attribute validation in kernel/bpf/syscall.c into program setup and verification in kernel/bpf/verifier.c; inspect BTF parsing/validation in kernel/bpf/btf.c and program-type/helper/kfunc contracts. Exact ordering is release-specific.

**922. [Advanced | Source/API] What does the verifier track when proving a packet or map-value access safe?**  
Answer checkpoint: Pointer type/provenance, fixed and variable offsets, scalar ranges/known bits, access size and bounds, initialized stack state and path refinements. A check for one byte does not prove a later variable-length access safe.

**923. [Advanced | Source/API] Explain how BTF and CO-RE participate in a portable libbpf object load.**  
Answer checkpoint: Compiler emits ELF sections, BTF and relocation metadata; libbpf reads target BTF and applies supported relocations before program load; kernel verifier validates resulting instructions and contracts. Target BTF, program type, helper/kfunc, attach and config availability still need checking.

**924. [Staff | Debugging] A BPF fentry observer stops working during a driver module unload/reload. How do you diagnose and prevent stale attachment state?**  
Answer checkpoint: Identify link/FD/pinning ownership, target module lifetime and attach failure; detach before unload where required, handle link invalidation and reattach to the new module instance. Stress load/unload and process exit; do not assume an internal function is a stable ABI.

**925. [Staff | Debugging] A SoundWire/DMIC latency histogram looks better after DSP reset, but request IDs were reused and ring-buffer reserve failures rose. Is the result valid?**  
Answer checkpoint: No. Correlation must include device/firmware generation and stream/request sequence; count reserve failures and bound missing-sample bias. Repeat with adequate capacity and corroborate controller IRQ, DMA period, ALSA callback and firmware telemetry.

**926. [Staff | Architecture/trade-off] Design safe, bounded observability for PCIe/NVMe and audio DMA across reset, hot-unplug and CPU hotplug.**  
Answer checkpoint: Use tracepoint-first semantic boundaries where possible; add generation-aware request/queue IDs, CPU/time metadata and payload-free status. Compare per-CPU aggregation maps with shared maps/ring records; bound memory/rate, expose loss counters, define link/map ownership and detach/remove rollback. Cross-link: [Lesson 80](lessons/00-foundations/lesson-80-ebpf-verifier-btf-core-safe-kernel-observability.md).


## 24. Lesson 81 — BPF Maps, Ring Buffers, Links, Pinning and Production Lifecycle (Questions 927–936)

**927. [Beginner | Fundamentals] Why can a BPF map remain alive after the process that created it exits?**  
Answer checkpoint: Kernel references can remain through programs, FDs held by other processes or bpffs pins. Process lifetime is not the same as kernel-object lifetime.

**928. [Beginner | Fundamentals] Compare a BPF ring buffer with a perf event buffer.**  
Answer checkpoint: The BPF ring buffer is shared across producers and provides a common reservation order; perf event buffers are per-CPU and require userspace to merge streams. Neither provides an application-level causal guarantee.

**929. [Intermediate | Fundamentals] Why is an LRU hash map unsafe as authoritative in-flight request state?**  
Answer checkpoint: Entries may be evicted under pressure without corresponding completion/cancel semantics. Losing a record must not change driver correctness or permit stale request acceptance.

**930. [Intermediate | Fundamentals] What does pinning an object in bpffs guarantee, and what does it not guarantee?**  
Answer checkpoint: It creates a persistent kernel reference addressable by a filesystem path, allowing survival beyond one process's FD lifetime. It does not serialize an object across reboot, guarantee schema compatibility or prove the pin is owned by the current service.

**931. [Advanced | Source/API] Walk through BPF_MAP_CREATE, BPF_OBJ_PIN and BPF_OBJ_GET. What state should a supervisor validate before reusing a pin?**  
Answer checkpoint: Create allocates a typed map; pin adds a bpffs reference; get obtains a new FD reference. Validate type, key/value sizes, flags, BTF/schema version, owner, expected generation and permissions rather than trusting the path alone.

**932. [Advanced | Source/API] Explain the producer-side reserve/submit/discard contract for bpf_ringbuf_reserve().**  
Answer checkpoint: A successful reservation must be completed by submit or discard on every path; a NULL reservation means no record slot was obtained. Count failures independently, initialize all fields before publication and never retain the reservation pointer beyond its valid lifetime.

**933. [Advanced | Source/API] How does a BPF link change attachment lifetime compared with a legacy attach handle?**  
Answer checkpoint: A link is a kernel object represented by an FD and can be pinned where supported, making attachment ownership explicit. Closing one FD does not detach if another reference/pin remains; target/module invalidation rules still apply.

**934. [Staff | Debugging] A collector crashes, but pinned BPF links continue generating events. An operator wants to remove every object under bpffs. What is the safe recovery procedure?**  
Answer checkpoint: Reconcile object IDs, paths and generation against an ownership manifest; restart or deliberately detach only owned stale links; preserve shared/foreign pins; account for event loss during the outage; make cleanup idempotent.

**935. [Staff | Debugging] During a map-schema upgrade, an old producer and new collector concurrently access a pinned map. How do you avoid interpreting old bytes as the new struct?**  
Answer checkpoint: Version the schema, reject incompatible reuse, create a new map generation or perform an explicit migration, tag events with generation, drain old readers/producers and retain rollback state until health checks pass.

**936. [Staff | Architecture/trade-off] Design a production BPF observer for SoundWire/DMIC and PCIe/NVMe that survives collector restart, device reset and CPU hotplug.**  
Answer checkpoint: Use per-CPU aggregation for hot counters and ring-buffer records selectively; bound memory/rate and expose loss counters; use device/firmware generation plus sequence IDs; define link/map ownership, bpffs permissions, upgrade/rollback and cleanup; keep driver correctness independent of telemetry. Cross-link: [Lesson 81](lessons/00-foundations/lesson-81-bpf-maps-ringbuf-links-pinning-production-lifecycle.md).

## Lesson 82 — BPF production deployment and CO-RE reliability (Questions 937–946)

937. **[Fundamentals · Intermediate]** What does CO-RE actually relocate, and what does it not guarantee?  
   **Answer checkpoint:** It resolves supported type/field/enum/type-size relocations against target BTF. It does not guarantee helper/kfunc availability, attach target existence, semantic stability, policy permission or acceptable runtime cost.

938. **[Fundamentals · Intermediate]** Why is uname -r insufficient as a BPF compatibility key?  
   **Answer checkpoint:** Vendor kernels backport features independently; configuration, architecture, BTF, program types, helpers, kfuncs, attach points and security policy differ. Probe the actual target.

939. **[Fundamentals · Intermediate]** Distinguish BTF, BTF.ext and a libbpf CO-RE relocation.  
   **Answer checkpoint:** BTF describes types; BTF.ext carries object metadata such as function/line/CO-RE relocation records; libbpf applies supported relocations using target BTF before load.

940. **[Fundamentals · Advanced]** Why split a privileged loader from a collector?  
   **Answer checkpoint:** Loading/attaching requires elevated authority; reading selected maps/events and exporting aggregates usually needs less. Separation reduces blast radius and keeps network credentials away from loader privileges.

941. **[Source/API · Advanced]** Walk through a libbpf load from ELF object to an attached link.  
   **Answer checkpoint:** Parse ELF/BTF/BTF.ext, resolve CO-RE, configure maps/programs, create/load through BPF syscall, pass verifier and policy checks, attach using the selected mechanism, retain/pin link ownership, then validate collector schema and freshness. Exact order depends on libbpf configuration/version.

942. **[Source/API · Advanced]** Which kernel source areas should be inspected for BPF load, verifier, BTF and ring-buffer behavior?  
   **Answer checkpoint:** kernel/bpf/syscall.c, verifier.c, btf.c, ringbuf.c, tracing attach code and tools/lib/bpf; use a pinned tag and inspect the matching selftests.

943. **[Source/API · Advanced]** What should a compatibility manifest record?  
   **Answer checkpoint:** Immutable artifact/source/build identity, compiler/libbpf versions, architecture/endianness, tested kernel tags, BTF requirement, program/attach types, helper/kfunc requirements and map/event schema versions. Runtime checks remain authoritative.

944. **[Debugging · Senior]** A program compiles and CO-RE relocation succeeds, but attach returns EPERM. How do you triage?  
   **Answer checkpoint:** Preserve stage and errno; inspect capabilities, LSM/lockdown, unprivileged-BPF policy, namespace/mount constraints, program type and attach-specific authorization. Do not misdiagnose as a relocation failure.

945. **[Debugging · Staff]** During a two-generation upgrade, the new link is attached but the collector rejects records while the old generation is active. What is the safe response?  
   **Answer checkpoint:** Do not switch active generation; retain old link/maps, diagnose schema/version mismatch, roll back or fix candidate, and clean only candidate-owned objects idempotently after readers drain.

946. **[Architecture / trade-off · Staff]** Compare one runtime-probed CO-RE artifact with per-kernel-family artifacts.  
   **Answer checkpoint:** Runtime probing reduces packaging but expands the combinatorial test matrix; family-specific artifacts simplify runtime decisions but increase maintenance and are brittle under vendor backports. Prefer capability profiles plus runtime verification.

Cross-link: [Lesson 82 — BPF Production Deployment, CO-RE Compatibility and Service Reliability](lessons/00-foundations/lesson-82-bpf-production-deployment-core-compatibility-service-reliability.md). Questions 937–946 satisfy the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off requirement.


## Lesson 83 — sched_ext, BPF Scheduler Contracts and JIT Portability (Questions 947–956)

947. **[Fundamentals · Beginner]** What problem does sched_ext solve compared with adding another permanent scheduler class?  
   **Answer checkpoint:** It allows BPF-defined scheduling policy while the core scheduler retains enforcement and fallback, reducing the need to hard-code every experimental policy in core scheduler code.

948. **[Fundamentals · Intermediate]** Why is sched_ext not a stable userspace ABI even though BPF has CO-RE?  
   **Answer checkpoint:** CO-RE relocates supported type accesses; it does not stabilize struct_ops callback signatures, kfunc contracts, callback context or scheduler semantics. sched_ext explicitly documents these APIs as unstable.

949. **[Fundamentals · Intermediate]** Explain the difference between a local DSQ, global DSQ and custom DSQ.  
   **Answer checkpoint:** Local queues target a CPU and favor locality; global queues simplify shared policy but can contend; custom DSQs encode scheduler-specific grouping/order and require explicit balancing/lifetime reasoning.

950. **[Fundamentals · Advanced]** Why might a task skip the normal enqueue callback?  
   **Answer checkpoint:** select_cpu may use the default CPU-selection helper and directly insert the task into a local DSQ when a suitable idle CPU is found. Callback accounting must not assume every task traverses every callback.

951. **[Source/API · Advanced]** Walk through the conceptual task path from wakeup to execution in sched_ext.  
   **Answer checkpoint:** Scheduler core enters sched_ext; optional select_cpu; runnable/enqueue or direct dispatch; DSQ placement; dispatch to local DSQ; running/stopping observations. Property changes, retries and direct dispatch alter the sequence.

952. **[Source/API · Advanced]** Which source locations define sched_ext callback contracts and examples?  
   **Answer checkpoint:** Documentation/scheduler/sched-ext.rst, include/linux/sched/ext.h, kernel/sched/ext/, tools/sched_ext/ and tools/testing/selftests/sched_ext/ at a pinned kernel revision.

953. **[Source/API · Advanced]** What does a successful BPF JIT capability check fail to prove for sched_ext?  
   **Answer checkpoint:** It does not prove required private-stack behavior, BTF/struct_ops compatibility, callback/kfunc availability, verifier acceptance, policy permission or scheduler forward progress.

954. **[Debugging · Senior]** A scheduler works until a CPU is offlined, after which runnable tasks accumulate in a custom queue. What do you inspect?  
   **Answer checkpoint:** CPUHP ordering, selected CPU validity, DSQ redirection/fallback, affinity and migration-disabled state, dispatch retry behavior, queue ownership and progress counters. Reproduce with repeated online/offline cycles and scheduler selftests.

955. **[Debugging · Staff]** A task becomes runnable but does not execute; the scheduler later aborts. How do you distinguish policy starvation from a device/firmware delay?  
   **Answer checkpoint:** Correlate sched_ext enqueue/dispatch/running and scheduler diagnostics with task runnable-to-run traces. Independently inspect IRQ, DMA completion and firmware response timestamps. A device request pending is not the same as a runnable task stalled in a DSQ.

956. **[Architecture / trade-off · Staff]** Compare global FIFO and per-CPU DSQ schedulers for a mixed audio-DSP and NVMe workload.  
   **Answer checkpoint:** Global FIFO simplifies order but creates contention and weak locality; per-CPU queues improve cache/NUMA locality but complicate balancing, fairness and CPU hotplug. Benchmark scheduler delay separately from IRQ, DMA and firmware latency; preserve default-scheduler fallback.  
   
Cross-link: [Lesson 83 — sched_ext, BPF Scheduler Contracts, JIT Portability and Production Safety](lessons/00-foundations/lesson-83-sched-ext-bpf-scheduler-contracts-jit-portability-production-safety.md). Questions 947–956 satisfy the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off requirement.


## Lesson 84 — BPF Trampolines, fentry/fexit, Iterators and Typed Instrumentation (Questions 957–966)

957. **[Fundamentals · Beginner]** What does BTF contribute to fentry/fexit attachment?  
   **Answer checkpoint:** It supplies function/type metadata used to resolve and validate the target prototype/context. It does not guarantee a target exists in every build.

958. **[Fundamentals · Intermediate]** Why is fentry generally less instruction-fragile than a kprobe?  
   **Answer checkpoint:** fentry attaches at a function boundary through the tracing/trampoline infrastructure and uses typed argument context; a kprobe may depend on an instruction address and register state.

959. **[Fundamentals · Intermediate]** Does CO-RE guarantee an internal kernel function remains attachable across releases?  
   **Answer checkpoint:** No. CO-RE relocates supported type/field accesses; it does not stabilize internal function names, prototypes, inlining or attach contracts.

960. **[Fundamentals · Advanced]** Why is a BPF iterator not automatically a consistent point-in-time snapshot?  
   **Answer checkpoint:** Reads can span multiple seq_file operations while objects change. Consistency and lifetime depend on the subsystem's locking, RCU and reference contract.

961. **[Source/API · Advanced]** What responsibilities are visible in kernel/bpf/trampoline.c?  
   **Answer checkpoint:** Trampoline lookup/update, attached program nodes, executable image construction/publication, detach handling and deferred image reclamation.

962. **[Source/API · Advanced]** Why does trampoline teardown use more than one lifetime mechanism?  
   **Answer checkpoint:** Different instruction windows and executing tasks require distinct quiescence/reference protection. The pinned implementation combines RCU variants and percpu references rather than assuming list removal means no CPU can execute old code.

963. **[Source/API · Advanced]** Separate BPF load failure from attach failure.  
   **Answer checkpoint:** Load performs program-type/context/verifier and policy checks. Attach additionally resolves target BTF/function, validates attach type and creates/updates link/trampoline state. Preserve errno and verifier/loader logs for the failing stage.

964. **[Debugging · Senior]** fentry attach succeeds, then a driver module is unloaded while the BPF link remains open. What invariants must hold?  
   **Answer checkpoint:** Target text and module metadata cannot disappear while an attachment can invoke it; module/link references and detach ordering must prevent execution after unload. Stress load/unload and link close; inspect exact target-kernel behavior.

965. **[Debugging · Staff]** A BPF observer on a DMA completion function correlates with increased audio XRUNs. How do you determine whether instrumentation is causal?  
   **Answer checkpoint:** Compare observer-off, attached-idle and sampled modes; measure callback duration, IRQ/thread scheduling, period deadline and event loss. Check recursion, helper/context legality and per-event transport cost; correlate hardware DMA and firmware evidence separately.

966. **[Architecture / trade-off · Staff]** Design a portable instrumentation fallback hierarchy for a driver function across LTS and mainline.  
   **Answer checkpoint:** Prefer maintained semantic tracepoints; use fentry/fexit only after runtime BTF/prototype/attach capability validation; use kprobe as explicit opt-in fallback with documented fragility. Do not silently substitute mechanisms with different semantics.

Cross-link: [Lesson 84 — BPF Trampolines, fentry/fexit, Iterators and Typed Kernel Instrumentation](lessons/00-foundations/lesson-84-bpf-trampolines-fentry-fexit-iterators-typed-instrumentation.md). Questions 957–966 satisfy the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off requirement.


## Lesson 85 — BPF Iterators, seq_file, RCU and Safe Kernel Object Export (Questions 967–976)

967. **[Fundamentals · Beginner]** What problem does seq_file solve?  
   **Answer checkpoint:** Reusable iterator-backed large textual output with partial reads and seeking.
968. **[Fundamentals · Intermediate]** Why is a userspace read not necessarily one iterator element or snapshot?  
   **Answer checkpoint:** seq_file can split output across reads; objects can mutate between calls. Target synchronization defines consistency.
969. **[Fundamentals · Intermediate]** Does RCU make every field a coherent snapshot?  
   **Answer checkpoint:** No. RCU can protect lifetime; field coherence needs locks, sequence protocols or copied state.
970. **[Fundamentals · Advanced]** Why does a device reference not guarantee MMIO remains safe?  
   **Answer checkpoint:** The software object may remain allocated after remove/reset has disabled hardware or unmapped resources.
971. **[Source/API · Advanced]** Explain seq_file start/show/next/stop.  
   **Answer checkpoint:** Establish traversal, format current element, advance position, and release traversal resources on normal/error paths.
972. **[Source/API · Advanced]** What defines a BPF iterator element pointer's lifetime?  
   **Answer checkpoint:** Target-specific implementation and its RCU/refcount/lock protocol, not BTF visibility.
973. **[Source/API · Advanced]** How can a snapshot avoid holding a subsystem lock across userspace output?  
   **Answer checkpoint:** Acquire valid reference, copy bounded scalar state under subsystem synchronization, release protection, then format the copy.
974. **[Debugging · Senior]** PCIe hot-unplug races with iterator output. What do you inspect?  
   **Answer checkpoint:** Target lifetime, device reference, remove synchronization, MMIO access and whether state was copied before teardown.
975. **[Debugging · Staff]** Duplicate queue entries and stale DSP completions appear during reset. How do you debug?  
   **Answer checkpoint:** Establish live traversal consistency semantics; correlate events with device instance, reset generation and request sequence.
976. **[Architecture / trade-off · Staff]** Choose iterator, copied snapshot or trace stream for driver diagnostics.  
   **Answer checkpoint:** Iterator is low-memory but weakly consistent; snapshot costs copy/memory but is repeatable; trace stream captures causality but needs bounded buffering and loss accounting.

Cross-link: [Lesson 85](lessons/00-foundations/lesson-85-bpf-iterators-seq-file-rcu-namespaces-safe-export.md). Questions 967–976 meet the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture requirement.


## Lesson 86 — Kernel tracing: tracepoints, ftrace, perf and tracefs (Questions 977–986)

977. **[Fundamentals · Beginner]** What is the difference between a tracepoint and ftrace function tracing?  
   **Answer checkpoint:** A tracepoint records an explicitly defined semantic event; ftrace observes eligible function call sites and is more implementation-sensitive.
978. **[Fundamentals · Intermediate]** Why is function-graph tracing more intrusive than a narrow tracepoint?  
   **Answer checkpoint:** It instruments entry and return across a call tree, adding overhead proportional to traced calls and nesting.
979. **[Fundamentals · Intermediate]** Why must trace-buffer loss be reported with latency results?  
   **Answer checkpoint:** Missing records can invalidate causal joins and bias latency distributions; absence is not evidence that the event did not occur.
980. **[Fundamentals · Advanced]** Why can host and firmware timestamps not be subtracted directly?  
   **Answer checkpoint:** They may use independent clocks, rates and epochs; calibrate/convert domains or avoid cross-domain subtraction.
981. **[Source/API · Advanced]** How does dynamic ftrace decide which functions can be filtered?  
   **Answer checkpoint:** Build-time call-site recording plus architecture/compiler/configuration support; notrace, inlining and unavailable symbols exclude targets.
982. **[Source/API · Advanced]** What should a driver tracepoint use to correlate DMA submit and completion?  
   **Answer checkpoint:** Stable device/queue identity plus request sequence and reset generation; avoid raw pointers and reusable slot IDs alone.
983. **[Source/API · Advanced]** How do you safely use a dedicated tracefs instance?  
   **Answer checkpoint:** Inspect ownership and prior state, create an instance, enable only available events, stop tracing, restore local settings and remove the instance.
984. **[Debugging · Senior]** An audio period callback appears delayed, but IRQ timestamps look normal. How do you isolate the delay?  
   **Answer checkpoint:** Correlate IRQ entry/exit, deferred completion, ALSA period notification, sched_wakeup and sched_switch with stream/request identity; inspect loss and clock selection.
985. **[Debugging · Staff]** PCIe completion traces show a missing completion during reset. What evidence distinguishes lost trace from hardware/driver failure?  
   **Answer checkpoint:** Check per-CPU overruns, device status and queue state, reset generation, IRQ counters and independently instrumented submit/retire transitions.
986. **[Architecture / trade-off · Staff]** Choose tracepoint, ftrace, perf sampling or BPF for a production driver latency feature.  
   **Answer checkpoint:** Prefer a semantic tracepoint for stable subsystem meaning; ftrace for short-lived call-path discovery; perf for statistical CPU attribution; BPF for justified in-kernel filtering. State overhead, loss, compatibility and lifetime costs.

Cross-link: [Lesson 86 — Kernel Tracing Architecture](lessons/00-foundations/lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md). Questions 977–986 meet the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture requirement.


## Lesson 87 — Practical tracing experiments and performance regression methodology (Questions 987–996)

987. **[Fundamentals · Beginner]** Why begin a tracing session with a falsifiable hypothesis?  
   **Answer checkpoint:** It constrains instrumentation and defines evidence that can disprove the suspected cause; indiscriminate capture increases overhead and ambiguity.
988. **[Fundamentals · Intermediate]** Why is trace-buffer loss part of the measurement, not merely a logging detail?  
   **Answer checkpoint:** Missing records can break causal joins and bias latency distributions; absent records do not prove absent events.
989. **[Fundamentals · Intermediate]** Why are perf samples not a complete execution timeline?  
   **Answer checkpoint:** Sampling is statistical and depends on event period, skid, multiplexing and PMU availability; it attributes CPU cost rather than enumerating every transition.
990. **[Fundamentals · Advanced]** Why can two monotonic-looking timestamp sources still be incomparable?  
   **Answer checkpoint:** They may have different epochs, rates, offsets or synchronization; establish a conversion/correlation protocol.
991. **[Source/API · Advanced]** What metadata must accompany a reproducible trace capture?  
   **Answer checkpoint:** Kernel/config, architecture/CPU, event formats, trace clock, filters, per-CPU buffer size, workload revision, PM/thermal/affinity state and loss counters.
992. **[Source/API · Advanced]** How should scheduler wakeup-to-switch latency be paired safely?  
   **Answer checkpoint:** Account for task lifetime/PID reuse, wakeup variants/coalescing, migration, task exit and trace loss; PID-only pairing is insufficient for production parsing.
993. **[Source/API · Advanced]** When is perf sampling preferable to function-graph tracing?  
   **Answer checkpoint:** When statistical CPU attribution is needed with lower event volume; function graph is for narrow call-path timing but can be much more intrusive.
994. **[Debugging · Senior]** DMIC period callback is late but IRQ timestamps look normal. What evidence separates scheduler delay from device delay?  
   **Answer checkpoint:** Correlate DMA completion, IRQ entry/exit, threaded/deferred completion, ALSA period, sched_wakeup/switch, PCM residue and DSP sequence; check event loss.
995. **[Debugging · Staff]** PCIe completion disappears during reset. How do you distinguish hardware/driver loss from tracing loss or intentional abort?  
   **Answer checkpoint:** Join queue/request ID with reset generation; inspect per-CPU overruns, queue drain/abort state, AER/DPC, IRQ counters and independent device status.
996. **[Architecture / trade-off · Staff]** Design a CI performance regression gate for an audio or NVMe driver.  
   **Answer checkpoint:** Control platform/thermal/PM/affinity state, randomize A/B order, use sufficient repetitions and tail confidence, report observer overhead/loss, predeclare thresholds and retain raw traces/manifest.

Cross-link: [Lesson 87 — Practical tracing experiments and performance regression methodology](lessons/00-foundations/lesson-87-practical-tracing-experiments-performance-regression-methodology.md). Questions 987–996 meet the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off requirement.

## Lesson 88 — PMU counters, frequency, thermal effects and statistical benchmarking (Questions 997–1006)

997. **[Fundamentals · Beginner]** What is the difference between wall time, task-clock and CPU cycles?  
   **Answer checkpoint:** Wall time includes execution and waiting; task-clock accounts task CPU runtime; cycles are PMU-defined hardware events and their semantics depend on architecture/event.

998. **[Fundamentals · Intermediate]** Why is IPC not a direct measure of useful work?  
   **Answer checkpoint:** Instructions retired per cycle says nothing by itself about instruction quality, device wait, cache behavior, algorithmic work or end-to-end latency.

999. **[Fundamentals · Intermediate]** What do time-enabled and time-running mean for a multiplexed perf event?  
   **Answer checkpoint:** Enabled is the interval the event was requested; running is actual PMU scheduling time. Scaling estimates a full interval only if sampled slices are representative.

1000. **[Fundamentals · Advanced]** Why can CPU frequency and reference cycles diverge?  
   **Answer checkpoint:** Core frequency changes dynamically while a supported reference-cycle event can advance at a reference rate; semantics are architecture-specific and must be checked.

1001. **[Source/API · Advanced]** Which perf_event_attr fields are important when opening a counting event?  
   **Answer checkpoint:** type/config/size, disabled, exclude_user/kernel, pinned/group relationship and read_format; sampling additionally uses period/frequency and sample_type.

1002. **[Source/API · Advanced]** How should an experiment report multiplexing?  
   **Answer checkpoint:** Preserve raw count, time-enabled, time-running, scaled estimate and running percentage; avoid combining ratios from non-overlapping or unrepresentative intervals.

1003. **[Source/API · Advanced]** Why can uncore PMU counts be difficult to attribute to one task or device?  
   **Answer checkpoint:** LLC, memory-controller and fabric events are shared across CPUs/devices; per-task attribution may be unavailable or misleading.

1004. **[Debugging · Senior]** IPC improves after a driver patch but audio p99 latency regresses. What do you investigate?  
   **Answer checkpoint:** Split DMA, IRQ, deferred completion, ALSA period, DSP IPC and userspace scheduling; inspect CPU frequency, affinity, thermal/interconnect state and event loss. IPC is not end-to-end latency.

1005. **[Debugging · Staff]** A perf benchmark regresses only after several minutes on an SoC. How do you distinguish CPU bottleneck from thermal/interconnect/device throttling?  
   **Answer checkpoint:** Record thermal and cooling state, CPU/devfreq residency, energy, queue depth, IRQ placement, link state and device telemetry over time; repeat randomized A/B runs from controlled states.

1006. **[Architecture / trade-off · Staff]** Design a performance CI gate for an NVMe or audio driver with noisy p99 latency.  
   **Answer checkpoint:** Predeclare metric/threshold, control affinity and platform state, randomize paired A/B order, collect sufficient independent repetitions, estimate quantile uncertainty, retain raw data and reject runs with unreported loss or invalid telemetry.

Cross-link: [Lesson 88 — PMU performance counters and statistical benchmarking](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md). Questions 997–1006 satisfy the 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off requirement.

## Lesson 89 — Benchmark engineering, queueing, latency histograms and regression detection (Questions 1007–1016)

1007. **[Fundamentals · Beginner]** State Little's Law and its assumptions.  
   **Answer checkpoint:** L=λW for a stable system with consistent population/boundaries and long-run averages. It does not predict p99 or guarantee stability under overload.

1008. **[Fundamentals · Intermediate]** Distinguish offered arrival rate, achieved throughput, service time and response time.  
   **Answer checkpoint:** Arrivals are offered; throughput completes; service is active processing; response includes waiting plus service inside the chosen boundary. Drops/timeouts must be counted.

1009. **[Fundamentals · Intermediate]** What is coordinated omission and why does a closed-loop load generator hide it?  
   **Answer checkpoint:** During a stall the generator waits and omits arrivals that an external fixed-rate source would have issued, understating tail delay. Choose open/closed-loop according to the real client model.

1010. **[Fundamentals · Advanced]** Why can stage p99 values not be summed to obtain end-to-end p99?  
   **Answer checkpoint:** Percentiles are not additive; stage delays are correlated and the same request's joint distribution matters. Measure end-to-end directly and use stage traces for diagnosis.

1011. **[Source/API · Advanced]** What identity fields should correlate an NVMe completion across reset and tag reuse?  
   **Answer checkpoint:** At least queue identity, tag/request identity, monotonically unique sequence or generation, and controller/reset generation. PID/tag alone is insufficient.

1012. **[Source/API · Advanced]** What must a trustworthy latency histogram manifest preserve?  
   **Answer checkpoint:** Clock/domain, boundaries, units, buckets/precision, sample count, overflow/loss, workload and offered/completed rates, kernel/config, CPU/PM/thermal state and request-key policy.

1013. **[Source/API · Advanced]** Why should queue admission and completion paths use different backpressure rules?  
   **Answer checkpoint:** Admission may block in process context if semantics allow; hard IRQ completion cannot sleep and must not wait for capacity that only it can release. Use bounded nonblocking handling/deferred work/credits.

1014. **[Debugging · Senior]** Audio p99 capture latency rises under bursty DMIC traffic while average throughput is unchanged. What do you inspect?  
   **Answer checkpoint:** Offered versus completed periods, DMA ring occupancy, IRQ/deferred scheduling, ALSA callback and userspace wakeup stages, period deadline, trace loss, CPU affinity, PM and DSP generation.

1015. **[Debugging · Staff]** PCIe reset causes a few apparent multi-second NVMe outliers. How do you determine whether they are real requests or bad joins?  
   **Answer checkpoint:** Join with queue/tag plus request sequence and reset generation; inspect abort/drain semantics, stale completions, tag reuse, IRQ synchronization, trace loss and block timeout/requeue path.

1016. **[Architecture / trade-off · Staff]** Choose between per-request tracing, BPF aggregation and periodic queue counters for production performance monitoring.  
   **Answer checkpoint:** Per-request traces give causality but cost volume/overhead; BPF aggregation reduces export but constrains aggregation/precision and adds verifier/map costs; counters are cheap but cannot reconstruct individual tails. Use layered telemetry and explicitly state observability limits.

Cross-link: [Lesson 89 — Benchmark engineering: queueing, latency histograms and regression detection](lessons/00-foundations/lesson-89-benchmark-engineering-queueing-latency-histograms-regression-detection.md). Questions 1007–1016 satisfy 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off.


## Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets (Questions 1017–1026)

1017. **[Fundamentals · Beginner]** Runnable versus running task?  
   **Answer:** Runnable is eligible to compete on a runqueue; running is currently executing. Wakeup does not imply immediate execution.
1018. **[Fundamentals · Intermediate]** Why keep a hard-IRQ primary handler short?  
   **Answer:** It cannot sleep and extends interrupt-context latency for unrelated work. Acknowledge/mask correctly, capture minimal state and defer.
1019. **[Fundamentals · Intermediate]** IRQ affinity versus task affinity?  
   **Answer:** IRQ affinity selects CPUs eligible to service an interrupt; task affinity constrains task placement. Coordinate queue/vector locality with both.
1020. **[Fundamentals · Advanced]** What changes under PREEMPT_RT, and why are raw_spinlock_t users special?  
   **Answer:** More IRQ work is threaded and spinlock_t semantics are adapted for preemptibility; raw_spinlock_t remains a strict low-level primitive for short atomic regions.
1021. **[Source/API · Advanced]** Explain request_threaded_irq() primary/thread_fn protocol.  
   **Answer:** Primary identifies/acknowledges the source and returns IRQ_WAKE_THREAD to schedule thread_fn; IRQ_HANDLED finishes without waking it. A NULL primary uses the default wake-thread handler.
1022. **[Source/API · Advanced]** Why is irq_set_affinity_hint() not equivalent to irq_set_affinity()?  
   **Answer:** A hint communicates preference to userspace policy; it does not itself enforce routing. Managed IRQs have kernel-owned affinity rules.
1023. **[Source/API · Advanced]** What must remain coherent during task-affinity changes concurrent with CPU hotplug?  
   **Answer:** Task pi_lock/runqueue locking, online/active masks, migration/wakeup races, fallback selection and hotplug serialization.
1024. **[Debugging · Senior]** DMA/IRQ counters look normal but an audio period callback is late. How isolate it?  
   **Answer:** Correlate device completion, IRQ entry/exit, threaded/deferred work, ALSA notification, sched_wakeup/sched_switch and consumer work; include stream generation and trace-loss checks.
1025. **[Debugging · Staff]** A PCIe IRQ thread is pinned to a CPU being offlined and queue stalls appear. What do you inspect?  
   **Answer:** Managed-vector status, IRQ-thread migration, scheduler fallback, cpuset/isolated masks, queue ownership and hotplug ordering. Stress hotplug plus affinity changes and run lockdep.
1026. **[Architecture / trade-off · Staff]** Choose hard-IRQ completion, threaded IRQ, workqueue or dedicated kthread for high-rate DMA.  
   **Answer:** Compare atomic budget, scheduling hop, sleepability, throughput, priority/affinity, worker contention and lifecycle. Keep the primary minimal; select the smallest mechanism meeting measured latency.
Cross-link: [Lesson 90](lessons/00-foundations/lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.

## Lesson 91 — PREEMPT_RT internals, lock semantics and driver migration (Questions 1027–1036)

1027. **[Fundamentals · Beginner]** Why does PREEMPT_RT change lock and interrupt execution semantics instead of merely raising task priorities?  
   **Answer checkpoint:** Latency is bounded by non-preemptible/atomic regions and interrupt work too; scheduler priority cannot preempt a long hard-IRQ or raw-lock region.

1028. **[Fundamentals · Intermediate]** Why is `spinlock_t` not interchangeable with `raw_spinlock_t` on PREEMPT_RT?  
   **Answer checkpoint:** RT `spinlock_t` is preemptible and can block using RT-mutex semantics; raw spinlocks retain strict atomic spinning for tiny low-level regions.

1029. **[Fundamentals · Intermediate]** Explain priority inversion and how priority inheritance helps.  
   **Answer checkpoint:** A high-priority waiter is blocked by a low-priority lock owner while medium-priority work delays the owner. PI boosts the owner so it can release the lock; it cannot fix deadlock or arbitrary firmware delay.

1030. **[Fundamentals · Advanced]** Why does forced IRQ threading not remove the need to acknowledge/mask a level-triggered device source correctly?  
   **Answer checkpoint:** IRQ-thread scheduling does not change device status semantics. A still-asserted source may retrigger or remain pending; follow the device and irqchip flow protocol.

1031. **[Source/API · Advanced]** Describe the `request_threaded_irq()` primary-handler and `thread_fn` contract.  
   **Answer checkpoint:** The primary runs in IRQ context, identifies/acknowledges the source and returns `IRQ_WAKE_THREAD`; the thread runs schedulably. `IRQF_ONESHOT` coordinates line masking but does not replace device-specific status clearing.

1032. **[Source/API · Advanced]** Which audit questions determine whether a `spinlock_t` can remain a normal lock or must be raw?  
   **Answer checkpoint:** All caller contexts, hard-IRQ/NMI reachability, sleepability, lock nesting, maximum hold time, per-CPU assumptions and whether hardware requires atomic exclusion. Never convert mechanically.

1033. **[Source/API · Advanced]** Why is a synchronous mailbox wait while holding a driver lock dangerous on RT?  
   **Answer checkpoint:** Completion may need the same lock or a thread that cannot run; lock ownership plus sleeping wait can deadlock or create priority inversion. Split state protection from wait and use sequence/cancellation.

1034. **[Debugging · Senior]** An audio XRUN appears only on PREEMPT_RT although DMA completion counters are normal. How isolate it?  
   **Answer checkpoint:** Correlate device completion, hard IRQ, IRQ-thread wake/run, ALSA period callback and consumer wake/run; inspect thread priority/affinity, lock contention, runtime PM and trace loss.

1035. **[Debugging · Staff]** A PCIe driver deadlocks during reset when an IRQ thread is active. What ordering and evidence do you require?  
   **Answer checkpoint:** Stop submissions, mark stopping/generation, mask device source, synchronize/free IRQ thread, cancel deferred work, terminate DMA, drain/abort requests, then release mappings/references. Validate no thread can re-enable hardware after teardown begins.

1036. **[Architecture / trade-off · Staff]** Choose between a threaded IRQ, hard-IRQ completion, workqueue and dedicated kthread for a high-rate DMA device on RT.  
   **Answer checkpoint:** Compare atomic work budget, scheduling hops, sleepability, PI/priority control, queue backpressure, throughput, power and lifecycle. Keep hard IRQ bounded; select the smallest mechanism that meets measured end-to-end deadlines.

Cross-link: [Lesson 91 — PREEMPT_RT internals and driver migration](lessons/00-foundations/lesson-91-preempt-rt-locking-irq-threading-driver-migration.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.


## Lesson 92 — Lockdep, lock classes, ww_mutex and deadlock diagnosis (Questions 1037–1046)

1037. **[Fundamentals · Beginner]** What does lockdep model, and why is a lock class different from a lock instance?  
   **Answer:** It tracks observed lock-class dependencies and usage contexts; instances are concrete objects, classes group locks with a shared ordering contract.

1038. **[Fundamentals · Intermediate]** Explain how ABBA locking creates a dependency cycle.  
   **Answer:** One path acquires A then B (A→B); another acquires B then A (B→A). The graph contains a cycle and permits mutual waiting.

1039. **[Fundamentals · Advanced]** Why can lockdep detect IRQ-context hazards even when task/task lock order is consistent?  
   **Answer:** A task can be interrupted while holding a lock that an IRQ handler attempts to acquire; lockdep tracks hardirq/softirq safe/unsafe usage.

1040. **[Fundamentals · Intermediate]** What is the purpose and limitation of lock subclasses?  
   **Answer:** They encode a legitimate nesting hierarchy for same-class locks. They do not serialize, repair a cycle or prove the declared order.

1041. **[Source/API · Advanced]** What does lockdep_assert_held() prove, and what does it not do?  
   **Answer:** It checks a caller-held-lock precondition in supported debug builds. It is not lock acquisition, a memory barrier or synchronization.

1042. **[Source/API · Staff]** Describe the ww_mutex acquisition/backoff contract after -EDEADLK.  
   **Answer:** Use a shared ww_class/context; release/back off acquired reservations as prescribed, slow-lock the contended object and retry; preserve object references and unwind failures.

1043. **[Source/API · Advanced]** Which evidence should accompany a lockdep report in a driver review?  
   **Answer:** Full splat and both acquisition stacks, lock class/subclass names, contexts, config/commit, call graph, callback/teardown paths and reproducer.

1044. **[Debugging · Senior]** PCIe reset hangs only when runtime suspend races queue teardown; lockdep reports pm_lock→queue_lock and queue_lock→pm_lock. How do you fix it?  
   **Answer:** Establish one ownership/order; avoid PM waits under queue lock; split state transition from resume, then revalidate reset generation; quiesce IRQ/DMA before retiring rings.

1045. **[Debugging · Staff]** An audio DSP ioctl hangs when firmware is slow, but lockdep is clean. What can be wrong?  
   **Answer:** The wait may be outside lockdep's model; completion may need a lock held by waiter, or timeout/cancel/late-response logic is broken. Trace request ID and firmware generation.

1046. **[Architecture / trade-off · Staff]** Choose global lock ordering, ww_mutex or a single serialized worker for a multi-queue device.  
   **Answer:** Compare stable known object set, dynamic acquisition, throughput, retry cost, latency, memory and teardown. ww_mutex suits dynamic multi-object reservations; worker simplifies ownership but can bottleneck; sorted order requires stable complete ordering.

Cross-link: [Lesson 92 — Lockdep, Lock Classes, Lock Ordering, ww_mutex and Driver Deadlock Diagnosis](lessons/00-foundations/lesson-92-lockdep-lock-classes-lock-ordering-ww-mutex-deadlock-diagnosis.md). Questions 1037–1046 satisfy 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off.

## Lesson 93 — RCU, refcounting and object lifetime (Questions 1047–1056)

1047. **[Fundamentals · Beginner]** What problem does an RCU grace period solve?  
   **Answer:** It waits for pre-existing RCU readers to leave their read-side critical sections after an object is unpublished; it is a deferred-reclamation boundary, not a reference count.

1048. **[Fundamentals · Intermediate]** Why are RCU and refcounting complementary rather than interchangeable?  
   **Answer:** RCU protects a read-mostly lookup/reclamation interval; refcounts represent ownership that can outlive that interval, such as an open fd or asynchronous request.

1049. **[Fundamentals · Advanced]** Why does a non-NULL pointer not prove object lifetime or validity?  
   **Answer:** Memory may already be freed/reused, or the device may be logically removed/reset. Reachability, lifetime, operational validity and DMA ownership are separate invariants.

1050. **[Fundamentals · Intermediate]** When is SRCU preferable to normal RCU?  
   **Answer:** When read-side critical sections must sleep; SRCU uses explicit per-domain read lock/unlock and has different accounting/costs.

1051. **[Source/API · Advanced]** Explain the safe lookup-to-refcount pattern using RCU and refcount_inc_not_zero().  
   **Answer:** Load under rcu_read_lock(), attempt nonzero ref acquisition before unlock, then use the durable reference. Unlink first and defer dropping the registry's owning reference until pre-existing lookup readers have exited.

1052. **[Source/API · Advanced]** Compare synchronize_rcu(), call_rcu() and kfree_rcu().  
   **Answer:** synchronize_rcu() blocks for a grace period; call_rcu() queues a non-sleeping callback after it; kfree_rcu() is the simple deferred-free form.

1053. **[Source/API · Staff]** Why must final put/release context be designed explicitly?  
   **Answer:** The last reference can be dropped from IRQ, callback or atomic context. A finalizer that sleeps must be deferred to a suitable worker; callback context and module text lifetime must remain valid.

1054. **[Debugging · Senior]** A PCIe device is removed while an fd remains open. KASAN reports use-after-free in ioctl. What ownership design is needed?  
   **Answer:** Keep a software object reference per open fd, detach it from discovery, mark it offline, stop hardware/IRQs/DMA, make operations return a terminal error, and free only after final release.

1055. **[Debugging · Staff]** An NVMe-like queue reports a completion after reset and the slot has already been reused. How prevent corruption?  
   **Answer:** Stop submissions, quiesce/abort old requests and DMA, advance reset generation, and validate tag plus generation/request identity before touching current request state. A queue index alone is insufficient.

1056. **[Architecture / trade-off · Staff]** Choose mutex, refcount, RCU+refcount or SRCU for a read-mostly DSP endpoint registry with long-lived handles.  
   **Answer:** Mutex is simplest for low-rate lookup; RCU+refcount suits frequent nonblocking lookups plus durable handles; SRCU if readers sleep. Compare contention, grace-period/callback memory, atomic ref traffic and lifecycle complexity.

Cross-link: [Lesson 93 — RCU, Refcounting and Object Lifetime Engineering](lessons/00-foundations/lesson-93-rcu-refcounting-object-lifetime-driver-teardown.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.

## Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown (Questions 1057–1066)

1057. **[Fundamentals · Beginner]** Why is a CPU virtual or physical address not automatically a valid DMA address?  
   **Answer:** Device addressing can include bus windows, IOMMU IOVAs, DMA masks and bounce buffering. Only the DMA API returned dma_addr_t is valid for that device and mapping lifetime.

1058. **[Fundamentals · Intermediate]** Compare coherent and streaming DMA mappings.  
   **Answer:** Coherent allocations provide shared visibility without streaming sync transitions, but still require ordering. Streaming mappings have explicit direction and CPU/device ownership transitions via map/unmap or sync APIs.

1059. **[Fundamentals · Advanced]** Why does dma_wmb() not replace dma_sync_single_for_device()?  
   **Answer:** The barrier orders DMA-visible memory operations; sync performs architecture-specific cache/ownership maintenance for streaming mappings. They solve different problems.

1060. **[Fundamentals · Intermediate]** What is an IOVA and what does an IOMMU fault indicate?  
   **Answer:** An IOVA is a device-visible address translated by the IOMMU. A fault means a transaction could not be translated or violated permissions; correlate requester, domain, access, address and device state.

1061. **[Source/API · Advanced]** What must a driver do after dma_map_single()?  
   **Answer:** Check dma_mapping_error(), program the returned DMA address, obey direction/ownership sync rules, ensure completion/quiescence, then unmap exactly once with matching device/size/direction.

1062. **[Source/API · Advanced]** Why can dma_map_sg() return a mapped segment count different from input nents?  
   **Answer:** The DMA layer can merge entries. Program hardware from mapped entries/count, but unmap with the original scatterlist and original input count as specified by the API.

1063. **[Source/API · Staff]** What ordering is required around a coherent descriptor ownership bit?  
   **Answer:** Fill fields, use the required DMA write barrier before publishing ownership/doorbell; on completion observe ownership/status then use the appropriate DMA read barrier before dependent fields. MMIO ordering is device/platform-specific.

1064. **[Debugging · Senior]** An IOMMU reports a write fault to an IOVA shortly after queue reset. How do you triage it?  
   **Answer:** Correlate RID/domain/PASID, IOVA/access with map/unmap records, descriptor contents, request generation, reset/idle acknowledgement, IRQ and DMA-stop timeline. Suspect late access or stale descriptor before random corruption.

1065. **[Debugging · Staff]** Audio capture corrupts only on a non-coherent SoC; x86 testing passes. What evidence do you seek?  
   **Answer:** Verify DMA_FROM_DEVICE direction, sync-for-CPU before reading and sync-for-device before reuse, buffer ownership, cache-line sharing and period completion. x86 success is not proof of portability.

1066. **[Architecture / trade-off · Staff]** For high-rate DSP payloads, choose coherent buffers, per-transfer map/unmap or persistent streaming mappings.  
   **Answer:** Compare cache behavior, map overhead, sync cost, IOVA pressure, memory, latency and lifecycle complexity. Coherent control rings plus streaming payloads are common, but measure the platform and keep ownership explicit.

Cross-link: [Lesson 94 — DMA Ownership, Cache Coherency, IOMMU Faults and Teardown](lessons/00-foundations/lesson-94-dma-ownership-cache-coherency-iommu-faults-and-teardown.md). This set has 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.


## Lesson 95 — PCIe DMA queues, MSI-X, reset recovery and IOMMU (Questions 1067–1076)

1067. **[Fundamentals · Beginner]** What is the difference between a PCI BAR mapping and a DMA mapping?  
   **Answer:** A BAR maps device registers/resources into CPU I/O space; a DMA mapping produces a device-visible address for memory transactions. They are different address domains and APIs.

1068. **[Fundamentals · Intermediate]** Why must a driver handle pci_alloc_irq_vectors() returning fewer vectors than requested?  
   **Answer:** MSI/MSI-X resources are finite and platform/device constraints apply. The driver must either support a reduced/shared-vector topology or fail cleanly when its minimum requirement is not met.

1069. **[Fundamentals · Advanced]** Why is synchronize_irq() insufficient before freeing a DMA ring?  
   **Answer:** It waits for Linux handler execution to finish, not for the endpoint to stop issuing or completing DMA. Hardware quiescence and transaction-drain guarantees are separate.

1070. **[Fundamentals · Intermediate]** What does PCIe Requester ID contribute to IOMMU fault diagnosis?  
   **Answer:** It attributes a transaction to a PCI function/requester and helps identify the domain/device context associated with the fault, alongside IOVA, access type and PASID where present.

1071. **[Source/API · Advanced]** Explain a safe relationship between pci_set_master() and queue initialization.  
   **Answer:** Initialize and publish valid DMA mappings/descriptors and establish the device's safe queue state before enabling bus mastering. Exact ordering must follow device programming requirements; do not allow DMA into uninitialized memory.

1072. **[Source/API · Advanced]** What must a driver verify when using pci_alloc_irq_vectors() and pci_irq_vector()?  
   **Answer:** Check the returned vector count, ensure it meets the driver's minimum topology, map each allocated index to the correct queue/control role, and unwind requested IRQs before freeing vectors.

1073. **[Source/API · Staff]** How do PCI error-recovery callbacks differ from an ordinary device-specific reset worker?  
   **Answer:** AER recovery is coordinated by PCI core through driver error handlers and slot/function recovery phases. A private reset worker must not race or bypass the PCI core's recovery ownership; coordinate queue freeze, reset scope and resume with the framework.

1074. **[Debugging · Senior]** An IOMMU write fault appears after FLR. Which evidence distinguishes stale DMA from a bad descriptor?  
   **Answer:** Correlate RID/domain/PASID and IOVA with map/unmap timestamps, queue generation, descriptor contents, device idle acknowledgement, reset completion and bus-master/transaction drain timeline.

1075. **[Debugging · Staff]** A device completes requests but userspace sees intermittent timeouts only after CPU hotplug. What do you inspect?  
   **Answer:** IRQ affinity/vector-to-queue mapping, CPU offline migration, per-CPU completion assumptions, queue service scheduling, interrupt masking and lost-wakeup paths. Verify completion entries exist independently of interrupt delivery.

1076. **[Architecture / trade-off · Staff]** Choose one MSI-X vector per queue, shared vectors or hybrid topology for a high-queue-count PCIe accelerator.  
   **Answer:** Compare vector availability, demultiplexing cost, contention, tail latency, affinity/hotplug complexity and CPU/power cost. A hybrid admin vector plus grouped I/O queues can balance constraints; benchmark rather than assume one-vector-per-queue is always best.

Cross-link: [Lesson 95 — PCIe DMA Queues, MSI-X Completion, Reset Recovery and IOMMU Isolation](lessons/00-foundations/lesson-95-pcie-dma-queues-msix-reset-recovery-iommu-isolation.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.


## Lesson 96 — PCIe AER, DPC, surprise removal and recovery orchestration (Questions 1077–1086)

1077. **[Fundamentals · Beginner]** What is the purpose of PCIe AER?  
   **Answer:** It reports PCIe error status/severity, including correctable and uncorrectable conditions, so the platform/kernel can log and coordinate handling. It is not itself a complete endpoint recovery mechanism.

1078. **[Fundamentals · Intermediate]** How does DPC differ from AER?  
   **Answer:** AER detects/reports errors and their severity; Downstream Port Containment can contain traffic below a port after a trigger. Containment does not replace driver recovery or prove endpoint internal DMA has stopped.

1079. **[Fundamentals · Advanced]** Why do fatal and non-fatal uncorrectable errors have different recovery implications?  
   **Answer:** Fatal indicates an unreliable/frozen channel and requires reset in the documented recovery policy; non-fatal may allow recovery without reset if affected drivers agree the channel remains usable.

1080. **[Fundamentals · Intermediate]** What is surprise removal?  
   **Answer:** The device disappears without orderly software shutdown. Config/MMIO access and pending completions may no longer be reliable; gate access and make teardown/recovery safe without device cooperation.

1081. **[Source/API · Advanced]** What is the purpose of pci_error_handlers and error_detected()?  
   **Answer:** The handler table registers driver recovery callbacks. error_detected() stops normal activity and returns whether the driver can recover, needs reset or must disconnect, participating in PCI core hierarchy coordination.

1082. **[Source/API · Advanced]** When is slot_reset() called and what should it establish?  
   **Answer:** During PCI core-coordinated reset recovery. The driver revalidates/reinitializes function-specific state, queues, DMA and IRQ resources as required, returning recovered or disconnect; exact permitted operations follow the target kernel contract.

1083. **[Source/API · Staff]** Why must a driver not create a parallel private reset framework that ignores PCI core recovery?  
   **Answer:** PCI core owns hierarchy/reset coordination and sibling impact. A private path can race service drivers, reset scope and other functions. Integrate device-specific steps into the framework unless documented hardware needs justify otherwise.

1084. **[Debugging · Senior]** A fatal AER event is followed by endless I/O timeouts. What timeline do you reconstruct?  
   **Answer:** AER severity/source, DPC trigger/containment, affected function callbacks and results, queue freeze, request disposition, reset scope, slot_reset, firmware readiness, IRQ/work drain and upper-layer resume. Identify the first missing transition.

1085. **[Debugging · Staff]** Surprise removal causes a crash in a recovery worker. What do you inspect?  
   **Answer:** First config/MMIO after link loss, unchecked config access, BAR dereferences, timers/work/IRQ gating, reference lifetime, callback/workqueue lock cycles and whether removal/recovery are serialized/idempotent.

1086. **[Architecture / trade-off · Staff]** When should a driver disconnect rather than attempt in-place recovery after ambiguous DMA/write completion?  
   **Answer:** If channel/device state or operation outcome cannot be established safely, disconnect may preserve integrity at availability cost. In-place repair needs evidence of trustworthy channel state, request disposition and DMA quiescence; compare integrity, downtime and complexity.

Cross-link: [Lesson 96 — PCIe Error Containment, AER, DPC, Surprise Removal and Recovery Orchestration](lessons/00-foundations/lesson-96-pcie-aer-dpc-surprise-removal-recovery-orchestration.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.


## 1087–1096. PCIe Root Complex and Host Controller Engineering (Lesson 97)

1087. **[Fundamentals · Intermediate]** What is the difference between a PCI Host Bridge and a Root Port?  
   **Answer:** The Host Bridge connects the CPU/system address domain to the PCI hierarchy and owns host resource windows. A Root Port is a PCI-to-PCI bridge below the host bridge that connects a downstream bus/link. They are different objects and have different discovery/ownership roles.

1088. **[Fundamentals · Intermediate]** Why is a PCI host bridge normally described by firmware or a platform driver instead of discovered by scanning?  
   **Answer:** It is the mechanism that provides configuration-space access to the bus being scanned. Firmware (ACPI/MCFG or DT) or a platform host-controller driver must first create/register that access path; downstream functions can then be enumerated.

1089. **[Fundamentals · Advanced]** Distinguish DT `ranges` and `dma-ranges` for a PCIe host.  
   **Answer:** `ranges` describes outbound CPU-to-PCI I/O/MMIO windows. `dma-ranges` describes inbound PCI bus-to-system memory translation for downstream DMA. Neither replaces the DMA API or an IOMMU domain.

1090. **[Fundamentals · Advanced]** What does ECAM provide and which tuple selects a configuration register?  
   **Answer:** ECAM is a memory-mapped configuration-space mechanism. Segment/bus/device/function and register offset select a function's config location; base, bus range and addressing must match firmware/platform description.

1091. **[Source/API · Advanced]** What contract does `struct pci_ops` provide?  
   **Answer:** PCI core uses its read/write callbacks to access function configuration space. A controller implements transaction semantics or uses generic ECAM accessors; it must honor access sizes, alignment, absent-device and error semantics.

1092. **[Source/API · Advanced]** What work is performed by `pci_host_probe()` in a host-controller probe path?  
   **Answer:** It hands a configured host bridge to PCI core for registration and bus scanning/enumeration. It must be called only after the bridge resources, config access, translations and required interrupt plumbing are ready.

1093. **[Source/API · Staff]** Why are ECAM invalidation, draining in-flight config accesses and freeing ECAM backing storage separate operations?  
   **Answer:** New accesses must be rejected, existing readers must finish, and old bus/bridge references may still hold the config object. The storage/mapping cannot be freed until its final lifetime reference is released.

1094. **[Debugging · Senior]** A DT PCIe host probes successfully but no endpoint enumerates. How do you isolate the fault?  
   **Answer:** Check supplier readiness and reset/PHY/clock sequencing, link state, bus range, config-space transaction errors, ECAM/`pci_ops`, outbound/inbound windows and resource setup. Empty scan output alone does not prove endpoint absence.

1095. **[Debugging · Staff]** After ACPI root-bridge removal and re-addition, config accesses hit stale state or BAR allocation fails. What do you inspect?  
   **Answer:** Root-bus/host-bridge references, release callback reachability, ECAM invalidation and in-flight accesses, resource-tree parent/child detachment, I/O remapping, old bus users and SR-IOV VF/PF references. Reuse of the same bus range makes stale resources visible.

1096. **[Architecture / trade-off · Staff]** When should a SoC use generic ECAM, an IP-vendor host core with glue, or a fully custom host-controller driver?  
   **Answer:** Prefer generic ECAM when firmware configures a standard aperture; reuse DesignWare/Cadence common cores plus glue when the IP matches; build custom only for genuinely different RC behavior. Compare code ownership, translation/MSI coverage, PM/reset integration, portability, maintenance and upstream acceptance.

Cross-link: [Lesson 97 — PCIe Root Complex, Host Controller Drivers, Firmware Discovery and Error Ownership](lessons/00-foundations/lesson-97-pcie-root-complex-host-controller-firmware-first-aer.md). This set contains 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.


## Lesson 98 — USB xHCI rings, TRBs, DMA and recovery (Questions 1097–1106)

Cross-link: [Lesson 98 — USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery](lessons/00-foundations/lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md).

1097. **[Fundamentals · Beginner]** What are the command, transfer and event rings in xHCI, and who produces each?  
   **Answer:** The host driver produces command and transfer TRBs for controller consumption; the controller produces event TRBs for host consumption. Their ownership and cycle state are distinct.

1098. **[Fundamentals · Intermediate]** What does the xHCI TRB cycle bit represent?  
   **Answer:** It distinguishes the current generation/ownership of a ring slot during wraparound. It is not a CPU lock and does not replace DMA synchronization or object lifetime protection.

1099. **[Fundamentals · Intermediate]** Why does USB use URBs instead of exposing xHCI TRBs to every function driver?  
   **Answer:** URBs provide a controller-independent transfer abstraction. HCDs translate it to controller-specific descriptors, DMA, scheduling and completion handling.

1100. **[Fundamentals · Intermediate]** Compare bulk and isochronous USB transfers.  
   **Answer:** Bulk prioritizes reliable delivery with retries but has no fixed latency guarantee. Isochronous reserves periodic service and prioritizes timing; missed data is generally not retried like bulk.

1101. **[Source/API · Advanced]** Trace `usb_submit_urb()` to xHCI hardware notification.  
   **Answer:** USB core validates/prepares the URB, calls the HCD enqueue path, xHCI builds a TD on the endpoint transfer ring, publishes descriptors with required ordering and rings the endpoint doorbell.

1102. **[Source/API · Advanced]** Why is `usb_unlink_urb()` not equivalent to freeing the transfer buffer?  
   **Answer:** Unlink initiates cancellation; controller activity and completion callbacks may still be outstanding. The caller must use the documented completion/synchronization contract before freeing request or buffer memory.

1103. **[Source/API · Staff]** What must be proven before freeing an xHCI ring after controller reset?  
   **Answer:** No new submissions can target it, controller DMA is quiesced per hardware guarantees, interrupt/event processing is synchronized, callbacks/work are drained, and no software references remain. A timeout alone is not proof.

1104. **[Debugging · Advanced]** URBs stop completing, but `/proc/interrupts` shows the xHCI IRQ counter increasing. What do you inspect?  
   **Answer:** Event-ring producer/dequeue positions and cycle state, interrupter status, event decoding, TD-to-URB lookup, completion codes, and whether USB core dispatch reaches the client. IRQ count alone does not prove event consumption.

1105. **[Debugging · Staff]** USB audio XRUNs occur under CPU load while packet statuses appear successful. How do you isolate the cause?  
   **Answer:** Correlate ALSA period deadlines, URB completion timestamps, packet actual lengths/status, feedback rate, IRQ moderation/affinity, scheduler latency and runtime PM. Separate late host completion from clock drift or codec/DSP faults.

1106. **[Architecture / trade-off · Staff]** Should an xHCI design use one event ring/interrupter or multiple rings with affinity?  
   **Answer:** One ring simplifies ordering and debug but can concentrate IRQ work. Multiple rings can improve parallelism and latency isolation at the cost of memory, vector/routing limits and more complex ownership/reset synchronization. Measure workload and hardware limits before choosing.

 

## Lesson 99 — USB Gadget, UDC, EP0 and Dual-Role Lifecycle (Questions 1107–1116)

**Cross-link:** [Lesson 99](lessons/00-foundations/lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md)

### Fundamentals
**1107. [Easy] What is the distinction between a USB HCD and UDC?**  
Answer checkpoint: HCD schedules and manages host-side transactions; UDC implements the peripheral side where the host initiates bus activity.

**1108. [Medium] Why does a gadget function use the composite and UDC frameworks instead of programming controller registers?**  
Answer checkpoint: Separation of class/protocol behavior from controller-specific endpoint, DMA and interrupt mechanics improves reuse and portability.

**1109. [Medium] What are the setup, data and status stages of a control transfer?**  
Answer checkpoint: SETUP carries request metadata; optional DATA transfers wLength bytes in the indicated direction; STATUS completes the control transaction, commonly with a zero-length packet.

**1110. [Medium] Why is EP0 special?**  
Answer checkpoint: It is the mandatory default control endpoint used for enumeration and standard/class/vendor control requests, including requests that alter device configuration.

### Source/API and implementation
**1111. [Medium] Trace usb_ep_queue() to a DWC3 transfer.**  
Answer checkpoint: Function queues usb_request through UDC core to controller endpoint ops; DWC3 prepares controller descriptors/DMA and starts the endpoint transfer. Completion is returned through the UDC request giveback path.

**1112. [Hard] Why must a gadget function not free a usb_request immediately after usb_ep_dequeue()?**  
Answer checkpoint: Establish the exact UDC dequeue contract and callback synchronization; hardware/event processing may still own request state until the controller path has retired it and completion ownership is resolved.

**1113. [Hard] What must be coordinated during DWC3 host-to-device role switch?**  
Answer checkpoint: Stop new old-role work, drain/abort requests and transfers, prove DMA quiescence, synchronize IRQ/work/callbacks, switch controller/PHY/VBUS/clock state, then publish the new role; rollback on failure.

### Debugging scenarios
**1114. [Hard] Enumeration succeeds but the gadget stalls on SET_CONFIGURATION. What do you inspect?**  
Answer checkpoint: Host setup packet, composite dispatch, configuration/function set_alt, endpoint autoconfiguration, descriptor consistency, endpoint enable result, UDC event and EP0 status stage.

**1115. [Staff] A role switch produces an IOMMU fault after the old gadget has been unbound. What is the likely class of bug?**  
Answer checkpoint: Request/ring/buffer memory or IOVA was released/reused before hardware DMA was proven quiescent; trace request generations, controller stop/reset completion, IRQ/event drain and IOMMU requester identity.

### Architecture / trade-off
**1116. [Staff] Should role policy live in a gadget function, DWC3 glue driver or the USB role-switch framework?**  
Answer checkpoint: Generic policy/notification belongs in the role-switch/connector framework; controller mode and hardware sequencing belong in DWC3/SoC glue; gadget functions should not independently arbitrate system role. Compare portability, board-specific sequencing, ownership and failure rollback.


## Lesson 100 — USB Type-C, PD, TCPM, UCSI and Connector Policy (Questions 1117–1126)

**Cross-link:** [Lesson 100](lessons/00-foundations/lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md)

### Fundamentals
1117. **[Easy]** Why are USB Type-C power role and data role independent?  
   **Answer:** Source/Sink describes power direction; DFP/UFP describes USB data-host/device relationship. Policy and hardware can support combinations other than Source=Host.
1118. **[Medium]** What do Rp and Rd communicate on CC?  
   **Answer:** Rp advertises source current capability; Rd identifies a sink termination. CC detection also provides attach/orientation information.
1119. **[Medium]** What is the role of the Type-C connector class?  
   **Answer:** It exposes a common kernel/userspace model of ports, partners, cables and alternate modes; it is not itself the PD policy engine.
1120. **[Medium]** TCPM versus UCSI: what is the key ownership difference?  
   **Answer:** TCPM runs software Type-C/PD policy against a suitable TCPC; UCSI communicates with a platform policy manager, commonly firmware/EC, which owns much of the autonomous policy.

### Source/API and implementation
1121. **[Hard]** Trace a TCPCI alert into a connector role update.  
   **Answer:** TCPC IRQ/status handling reads controller state/messages, TCPM advances policy and issues operations, then connector class and role/mux/power providers are updated through their APIs.
1122. **[Hard]** Why must UCSI command completion and connector notifications be synchronized separately?  
   **Answer:** They represent distinct asynchronous events; a lost notification must not be confused with command failure, and shared command buffers/waiters must remain valid through timeout and removal.
1123. **[Staff]** What must be synchronized when unregistering a UCSI transport?  
   **Answer:** Stop new commands, disable/flush notification sources and work, terminate or wake command waiters, detach connector objects, then release transport mappings/resources. devm alone does not drain asynchronous callbacks.

### Debugging scenarios
1124. **[Hard]** PD reports an accepted higher-voltage contract, but measured VBUS remains at 5 V. What do you investigate?  
   **Answer:** Correlate Request/Accept/PS_RDY and hard-reset/timeout state with regulator/charger operations, board power path and measurement. Connector role/status alone is not electrical proof.
1125. **[Staff]** After resume, the TCPC IRQ storms and the port never reattaches.  
   **Answer:** Inspect level-triggered alert status/ack ordering, wake IRQ balance, controller context restore, pending work and CC state. Verify the IRQ source is deasserted before re-enabling it; preserve wake semantics.

### Architecture / trade-off
1126. **[Staff]** When choose TCPM/TCPCI over autonomous firmware plus UCSI?  
   **Answer:** Choose TCPM when the controller exposes policy primitives and OS control is required; UCSI suits firmware-owned autonomous policy. Compare low-power timing, debug visibility, firmware dependencies, protocol compliance, transport reliability and ownership conflicts. Never run two competing policy engines.


## Lesson 101 — USB4, Thunderbolt and platform NHI (Questions 1127–1136)

**Cross-link:** [Lesson 101](lessons/00-foundations/lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md)

### Fundamentals
1127. **[Easy]** What is a USB4 router?  
Answer: A fabric forwarding element with ports and protocol adapters; it is not simply a USB host controller.
1128. **[Medium]** Distinguish a path from a tunnel.  
Answer: A path is a configured forwarding relationship; a tunnel is the logical end-to-end protocol transport built from path resources.
1129. **[Medium]** What does the NHI do?  
Answer: It provides the host-side interface/control and event mechanism to the host router; implementations need not all be PCI functions.
1130. **[Medium]** Why can USB3, PCIe and DisplayPort share one cable?  
Answer: The fabric routes distinct protocol traffic through adapters/tunnels while sharing finite physical-link and router resources.

### Source/API and implementation
1131. **[Hard]** Trace NHI event processing to router discovery in a pinned tree.  
Answer: Identify IRQ/event ring ownership, deferred work, domain notification, router capability reads and object publication from actual target-version source.
1132. **[Staff]** Why is a platform NHI abstraction not equivalent to wrapping `struct pci_dev` in another pointer?  
Answer: Platform resources, IRQ topology, reset, clocks, power, DMA and firmware ownership differ; the core contract must express capabilities without PCI assumptions.
1133. **[Hard]** What must probe unwind do after IRQ registration but before domain publication?  
Answer: Mask device sources, synchronize/free IRQ, cancel/drain work, stop DMA, release rings and unwind power/resources in reverse dependency order.

### Debugging
1134. **[Staff]** A router disappears during tunnel setup and the NHI reports a late completion.  
Answer: Check object references/generation, control transaction lifetime, event-ring ownership and exactly-once completion; do not free router/tunnel state while callbacks can reference it.
1135. **[Staff]** PCIe storage works but platform NHI IOMMU faults under load.  
Answer: Verify requester/stream ID, DMA mask, IOVA mapping, coherency and firmware DMA topology; PCI BDF assumptions may not apply to platform devices.

### Architecture trade-off
1136. **[Staff]** Should PCI NHI and platform NHI share one module or separate transport modules over a core?  
Answer: Compare module dependencies, code footprint, init/exit ordering, API stability, testability and platform reuse. Separate front ends can remove hard PCI dependency, but only if core interfaces do not leak transport-specific assumptions.  


## Lesson 102 — USB4 Connection Manager (Questions 1137–1146)

Cross-link: [Lesson 102](lessons/00-foundations/lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md)

### Fundamentals
1137. **[Easy]** Why separate link, topology, authorization and tunnel state? — Link-up is physical; topology identifies routers; authorization grants policy permission; tunnel activation programs a data path.
1138. **[Medium]** Why can a tunnel exist before Linux enumerates its child? — Firmware/ICM may create it before OS discovery; Linux reconciles existing topology.
1139. **[Medium]** Why is UUID not authorization? — Identity correlates a router/domain; authorization and IOMMU isolation are separate security decisions.
1140. **[Medium]** Path versus tunnel? — Path describes forwarding hops/resources; tunnel is the logical protocol transport using configured paths/adapters.

### Source/API and implementation
1141. **[Hard]** Trace software CM versus ICM in v7.4-rc6. — Follow domain/NHI startup and inspect icm.c, tb.c, switch.c and tunnel.c; record context, locks, transport, response/event and unwind.
1142. **[Staff]** What belongs in a generation-safe transaction ledger? — Transaction ID, referenced target, topology generation, expected response class, deadline/state and exactly-once terminal completion owner; verify actual target-tree fields.
1143. **[Hard]** Why validate PCIe adapter state before tunnel programming? — A stale/not-ready adapter can reject or mishandle path setup; inspect the pinned source and Detect-state stable fix.

### Debugging
1144. **[Staff]** Router disconnects during allocation; late success arrives. — Invalidate generation, stop new requests, retain references, reject stale responses, drain IRQ/work/callbacks and free only after DMA quiescence.
1145. **[Staff]** Two USB4 hosts connect but lane bonding fails with loop detection. — Compare Domain UUIDs and inter-domain responses; UID-derived duplicate identity is the cause described by the proposed UUID v3 patch, not yet assumed released.

### Architecture / trade-off
1146. **[Staff]** Global CM worker or per-router workers? — Global serialization simplifies ordering but causes head-of-line blocking; per-router concurrency improves parallelism but needs explicit shared-resource arbitration, references and lock ordering.


## Lesson 103 — USB4 bandwidth and tunnel arbitration (Questions 1147–1156)

Cross-link: [Lesson 103](lessons/00-foundations/lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md)

### Fundamentals
1147. **[Easy]** Why is advertised USB4 link rate not equal to application payload throughput? — Encoding, framing, flow control, protocol overhead, direction and shared-path constraints reduce usable payload.
1148. **[Medium]** Why must bandwidth accounting be directional? — Transmit and receive capacity are distinct budgets; adding both creates a misleading one-way capacity figure.
1149. **[Medium]** What is the difference between a tunnel reservation and observed throughput? — Reservation is admitted/configured capacity; measured throughput depends on protocol overhead, traffic pattern, endpoint and bottlenecks.
1150. **[Medium]** Why must every hop on a multi-router path be checked? — A shared/intermediate link or adapter may be the bottleneck even when the host-facing link has spare capacity.

### Source/API and implementation
1151. **[Hard]** How would you trace DP tunnel creation in Linux v7.4-rc6? — Follow the DP tunnel helper and CM-specific path construction in drivers/thunderbolt/tunnel.c, path.c and tb.c; verify exact call sites and ICM/software-CM split.
1152. **[Staff]** How do you prevent two concurrent requests from overcommitting a shared hop? — Atomically reserve all edge/direction resources under a deterministic locking/transaction scheme; roll back only acquired reservations in reverse order.
1153. **[Hard]** Why should admission arithmetic use checked integer operations? — Overflow, unit conversion and rounding can turn an impossible request into an apparently fitting one; define units and bounds explicitly.

### Debugging scenarios
1154. **[Staff]** A DP tunnel succeeds but PCIe NVMe tail latency rises under load. What do you inspect? — Shared path hops/directions, protocol arbitration, link retraining, PCIe MPS/MRRS/credits and endpoint behavior; measure p99/p99.9 latency rather than infer from average bandwidth.
1155. **[Staff]** A tunnel command times out, but a later query shows the path active. Why is blind retry unsafe? — Completion loss is ambiguous; hardware may have accepted the operation. Reconcile state and use transaction identity/idempotent cleanup before retry.

### Architecture / trade-off
1156. **[Staff]** Strict per-hop reservation or best-effort statistical sharing? — Strict reservation improves admission predictability but can strand capacity; statistical sharing improves utilization but risks tail latency and starvation. State measurable QoS goals and fairness policy.


## Lesson 104 — USB4 observability, performance and fault injection (Questions 1157–1166)

Cross-link: [Lesson 104 — USB4 observability and performance characterization](lessons/00-foundations/lesson-104-usb4-observability-performance-characterization-fault-injection.md)

### Fundamentals
1157. **[Easy]** Why is an application timeout insufficient to identify a USB4 failure layer? — The same symptom can result from connector policy, NHI/event handling, router/CM state, tunnel setup, PCIe/USB/ALSA, DMA, scheduling or power. Correlate evidence across layers.
1158. **[Medium]** Why must trace event availability be discovered at runtime? — Events depend on kernel config, architecture, modules and vendor changes. Check tracefs available_events; an absent event is not proof the code path did not execute.
1159. **[Medium]** Distinguish throughput, latency, jitter and recovery time. — Throughput is work per unit time; latency is completion delay; jitter is variation; recovery time is time from fault to restored service. A bandwidth number cannot substitute for tail latency.
1160. **[Medium]** Why record trace-buffer loss statistics? — Dropped/overwritten events can remove causal transitions, so ordering conclusions from an incomplete trace are unsafe.

### Source/API and implementation
1161. **[Hard]** How do you safely discover Thunderbolt-related traceable functions? — Inspect the running kernel's available_filter_functions, then filter a bounded set. Do not assume names or inlining/config behavior; pin source to the tested release.
1162. **[Staff]** Design a tracepoint for an asynchronous tunnel operation. — Include operation/type, generation, opaque request correlation ID, result and duration; define context and units, avoid sensitive topology/addresses, and prove referenced objects remain valid until emission.
1163. **[Hard]** Why prefer tracepoints or bounded ftrace over printk in a high-rate IRQ/URB path? — Structured low-overhead instrumentation is controllable; printk can serialize/perturb timing and flood logs. Measure overhead and only add new trace ABI for a demonstrated gap.

### Debugging scenarios
1164. **[Staff]** USB audio XRUNs only during NVMe traffic. How do you distinguish fabric contention from scheduler/DSP delay? — Correlate PCM period/XRUN timestamps, URB completion, IRQ/scheduler trace, PCIe p99 latency, platform clocks/thermal state; isolate audio-only, NVMe-only and mixed workloads and falsify each hypothesis.
1165. **[Staff]** Trace shows no NHI interrupt but topology changes. What do you check? — IRQ affinity/vector and /proc/interrupts, polling/firmware-managed mode, event filters, trace loss, alternate CPU/clock and firmware counters. Absence from one trace is not proof no event occurred.

### Architecture / trade-off
1166. **[Staff]** Should every Thunderbolt operation gain a permanent tracepoint, or should engineers use dynamic ftrace/debug first? — Start with existing events and dynamic instrumentation. Add stable typed tracepoints only for recurring observability gaps; balance overhead, ABI/maintenance cost, privacy, usefulness and maintainers' acceptance.



## Lesson 105 — USB4/Thunderbolt security, authorization and DMA isolation (Questions 1167–1176)

Cross-link: [Lesson 105 — USB4 security and DMA isolation](lessons/00-foundations/lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md)

### Fundamentals
1167. **[Easy]** Why are device authorization and DMA isolation separate controls? — Authorization is a policy decision to enable a device/tunnel; IOMMU translation constrains DMA requester access to mapped memory. Neither proves firmware authenticity or eliminates driver attack surface.
1168. **[Medium]** What does an IOMMU DMA mapping represent? — A device-visible IOVA translated for a particular requester/domain to permitted physical pages; use the DMA API and do not assume DMA address equals CPU physical address.
1169. **[Medium]** Why does PCIe topology matter to isolation? — Requester IDs, bridges, aliases and ACS affect attribution and isolation granularity; inspect actual IOMMU groups rather than equating one function with one isolation unit.
1170. **[Medium]** Why can deauthorizing a Thunderbolt device be disruptive? — It may tear down its PCIe tunnel and cause PCI hot-remove; outstanding storage or other I/O can fail and data may be lost if applications/filesystems were not quiesced.

### Source/API and implementation
1171. **[Hard]** Which Linux Thunderbolt attributes help distinguish security policy and DMA protection? — Inspect the domain security and iommu_dma_protection attributes and per-device authorized state where exposed; availability and semantics must be checked on the running kernel/platform.
1172. **[Staff]** What must a driver prove before unmapping and freeing a DMA buffer during hot-unplug? — Stop submissions, synchronize IRQ/work/completions, establish device DMA quiescence or containment, retire requests exactly once, then unmap/release; a timeout alone is not proof of idle hardware.
1173. **[Hard]** How would you trace a PCIe requester to its IOMMU isolation boundary? — Record BDF/requester identity and upstream topology, inspect IOMMU group membership and firmware mappings, correlate IOMMU fault records, and verify actual DMA API domain attachment; do not infer from a single boot message.

### Debugging scenarios
1174. **[Staff]** A device is authorized but issues IOMMU faults after reset. What do you investigate? — Reset epoch, stale descriptors/completions, requester-ID/domain attachment, mapping lifetime, DMA ordering, firmware reinitialization and fault IOVA/access. Do not disable IOMMU globally or reuse buffers before quiescence.
1175. **[Staff]** A mounted NVMe device disappears when a Thunderbolt authorization policy revokes it. How do you prevent data loss? — Coordinate userspace eject/unmount and outstanding writes; inspect block/filesystem error handling and surprise-removal path. Authorization revocation is a PCI hot-remove event, not a cosmetic policy update.

### Architecture / trade-off
1176. **[Staff]** Compare strict user authorization plus IOMMU against automatic authorization when DMA protection is reported. — Strict policy adds user friction but preserves explicit intent and defense in depth. Auto-authorization improves UX but trusts platform reporting and policy; it still does not authenticate firmware or remove driver/protocol attack surface. State threat assumptions and test topology, reset and revocation.



## Lesson 106 — USB4 firmware trust, NVM integrity and recovery (Questions 1177–1186)

### Fundamentals
1177. **[Easy]** Why is a successful NVM write not proof of a successful firmware update? — Authentication, activation/reset, re-enumeration and post-boot health are separate phases; the active image may remain old or the device may fail to return. [Lesson 106 §3–7]
1178. **[Medium]** Distinguish metadata authenticity, payload integrity and device-side image authentication. — Signed repository metadata authenticates the expected release/checksum; hashing detects payload mismatch; controller ROM/bootloader authentication enforces the device's firmware trust policy. Each has a separate trust anchor. [§3]
1179. **[Medium]** Why are NVM operations vendor-specific? — Image headers, flash layout, IDs, authentication and transport differ; the kernel uses vendor operation tables and can disable updates when no supported format is known. [§5]
1180. **[Hard]** What is the difference between an inactive bank and a guaranteed rollback mechanism? — An inactive bank is storage; rollback requires boot-ROM selection policy, validity metadata and power-failure semantics that must be documented and tested. [§7–8]

### Source/API and implementation
1181. **[Medium]** What does `tb_nvm_vendor_ops.validate` contribute? — It lets a supported vendor validate format-specific offsets, section bounds/alignment and device identity before bytes are written. [§5]
1182. **[Hard]** Why are NVM write and authentication separate operations? — Writing stages bytes; authentication asks hardware to verify/accept them and may trigger reset or power-cycle. The distinction supports error reporting and activation sequencing. [§5.2]
1183. **[Hard]** Why does the Thunderbolt NVM read path hold runtime PM and serialize with the domain lock? — The switch must be powered and topology operations must not race with NVM access; balanced PM/error unwinding is part of correctness. [§5.3]

### Debugging scenarios
1184. **[Staff]** Host NVM authentication times out and the NHI disappears. How do you determine expected reset versus failed update? — Correlate operation type, route/generation, return code, cached/auth status, expected device disappearance, re-enumeration and active version; do not normalize all timeouts. [§8]
1185. **[Staff]** A retimer update succeeds but a stale device pointer is used after offline/rescan. What design changes are needed? — Hold correct device references, serialize update/rescan, cancel/flush asynchronous work before removal, re-discover by stable identity and reject completions from an old generation. [§9]

### Architecture / trade-off
1186. **[Staff]** Design a power-fail-safe NVM update for hardware with uncertain A/B semantics. — Do not promise rollback. Establish vendor boot guarantees, stage only through supported inactive-bank paths, verify image and device identity, record phase durably, preserve recovery entry, test interruption points on approved fixtures and define service recovery if the controller enters safe mode. [§7–8, §11]

## Lesson 107 — remoteproc, RPMsg, mailbox and SCMI (Questions 1187–1196)

**Cross-link:** [Lesson 107](lessons/00-foundations/lesson-107-remoteproc-rpmsg-mailbox-scmi-firmware-ipc-lifecycle.md)

### Fundamentals

**1187. [Beginner] What problem does remoteproc solve?**  
Answer checkpoint: It standardizes remote-processor lifecycle management—firmware loading, start/stop, resource handling and crash reporting—while platform drivers implement hardware-specific operations.

**1188. [Beginner] Is a mailbox the same as RPMsg?**  
Answer checkpoint: No. A mailbox is a signaling/payload controller abstraction; RPMsg is a message bus commonly carried over virtio shared-memory queues. A mailbox often rings a doorbell to prompt queue processing.

**1189. [Intermediate] How does an RPMsg channel appear dynamically?**  
Answer checkpoint: With the negotiated name-service feature, remote firmware announces a service name/address; virtio-RPMsg processes the announcement and registers an RPMsg device for driver matching.

**1190. [Intermediate] What is SCMI used for, and why not use it for arbitrary DSP application messages?**  
Answer checkpoint: SCMI standardizes platform management services such as clocks, resets and performance; RPMsg is suitable for application/service IPC. Keep management and application protocol responsibilities separate.

### Source/API and implementation

**1191. [Intermediate] When should a client use rpmsg_send() versus rpmsg_trysend()?**  
Answer checkpoint: send may wait for a TX buffer and is process-context work; trysend returns promptly on exhaustion. IRQ/atomic paths should not call a blocking send; deferred work or bounded retry is needed.

**1192. [Advanced] Why must remoteproc firmware resource-table addresses not be assumed to be CPU physical addresses?**  
Answer checkpoint: Device addresses may be translated through platform DA-to-VA mappings, carveouts or IOMMU mappings. The platform's address-space contract controls translation and access.

**1193. [Advanced] What is a firmware-instance epoch, and how does it prevent stale completion?**  
Answer checkpoint: Increment a generation on restart and tag each transaction. Reject responses from an older generation even if a transaction ID has been reused.

### Debugging scenarios

**1194. [Advanced] RPMsg send starts timing out after a DSP crash. What evidence separates queue starvation from a dead remote?**  
Answer checkpoint: Correlate remoteproc state/crash logs, virtqueue free/used progress, mailbox IRQs, remote service heartbeat and timeout traces. Do not assume the mailbox interrupt alone proves consumption.

**1195. [Staff] ALSA periods stop after DSP recovery, although RPMsg control requests succeed. What do you inspect?**  
Answer checkpoint: Validate DMA descriptor ownership/quiescence, cyclic residue, IRQ/period path, DAI/firmware stream state, clocks/interconnect votes and stale stream IDs/epochs. Control-plane health does not prove data-plane health.

### Architecture and trade-off

**1196. [Staff] Choose between RPMsg payload copies and RPMsg control plus a separate DMA shared-memory data plane for multi-channel audio.**  
Answer checkpoint: Compare throughput, p99 latency, copy cost, queue pressure, cache coherency, IOMMU isolation, buffer lifetime and ABI complexity. A separate DMA plane often scales better for PCM, but only with explicit ownership, quiescence and mapping rules.



## Lesson 108 — DSP firmware crash recovery and DMA ownership (Questions 1197–1206)

**Cross-link:** [Lesson 108](lessons/00-foundations/lesson-108-dsp-firmware-crash-recovery-dma-ownership-audio-restoration.md)

### Fundamentals
1197. **[Beginner]** Why does a DSP crash not prove that DMA has stopped? — DMA may be an independent bus master; the platform must provide an idle/reset/bus-isolation guarantee before memory is reclaimed.
1198. **[Beginner]** What is a DMA ownership transition? — The driver/device contract describing who may access a mapped buffer and when cache synchronization/order requirements apply.
1199. **[Intermediate]** Why is a firmware generation useful? — It distinguishes replies from a previous firmware instance from requests issued after restart; it does not stop hardware DMA.
1200. **[Intermediate]** What does ALSA XRUN represent in recovery? — The stream can no longer maintain its timing/data contract; do not fabricate period notifications to hide lost hardware progress.

### Source/API and implementation
1201. **[Intermediate]** Why are synchronize_irq() and cancel_work_sync() not interchangeable? — One waits for IRQ handlers; the other drains work. Both may be needed, in a safe order and without holding locks required by callbacks.
1202. **[Advanced]** When are dma_sync_*_for_cpu/device() operations needed? — For streaming mappings when ownership changes and the architecture/device requires cache maintenance; coherent allocations still need ordering and lifetime discipline.
1203. **[Staff]** What proof is required before unmapping a DSP-visible ring? — Stop publication, synchronize completions/callbacks, establish hardware DMA quiescence or isolation, invalidate stale requests and only then unmap/free; timeout alone is not proof.

### Debugging scenarios
1204. **[Staff]** IOMMU faults appear after DSP restart. What do you correlate? — Requester ID, IOVA, access type, old descriptor addresses, generation, mapping/unmapping sequence, IOTLB completion, cache state and reset-domain evidence.
1205. **[Staff]** RPMsg control works after reboot but ALSA periods never arrive. What is your debug plan? — Verify firmware stream negotiation, DAI state, DMA ring ownership/base, cyclic residue, IRQ enable/status, clock/interconnect votes and stale stream IDs; control-plane health is not data-plane health.

### Architecture / trade-off
1206. **[Staff]** Compare full stream teardown with transparent audio reconstruction after DSP crash. — Teardown has a simpler and safer ownership boundary but greater outage/user involvement; reconstruction improves UX but requires a complete state snapshot, strict DMA quiescence, generation-aware callbacks and exact period/XRUN semantics.



## Lesson 109 — Linux DMA API, DMAengine, descriptor ownership and IOMMU (Questions 1207–1216)

**Cross-link:** [Lesson 109](lessons/00-foundations/lesson-109-linux-dma-api-dmaengine-descriptor-rings-coherency-iommu.md)

### Fundamentals
1207. **[Beginner]** Why is a CPU virtual pointer not a DMA address? — Device-visible addresses may be IOVAs, bounce-buffer addresses or bus-translated addresses; use the DMA API.
1208. **[Beginner]** Distinguish coherent and streaming DMA mappings. — Coherent allocations support concurrent visibility under the DMA API contract; streaming mappings have explicit ownership/sync phases.
1209. **[Intermediate]** Does coherent DMA memory remove the need for barriers? — No. Cache coherency/visibility and descriptor publication ordering are distinct.
1210. **[Intermediate]** What is DMAengine? — A provider/client framework for controller DMA; clients still manage payload mapping and lifetime.

### Source/API and implementation
1211. **[Intermediate]** What is the purpose of dma_mapping_error()? — Detect mapping failure before programming the returned DMA address; never assume map success.
1212. **[Advanced]** Why must dma_map_sg() callers use the returned mapped segment count for programming hardware? — IOMMU/bounce/coalescing can change the DMA segment representation; original SG entries and mapped DMA segments are not interchangeable.
1213. **[Staff]** Why is dmaengine_terminate_sync() context-sensitive? — It may wait for provider/callback activity; calling from a callback or holding a lock needed by that path can deadlock. Inspect API/provider guarantees.

### Debugging scenarios
1214. **[Staff]** An IOMMU fault follows PCIe reset. What evidence separates stale descriptor fetch from wrong mapping? — Capture requester ID, IOVA, access type, descriptor generation/index, mapping length/direction, reset/idle evidence and map/unmap timeline.
1215. **[Staff]** ARM64 audio corruption occurs only under load. What do you inspect? — Streaming sync direction, cache-line sharing, descriptor barriers, cyclic residue, IRQ latency, interconnect bandwidth and buffer ownership.

### Architecture / trade-off
1216. **[Staff]** Choose coherent descriptors plus streaming payload versus all-coherent memory for a multichannel audio engine. — Compare coherent-memory pressure, cache maintenance, latency, bandwidth, ordering, IOMMU isolation and portability; neither choice removes lifetime or quiescence requirements.


## Lesson 110 — DMAengine provider internals and termination (Questions 1217–1226)

**Cross-link:** [Lesson 110](lessons/00-foundations/lesson-110-dmaengine-provider-internals-virtual-channels-irq-completion-termination.md)

### Fundamentals
1217. **[Beginner]** What is the provider/client split in DMAengine? — Provider owns controller-specific channels, descriptors, IRQ and hardware operations; client owns peripheral protocol, submission intent and payload lifetime according to the provider contract.
1218. **[Beginner]** What does dmaengine_submit() return? — A channel-scoped cookie used for software completion accounting, not a hardware descriptor address or proof of completion.
1219. **[Intermediate]** Why is dma_async_issue_pending() not a completion wait? — It asks the provider to start queued work; completion is asynchronous and observed through callback/status mechanisms.
1220. **[Intermediate]** Why can a DMAengine callback not be assumed to run in process context? — Callback dispatch depends on provider/core implementation; clients must obey the documented execution context and defer sleepable work.

### Source/API and implementation
1221. **[Intermediate]** What is the role of device_prep_dma_cyclic()? — Provider prepares a cyclic transfer descriptor for a buffer/period geometry; validate period/buffer constraints and callback lifetime.
1222. **[Advanced]** Distinguish device_terminate_all() from device_synchronize(). — Termination aborts pending/active work and may be asynchronous; synchronize establishes that hardware no longer accesses descriptors and callbacks are drained.
1223. **[Staff]** Why must provider cookie state be updated before invoking a completion callback? — Callback/client status queries must observe a consistent completion state; callback re-entry must not see a descriptor half-transitioned or allow duplicate completion.

### Debugging scenarios
1224. **[Staff]** Audio callbacks stop after a virtual-channel scheduler change, but the DMA IRQ counter continues increasing. — Correlate hardware descriptor completion, channel-to-engine ownership, cookie completion, IRQ acknowledgement, callback queueing and client callback lifetime; inspect lock ordering and queue transition races.
1225. **[Staff]** remove() hangs inside dmaengine_terminate_sync() while holding the client mutex. — Determine whether provider callback/work needs that mutex; block new submissions, release the lock before synchronous drain, avoid calling from a callback being drained and use terminate-then-synchronize in the correct sleepable context.

### Architecture / trade-off
1226. **[Staff]** Design eight virtual channels over two physical engines for PCM, SPI and bulk memcpy. — Compare static partitioning, work-conserving scheduling and priority/weighted fairness; quantify worst-case service latency, non-preemptible transfer blocking, throughput, power, state complexity and starvation. Do not promise hardware preemption unless supported.


## Lesson 111 — DMAengine virt-dma provider implementation (Questions 1227–1236)

**Cross-link:** [Lesson 111](lessons/00-foundations/lesson-111-dmaengine-virt-dma-provider-implementation.md)

### Fundamentals
1227. **[Beginner]** What does virt-dma abstract? — Common virtual-channel descriptor queue, cookie and callback bookkeeping; not controller register programming, DMA visibility, reset or hardware stop semantics.
1228. **[Beginner]** Why are cookie, provider descriptor and hardware descriptor ID distinct? — Cookie is software completion sequence, provider descriptor is a kernel object, hardware ID is the controller's completion identity; explicit mapping is required.
1229. **[Intermediate]** Why does submit not necessarily start hardware? — Clients may queue multiple descriptors before issue_pending; provider separates acceptance/cookie assignment from hardware dispatch.
1230. **[Intermediate]** Why is a cyclic period callback not descriptor completion? — A cyclic engine repeatedly traverses the same buffer; period boundaries are progress notifications while the cyclic descriptor remains active.

### Source/API and implementation
1231. **[Intermediate]** What must be checked before using vchan_tx_submit() or vchan_cookie_complete()? — Exact target-tree helper contract, lock/context requirements, descriptor list ownership and callback/reclamation semantics in virt-dma.h/.c.
1232. **[Advanced]** How should a provider report residue if hardware exposes only current descriptor and in-descriptor byte count? — Combine only information the hardware contract makes reliable; document granularity and do not fabricate exact total residue.
1233. **[Staff]** Why is a DMA write barrier not replaced by the vchan lock? — The lock serializes CPUs; DMA visibility/order to the device and MMIO doorbell ordering require the DMA API and architecture/device-defined ordering.

### Debugging scenarios
1234. **[Staff]** A stale completion arrives after reset and the ring slot has been reused. — Quiesce IRQ/work, drain stale status, associate completion with a safe generation/identity, and do not rely on a software epoch unless the event can be unambiguously associated with it.
1235. **[Staff]** KASAN reports descriptor UAF when terminate races the threaded completion path. — Draw ownership transitions, serialize active/completion state, stop hardware, synchronize IRQ/work/callbacks and only then reclaim; test every interleaving.

### Architecture / trade-off
1236. **[Staff]** When choose virt-dma versus private provider queues? — Prefer shared helpers for conventional channel/cookie/callback bookkeeping; custom queues can fit unusual firmware/ring/preemption semantics but increase review and lifetime complexity. Justify with measurable constraints.

### Senior extension
- **[Staff]** One physical engine serves cyclic PCM and bulk memcpy. Compare strict priority, weighted round-robin and bounded service quanta; account for non-preemptible transfer blocking, deadline slack, starvation and power transitions.
- **[Staff]** A PM resume fails after descriptor allocation. Define the unwind ledger for descriptor, DMA mapping, PM reference, engine reservation and published callback state; each acquired resource is released exactly once.



## Lesson 112 — DMAengine reliability and validation (Questions 1237–1246)

**Cross-link:** [Lesson 112](lessons/00-foundations/lesson-112-dmaengine-provider-reliability-testing-fault-injection-tracing.md)

### Fundamentals
1237. **[Beginner]** Why is a successful memcpy test insufficient for a cyclic audio DMA provider? — It does not validate period deadlines, cyclic wrap, period callback cadence, XRUN behavior, reset or teardown.
1238. **[Intermediate]** What does KUnit test that DMATEST does not? — Deterministic internal state transitions, error unwind, cookie/tag bookkeeping and residue arithmetic without requiring real hardware.
1239. **[Intermediate]** What does DMATEST validate? — Supported DMAengine operations and payload integrity on an identified channel; not every peripheral protocol or reset race.
1240. **[Advanced]** Why are average throughput and successful transfer count insufficient reliability metrics? — Tail latency, fairness, missed deadlines, error recovery and resource lifetime can fail despite good averages.

### Source/API and implementation
1241. **[Intermediate]** Which states should a provider descriptor test model? — Allocated, prepared, submitted, issued, active, completed and reclaimed, with ownership transitions matching actual provider semantics.
1242. **[Advanced]** Why keep cookie identity separate from hardware descriptor tag? — Cookies are framework transaction tracking; hardware tags/slots are provider implementation details and can be reused or reordered.
1243. **[Staff]** What must be proven after terminate plus synchronize before freeing payload memory? — Provider contract satisfied, hardware cannot fetch/access payload, IRQ/work/callback paths drained, mapping lifetime ended; hardware-specific idle proof may require reset/isolation.

### Debugging scenarios
1244. **[Staff]** DMATEST passes, but audio drops periods under simultaneous storage traffic. What do you measure? — Per-period callback jitter, worst-case arbitration wait, queue depth, interconnect bandwidth, IRQ latency and PCM XRUN timeline; memcpy throughput alone is not representative.
1245. **[Staff]** A duplicate completion appears after reset. How do you localize it? — Correlate IRQ status, descriptor tag, cookie, reset generation, status-clear sequence and completion/reclaim counters; test stale generation and interrupt synchronization.

### Architecture / trade-off
1246. **[Staff]** Choose KUnit-only validation versus a layered KUnit/DMATEST/kselftest/HIL strategy. — KUnit is deterministic for logic, DMATEST validates supported real transfers, kselftest orchestrates system behavior, and HIL proves platform-specific IRQ/PM/IOMMU/quiescence. Layered tests cost more but cover distinct failure classes.


## Lesson 113 — DMA performance and multi-client arbitration (Questions 1247–1256)

**Cross-link:** [Lesson 113](lessons/00-foundations/lesson-113-dma-performance-characterization-multi-client-bandwidth-arbitration.md)

### Fundamentals
1247. **[Beginner]** Distinguish DMA payload throughput from end-to-end latency. — Throughput is bytes completed per wall interval; latency is elapsed time for one request across queueing, service and completion. High throughput does not imply bounded latency.
1248. **[Intermediate]** Why report p99/p99.9 and maximum as well as mean? — Tail stalls and deadline misses are hidden by averages; sample count and duration still limit any bound claim.
1249. **[Intermediate]** What are queue wait, hardware service time and IRQ-to-callback delay? — Submit-to-start, start-to-device-completion observation, and interrupt-observation-to-client-callback intervals; define timestamp boundaries and clock domain.
1250. **[Advanced]** Why does low average DMA bandwidth not disprove NoC/DRAM contention? — Bursty competing masters, refresh/turnaround, outstanding limits and head-of-line blocking can create high tail latency at modest average utilization.

### Source/API and measurement implementation
1251. **[Intermediate]** What does an interconnect bandwidth vote communicate? — Consumer intent (average/peak request) along a provider path; it is not a universal hardware deadline guarantee. Inspect provider semantics and error/PM behavior.
1252. **[Advanced]** Which timestamps are needed to separate client queueing, DMA service and callback scheduling? — submit, hardware start if observable, completion IRQ and callback; add device counters when IRQ time is not the final payload-beat time.
1253. **[Staff]** Why must benchmark traces carry cookie, hardware tag, channel and reset generation? — To correlate software transaction identity with reusable provider/hardware slots and reject stale/duplicate completions across reset.

### Debugging scenarios
1254. **[Staff]** Audio XRUNs only during NVMe writes although average bandwidth is below theoretical DRAM capacity. — Correlate period deadlines, non-preemptible descriptor quantum, NoC/DRAM counters, IRQ affinity/latency, PM transitions and per-client queue depth; change one variable per experiment.
1255. **[Staff]** Throughput collapses after runtime resume. — Check interconnect vote restoration, clock/parent state, PM reference balance, reset ordering and client restart sequence; compare trace timestamps before/after resume.

### Architecture / trade-off
1256. **[Staff]** Choose fixed priority, round-robin, weighted credits or deadline-aware admission for audio plus bulk DMA. — Compare deadline bounds, starvation, non-preemptible blocking, throughput, power and implementation complexity. Do not promise preemption unless hardware supports it; controller-local fairness cannot solve downstream fabric contention.


## Lesson 114 — Interconnect framework, QoS and bandwidth voting (Questions 1257–1266)

**Cross-link:** [Lesson 114](lessons/00-foundations/lesson-114-linux-interconnect-framework-qos-bandwidth-voting-runtime-pm.md)

### Fundamentals
1257. **[Beginner]** What problem does the Generic Interconnect Framework solve? — It gives consumers a topology/path-based bandwidth request interface and providers a place to aggregate shared-node demand and program platform-specific fabric policy.
1258. **[Intermediate]** What units do `icc_set_bw()` average and peak arguments use? — kB/s. Convert bytes/bits carefully and use checked arithmetic; do not assume MB/s or bit/s.
1259. **[Intermediate]** Does a successful bandwidth vote guarantee a maximum DMA latency? — No. It indicates the provider accepted/applied its request contract; actual service latency depends on provider policy, topology, arbitration, DRAM and hardware behavior.
1260. **[Advanced]** Distinguish average and peak bandwidth requests. — Average expresses sustained demand; peak communicates burst demand. Exact aggregation and hardware translation depend on core/provider implementation.

### Source/API and implementation
1261. **[Intermediate]** What is the purpose of `of_icc_get()` or `devm_of_icc_get()`? — Resolve a named DT consumer path to an `icc_path`; handle -EPROBE_DEFER and optional-path semantics distinctly, and ensure correct lifetime.
1262. **[Advanced]** What does the core do around `icc_set_bw()`? — Updates request values along path nodes, aggregates node demand, applies provider constraints under framework serialization and restores old request values if applying fails; provider side effects may need provider-specific rollback.
1263. **[Staff]** Why is `icc_disable()` not equivalent to stopping DMA or runtime-suspending a device? — It removes the retained request from aggregation; it does not quiesce the bus master, release PM/clock resources or prove no outstanding transactions.

### Debugging scenarios
1264. **[Staff]** Audio XRUNs after camera starts although each client's average vote appears correct. — Trace both paths and shared nodes, provider aggregate/operating point, vote timing, NoC/DRAM counters, DMA queue latency and period jitter; a successful vote is not proof of deadline service.
1265. **[Staff]** Fabric stays at high performance after a stream stops. — Audit all consumers, retained path requests, failed zero-vote updates, unmatched enable/disable, runtime-PM paths and provider aggregation; do not lower a shared node below another client's demand.

### Architecture / trade-off
1266. **[Staff]** Why prefer provider-mediated aggregation over direct consumer register writes? — Shared aggregation prevents one client overwriting another's QoS needs and isolates topology; direct writes may be lower overhead but break multi-client correctness, portability and upstream layering. Provider policy still needs platform validation.


## Lesson 115 — CCF provider internals (Questions 1267–1276)

**Cross-link:** [Lesson 115](lessons/00-foundations/lesson-115-common-clock-framework-provider-rate-negotiation-genpd-integration.md)

### Fundamentals
1267. **[Beginner]** What is the difference between a clock consumer and provider? — Consumers request/use clocks through common APIs; providers describe topology and implement hardware operations.
1268. **[Intermediate]** Why distinguish requested, rounded, framework-reported and measured rates? — Constraints can round or select another parent; measured pin frequency can expose stale state or hardware error.
1269. **[Intermediate]** Why represent a shared PLL truthfully? — Retuning affects multiple outputs; hiding coupling permits incompatible simultaneous requests.
1270. **[Advanced]** Contrast CCF prepare and enable phases. — Prepare may sleep; enable/disable are atomic-context operations and must not sleep.

### Source/API and implementation
1271. **[Intermediate]** When is determine_rate more expressive than round_rate? — When parent selection and divider choice must be evaluated together through clk_rate_request.
1272. **[Advanced]** What constraints belong in PLL/divider rate calculation? — Encodable factors, VCO/output ranges, parent availability, fractional limits, shared consumers and documented jitter/tolerance.
1273. **[Staff]** A provider times out after partially programming a PLL. What must set_rate do? — Bound waits, determine whether the old source remains valid, rollback only if guaranteed, and report failure truthfully.

### Debugging scenarios
1274. **[Staff]** Audio glitches when a second peripheral calls clk_set_rate. — Inspect shared topology, rate propagation, mux glitch guarantees, pin measurement and correlate with XRUN/clock traces.
1275. **[Staff]** Provider unbind races consumer runtime-resume. — Inspect device links, provider/handle lifetime, callback serialization and consumer removal; devres alone does not prove callbacks drained.

### Architecture / trade-off
1276. **[Staff]** Model one shared PLL explicitly or expose independent fixed-rate outputs? — Explicit topology is truthful and coordinates propagation but needs complex constraints; independent outputs simplify consumers while potentially misrepresenting coupling. Cross-link Lessons 18 and 114.


## Lesson 116 — Reset-controller providers and genpd internals (Questions 1277–1286)

**Cross-link:** [Lesson 116](lessons/00-foundations/lesson-116-reset-controller-provider-genpd-internals-shared-domain-recovery.md)

### Fundamentals
1277. **[Beginner]** Why are reset and power-domain frameworks separate? — Reset controls internal device state; genpd controls power-island availability/context. Neither proves DMA has stopped.
1278. **[Intermediate]** What does reset_controller_dev describe? — Provider device, reset count, firmware translation/cell metadata, operation table ownership and controller registration state.
1279. **[Intermediate]** What is a genpd subdomain relationship? — A dependency between power domains so parent/child power transitions respect topology and usage.
1280. **[Advanced]** Why can a shared reset assertion leave hardware deasserted? — Another shared consumer may still hold a deassert reference; shared reset does not grant unilateral physical reset authority.

### Source/API and implementation
1281. **[Intermediate]** What is the role of reset_control_ops? — Provider callbacks implement assert, deassert, pulse/reset and optional status for translated reset IDs.
1282. **[Advanced]** Why does reset core protect the controller pointer with SRCU? — Consumers may hold handles while provider unregister occurs; SRCU lets operations safely observe detach without racing freed controller state.
1283. **[Staff]** What must a genpd provider guarantee before returning successful power-off? — All consumers/dependencies are idle, outstanding hardware accesses are impossible, isolation/power sequencing completed and status reflects the documented state.

### Debugging scenarios
1284. **[Staff]** DSP reset succeeds but DMA corrupts memory after recovery. — Prove bus-master quiescence, terminate/synchronize, drain IRQ/work, invalidate old firmware epoch, preserve mapping lifetime and only then reuse buffers; reset success alone is insufficient.
1285. **[Staff]** A shared reset request returns success but a peripheral retains stale state. — Check whether another shared user keeps the line deasserted and whether shared reset semantics guarantee a pulse; coordinate exclusive ownership or a domain-wide recovery protocol.

### Architecture / trade-off
1286. **[Staff]** Choose Linux-owned reset/power control or secure-firmware mediation for a DSP island. — Compare ownership authority, IPC failure/recovery, latency, security, cross-processor coordination, observability and upstream framework fit; never bypass firmware ownership with raw MMIO.



## Lesson 117 — Regulator provider internals (Questions 1287–1296)

**Cross-link:** [Lesson 117 — Regulator Provider Internals](lessons/00-foundations/lesson-117-regulator-provider-internals-voltage-current-coupling-fault-recovery.md)

### Fundamentals
1287. **[Beginner]** What is the difference between a regulator consumer and provider? — The consumer requests supply behavior through a regulator handle; the provider describes a physical rail and implements regulator_ops for hardware control.
1288. **[Intermediate]** Distinguish requested voltage, selected voltage and measured voltage. — Requested voltage is a consumer constraint; selected voltage is the legal core/provider operating point; measured voltage is physical feedback/readback. They can differ due to constraints, quantization, load, tolerance or fault.
1289. **[Intermediate]** Why must list_voltage() and map_voltage() be consistent? — The core must not select a selector whose reported voltage lies outside the requested/allowed interval; inconsistent mappings can program unsafe or incorrect rail levels.
1290. **[Advanced]** Why are coupled regulators not safely modeled as independent rails? — Their legal operating points depend on each other; sequencing one rail at a time can create transient voltage-delta violations. Coupling/constraints must be visible to shared core policy.

### Source/API and implementation
1291. **[Intermediate]** What information belongs in regulator_desc versus regulator_ops? — The descriptor advertises identity, type, selector/range metadata and operations; ops implement hardware-specific read/write/enable/voltage behavior. Capabilities must match actual hardware.
1292. **[Advanced]** Trace regulator_set_voltage() to a provider callback. — Consumer request updates core bookkeeping/constraints; the core resolves the aggregate legal target and invokes an appropriate provider operation such as set_voltage or set_voltage_sel. Exact helper path depends on descriptor capabilities; inspect v7.4-rc6 core call sites.
1293. **[Staff]** A PMIC register write succeeds but readback/power-good does not confirm the target. What should the provider report? — Do not report a cached request as measured truth. Follow documented PMIC timing/status semantics, bound polling, preserve uncertainty/fault state and return an error if the contract cannot be confirmed.

### Debugging scenarios
1294. **[Staff]** DSP audio fails only when another consumer raises a coupled rail. — Capture both consumers' min/max requests, selected selectors, core coupling/balancing, PMIC register transactions, power-good and physical rail waveform under controlled load; correlate clock/reset/DMA and XRUN timestamps.
1295. **[Staff]** Provider unbind races a notifier and delayed fault-recovery work. — Stop new event sources, unregister notifier with documented synchronization, cancel/flush work, detach consumers/unregister provider in correct order, then free private state; devres alone does not drain arbitrary asynchronous callbacks.

### Architecture / trade-off
1296. **[Staff]** Why prefer a regulator-core provider over direct PMIC register writes from each consumer? — Core aggregation and coupling preserve multi-client constraints, enable ownership, notifications and framework PM semantics. Direct writes may appear lower latency but create conflicting writers, bypass policy and harm portability/upstream acceptance. Cross-link Lessons 114–116.


## Lesson 118 — SCMI Performance protocol, OPP mapping and fast-channel DVFS

Cross-link: [Lesson 118](lessons/00-foundations/lesson-118-scmi-performance-protocol-internals-opps-fastchannels-dvfs.md).

### Fundamentals

1297. **[Intermediate] Why is an SCMI performance level not necessarily a frequency?**  
   **Answer checkpoint:** It is a protocol-defined domain value. It may map to an indicative frequency/OPP, but consumers must use the discovered mapping rather than reinterpret the numeric level as Hz.

1298. **[Intermediate] What is the difference between a performance domain and a CPUFreq policy?**  
   **Answer checkpoint:** A firmware performance domain is the resource-sharing unit advertised by platform firmware; a CPUFreq policy is Linux's control/coordination unit. Their sharing topology must agree, but they are different abstractions.

1299. **[Advanced] Why can freq_set() return before the requested operating point is physically active?**  
   **Answer checkpoint:** The SCMI operation can be asynchronous; transport/protocol completion and physical transition/readback/notification are distinct events.

1300. **[Advanced] What does an SCMI fast-channel rate limit represent?**  
   **Answer checkpoint:** The minimum supported interval between successive fast-channel requests for that domain/operation. It is a platform contract, not a Linux governor preference.

### Source/API and implementation

1301. **[Advanced] Trace scmi_cpufreq_set_target() to the Performance protocol.**  
   **Answer checkpoint:** CPUFreq table index → kHz frequency → Hz conversion → perf_ops->freq_set() → OPP/domain mapping → protocol level request → SCMI transfer/transport completion.

1302. **[Advanced] Why does device_opps_add() matter when firmware reports level identifiers?**  
   **Answer checkpoint:** It builds the Linux device's OPP view from firmware domain data so frequency consumers use a consistent mapping; opaque level IDs must not be treated as frequency values.

1303. **[Staff] What must a fast-channel implementation validate before using a shared-memory address?**  
   **Answer checkpoint:** Protocol-advertised capability, address/width/alignment, accessors and ordering, optional doorbell, lifetime, rate limit and transport/platform contract. Never guess an address or use ordinary pointer access for I/O memory.

### Real-world debugging

1304. **[Staff] Audio XRUNs begin after thermal throttling although freq_set() returned zero. How do you investigate?**  
   **Answer checkpoint:** Correlate request/response, level readback/notification, effective limits, transition latency, DSP execution-time distribution, interconnect bandwidth and DMA completion. Success of the request is not proof of deadline compliance.

1305. **[Staff] Two CPUs issue DVFS requests but firmware exposes one shared domain. Linux shows two policies. What is the likely design defect?**  
   **Answer checkpoint:** Domain-sharing metadata/policy masks are inconsistent. Verify firmware domain IDs, DT/ACPI mapping, OPP sharing and CPUFreq policy construction; avoid duplicate independent control of one shared resource.

### Architecture and trade-off

1306. **[Staff] Compare ordinary SCMI message transfers, fast channels and firmware-autonomous DVFS for a real-time DSP.**  
   **Answer checkpoint:** Messages provide structured request/response and observability but higher overhead; fast channels reduce request overhead but impose strict shared-memory/rate/ordering contracts; firmware-autonomous DVFS coordinates hidden resources but can reduce Linux deadline visibility. Select using measured transition latency, protocol guarantees, thermal behavior and workload deadlines.


## Lesson 119 — SCMI transport internals, shared memory and recovery

Cross-link: [Lesson 119](lessons/00-foundations/lesson-119-scmi-transport-internals-shmem-mailbox-timeouts-recovery.md).

### Fundamentals

1307. **[Intermediate] What is the difference between an SCMI message ID, transfer token and channel?**  
   **Answer checkpoint:** Message ID selects the protocol operation; token identifies an outstanding transaction within protocol rules; channel selects the transport path/resource. They are distinct namespaces and must not be conflated.

1308. **[Advanced] Why is a mailbox interrupt not proof that an SCMI operation succeeded?**  
   **Answer checkpoint:** Mailbox signaling indicates transport activity. The response header/status and transaction identity must still be validated by SCMI core before the matching waiter is completed.

1309. **[Advanced] What does an SCMI timeout actually establish?**  
   **Answer checkpoint:** Linux did not observe completion within its deadline. It does not prove firmware cancelled or stopped processing the request, nor that physical hardware state remained unchanged.

1310. **[Advanced] Why do shared-memory SCMI channels require explicit ordering and coherency rules?**  
   **Answer checkpoint:** Request payload/header must be visible before doorbell; response status/payload must be visible before Linux consumes it. CPU barriers, I/O accessors and cache maintenance solve different problems depending on mapping/coherency.

### Source/API and implementation

1311. **[Advanced] Trace a synchronous SCMI operation from protocol client to response completion.**  
   **Answer checkpoint:** Protocol operation → core transfer allocation/token → channel selection → transport send → shared-memory publication → mailbox/doorbell → firmware response → IRQ/poll path → response validation/token match → completion and transfer release.

1312. **[Staff] How do you prevent timeout and IRQ completion from freeing one transfer twice?**  
   **Answer checkpoint:** Serialize a single terminal-state transition and ensure only the winner owns cleanup/token release. Test timeout-versus-response interleavings; KCSAN/lockdep can expose races but do not replace state-machine reasoning.

1313. **[Staff] What must happen before a transport channel is freed during remove?**  
   **Answer checkpoint:** Reject new submissions, stop transport sends, synchronize mailbox/IRQ callbacks, resolve or invalidate outstanding transfers and waiters, release mailbox resources, then unmap/free channel state. Devm alone does not synchronize asynchronous callbacks.

### Real-world debugging

1314. **[Staff] A request times out, then a late response arrives after its token has been reused. How do you diagnose and prevent response confusion?**  
   **Answer checkpoint:** Capture token/channel/request/response timeline. Follow protocol matching rules; quarantine/drain/reset channel under a proven contract before reuse if ambiguity exists. A Linux-only generation counter cannot change the wire protocol.

1315. **[Staff] SCMI works on a coherent SoC but intermittently returns stale data on a non-coherent platform. What do you inspect?**  
   **Answer checkpoint:** Shared-memory mapping attributes, cache-line ownership and maintenance, required accessors/barriers, payload/status publication ordering, firmware-side coherency contract and interconnect behavior.

### Architecture and trade-off

1316. **[Staff] Compare mailbox IRQ, polling and SCMI fast-channel completion for a real-time DSP.**  
   **Answer checkpoint:** IRQ is event-driven and power efficient but needs robust callback/IRQ lifetime; polling may bound short completion but burns CPU and power; fast channels reduce message overhead but impose strict mapping, ordering and rate constraints. Choose from measured tail latency, firmware guarantees, power and observability needs—not assumed speed.


## Lesson 120 — SCMI discovery, notifications and multi-agent events

Cross-link: [Lesson 120](lessons/00-foundations/lesson-120-scmi-protocol-discovery-notifications-multi-agent-events.md).

### Fundamentals

1317. **[Intermediate] What is the difference between a protocol being discovered and a command being supported?**  
   **Answer checkpoint:** Protocol discovery says firmware advertises a protocol. Command support is a separate capability/status question; do not infer every command exists from protocol presence.

1318. **[Advanced] Why must a client inspect protocol version and attributes before consuming optional fields?**  
   **Answer checkpoint:** Payload layout and optional capabilities are version/attribute dependent. Validate version, bounds and advertised features before accessing optional data.

1319. **[Advanced] How does an SCMI notification differ from a response to a Linux request?**  
   **Answer checkpoint:** A response completes a specific initiated transaction; a notification reports an asynchronous event that may be initiated by firmware, another agent or autonomous policy.

1320. **[Staff] Why is a notification often best treated as an invalidation hint rather than a complete state record?**  
   **Answer checkpoint:** Ordering, replay and loss guarantees are protocol-specific. Reconcile against authoritative state when required instead of assuming callback order is total order.

### Source/API and implementation

1321. **[Advanced] Trace the SCMI Base protocol discovery path from client handle acquisition to protocol attributes.**  
   **Answer checkpoint:** Follow core protocol registration/handle lookup, Base protocol operations, version/list/attribute commands and error propagation in the pinned tree.

1322. **[Staff] What states should a notification subscription track when local registration succeeds but remote enablement fails?**  
   **Answer checkpoint:** Distinguish unregistered, locally registered, remotely enabled and stopping; unwind completed steps and expose degraded monitoring.

1323. **[Staff] How do you prove a notifier callback cannot access client memory after remove?**  
   **Answer checkpoint:** Stop new delivery, unregister/disable in documented order, synchronize callbacks, cancel/flush queued work and only then free state. Devm alone is not callback synchronization.

### Real-world debugging

1324. **[Staff] A thermal notification lowers a DSP limit, but a late completion restores the old requested level. How do you prevent stale state from winning?**  
   **Answer checkpoint:** Separate request identity from effective domain state, serialize reconciliation, re-read authoritative limits as specified and never let a stale completion clear a newer constraint.

1325. **[Staff] SCMI events arrive in bursts and audio policy work falls behind. Compare queue-every-event and coalesced reconciliation.**  
   **Answer checkpoint:** Queueing preserves history but needs bounded backpressure; coalescing saves memory/latency for state hints but loses intermediate edges. Choose from protocol semantics and expose overflow/coalescing counters.

### Architecture and trade-off

1326. **[Staff] Compare polling, notifications and notification-plus-reconciliation for a shared DSP performance domain.**  
   **Answer checkpoint:** Compare detection latency, wakeups/power, firmware traffic, callback lifetime, event-loss semantics and observability. Use measured event rate and protocol guarantees; no design is universally best.



## Lesson 121 — SCMI sensor telemetry, timestamping and event-driven monitoring

Cross-link: [Lesson 121](lessons/00-foundations/lesson-121-scmi-sensor-protocol-telemetry-timestamping-event-driven-monitoring.md).

### Fundamentals

1327. **[Intermediate] What is the difference between an SCMI sensor descriptor and a sensor reading?**  
   **Answer checkpoint:** A descriptor describes identity/capabilities/units/range and supported modes; a reading is a time-specific value/status. Never infer units or optional fields without descriptor/version validation.

1328. **[Advanced] Why is a numerically valid sensor sample not necessarily safe for thermal policy?**  
   **Answer checkpoint:** It may be stale, from a prior firmware session, invalid by protocol status, outside descriptor range or timestamped in an unrelated clock domain. Validate provenance and age.

1329. **[Advanced] Why must firmware and Linux timestamps be treated as separate clock domains unless specified otherwise?**  
   **Answer checkpoint:** Epoch, rate, wrap and reset semantics may differ. Use firmware time only under its contract; Linux receive time measures delivery/scheduling latency, not necessarily acquisition time.

1330. **[Staff] Compare synchronous sensor reads, notifications and buffered telemetry.**  
   **Answer checkpoint:** Compare detection latency, transport/wakeup cost, event-loss guarantees, history preservation, queue memory and callback lifetime. Choose from documented firmware semantics and measured workload.

### Source/API and implementation

1331. **[Advanced] Trace sensor discovery from SCMI protocol initialization to descriptor availability.**  
   **Answer checkpoint:** Follow protocol registration/handle lookup, sensor count/attributes, descriptor commands, bounds validation and error propagation in the pinned v7.4-rc6 tree.

1332. **[Staff] How should a sensor client distinguish unsupported notification capability from a transient subscription failure?**  
   **Answer checkpoint:** Preserve protocol capability/status distinctions; do not silently downgrade a required safety path. Roll back local registration and expose degraded monitoring if remote enable fails.

1333. **[Staff] What ordering is required when removing a client with sensor notifications and queued policy work?**  
   **Answer checkpoint:** Stop new remote delivery per protocol contract, unregister local callbacks, synchronize in-flight callbacks, cancel/flush work, then free state. Account for transport teardown and firmware restart.

### Real-world debugging

1334. **[Staff] Temperature telemetry freezes after suspend/resume although SCMI requests succeed. What evidence do you collect?**  
   **Answer checkpoint:** Compare descriptor/session generation, firmware sample timestamp, Linux receive time, subscription re-enable result, event counters, transport status and cached-reading age. Do not treat an old cached value as fresh.

1335. **[Staff] A DSP throttles and unthrottles repeatedly while audio XRUNs increase. How do you isolate the cause?**  
   **Answer checkpoint:** Correlate raw sample age/value, thermal hysteresis, event coalescing, policy work latency, firmware limits, effective clock/ICC state, DMA behavior and ALSA XRUN timestamps. Separate sensor noise from policy oscillation and fabric starvation.

### Architecture and trade-off

1336. **[Staff] Design telemetry for a battery-powered audio SoC: periodic polling, event notifications or a hybrid.**  
   **Answer checkpoint:** Quantify wakeups, transport bandwidth, worst-case detection delay, queue memory, event reliability, timestamp semantics and teardown complexity. A hybrid may trigger quickly then reconcile authoritative state, but adds traffic and state; no choice is universal.


## Lesson 122 — Linux thermal framework internals

Cross-link: [Lesson 122](lessons/00-foundations/lesson-122-linux-thermal-framework-zones-trips-governors-cooling-devices.md).

### Fundamentals

1337. **[Intermediate] Distinguish a thermal zone, thermal sensor, trip point and cooling device.**  
   **Answer checkpoint:** Zone aggregates temperature/trips; sensor supplies measurement; trip defines a threshold/type; cooling device exposes an actuator state space. They are separate objects and lifetimes.

1338. **[Advanced] Why are trip hysteresis and sensor filtering not interchangeable?**  
   **Answer checkpoint:** Hysteresis separates activation/deactivation thresholds to avoid chatter; filtering changes signal/noise/latency characteristics. Filtering can hide fast rises; hysteresis alone cannot reject arbitrary noise.

1339. **[Advanced] What does a cooling-device state represent?**  
   **Answer checkpoint:** A provider-defined bounded mitigation level. Meaning and polarity are device-specific; a state request is not proof of physical frequency, fan RPM or power.

1340. **[Staff] Why can a zone with no passive or active trips still be a valid configuration?**  
   **Answer checkpoint:** Platform topology may intentionally omit those trip classes or rely on other protection. Code must preserve optional-trip semantics and avoid deriving descriptors from NULL.

### Source/API and implementation

1341. **[Advanced] Trace a temperature update to a governor decision in the pinned v7.4-rc6 tree.**  
   **Answer checkpoint:** Follow sensor/zone update, trip evaluation, governor callback/update, thermal instances and cooling-device state operation. Identify workqueue and locking boundaries from source, not assumptions.

1342. **[Staff] How should a cooling provider map a requested state to CPUFreq or devfreq constraints?**  
   **Answer checkpoint:** Define monotonic bounded state mapping, handle shared policy/topology, propagate errors, distinguish requested from achieved state, and account for asynchronous hardware/firmware changes.

1343. **[Staff] What must be synchronized when unregistering a thermal zone with pending sensor callbacks and governor work?**  
   **Answer checkpoint:** Prevent new callbacks, detach relationships, synchronize in-flight callbacks and cancel/flush work before freeing state. Verify the core's exact unregister contract and lock ordering.

### Real-world debugging

1344. **[Staff] A platform oopses during thermal initialization only when a zone has no passive/active trips. What do you inspect?**  
   **Answer checkpoint:** Inspect trip discovery and optional pointers, especially NULL trip-to-descriptor conversion and instance-list traversal. Reproduce with the valid empty-trip topology; test all governors.

1345. **[Staff] CPU throttling is visible but DSP audio still XRUNs under thermal load. How do you isolate the bottleneck?**  
   **Answer checkpoint:** Correlate cooling target, CPUFreq/devfreq, DSP clock, ICC/NoC bandwidth, DMA completion latency, firmware arbitration, scheduler delay and ALSA period deadlines. Do not equate CPU cap with system-wide mitigation.

### Architecture and trade-off

1346. **[Staff] Compare step-wise governor, power allocator and firmware-owned thermal arbitration for a CPU/DSP/GPU/NoC SoC.**  
   **Answer checkpoint:** Compare model requirements, coordination/fairness, reaction latency, power accuracy, firmware coupling, failure containment, observability and upstream portability. Keep hardware emergency protection independent of best-effort software policy.


## Lesson 123 — CPUFreq cooling, thermal pressure and scheduler capacity

Cross-link: [Lesson 123](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md).

### Fundamentals

1347. **[Intermediate] Distinguish a CPUFreq policy maximum, requested frequency and observed frequency.**  
   **Answer checkpoint:** Policy max is an allowed bound; requested frequency is a target; observed frequency is hardware/driver-reported state and may lag or be approximate.

1348. **[Advanced] What does thermal pressure represent to the scheduler?**  
   **Answer checkpoint:** Capacity unavailable due to thermal throttling, expressed in scheduler capacity accounting. It is not a temperature, MHz reading or actuator command.

1349. **[Advanced] Why are frequency invariance and thermal pressure not interchangeable?**  
   **Answer checkpoint:** Invariance scales utilization interpretation across frequency changes; thermal pressure represents unavailable capacity. Their interaction is architecture-specific and double accounting must be avoided.

1350. **[Staff] Why does a shared CPUFreq policy complicate per-CPU thermal reasoning?**  
   **Answer checkpoint:** Multiple CPUs can share policy constraints and transitions. Cooling applies to policy topology; hotplug changes masks and representative CPUs. Respect CPUFreq lifetime and serialization.

### Source/API and implementation

1351. **[Advanced] Trace a thermal cooling state into a CPUFreq policy limit in v7.4-rc6.**  
   **Answer checkpoint:** Follow CPUFreq cooling state mapping, policy/QoS constraint application, driver target path and transition/readback. Verify exact code rather than assuming state-to-MHz arithmetic.

1352. **[Staff] How do you establish the source of scheduler thermal pressure on a target architecture?**  
   **Answer checkpoint:** Inspect scheduler capacity interfaces and architecture callbacks/updates, then trace the platform signal and update cadence. Do not generalize arm64 implementation to all architectures.

1353. **[Staff] What lifetime rules matter when CPU hotplug races a cooling update?**  
   **Answer checkpoint:** Use CPUFreq policy references and framework hotplug/locking contracts; avoid stale policy pointers or cached online representative CPUs; serialize teardown and pending work.

### Real-world debugging

1354. **[Staff] A cluster is capped but tasks remain packed on its CPUs. What do you inspect?**  
   **Answer checkpoint:** Verify policy max, actual transition, thermal-pressure update, scheduler capacity scale, topology and trace timing. Separate missing pressure from migration policy and workload affinity.

1355. **[Staff] CPU thermal throttling coincides with DSP audio XRUNs. How do you prove causality?**  
   **Answer checkpoint:** Correlate CPU task/runtime and placement, DSP clock/firmware limits, ICC/NoC votes, DMA completion latency, ALSA period deadlines and thermal timeline. CPU MHz alone is insufficient.

### Architecture and trade-off

1356. **[Staff] Compare CPUFreq caps alone, caps plus scheduler thermal pressure, and firmware-owned multi-rail arbitration.**  
   **Answer checkpoint:** Compare enforcement, placement awareness, coordination across CPU/DSP/GPU/NoC, observability, latency, power, failure containment and portability. Retain independent hardware safety limits.



## Lesson 124 — CPUFreq driver internals and transition mechanisms

### Fundamentals

1357. **[Beginner] What is the responsibility split between a CPUFreq governor, core and driver?**  
   **Answer checkpoint:** Governor estimates demand; core resolves policy constraints and coordinates lifecycle; driver translates the selected request into hardware/firmware operations. A request is not proof of actuation.

1358. **[Intermediate] Why is CPUFreq initialization primarily per-policy rather than per-CPU?**  
   **Answer checkpoint:** CPUs may share one performance-control domain. The policy owns shared limits, table, driver data and callbacks; per-CPU assumptions break on shared clusters and hotplug.

1359. **[Intermediate] Compare target_index(), fast_switch(), adjust_perf() and setpolicy().**  
   **Answer checkpoint:** Discrete sleepable indexed transition; bounded non-sleeping scheduler-sensitive transition; performance/capacity-level adjustment; autonomous hardware policy bounded by limits. Select by hardware contract and callback context.

1360. **[Advanced] Why can requested, cached and physically observed frequency differ?**  
   **Answer checkpoint:** Async firmware, thermal/power clamps, clock transition latency, stale cache, autonomous hardware and failed operations. Identify which signal is authoritative and its freshness.

### Source/API and implementation

1361. **[Advanced] What constraints must a .fast_switch() callback obey?**  
   **Answer checkpoint:** Must not sleep, be bounded and suitable for its documented RCU/scheduler-sensitive context; no parallel invocation for one policy or overlap with target paths unless core contract guarantees serialization; return 0 on failure without changing hardware.

1362. **[Advanced] Why does target_index() need robust recovery after an intermediate frequency succeeds but the final transition fails?**  
   **Answer checkpoint:** The hardware may be left at an intermediate state; driver must restore the documented prior/safe frequency or report a recoverable failure consistently with core notification semantics.

1363. **[Staff] Explain the resume stale-cache bug fixed by commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7.**  
   **Answer checkpoint:** policy->cur survived suspend but could be stale. Equality short-circuit skipped .target(); force_target causes the driver callback to run in the relevant no-.get() target-driver case. See Lesson 124 source archaeology.

### Real-world debugging

1364. **[Staff] After resume, sysfs shows the desired frequency but the hardware remains at its pre-suspend level. How do you debug?**  
   **Answer checkpoint:** Check governor restart order, policy->cur freshness, .get() support, target callback invocation, firmware reinitialization, clock readback and target commit. Correlate suspend/resume trace and driver logs.

1365. **[Staff] A fast-switch implementation occasionally stalls under load and audio XRUNs increase. What do you inspect?**  
   **Answer checkpoint:** Prove no sleeping IPC/regulator path, bounded MMIO/lock latency, serialization, cache/ordering requirements, actual frequency and transition trace; correlate DSP clock, NoC votes, DMA completion and ALSA deadlines.

### Architecture and trade-off

1366. **[Staff] Compare discrete OPP/clock/regulator sequencing with firmware-owned autonomous performance arbitration.**  
   **Answer checkpoint:** Compare latency, shared-rail safety, multi-agent coordination, observability, power, error recovery, portability and firmware dependency. Choose only after the hardware ownership and transition contract are documented.


## Lesson 125 — CPUFreq governors and scheduler-driven performance control

Cross-link: [Lesson 125](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md).

1367. **[Fundamental · Beginner]** What is PELT? — Per-Entity Load Tracking is a decaying utilization average used by scheduler accounting; it is not an instantaneous busy percentage.
1368. **[Fundamental · Intermediate]** Why does schedutil use scheduler utilization rather than periodic userspace sampling? — It reacts close to scheduler utilization updates and avoids a separate polling loop, at the cost of fast-path complexity and callback-context constraints.
1369. **[Fundamental · Intermediate]** Difference between CPUFreq policy frequency and actual hardware frequency? — Policy values are constraints/requests; hardware may be limited by thermal, firmware, voltage, transition failure or shared-domain arbitration.
1370. **[Fundamental · Intermediate]** What does frequency invariance attempt to achieve? — Comparable utilization/capacity accounting across CPUs/frequency levels; it does not directly measure IPC or application throughput.
1371. **[Source/API · Advanced]** Trace the schedutil update-util path. — Scheduler updates PELT/runqueue signals, invokes registered update-util callback, governor applies rate limits and policy constraints, then CPUFreq core/driver receives a request; exact path depends on event and pinned source.
1372. **[Source/API · Advanced]** Why must fast_switch not sleep? — It runs in a constrained scheduler-facing context; blocking firmware IPC, mutexes or sleepable regulator operations belong on a deferred/sleepable path.
1373. **[Source/API · Senior]** How should a driver distinguish commanded and measured frequency? — Define callback/readback semantics, use transition notifications and documented telemetry; do not report request acceptance as physical completion unless the contract says so.
1374. **[Debugging · Senior]** Audio underruns occur during short bursts despite low average CPU utilization. What do you measure? — PELT/update timing, governor rate limit, IRQ/wakeup scheduling delay, transition latency, DSP deadlines, DMA progress and NoC contention.
1375. **[Debugging · Senior]** CPUFreq crashes during CPU offline while governor is active. How do you investigate? — Callback registration/removal, policy membership, hotplug serialization, per-CPU state lifetime, lockdep/KCSAN and callback draining before free.
1376. **[Architecture trade-off · Staff]** Choose scheduler-integrated DVFS or periodic/external control for an SoC with shared CPU/DSP voltage rails. — Compare responsiveness, power, observability, cross-domain coordination, sleepable firmware operations, transition latency and maintainability; scheduler signals and system-level arbitration may need to cooperate.



## Lesson 126 — CPU scheduling internals: runqueues, wakeups, migration and load balancing

Cross-link: [Lesson 126](lessons/00-foundations/lesson-126-cpu-scheduling-runqueues-wakeups-migration-load-balancing.md).

### Fundamentals

1377. **[Beginner] What is the difference between a runnable task and a running task?**  
   **Answer checkpoint:** Runnable means eligible for CPU time and queued or otherwise ready; running means currently executing. Wakeup does not imply immediate execution.

1378. **[Intermediate] What is a per-CPU runqueue and why does it need synchronization?**  
   **Answer checkpoint:** It holds CPU-local scheduling state and runnable entities. Concurrent wakeups, enqueue/dequeue, migration and hotplug must preserve its invariants under scheduler locking.

1379. **[Intermediate] How does task affinity differ from CPU isolation?**  
   **Answer checkpoint:** Affinity constrains where a task may run; isolation changes scheduler/load-balancing and often IRQ/work placement for a CPU. Neither alone guarantees latency or reserves all resources.

1380. **[Advanced] What does EEVDF add beyond a simplistic shortest-job-first policy?**  
   **Answer checkpoint:** It combines eligibility based on lag/fairness with virtual deadlines; it is not a prediction of actual job runtime or a hard real-time guarantee.

### Source/API and implementation

1381. **[Advanced] Trace a task wakeup from try_to_wake_up() to execution.**  
   **Answer checkpoint:** State validation/serialization, CPU selection, enqueue/remote wakeup, preemption check, reschedule, class pick-next and context switch. Exact path depends on task and target CPU state.

1382. **[Staff] Why can a task's selected migration destination become invalid before migration completes?**  
   **Answer checkpoint:** CPU hotplug can change online/active topology between destination selection and stopper migration. Re-check constraints and use a valid fallback under scheduler contracts.

1383. **[Staff] What does scheduler-domain load balancing optimize besides equal runnable-task counts?**  
   **Answer checkpoint:** Utilization, capacity, affinity, topology, cache/NUMA locality and energy constraints; task count alone is insufficient.

### Real-world debugging

1384. **[Staff] An IRQ thread's affinity changes while its target CPU is offlined, followed by a scheduler warning. How do you investigate?**  
   **Answer checkpoint:** Reconstruct IRQ affinity update, set_cpus_allowed_ptr(), stopper migration, hotplug and migrate_disable/enable interleaving. Inspect the Dec 6 fix bb8d40b and validate fallback CPU/mask invariants under stress.

1385. **[Staff] ALSA XRUNs occur while average CPU utilization is low. How do you determine whether scheduling is responsible?**  
   **Answer checkpoint:** Correlate period deadlines, DMA completion, IRQ entry/thread wakeup, sched_wakeup-to-sched_switch latency, CPUFreq/thermal state, DSP firmware and ICC/NoC service. Average utilization cannot exclude tail latency.

### Architecture and trade-off

1386. **[Staff] Compare pinning a latency-sensitive worker, using a cpuset partition, and leaving placement to the scheduler.**  
   **Answer checkpoint:** Compare predictability, capacity fragmentation, cache/NUMA locality, balancing, hotplug resilience, IRQ placement, operational complexity and power. Measure deadline tails; none guarantees end-to-end latency by itself.


 
## Lesson 127 — Scheduler domains, NUMA and Energy-Aware Scheduling

Cross-link: [Lesson 127](lessons/00-foundations/lesson-127-scheduler-domains-numa-energy-aware-scheduling.md).

### Fundamentals
1387. **[Intermediate] Distinguish sched_domain, root_domain, NUMA node and EM performance domain.**  
**Answer checkpoint:** sched_domain is a balancing hierarchy; root_domain is a scheduling partition boundary; NUMA node describes memory locality; EM performance domain groups CPUs represented by a shared performance-state/power model. Masks may overlap without being identical.
1388. **[Advanced] What does EAS optimize and what does it not guarantee?**  
**Answer checkpoint:** It predicts relative CPU energy for eligible fair-task wakeup placement using utilization, capacity and EM data. It does not guarantee deadlines, whole-SoC minimum energy, DSP/NoC service or actual hardware frequency.
1389. **[Advanced] Why does EAS need scale-invariant utilization and CPU capacity?**  
**Answer checkpoint:** Demand must be comparable across CPUs with different maximum capacity and frequency states; otherwise candidate and energy estimates are biased.
1390. **[Staff] Why can one EM performance domain intersect multiple root domains?**  
**Answer checkpoint:** Exclusive cpuset partitions need not align with hardware performance domains. Root domains can hold separate associations to a shared EM domain; reference and RCU lifetime must be correct.

### Source/API and implementation
1391. **[Advanced] Trace v7.4-rc6 fair wakeup placement into EAS.**  
**Answer checkpoint:** Start at select_task_rq_fair(), inspect eligibility and find_energy_efficient_cpu(), then candidate/compute_energy logic in kernel/sched/energy.c and EM calculation. Follow fallback when no beneficial valid candidate exists.
1392. **[Staff] What platform data and kernel conditions are needed before EAS can run?**  
**Answer checkpoint:** Asymmetric capacity topology, architecture capacity/frequency invariance signals, EM registration and CPU masks/cost tables, schedutil-compatible assumptions, scheduler-domain rebuild and target-release eligibility checks.
1393. **[Staff] How should EM provider unregister be ordered against topology rebuild and concurrent readers?**  
**Answer checkpoint:** Follow the exact EM API ownership/reference contract, prevent new associations, detach/rebuild topology, synchronize readers and only then free provider data. Verify target source.

### Real-world debugging
1394. **[Staff] A task consistently wakes on a big CPU despite apparent little-CPU headroom. How do you distinguish a correct EAS decision from a bad model?**  
**Answer checkpoint:** Inspect allowed/active mask, previous CPU, spare capacity, PELT/util-clamp, EM costs, invariance, thermal/QoS caps and wakeup trace. Compare prediction with calibrated rail measurements and completion time.
1395. **[Staff] Audio XRUNs rise after NUMA-aware placement although average CPU energy falls. What do you investigate?**  
**Answer checkpoint:** Correlate wake-to-run tail latency, migrations, page locality, remote accesses, cache contention, DSP service, DMA completion, ICC/NoC bandwidth and ALSA deadlines.

### Architecture and trade-off
1396. **[Staff] Compare EAS, explicit cpuset pinning and firmware-owned placement for a heterogeneous CPU/DSP SoC with shared rails.**  
**Answer checkpoint:** EAS is generic/model-driven but CPU-only and model-dependent; cpusets offer isolation but risk imbalance and hotplug brittleness; firmware can see proprietary resources but is opaque and less portable. Define fallback, observability, energy and deadline acceptance criteria.


## Lesson 128 — NUMA balancing, memory locality and task/page migration

Cross-link: [Lesson 128](lessons/00-foundations/lesson-128-numa-balancing-memory-locality-task-page-migration.md).

### Fundamentals
1397. **[Intermediate] Distinguish task migration from page/folio migration.**  
   **Answer checkpoint:** Task migration changes the CPU on which a runnable task executes. Page migration changes the physical backing folio's NUMA node. Either may happen without the other.
1398. **[Advanced] How do automatic NUMA hinting faults provide locality feedback?**  
   **Answer checkpoint:** Eligible mappings are temporarily protected for NUMA sampling; a later access faults, the MM fault path restores access and NUMA accounting records the page's node for placement decisions.
1399. **[Advanced] Why are DMA-pinned folios excluded from ordinary NUMA page migration?**  
   **Answer checkpoint:** A device or subsystem relies on stable backing pages while DMA mappings/IOVAs or registrations remain active. Moving without coordinating the pin owner and translation caches can invalidate device access.
1400. **[Staff] Why are NUMA node, scheduler root domain, CPUFreq policy and EM performance domain not interchangeable?**  
   **Answer checkpoint:** They represent memory locality, scheduler partitioning, shared frequency control and energy-model grouping respectively. Their masks may overlap but need not match.

### Source/API and implementation
1401. **[Advanced] Trace task_numa_work() to task_numa_fault() and scheduler placement.**  
   **Answer checkpoint:** Follow scan eligibility and hinting protection in kernel/sched/fair.c, architecture fault entry and handle_mm_fault(), NUMA fault accounting, placement statistics and migration/CPU selection. Verify the exact target release.
1402. **[Staff] What must be coordinated during folio migration?**  
   **Answer checkpoint:** Isolation and eligibility, references/pins, reverse mappings, migration entries, destination allocation, copying, mapping replacement, TLB invalidation and secondary-MMU notifications; all failures must preserve a valid mapping.
1403. **[Staff] Why can a device DMA address not identify the NUMA node of its backing memory?**  
   **Answer checkpoint:** dma_addr_t may be an IOVA or bus address translated by an IOMMU. Determine backing-page placement through the owning subsystem and supported memory observability, not by interpreting the DMA address.

### Real-world debugging
1404. **[Staff] A VFIO/RDMA workload moves to another socket but its registered buffers remain on the original node. What do you measure?**  
   **Answer checkpoint:** Task CPU and affinity, folio node, pin lifetime, PCIe/root-port locality, IOMMU mapping, queue/IRQ affinity, remote traffic and completion tail latency. Do not force migration around the pin contract.
1405. **[Staff] Audio XRUNs rise after NUMA balancing although average CPU utilization falls. How do you isolate the cause?**  
   **Answer checkpoint:** Correlate period deadlines, wake-to-run tails, IRQ affinity, DMA completion, DSP firmware service, buffer locality, page migration and NoC contention. CPU utilization and local memory alone do not prove deadline compliance.

### Architecture and trade-off
1406. **[Staff] Compare hinting-fault balancing, explicit mempolicy/cpuset, first-touch placement and accessed-bit sampling for non-migratable memory.**  
   **Answer checkpoint:** Compare adaptability, fault/scan overhead, operator knowledge, shared-page ambiguity, pin safety, secondary-MMU coordination and portability. Accessed-bit sampling for pinned/hugetlb/DAX memory is a proposal in the cited series, not a released feature.


## Lesson 129 — Memory tiering, DAMON and proactive reclamation

Cross-link: [Lesson 129](lessons/00-foundations/lesson-129-memory-tiering-damon-proactive-reclaim.md).

### Fundamentals
1407. **[Intermediate] Distinguish DAMON monitoring from DAMOS policy execution.**  
   **Answer checkpoint:** DAMON samples/aggregates memory access behavior; DAMOS evaluates patterns, quotas, watermarks and filters, then asks an operation set to apply an action.
1408. **[Intermediate] Why is DAMON_RECLAIM not a replacement for normal LRU/MGLRU reclaim?**  
   **Answer checkpoint:** It is proactive and policy-selected; normal reclaim remains responsible for allocation pressure and VM correctness. Proactive reclaim shifts work earlier and may cause refault/I/O cost.
1409. **[Advanced] Distinguish demotion, promotion and reclaim.**  
   **Answer checkpoint:** Demotion moves contents to a slower tier; promotion moves them to a faster tier; reclaim frees/discards or writes contents to backing storage. They have different accounting and failure paths.
1410. **[Advanced] Why can DAMOS tried bytes differ from applied bytes?**  
   **Answer checkpoint:** Core eligibility is distinct from operation-set success; filters, quota, unsupported page types, pins, writeback and migration/reclaim failures can prevent full application.

### Source/API and implementation
1411. **[Advanced] Explain DAMOS access patterns, quotas, watermarks and filters.**  
   **Answer checkpoint:** Access-pattern bounds select regions by size/accesses/age; quotas bound action work and prioritize; watermarks conditionally enable/disable schemes; filters include/exclude memory types/targets. Verify target-version sysfs semantics.
1412. **[Staff] Trace a DAMON_RECLAIM action to the VM reclaim machinery. Which invariants remain owned by MM?**  
   **Answer checkpoint:** DAMON selects regions; operation-set/reclaim code must still respect folio references, isolation, dirty/writeback, swap, mapping and freeing rules. Inspect pinned v7.4-rc6 implementation rather than assuming every scheme action shares a path.
1413. **[Staff] What must a tier migration coordinate when memory hotplug/offline occurs?**  
   **Answer checkpoint:** Node online state, demotion targets, source/destination references, folio isolation, migration rollback, memory-tier topology lifetime, TLB and secondary-MMU invalidation. Revalidate destination and fail safely.

### Real-world debugging
1414. **[Staff] Proactive reclaim reduces direct-reclaim stalls but increases NVMe p99 and refaults. How do you determine whether the policy is a net regression?**  
   **Answer checkpoint:** Correlate DAMOS tried/applied/quota stats, refaults, writeback, PSI, NVMe queue latency, throughput and p99/max under repeated controlled runs; compare normal reclaim baseline and disable/rollback policy.
1415. **[Staff] A DSP audio pipeline underruns after cold-page demotion despite low CPU utilization. What do you inspect?**  
   **Answer checkpoint:** Determine buffer allocation/pin/reservation class, folio tier, DMA ownership, DSP shared-memory access, IOMMU mapping, NoC contention, period deadline and reclaim/writeback events. Do not assume DAMON may move a pinned buffer.

### Architecture and trade-off
1416. **[Staff] Compare MGLRU reclaim, DAMON proactive reclaim, NUMA balancing and application-directed memory policy for a mixed CXL/DRAM + PCIe/DSP system.**  
   **Answer checkpoint:** Compare feedback source, phase lag, overhead, migration/reclaim semantics, pin safety, refault cost, operator intent, tail latency and portability. Prefer layered policy with conservative quotas and measured rollback over one global heuristic.


## Lesson 130 — Memory cgroups, PSI, reclaim and OOM management

Cross-link: [Lesson 130](lessons/00-foundations/lesson-130-memory-cgroups-psi-reclaim-oom-management.md).

### Fundamentals
1417. **[Intermediate] Distinguish memory.high from memory.max.**  
   **Answer checkpoint:** high triggers reclaim/throttling pressure but is not itself an OOM boundary; max is a hard usage limit after reclaim attempts and can invoke cgroup OOM.
1418. **[Intermediate] What do memory.min and memory.low protect?**  
   **Answer checkpoint:** Hierarchical reclaim protection, hard/effective min versus best-effort low. Ancestor budgets and sibling pressure constrain effective protection.
1419. **[Advanced] Explain PSI some versus full for memory.**  
   **Answer checkpoint:** Some measures time at least some non-idle tasks are stalled; full measures simultaneous stall of all non-idle tasks in scope. It measures lost progress, not free bytes.
1420. **[Advanced] Why is memory.current not equivalent to process RSS?**  
   **Answer checkpoint:** Cgroup accounting includes multiple memory classes and shared/kernel allocations under controller rules; attribution differs from per-process resident mappings.

### Source/API and implementation
1421. **[Advanced] Trace a memory charge that exceeds memory.high.**  
   **Answer checkpoint:** Follow the target-version memcg charge path, threshold check, reclaim/throttle/retry and charge completion. Confirm exact helpers in v7.4-rc7 rather than assuming all allocations share one path.
1422. **[Staff] Why can memcg reclaim fail to free enough pages even when memory.stat reports a large cache?**  
   **Answer checkpoint:** Dirty/writeback, references, pins, unevictable state, swap limits, mapping constraints, concurrent refaults and reclaim priority can make nominal cache unavailable or expensive.
1423. **[Staff] What lifetime rules apply when a cgroup is removed while charged objects and OOM work remain?**  
   **Answer checkpoint:** CSS/object references, offline/reparent ordering and asynchronous work determine lifetime; directory removal is not proof all accounting or callbacks are gone.

### Real-world debugging
1424. **[Staff] memory.high causes audio XRUNs but CPU utilization is low. What do you correlate?**  
   **Answer checkpoint:** PSI stall time, direct reclaim, writeback, NVMe latency, DSP IPC, DMA completion, pinned-buffer ownership and ALSA period deadlines.
1425. **[Staff] A cgroup reaches memory.max while PCIe DMA is active and the OOM victim exits. How do you avoid use-after-free or DMA-after-free?**  
   **Answer checkpoint:** Separate task exit from device teardown; stop submissions, quiesce/reset producer, synchronize IRQ/work, unmap IOVA and release pins only after device access is impossible.

### Architecture and trade-off
1426. **[Staff] Compare memory.high throttling, memory.max containment and PSI-driven userspace control for mixed audio/DSP/network workloads.**  
   **Answer checkpoint:** Compare response time, predictability, containment, oscillation, kernel overhead and visibility. Use hierarchical budgets, bounded protection and measured hysteresis; no one knob guarantees device deadlines.


## Lesson 131 — GUP, FOLL_PIN, long-term page pins and DMA lifetime

Cross-link: [Lesson 131](lessons/00-foundations/lesson-131-gup-foll-pin-longterm-dma-mm-notifiers.md).

### Fundamentals
1427. **[Intermediate] Distinguish FOLL_GET from FOLL_PIN.**  
   **Answer checkpoint:** FOLL_GET obtains an ordinary page reference for page-object lifetime/metadata use; FOLL_PIN is the stronger data-access pin for an external agent and must be acquired through pin_user_pages*() and released through unpin_user_pages*().
1428. **[Advanced] What additional contract does FOLL_LONGTERM express?**  
   **Answer checkpoint:** The pin may persist for a long time, often under userspace control. It requires FOLL_PIN and is more restrictive because long-lived pins interfere with migration, reclaim, hot-remove and filesystem/device-memory assumptions.
1429. **[Intermediate] Why are userspace VA, PFN, DMA address and IOVA different?**  
   **Answer checkpoint:** They belong to different translation domains. GUP resolves process VA to pages; DMA mapping creates a device-visible address; IOMMU translates IOVA under device permissions. None is interchangeable.
1430. **[Advanced] When should a driver dirty-unpin pages?**  
   **Answer checkpoint:** When device writes modified page contents and the mapping/filesystem needs dirty accounting, use the matching dirty-unpin helper. Track actual written ranges; a write-capable pin alone does not prove the device wrote data.

### Source/API and implementation
1431. **[Advanced] How should a driver handle pin_user_pages*() returning fewer pages than requested?**  
   **Answer checkpoint:** Treat the return as the acquired prefix count, release exactly those pages on failure, unwind only completed SG/DMA stages and never unpin the requested count blindly.
1432. **[Staff] Why batch PTE-mapped large folios in GUP-fast, and what must the batch preserve?**  
   **Answer checkpoint:** Per-PTE refcount/pincount, barrier and node-stat work is expensive for mTHP. Batching consecutive PTEs of the same folio reduces repeated work but must retain page-granularity references, same-protection checks, unshare/exclusivity rules and lockless-PTE safety.
1433. **[Staff] Design the sequence check and invalidation path for an MMU interval notifier.**  
   **Answer checkpoint:** Register the range, begin a sequence read, pin/map, recheck before publishing work; invalidation blocks new work, quiesces device access, invalidates translations, unmaps and unpins before the notifier protocol completes. Verify callback context and lock ordering in the target kernel.

### Real-world debugging
1434. **[Staff] Pinning 1024 pages succeeds for only 700, then SG mapping fails. What exact state do you unwind?**  
   **Answer checkpoint:** Track pinned pages, SG entries, mapped DMA segments and published descriptors separately. Stop any published work, unmap only successful DMA mappings, dirty-unpin only written pages, unpin exactly the 700 acquired pages and release references once.
1435. **[Staff] An RDMA user calls munmap() while the device has outstanding work requests. How do you prevent DMA-after-unpin?**  
   **Answer checkpoint:** Use the notifier protocol to block new submissions, fence/drain device work, invalidate device/IOMMU translations, unmap and unpin only after hardware can no longer access the range. A notifier callback alone does not stop the device.

### Architecture and trade-off
1436. **[Staff] Compare bounce buffers, short-lived FOLL_PIN, long-term registration and SVA/PASID for a PCIe/DSP zero-copy path.**  
   **Answer checkpoint:** Compare copy cost, registration overhead, memory pressure, migration limits, translation invalidation, device reset complexity, security and tail latency. Choose by measured transfer lifetime and device capabilities; no option removes quiescence and teardown requirements.
