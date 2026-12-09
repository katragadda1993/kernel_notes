# Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets

**Checkpoint:** 2026-12-09 10:12 IST  
**Level:** Advanced → Staff engineer · **Study time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Predecessor:** [Lesson 89 — Benchmark engineering, queueing and latency histograms](lesson-89-benchmark-engineering-queueing-latency-histograms-regression-detection.md)

> This lesson separates source-observed behavior, documented kernel contracts and engineering interpretation. Commands and expected-output shapes are reproducible lab instructions; they were not run in this session. No physical IRQ, PREEMPT_RT, audio or PCIe behavior is claimed as tested.

## Learning objectives

By the end, you should be able to:

1. Trace a task from wakeup through runqueue enqueue, CPU selection, scheduling-class selection and context switch.
2. Distinguish hard-IRQ work, threaded IRQ work, softirq/tasklet/workqueue execution and ordinary process context.
3. Explain IRQ affinity, managed MSI-X affinity, CPU hotplug and why an IRQ hint is not an affinity command.
4. Design a latency budget from device event to userspace consumption rather than optimizing one scheduler timestamp.
5. Explain the PREEMPT_RT transformation of interrupt and locking behavior, including the continuing role of raw spinlocks.
6. Diagnose priority inversion, IRQ-thread starvation, CPU isolation mistakes, affinity imbalance and overloaded completion queues.
7. Validate latency with tracepoints, cyclic workloads, stress, fault injection and explicit loss/clock metadata.

## 1. Why this matters to silicon engineers

A device can finish DMA on time and still miss an application deadline because its interrupt thread is delayed, a completion worker is starved, a task wakes on a busy CPU, or a shared lock creates priority inversion. Conversely, a late userspace callback does not prove that the scheduler is at fault: the device may have completed late, the interrupt may have been coalesced, or a firmware response may be delayed.

The engineering unit is an end-to-end deadline with named boundaries:

`device event → IRQ delivery → top half → IRQ thread/deferred work → framework completion → task wakeup → task running → application action`

Every stage has a different owner, execution context, clock and failure mode. Measure each boundary and the complete path.

### History and motivation

Linux scheduling evolved from simpler time-slice approaches toward scheduling classes and fair scheduling; the fair class has continued to evolve, including EEVDF. IRQ handling likewise evolved from doing more work in hard interrupt context toward threaded handling and, with PREEMPT_RT, making much more kernel execution preemptible. These are documented architectural directions, not promises that every interrupt or lock behaves identically on every configuration.

PREEMPT_RT exists to reduce non-preemptible sections and make latency more bounded for workloads that need it. It does not turn Linux into a hard real-time system automatically: hardware latency, firmware stalls, unbounded critical sections, IRQ routing, memory faults and application design remain relevant.

## 2. Scheduler path: wakeup is not execution

A useful conceptual path is:

`try_to_wake_up()` → task state/CPU selection → enqueue on a runqueue → reschedule decision → scheduling class pick → context switch.

For the fair class, eligibility and virtual-deadline ordering are central to EEVDF. Real-time classes have different priority and queueing semantics. A task being runnable means it is eligible to compete; it does not mean it is already executing.

Important distinctions:

- **Wakeup latency:** wakeup event to task becoming runnable/running, depending on the chosen trace boundary.
- **Runnable delay:** time runnable but not executing.
- **Execution time:** time actually running on a CPU.
- **Blocking time:** time not runnable while waiting for I/O, locks, timers or events.
- **Migration cost:** cache/TLB locality and synchronization consequences of moving a task.

Do not infer a single universal scheduler latency from one tracepoint pair. Wakeup variants, wakeup coalescing, task migration, PID reuse, task exit, CPU hotplug and lost trace events complicate pairing.

Pinned source archaeology:
- [kernel/sched/core.c at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c)
- [kernel/sched/fair.c at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/fair.c)
- [scheduler design documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/scheduler/sched-design-CFS.rst)
- [EEVDF documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/scheduler/sched-eevdf.rst)

The call path is configuration- and event-dependent. Read the pinned source rather than assuming a wakeup always follows one straight-line sequence.

## 3. IRQ execution contexts

### Hard IRQ

The primary handler runs in interrupt context. It should identify and acknowledge/mask the source as required by the device, capture minimal status and arrange deferred processing. It must not sleep. A long handler increases interrupt latency for unrelated work and can delay other vectors sharing the CPU.

### Threaded IRQ

`request_threaded_irq()` registers a primary handler and a kernel thread function. A primary handler commonly checks whether the interrupt belongs to the device, masks/acknowledges it as required, then returns `IRQ_WAKE_THREAD`. The thread performs operations that may sleep, subject to the IRQ and device contract.

If the primary handler is NULL, the generic default primary handler wakes the thread. `IRQF_ONESHOT` keeps the line masked while the threaded handler runs for IRQ chips that support the relevant semantics; it is not a substitute for correct device-level status acknowledgement.

Source:
- [kernel/irq/manage.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/irq/manage.c)
- [include/linux/interrupt.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/interrupt.h)
- [generic IRQ documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/genericirq.rst)

### Other deferred contexts

| Context | May sleep? | Typical role |
|---|---:|---|
| Hard IRQ primary handler | No | Minimal device acknowledgement and scheduling |
| Softirq | No | High-throughput bottom-half processing |
| Threaded IRQ | Yes, subject to handler contract | Sleepable interrupt work |
| Workqueue | Yes | General deferred process-context work |
| Tasklet | No | Legacy softirq-based deferral; avoid for new designs |
| Dedicated kthread | Yes | Explicitly controlled long-lived worker |

Choosing a workqueue because it is familiar can add an extra scheduling hop and obscure device interrupt semantics. Choosing a threaded IRQ for everything can create excessive thread/context overhead. Keep the hard handler minimal, but do not split work without a measured reason.

## 4. IRQ affinity, MSI-X and CPU topology

IRQ affinity selects CPUs eligible to handle an interrupt. It is distinct from task affinity and from a driver's affinity hint.

- `/proc/irq/N/smp_affinity_list` exposes the configured CPU mask where supported.
- `irq_set_affinity()` requests an affinity mask through the IRQ subsystem.
- `irq_set_affinity_hint()` communicates a hint to userspace policy; it does not itself guarantee routing.
- Managed IRQs (common with PCI/MSI-X) have affinity managed by the kernel and should not be treated like arbitrary legacy IRQs.
- CPU hotplug can invalidate an otherwise sensible mask. The IRQ and scheduler cores must coordinate migration and fallback.

For a PCIe NIC/NVMe device, queue-to-vector mapping can improve locality: completion on the CPU that owns the queue may reduce cross-CPU cacheline movement. But concentrating all vectors on one CPU can create a hot spot. Audio capture may prefer a stable CPU for bounded latency, while throughput workloads may benefit from spreading queues. Measure cache locality, IRQ load, task wakeup and interconnect contention together.

### Recent mainline archaeology: CPU hotplug and affinity race

**Classification: merged mainline in v7.4-rc6**, scheduler-urgent merge [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6 2026. The merge message identifies a race between `set_cpus_allowed_ptr()` and CPU hotplug, plus preparatory restructuring by Peter Zijlstra. It introduces/refactors helpers including `__select_fallback_rq()` and `__set_cpus_allowed_force()`.

**Old/new at the contract level:** affinity changes and CPU-offline fallback must not race such that task placement observes an inconsistent allowed/online CPU set. The merge restructures the force/fallback path and lock handling to close the race. Inspect the exact diff before porting; do not paraphrase helper names as a stable driver API.

**Hardware impact:** IRQ threads and device service kthreads can be moved or constrained while CPUs are offlined. A userspace daemon that pins a thread to a CPU must handle affinity failure and topology change. Driver code should not cache assumptions that a CPU remains online.

**Compatibility/backport:** this is scheduler-core implementation, not a new driver API. Backporting individual helpers without the locking/context changes is unsafe. Older LTS trees need their own scheduler implementation and stable backport review.

**Regression risks/validation:** CPU hotplug while changing task affinity, IRQ-thread migration, cpuset changes, RT priority workloads, lockdep and repeated online/offline cycles. The merge message is maintainer evidence for the race; detailed line-by-line behavior must be checked against the linked diff.

## 5. PREEMPT_RT and priority inversion

PREEMPT_RT changes how much kernel work can preempt and how interrupt handling/locking is implemented. Most interrupt handlers are threaded where supported; `spinlock_t` semantics are transformed to support sleeping/preemption constraints, while `raw_spinlock_t` remains a strict low-level primitive for contexts that require it.

Do not mechanically replace every spinlock with raw_spinlock. That would reintroduce long non-preemptible sections and defeat RT latency goals. Use raw locks only for very short regions where the core contract requires them (for example, low-level interrupt/timer or hardware state paths), and prove the lock is never held across sleep or unbounded work.

Priority inversion occurs when a high-priority task waits on a resource held by a lower-priority task while medium-priority work prevents the owner from running. PI-aware mutexes can boost the owner, but not every lock or hardware wait is PI-aware. A high-priority audio task waiting for a completion worker that is starved by CPU-bound tasks is not automatically fixed by making only the application FIFO.

Sources:
- [PREEMPT_RT theory](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/real-time/theory.rst)
- [lock types](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/locktypes.rst)
- [RT mutex design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/rt-mutex.rst)

## 6. Build an end-to-end latency budget

For a periodic audio stream, define the period deadline and each stage's allocation. Example only:

| Stage | Illustrative budget |
|---|---:|
| Device/DMA completion to IRQ observation | 80 µs |
| IRQ thread and completion processing | 120 µs |
| ALSA notification and task wakeup | 100 µs |
| Application scheduling and processing | 300 µs |
| Safety margin | 200 µs |
| Total | 800 µs |

These are hypothetical allocations, not hardware specifications. Real limits come from sample rate, period size, buffer depth, device timing and product requirements.

For NVMe, the objective is different: queue completion latency and tail behavior under load may matter more than a strict periodic deadline. For firmware IPC, include mailbox queueing, remote scheduling, firmware execution and response delivery. Avoid adding per-stage p99 values; measure end-to-end p99 and use stage traces to locate outliers.

## 7. Labs

### Lab A — observe scheduler and IRQ events

Run as root on a disposable test machine. Check availability first:

```bash
mountpoint -q /sys/kernel/tracing || sudo mount -t tracefs tracefs /sys/kernel/tracing
cd /sys/kernel/tracing
grep -E 'sched_wakeup|sched_switch|irq_handler_entry|irq_handler_exit' available_events
```

Enable only supported events in a private trace instance when possible. A simple system-wide capture:

```bash
sudo trace-cmd record -e sched:sched_wakeup -e sched:sched_switch \
  -e irq:irq_handler_entry -e irq:irq_handler_exit -- sleep 5
sudo trace-cmd report
```

Expected shape: scheduler wakeup/switch and IRQ entry/exit records with timestamps and CPU identifiers. Exact event fields and availability vary by kernel/config. Do not infer a lost interrupt from a missing trace record until event enablement and buffer loss are checked.

### Lab B — inspect IRQ routing

```bash
grep . /proc/interrupts | head -40
for f in /proc/irq/*/smp_affinity_list; do
    [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done | head -40
```

Expected shape: per-CPU interrupt counts and affinity lists for IRQs that expose the interface. Do not write affinity on production systems or managed vectors during this observational lab.

### Lab C — periodic userspace wakeup jitter

Create `jitter.c`:

```c
#define _GNU_SOURCE
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>

static int64_t ns(const struct timespec *t)
{
    return (int64_t)t->tv_sec * 1000000000LL + t->tv_nsec;
}

int main(void)
{
    struct timespec next, now;
    const int64_t period = 1000000; /* 1 ms */
    int64_t max_late = 0;
    clock_gettime(CLOCK_MONOTONIC, &next);

    for (int i = 0; i < 5000; i++) {
        next.tv_nsec += period;
        if (next.tv_nsec >= 1000000000L) {
            next.tv_sec++;
            next.tv_nsec -= 1000000000L;
        }
        int rc;
        do {
            rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
        } while (rc == EINTR);
        if (rc) { errno = rc; perror("clock_nanosleep"); return 1; }
        clock_gettime(CLOCK_MONOTONIC, &now);
        int64_t late = ns(&now) - ns(&next);
        if (late > max_late) max_late = late;
    }
    printf("period_ns=%lld iterations=5000 max_lateness_ns=%lld\n",
           (long long)period, (long long)max_late);
    return 0;
}
```

Build/run:

```bash
cc -O2 -Wall -Wextra -Werror jitter.c -o jitter
./jitter
```

Expected output shape: one line with the requested period, iteration count and observed maximum lateness. Values depend on machine load, timer resolution, power state and permissions; no fixed number is expected. This userspace experiment does not isolate scheduler latency from timer and userspace overhead.

### Lab D — compare scheduler behavior

If installed, run:

```bash
sudo cyclictest -m -p 80 -i 1000 -D 30s -q
sudo perf sched record -- sleep 5
sudo perf sched latency
```

Use only on a controlled test host. High RT priorities can starve system services; do not copy production priorities blindly. Record kernel config, PREEMPT model, CPU topology, affinity, governor, thermal state, command line and workload.

## 8. Failure-first scenarios and non-obvious challenges

1. **CPU hotplug during affinity update:** a task/IRQ thread is pinned to a CPU being offlined. Check scheduler fallback, managed IRQ behavior, cpuset constraints and userspace retry logic. Stress online/offline while changing affinity; run lockdep.
2. **IRQ thread starvation:** device status is asserted, but the threaded handler runs late behind higher-priority work. Check thread policy/priority, affinity, IRQF_ONESHOT masking, lock contention and whether the primary handler is repeatedly waking the thread.
3. **Priority inversion through a driver lock:** a FIFO audio thread blocks behind a low-priority worker holding a non-PI lock. Draw the lock graph; minimize critical sections; use appropriate PI-aware primitives only where semantics permit. Do not raise all priorities as a substitute.
4. **DMA completes but task misses deadline:** separate hardware completion, IRQ, deferred work, framework notification and task running. Inspect DMA ownership/barriers and trace loss before scheduler blame.
5. **Reset/removal races a threaded IRQ:** stop new device interrupts, mask/ack source, synchronize/free IRQ, cancel deferred work, terminate DMA and only then release referenced state. Ensure no worker can re-arm hardware after teardown begins.
6. **RT lock conversion exposes hidden sleep/atomic assumptions:** validate both RT and non-RT builds/configurations; never use raw locks to silence a warning without understanding why the path must be atomic.
7. **IRQ affinity improves one queue but harms another:** queue/vector locality can reduce cache bouncing but over-concentration increases runqueue and IRQ contention. Compare per-vector rates, queue depth, LLC misses and end-to-end tail latency.

### Failure modes to recognize

- Treating `irq_set_affinity_hint()` as a routing operation.
- Assuming `IRQF_ONESHOT` fixes a device's uncleared status bit.
- Sleeping in a primary hard-IRQ handler.
- Doing unbounded work in the hard handler or softirq.
- Pinning a task to an offline CPU and ignoring errors.
- Raising application priority while leaving its completion thread starved.
- Converting every `spinlock_t` to `raw_spinlock_t` for RT.
- Measuring only wakeup-to-running while ignoring device and firmware latency.

## 9. Observability, fault injection and validation plan

- Trace `sched_wakeup`, `sched_switch`, `sched_migrate_task`, IRQ entry/exit and driver semantic events. Preserve trace clock and per-CPU loss counters.
- Compare tracing disabled, attached-idle and active capture to quantify observer overhead.
- Stress CPU hotplug, affinity changes, cpuset updates, queue saturation, IRQ storms, runtime suspend/resume and device reset with outstanding descriptors.
- Use lockdep for lock ordering, KCSAN for data races, KASAN for lifetime bugs and KUnit for pure state/affinity policy helpers.
- Use kselftest or a hardware-specific integration test for hotplug/affinity and device recovery. Never run destructive fault injection on production devices.
- PREEMPT_RT validation must include IRQ-thread scheduling, lock contention, timer latency and the exact target kernel/config; a non-RT result does not establish RT behavior.

## 10. Design trade-offs

| Design | Latency | Throughput/power | Complexity and upstream fit |
|---|---|---|---|
| Hard IRQ does all work | Low handoff overhead in simple cases | Can harm system throughput; long atomic sections | Simple initially, poor for sleepable or heavy work |
| Threaded IRQ | Extra scheduling handoff | Allows sleepable processing and better preemptibility | Explicit priority/lifetime; common for complex devices |
| Workqueue | Additional queue/scheduler hop | Shares worker pools; can batch | Good for general deferred work, less direct control |
| Dedicated kthread | Explicit policy/affinity and queue | Persistent task/resource overhead | More lifecycle/backpressure complexity |
| Spread MSI-X vectors | More parallelism | Better aggregate throughput in many cases | Cross-CPU locality and IRQ balancing complexity |
| Concentrate vectors | Better locality in some pipelines | Can saturate one CPU | Requires measured queue and CPU topology |

A subsystem may reject a driver-specific scheduling knob because generic IRQ, scheduler, cpuset and managed-affinity mechanisms already own that policy. Duplicating it creates competing authorities and makes hotplug and isolation harder to reason about.

## 11. Exercises

- **Beginner:** explain the difference between runnable, running and blocked; identify which lab events establish each transition.
- **Intermediate:** build a timeline from IRQ entry to application execution. Add CPU, task identity, queue/stream sequence and reset generation.
- **Advanced:** design a queue-to-MSI-X affinity policy for a multi-queue PCIe device. Compare locality against CPU saturation under hotplug.
- **Staff:** investigate an audio p99 regression that appears only under PREEMPT_RT after runtime resume. Produce hypotheses, trace plan, lock graph, PM timeline and falsifiable acceptance criteria.
- **Capstone:** implement a driver state machine that stops new submissions, drains/aborts in-flight work, masks IRQ sources, synchronizes threaded handlers and retires memory safely across reset/remove.

## 12. References (pinned source baseline)

- [Scheduler core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c)
- [Fair scheduler](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/fair.c)
- [IRQ management](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/irq/manage.c)
- [Interrupt API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/interrupt.h)
- [Generic IRQ documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/genericirq.rst)
- [PREEMPT_RT theory](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/real-time/theory.rst)
- [Lock types](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/locktypes.rst)
- [RT mutex design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/rt-mutex.rst)
- [Scheduler urgent merge bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a)

**Validation status:** source links and lesson text were prepared; labs, compilation, trace capture, CPU hotplug, IRQ affinity writes, PREEMPT_RT, KUnit, kselftest, sanitizers and hardware experiments were not executed in this run.
