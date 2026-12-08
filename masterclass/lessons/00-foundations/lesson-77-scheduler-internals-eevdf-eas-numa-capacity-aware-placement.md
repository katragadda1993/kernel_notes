# Lesson 77 — Scheduler Internals, EEVDF, EAS, NUMA and Capacity-Aware Placement

**Level:** Advanced / staff engineering · **Study time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Path:** Core kernel/concurrency + architecture/performance + SoC/driver lifecycle capstone.

## Learning objectives

After this lesson, you should be able to:
- Trace task creation, wakeup, enqueue, selection, context switch and migration through the scheduler.
- Explain EEVDF's virtual-time/deadline model and why "CFS = pick the smallest vruntime" is an incomplete description of current fair scheduling.
- Distinguish scheduling class, runqueue, scheduling domain, CPU capacity, frequency capacity and NUMA locality.
- Explain how Energy Aware Scheduling uses an energy model and why it is not a universal energy oracle.
- Diagnose why moving a task to a nominally faster CPU can worsen completion time or energy.
- Coordinate task placement with IRQs, DMA completion, audio periods, DSP firmware and memory locality.
- Design experiments that separate scheduler policy from hardware, firmware, cache and memory-fabric effects.

## Why scheduler decisions are SoC decisions

A task's execution cost is not just its instruction count. Placement changes cache warmth, migration cost, memory locality, contention on shared execution resources, CPU frequency, thermal headroom, interrupt interference and power-domain residency. A "bigger" CPU can be slower for a short cache-hot task if migration and cold-cache penalties dominate. A LITTLE CPU can be more energy-efficient for background work, but can miss a hard audio deadline if capacity or frequency is insufficient.

The scheduler therefore solves a constrained, continuously changing placement problem. It does not know every device's DMA state, every firmware queue or every board-level rail measurement. Driver engineers must expose correct topology and constraints rather than trying to compensate with arbitrary affinity pinning.

## Historical and design context

Linux scheduling evolved from a global runqueue toward per-CPU runqueues and scheduling domains to improve SMP scalability. The fair scheduler historically used CFS's virtual runtime ordering. EEVDF (Earliest Eligible Virtual Deadline First) changes fair-task selection: eligibility is based on lag relative to virtual time, and eligible tasks are ordered by virtual deadline. This supports latency-sensitive service while preserving proportional fairness. The scheduler's public interfaces and policy semantics are more stable than its internal implementation; never build an out-of-tree driver around private runqueue layout.

Energy Aware Scheduling adds topology/energy-model information to placement on supported systems. Capacity-aware scheduling is important on asymmetric systems (for example, ARM big.LITTLE), where equal CPU time does not imply equal work completed. NUMA adds a separate locality dimension: CPU placement and memory placement can disagree.

## Architecture and data flow

```text
wakeup source (IRQ / timer / syscall / completion)
        |
try_to_wake_up() -> select_task_rq() / class-specific placement
        |
target rq lock -> enqueue_task() -> reschedule decision
        |
scheduler_tick / wakeup preemption / schedule()
        |
class pick_next_task() -> fair EEVDF selection
        |
context switch -> task executes on selected CPU
        |
periodic/newidle balancing, active balancing, NUMA balancing
        |
migration: detach from source rq -> attach to destination rq
```

This is a conceptual map, not one unconditional call chain: wakeup flags, task state, scheduling class, affinity, CPU availability and kernel configuration select different paths.

### Per-CPU runqueues and scheduling classes

Each CPU has a runqueue protected by scheduler locking. Scheduling classes provide class-specific enqueue, dequeue, pick-next and balancing behavior. Stop, deadline, real-time, fair and idle classes have different semantics and precedence. A task's policy (for example SCHED_FIFO, SCHED_DEADLINE or normal fair scheduling) matters before reasoning about EEVDF.

A wakeup does not mean immediate execution. The task must be runnable, eligible under its class, allowed on a CPU, and selected when scheduling occurs. IRQ-disabled regions, higher-priority work, preemption rules and runqueue contention all affect observed latency.

### EEVDF: eligibility before virtual deadline

For fair tasks, reason about two concepts:
- **Lag / eligibility:** whether a task is owed service relative to the fair runqueue's virtual time.
- **Virtual deadline:** the task's virtual-time deadline derived from its requested slice and weight.

The conceptual policy is: choose an eligible task with the earliest virtual deadline. Weight controls proportional service; slice/deadline influences latency. Do not simplify this to "lowest vruntime always wins." The implementation contains placement, lag accounting, delayed dequeue and hierarchical group-scheduling details. See the pinned `kernel/sched/fair.c`; field names and helper details are implementation, not driver ABI.

### Capacity and asymmetric CPUs

CPU capacity is a scheduler model of relative compute capability, not a guaranteed GHz value or benchmark score. Frequency invariance and architecture capacity signals help normalize utilization across CPUs and frequency states. Capacity can change with frequency and thermal pressure. A CPU with higher nominal capacity may have less available capacity under thermal throttling or contention.

Important distinction:
- CPU capacity: scheduler's relative compute model.
- Utilization: estimated runnable demand.
- Frequency: current/requested operating point.
- Thermal pressure: capacity unavailable due to thermal constraints.
- Energy model: estimated energy for modeled operating points and utilization.
These are related but not interchangeable.

### EAS and energy model

EAS compares placement choices using an energy model when the platform has suitable topology/energy-model data and scheduler configuration. It aims to select a placement that meets performance needs with lower modeled energy. It cannot predict arbitrary board-level power, unmodeled accelerators, memory-controller traffic or firmware behavior. A missing/inaccurate energy model can make energy-aware placement unavailable or misleading.

Compare:
1. **Capacity-first / utilization-driven placement:** simpler, lower model dependency, often good for performance; may waste energy by keeping work on high-capacity CPUs.
2. **EAS energy-aware placement:** can reduce modeled energy on heterogeneous systems; depends on accurate topology, capacity and energy model and can make different choices as utilization changes.
3. **Explicit affinity / cpuset partitioning:** deterministic workload isolation; brittle under hotplug, thermal changes and shared resource contention.

Do not assert one is universally superior. Measure latency tails, throughput, fairness, energy and thermal behavior.

### NUMA locality and memory

NUMA placement has at least two decisions: where a task runs and where its pages reside. First-touch policy, memory policy, automatic NUMA balancing, cpusets and migration can affect locality. A task moved to a remote node may suffer remote memory latency and interconnect contention. Conversely, moving a task toward its memory can overload a small CPU cluster.

For DMA-capable devices, CPU NUMA locality does not automatically define DMA reachability. DMA masks, IOMMU domains, device NUMA node, peer-to-peer topology and cache coherency are separate contracts. Use DMA APIs; never derive a DMA address from a NUMA node or CPU physical address.

## Source/API walkthrough (v7.4-rc6 pinned)

- [Scheduler core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c): wakeup, scheduling, affinity and migration orchestration.
- [Fair scheduler / EEVDF](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/fair.c): fair enqueue, selection, lag/deadline and balancing.
- [Scheduler domains](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/topology.c): topology and balancing domains.
- [Capacity and energy placement](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/): inspect EAS/capacity helpers in this pinned tree; do not copy private interfaces into drivers.
- [Scheduler documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/scheduler)
- [Energy model documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/energy-model.rst)
- [NUMA memory policy documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/mm/numa_memory_policy.rst)

Useful user interfaces (availability depends on architecture/configuration): `sched_setaffinity(2)`, cpuset cgroup, `/proc/<pid>/status` Cpus_allowed_list, `/proc/schedstat`, `/sys/devices/system/cpu/cpu*/cpu_capacity` where exposed, `/sys/devices/system/node/`, `numactl`, `perf sched`, tracefs `sched_wakeup`, `sched_switch`, `sched_migrate_task` and `sched_stat_runtime`.

### Wakeup and placement reasoning

A device completion may wake a task from hard IRQ, threaded IRQ, NAPI, tasklet/softirq or workqueue context. The wakeup CPU may be selected for locality or availability; the consumer may then migrate. Measure the whole chain:
1. Device interrupt timestamp and effective IRQ affinity.
2. Hard/threaded handler and deferred completion timestamp.
3. Task wakeup and sched_switch timestamp.
4. Consumer execution CPU and runqueue delay.
5. Memory locality/cache misses and end-to-end completion.

A low scheduler wakeup delay does not prove the device delivered data on time. Conversely, a late application callback may be caused by firmware, DMA, IRQ moderation, queue backpressure or userspace scheduling.

## Practical SoC examples

### Audio / SoundWire / DMIC

A 48 kHz period of 240 frames is 5 ms. The deadline is an end-to-end pipeline budget, not a scheduler timeslice. The codec/DSP/DMIC may use DMA cyclic periods; completion IRQ, ALSA period callback, DSP IPC and userspace wakeup each add latency. Pinning every stage to one big CPU can reduce migration but increase cache contention and energy. Moving the userspace client to a LITTLE CPU can save energy but risk XRUNs under load. Correlate `snd_pcm_period_elapsed()`, DMA residue, IRQ, DSP sequence number and scheduler trace; never infer lost audio solely from a late userspace wakeup.

### PCIe / NVMe

MSI-X vector affinity, blk-mq hardware/software queue mapping, completion CPU and application CPU placement should be evaluated together. A completion on CPU 2 followed by a consumer on CPU 6 may incur cross-CPU wakeups/cache movement; forcing both onto one CPU can create IRQ/softirq contention. Queue mapping is not a driver-private replacement for scheduler policy.

### DSP / remoteproc

A mailbox IRQ can wake a worker, which validates firmware generation and completes a request. CPU migration must not reorder request IDs or weaken DMA ownership. Firmware queue depth/backpressure and shared interconnect traffic may dominate latency even when scheduler placement is ideal.

### DMA and IOMMU

The scheduler migrates tasks, not device ownership. Descriptor publication barriers, DMA map/unmap and completion synchronization remain required. On non-coherent systems, cache maintenance requirements are defined by the DMA API and architecture. Do not use CPU affinity as a cache-coherency fix.

## Three non-obvious failure-first investigations

1. **Fast CPU, slower request:** task migrates to a high-capacity CPU but p99 worsens. Check cold caches, remote NUMA pages, frequency ramp, thermal pressure, IRQ source CPU and shared LLC/NoC contention. Compare pinned and unpinned runs without changing multiple variables.
2. **Audio XRUN after IRQ tuning:** moving MSI/DMIC IRQ to a quiet CPU increases cross-cluster memory traffic or delays the ALSA worker. Trace IRQ → DMA completion → period callback → userspace wakeup and correlate DMA residue and DSP sequence.
3. **NUMA migration during device I/O:** task/page migration or memory pressure overlaps a device's pinned/mapped buffers. Confirm page pinning, mapping lifetime, IOMMU mapping and device quiescence; task migration itself is not permission to move/free DMA memory.
4. **Thermal feedback oscillation:** EAS placement and schedutil frequency response interact with thermal pressure, causing work to bounce between clusters. Observe capacity, frequency, thermal cooling state and migration events over a steady workload.
5. **Hotplug/affinity race:** CPU offline overlaps IRQ-thread affinity update and queue teardown. Use CPUHP-aware APIs and synchronization; do not retain raw CPU pointers or assume requested IRQ mask equals effective mask.

## Observability and validation

### Lab A — topology and capacity inventory (read-only)

```sh
uname -a
lscpu -e=CPU,ONLINE,NODE,SOCKET,CORE,MAXMHZ,MINMHZ
for f in /sys/devices/system/cpu/cpu[0-9]*/cpu_capacity; do
    [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done
find /sys/devices/system/node -maxdepth 2 -type f \( -name cpulist -o -name distance \) -print
```

Expected: CPU topology table; capacity files may be absent on some systems. Absence is not proof of homogeneous hardware.

### Lab B — affinity and scheduler trace inventory

```sh
pid=<existing-test-pid>
grep -E 'Cpus_allowed_list|Mems_allowed_list' /proc/$pid/status
cat /proc/schedstat | head
sudo perf sched record -- sleep 5
sudo perf sched timehist
```

Expected: allowed CPU/node masks and a scheduler timeline if perf permissions/events are available. This is a measurement template, not a claimed result. Do not change affinity of production or real-time tasks.

### Lab C — tracepoint availability

```sh
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
grep -E 'sched_(wakeup|switch|migrate_task|stat_runtime)' \
  /sys/kernel/tracing/available_events
```

Expected: matching event names on kernels/configurations that expose them. If absent, inspect CONFIG options and trace event inventory rather than assuming the event exists.

For controlled experiments, capture before/after deltas and use the same workload, warm-up, CPU frequency policy, thermal starting condition and run duration. Measure p50/p95/p99 latency, throughput, migrations, context switches, cache misses, CPU frequency, temperature, energy and fairness. Record kernel commit, config, firmware and topology.

## Concurrency, lifetime and error handling

- Runqueue locks and scheduler internal locking are private implementation. Drivers must not take scheduler locks or inspect `task_struct` internals to force placement.
- Affinity masks can change due to cpuset updates, CPU hotplug and managed IRQ policy. Always handle effective placement and retry/error outcomes.
- Per-CPU work, timers and IRQ threads require explicit CPUHP lifetime handling; a CPU number is not a stable object reference.
- EAS/energy-model data may be unavailable or incomplete. Treat fallback behavior as expected; do not assume an energy-aware decision was made.
- NUMA page migration, device page pinning and DMA mapping lifetimes must be coordinated through their own APIs.
- Instrumentation adds overhead and can perturb short latency measurements. Compare trace-enabled and minimally instrumented runs.

## Debugging checklist

- Is the task runnable, blocked, throttled, or waiting on I/O/firmware?
- Which scheduling class/policy applies?
- What are its effective cpuset and affinity masks?
- Which CPU received the IRQ, and where did the thread/work execute?
- Did the task migrate? Was the destination capacity/thermal pressure different?
- Are its pages local to the CPU? Did memory policy or NUMA balancing migrate them?
- Is the bottleneck scheduler delay, cache/memory, DMA, firmware, interconnect or userspace?
- Did CPU hotplug, runtime PM or reset overlap the operation?

## Exercises

**Beginner**
1. Explain EEVDF eligibility and virtual deadlines without saying simply "lowest vruntime wins."
2. Distinguish CPU capacity, utilization, frequency and thermal pressure.
3. Use Lab A to describe the topology visible on a test machine.

**Intermediate**
4. Use Lab B on a synthetic CPU-bound and wakeup-heavy workload; compare migrations and runqueue delay.
5. Trace an audio-like periodic producer/consumer pair and identify the end-to-end deadline budget.
6. Explain why task affinity does not control the device's MSI-X destination.

**Advanced**
7. Compare capacity-first, EAS and cpuset partitioning for a heterogeneous SoC; define measurable acceptance criteria.
8. Diagnose a p99 regression after moving a PCIe completion IRQ and NVMe consumer to different clusters.
9. Design a NUMA-aware accelerator userspace queue while keeping DMA/IOMMU lifetime independent of task placement.

**Staff / maintainer**
10. Propose a reproducible EAS regression report that separates model error, thermal pressure, memory locality and IRQ interference. State which kernel traces and platform telemetry are necessary.
11. Review a driver patch that pins a completion kthread to a CPU. Identify hotplug, cpuset, RT, isolation and teardown risks; propose a subsystem-friendly alternative.

## Knowledge check

1. What is the difference between EEVDF eligibility and virtual deadline?
2. Why is CPU capacity not equal to current frequency?
3. When can EAS make a different decision from capacity-first placement?
4. Why can a faster CPU worsen a memory-bound task?
5. Why must IRQ affinity and task affinity be measured separately?
6. What does a CPUIdle residency counter fail to tell you about device/SoC energy?
7. Why does NUMA locality not determine DMA reachability?
8. Which evidence would distinguish scheduler delay from firmware completion delay?

## References

All source links above are pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Also consult the kernel scheduler documentation, energy-model documentation, perf documentation and the target architecture's capacity/frequency invariance implementation. Internal scheduler fields and callbacks are not stable driver APIs.

**Validation status:** labs are instructions only. No kernel build, perf recording, affinity mutation, NUMA migration, audio/PCIe/DSP hardware test, KUnit, kselftest, sanitizer, energy measurement or physical platform experiment was executed for this lesson.
