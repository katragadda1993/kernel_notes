# Linux Kernel Source Archaeology

Learn not only what the kernel does, but why the design evolved.

## Evidence hierarchy
1. Merged mainline commit and its full diff
2. Subsystem maintainer pull request and merge message
3. Mailing-list review discussion on lore.kernel.org
4. Kernel documentation and maintainer documentation
5. LWN or conference talks as explanatory context
6. Engineering interpretation, clearly labelled as interpretation

## Repeatable investigation
1. Identify the exact symbol, file, subsystem and kernel revision.
2. Inspect current implementation and relevant callers/callees.
3. Use `git log --follow`, `git blame`, and commit search to find introduction and later changes.
4. Read the full commit message, parent revision and diff.
5. Follow the subsystem pull request and review discussion where available.
6. Identify the original problem, constraints, rejected alternatives and compatibility requirements.
7. Compare before/after call paths, data structures, locking, lifetime and error handling.
8. Build a minimal reproducer or test when practical.
9. Record whether the claim is documented fact, maintainer statement, observed code behavior or interpretation.

## Required lesson note
- Kernel tag/commit:
- Subsystem and maintainers:
- Original problem:
- Previous implementation:
- New implementation:
- Why the change was made (with evidence):
- Alternatives/trade-offs:
- Driver or hardware impact:
- Regression risks and tests:
- What remains uncertain:

## Useful upstream resources
- [Mainline Git repository](https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/)
- [Linux kernel documentation](https://docs.kernel.org/)
- [Kernel mailing-list archive](https://lore.kernel.org/)
- [Kernel development process](https://docs.kernel.org/process/2.Process.html)
- [Kernel releases](https://www.kernel.org/category/releases.html)

Never infer intent solely from a commit title. Do not attribute proprietary hardware design rationale to upstream maintainers without direct evidence.


## Current case study: DMA-mask workaround versus platform capability

**Question:** How can a hardware workaround make a driver fail to probe on a platform where the device previously worked?

- Earlier change: [614f4d166eee — set a 31-bit coherent mask for BCM57766](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/614f4d166eee).
- Follow-up fix: [686b8dbcedf8773dc505f9f315a0551c0bca70a3](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/686b8dbcedf8773dc505f9f315a0551c0bca70a3).
- Original maintainer patch explanation: [netdev discussion](https://lists.openwall.net/netdev/2026/11/08/62).

The patch explains that direct DMA support can reject a 31-bit coherent mask when physical memory extends above 2 GiB and CONFIG_ZONE_DMA is absent. The revised driver treats the mask as best-effort and falls back when it is unsupported, while logging the condition.

**Evidence-based lesson:** a device workaround must be evaluated against the DMA API and platform topology. A driver should distinguish “the workaround cannot be applied” from “the device cannot function at all,” and should report any remaining erratum exposure.

## Current case study: AF_XDP buffer ownership in a failure path

[dpaa2-eth commit 25faec9ce61c01fb45abf812a222c5b43c3cd5c5](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/25faec9ce61c01fb45abf812a222c5b43c3cd5c5) documents how simplifying cleanup after an objtool warning exposed a real ownership bug. A loop index was also the count of successfully mapped buffers; using it for cleanup changed the ownership count and could cause buffers to be released to hardware after being freed.

Use this as a review exercise:
- Identify every state transition for each buffer.
- Separate allocation count, mapping count, completion count and cleanup iterator.
- Prove that only successfully mapped buffers are handed to hardware.
- Exercise partial allocation and partial mapping failures.


## Current case study: bootloader handoff and early userspace

### x86 boot protocol evolution — documented history

The [v7.4-rc4 x86 boot protocol document](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/arch/x86/boot.rst) explicitly attributes the protocol's complexity to the historical PC memory model, the bootable-image requirement and changing firmware/PC expectations. It records protocol 2.00 as adding bzImage and initrd support with a formal bootloader handoff, and later revisions as adding relocatability, command-line capacity and high-memory support.

### initramfs versus initrd — code-history evidence

The [initramfs buffer-format document](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/driver-api/early-userspace/buffer-format.rst) says the initramfs protocol complemented the older initial ramdisk protocol in the 2.5 development series. A [2014 LZ4 decompression fix](https://github.com/torvalds/linux/commit/4d4b866aee039d609c0b40e7e5b27204607ce614) explains the different input paths used for preboot, initramfs and initrd. This is evidence that the two formats have distinct data-handling semantics, not merely different names.

### arm64 boot-time page-table ordering — merged mainline evidence

[Commit 822ba3a89c7896b26e4beb70e2ebffb881924dfe](https://github.com/torvalds/linux/commit/822ba3a89c7896b26e4beb70e2ebffb881924dfe) adds an ISB after mapping the FDT in the initial identity map and fixes break-before-make/barrier behavior for fixmap and KPTI-related mappings. The maintainer pull message identifies these as missing ordering requirements. The engineering lesson is that writing a page-table entry, making a translation visible to other observers, invalidating stale TLB state and synchronizing instruction execution are separate obligations.

### Engineering interpretation

Early userspace reduces the need to place every storage, network, filesystem and device-discovery workflow inside the kernel. It does not remove the need for those drivers: the kernel must still have enough built-in support to expose the devices needed to load the modules and mount the real root. The right built-in-versus-module decision depends on the dependency chain and failure-recovery requirements.


## Current case study: initcall order is part of the build contract

[Commit 20dff14006b189baf05011b44e785d100458cc95](https://github.com/torvalds/linux/commit/20dff14006b189baf05011b44e785d100458cc95), merged 2026-10-06, explains a real dependency between network initialization functions. A previous arrangement put inet6_init() at device_initcall level. The commit explains that blackhole_netdev_init() had to run first, and that built-in driver initialization at the same level could otherwise precede a consumer that expected blackhole_netdev to exist. The fix explicitly orders blackhole_netdev_init() at subsys_initcall_sync(), inet_init() at fs_initcall(), and inet6_init() at fs_initcall_sync().

The source commit also explains why an earlier stack trace had led to an inaccurate description of the race. This is a useful source-archaeology lesson: read the commit message and trace the actual dependency rather than repeating a shorthand explanation.

**Engineering lesson:** Kbuild object order and linker-collected initcall sections can influence when built-in initialization runs. Prefer explicit framework dependencies or appropriate initcall levels over relying on incidental ordering.

## Current case study: GNU Make jobserver and Clang LTO

[Commit ae5f6044c4cdffe2b3361b15c1d6fc67b339f2a4](https://github.com/torvalds/linux/commit/ae5f6044c4cdffe2b3361b15c1d6fc67b339f2a4), merged 2026-10-11, fixes a Kbuild recipe that generated initcall ordering for Clang LTO. After an earlier refactor moved the command into a different Makefile recipe, it no longer had the recursive-recipe '+' prefix. GNU Make therefore did not pass its jobserver pipe to the child process. The helper could not reopen the jobserver and fell back to a CPU-count-based parallelism limit rather than the available free job slots.

The fix restores the '+' prefix. The commit includes a concrete reproduction context (x86_64 defconfig, CONFIG_LTO_CLANG_THIN, LLVM=1 and GNU Make 4.3 with a close-on-exec backport), a Fixes reference, review and testing tags, and an Assisted-by: LLM attribution.

**Documented fact:** the commit message describes the missing jobserver descriptor and the exact Makefile change.  
**Engineering interpretation:** build-system correctness includes process/FD inheritance and jobserver semantics, not only compiler flags. An AI-assisted patch is still subject to a reproducible failure, review and testing evidence.

Related review discussion: [Kees Cook's initcall-ordering discussion](https://lore.kernel.org/all/CAK7LNARCM=rUm8mA8GRQ7ufeyfneGf4OEvHmESKt=zuxs2KrHw@mail.gmail.com/).


## Lesson 04 — Source ownership and build configuration archaeology

The source-tree/build-system investigation should be evidence-based:

- Start with the pinned [Kbuild overview](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/kbuild/kbuild.rst), [Kconfig language](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/kbuild/kconfig-language.rst), [MAINTAINERS](https://github.com/torvalds/linux/blob/v7.4-rc4/MAINTAINERS) and [reproducible-build documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/kbuild/reproducible-builds.rst).
- Use git log --follow and git blame on the actual Kconfig/Makefile/source file to understand why a symbol or object is selected.
- Inspect the source revision's get_maintainer.pl output and current subsystem review instructions; ownership can change over time.
- Record the exact source commit and final .config. A defconfig name alone is insufficient because defaults and dependencies evolve between kernel releases.
- Treat the audit script in Lesson 04 as a metadata aid, not proof that the source tree builds or that a driver works.

No claim is made that the Kconfig/Kbuild behavior was executed against a real v7.4-rc4 checkout in this publication; the helper was syntax-checked and tested against a minimal mock fixture only.


## Lesson 05 — Module runtime, dynamic debug and asynchronous teardown

The v7.4-rc4 source entry points for this investigation are:
- [module_init()/module_exit() declarations](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/module.h)
- [Module loading and init invocation](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/module/main.c)
- [Parameter operations and sysfs handling](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/params.c)
- [Dynamic debug HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/dynamic-debug-howto.rst)
- [Workqueue API and cancellation semantics](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/workqueue.rst)

### Repeatable history investigation

Use a full source checkout pinned to v7.4-rc4:

    git log --follow --oneline v7.4-rc4 -- include/linux/module.h
    git log --follow --oneline v7.4-rc4 -- kernel/module/main.c
    git log --follow --oneline v7.4-rc4 -- kernel/params.c
    git log --follow --oneline v7.4-rc4 -- Documentation/admin-guide/dynamic-debug-howto.rst
    git blame v7.4-rc4 -- include/linux/moduleparam.h

Then inspect the full commit and review discussion for any design change you use in a lesson. Do not infer the original motivation from a symbol name or a commit subject alone.

### Documented behavior versus interpretation

- **Documented/API behavior:** module initialization returns success or a negative errno; a failed init path must unwind its own acquisitions. Dynamic debug can select callsites at runtime when the kernel is configured for it. Workqueue cancellation APIs provide synchronization needed before freeing callback state.
- **Observed in the lab source:** the delayed-work callback owns no independent allocation; it references the context and copied string. The exit path sets a stop flag, drains the delayed work synchronously and only then frees those objects.
- **Engineering interpretation:** a module's code lifetime, a driver object's lifetime and a DMA buffer's hardware ownership are separate contracts. A module reference does not quiesce a bus master, and a successful cancel_delayed_work_sync() does not prove firmware stopped accessing shared memory.

This is a lifecycle case study, not a claim about a particular vendor's proprietary hardware implementation.


## Lesson 05 — Three concrete runtime-lifetime fixes in mainline

### Built-in parameter callback ran before the allocator

[NVMe PCI commit ed75528c095bc7760a3cf34a3f3e2ec7a59eb285](https://github.com/torvalds/linux/commit/ed75528c095bc7760a3cf34a3f3e2ec7a59eb285) documents an early boot hang when the built-in NVMe driver parsed nvme.quirks using module_param_cb(). The parameter callback ran at initcall level -1, before memory allocators were initialized. The fix used device_param_cb() to defer parsing to device initcall level 6.

- **Documented fact:** the commit message states the callback timing, the allocator dependency and the changed parameter macro.
- **Engineering lesson:** built-in parameter parsing can be earlier than normal driver probe. A setter that allocates memory or assumes device infrastructure must be placed in an appropriate initialization phase.

### Debug logging dereferenced a gadget after unbind

[USB gadget commit 018e3bf95e6360b7d528d3094b5302fb4e2fbed0](https://github.com/torvalds/linux/commit/018e3bf95e6360b7d528d3094b5302fb4e2fbed0) explains that the gadget pointer was cleared during unbind while the net_device remained alive. The old composite logging macros dereferenced the gadget device and could crash in eth_stop(); the fix changed to netdev_*() logging tied to the surviving network-device object.

- **Documented fact:** the commit includes the failure call trace and the macro replacement.
- **Engineering lesson:** a debug log call has pointer-lifetime requirements. Enabling dynamic debug can expose a dereference hidden in a logging macro.

### Atomic context cannot wait for delayed work

[fbcon commit b3a3f241dace3d4a775e1401b53a3f6d304534f0](https://github.com/torvalds/linux/commit/b3a3f241dace3d4a775e1401b53a3f6d304534f0) separates nonblocking cancellation from synchronous cancellation. A console cursor path could execute in atomic context, where cancel_delayed_work_sync() may sleep. The synchronous variant remains in release, where the callback must be finished before its context is freed.

- **Documented fact:** the commit message gives the atomic call path and the DEBUG_ATOMIC_SLEEP report.
- **Engineering lesson:** choose cancellation by both lifetime requirement and execution context. Nonblocking cancel alone does not prove callback completion; use a later sleepable teardown point to synchronize before freeing memory.



## Memory allocator archaeology: object caches, page allocation and reclaim

### The original object-cache motivation

Jeff Bonwick's 1994 USENIX paper describes the SunOS 5.4 slab allocator. The design retained reusable, typed objects instead of repeatedly constructing and destroying common kernel structures. The paper discusses object caches, cache coloring, reclaim under memory pressure and allocator statistics/debugging.

The 2001 Magazines and Vmem paper explains why per-CPU caching was added to scale allocation across many processors and reduce global-lock contention. This is design history for the broader slab family; do not imply Linux copied every Solaris implementation detail unchanged.

### Linux 7.4 slab update

The [slab-for-7.4 merge](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba) includes:
- a SLUB sheaf-prefill improvement that allows a barn to retain a partial sheaf and refill it, with the pull report citing a 24% will-it-scale mmap1 throughput improvement on the maple_node cache;
- restored memory-cgroup accounting for IPC msg_msg allocations on the fallback path when CONFIG_SLAB_BUCKETS=n;
- a kmem_cache_destroy() versus slab_late_init() race fix;
- explicit rejection of unsupported oversized kmalloc() requests.

**Engineering interpretation:** allocator performance, memory accounting and allocator-object lifetime are coupled. A faster fast path is not acceptable if fallback paths lose cgroup accounting or teardown races access uninitialized allocator metadata. The reported 24% is a specific benchmark/cache result, not a general system-wide speedup.

### Linux 7.4-rc5 core-MM fixes

The [core MM merge 1f1b6ca3145a1179d88b0033a871e4e187da0d4e](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e) fixes folio-lock deadlocks in splitting/migration, stale TLB/data visibility cases, MADV_FREE behavior and device-memory migration lifetime bugs. The pull request explicitly says the changes had spent several days in linux-next and had received review before being sent for the release-candidate cycle.

**Engineering interpretation:** allocation/free correctness does not end at kfree(). Page migration, reverse mapping, TLB invalidation and device memory can extend the lifetime/visibility contract beyond the original CPU pointer.

### Facts versus interpretation

- **Documented facts:** use the exact USENIX papers and merge messages linked above.
- **Observed implementation:** inspect the v7.4-rc4 allocator source and the exact commit diffs.
- **Interpretation:** allocator scalability, memcg accounting, reclaim recursion and object lifetime are recurring system-level constraints. Validate this interpretation against more than one subsystem and release.


## Lesson 07 — Object lifetime, RCU, workqueues and error unwinding

### io_uring: full object teardown after an RCU grace period

The [io_uring RCU-work fix a905ff43362e80590e54f6ea9ddb2d1a998aa01c](https://github.com/torvalds/linux/commit/a905ff43362e80590e54f6ea9ddb2d1a998aa01c), included in the [mainline io_uring pull 7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046](https://github.com/torvalds/linux/commit/7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046), explains why a final `kfree_rcu(ctx)` was not enough. Task-work add paths could still inspect ring fields while the exit work freed those members before the outer context. The change queues the whole `io_ring_ctx_free()` as RCU work so member teardown occurs after the grace period and in process context.

- **Documented fact:** the commit message names the RCU readers, fields accessed and the process-context requirement.
- **Engineering interpretation:** defer the complete teardown when readers can access members, not merely the final outer allocation. This is relevant to lockless registries, firmware contexts and device queues.

### io_uring: cached task references must be drained on every exit path

The [cached task-reference fix 6f3159575d53eed2d54557aef2dd8373da7c0208](https://github.com/torvalds/linux/commit/6f3159575d53eed2d54557aef2dd8373da7c0208) documents a task_struct leak when an exiting task released a ring with an in-flight request. A cancellation path could put a task reference into a cache after the ordinary task-exit path had already performed its final cache drain.

- **Documented fact:** the commit traces do_exit(), io_uring cancellation, ring release and the cached-reference path.
- **Engineering interpretation:** reference batching is safe only when every completion, error, close and exit path has a final drain boundary.

### Workqueue drain: chained work can land on another pool-workqueue

The [workqueue fix 94ff2d27fafad99c63c02ab4d7e148c37e4eff80](https://github.com/torvalds/linux/commit/94ff2d27fafad99c63c02ab4d7e148c37e4eff80) explains that a drain pass could observe pwq A as empty, then miss work queued there by a running item on pwq B. Destruction could then see a busy queue and leak it. The fix tracks started work and rechecks the pwqs.

The [maintainer pull report](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/04049.html) describes the reproducer and the workqueue destruction failure.

- **Documented fact:** the commit reports reproducers for self-requeueing work on an unbound queue and chained queueing across per-CPU queues.
- **Engineering interpretation:** a drain is only a lifetime boundary after producers are controlled and the exact chained-work semantics are satisfied.

### SCMI device destroy and device-reference ownership

The [SCMI device lifetime fix 6abe8fe36b29ff51d1a42c2f338972883f4751a5](https://github.com/torvalds/linux/commit/6abe8fe36b29ff51d1a42c2f338972883f4751a5) explains that a child-device lookup dropped its reference before the destroy path finished using the pointer. It also delays reuse of a bus ID until sysfs removal is complete and centralizes release to avoid a double free.

- **Documented fact:** the commit message describes the premature put, concurrent unregister and bus-ID reuse window.
- **Engineering interpretation:** lookup references must remain held for the entire operation that consumes the object, not merely until the pointer is returned.

### Facts versus interpretation

- **Documented facts:** use the linked upstream commit messages and pinned v7.4-rc4 kref/devres/workqueue documentation.
- **Observed lab implementation:** one kref belongs to the module owner and one to delayed work; cancellation returning true means the cancel path owns the pending-work put, while a running callback owns its own put.
- **Engineering interpretation:** memory lifetime, code lifetime, publication lifetime and device DMA ownership are independent contracts. Every one must be closed before teardown completes.


## Lesson 08 — Execution context, IRQ ordering and device clocks

### Qualcomm SoundWire IRQ/clock race — merged mainline plus follow-up review

The [SoundWire Qualcomm fix](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a) disables the controller IRQ before HCLK is gated and enables it after the clock is prepared on resume. The [patch discussion](https://lkml.iu.edu/2610.1/02715.html) documents the race: the interrupt thread could still clear/read status after ClockStopNow completion while runtime suspend removed the clock. The first proposal used synchronize_irq(); the revised patch used disable_irq() to close the re-entry window as well.

**Follow-up review, not merged mainline at the 2026-11-29 checkpoint:** [the proposed re-arm patch](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13057.html) reports a second-order issue: keeping the controller IRQ masked for the full clock-stop interval can suppress peripheral-initiated alerts. It proposes re-arming after the clock is gated because the handler itself enables the clock before accessing registers.

- **Documented fact:** the merged diff moves IRQ disable/enable around clock gating; the review thread describes the in-flight handler race.
- **Documented proposal:** the later patch describes the lost SDCA jack-alert wake path and proposes a different re-arm point.
- **Engineering interpretation:** synchronization must drain current users without removing the event path that is supposed to wake the device. Test both “no register access after clock-off” and “alert while clock-off” properties.
- **Validation:** correlate IRQ entry/exit, controller clock state, runtime-PM references, ClockStopNow completion, wake IRQ and codec alert status across repeated suspend/resume and jack-event races.

### DMAengine descriptor mapping and runtime-PM ownership

The [DMAengine fixes merge](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78) adds descriptor unmapping before Renesas DMAC descriptors are recycled/freed and balances runtime-PM references on error paths using pm_runtime_resume_and_get() and a missing put. This is a practical source-reading exercise in separating descriptor memory lifetime, DMA mapping lifetime and PM usage count.

### Qualcomm GENI SPI sub-byte storage semantics

The [GENI SPI fix](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1) was reported as hardware-reproduced data corruption for unusual bits-per-word settings. The diff centralizes FIFO packing based on the byte representation of a stored SPI word and updates RX/TX length calculations. Compare bits-per-word, bytes-per-word, FIFO width and transfer length; they are not interchangeable.

### Facts versus interpretation

- **Documented facts:** use the merge diffs and linked mailing-list discussion for the reported races and code changes.
- **Observed source behavior:** inspect the v7.4-rc4 implementation separately from the later merge commit.
- **Engineering interpretation:** a PM transition is a synchronization protocol across IRQ, register clock, firmware wake and DMA ownership—not merely a clock API call.


## Lesson 09 — Task construction, scheduler class transitions and wakeup

### sched_ext enable/disable race — merged mainline

- Commit: [f441d24349a3](https://github.com/torvalds/linux/commit/f441d24349a3fb7f0b0f8f76f05686e448fd0b10), 2026-11-25.
- **Maintainer evidence:** Tejun Heo's merge description documents a race while static-key call sites are being patched on enable and an RT-starvation risk while tasks fall back to fair scheduling on disable.
- **Observed diff:** the task-routing gate is published only after scheduler-core patching is complete; fair-server bandwidth is attached before fallback; initial enqueue carries the selected-runqueue flag when CPU selection already happened.
- **Engineering interpretation:** a scheduling-class change is a lifecycle protocol spanning policy assignment, runqueue membership, CPU selection, class callbacks and teardown. The task must never be visible as runnable to a scheduler core that cannot yet select its class.
- **Validation ideas:** stress enable/disable while tasks fork, exit, migrate and change policy; trace sched_process_fork, sched_wakeup_new, sched_switch and CPU hotplug; check for runnable-but-never-selected tasks and disable stalls.

### Waitqueue bookmark cleanup — merged mainline

- Commit: [964d54793da7](https://github.com/torvalds/linux/commit/964d54793da74d0fe3d8f3b5742590f954a21c97), 2026-11-26.
- **Documented rationale:** list traversal hacks remained after the wait-bookmark mechanism had already been removed.
- **Observed diff:** __wake_up_common() uses ordinary safe list iteration instead of stale manual head checks and safe-from iteration.
- **Engineering interpretation:** cleanup commits are valuable archaeology evidence, but do not infer a behavior change beyond what the diff and commit message support.

### BPF struct_ops BTF identity — merged mainline

- Commit: [80184a7381c1](https://github.com/torvalds/linux/commit/80184a7381c11eae0103f0c432e2adf6a5fd476f), 2026-11-26.
- **Documented rationale:** type IDs are not globally unique among modules.
- **Observed diff:** struct_ops association checks include the BTF object and expected struct_ops descriptor, not only a numeric type ID/member index.
- **Engineering interpretation:** dynamic kernel extension points need strong type identity and lifetime validation. A numeric identifier without its namespace/context can be ambiguous.

### Mainline checkpoint correction

The 2026-11-29 08:14 IST trend note omitted [block merge 3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46), whose recorded timestamp was 07:44 IST. The merge includes protection-information buffer bouncing for write-side reference-tag remapping, zero-length secure-discard validation and non-power-of-two discard splitting. The omission is corrected in UPSTREAM-TREND-WATCH.md; no newer mainline commit was visible at the 09:12 IST check.


## Maple Tree and the VMA metadata index

**Question:** Why does Linux need both VMAs and page tables, and why did the VMA index move from a linked-list/red-black-tree arrangement to Maple Tree?

### Evidence

- In v7.4-rc4, include/linux/mm_types.h embeds struct maple_tree mm_mt in struct mm_struct. vm_area_struct stores the [vm_start, vm_end) interval, vm_page_prot, vm_flags, vm_file, vm_pgoff and optional vm_ops.
- The architecture page-fault handlers use lock_vma_under_rcu() as an optimistic VMA lookup/stabilization path before falling back to mmap_lock-based lookup.
- The Maple Tree is a range-oriented B-tree designed for non-overlapping ranges, iteration, gap search, cache efficiency and optional RCU-safe access. See the [kernel Maple Tree documentation](https://docs.kernel.org/6.14/core-api/maple_tree.html).
- Commit [c9dbe82cb99db5b6029c6bc43fcf7881d3f50268](https://github.com/torvalds/linux/commit/c9dbe82cb99db5b6029c6bc43fcf7881d3f50268), dated 2022-09-27, changes dup_mmap() to use a native Maple Tree iterator and bulk node preallocation. Its commit message explains that the tree already tracked VMAs, but an older rbtree iterator was still being used to walk the list. It also records the performance reason for preallocating tree nodes.
- The [process address documentation](https://docs.kernel.org/6.18/mm/process_addrs.html) explains mmap_lock, VMA locks, reverse-mapping locks and page-table locks as separate stabilization layers.

### Interpretation

The Maple Tree is an index for kernel metadata describing virtual ranges. It is not a CPU translation structure and it does not map a virtual page to a physical page. Hardware page-table walks use PGD/P4D/PUD/PMD/PTE structures. The VMA index answers which mapping policy/backing object covers an address; the page tables answer whether the address currently translates and with what access permissions.

The lock hierarchy matters because page faults can run concurrently with VMA readers, mapping changes, reclaim, migration and unmap. A stable VMA pointer alone does not prove that a PTE is present or that the backing folio is pinned.

### Questions for source review

1. Compare mm->mm_mt with the hardware PGD root.
2. Find lock_vma_under_rcu() in the pinned source and identify its fallback path.
3. Follow do_user_addr_fault() to handle_mm_fault(), then __handle_mm_fault().
4. Follow a write-protection fault into do_wp_page() and wp_page_copy().
5. Explain why munmap must coordinate reverse mappings and TLB invalidation before page-table/backing memory can be freed.

**Classification:** historical merged-mainline implementation evolution (2022); not a new change in the 2026-11-29 checkpoint.


## Lesson 11 — Page cache, reclaim, folio lifetime and memory pressure

### Core MM fixes merged for the 7.4-rc5 development cycle

- Mainline merge: [1f1b6ca3145a](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e), confirmed by the [kernel pull tracker](https://lore.kernel.org/linux-mm/179580310260.1619291.6788259909947175750.pr-tracker-bot@kernel.org/).
- **Documented maintainer rationale:** David Hildenbrand's pull message lists folio-lock deadlocks during split/migration, stale TLB/rmap ordering, MADV_FREE data-loss/stale-swap issues, device-memory migration lifetime, a failed-copy_process() mm lifetime issue, and shmem huge-shrinker/swap-write failures.
- **Observed diff:** mm/vmscan flushes deferred writable TLB entries before unlocking a folio; shmem retains a folio when its swap write fails; MADV_FREE handling is reworked to verify exclusivity and swap state; device migration fixes hold/re-find fault folios and correct anon-rmap lifetime; failed copy_process() clears p->mm under task_lock before dropping the mm reference because perf events/BPF programs can still reach the task.
- **Engineering interpretation:** reclaim, migration, TLB invalidation, page-table removal and filesystem writeback are one ownership protocol. A folio cannot be freed or reused while a stale writable translation, failed backing write or external reference can still reach it.
- **Validation ideas:** stress truncate/readahead/reclaim, MADV_FREE with shared mappings, THP split/migration, device-private migration and failed fork cleanup under KASAN, lockdep, fault injection and targeted selftests.

### MGLRU lock-hold time — RFC/review, not merged

- Discussion: [November 27 RFC](https://lore.kernel.org/linux-mm/20261127060315.1119672-1-ridong.chen@linux.dev/), with [MGLRU maintainer response](https://lore.kernel.org/linux-mm/awnYv_mxag0b6Dny@KASONG-MC4/).
- **Author's evidence:** in a synthetic 24-thread workload refaulting file pages from one memcg, about 40% of cycles were spent waiting for lru_lock. The proposed changes move LRU-size updates to once per zone and prefetch folio metadata outside the critical section; the reported combined result reached +21.6% reads per CPU at 24 CPUs, while the one-CPU result was +0.3%.
- **Review evidence:** Kairui Song noted other MGLRU work in flight and questioned whether added complexity was justified relative to end-to-end gains.
- **Classification:** RFC/review, not mainline and not released. Treat the benchmark as workload-specific evidence, not a universal MGLRU performance claim.

### mmap readahead folio-order serialization — proposed patch

- Discussion: [mm/readahead invalidate-lock patch](https://lore.kernel.org/linux-mm/20261127072340.73758-1-zhaogongyi@bytedance.com/) and [Jan Kara review](https://lore.kernel.org/linux-mm/pmv77fehocb557wy6vtcu2fank4uf54k42n22owpyuxxzxfgkj@46pvovh3r7jg/).
- **Documented race:** page_cache_ra_order() read mapping_min_folio_order() before taking the shared invalidate lock. Concurrent set_blocksize() could update block size and minimum folio order under the exclusive lock, allowing mmap readahead to allocate a folio smaller than the new block size and reach a NULL dereference in the buffer-head path.
- **Proposed correction:** take the shared invalidate lock before calculating the folio-order limits and retain it across allocation/submission. Jan Kara reviewed the fix positively.
- **Classification:** proposed/review at this checkpoint; do not treat it as merged. Regression tests should race mmap/MAP_POPULATE/madvise readahead with block-size changes and exercise the buffer-head end-of-device path.

### RPMB unregister and devres lifetime — merged mainline

- Mainline merge: [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), November 29, 2026.
- **Maintainer summary:** James Bottomley identified the UFS RPMB lifecycle decoupling as the largest driver fix in the SCSI pull.
- **Observed diff:** rpmb_route_frames() serializes the route callback with a mutex and returns -ENODEV after the callback is cleared; unregister clears the callback under the mutex, then removes the device and drops the reference; documentation moves unregister from the underlying device release callback to remove/unbind.
- **Engineering interpretation:** a subsystem-visible child object may outlive devres resources owned by the parent driver. Devres only describes the driver's managed resource lifetime; it does not automatically serialize external subsystem callbacks or child-device references.
- **Validation ideas:** race frame routing with remove/unbind, ensure in-flight requests complete or fail deterministically, test repeated unregister and probe failure, and use KASAN/KCSAN/refcount debugging.

### Evidence labels

- **Merged mainline:** 1f1b6ca3145a and 4f069ab1ec24.
- **RFC/proposed:** MGLRU lock-hold-time series and mmap readahead folio-order serialization.
- **Engineering interpretation:** page reclaim and driver lifetime share the same fundamentals—ownership, references, lock order, I/O completion and safe teardown.


## Current case study: SLUB sheaves and the per-NUMA-node barn

**Pinned baseline:** Linux v7.4-rc4.

The current [mm/slub.c design comments](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L1-L180) describe per-CPU main/spare/RCU-free sheaves and a per-NUMA-node barn. A sheaf is an array of object pointers. The barn batches full/empty sheaves between CPUs on a node. Partial slabs remain on per-node lists.

The structures are visible in [node_barn, slab_sheaf and slub_percpu_sheaves](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L449-L495). The allocation fast path is [slab_alloc_node()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/slub.c#L5006-L5035): it tries alloc_from_pcs() before ___slab_alloc(). The slow path checks partial slabs and can obtain a new slab, which ultimately depends on the page allocator.

### Documented history and motivation

- The current file identifies the SLUB implementation as originating in 2007 and records later work by SUSE in 2025.
- The v7.4 slab merge [7a78f7ba9f24962c8033e0152bf34a7903ff61ba](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba) includes the barn-prefill optimization.
- Its subcommit [1b87ea06a34b213e45e3e0c4effd5043f15046ed](https://github.com/torvalds/linux/commit/1b87ea06a34b213e45e3e0c4effd5043f15046ed) explains that the barn's full-sheaf list could become saturated because prefill took objects only from partial slabs. The fix refills from the barn first and stores leftovers in a partial sheaf. The commit reports +24.2% in a specific will-it-scale mmap1 run with 192 processes and the maple_node cache. This is not a general speedup claim.

Review exercise: identify which operations stay in the per-CPU fast path and which need the barn lock or node list_lock; explain sheaf versus slab lifetime; describe CPU hotplug, RCU frees, remote-node frees and slab shrinking; propose counters that separate local hits, barn transfers, partial-slab refill and new-slab allocation.

## Page allocator and slab maintainer routing

The [November 2026 MAINTAINERS discussion](https://lore.kernel.org/linux-mm/20261101-maint-page_alloc-update-v1-0-27e8c246b13d@kernel.org/) documents dedicated page_alloc and slab allocator integration trees under the broader MM integration flow. This is a maintainer-process change, not runtime allocator behavior. Use get_maintainer.pl and current MAINTAINERS when preparing patches.


## NUMA policy, memory hotplug and CMA: design backstory

### Documented history

- The v7.4-rc4 NUMA memory-policy documentation records Linux NUMA support on platforms since the 2.4 era and the current task/VMA policy support arriving in Linux 2.6 around May 2004. The original engineering problem is placement control on machines where local and remote memory have different costs.
- The 2010 CMA patch series explains a different problem: embedded camera/video and similar devices needed large physically contiguous buffers, while permanently reserving all unused buffer memory would waste RAM. The proposed MIGRATE_CMA type allowed suitable movable/reclaimable pages to use the area while the device did not need it; those pages could be migrated out when a contiguous allocation was requested. See the [December 2010 CMA patch](https://lkml.iu.edu/hypermail/linux/kernel/1012.1/02207.html).
- The February 2012 DMA-framework integration series describes CMA as a helper for allocating contiguous chunks and returning unused CMA memory to the system for movable use. See [CMA DMA integration](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/1202.2/02800.html).
- The memory-hotplug documentation describes capacity-on-demand, memory resizing in VMs, replacement of DIMMs/NUMA nodes and reducing energy consumption as use cases. Memory offlining is a migration/isolation operation, not just removing an entry from a memory map.

### Observed Linux v7.4-rc4 implementation

- In [mm/mempolicy.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mempolicy.c#L2286-L2355), policy_nodemask() translates the selected policy into a preferred node and/or node mask. [alloc_pages_mpol()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mempolicy.c#L2475-L2555) passes that information into the page allocator.
- [mm/memory_hotplug.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c#L1500-L1620) adds a resource, registers a node if needed, invokes architecture memory addition and creates memory-block devices. [offline_pages()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c#L1930-L2200) disables conflicting per-CPU/LRU activity, isolates the range, migrates movable pages and rolls back isolation on failure. remove_memory() requires all memory blocks offline.
- [mm/cma.c](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/cma.c#L928-L1005) exposes cma_alloc()/cma_release(). [kernel/dma/contiguous.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/contiguous.c#L410-L470) selects device-specific, optional per-NUMA or default CMA areas. [kernel/dma/direct.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/direct.c#L117-L151) uses dev_to_node() in the direct allocation path and validates the physical range against coherent DMA constraints.
- [dma_alloc_attrs()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/mapping.c#L633-L684) dispatches to direct, IOMMU or device DMA ops. Therefore CMA is not the universal path for coherent allocation; the selected DMA backend matters.
- The DMA API documentation allows SG entries to be merged by the mapping implementation, including with an IOMMU. The returned mapped count and the original unmap count are different concepts.

### Engineering interpretation

NUMA, CMA and IOMMU solve different constraints:

- NUMA policy is about CPU/memory locality.
- CMA is about obtaining physically contiguous pages.
- IOMMU is about device-visible address translation.
- DMA masks and segment limits define what the device can actually consume.
- Memory hot-remove is about proving that all pages in a range can be migrated/offlined safely.

A driver can satisfy one constraint and still violate another. For example, a device-local page can lie above a 32-bit DMA limit; a physically contiguous CMA buffer can still be outside the device's DMA mask; an IOMMU mapping can solve addressability but does not permit the driver to keep DMA active while pages are being unpinned or removed.

Review exercise: for a 32-bit PCIe engine on a multi-node machine, compare low-address CMA, DMA32 allocation, IOMMU IOVA mapping, SWIOTLB and SG descriptors. State which hardware/platform facts must be measured before choosing.


## DMA API and DMAengine: mapping semantics and per-channel device history

### Documented design rationale

The DMA API HOWTO explicitly distinguishes CPU virtual, CPU physical and device bus addresses. It notes that IOMMUs and host bridges can translate between the device bus address space and physical RAM, and that drivers should use the architecture/bus-independent DMA API rather than guessing physical addresses. The v7.4-rc5 DMA API HOWTO/reference are pinned in [Lesson 14](lessons/00-foundations/lesson-14-dma-api-iommu-coherent-streaming-sg-swiotlb-dmaengine.md).

The DMAengine provider guide records the historical progression from async_tx memory-to-memory use toward a broader DMAengine framework that also supports peripheral slave and cyclic transfers. The provider owns channel hardware/descriptors/interrupts; the client requests a channel and supplies transfer parameters.

### Merged source changes inspected

- [61527d7e6998](https://github.com/torvalds/linux/commit/61527d7e6998e87b3acd04f1cd2f4d6814385051) adds dmaengine_get_provider_device() and documents why dmaengine_get_dma_device() is semantically different. The commit message states that some DMA engines provide per-channel IOMMU mapping: the provider-device helper is for finding a channel by filter, while the DMA-device helper is for DMA mapping. In most cases the values are the same, but the meanings differ.
- [3b97a3ec4205](https://github.com/torvalds/linux/commit/3b97a3ec420542591c10db8600cf481f1038a011) adds dmaengine_chan_dev()/vchan_chan_dev() helpers instead of open-coding access to the per-channel device.
- [6ad1b49cc30d](https://github.com/torvalds/linux/commit/6ad1b49cc30dc9bc7c06dd44241e61fe6f82c0b8) adds the chan_dev union name to clarify the distinction between dma_chan::device (provider) and dma_chan::chan_dev (per-channel sysfs/device object). The commit explicitly says the per-channel object is used by some DMAengine drivers for IOMMU mapping.
- The v7.4-rc5 [include/linux/dmaengine.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dmaengine.h) implements dmaengine_get_dma_device(): if chan->chan_dev->chan_dma_dev is set it returns dmaengine_chan_dev(chan); otherwise it returns dmaengine_get_provider_device(chan). This is optional per-channel behavior, not a guarantee that every channel has a distinct IOMMU domain.
- The v7.4-rc5 header uses enum dma_transfer_direction for DMAengine preparation (DMA_MEM_TO_DEV / DMA_DEV_TO_MEM), while the generic DMA mapping APIs use enum dma_data_direction (DMA_TO_DEVICE / DMA_FROM_DEVICE). Check the pinned header rather than copying signatures from an older documentation version.

### Proposed/review design: DMA channel bus and FSL eDMA

The [v7 patch series](https://lists.openwall.net/linux-kernel/2026/11/16/263) proposes a dedicated DMA channel bus and per-channel FSL eDMA IOMMU/DT child-node support. The series rationale explains that synthetic channel devices were class devices without a bus, preventing the IOMMU core's normal bus notifier path from configuring/releasing per-channel domains. Assigning dev->bus after device_register() is unsafe because bus_add_device() already ran with no bus and bus_remove_device() can later drop an unacquired reference. Patch 1 also corrects FSL eDMA remove ordering: channels must be unregistered before virtual-channel cleanup so the channel devices and IOMMU groups are released. The submitter reports local i.MX95 repeated bind/unbind and per-channel IOMMU testing with a local DT overlay; that is author-reported test evidence, not merged mainline CI. A separate [Nov-17 v6 review](https://lists.openwall.net/linux-kernel/2026/11/17/3162) discusses a struct-device/PASID-style representation.

**Status at 2026-11-30:** proposal/review, not merged mainline. The existence of dmaengine_get_dma_device() in v7.4-rc5 does not mean the full bus/DT series has merged.

### Merged IOMMU fixes and validation implications

The [8c8611425a36 IOMMU fixes pull](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb), merged 2026-11-27, fixes AMD Cezanne IOMMU-v2 page-table cache visibility, VeriSilicon IOMMU runtime-PM/IRQ/TLB-resume issues and Hyper-V domain lifetime when domain deletion fails.

**Engineering interpretation:** DMA correctness spans the client mapping, provider channel, device/bus/IOMMU association, IOMMU page-table cache visibility, TLB invalidation, runtime PM, descriptor completion and object teardown. A valid DMA address at submission time is not sufficient if the mapping/domain is removed before the device stops issuing requests.


### Provenance tooling limitation — 2026-11-30

The connected GitHub interface provided per-file commit history, commit messages and patch details for the DMAengine header/mapping files. The GitHub blame HTML endpoint was rejected by the connector, and direct git.kernel.org object access was unavailable. Therefore this checkpoint uses commit-history/merge-message archaeology plus the linked mailing-list review; it does **not** claim line-level git blame verification. When a local v7.4-rc5 checkout is available, validate exact line provenance with:

~~~sh
git blame -L '/dmaengine_get_dma_device/,+25' v7.4-rc5 -- include/linux/dmaengine.h
git log --follow -- Documentation/core-api/dma-api-howto.rst
~~~


## DMAengine provider archaeology — virt-dma, queued residue and teardown

Pinned baseline: [Linux v7.4-rc5 DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/provider.rst).

The provider guide records the framework's progression from asynchronous memory-to-memory operations toward peripheral slave transfers. The current source provides a useful implementation contrast:

- [drivers/dma/virt-dma.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.c) initializes a virtual channel's cookie/lock/lists and dispatches completed descriptor callbacks from a tasklet.
- [drivers/dma/virt-dma.h](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.h) defines the submitted, issued, completed and terminated descriptor operations. Helpers that manipulate these lists document the caller's lock requirement.
- [drivers/dma/ti/edma.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/ti/edma.c) is a merged-mainline provider example using vchan_issue_pending(), vchan_cookie_complete(), vchan_cyclic_callback() and vchan_synchronize().
- [drivers/dma/dw/core.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/dw/core.c) remains a contrasting provider with its own descriptor queues and channel lock in this release.

### Proposed/review: DW completion, termination and queued residue

The [v12 seven-patch series](https://lists.openwall.net/linux-kernel/2026/11/21/1223) proposes to serialize completion/error recovery with termination, embed a virt_dma_chan, preserve hardware-event processing in the controller tasklet and move client callback ownership to virt-dma. The [Nov-25 review](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/06148.html) discusses the mechanical channel/lock conversion.

The [queued-residue patch](https://lists.openwall.net/linux-kernel/2026/11/21/1227) documents a specific status bug: if the provider only searches the active descriptor, a cookie still queued in submitted/issued lists may be reported with zero residue. The proposed fix searches the active, issued and submitted state. The v12 cover letter also records repeated review changes around error recovery, callback draining and channel release.

**Classification:** proposed/review as of 2026-12-01; not present in v7.4-rc5 DesignWare source. Do not backport or describe it as released functionality without a merged commit and target-tree verification.

### Source-derived engineering lessons

1. A DMAengine cookie identifies a framework transaction, not a hardware ring slot.
2. One transaction may own several hardware LLIs; child descriptors must not be freed until the transaction and callbacks are retired.
3. A status query is part of the client-visible contract. Queued and active cookies require distinct residue handling.
4. Completion and termination must share a consistent channel-state/lock model; a tasklet or callback may race with remove.
5. virt-dma centralizes common software ownership but does not stop the controller, clear its IRQ status, prove bus-master idle or calculate hardware LLP residue.

**Provenance limitation:** the connected GitHub interface provides pinned source, commit/merge metadata and mailing-list patch content, but direct git.kernel.org object access and line-level blame were unavailable in this checkpoint. The analysis above is source/patch-message archaeology, not a claim that git blame was run.


## Lesson 16 — Platform enumeration, supplier deferral and firmware-node lifetime

Pinned implementation baseline: Linux v7.4-rc5.

### Platform bus contract — documented design

The [platform-device documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/platform.rst) describes a pseudo-bus for devices on interconnects with limited infrastructure, common in SoCs. Enumeration is performed outside the driver; the driver supplies probe/remove and consumes resources. This separation prevents a driver from guessing which physical block exists on a board.

### OF enumeration and match order — observed source behavior

- [drivers/of/platform.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/of/platform.c) creates platform devices for available OF nodes under buses selected for population.
- [drivers/base/platform.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/platform.c) matches driver_override, OF, ACPI, platform_device_id and finally the driver/device name.
- The platform wrapper applies OF clock defaults and attaches a generic PM domain before invoking the platform driver's probe.
- [drivers/base/dd.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/dd.c) checks supplier links before probe and owns the deferred-probe retry lists/work.

### Merged mainline — clock and power dependency fixes

[Merge 19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d), merged 2026-11-30 21:12 UTC, includes:
- Exynos AudioSubsystem clock-provider changes that propagate -EPROBE_DEFER from input clocks instead of continuing with incomplete parent information.
- Exynos5 sub-CMU changes that runtime-resume the device before using clock-controller resources and defer until power domains are available.
- Qualcomm Glymur changes for shared PCIe/PHY collapse voting and USB/PHY retention-on.

**Engineering interpretation:** a platform device's existence does not imply that every resource provider is ready or that its register bank is powered. The probe contract must preserve supplier dependencies and power state.

### Merged mainline — firmware-node reference lifetime

[virtio commit b31ad78b6fc8](https://github.com/torvalds/linux/commit/b31ad78b6fc87209556621f615020fc02390f005), included in merge 95c201c4d3b7, moves of_node_put() from virtio driver remove to unregister_virtio_device(). The commit explains that the OF node reference is acquired at device registration, not every driver bind. Repeated unbinds therefore consumed references not owned by the driver, while unregistering a never-bound device could leak the reference.

**Engineering interpretation:** pair get/put at the same ownership layer. Device reference, firmware-node reference, driver binding and probe-attempt resources are distinct lifetimes.

### Merged mainline — asynchronous worker teardown

[vhost commit 803b45f83129](https://github.com/torvalds/linux/commit/803b45f83129f5140c84b4fa5d8614f4a36ce6b3), included in merge 95c201c4d3b7, changes vhost-net cleanup/reset-owner paths to request synchronized worker freeing. Its commit message documents a TUN detach/zerocopy completion path that could queue work from a thread other than the vhost worker after the worker flush, causing a use-after-free.

**Engineering interpretation:** flushing the primary worker does not prove that all external producers have stopped. A platform driver must include IRQ, DMA, firmware and subsystem callbacks in its teardown proof.

### Proposed/review — ACPI static-table IRQ mapping deferral

The [RFC v2 series posted 2026-11-30](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html) proposes returning -EPROBE_DEFER when acpi_register_gsi() cannot find the required IRQ domain for static-table devices. Its motivating scenario involves GICv5 IWB IRQ domains created when the IWB driver probes, potentially after platform devices from GTDT/IORT/MPAM static tables have been created.

**Classification:** RFC/proposed, not merged. The author reports GICv5 FVP testing; this is submitter-reported evidence, not mainline CI. Do not teach the proposed behavior as a released guarantee.

### Provenance
The platform bus rationale and binding rules above are documented in the pinned kernel docs. Match order, PM-domain attachment and deferred-list behavior are observed in v7.4-rc5 source. The cross-subsystem lifecycle lessons are engineering interpretation based on the cited merged commit messages and diffs. Direct git.kernel.org object access was unavailable; GitHub mirror commit diffs and mailing-list archives were used. Line-level blame is not claimed.


---

## Lesson 17 — GPIO IRQ action lifetime and chip-removal races

### Merged mainline evidence

The [GPIO fixes merge 3852adbb0111](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a) was merged for v7.4-rc5. Its pull message explicitly lists GPIO character-device locking/resource fixes, shared-proxy IRQ removal ordering and controller driver corrections.

Relevant commits:

- [1f7d535465a5](https://github.com/torvalds/linux/commit/1f7d535465a5568187cbdfec3beb734bfb5e5015): shared GPIO proxies are removed before parent IRQs are forcibly freed.
- [93552fdc4a40](https://github.com/torvalds/linux/commit/93552fdc4a400ed2742f57502c42439a4b7da293): character-device IRQ release is serialized before parent IRQ and irqchip teardown.
- [dceb3a75ee33](https://github.com/torvalds/linux/commit/dceb3a75ee3300d98ecc6d1bfd1b45ef14fb5a13): a userspace line-release path must not free an IRQ again after chip removal has already freed it.
- [f46725141e3d](https://github.com/torvalds/linux/commit/f46725141e3db9bfd7531a039e15171f7326135f): preserve the IRQ name lifetime when either the consumer or chip-removal path frees the action.

### Evidence classification

- **Documented facts:** commit messages describe the double-free warning, stale/disposed mapping risk, locking/notifier ordering and reproductions with gpio-sim. The merge message confirms these fixes were included in the v7.4-rc5 GPIO pull.
- **Observed code/patch behavior:** release notifiers and proxy teardown are ordered before remaining parent IRQ actions are forcibly removed; release paths are serialized so a stale consumer does not call free_irq() on an action already removed by chip teardown.
- **Engineering interpretation:** a Linux IRQ number is not a durable object identity after its mapping is disposed. Any asynchronous release path must be synchronized with chip removal and must know whether it still owns the action. Do not rely on irq_has_action() as an unsynchronized ownership protocol.

### Review exercise

Draw a timeline with (1) userspace edge request, (2) proxy IRQ request, (3) parent gpiochip removal, (4) proxy notifier, (5) free_irq(), (6) irq_domain disposal and (7) userspace close. Identify the interleaving that could produce “Trying to free already-free IRQ” or touch a reused descriptor. Then propose a serialization rule and a repeated gpio-sim bind/remove/close test.

### Provenance note

The connected GitHub actions exposed commit history, merge messages and diffs, but not line-level git blame in this run. The source archaeology record therefore distinguishes commit-message evidence from engineering interpretation and does not claim a blame-based history.


---

## Lesson 18 — Clock/power-domain fixes and PM clock reference lifetime

### Merged mainline — clk-fixes-for-linus-v7.4

[Merge 19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d) carries five relevant clock/power changes. Its merge message names Qualcomm Glymur PCIe/USB power-domain handling and Samsung Exynos clock-provider dependency fixes.

**Documented facts from the merge message and patch:**
- Qualcomm Glymur PCIe/PCIe PHY GDSCs are shared with other masters, including domains enabled by boot firmware; the patch adds collapse-control register/mask metadata for voting.
- USB and USB PHY GDSCs change from OFF/ON to RET/ON to preserve configuration and fix host-controller resume.
- Exynos AudioSubsystem clock-provider probe propagates -EPROBE_DEFER from required input clocks.
- Exynos5 sub-CMU probe runtime-resumes before resource access and defers until required power-domain devices are registered.

**Observed code/diff behavior:** Qualcomm GDSC definitions gain collapse_ctrl/collapse_mask values; USB pwrsts changes to PWRSTS_RET_ON. Exynos probe checks supplier clocks for -EPROBE_DEFER and obtains power-domain platform devices before registering sub-CMU clocks.

**Engineering interpretation:** shared power-domain state belongs to provider/PM-domain ownership, not one leaf consumer. A clock-provider driver that accesses its registers must first ensure its own power domain is active. Firmware-described dependencies must propagate deferral rather than allowing partially initialized providers.

**Compatibility and risk:** these flags and register masks are SoC-specific. Backport only with the matching provider and board integration. Validate concurrent PCIe masters, USB host resume, domain retention, Exynos deferred-probe completion and register access after runtime resume. No hardware test is claimed by this repository lesson.

### Released v7.4-rc5 — PM pull

[Merge 2cf42c49089d](https://github.com/torvalds/linux/commit/2cf42c49089d09e6b2a1dc35186f15721fe18c9c) includes intel_pstate fixes. The diff introduces a dedicated mutex for power-control state updates, makes the lock contract explicit, serializes a no_turbo update against CPU online, and refreshes cpuinfo.max_freq when a CPU comes online. The maintainer pull message says this fixes a lockdep splat during system resume and stale frequency information after CPU hotplug.

**Engineering interpretation:** system-resume and CPU-hotplug are concurrent state transitions. Lock ordering and cached capability refresh are part of power-management correctness, even when the code is not a peripheral clock/regulator driver.

### Proposed/review — PM clock prepare-reference release

[PM: clk v2 cover letter](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07280.html), [patch 1/2](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07235.html), [patch 2/2](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07257.html) describe a proposed change to pm_clk. The cover letter says a prepare reference can propagate to parent clocks and keep an ancestor such as Qualcomm RPM XO active even while consumers are suspended. The proposal would release the prepare reference across runtime suspend for non-IRQ-safe devices while retaining atomic-safe behavior for IRQ-safe devices.

Rafael J. Wysocki's [review reply](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/08745.html) asks authors of related clock_ops.c fixes to inspect each other's changes and provide feedback. No merged commit or linux-next inclusion was found at the Lesson 18 checkpoint.

**Classification:** proposed/review, not released behavior. Do not write drivers assuming this change is present. The design issue is useful for review: clock reference lifetime, ancestor clock residency and callback context must be considered together.

### Provenance note

The merge messages and commit diffs were inspected through the torvalds/linux GitHub mirror; the PM pull thread and PM clock v2 review messages were inspected through public mailing-list archives. Line-level git blame was not available through the connected GitHub actions in this run. Facts, observed diff behavior and engineering interpretation are separated above.


---

## Follow-up mainline archaeology — PM-domain, LSM/SELinux and kvmalloc fixes (2026-12-01)

### Generic PM domain and device-link lifetime

[Commit e279833a5362](https://github.com/torvalds/linux/commit/e279833a5362089b65aa512299782fccfc66e1ea), merged through [pmdomain pull 1ec0c4729b0d](https://github.com/torvalds/linux/commit/1ec0c4729b0d5827e0f1049295333cd07d8bf968).

- **Documented fact:** the patch comment says pending device-link removals still reference genpd->dev.
- **Observed code:** genpd_free_data() calls device_link_wait_removal() before put_device(&genpd->dev); freed state arrays are cleared and state_count reset.
- **Engineering interpretation:** provider teardown must wait for asynchronous dependency-link cleanup before dropping the provider device reference. devres alone cannot prove device-link removal has completed.
- **Validation idea:** repeatedly add/remove consumer links while unbinding a genpd provider under KASAN/KCSAN and refcount debugging.

### MediaTek MT8183 audio power-domain initialization

[Commit 837951cb3655](https://github.com/torvalds/linux/commit/837951cb36555651c5693ba6302c76724fc68b3d).

- **Documented fact:** the source comment says firmware may leave the audio domain partially on, while genpd detects it as on even though it is not fully initialized; a real off/on cycle is required.
- **Observed code:** the MT8183 audio domain is marked MTK_SCPD_KEEP_DEFAULT_OFF.
- **Engineering interpretation:** firmware boot state is not necessarily equivalent to a fully initialized runtime-PM domain state. An apparently “on” domain can still require a controlled initialization cycle before audio clients use it.
- **Validation idea:** cold boot with the relevant firmware state, verify provider state detection, full off/on, clock readiness and actual audio stream operation. Do not infer the same sequence for another SoC.

### Rockchip power-on rollback

[Commit faa6cd23f626](https://github.com/torvalds/linux/commit/faa6cd23f6269990b09ec63849239aae5cdb238b).

- **Observed code:** if leaving idle mode fails during power-on, the provider calls a rollback helper that reasserts idle and uses the low-level power-off path while the PMU lock and transition resources are held. The comment explains that this avoids overwriting saved QoS state.
- **Engineering interpretation:** genpd power_on is a transaction. A failed intermediate stage must restore the prior state or leave a defined recoverable state; returning an error while hardware is partially on is not sufficient.
- **Validation idea:** inject failures at idle-request, power-control and QoS restore stages; verify state, QoS and subsequent retry.

### Qualcomm RPMhPD sync_state behavior

[Commit 89625a08484d](https://github.com/torvalds/linux/commit/89625a08484d9f671ad76c7ec7c345edad301885).

- **Observed code:** gfx and gmxc are exempted from the pre-sync_state maximum-corner clamp in rpmhpd_aggregate_corner().
- **Engineering interpretation:** provider synchronization can change how early votes are interpreted; domain-specific boot/firmware requirements may need explicit treatment.
- **Validation idea:** inspect early active/sleep corner requests before and after sync_state and verify GPU/GPU-memory performance and power behavior on the matching platform.

### kvmalloc interrupt-context guard

[Commit 693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790).

- **Documented fact:** the commit message says kvmalloc may call vmalloc even with GFP_ATOMIC, while vmalloc uses naked spinlocks and must not be entered if the caller already holds spinlocks usable in hard/soft IRQ context.
- **Observed code:** __kvmalloc_node_noprof() returns NULL before vmalloc fallback when irqs_disabled() or in_interrupt() is true.
- **Engineering interpretation:** GFP flags alone do not prove that a multi-path allocator is safe in a particular execution context. Follow the fallback call graph.
- **Validation idea:** audit kvmalloc call sites under IRQ-disabled/softirq context; exercise allocation failure and NULL handling under lockdep. Do not deliberately trigger unsafe vmalloc from a production IRQ.

### LSM copy-up credential cleanup

[Commit 6f459d73d653](https://github.com/torvalds/linux/commit/6f459d73d653ad8c9dd2051be19a4b8b0c279886).

- **Observed code:** security_inode_copy_up() releases credentials created by an earlier LSM hook if a later hook fails, and resets the output pointer to NULL.
- **Engineering interpretation:** stacked hook chains need transactional ownership: partial success must be unwound when a later policy module rejects the operation.

### SELinux XFRM and audit initialization

[Commit f3d1ce2b6ac3](https://github.com/torvalds/linux/commit/f3d1ce2b6ac3398b0fb33a58402f1ab20a95e0a9).

- **Observed code:** the XFRM context allocator rejects lengths that cannot fit ctx_len after adding the NUL terminator; network audit initialization sets sport/dport to zero before later population.
- **Engineering interpretation:** integer-width boundaries and deterministic initialization are security/audit correctness, not merely cleanup.


---

## Lesson 19 source archaeology — PCI core, Root Complex and recovery (2026-12-02)

### PCI v7.4 merge rationale

The [PCI v7.4 pull request](https://lkml.iu.edu/2610.2/14881.html) was merged by [17bb0e2f6c8043f70a693a5f3797471cbed354c8](https://github.com/torvalds/linux/commit/17bb0e2f6c8043f70a693a5f3797471cbed354c8). The merge message groups changes by enumeration, driver binding, AER/error handling, ASPM, power management, P2PDMA, endpoint framework, host-controller drivers and virtualization. This is documented maintainer context, not an inference from proprietary hardware.

### VMD posted-write/MSI ordering

[7307899e](https://github.com/torvalds/linux/commit/7307899e381cb0c16245793a4adde7491d73a2b3) documents Meteor Lake VMD erratum MTL016. The commit message explains the failing sequence: a child DMA completion write remains posted, VMD signals the child MSI, the VMD IRQ demultiplexer invokes the child handler before the completion entry is visible, and the block layer later recovers through timeout/poll. The chosen workaround reads the initiating child device's config space before dispatch. The commit reports that a VMD-local BAR read did not flush the child path; a child config read did. [2c88c2dc](https://github.com/torvalds/linux/commit/2c88c2dc18528489b403fe95741f5731e292f7ba) applies the same quirk to Arrow Lake ARL004.

- **Observed code:** VMD records a per-requester flush address when allocating the MSI descriptor; **vmd_irq()** performs a serialized **readw()** before **generic_handle_irq()** on affected device IDs.
- **Engineering interpretation:** the ordering proof must be made at the actual requester/path that issued the posted writes. Do not replace a documented ordering workaround with an arbitrary delay or a read that terminates upstream of the requester.
- **Scope:** only the named affected VMD IDs; not a general change to PCI MSI semantics.

### Qualcomm Root Port link-down containment

[967a73293ae5](https://github.com/torvalds/linux/commit/967a73293ae5f57af68e815942078e110c1f6d08) explains that downstream config/MMIO accesses after link-down may never complete and can cause a Completion Timeout AER storm.

- **Observed code:** the Qualcomm controller programs read/write outbound blocker ranges during supported IP revision post-init. The global IRQ thread enables the blocker on link-down. A per-controller mutex serializes blocker enable with Root Port reset/reinitialization.
- **Engineering interpretation:** the link-down handler must prevent new downstream transactions before recovery work tries to access the hierarchy. The exact register path is controller-specific.
- **Validation idea:** inject link-down while a reset/recovery path is active; verify the blocker is enabled before any downstream access and reprogrammed after controller reset.

### MPS saved-state mismatch

[581cf67cb6f6](https://github.com/torvalds/linux/commit/581cf67cb6f66eabc6bcd7f61dd64b2559270507) documents a mismatch between the live Device Control register and the saved PCIe capability state. A Root Port reset could restore a larger old MPS after a hot-added endpoint forced a smaller value.

- **Observed code:** **pcie_set_mps()** updates the saved Device Control copy after the live register update succeeds.
- **Engineering interpretation:** config-space state and the PCI core's saved restore image form one logical state. Updating only hardware registers is insufficient when later reset/resume paths restore cached state.
- **Validation idea:** hot-add an endpoint with smaller MPSS, trigger supported Root Port reset/AER recovery and verify both ends use a compatible MPS.

### P2PDMA provider teardown

[1b82c6657e95](https://github.com/torvalds/linux/commit/1b82c6657e957f598b6e19e045e0bbd5cb370083) waits for RCU readers before freeing P2PDMA state; the broader [P2PDMA merge 1ce77df1f9a5](https://github.com/torvalds/linux/commit/1ce77df1f9a500ada1a19ff3b191dbcef6b9056d) also corrects error unwinding and provider mapping lifecycle.

- **Observed code:** the provider pointer is cleared, RCU readers are synchronized and map/resource teardown is ordered to avoid freeing state still visible to readers/importers.
- **Engineering interpretation:** a PCI BAR-backed peer-memory provider must not disappear while another device still has a mapping or the PCI core still has readers of provider state.

### Provenance limits

The PCI pull request, selected commit messages and diffs, v7.4-rc5 PCI source and AER documentation were inspected. The connected GitHub actions did not expose line-level git blame; this archaeology uses merge messages, commit history, source and diffs. No proprietary hardware history is inferred.


---

## Lesson 20 — USB/xHCI disconnect, ring and power-lifetime archaeology

Source baseline for this lesson: Linux v7.4-rc5. The selected changes below are merged mainline and already part of the lesson baseline; they are not new merges after the 2026-12-02 00:14 IST checkpoint.

### xHCI disconnected TD giveback and EP0 cleanup

[6895dbdc19d9](https://github.com/torvalds/linux/commit/6895dbdc19d927a2872bd4f111e1911874d5dce4).

- **Documented fact:** the commit message describes HID devices that briefly disconnect while usbcore is still probing another interface. usbcore can resuscitate the same usb_device and EP0, so assuming every endpoint/URB disappears at disconnect is incorrect.
- **Observed code:** xHCI cancels/gives back TDs on disconnected endpoints, cleans EP0 for reuse and prevents new URBs on endpoints marked for drop.
- **Engineering interpretation:** controller-side endpoint state and usbcore device/interface lifetime are not identical. A port disconnect may be transient during enumeration; TD ownership must be resolved even when endpoint recovery is skipped.
- **Validation direction:** test root-port and hub-attached disconnect, multi-interface probe, EP0 reuse, repeated enumeration and callback giveback.

### Port status polling keeps internal link state synchronized

[bb261776d1a2](https://github.com/torvalds/linux/commit/bb261776d1a29768b8fd84eb4f42d99dafa29c93).

- **Documented fact:** the commit explains that multiple port changes can happen before the hub clears earlier change bits, while the hub driver still learns the current state by polling.
- **Observed code:** xhci_get_port_status() refreshes link_inactive/connected from PORTSC during polling when the port is not in reset.
- **Engineering interpretation:** interrupt delivery is not the only source of truth for a controller's software shadow state; polling must also maintain the state used by later endpoint-recovery decisions.
- **Validation direction:** force poll-only observation after reset/reconnect, then induce a STALL and check that a recovered port is not left in EP_DROP_PENDING.

### Endpoint resource accounting rollback

[3149e8b3237f](https://github.com/torvalds/linux/commit/3149e8b3237f58d4dd440fc64c45c93404c4b064).

- **Documented fact:** controllers with XHCI_EP_LIMIT_QUIRK reserve the default control endpoint before virtual-device allocation. Allocation failure can leave no virtual device for later cleanup.
- **Observed code:** the failure path decrements num_active_eps under xhci->lock before Disable Slot cleanup.
- **Engineering interpretation:** hardware slot cleanup and software resource-accounting rollback are separate obligations. A failed allocation must undo reservations made before the object existed.
- **Validation direction:** fault-inject virtual-device allocation failure and verify endpoint accounting returns to baseline.

### S4 bandwidth-state cleanup

[d1ec1859f3b8](https://github.com/torvalds/linux/commit/d1ec1859f3b8641e3e5c5953cc7dd8e63b54339f).

- **Documented fact:** an optimized S4 resume path retained root-hub periodic bandwidth tables while virtual devices and transaction-translator data were recreated.
- **Observed code:** xhci_rh_bw_cleanup() clears per-root-port and TT interval data; resume resets active endpoint accounting.
- **Engineering interpretation:** preserving selected software state across hibernation is safe only if every retained table is consistent with the recreated hardware/virtual-device state.
- **Validation direction:** repeated S4 with interrupt/isochronous endpoints and hubs/TTs; compare bandwidth admission and stream start.

### DWC3 ZynqMP reset/PHY/clock teardown order

[6c6508e742b4](https://github.com/torvalds/linux/commit/6c6508e742b47539224eb18cb23f7ed5d401dcb6).

- **Documented fact:** devres-only teardown would run after clocks were gated, while the reset/PHY cleanup requires the clocks to remain available; device_shutdown() does not perform devres_release_all().
- **Observed code:** a devm action is registered after initialization and explicitly released before clock disable on probe error/remove/shutdown; the reset sequence is guarded by the PHY-initialization condition.
- **Engineering interpretation:** devres guarantees cleanup invocation and reverse acquisition order, but hardware dependencies may require explicit early release. Managed cleanup is not a substitute for a power-sequencing design.
- **Validation direction:** inject failures after PHY/reset setup, exercise remove and shutdown, and verify reset assertion occurs before clock gating on the named SoC.

### Proposed xHCI command-timeout handling

[November 4, 2026 review thread](https://lore-kernel.gnuweeb.org/linux-usb/20261104105003.3ca4a3ac.michal.pecio@gmail.com/T/).

- **Documented fact:** the proposal describes command-ring abort converting timed-out commands into No-Op TRBs. Reset Endpoint and Set TR Dequeue timeouts could leave cancelled TDs unreturned, blocking usb_kill_urb() during unbind.
- **Review evidence:** maintainer discussion considered a broader controller-halt policy for most command timeouts, while noting that the narrow patch was not urgent and might be handled for 7.5. The author agreed to drop the narrow patch in favor of a broader approach.
- **Classification:** proposed/review, not merged in v7.4-rc5. A QEMU/KVM fault-injection reproducer is submitter-reported; a separate USB Audio disconnect hang was not proven to follow the same command-timeout path.
- **Engineering interpretation:** URB cancellation is only complete when the HCD can prove TD/endpoint/controller ownership has been resolved. Do not free driver buffers because a disconnect callback merely started.
- **Validation direction:** inject Stop/Reset Endpoint and Set TR Dequeue timeouts, capture command/event ring tracepoints, task stacks and URB giveback, then test controller recovery and repeated unbind.

### Provenance and validation limits

The USB/Thunderbolt pull message, selected merged commit messages/diffs, v7.4-rc5 usbcore/HCD/hub/xHCI source and the xHCI timeout review thread were inspected. The connected GitHub actions did not expose line-level git blame, so this archaeology uses merge messages, source and diffs. Lesson 20's local model and compile-only module do not validate a physical USB controller, usbmon path, USB Audio stream, runtime PM or S4.


## I2C source archaeology case studies (Lesson 21)

### Dynamic transfer timeout: core helper and Qualcomm GENI use

- **Commits:** [core helper 6d49edd9](https://github.com/torvalds/linux/commit/6d49edd9a348b2d6549dac420152d30aeb970953), [GENI integration 02d9f7b8](https://github.com/torvalds/linux/commit/02d9f7b8324d3a09b01c9a4c0ab0e6846e6691dc).
- **Documented/commit evidence:** transfer time depends on message bytes and bus frequency; the controller adds a safety factor and minimum floor for stretching/faulty targets.
- **Observed code:** the helper updates adapter timeout when CONFIG_I2C_DYNAMIC_TIMEOUT is enabled; GENI calls it for FIFO, SE-DMA and GPI paths.
- **Engineering interpretation:** a timeout is part of the hardware/protocol contract, not merely a global constant. User-configured timeout and config-disabled behavior must be preserved.
- **Validation:** test short/long transfers, low bus frequency, stretching, arbitration retry, zero frequency and stuck-SCL injection.

### Per-channel DMA mapping device: i.MX LPI2C

- **Commit:** [4906001042f8](https://github.com/torvalds/linux/commit/4906001042f89cc98f3b310254ab48a16132b17e).
- **Observed code change:** map/unmap uses dmaengine_get_dma_device(chan), preserving a per-channel DMA/IOMMU device rather than assuming the provider's device is the mapping device.
- **Engineering interpretation:** channel identity, IOMMU domain and DMA mapping lifetime are one contract. A mapping through the wrong device can produce an IOVA that the channel cannot translate.
- **Validation:** inspect stream ID/domain, map/unmap pairing, IOMMU on/off, RX/TX, transfer timeout and channel teardown.

### Clock stretching: Qualcomm CCI and GMSL remote camera path

- **Commit:** [0265dfc5d2a8](https://github.com/torvalds/linux/commit/0265dfc5d2a8de303561ced996c46b38f95cb4ef).
- **Documented rationale:** a serializer/deserializer can ACK locally and hold SCL while a remote sensor transaction completes.
- **Observed code:** CCI enables clock stretching for the documented controller path.
- **Engineering interpretation:** remote-bridge latency is visible at the I2C electrical interface. A controller's timing/timeout must reflect actual topology.
- **Validation:** correlate controller trace and logic analyzer at both local and remote sides; test reads/writes, link loss and timeout recovery.

### Proposed resource-lifetime reviews

- **Rockchip polling shutdown:** [review thread](https://lore-kernel.gnuweeb.org/linux-i2c/20261127-rk3x-atomic-transfer-fix-v1-1-076c94c07241%40collabora.com/). Proposed disable_irq_nosync() avoids waiting for another CPU in a shutdown polling path. Reviewed-by is visible, but this is not merged. Do not reuse in ordinary remove without synchronizing in-flight handlers.
- **R-Car DMA cleanup:** [review thread](https://lore-kernel.gnuweeb.org/linux-i2c/rc-b1-20261110-vc-182-eee62ef398fd%40gmail.com/). Late adapter-registration failure can expose lazy DMA-channel lifetime, but the reviewer questions whether the described pre-Gen3 case supports DMA. Keep the scenario unresolved pending hardware/DT evidence.
- **IMG-SCB runtime-PM cleanup:** [proposal](https://lore-kernel.gnuweeb.org/linux-i2c/20261126140522.3991135-1-congnt264%40gmail.com/). Proposal addresses a clock left enabled if adapter registration fails after autosuspend reference release. Not merged in the inspected baseline.

### Evidence classification

- **Documented fact:** NXP UM10204 electrical/timing rules and Linux v7.4-rc5 I2C documentation.
- **Observed code:** v7.4-rc5 i2c-core transfer lock/quirk/suspend/retry path, SMBus native-or-emulated dispatch and controller callbacks.
- **Maintainer/commit evidence:** v7.4 I2C pull descriptions, commit messages/diffs and the cited mailing-list reviews.
- **Engineering interpretation:** a successful client probe or one ACK does not prove repeated-START, stretch, recovery, DMA ownership or remove correctness.
- **Limitation:** connected GitHub actions did not expose line-level git blame. Commit history, merge messages, source and review threads were used; no proprietary controller history is inferred.


## SPI source archaeology case studies (Lesson 22)

### SPI public DMAengine API and per-channel IOMMU mapping

- **Commits:** [public DMAengine wrapper 2d57d6fd](https://github.com/torvalds/linux/commit/2d57d6fd1f569d350ab8c7fcae05dd455d9ae535), [SPI mapping-device conversion 853de617](https://github.com/torvalds/linux/commit/853de617c4a6), [SPI core mapping selection cb5a159](https://github.com/torvalds/linux/commit/cb5a15943d7d9c78cc5bef86ee080010c1029c70).
- **Documented rationale:** DMA consumers should call public wrappers rather than provider-private device ops. A DMA channel may have a per-channel IOMMU DMA device; chan->device->dev is not necessarily the mapping device.
- **Observed code:** v7.4-rc5 SPI core chooses dmaengine_get_dma_device(chan) for TX/RX channels, records both devices before attempting mapping, and unwinds successful maps with the same devices. SPI-MEM has matching controller-side map/unmap helpers.
- **Engineering interpretation:** DMA channel identity is part of the mapping contract. A correct IOVA is tied to the correct channel/device/domain, not just to the provider IP block.
- **Validation:** TX-only, RX-only, full-duplex, chan_dma_dev enabled, partial TX/RX mapping failure, map/unmap counts and IOMMU fault injection.

### Runtime-PM error accounting

- **Merge:** [SPI v7.4-rc3 fixes fdcd45bc](https://github.com/torvalds/linux/commit/fdcd45bc9cfee488b92efc4b7f43d6865ec82770); core fix [bb5caf7a](https://github.com/torvalds/linux/commit/bb5caf7a2e0b2dae8e8905d32fc376703eabcfc4).
- **Documented rationale:** the maintainer pull says transfer failure could cause a runtime-PM usage-count imbalance observed on actual systems.
- **Observed code:** the SPI message pump obtains PM before preparing hardware/message and has multiple failure exits. The fix makes the queue/caller own the matching put rather than double-decrementing on one error path.
- **Engineering interpretation:** PM accounting must be reviewed across the whole message state machine, not locally in one controller callback.
- **Validation:** inject failure at PM-get, prepare-transfer, prepare-message, DMA-map and transfer completion; assert usage count and clock state return to baseline.

### Qualcomm GENI sub-byte transfer packing

- **Commit:** [5bb070e3f968](https://github.com/torvalds/linux/commit/5bb070e3f968b58901b5899b6a8970042ecf2882); merged by [SPI rc4 pull 946d9ed1](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1).
- **Documented rationale:** the commit records an IQ-9075 EVK four-bit loopback timeout reproduced with spidev_test. The driver counted two 4-bit protocol words per byte although Linux SPI buffer storage uses one byte per sub-byte word.
- **Observed code:** packing-vector count, FIFO accounting, DMA selection and transfer length are derived from byte-sized storage slots for sub-byte words; the last RX word's padding and leftover FIFO entries are handled.
- **Engineering interpretation:** protocol bits, memory bytes, FIFO packing and DMA length are four separate units and must be converted explicitly.
- **Validation:** 4/5/7-bit words, odd/even transfer lengths, PIO/DMA, FIFO tail, loopback and CS waveform.

### Cadence QSPI completion/start race and SPI v7.4 performance

- **Fix:** [Cadence QSPI DMA completion/start race](https://github.com/torvalds/linux/commit/059518f775baecc9803fc97787bd0b17558f8047), included in [SPI rc1 merge c1c70a8431be](https://github.com/torvalds/linux/commit/c1c70a8431be6df4ada55ed4930ea9bac9baab48).
- **Documented rationale:** the maintainer pull describes the need to avoid a new transfer racing the completion of the prior DMA operation.
- **Observed code/history:** the rc1 fixes also address zero-length SG entries on 64-KiB-page systems and descriptor-ring exhaustion; the v7.4 main pull records interrupt-efficiency work in DesignWare and Tegra210 QSPI.
- **Engineering interpretation:** performance changes in queue/IRQ handling must preserve descriptor completion and CS/message order.
- **Validation:** stress back-to-back transfers, inject delayed DMA completion, ring wrap/exhaustion, test 64-KiB pages and compare throughput/latency with waveform captures.

### Controller deregistration and resource lifetime

- **Review history:** [Johan Hovold's SPI controller deregistration series](https://lkml.iu.edu/hypermail/linux/kernel/2604.1/02833.html).
- **Documented rationale:** clocks, DMA and IRQs must not be disabled while the controller and its child devices are still registered; children may need to perform I/O during remove/shutdown.
- **Engineering interpretation:** devres simplifies release ownership but does not automatically make the order of child unregister, queue drain, DMA termination and clock-off safe.
- **Validation:** repeated bind/unbind, child shutdown command, active async message, timeout during remove and late probe failure.

### Evidence classification and limits

- **Documented fact:** Linux v7.4-rc5 SPI API/docs define message atomicity, controller/client roles and SPI-MEM.
- **Observed code:** drivers/spi/spi.c handles message CS/delay sequencing and DMA mapping; drivers/spi/spi-mem.c attempts native mem_ops then generic-message fallback.
- **Maintainer evidence:** v7.4 SPI pull, rc1/rc3/rc4 fixes and review threads above.
- **Engineering interpretation:** one successful spi_sync() does not prove target electrical timing, application-level status, DMA coherency or safe controller teardown.
- **Limitations:** line-level git blame was not exposed by the connected GitHub action. Commit diffs, merge messages, source at v7.4-rc5 and review discussions were inspected; no proprietary controller history is inferred.


## I3C DAA, IBI, HCI and hub source archaeology

### I3C v7.4 pull and maintainer rationale

- **Merge:** [I3C v7.4 merge 3ad1536d](https://github.com/torvalds/linux/commit/3ad1536d831a104b4134924d418b072b3f175e81). Alexandre Belloni's merge message says the pull adds I3C hub core APIs, restricts HDR modes to the bus and Target capabilities, fixes ACPI target enumeration on multi-instance controllers, allocates the IBI workqueue with WQ_HIGHPRI, adds Synaptics SL2610 DesignWare support and adds HDR-DDR support/cleanup in MIPI I3C HCI. This is a merged mainline baseline in v7.4-rc5, not a post-2026-12-02 14:11 merge.
- **Hub API:** [9d60a0ea](https://github.com/torvalds/linux/commit/9d60a0eafae188d2189f03501681f7c8f9503404). Documented motivation: a hub must reserve/query parent address slots, forward CCCs/private transfers, register virtual controllers using each downstream port's firmware node and serialize virtual/parent bus operations. The patch exports bus normal-use and maintenance lock helpers, CCC helpers, address-slot helpers and fwnode-aware master registration.
- **HDR intersection:** [b968be9e](https://github.com/torvalds/linux/commit/b968be9e719302c6d74beb16224e9d956d26433d). Documented motivation: controller hdr_cap alone can advertise HDR on a mixed-slow/limited bus or for a Target that does not support the mode. The fix intersects controller capability, bus-mode allowance and Target GETHDRCAP/BCR capability and uses the same helper for reporting and transfer validation.
- **HCI suspend:** [9796ccba](https://github.com/torvalds/linux/commit/9796ccba1254f6bd3b7e6b650ad28ffc56daf6e9). Documented rationale: HCI v1.1 section 6.1.2 requires RUN/STOP to clear and the ring to actually stop before ENABLE is cleared. The old code changed ring registers without the HCI lock and synchronized IRQ only after teardown. The fix locks, clears RUN/STOP, polls RING_STATUS_RUNNING, synchronizes IRQ, drains remaining IBI ring entries, then disables interrupt signals and ring ENABLE.
- **HCI short read:** [b1a25e8e](https://github.com/torvalds/linux/commit/b1a25e8e143ef880450e6399fb0733b66a1c29f0). Documented hardware behavior: the controller writes full DWORDs; a read length not divisible by four can overwrite up to three bytes beyond the destination. The old bounce-buffer condition depended on IOMMU presence even though the overrun is a controller property. The fix applies bounce handling regardless of IOMMU and includes a stable tag.
- **IBI free/PM:** [1570265b](https://github.com/torvalds/linux/commit/1570265b225757e3684a7c13c36915823f62675d). Documented lifetime issue: free_ibi() may be called without a preceding successful disable_ibi() and without runtime PM resumed (including resume failure/re-enumeration paths). The fix removes the device from the IBI lookup table under the controller lock rather than touching powered-off hardware.
- **MCTP lock error path:** [750eb5ab](https://github.com/torvalds/linux/commit/750eb5ab457e62e221a9c8521e2274f14c85b387). Documented analyzer finding: netdev_alloc_skb() can fail before mi->lock is acquired, so a shared error label must not unconditionally unlock it. The fix returns -ENOMEM directly; the commit credits Clang thread-safety analysis.

### Observed code behavior in Linux v7.4-rc5

- drivers/i3c/master.c parses firmware-described devices/LVRs, selects bus mode, creates Hot-Join/device-registration work, initializes the controller, resets stale dynamic addresses, disables relevant events, reserves/preassigns addresses, invokes DAA and registers I3C children plus the I2C adapter.
- i3c_master_do_daa_ext() obtains runtime PM, takes the bus maintenance lock, checks shutdown, invokes the controller do_daa callback, reconciles address slots and queues registration work.
- i3c_device_request_ibi()/enable_ibi()/disable_ibi()/free_ibi() manage a bounded slot pool and per-device IBI state; pending IBI work is part of the lifetime contract.
- MIPI I3C HCI uses command/response and transfer rings plus IBI status/data rings. The ring suspend path must coordinate the HCI lock, RUNNING status, IRQ state and pending IBI entries.
- drivers/i3c/hub.c represents downstream ports as virtual controllers. The parent bus address space and parent/child lock nesting are explicit; generic hub core support does not prove every vendor hub has a complete in-tree device driver.

### Target mode: proposal versus mainline

The [I3C target-mode v9 series dated 2024-03-08](https://lkml.iu.edu/2403.1/00775.html) proposed target-controller and target-function libraries, configfs binding and TTY-over-I3C. The series adds include/linux/i3c/target.h in its patch set, but that header is absent from the pinned v7.4-rc5 tree. The mainline peripheral/client API (struct i3c_driver/struct i3c_device) is not the same as a local controller operating in Target mode.

### Engineering interpretation and validation

- A dynamic address is bus state, not immutable identity. PID is the persistent discovery identifier; drivers must tolerate reset/re-enumeration and address changes.
- IBI slots are bounded resources. Callback time, slot count, maximum payload and suspend/wakeup behavior must be designed together.
- Controller DMA transfer-width quirks remain relevant with IOMMU disabled. A bounce buffer can be required for memory-safety reasons unrelated to translation.
- Controller removal is a multi-owner lifetime problem: bus work, IBI callbacks, IRQs, HCI rings, DMA and runtime PM must be synchronized before memory or power resources disappear.
- The companion userspace model passed 28 checks, six repeated runs, ASan/UBSan and GCC -fanalyzer. It is not a wire-level model or kernel/hardware validation.
- GitHub connector exposed source files, commit history and diffs but not a line-level git-blame action. Merge messages, exact commit diffs, pinned v7.4-rc5 source and the target-mode lore thread were inspected. No proprietary controller history is inferred.


## Current case study: ALSA PCM concurrency, ASoC resource ownership and DSP input validation

### Linked-substream lock ordering — merged mainline

[bedefcbb8a082](https://github.com/torvalds/linux/commit/bedefcbb8a0827e2758d6fc4a0601756eba7c248) documents an ABBA deadlock in snd_pcm_action_nonatomic(): CPU0 could hold A's buffer mutex and then request B's while CPU1 held B and requested A. The fix changes group processing so each member's buffer mutex is acquired in a consistent traversal while the link-group read semaphore stabilizes membership.

- **Documented fact:** the commit message gives the two-CPU lock interleaving and the new acquisition strategy.
- **Observed code:** v7.4-rc5 pcm_native.c uses the group read semaphore and per-member buffer-access locking.
- **Engineering interpretation:** a group operation needs one global lock order even when each individual substream path is correct.

### PCM buffer-access gate — merged mainline

[943f1b0dff8a](https://github.com/torvalds/linux/commit/943f1b0dff8afb8e88dae7cd011e3f0fa765675a) explains how a concurrent hw_params could change runtime channel metadata while a read/write ioctl still uses the previous layout.

- **Documented fact:** the commit identifies a possible out-of-bounds access due to inconsistent runtime channel metadata.
- **Observed code:** the v7.4-rc5 PCM native path acquires the buffer-access gate around the affected buffer operations.
- **Engineering interpretation:** hw_params/hw_free are object-layout transitions and must be serialized against every reader of that layout, not only the obvious PCM copy path.

### ASRC/EASRC ownership and bounds — merged mainline

[6b3f779dcac4](https://github.com/torvalds/linux/commit/6b3f779dcac4ea16e232019b68650395ad55f5a2) fixes FIFO-drain byte accounting. [f50dfefe6d4d](https://github.com/torvalds/linux/commit/f50dfefe6d4dd8cf5e826353de21228b9f073e68) makes EASRC context ownership safe across repeated hw_params. The full [FSL review thread](https://lore-kernel.gnuweeb.org/linux-sound/20261116093751.138455-1-stefan.ghetu%40nxp.com/T/) describes stale pair entries, cross-stream release, DMA leaks/double releases and reported i.MX8MP/i.MX8QM validation.

- **Documented fact:** repeated hw_params and failed hw_params followed by hw_free are explicit reproducer conditions in the patch series.
- **Observed code:** the fixes release/update owned contexts and bound output FIFO writes using byte counts for all frames drained.
- **Engineering interpretation:** resource ownership should be attached to a PCM substream/runtime, and cleanup should be idempotent for every partial-failure edge.

### SOF enum validation — merged mainline

[3092b9e481fe](https://github.com/torvalds/linux/commit/3092b9e481fedc413bf7acda9edc04b0bd8cb28a) rejects enum indexes beyond the advertised item count before forwarding the control to DSP IPC. The [review thread](https://lkml.iu.edu/hypermail/linux/kernel/2611.2/08773.html) records the mixer-test invalid-write scenario.

- **Documented fact:** userspace could send an enum value beyond the final item and the IPC operation previously forwarded it.
- **Observed code:** the v7.4-rc5 SOF control path checks the upper bound.
- **Engineering interpretation:** firmware IPC is a trust boundary; validate every control value and buffer length before sending a command.

### Evidence classification

These are merged mainline baseline fixes in the v7.4-rc5 sound pull, not new changes discovered after the 2026-12-02 15:16 IST checkpoint. The pull is [16a4afe366a2](https://github.com/torvalds/linux/commit/16a4afe366a22507ccb7b3302f956e6404aeb4b6), with Takashi Iwai's [maintainer pull request](https://lkml.iu.edu/2611.3/11873.html). Do not describe the proposed or historical target changes from other subsystems as part of this merged baseline.

## Lesson 25 source archaeology — SoundWire enumeration, bandwidth, bank switching and PM (2026-12-02)

### Pinned implementation baseline

Lesson 25 inspected Linux v7.4-rc5:
- [SoundWire summary](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/summary.rst)
- [Stream lifecycle](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/stream.rst)
- [Locking/error handling](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/locking.rst) and [error_handling.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/error_handling.rst)
- [bus.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/bus.c), [stream.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/stream.c), [generic_bandwidth_allocation.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/generic_bandwidth_allocation.c), [intel.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/intel.c) and [cadence_master.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/cadence_master.c).

### Merged mainline: Qualcomm IRQ/clock-gating ordering

[Commit 6c067677](https://github.com/torvalds/linux/commit/6c067677192f054bbfa815caf04f536bb8dcdee2), included by [merge 81403a0a](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a), disables the Qualcomm SoundWire controller IRQ before hclk is gated and re-enables it after the clock is restored.

- **Documented fact:** the ClockStopNow broadcast completion can be signaled before the threaded IRQ has finished clearing/re-reading status. On affected x1e80100/glymur designs, hclk is also the SoundWire clock. The next clock-stop exit could show bus clash, parity or AUTO_ENUM_FAILED and leave one speaker side detached.
- **Observed code change:** disable_irq() is ordered before clk_disable_unprepare(); enable_irq() is after clk_prepare_enable().
- **Engineering interpretation:** interrupt completion and register-access completion are distinct lifetime/ordering events. A clock gate must not invalidate registers still touched by the threaded handler.
- **Compatibility/backport:** the patch has a Fixes tag for runtime-PM support; check stable branch status independently before claiming a stable backport.
- **Validation evidence:** maintainer merge message and commit record are available in the [v7.4 SoundWire fixes pull](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13224.html).

### Proposed/review: multi-link bandwidth rollback

[November 12 v3 series](https://lore-kernel.gnuweeb.org/lkml/20261112141905.1372770-1-yung-chuan.liao@linux.intel.com/T/) is not part of the v7.4-rc5 baseline.

- **Documented fact:** the series describes bandwidth leakage when multi-link aggregation fails, lane accounting stored outside the bus-parameter snapshot, allocator selection against an already-running runtime, and re-prepare of a DEPREPARED stream being omitted from grouping.
- **Observed proposed changes:** move lane_used_bandwidth into sdw_bus_params; pass prepare/deprepare context to compute_params; select the runtime for the stream being prepared; include the current stream on re-prepare; snapshot each link; restore software state and clear stale lane assignments on rollback; preserve curr_bank/next_bank if a bank may already have switched.
- **Call path:** sdw_prepare_stream() -> _sdw_prepare_stream() -> compute_params() -> sdw_compute_bus_params()/lane selection -> port transport calculation -> sdw_program_params() -> do_bank_switch().
- **Hardware impact:** a failed second-link prepare can otherwise leave the first link's software lane/bandwidth state inconsistent, causing later unrelated streams to fail admission or port computation.
- **Compatibility/backport:** the series changes internal callback signatures and structure fields and carries Fixes/Cc stable tags. It must be applied/tested as a coherent series; do not cherry-pick only the final rollback patch.
- **Review/test evidence:** the thread includes Reviewed-by tags and a Tested-by for 40 multi-link start/stop cycles plus pcm-test 24 pass/0 fail on one Dell Latitude 9420, but the exact aggregation-failure path was not hit. This is author/reporter test evidence, not mainline CI.

### Proposed/review: asynchronous SoundWire system PM

[November 27 asynchronous suspend/resume series](https://lore-kernel.gnuweeb.org/linux-sound/20261127150101.48880-1-pmenzel@molgen.mpg.de/) reports a reduction in one Intel laptop's measured resume callback span from 28.9 ms to 17.1 ms across five s2idle measurements.

- **Documented fact:** manager/link and Peripheral callbacks were marked for asynchronous PM; the report includes 50 s2idle cycles with playback/capture on one Dell XPS 9315, but AMD/Qualcomm and other codec drivers were not tested.
- **Review concern:** SoundWire control messages remain serialized by msg_lock, and BPT firmware transfers may not benefit from parallel Peripheral resume. Richard Fitzgerald's review identifies a possible cross-link SYNC arm/SYNCGO race in the Intel SHIM sequence; Pierre-Louis Bossart recommends protecting the arm-to-CONFIG_UPDATE sequence with a shared lock or otherwise proving the hardware ordering.
- **Regression path:** an unarmed CONFIG_UPDATE may prevent an Intel link from starting during resume, leaving runtime PM disabled and codecs on that link timing out until rebind.
- **Engineering interpretation:** asynchronous PM only improves the critical path if device dependencies, shared-register synchronization and serial bus operations are modeled correctly. Measure the full resume path and stress multiple links/Peripherals on the same link.

### Proposed/review: Qualcomm frame-generator stop before clock gating

[November 29 proposal](https://lkml.iu.edu/2611.3/15065.html) is based on the merged IRQ-gating fix, but addresses a different race on a reported ThinkPad T14s Gen 7 with a v3.1.0 controller and two WSA884x amplifiers.

- **Documented fact:** the submitter reports the frame generator still enabled when sdw_bus_clk_stop() returned in 13 of 40 runtime suspends. The proposal adds a short delay and polls frame-generator-disabled status before hclk is gated. It reports 34/120 silent starts before and none after on that platform; a different Gen 6 controller did not reproduce the same failure.
- **Classification:** proposed/review, not merged. The author notes multi-master mode and several controller versions were not tested.
- **Engineering interpretation:** the earlier IRQ race fix does not prove the physical frame generator has stopped. Completion, IRQ draining and hardware quiescence are separate conditions.

### Maintainer tree queue: SDCA port constraints

Mark Brown [applied the SDCA port-constraint series to sound.git for-7.5](https://lkml.iu.edu/hypermail/linux/kernel/2611.1/08899.html). The change intersects SDCA Input/Output Terminal constraints with the selected SoundWire port capabilities so the DAI does not advertise configurations the port cannot carry. This is maintainer-tree queue status, not mainline v7.4-rc5 functionality; Mark's message said linux-next integration would normally follow later and could still be dropped/reverted.

### Provenance and access limits

The connected GitHub interface provided pinned source files, commit searches, commit messages and merge metadata; lore provided the review threads. It does not expose line-level git blame in this workflow, and direct linux-next object browsing returned HTTP 403. Therefore no local git log/blame execution or individual next-20261202 commit inspection is claimed. No proprietary hardware history is inferred.

