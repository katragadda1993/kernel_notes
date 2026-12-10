# Lesson 126 — CPU Scheduling Internals: Runqueues, Wakeups, Migration and Load Balancing

**Source baseline:** Linux v7.4-rc6 (tag-pinned links below).  
**Level:** Intermediate → Advanced → Senior/Staff.  
**Learning paths:** Kernel internals; scheduling/performance; driver engineering; SoC integration.  
**Prerequisites:** Lessons 08–09, 123–125; task state, synchronization, CPUFreq, PELT and schedutil.

## Learning objectives

By the end, you should be able to:
1. Trace a task from wakeup through CPU selection, runqueue enqueue, preemption and context switch.
2. Explain per-CPU runqueues, scheduling classes, fair scheduling/EEVDF, RT and deadline class ordering.
3. Distinguish task affinity, CPU availability, scheduler domains, capacity and energy-aware placement.
4. Explain periodic and idle-time load balancing, migration cost and cache/NUMA locality.
5. Diagnose wakeup latency, IRQ-thread affinity and CPU-hotplug races without assuming a single cause.
6. Correlate scheduler decisions with CPUFreq, thermal pressure, DMA completion, DSP deadlines and ALSA XRUNs.
7. Design tests using tracepoints, perf, ftrace, KUnit, kselftest, stress and sanitizers.

## 1. Why scheduling is an engineering contract

A scheduler chooses *where* and *when* runnable work executes. It does not guarantee a particular application deadline, DMA completion time, memory bandwidth or firmware response. A task can be runnable but delayed by higher-priority work, IRQ/softirq execution, affinity restrictions, a busy CPU, migration, idle exit, frequency transition or lock contention.

This distinction matters in a SoC audio pipeline. A PCM period may be produced by a DSP, moved by DMA and completed through an interrupt. A userspace control thread, kernel IRQ thread and DSP firmware worker have different execution paths. Low average CPU utilization does not rule out a short scheduling-latency spike that misses a period deadline.

### Historical context (documented)

- The Linux scheduler evolved from earlier O(n) scheduling toward the O(1) scheduler, then the Completely Fair Scheduler (CFS) merged in the 2.6.23 era.
- Linux began transitioning fair scheduling to EEVDF in 6.6. EEVDF selects eligible entities by virtual deadline while maintaining fairness through virtual runtime/lag; see the pinned design document.
- Scheduling classes separate policy families (fair, RT, deadline, idle and other class implementations) from generic scheduling core.
- SMP balancing and topology-aware placement have evolved as CPU counts, NUMA and heterogeneous capacity became common.

These are documented design milestones, not claims about any proprietary SoC.

## 2. Core architecture and data flow

```text
event: wakeup / timer / IRQ-thread / syscall / yield
                     |
             try_to_wake_up()
                     |
          select_task_rq() / class hook
                     |
          target CPU and migration checks
                     |
            enqueue_task(rq, p)
                     |
       check_preempt_curr() / reschedule
                     |
             schedule() / __schedule()
                     |
         pick_next_task() by class order
                     |
       context_switch() -> switch_mm_irqs_off()
                     |
                 execution

Other CPUs:
 periodic balance / newidle_balance / active balance
                     |
             detach and attach tasks
```

### Per-CPU runqueue

Each CPU has a `struct rq` containing scheduler state such as runnable counts, current task, clocks, class-specific runqueue data and load/capacity accounting. A task's `task_struct` contains state and scheduling metadata; the fair scheduler maintains its scheduling entity (`sched_entity`). Do not treat `rq->lock`, `p->pi_lock`, task state and CPU-hotplug locks as interchangeable.

The runqueue is a synchronization boundary. Enqueue/dequeue and current-task transitions must preserve invariants while CPUs concurrently wake, block, migrate and go offline.

### Scheduling classes

The generic core delegates policy decisions to class callbacks. Conceptually:
- **Deadline:** reservation/deadline semantics with admission and bandwidth constraints.
- **Real-time:** fixed-priority FIFO/RR behavior.
- **Fair:** proportional fairness; current implementation uses EEVDF concepts.
- **Idle:** idle task fallback.

Exact class order and callbacks are source-defined; inspect the pinned implementation, not an old diagram copied from an earlier kernel.

## 3. Wakeup call path

A common wakeup path enters `try_to_wake_up()` after a task transitions from a sleeping state toward runnable. The core validates state and serialization, identifies whether the task is already on a runqueue or executing, and coordinates with the task's runqueue. The scheduling class can participate in CPU selection through `select_task_rq()`. The chosen CPU is constrained by the task's effective affinity and online/active CPU state.

The target CPU receives the task through the appropriate remote-wakeup/enqueue path. The scheduler updates runnable accounting and checks whether the waking task should preempt the current task. A reschedule request does not itself mean an immediate context switch: interrupt/preemption state and execution context determine when `schedule()` can run.

**Important:** wakeup latency is not one function's runtime. Measure event-to-wakeup, wakeup-to-enqueue, enqueue-to-switch and switch-to-first-useful-work separately.

## 4. Pick-next and context switch

The scheduler core updates runqueue clocks and current-task accounting, handles blocking/preemption state, then asks scheduling classes to select the next task. Fair-class selection uses EEVDF eligibility and virtual deadline logic rather than a simple global FIFO. The core performs the context switch and architecture-specific register/address-space work.

A task can be selected and still incur first-run latency from cache misses, TLB effects, NUMA placement, frequency state, idle exit or lock acquisition. Scheduler tracepoints reveal task transitions but do not directly measure application completion.

## 5. CPU affinity and migration

Affinity is a *constraint*, not a placement command with permanent ownership. `sched_setaffinity()` and kernel `set_cpus_allowed_ptr()` update the allowed CPU mask subject to cpuset, online/active CPU and kernel constraints. A task can be migrated by balancing or explicit affinity changes; a migration-disable section temporarily constrains migration and has a separate contract.

Migration has costs:
- cache and TLB locality may be lost;
- NUMA memory may become remote;
- per-CPU state and IRQ affinity may need coordination;
- CPUFreq policy membership and capacity differ across clusters;
- a task may be pinned by userspace or kernel design.

For a DSP control thread, pinning can reduce placement variability but can also overload one CPU and prevent balancing. A broad affinity mask improves flexibility but may increase cache/NUMA movement. Measure both.

## 6. Scheduler domains and load balancing

Scheduler domains describe topology and balancing relationships. Groups and capacity information allow the scheduler to reason about SMT siblings, cores, packages, NUMA nodes and asymmetric CPUs. Balancing can happen when a CPU becomes idle, periodically, or through active balancing when passive movement does not solve an imbalance.

The balancing objective is not simply equal task counts. Tasks differ in utilization, priority, affinity, cache footprint and capacity needs. EAS may use an energy model on supported configurations; it is not universally active and must not be assumed from a big.LITTLE label.

### Two design choices

| Strategy | Benefit | Cost/risk |
|---|---|---|
| Pin latency-sensitive worker to a selected CPU | Predictable locality and reduced migration | Can create a hotspot; loses balancing; hotplug must be handled |
| Allow a CPU mask and let scheduler place it | Better load distribution and resilience | Placement can vary; locality and deadline variance require measurement |

A third approach is a cpuset/cgroup partition with carefully sized CPU capacity. It improves isolation but consumes capacity and increases operational complexity. No strategy replaces end-to-end deadline measurement.

## 7. EEVDF and fairness

EEVDF tracks virtual runtime/lag and chooses eligible entities using virtual deadlines. Shorter requested slices can improve latency responsiveness, but they do not grant real-time guarantees. Fair scheduling remains proportional sharing under contention. Do not use SCHED_FIFO as a shortcut for audio control: an unbounded RT loop can starve housekeeping, IRQ threads and recovery work.

Use RT/deadline policy only with a complete priority, runtime, bandwidth, watchdog and failure analysis. Validate privilege and resource controls as well as scheduler behavior.

## 8. CPU hotplug and a real source-archaeology case

A December 2026 scheduler fix demonstrates why affinity and hotplug are difficult to reason about independently:

- **Merged mainline:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), scheduler urgent merge on 2026-12-06.
- **Maintainer/debug evidence:** [Peter Zijlstra discussion of the syzbot report](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2612.0/11604.html).
- The report involved IRQ-thread affinity adjustment calling `set_cpus_allowed_ptr()`, a selected CPU going offline during migration, and later `migrate_disable()`/`migrate_enable()` interaction exposing a task CPU/mask mismatch.
- The merged fix makes the migration stopper choose a valid fallback runqueue when the intended CPU is no longer allowed; preparatory refactoring extracted fallback selection and forced-affinity helpers.

**Old versus new:** the prior migration path could fail the migration when the selected destination ceased to be allowed/available, leaving the task's actual CPU and allowed mask inconsistent in this interleaving. The fix selects a valid fallback CPU and moves the task consistently.

**Impact:** IRQ threads, pinned workers, cpuset changes, CPU hotplug and latency-sensitive drivers must tolerate topology changes. This does not mean drivers should manipulate scheduler internals. Use supported affinity APIs and teardown ordering.

**Backport caution:** scheduler internals and surrounding helpers evolve; do not cherry-pick a fragment without the complete dependency chain and targeted stress validation.

## 9. Driver and SoC integration

### DMA completion and IRQ threads
A device completion interrupt may wake a threaded handler or workqueue. Scheduler delay after the interrupt is distinct from device interrupt latency and DMA engine completion. Capture hardware status/timestamps where available, IRQ entry/exit, thread wake/switch and descriptor reclaim.

### PCIe and networking
MSI-X queue affinity often aligns completion work with a CPU/NUMA node. Changing IRQ affinity while offlining CPUs can trigger migration paths. Keep queue/IRQ/device teardown ordered: stop new work, mask device interrupts, synchronize IRQs, drain NAPI/work, then release queue memory.

### Audio/DSP
An ALSA period deadline spans DSP processing, DMA transfer, IRQ delivery, kernel completion and userspace wakeup. Scheduler placement is one component. Correlate:
- PCM period and XRUN timestamps;
- DMA residue/completion and descriptor ownership;
- IRQ/thread wakeup and switch latency;
- CPUFreq requested/actual state and thermal pressure;
- DSP firmware state and ICC/NoC bandwidth votes.

Do not infer that CPU affinity fixes a DSP clock, DMA starvation or interconnect bottleneck.

## 10. Concurrency, lifetime and failure-first review

1. **Affinity update races hotplug:** a CPU can disappear after selection but before migration completes. Validate fallback behavior, task mask invariants and IRQ-thread re-affinity.
2. **Teardown with pending wakeups/work:** unregistering an IRQ or device while a worker can still be woken risks stale device pointers. Quiesce producer, synchronize IRQ, cancel/drain work and only then free state.
3. **Migration-disable imbalance:** every successful `migrate_disable()` must be paired; long sections reduce placement flexibility and can obstruct hotplug.
4. **RT starvation:** an unbounded high-priority thread can starve IRQ recovery, watchdog or audio service threads. Bound execution and reserve bandwidth.
5. **NUMA/cache regression:** moving a worker may improve CPU load but increase remote memory and cache-miss cost.
6. **Thermal/CPUFreq mismatch:** scheduler capacity updates can lag hardware limits; compare policy constraints, observed frequency and capacity signals.

Error handling: check affinity API return values; handle CPU masks becoming empty after topology changes; avoid assuming a CPU ID remains online; keep references to device/task-owned data valid across callbacks; unwind partial IRQ/worker registration in reverse order.

## 11. Observability and validation

Useful facilities (availability depends on config and permissions):
- `sched:sched_wakeup`, `sched:sched_wakeup_new`, `sched:sched_switch`, `sched:sched_migrate_task`, `sched:sched_stat_runtime`;
- IRQ tracepoints, `irq_handler_entry/exit`, `softirq` events;
- `perf sched record`, `perf sched timehist`, `trace-cmd record`, ftrace tracefs;
- `/proc/schedstat`, `/proc/interrupts`, `/sys/devices/system/cpu/`;
- lockdep, KCSAN, KASAN, UBSAN and CONFIG_DEBUG_PREEMPT where appropriate.

Experiment design:
1. Record workload, kernel commit, config, CPU topology, governor, thermal state and IRQ affinity.
2. Measure wakeup-to-switch distributions (p50/p95/p99/max), not only averages.
3. Repeat with affinity masks, CPU isolation and load variation.
4. Stress CPU online/offline while changing IRQ affinity and cpusets in a disposable VM; use syzkaller/kselftest where practical.
5. Correlate scheduler data with DMA/audio/firmware timelines.
6. State what each tracepoint cannot observe; scheduler traces alone cannot prove DMA completion or physical frequency.

## 12. Runnable lab — userspace affinity and migration observer

This lab demonstrates Linux affinity constraints and observed CPU placement. It does **not** reproduce kernel runqueue internals or prove kernel migration correctness.

Save as `sched_affinity_lab.c`:

```c
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void *worker(void *arg)
{
    long id = (long)arg;
    cpu_set_t allowed;
    for (int i = 0; i < 20; i++) {
        CPU_ZERO(&allowed);
        if (sched_getaffinity(0, sizeof(allowed), &allowed) != 0) {
            perror("sched_getaffinity"); return (void *)1;
        }
        printf("worker=%ld iteration=%d cpu=%d allowed_count=%d\\n",
               id, i, sched_getcpu(), CPU_COUNT(&allowed));
        usleep(50000);
    }
    return NULL;
}

int main(void)
{
    pthread_t t[2];
    for (long i = 0; i < 2; i++) {
        int e = pthread_create(&t[i], NULL, worker, (void *)i);
        if (e) { errno = e; perror("pthread_create"); return 1; }
    }
    for (int i = 0; i < 2; i++) {
        void *ret = NULL;
        int e = pthread_join(t[i], &ret);
        if (e) { errno = e; perror("pthread_join"); return 1; }
        if (ret) return 1;
    }
    puts("completed");
    return 0;
}
```

Build/run:

```sh
gcc -O2 -Wall -Wextra -Werror -pthread sched_affinity_lab.c -o sched_affinity_lab
./sched_affinity_lab
taskset -c "$(awk '/Cpus_allowed_list/ {print $2}' /proc/self/status)" ./sched_affinity_lab
```

Expected shape (CPU numbers and interleaving vary):

```text
worker=0 iteration=0 cpu=<allowed-cpu> allowed_count=<n>
worker=1 iteration=0 cpu=<allowed-cpu> allowed_count=<n>
...
completed
```

Optional observation:

```sh
perf sched record -- ./sched_affinity_lab
perf sched timehist
```

If perf permissions/events are unavailable, record that limitation; do not substitute fabricated traces. To test a narrower mask, choose a CPU listed in `Cpus_allowed_list` and run `taskset -c <cpu> ./sched_affinity_lab`.

## 13. Debugging scenarios

- **IRQ thread stays on an offline CPU in logs:** verify event ordering, effective affinity, CPU online state, migration stopper and fallback path. Capture CPU hotplug and sched/IRQ trace events; avoid concluding from a single /proc snapshot.
- **Audio XRUN with low CPU load:** separate DSP/DMA period completion from userspace wakeup; inspect max wakeup-to-run latency, IRQ affinity, RT priority, CPUFreq transitions and NoC contention.
- **Pinned worker causes throughput collapse:** compare allowed mask, runqueue contention, cache misses, NUMA placement and per-CPU IRQ load. Test a wider mask before adding RT priority.

## 14. Exercises

**Beginner**
1. Explain runnable versus running versus sleeping.
2. Draw the wakeup-to-context-switch path.
3. Compare affinity with CPU isolation.

**Intermediate**
1. Use `perf sched timehist` to identify a delayed wakeup and report p50/p99.
2. Compare a pinned and unpinned worker under CPU contention.
3. Explain why a waking task may not preempt immediately.

**Advanced**
1. Review the Dec 6 affinity/hotplug fix and construct an interleaving timeline.
2. Design a safe IRQ affinity update and device remove sequence.
3. Compare cpuset partition, affinity pinning and scheduler placement for a latency-sensitive audio worker.

**Staff/architect**
Design CPU placement for audio control, PCIe/NVMe completions, networking and GPU work on heterogeneous NUMA/capacity domains. Define service objectives, capacity reservation, IRQ topology, hotplug recovery, thermal response, observability and fallback behavior. Include an experiment that could falsify the design.

## 15. Source links (pinned)

- [v7.4-rc6 scheduler core](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/core.c)
- [v7.4-rc6 fair scheduler](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/fair.c)
- [v7.4-rc6 scheduler topology](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/topology.c)
- [v7.4-rc6 scheduler header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/sched.h)
- [v7.4-rc6 EEVDF design documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/scheduler/sched-eevdf.rst)
- [v7.4-rc6 scheduler design documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/scheduler/sched-design-CFS.rst)
- [Exact Dec 6 scheduler fix](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a)
- [Maintainer discussion / syzbot interleaving](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2612.0/11604.html)
- [Scheduler trace events](https://github.com/torvalds/linux/blob/v7.4-rc6/include/trace/events/sched.h)

## 16. Evidence labels and lab status

- **Verified source behavior:** pinned source paths and documented scheduler interfaces listed above.
- **Documented rationale:** EEVDF design documentation and maintainer explanation of the affinity/hotplug syzbot race.
- **Engineering interpretation:** measurement and SoC design guidance, explicitly identified as such.
- **Hypothetical experiments:** labs and exercises; no target-board behavior is implied.

The userspace lab is supplied with commands and expected output shape. It has **not been executed in this authoring run**. No kernel build, KUnit, kselftest, syzkaller, sanitizer, perf trace or physical hardware validation is claimed.
