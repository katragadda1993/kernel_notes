# Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control

**Source baseline:** Linux v7.4-rc6; source links are pinned to this tag.  
**Level:** Advanced → senior/staff.  
**Prerequisites:** Lessons 09, 122, 123 and 124.

## Learning objectives

1. Separate governor policy, scheduler utilization signals, CPUFreq policy constraints and hardware transitions.
2. Trace schedutil from scheduler utilization updates through rate limiting to driver callbacks.
3. Explain PELT, frequency invariance and CPU capacity without treating them as direct measurements of completed work.
4. Diagnose latency, stale signals, shared-policy behavior, hotplug and thermal interactions.
5. Build validation that distinguishes scheduler delay, frequency transition delay, fabric starvation and firmware arbitration.

## Motivation and history

Fixed-frequency operation is predictable but wastes energy at idle or leaves performance unused under load. Userspace governors can incorporate product policy but add sampling and scheduling delay. Kernel governors use kernel-observed load; schedutil is integrated with scheduler utilization updates to reduce the gap between observed demand and a frequency request.

This is not simply “utilization multiplied by maximum frequency.” Scheduler utilization is filtered and capacity-aware; CPUFreq resolves limits; the driver may perform synchronous, deferred or firmware-mediated transitions. Actual hardware frequency may lag or differ from the request.

**Documented fact:** schedutil is the scheduler-driven CPUFreq governor and consumes scheduler utilization signals.  
**Observed implementation:** scheduler utilization update hooks invoke registered governor callbacks; the governor applies rate limits and requests a policy frequency.  
**Engineering interpretation:** a fast control path reduces one source of delay but cannot guarantee application deadlines.

## Architecture and data flow

```text
task execution / wakeup / scheduler accounting
                 |
                 v
        PELT utilization signals
                 |
                 v
      schedutil update_util callback
                 |
       rate limit / tunables / limits
                 |
                 v
       CPUFreq policy target request
                 |
        CPUFreq core resolution
                 |
                 v
 driver: fast_switch / target_index /
        setpolicy / firmware interface
                 |
                 v
 clocks + voltage + firmware + silicon
                 |
                 v
 actual frequency / capacity / throughput
```

At least four time domains matter: PELT update cadence, governor update/rate-limit cadence, driver/firmware transition latency, and the application/device deadline. A high request may still be capped by thermal policy, QoS or firmware arbitration.

## Pinned upstream source map

- [schedutil governor](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/cpufreq_schedutil.c)
- [scheduler source](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/sched)
- [CPUFreq core and drivers](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/cpufreq)
- [CPUFreq public header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/cpufreq.h)
- [CPUFreq documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/pm/cpufreq.rst)
- [Scheduler documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/scheduler)

Do not silently substitute current master or a vendor tree for the pinned source.

## Call-path walkthrough

The exact call graph depends on architecture, scheduler event and governor mode; verify it in the pinned source.

1. Scheduler accounting updates task/runqueue utilization using PELT. PELT is an exponentially decaying average, not an instantaneous busy counter.
2. Scheduler utilization update hooks invoke the registered CPUFreq update-util callback for the relevant CPU/policy.
3. schedutil derives a utilization signal and capacity reference, applies tunables and policy bounds, and decides whether an update is warranted.
4. Rate limiting suppresses excessive transitions. It trades responsiveness for lower transition churn; effective timing depends on transition latency and configuration.
5. The governor submits a request through the CPUFreq policy interface. The core resolves min/max constraints and driver capabilities.
6. A valid fast-switch driver can change the operating point in the constrained atomic/non-sleeping path. A sleepable target path can perform slower clock, regulator or firmware operations.
7. Transition notification/readback and scheduler frequency/capacity accounting are separate from the original requested value.

### PELT and frequency invariance

PELT tracks utilization over time. A task that just became runnable may initially have a small historical average; sustained demand accumulates. Frequency invariance attempts to make utilization/capacity accounting comparable across CPUs operating at different frequencies. Architecture support and scheduler configuration matter.

Do not equate task utilization with userspace CPU percentage, capacity with IPC, requested frequency with measured frequency, or CPU throughput with memory/NoC throughput.

## Design alternatives

**Scheduler-integrated schedutil:** low control-loop delay and direct scheduler signals; costs include scheduler fast-path complexity, callback-context restrictions and dependence on utilization/capacity semantics.

**Periodic or userspace policy:** easier coarse-grained inspection and external policy composition; costs include sampling aliasing, wakeup overhead and delayed response to short bursts.

A simple “force maximum CPU frequency whenever audio starts” policy may waste power, increase thermal load and contend with other shared-domain consumers. It also cannot solve a NoC or DMA bottleneck.

## SoC example: audio DSP and shared fabric

An audio path may involve a host CPU preparing descriptors, a DSP processing periods, DMA moving samples and an interconnect shared with display/storage.

- schedutil controls CPU policy based on CPU scheduler demand.
- DSP firmware may have an independent performance request.
- devfreq/ICC may govern fabric throughput.
- thermal cooling may cap CPU/DSP/GPU resources.
- ALSA period deadlines depend on the complete path, not CPU frequency alone.

Correlate period completion, IRQ-to-thread wakeup, runnable-to-running delay, CPUFreq request/transition, DSP response, DMA residue and interconnect counters. Align timestamp domains before assigning blame.

## Concurrency, lifetime and failure-first analysis

1. **CPU hotplug versus governor callbacks:** policy membership and callback registration must be serialized. A callback must not use per-CPU/policy state after teardown. Stress online/offline while changing governor and limits.
2. **Thermal/QoS limit races:** a governor request may race a new constraint. Validate that the core resolves the effective request and that the driver does not assume an unbounded target is achievable.
3. **Transition latency and stale readback:** firmware may acknowledge a request before hardware settles. Define whether the driver reports requested, commanded or measured frequency.
4. **Suspend/resume:** cached policy state can diverge from silicon after power loss. Reapply or reconcile the operating point; see Lesson 124 and its force-target-on-resume source investigation.
5. **Shared policy:** one CPU's load can affect a cluster-wide frequency. Per-CPU utilization, shared clocks and asymmetric capacities complicate attribution.
6. **Audio/DSP deadline failure:** CPU utilization can look low while a device waits on DMA, firmware or fabric. CPU PELT alone cannot reveal every external queue's pressure.

Common failures: treating PELT as instantaneous load; confusing policy bounds with hardware limits; ignoring transition latency; assuming fast_switch may sleep; forgetting shared-policy topology; treating sysfs current frequency as universal ground truth; changing governor without recording active driver and policy membership.

## Runnable lab 1 — PELT-like decay model

This userspace C11 model is illustrative. It is not the kernel's exact fixed-point PELT implementation and does not emulate schedutil.

```sh
cat > pelt_model.c <<'EOF'
#include <stdio.h>
int main(void)
{
    double avg = 0.0;
    const double alpha = 0.25;
    const double samples[] = {1, 1, 1, 0, 0, 0};
    unsigned int i;
    for (i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
        avg = avg * (1.0 - alpha) + samples[i] * alpha;
        printf("sample=%u demand=%.2f avg=%.4f\n",
               i, samples[i], avg);
    }
    return 0;
}
EOF
cc -std=c11 -Wall -Wextra -Werror -O2 pelt_model.c -o pelt_model
./pelt_model
```

Expected output:

```text
sample=0 demand=1.00 avg=0.2500
sample=1 demand=1.00 avg=0.4375
sample=2 demand=1.00 avg=0.5781
sample=3 demand=0.00 avg=0.4336
sample=4 demand=0.00 avg=0.3252
sample=5 demand=0.00 avg=0.2439
```

This demonstrates smoothing/decay only. Kernel PELT uses its own period accounting, fixed-point arithmetic and entity/runqueue semantics.

## Runnable lab 2 — read-only machine inspection

```sh
uname -a
cat /sys/devices/system/cpu/cpufreq/policy*/scaling_driver 2>/dev/null
cat /sys/devices/system/cpu/cpufreq/policy*/scaling_governor 2>/dev/null
cat /sys/devices/system/cpu/cpufreq/policy*/scaling_min_freq 2>/dev/null
cat /sys/devices/system/cpu/cpufreq/policy*/scaling_max_freq 2>/dev/null
cat /sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq 2>/dev/null
cat /sys/devices/system/cpu/cpufreq/policy*/related_cpus 2>/dev/null
```

Expected: attributes appear for policies exposed by the platform. No policy files may exist on systems without CPUFreq; that is not a lab failure. Values are commonly kHz. scaling_cur_freq is driver-reported on some platforms and is not universally a hardware counter.

Optional tracing, if tracefs events are available:

```sh
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
grep -E 'power:cpu_frequency|sched:sched_switch|sched:sched_wakeup' /sys/kernel/tracing/available_events
```

Do not change governors or frequency limits on a production system for this introductory lab.

## Debugging scenarios

**A. Short audio bursts underrun despite low average CPU load.** Measure burst duration, IRQ-to-wakeup and wakeup-to-run latency, governor update/rate-limit delay, actual transition latency, DSP state and DMA progress. A low PELT average can coexist with a deadline-critical burst.

**B. Requested frequency is high but throughput falls.** Check thermal maximum, CPUFreq QoS, firmware arbitration, frequency readback semantics, CPU affinity/capacity, memory bandwidth and interconnect contention. A request alone does not prove driver failure.

**C. Governor switch or CPU offline triggers a crash.** Inspect callback registration/removal, policy membership, per-CPU references and hotplug ordering. Ensure callbacks are drained before policy-private memory is freed; use lockdep/KCSAN where available.

## Observability and validation plan

- Record governor, driver, policy related_cpus, min/max and transition latency.
- Correlate scheduler wakeup/switch events with CPU frequency transition trace events.
- Use perf stat for cycles/instructions/task-clock where available; account for counter frequency scaling.
- Compare requested frequency, driver-reported current frequency and independent hardware telemetry where documented.
- Stress CPU hotplug, governor switching and thermal-limit changes in a disposable environment.
- Use KUnit for suitable pure helpers; kselftest for sysfs/policy lifecycle; KCSAN for races; lockdep for lock ordering.
- Fault-inject firmware timeout only where the driver provides a safe test mechanism.
- For audio, measure XRUNs, period slack, DMA pointer progression and DSP/NoC counters together.

## Exercises

**Beginner:** Explain PELT average versus instantaneous utilization. Identify the CPUFreq driver, governor and policy on a Linux machine.

**Intermediate:** Trace update-util registration/unregistration in v7.4-rc6. Explain how a thermal maximum affects a governor request. Design a trace timeline from wakeup to transition.

**Advanced:** Analyze hotplug racing with callback teardown. Design shared-cluster policy for asymmetric CPUs/shared voltage rails. Explain why audio XRUN diagnosis cannot rely on CPU utilization alone. Propose a test matrix for firmware timeout, suspend/resume and thermal-cap changes.

## References

- Linux v7.4-rc6 schedutil and scheduler source links above.
- [CPUFreq admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/pm/cpufreq.rst)
- [Scheduler documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/scheduler)
- [CPUFreq header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/cpufreq.h)
- Lesson 123: thermal pressure and scheduler capacity.
- Lesson 124: CPUFreq driver transitions and resume recovery.

**Validation status:** commands and expected output are provided; no compilation, execution, trace capture, KUnit, kselftest, firmware experiment or hardware result is claimed.
