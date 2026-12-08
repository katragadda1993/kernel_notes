# Lesson 76 — CPU Hotplug, Scheduler Idle Balance, NOHZ, IRQ Affinity and Isolation

**Level:** Advanced / staff engineering · **Study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Path:** Core kernel/concurrency + architecture/power + driver lifecycle capstone.

## Learning objectives

By the end, explain CPU online/offline state transitions; distinguish scheduler affinity from IRQ affinity and cpuset policy; reason about housekeeping CPUs and NOHZ_FULL; trace tick, timer, RCU callback and work migration; design hotplug-safe per-CPU driver state; and build an evidence-based latency/power experiment.

## Why this matters

A CPU is not merely an execution slot. It owns per-CPU queues, timers, interrupt targets, scheduler runqueues, RCU callback state and often device-local work. Taking it offline is a distributed resource migration. A driver that pins a completion thread or timer to one CPU can silently break when that CPU is offlined. Conversely, moving all work to one housekeeping CPU may preserve isolation but create queueing, cache-line bouncing and power concentration.

Historically, CPU hotplug grew from processor power management and fault/service operations into a mechanism used by topology management, virtualization and workload isolation. NOHZ and tickless work evolved to reduce periodic overhead for idle and isolated CPUs. These facilities solve different problems: hotplug removes a CPU from scheduling; NOHZ suppresses selected scheduler ticks; isolation constrains unwanted work. None automatically guarantees deterministic latency.

## Architecture and contracts

```text
CPUHP request
   |
CPU hotplug state machine
   |-- scheduler: stop new placement, migrate runnable tasks
   |-- IRQ core: migrate/reject interrupt affinity as supported
   |-- timers/workqueues: migrate or cancel per-CPU work
   |-- RCU: maintain grace-period/callback progress
   |-- driver callbacks: quiesce per-CPU resources
   |
CPU leaves online mask / architecture teardown

NOHZ policy:
scheduler tick decision -> tick stop/restart -> timer dependencies
                         -> RCU needs/callback offload -> housekeeping CPU

IRQ path:
device -> interrupt controller -> irq affinity -> hardirq/thread
                                      -> NAPI/work/completion -> consumer
```

**Do not conflate masks.** `cpu_online_mask`, `cpu_present_mask`, `cpu_possible_mask`, task affinity, cpuset effective CPUs, IRQ affinity, and housekeeping masks have distinct semantics and update times. A CPU can be possible/present but offline. An IRQ's effective affinity may differ from the requested mask due to controller constraints.

### CPU hotplug lifecycle

The CPUHP framework executes ordered state callbacks. A callback's exact execution context and rollback behavior depend on the registered state and API. Design callbacks to be bounded, idempotent where possible, and correct on partial failure. Do not assume every callback can sleep: inspect the chosen state and API contract in the target release.

Driver pattern:
1. Stop admitting work that requires the departing CPU.
2. Redirect producers and IRQ/work targets to a surviving CPU or unbound mechanism.
3. Drain/cancel per-CPU work and synchronize callbacks.
4. Transfer state under explicit locking/RCU/refcount rules.
5. On failure, restore the old routing before returning an error.
6. On online, initialize resources before publishing the CPU as usable to that driver.

A per-CPU pointer is not safe merely because it came from `alloc_percpu()`: users need lifetime protection while hotplug callbacks migrate or free it.

### Scheduler affinity and IRQ affinity

Task affinity constrains where a task may run. `sched_setaffinity()`, cpusets and kernel affinity APIs interact with scheduler placement. IRQ affinity controls interrupt delivery where the irqchip supports it. Threaded IRQ affinity is also task placement, but hard-IRQ delivery and threaded handling are separate stages.

The v7.4-rc6 scheduler fix [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a) addresses a race between `set_cpus_allowed_ptr()` and CPU hotplug. The merge message explains an IRQ-thread path: IRQ affinity changes set `IRQTF_AFFINITY`, wake interrupt threads, and those threads update task affinity while CPU hotplug may concurrently change the valid CPU set. The patch restructures fallback selection and locking. This is a concrete reason not to hand-roll affinity migration without scheduler/CPUHP synchronization.

### NOHZ, housekeeping and RCU

NOHZ_IDLE suppresses periodic scheduler ticks on idle CPUs when possible. NOHZ_FULL targets CPUs running suitable userspace workloads with reduced kernel entry/tick interference, but requires housekeeping CPUs for work that cannot safely be left on isolated CPUs. Boot parameters and supported masks are architecture/configuration dependent; consult the target kernel's admin-guide.

Housekeeping is not simply “CPU 0”. Different housekeeping duties (timers, workqueues, scheduler, RCU, tick, managed IRQs) have distinct constraints. RCU callback offload (for example, `rcu_nocbs`) shifts callback processing but does not remove grace-period dependencies. A system can isolate a CPU yet still observe latency from IPIs, unavoidable interrupts, firmware activity, cache contention or shared memory fabric.

### Driver/SoC examples

- **Audio:** pinning a SoundWire/DMIC IRQ thread to CPU 3 is fragile if CPU 3 can be offlined. Period work, ALSA callbacks and DSP mailbox completions must be rerouted without losing sequence/order.
- **PCIe/NVMe:** MSI-X vectors, blk-mq queues and completion CPUs should be coordinated. Moving IRQs without moving queue affinity can add cross-CPU wakeups and cache misses.
- **DSP/remoteproc:** firmware doorbell IRQ may target an isolated CPU; ensure wake and completion paths remain serviced during CPUHP.
- **DMA:** CPU migration does not transfer DMA ownership. Keep descriptor ownership and DMA barriers independent from CPU placement.
- **Power:** concentrating housekeeping on one core may improve deep idle on isolated cores but raise that core's utilization, temperature and wake latency.

## API and source walkthrough

Pinned source references:
- [CPU hotplug documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/cpu_hotplug.rst)
- [CPU hotplug core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/cpu.c)
- [CPU isolation documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/cpu-isolation.rst)
- [NOHZ documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/timers/no_hz.rst)
- [Scheduler affinity implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c)
- [IRQ affinity implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/irq/manage.c)
- [RCU CPU-hotplug implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/rcu/tree.c)

Walkthrough checklist:
1. Find the CPUHP state registration and callback pair; record callback context and whether failure rolls back earlier states.
2. Follow `cpu_down()` through the CPUHP state machine and scheduler/architecture teardown. Do not assume a single driver callback represents the whole transition.
3. Trace `set_cpus_allowed_ptr()` and fallback selection. The Dec 6 merge shows why affinity and hotplug locking/order matters.
4. Trace IRQ requested/effective affinity and the IRQ-thread affinity update path.
5. Identify NOHZ tick-stop conditions and RCU callback dependencies; tick suppression is conditional, not an unconditional timer disable.
6. For a driver, locate every per-CPU timer, work item, IRQ thread, queue and pointer before enabling hotplug.

## Engineering choices

**Pinned IRQ/task placement vs managed/unbound placement:** explicit pinning gives locality and predictable cache ownership, but requires hotplug migration and can strand work. Managed IRQs and unbound workqueues simplify lifecycle and scaling, but placement can vary and add cross-CPU latency. Compare measured tail latency, throughput, cache locality, power and maintainability.

**Dedicated housekeeping cores vs shared housekeeping:** dedicated cores reduce interference on isolated CPUs but consume capacity and can become bottlenecks. Shared housekeeping improves utilization but creates noisy-neighbor effects. Choose from measured workload and interrupt rates, not a universal recipe.

**NOHZ_FULL vs ordinary scheduler tick:** NOHZ_FULL can reduce jitter for suitable workloads but increases setup complexity and does not eliminate kernel entry, IPIs, device interrupts or firmware interference. It is not a generic low-latency switch.

## Failure-first investigations

1. **CPU offline while IRQ affinity changes:** interrupt thread computes a fallback while the target CPU is leaving. Reproduce with repeated affinity updates and CPUHP cycling; inspect scheduler warnings, effective masks and IRQ thread state.
2. **Per-CPU timer/work stranded:** callback remains queued on a departing CPU or re-arms itself after migration. Audit timer/work cancellation, callback synchronization and CPUHP rollback.
3. **RCU callback starvation:** isolated/NOHZ_FULL CPU has callbacks but housekeeping configuration prevents timely progress. Inspect RCU stall reports, callback queues, grace-period progress and nocb kthreads.
4. **Audio period jitter after IRQ migration:** IRQ lands on housekeeping CPU under heavy networking load. Correlate IRQ timestamps, ALSA period callbacks, scheduler wakeups, cache misses and DSP mailbox sequence.
5. **PCIe queue imbalance:** MSI-X affinity moves but blk-mq queue mapping remains mismatched. Measure completions per CPU, remote wakeups, queue depth and tail latency.
6. **CPU hot-unplug during device reset:** driver teardown and CPUHP callback both mutate per-CPU queue state. Define one ownership/serialization protocol and test every interleaving.
7. **Isolation looks successful but jitter remains:** unavoidable IRQ/IPI, SMT sibling, firmware/SMI, shared cache/NoC or memory contention remains. Separate kernel-visible causes from platform mechanisms; do not claim the kernel counters observe all hardware noise.

## Labs (commands and expected observations)

These are reproducible inspection/experiment instructions. They were **not executed in this run**.

### Lab A — inventory topology and masks

```sh
uname -r
lscpu -e=CPU,ONLINE,NODE,SOCKET,CORE
for f in possible present online isolated; do
  printf '%-10s ' "$f"
  cat "/sys/devices/system/cpu/$f"
done
```

Expected: CPU topology rows and distinct masks. Exact CPU numbering/topology is machine-specific.

### Lab B — inspect IRQ distribution

```sh
cat /proc/interrupts
for f in /proc/irq/*/smp_affinity_list; do
  [ -r "$f" ] && printf '%s: %s\n' "$f" "$(cat "$f")"
done
```

Expected: interrupt counters by CPU and configured affinity lists. Effective delivery may be constrained by irqchip/managed IRQ policy; do not write affinity during this read-only lab.

### Lab C — inspect NOHZ/housekeeping configuration

```sh
cat /proc/cmdline
grep -E 'CONFIG_NO_HZ|CONFIG_RCU_NOCB_CPU|CONFIG_HOTPLUG_CPU' /boot/config-$(uname -r) 2>/dev/null || true
find /sys/devices/system/cpu -maxdepth 2 -name online -o -name offline
```

Expected: boot policy and available config symbols where distro config is installed. Absence of a config file is not proof that a feature is disabled.

### Lab D — controlled hotplug (disposable test host only)

First identify a non-boot-critical CPU, ensure console/SSH and recovery route remain on an online CPU, save original affinity, and stop latency-sensitive workloads. Only then, on a disposable machine/VM whose platform supports CPU hotplug:

```sh
cat /sys/devices/system/cpu/cpu1/online
# Offline/online is intentionally omitted from the default lab.
# If explicitly approved on a disposable target:
# echo 0 > /sys/devices/system/cpu/cpu1/online
# echo 1 > /sys/devices/system/cpu/cpu1/online
dmesg | tail -n 100
```

Expected: if supported and successful, the online mask changes and CPUHP callbacks run. Failure is platform/configuration dependent. Never run remotely without out-of-band recovery.

## Observability and validation

Use tracefs events available on the target kernel: scheduler switches/wakeup, IRQ handler/softirq, timer, workqueue, RCU, CPU idle and CPU frequency events. Discover first:
```sh
mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
grep -E 'sched|irq|timer|workqueue|rcu|cpu_idle' /sys/kernel/tracing/available_events
```
Preserve tracing state; avoid broad high-volume tracing during latency measurement. Correlate timestamps with CPU online transitions and IRQ effective affinity.

Validation plan: stress CPUHP against task/IRQ affinity updates; test managed and unmanaged IRQs; inject work/timer rearm at callback boundaries; run RCU torture on a test kernel; stress audio period delivery and PCIe queue completion; use lockdep, KCSAN, KASAN and ftrace where relevant. KUnit can test pure mask/state helpers; kselftest/hotplug tests exercise system behavior. Fault injection must target a disposable kernel. No results are claimed.

## Common mistakes

- Treating isolated CPUs as interrupt-free.
- Assuming task affinity and IRQ affinity are the same.
- Pinning all IRQs to CPU0 without measuring housekeeping saturation.
- Assuming CPUHP callbacks all run in sleepable context.
- Freeing per-CPU state before readers/work/IRQs are quiesced.
- Treating RCU callback offload as elimination of RCU dependencies.
- Moving an IRQ but not its queue, NAPI, work or consumer affinity.
- Using NOHZ_FULL as a substitute for real-time design and platform noise analysis.

## Exercises

**Beginner:** explain possible/present/online masks; inspect IRQ affinity; distinguish NOHZ_IDLE and NOHZ_FULL.

**Intermediate:** draw CPUHP ordering for a threaded DMA completion driver; propose safe timer/work migration; explain why IRQ affinity can be constrained.

**Advanced:** design a hotplug-safe multi-queue PCIe driver with MSI-X and blk-mq mapping; define rollback when one migration step fails; validate with CPUHP stress and tracing.

**Staff:** design an audio/DSP SoC isolation policy. Compare dedicated housekeeping, managed IRQs and unbound work. Define acceptance metrics for p99 period jitter, throughput, energy, RCU progress, hotplug recovery and device reset. Include firmware/always-on interrupt behavior as platform-specific evidence, not assumption.

## Source archaeology: facts vs interpretation

**Documented fact:** the scheduler merge message for bb8d40b explicitly describes IRQ affinity changes waking interrupt threads that then call `set_cpus_allowed_ptr()`, racing CPU hotplug.  
**Observed source contract:** CPUHP has ordered states/callbacks; scheduler and IRQ code maintain separate affinity mechanisms; NOHZ/RCU have independent housekeeping dependencies.  
**Engineering interpretation:** driver placement policy must be treated as a lifecycle dependency and tested under concurrent hotplug, reset and queue teardown.  
**Hypothetical proposal:** a driver could maintain an explicit generation-tagged CPU target and reject stale completions after migration; this is a design option, not a kernel API requirement.

## References

- [CPU hotplug guide](https://docs.kernel.org/core-api/cpu_hotplug.html)
- [CPU isolation guide](https://docs.kernel.org/admin-guide/cpu-isolation.html)
- [NOHZ guide](https://docs.kernel.org/timers/no_hz.html)
- [Scheduler documentation](https://docs.kernel.org/scheduler/index.html)
- [IRQ affinity documentation](https://docs.kernel.org/core-api/irq/irq-affinity.html)
- [RCU documentation](https://docs.kernel.org/RCU/index.html)
- [Scheduler/CPUHP merge commit bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a)

**Validation statement:** content and source links were authored; no build, kernel command, hotplug operation, tracing experiment, KUnit, kselftest, sanitizer or hardware test was run.
