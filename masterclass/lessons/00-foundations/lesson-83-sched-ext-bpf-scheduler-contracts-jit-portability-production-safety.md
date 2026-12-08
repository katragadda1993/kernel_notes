# Lesson 83 — sched_ext, BPF Scheduler Contracts, JIT Portability and Production Safety

**Level:** Advanced / staff engineer  
**Estimated study time:** 150–180 minutes  
**Source baseline:** Linux **v7.4-rc6**, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364).  
**Status:** Labs are instructions. No scheduler was loaded, no kernel was built and no latency/throughput result is claimed.

## 1. Learning objectives

By the end, you should be able to:

1. Explain sched_ext's position in the scheduler class hierarchy and the contract between core scheduler and BPF struct_ops callbacks.
2. Trace wakeup, CPU selection, enqueue, dispatch, running/stopping and scheduler exit without assuming callbacks form a simple linear sequence.
3. Distinguish local/global dispatch queues, direct dispatch and userspace-mediated scheduling.
4. Explain verifier/JIT capability constraints, callback context restrictions and why sched_ext APIs are not a stable userspace ABI.
5. Design safe experiments with fallback, bounded workload scope, observability and a tested recovery path.
6. Relate CPU scheduling to device completion, IRQ affinity, DMA ownership, audio periods, DSP IPC and PCIe/NVMe queue locality.

## 2. Why sched_ext exists

Traditional Linux scheduling policy lives in scheduler classes and core scheduling code. Different workloads may want different placement and fairness strategies, but shipping every policy as a permanent in-kernel class would increase core complexity and maintenance cost.

sched_ext provides an extensible scheduler class whose policy is supplied by BPF programs implementing `struct sched_ext_ops`. The core retains responsibility for scheduler integrity and can abort the BPF scheduler and return tasks to the fair scheduler when an error or stalled runnable task is detected.

**Documented contract:** sched_ext can be enabled/disabled dynamically; an error, runnable-task stall or the documented SysRq fallback returns tasks to the fair class. Its callback/kfunc API is explicitly not a stable ABI.

**Engineering interpretation:** sched_ext is a controlled policy experimentation interface, not permission to bypass scheduler invariants or a shortcut for hard real-time guarantees.

Historical source archaeology should start with the original sched_ext merge and follow later fixes in the same subsystem. This lesson's implementation baseline is v7.4-rc6; do not infer proprietary platform motivation.

## 3. Architecture and data flow

```text
wakeup / fork / exec / policy change
              |
              v
       scheduler core
              |
       sched_ext class
              |
     select_cpu() [optional]
       |             |
 direct local DSQ   enqueue()
                       |
                  custom DSQ
                       |
                dispatch() callback
                       |
                local DSQ / CPU
                       |
                 context switch
                       |
             running() / stopping()
```

The BPF scheduler chooses policy and manages dispatch queues; the core scheduler owns task state, CPU validity, preemption, migration constraints, scheduler-class ordering and fallback.

A useful mental model is **policy under a kernel-enforced contract**. A BPF scheduler does not own arbitrary `task_struct` state and must not treat its callback stream as an unconstrained application event loop.

## 4. Callback and dispatch walkthrough

The exact callback semantics are documented in the pinned sched_ext documentation and headers. Important callbacks include:

- `select_cpu(p, prev_cpu, wake_flags)`: choose a candidate CPU on wakeup. A scheduler may use `scx_bpf_select_cpu_dfl()`; if the helper indicates direct dispatch, a task can be inserted into a local DSQ and skip the ordinary enqueue path.
- `enqueue(p, enq_flags)`: place a task into a dispatch queue, often with `scx_bpf_dsq_insert()`.
- `dispatch(cpu, prev_cpu)`: move queued work toward a CPU's local DSQ when needed.
- `running(p)` / `stopping(p, runnable)`: observe execution-session transitions. They are not equivalent to every hardware context switch under all proxy-execution semantics.
- `dequeue(p, flags)`, `quiescent(p, flags)`, property callbacks and task lifecycle callbacks: reflect state transitions and changes in scheduler custody.
- `init()` / `exit(info)`: initialize and report scheduler lifetime.

**Do not assume every task visits every callback.** Direct dispatch can bypass callbacks that would otherwise occur. Property changes and migration can cause additional transitions; dispatch can be retried after races. Review the precise contract in the release-pinned docs before relying on a callback for accounting.

### DSQ design

- `SCX_DSQ_LOCAL`: CPU-local dispatch path; can reduce coordination and dispatch latency.
- `SCX_DSQ_GLOBAL`: shared queue; simplifies global ordering/policy but can introduce contention and cacheline traffic.
- Custom DSQs: allow policy-specific grouping/order, at the cost of more state and correctness obligations.

A global FIFO is an excellent teaching baseline, not necessarily a good production design. Per-CPU queues improve locality but can strand work or create imbalance; a central queue can simplify fairness but become a bottleneck.

## 5. JIT, verifier and architecture constraints

A scheduler is executable BPF, but sched_ext also depends on struct_ops registration, BTF metadata, permitted kfuncs, verifier support and architecture-specific JIT properties.

The v7.4-rc6 sched_ext fixes already in the recorded upstream baseline include handling schedulers that require private stacks on JITs that cannot provide them, and restrictions on unsafe task movement from certain callback contexts. These are reminders that “BPF JIT enabled” is not a complete capability statement.

Preflight independently:
- `CONFIG_BPF`, `CONFIG_BPF_SYSCALL`, `CONFIG_BPF_JIT`, `CONFIG_DEBUG_INFO_BTF`, `CONFIG_SCHED_CLASS_EXT`;
- target architecture, JIT implementation and required stack/calling-convention support;
- BTF and struct_ops layout;
- helper/kfunc availability and callback context;
- scheduler policy and privilege restrictions;
- CPU topology/hotplug and workload recovery behavior.

Do not assume a scheduler object built against one kernel can be loaded on another merely because CO-RE handles selected type relocations. sched_ext's own callback/kfunc contract is explicitly unstable.

## 6. Safe enable/disable and failure-first reasoning

A production experiment must define:
1. Who can load and enable the scheduler?
2. Which tasks are switched (all fair tasks or only tasks explicitly using `SCHED_EXT`)?
3. What proves the scheduler is making progress?
4. How is a runnable-task stall detected?
5. How does the operator force fallback if userspace management is unavailable?
6. What state survives scheduler abort and what is reinitialized?
7. How are metrics collected without adding contention to scheduler callbacks?

The upstream documentation describes dynamic switching and fallback. Do not treat a successful load as proof that the policy is safe. Start in a disposable VM, preserve console/SysRq access and test fallback before enabling a broad workload.

## 7. Two viable scheduler designs

| Design | Benefits | Costs / risks |
|---|---|---|
| Global FIFO DSQ | Simple ordering, easy to reason about, small policy state | Shared contention, weaker NUMA/cache locality, head-of-line effects |
| Per-CPU local queues with balancing | Locality, lower shared-queue pressure, topology-aware placement | Imbalance, migration complexity, CPU-hotplug races, harder fairness accounting |

A hybrid design can place waking tasks locally and use bounded periodic balancing. It must still account for affinity, migration-disabled tasks, CPU offline transitions and starvation. The apparently simpler “always dispatch to CPU0” design is useful as a test fixture, not a general solution.

## 8. Hardware and SoC integration

### Audio / DMIC / SoundWire

A capture pipeline may involve SoundWire controller IRQ, DMA completion, ALSA period callback, DSP mailbox/RPMsg and a userspace consumer. Scheduler delay can affect the consumer and threaded work, but changing CPU scheduling cannot repair a missed hardware DMA descriptor or firmware protocol error.

Measure separately:
- device IRQ to threaded handler;
- DMA completion to ALSA period notification;
- runnable-to-running delay for the audio/DSP task;
- firmware response latency;
- userspace wakeup and consumption delay.

Do not move hard IRQ work into BPF scheduler callbacks. Keep the audio driver's period and DMA ownership contracts unchanged.

### PCIe / NVMe

MSI-X vector affinity, blk-mq hardware queue mapping, completion CPU and application CPU placement interact. Locality can reduce cache and NUMA traffic, but aggressive pinning can overload a CPU or break after hotplug. Keep IOMMU/DMA ownership independent from scheduler placement.

### Firmware IPC

A mailbox interrupt may wake a worker that completes an RPMsg request. If firmware resets, stale completions need generation checks; sched_ext placement must not be used as a substitute for request lifetime, timeout or reset synchronization.

## 9. Runnable labs (instructions only)

### Lab A — inspect support without changing scheduler policy

```sh
uname -a
grep -E 'CONFIG_(BPF|BPF_SYSCALL|BPF_JIT|DEBUG_INFO_BTF|SCHED_CLASS_EXT)=' /boot/config-$(uname -r) 2>/dev/null || true
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF readable" || echo "vmlinux BTF unavailable"
test -r /sys/kernel/sched_ext/state && cat /sys/kernel/sched_ext/state || echo "sched_ext state interface unavailable"
```

Expected interpretation: missing config or sysfs entries means the host may not support this experiment. Do not infer capability solely from version string.

### Lab B — inspect source and examples

From a Linux v7.4-rc6 source tree:

```sh
grep -R "struct sched_ext_ops" -n include/linux/sched/ext.h kernel/sched/ext tools/sched_ext
grep -R "scx_bpf_dsq_insert" -n tools/sched_ext
sed -n '1,240p' Documentation/scheduler/sched-ext.rst
```

Expected output: definitions, helper use sites and documentation describing enable/disable and callback behavior. Source layout can change between releases.

### Lab C — build examples (do not load on production)

```sh
make -C tools/sched_ext -j"$(nproc)"
```

The documented toolchain includes clang/LLVM, pahole/BTF and kernel build prerequisites. Check the exact v7.4-rc6 `tools/sched_ext/README.md`. A successful build does not prove verifier acceptance or safe runtime behavior.

### Lab D — controlled VM experiment

Only on a disposable VM with console access and a kernel configured for sched_ext:

```sh
cat /sys/kernel/sched_ext/state
cat /sys/kernel/sched_ext/enable_seq
cat /sys/kernel/sched_ext/root/events 2>/dev/null
```

After verifying the documented fallback path and building the matching example, run the example exactly as described by that source tree. Stop it using its documented exit path, then confirm state returns to disabled/fair scheduling. Never test scheduler experiments on a production or remote-only machine without out-of-band recovery.

## 10. Non-obvious failure scenarios

1. **CPU goes offline after selection:** a CPU selected by `select_cpu()` may no longer be usable at dispatch. Core fallback and DSQ redirection must be understood; validate hotplug while runnable tasks are queued.
2. **Policy change races with dispatch:** affinity, nice or scheduler-policy changes can invalidate assumptions between enqueue and dispatch. The core may retry; custom state must tolerate repeated decisions.
3. **Runnable task stalls:** a policy that leaves a task in a custom DSQ forever can trigger scheduler abort. Define forward-progress invariants and inspect diagnostics.
4. **RT starvation:** an experimental policy can create pathological interactions with higher-priority classes and fallback. Preserve RT latency and test under mixed load.
5. **JIT lacks required stack behavior:** a scheduler may fail to load on one architecture even when BPF/JIT generally works. Capability checks and cross-architecture tests are mandatory.
6. **Telemetry distorts the scheduler:** shared map contention, printk or high-rate event emission can perturb scheduling. Use bounded counters and measure observer overhead.
7. **Device reset during policy transition:** scheduler state is not device request state. Reset generation, DMA quiescence and firmware completion ownership remain driver responsibilities.

## 11. Debugging and observability

Read-only checks:
- `/sys/kernel/sched_ext/state`, `enable_seq`, root scheduler `ops` and `events` when present;
- `/proc/<pid>/sched` for task scheduling information;
- scheduler tracepoints and `perf sched` for wakeup-to-run delay;
- `tools/sched_ext/scx_show_state.py` where drgn and matching symbols are available.

Correlate counters with workload and CPU topology. A rise in local-DSQ-offline fallback can indicate hotplug or placement churn; repeated reenqueue can indicate policy decisions that cannot be honored. These are diagnostic signals, not automatic proof of a bug.

Common failure classes:
- object build failure: toolchain/BTF/build config;
- verifier/load failure: unsupported callback, helper/kfunc or JIT constraints;
- attach/enable failure: privilege/configuration/struct_ops contract;
- no progress: policy queue bug or task-state transition misunderstanding;
- latency regression: locality, queue contention, migration or observer overhead;
- unexpected fallback: scheduler abort, stall or explicit exit.

## 12. Validation strategy

- Build on x86-64 and arm64 configurations; record compiler, pahole, config and exact source revision.
- Run sched_ext selftests and the matching examples on disposable VMs.
- Exercise CPU online/offline, task affinity changes, nice/policy changes, fork/exit storms and mixed RT/fair workloads.
- Use lockdep, KASAN, KCSAN and scheduler debug options where practical.
- Inject scheduler exit and controlled policy errors; verify fair-class fallback and task progress.
- Measure p50/p95/p99 wake-to-run latency, throughput, fairness, migrations, CPU utilization and power; compare against the default scheduler under identical conditions.
- For device workloads, independently record IRQ/DMA/firmware timing and verify that the scheduler experiment did not change hardware ownership.
- Add KUnit for pure policy/state helpers where feasible; use selftests for actual BPF struct_ops and lifecycle integration.

No test execution is claimed in this lesson.

## 13. Exercises

**Beginner**
1. Explain why `select_cpu()` may directly dispatch and skip `enqueue()`.
2. Distinguish BPF scheduler policy from scheduler-core enforcement.
3. List the minimum configuration and BTF prerequisites.

**Intermediate**
1. Modify a teaching scheduler to compare global FIFO with per-CPU DSQs; state how balancing works.
2. Design a counter set that detects fallback, queue imbalance and repeated reenqueue without emitting one event per task.
3. Explain how affinity and CPU hotplug invalidate a cached CPU choice.

**Advanced / staff**
1. Design a forward-progress invariant for custom DSQs and show how it is tested under CPU hotplug.
2. Review a scheduler that uses shared global state in callbacks; identify contention, lifetime and synchronization risks.
3. Create an A/B experiment for SoundWire capture and NVMe I/O that separates IRQ latency, scheduler latency and device/firmware latency.
4. Propose a safe rollback plan if a scheduler stalls while remote access is the only management channel.
5. Explain why CO-RE does not make sched_ext callback/kfunc APIs stable across releases.

## 14. Pinned source references

- [sched_ext documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/scheduler/sched-ext.rst)
- [sched_ext core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/sched/ext)
- [sched_ext public header, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/sched/ext.h)
- [sched_ext examples and build instructions, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/sched_ext)
- [sched_ext selftests, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/testing/selftests/sched_ext)
- [BPF struct_ops documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/bpf)
- [Kernel scheduler documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/scheduler)

**Evidence labels:** documented behavior is taken from the pinned source/docs; architecture and performance trade-offs are engineering interpretation; failure scenarios are proposed validation cases. No proprietary hardware behavior is inferred.

**Next:** Lesson 84 — BPF trampolines, fentry/fexit, iterator programs and typed kernel instrumentation: attach mechanics, lifetime, recursion, module unload and tracing overhead.
