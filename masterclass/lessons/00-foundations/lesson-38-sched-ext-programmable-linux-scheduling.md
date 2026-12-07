# Lesson 38 — sched_ext: Programmable Linux Scheduling with eBPF

**Baseline:** Linux v7.4-rc5 (source links are pinned to this tag unless a commit is named).  
**Level:** Advanced / senior kernel engineering  
**Track:** Kernel internals, eBPF, scheduler architecture, performance and reliability  
**Duration:** 60 minutes

> **Scope and evidence labels.** “Source behavior” below describes the pinned upstream source. “Design rationale” is attributed to documentation or commit messages. “Engineering interpretation” is analysis, not a maintainer statement. Scenarios explicitly called hypothetical are not claims about a particular SoC.

## Learning objectives

By the end, you should be able to:
1. Explain how sched_ext integrates as a scheduler class and how BPF struct_ops supplies policy.
2. Trace wakeup, CPU selection, enqueue, dispatch, local DSQ consumption and switch-out.
3. Explain DSQ ownership, task lifecycle, scheduler exit and the core scheduler's safety fallback.
4. Design a workload-aware policy without accidentally violating fairness, affinity, cgroup or topology constraints.
5. Measure throughput, tail latency, migrations, context switches, energy and starvation—not just benchmark averages.
6. Debug scheduler aborts and distinguish a BPF policy defect from a core scheduler, topology or workload issue.

## 60-minute agenda

| Time | Activity |
|---|---|
| 0–7 min | Why programmable scheduling; history and class architecture |
| 7–18 min | sched_ext lifecycle and callbacks |
| 18–28 min | DSQs, CPU selection, dispatch and task ownership |
| 28–38 min | Policy design, cgroups, affinity, topology and power |
| 38–48 min | Failure-first scenarios and observability |
| 48–56 min | Hands-on source/lab workflow and experiments |
| 56–60 min | Interview checkpoint and takeaways |

## 1. Why sched_ext exists

Traditional Linux scheduling policies are implemented in kernel scheduler classes. CFS/fair scheduling has evolved substantially; the fair class coordinates task eligibility, weights, CPU capacity, balancing, cgroups and scheduler topology. Replacing policy in production requires changing kernel code, rebuilding, booting and maintaining a kernel-specific patch.

sched_ext provides a programmable scheduling interface implemented using BPF struct_ops. A userspace loader loads a BPF scheduler implementing some callbacks in `struct sched_ext_ops`. The core scheduler retains control over task state and execution mechanics while delegating selected policy decisions.

**Documented behavior:** sched_ext can be enabled and disabled dynamically. The scheduler core can abort it on errors or runnable-task stalls and return tasks to the fair scheduler. See the [v7.4-rc5 sched_ext documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/scheduler/sched-ext.rst).

**Engineering interpretation:** This creates a powerful experimentation boundary, not a guarantee that arbitrary policies are safe, fair or faster. A scheduler can pass the verifier and still make disastrous placement decisions.

## 2. Architecture and control/data flow

```mermaid
flowchart TD
  U[Userspace loader / scheduler daemon] -->|load BPF object| V[Verifier + BPF struct_ops]
  V --> R[Register sched_ext_ops]
  W[Task wakeup / fork / exec] --> S[Scheduler core]
  S --> C[select_cpu callback]
  C --> E[enqueue callback]
  E --> D[Global or custom DSQ]
  D --> L[Per-CPU local DSQ]
  L --> X[Context switch]
  X -->|tick / yield / block / preempt| S
  S --> P[dispatch callback when needed]
  P --> D
  R --> S
  S --> F[Abort / bypass / exit]
  F --> G[Fallback to fair scheduling]
```

The BPF policy does not directly perform the context switch. It chooses and dispatches runnable tasks through the scheduler's supported interface. The core still enforces execution-context and task-state invariants.

### Key objects

- `struct sched_ext_ops`: callbacks and scheduler metadata.
- `struct task_struct`: task being scheduled; its lifetime is managed by the kernel.
- DSQ (dispatch queue): scheduler-managed queue of tasks awaiting execution.
- `SCX_DSQ_LOCAL`: local queue associated with the selected CPU.
- `SCX_DSQ_GLOBAL`: shared global dispatch queue.
- Custom DSQs: scheduler-created queues used to express policy groupings.
- `scx_bpf_dsq_insert()` / `scx_bpf_dsq_insert_vtime()`: dispatch insertion helpers.
- `ops.select_cpu()`: placement hint and opportunity to enqueue directly to a local DSQ.
- `ops.enqueue()`: decide where an eligible task should wait.
- `ops.dispatch()`: refill/dispatch when the CPU has no local runnable task.

Pinned source:
- [sched_ext public documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/scheduler/sched-ext.rst)
- [sched_ext implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/kernel/sched/ext)
- [sched_ext BPF helper declarations](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/sched/ext.h)
- [simple BPF scheduler example](https://github.com/torvalds/linux/blob/v7.4-rc5/tools/sched_ext/scx_simple.bpf.c)
- [sched_ext userspace tools](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/sched_ext)

## 3. Callback lifecycle

### CPU selection

The wakeup path can invoke `ops.select_cpu(p, prev_cpu, wake_flags)`. The returned CPU is an optimization hint, not an unconditional command. The core validates it against task affinity and CPU availability. The default helper `scx_bpf_select_cpu_dfl()` provides a baseline selection strategy.

A callback may directly insert the task into a local DSQ. If it does so, the normal enqueue callback can be skipped. Do not assume every wakeup follows every callback.

### Enqueue

`ops.enqueue()` chooses a dispatch destination. A simple FIFO scheduler can insert into the global DSQ. A topology-aware scheduler may use per-CPU or per-LLC custom DSQs and dispatch toward a local queue when a CPU needs work.

### Dispatch

When the local DSQ is empty, the scheduler core can call `ops.dispatch()`. The BPF scheduler should do bounded work and arrange runnable tasks in a DSQ. Avoid expensive global scans or unbounded loops in hot callbacks.

### Running and stopping

The task is selected by core scheduler machinery and context-switched. It may stop running because it blocks, yields, is preempted, exits or its time slice expires. Callbacks such as `running`, `stopping`, `tick` and `quiescent` can maintain policy state. Such state must be synchronized and cleaned up for every lifecycle path.

## 4. Dispatch queues and scheduling policy

A DSQ is not simply a BPF hash map of task pointers. It is a kernel-managed queue with scheduler-defined ownership and ordering semantics.

Two broad approaches:

| Policy | Advantages | Costs / risks |
|---|---|---|
| Global FIFO | Simple, low policy complexity, easy baseline | Shared contention, weak locality, noisy-neighbour effects |
| Per-CPU / per-LLC queues | Better locality and reduced cross-CPU movement | Imbalance, work stealing complexity, topology changes |
| Virtual-time / priority queues | Can express weighted service and latency classes | Accounting errors, starvation and complexity |
| Workload-specific queues | Tailored to interactive, batch or accelerator workloads | Classification overhead and policy brittleness |

A local DSQ can reduce dispatch overhead, but overusing it can strand work on one CPU while another CPU is idle. A global queue improves work conservation but can create contention and cache-line traffic. Measure both under controlled workloads.

### Time slices and fairness

A slice controls how long a task may run before it must be reconsidered. It is not a substitute for CPU bandwidth accounting. If a scheduler changes weights or slices, it must define what fairness means across tasks, users and cgroups.

The fair scheduler's cgroup controls do not magically retain their intended semantics under every sched_ext policy. The BPF scheduler must handle callbacks such as `cgroup_init`, `cgroup_set_weight`, `cgroup_set_bandwidth` and task weight updates when it wants to implement equivalent controls. A scheduler that ignores them can violate operator expectations.

## 5. Concurrency, topology and lifecycle

### CPU hotplug

A CPU can go offline after selection but before dispatch. Local queues and CPU masks must be treated as dynamic. Inspect fallback counters such as `SCX_EV_DISPATCH_LOCAL_DSQ_OFFLINE` and `SCX_EV_SELECT_CPU_FALLBACK`.

### Task exit and scheduler teardown

A task may be exiting while scheduler state is being dismantled. Do not retain task pointers in BPF maps beyond the documented reference/lifetime contract. The scheduler's exit path must drain or invalidate policy-owned state and avoid callbacks observing freed scheduler state.

### Migration disabled and affinity

Some tasks have migration constraints. A placement policy cannot treat every task as freely movable. Validate CPU masks and account for tasks that cannot migrate; a queue design that assumes free migration may deadlock progress or cause repeated re-enqueue.

### Interrupt and driver interactions

Schedulers do not schedule hard IRQ handlers, but IRQ/NAPI/workqueue activity changes runnable task timing. An audio capture thread can miss a userspace deadline because an IRQ storm, CPU isolation mistake or scheduler policy increases wakeup latency. A NIC RX softirq and userspace packet worker may compete for cache locality and CPU budget.

## 6. Out-of-the-box engineering problems

### Scenario A — Average throughput improves, p99 latency collapses

**Hypothesis:** A global FIFO policy raises throughput but delays latency-sensitive tasks behind batch work.

Investigate runnable-to-running latency distributions, wakeup class, queue depth, CPU idle time, preemption count and cgroup placement. Compare per-LLC queues plus latency class with a simple global FIFO. Use workload traces and repeat runs; do not tune from one aggregate benchmark.

### Scenario B — Scheduler aborts only during CPU hotplug

**Hypothesis:** The policy keeps dispatching to a CPU that became offline, or leaves work in a local queue that cannot be drained.

Correlate hotplug tracepoints, sched_ext events, CPU masks and abort dump. Stress online/offline while tasks wake, sleep and migrate. Verify fallback is functional and that no task remains runnable but undispatched.

### Scenario C — DSP/audio glitches after enabling sched_ext

**Hypothesis:** The policy ignores cgroup weights, CPU affinity, IRQ-thread priority or real-time scheduling classes; alternatively it causes cross-CPU migration and cache misses.

Measure period deadline misses, wakeup latency, IRQ/thread affinity, CPU frequency and cache/NUMA locality. Keep IRQ and time-critical execution constraints explicit. Do not assume that moving an audio thread to a “fast” CPU is sufficient.

### Scenario D — Task state appears stale after scheduler unload

**Hypothesis:** BPF-side task metadata survives a task exit or is read during scheduler exit without a safe lifecycle boundary.

Use task IDs plus generation/lifetime-safe references where supported; never rely on recycled pointer values. Exercise fork/exec/exit storms while loading and unloading the scheduler. Check exit callbacks and core cleanup.

### Scenario E — Policy is fair on bare metal but unfair in containers

**Hypothesis:** The BPF policy ignores cgroup hierarchy or weight/bandwidth changes.

Create sibling cgroups with different CPU weights and quotas. Run equal and unequal CPU workloads, change controls while load is active, and compare CPU time received. Document whether the scheduler implements, approximates or intentionally does not support the controls.

## 7. Observability and debugging

Inspect:
```bash
cat /sys/kernel/sched_ext/state
cat /sys/kernel/sched_ext/root/ops
cat /sys/kernel/sched_ext/enable_seq
cat /sys/kernel/sched_ext/root/events
grep -E 'se\.sum_exec_runtime|nr_switches|nr_voluntary_switches|nr_involuntary_switches' /proc/<PID>/sched
```

Use:
- sched_ext dump/exit information and `sched_ext_dump` tracepoint.
- `trace-cmd` / ftrace scheduler events such as sched_wakeup, sched_switch and sched_migrate_task.
- `perf sched record`, `perf sched latency` and `perf sched timehist` where available.
- `bpftool prog show`, `bpftool struct_ops show` and scheduler-specific sysfs counters.
- `tools/sched_ext/scx_show_state.py` with drgn when the required debug information and environment are available.

A zero counter does not prove a path is correct; it only says the counter did not record that event. Instrumentation changes timing, so compare instrumented and uninstrumented runs.

## 8. Hands-on lab: inspect and run the upstream simple scheduler

This lab uses the kernel source tree and requires a kernel built with sched_ext support. It does not assume your currently running kernel has these options.

### Check prerequisites

```bash
grep -E 'CONFIG_(BPF|BPF_SYSCALL|BPF_JIT|DEBUG_INFO_BTF|SCHED_CLASS_EXT)=' /boot/config-$(uname -r) 2>/dev/null || true
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF present" || echo "vmlinux BTF unavailable"
command -v bpftool || true
clang --version | head -1
```

Expected: configuration lines for enabled options where exposed by the distro; BTF presence message; clang version if installed. Missing prerequisites mean this lab cannot load sched_ext on that system.

### Build from a matching v7.4-rc5 source tree

```bash
make -C tools/sched_ext
```

Build dependencies vary by distribution and kernel source configuration. Inspect `tools/sched_ext/Makefile` and its README before installing packages.

### Run only on a disposable test machine

```bash
sudo tools/sched_ext/build/bin/scx_simple
```

In another terminal:
```bash
cat /sys/kernel/sched_ext/state
cat /sys/kernel/sched_ext/root/ops
cat /sys/kernel/sched_ext/root/events
```

Stop the test scheduler with Ctrl-C and confirm it unregisters and the scheduler returns to its default class. Do not experiment on a latency-critical production host or remote system without a recovery path. The core fallback is a safety mechanism, not permission to deploy an unreviewed policy.

## 9. Validation plan for a real scheduler

Build a repeatable matrix:

1. CPU-bound single-thread and many-thread workloads.
2. Interactive latency workload mixed with batch CPU saturation.
3. Cgroup hierarchy with different weights and bandwidth limits.
4. CPU hotplug and cpuset/affinity changes.
5. Fork/exec/exit storm during scheduler load/unload.
6. NUMA-local and remote-memory workloads.
7. Audio period-thread or network RX processing under controlled interrupt load.
8. Long-duration soak with scheduler abort and fallback monitoring.

Collect throughput, p50/p95/p99/p99.9 runnable latency, migrations, context switches, CPU utilization, frequency, power, cache misses, NUMA locality, cgroup CPU time and scheduler abort counters. Pin kernel, BPF object, userspace loader, firmware, BIOS and workload versions. Repeat enough runs to report variance.

Use KUnit for isolated kernel logic where appropriate, kselftest for user-visible behavior, stress/hotplug tests for lifecycle and perf/ftrace for measurements. A BPF verifier pass is not a scheduler correctness proof.

## 10. Source archaeology: merged sched_ext fixes

**Merged mainline:** [sched_ext fixes for v7.4-rc5 — commit 1f9c740f15dae336d5dea23faf51e451e7e9f55b](https://github.com/torvalds/linux/commit/1f9c740f15dae336d5dea23faf51e451e7e9f55b).

The merge description identifies two concrete lifetime/security issues:
- BPF scheduler logging kfuncs read an unbounded format string and could observe it changing between validation and use.
- An exiting task could retain a pointer to a scheduler that was later freed.

**Engineering significance:** BPF verifier acceptance does not eliminate TOCTOU problems or kernel object lifetime bugs. Dynamic policy still interacts with task teardown and scheduler-owned objects. Regression tests should combine adversarial format-string mutation attempts with concurrent task exit and scheduler unload.

Pinned source and design docs:
- [v7.4-rc5 sched_ext docs](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/scheduler/sched-ext.rst)
- [v7.4-rc5 sched_ext core](https://github.com/torvalds/linux/tree/v7.4-rc5/kernel/sched/ext)
- [sched_ext fixes merge](https://github.com/torvalds/linux/commit/1f9c740f15dae336d5dea23faf51e451e7e9f55b)

## 11. Exercises

**Beginner**
1. Explain why `select_cpu()` is a hint rather than an unconditional placement.
2. Draw the difference between global and local DSQ flow.
3. Identify the sysfs files that show sched_ext state and counters.

**Intermediate**
4. Modify a simple policy to group tasks by a stable workload class. Define how class changes and task exit clean state.
5. Compare global FIFO and per-LLC DSQs using p99 latency and migrations.
6. Add explicit cgroup weight handling and demonstrate behavior when weights change at runtime.

**Advanced / staff**
7. Design a policy for low-latency audio capture alongside batch DSP processing. Include IRQ affinity, CPU capacity, cgroup semantics, NUMA and frequency behavior.
8. Design a hotplug-safe DSQ strategy and explain how work is drained when a CPU leaves the online mask.
9. Propose a scheduler unload protocol and prove that no task or callback can access freed scheduler state.
10. Define a benchmark protocol that distinguishes policy improvement from measurement noise and instrumentation overhead.

## 12. Interview checkpoint — model-answer cues

1. What is sched_ext? — BPF struct_ops programmable scheduler class with core safety/fallback.
2. Why DSQs? — Scheduler-managed dispatch boundary between BPF policy and core execution.
3. Is select_cpu binding? — No; validated optimization hint.
4. How does fallback work? — Scheduler abort/bypass returns tasks to fair scheduling.
5. What does a local DSQ buy? — Low-latency local dispatch, with imbalance risks.
6. Why implement cgroup callbacks? — Preserve intended CPU controller semantics.
7. What does hotplug stress expose? — Stale CPU placement, stranded tasks and queue draining errors.
8. Why can verifier-safe code still be wrong? — Policy semantics, races, lifetime, fairness and performance remain.
9. How diagnose audio glitches? — Correlate period deadlines, wakeup latency, IRQ affinity, migrations, frequency and cgroup limits.
10. What makes a production policy safe? — Bounded work, lifecycle correctness, fallback, observability, reproducible tests and explicit supported semantics.

## Key takeaways

- sched_ext changes scheduling policy, not the kernel's ownership of task execution.
- DSQ design determines locality, contention and work conservation.
- cgroup, affinity, CPU hotplug and task lifetime are first-class policy requirements.
- Verifier acceptance is necessary but not sufficient.
- Measure tail latency and fairness as well as throughput.
- Always prove safe scheduler exit and fallback before performance tuning.

**Next:** Lesson 39 — Linux tracing and performance engineering: ftrace, tracepoints, perf, eBPF profiling, lock contention, latency analysis and production-safe observability.
