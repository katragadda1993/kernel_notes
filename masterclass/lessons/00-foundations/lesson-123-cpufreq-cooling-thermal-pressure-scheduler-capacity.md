# Lesson 123 — CPUFreq Cooling, Thermal Pressure and Scheduler Capacity

**Track:** SoC power/performance, scheduler, driver lifecycle  
**Source baseline:** Linux v7.4-rc6 (all links below are tag-pinned)  
**Level:** Advanced → Senior/Staff  
**Status:** Instructional lesson; labs are not claimed as executed.

## Learning objectives

By the end, you should be able to:

1. Trace a thermal cooling request into a CPUFreq policy constraint and distinguish requested, policy-effective and hardware-observed frequency.
2. Explain why a frequency cap changes available CPU capacity and how thermal pressure communicates that loss to scheduler capacity accounting.
3. Distinguish frequency invariance, maximum-frequency scaling, thermal pressure and utilization; they are related but not interchangeable.
4. Reason about shared CPUFreq policies, CPU hotplug, asynchronous transitions and policy lifetime.
5. Design experiments that correlate thermal events, scheduler placement, CPU frequency, DSP/NoC behavior and audio deadlines.
6. Compare software cooling, scheduler-aware capacity reduction and firmware-owned arbitration without assuming one mechanism solves every bottleneck.

## 1. Why this layer exists

A thermal governor can request a lower CPU cooling state, but the scheduler still needs a realistic view of how much compute a CPU can deliver. If policy limits reduce the maximum operating point while scheduler capacity remains modeled as if the CPU were unconstrained, task placement and utilization decisions can become optimistic.

Thermal pressure is a scheduler-facing signal for capacity unavailable because of thermal throttling. It is not a temperature reading, a frequency measurement, or a direct actuator command. The scheduler consumes a capacity model; CPUFreq and platform drivers manage performance constraints and hardware transitions.

Historically, CPUFreq policy management and scheduler capacity/invariance evolved as separate concerns: CPUFreq exposes operating-point policy and transitions; scheduler capacity describes relative compute capability for placement and load balancing. Thermal pressure connects a loss of available capacity to scheduler reasoning. The exact implementation is architecture- and configuration-dependent; inspect the pinned source rather than assuming every platform reports identical signals.

## 2. Vocabulary: do not collapse the signals

- **CPUFreq policy:** shared control object for one or more CPUs with common frequency constraints and driver operations.
- **Policy maximum:** upper bound currently permitted by policy (possibly affected by cooling, QoS, userspace limits, firmware and hardware).
- **Requested frequency:** target submitted to a driver/governor.
- **Observed frequency:** value reported by hardware/driver; may lag a request or be approximate.
- **CPU capacity:** scheduler's normalized estimate of compute capacity.
- **Thermal pressure:** capacity unavailable due to thermal throttling, represented in scheduler capacity accounting.
- **Frequency invariance:** scaling of utilization signals to make comparisons meaningful across frequency changes; it does not itself guarantee that a task can meet a deadline.
- **Utilization:** estimated workload demand, not a direct instruction count or deadline guarantee.

A policy cap can be in place while a CPU is idle; the cap does not imply that all CPUs are actively running at the capped frequency. Likewise, a frequency readback alone does not prove the scheduler's capacity signal has been updated correctly.

## 3. Architecture and data flow

```text
Thermal sensor -> thermal zone/trip -> governor
                                  |
                                  v
                         CPUFreq cooling device
                                  |
                                  v
                       CPUFreq policy constraints
                                  |
                     driver / firmware / hardware
                                  |
                    transition and limit information
                                  |
                                  v
                   architecture + scheduler capacity
                                  |
                placement / load balancing / utilization
```

This is a conceptual dependency map, not a claim that every platform uses one synchronous call chain. Some drivers are fast-switch capable; others use deferred work or firmware transactions. Thermal pressure update mechanisms and frequency invariance paths vary by architecture and kernel configuration.

### SoC example

A big.LITTLE SoC has two CPUFreq policies: a little cluster and a big cluster. A thermal event caps the big-cluster policy. The scheduler must avoid treating the big CPUs as if their original maximum capacity were still available. But if a DSP audio pipeline is late because the memory interconnect is saturated, moving CPU work to a less-throttled cluster may not restore DMA service latency. Correlate CPU capacity and placement with ICC/NoC votes, DSP clock, DMA completion and ALSA period deadlines.

## 4. Source map and call-path investigation (v7.4-rc6)

Use these exact sources:

- [CPUFreq core](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/cpufreq)
- [CPUFreq cooling](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/cpufreq_cooling.c)
- [CPUFreq public header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/cpufreq.h)
- [Thermal API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/thermal.h)
- [Scheduler topology/capacity headers](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/sched)
- [Scheduler capacity implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/sched)
- [Arm64 topology and capacity](https://github.com/torvalds/linux/tree/v7.4-rc6/arch/arm64/kernel)
- [Scheduler capacity documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/scheduler)

Investigation sequence:

1. Find CPUFreq policy creation and the driver's policy initialization path. Record policy CPUs, related CPUs, min/max and transition capabilities.
2. Follow CPUFreq cooling registration and its cooling-state-to-frequency mapping. Verify whether the provider uses a frequency table, OPP-derived mapping or another contract.
3. Inspect how cooling applies a policy maximum constraint. Do not assume a cooling state equals a fixed MHz value across all silicon revisions or policy tables.
4. Follow the driver transition path. Determine whether the target is applied synchronously, by a worker, by firmware or by hardware autonomous control.
5. Inspect architecture-specific scheduler capacity and thermal-pressure updates. Identify which measured/derived values feed the scheduler and when they are refreshed.
6. Inspect CPU hotplug and policy teardown. A policy's CPU mask can change; cached CPU identifiers and policy pointers need valid lifetime rules.

Useful commands:

```bash
git checkout v7.4-rc6
git grep -n "cpufreq_cooling" drivers/thermal
git grep -n "thermal_pressure" kernel/sched arch
git grep -n "arch_scale_cpu_capacity" arch kernel
git grep -n "freq_qos" drivers/cpufreq drivers/thermal
git log --oneline -- drivers/thermal/cpufreq_cooling.c
git blame drivers/thermal/cpufreq_cooling.c
```

**Source archaeology discipline:** use blame/log to locate the introduction and subsequent fixes for each mapping/update path. The code proves current behavior in the pinned tree; commit messages may document motivation. Any explanation about proprietary cluster firmware or silicon policy remains unknown unless public evidence documents it.

## 5. Shared policies and CPU hotplug

A CPUFreq policy may govern multiple CPUs. Therefore:

- A cooling device can affect a cluster rather than one logical CPU.
- A policy's related/affected CPU masks are not interchangeable.
- CPU online/offline changes can alter the active set while policy lifetime remains managed by CPUFreq.
- A driver must use the CPUFreq core's policy lifetime and locking contracts, not retain an unprotected pointer indefinitely.
- A userspace per-CPU frequency assumption can be wrong on shared-policy hardware.

**Failure-first case:** CPU 3 goes offline during a thermal update. A provider caches CPU 3 and attempts to use it as a permanent policy representative. The correct design must follow policy lifecycle and hotplug notifications/serialization; do not assume the original representative stays online.

## 6. Thermal pressure and scheduler capacity

Think in normalized capacity units rather than MHz alone. A CPU's original capacity may be reduced by thermal pressure. The scheduler needs to understand the capacity that remains available for task placement and balancing.

Important distinctions:

1. A maximum frequency cap is a policy constraint.
2. A frequency transition is a hardware/driver event.
3. Thermal pressure is scheduler accounting for unavailable capacity.
4. Frequency invariance adjusts utilization interpretation across performance changes.
5. CPU utilization is a demand estimate.

These signals may be sampled or updated at different times. A temporary mismatch can cause suboptimal placement or misleading diagnosis. Architecture implementations differ; do not copy arm64 assumptions into x86 or another architecture without checking its scale callbacks and scheduler integration.

### Why not simply multiply every utilization by the current MHz?

That simplistic approach ignores heterogeneous CPU capacity, nonlinear performance/frequency relationships, shared policies, hardware counters, idle states, transition latency and architecture-specific invariance. It can double-account a frequency change if the utilization signal is already frequency-invariant. Prefer the kernel's established capacity and invariance interfaces.

## 7. Alternatives and trade-offs

| Design | Benefits | Costs / risks |
|---|---|---|
| CPUFreq cooling cap only | Straightforward policy enforcement; reuses CPUFreq constraints | Scheduler may need separate capacity feedback; transition may be delayed |
| Cap plus thermal-pressure accounting | Scheduler can reason about reduced capacity | Correctness depends on timely, architecture-correct pressure updates |
| Firmware-owned cluster arbitration | Can coordinate CPU/DSP/GPU/NoC/rail constraints | Opaque policy, weaker Linux observability, protocol and recovery complexity |
| Per-task QoS/deadline policy | Can prioritize critical work | Does not create compute or fabric bandwidth; policy complexity and starvation risk |

For upstream acceptance, prefer standard CPUFreq, thermal and scheduler interfaces over a private cross-subsystem shortcut. A local driver should not invent its own scheduler capacity scale.

## 8. Concurrency, lifetime and error handling

- **Thermal update versus CPU hotplug:** serialize through framework contracts; never assume a policy's CPU mask is immutable.
- **Cooling update versus policy teardown:** detach cooling constraints before freeing provider state; ensure asynchronous work cannot access released policy data.
- **Fast-switch versus deferred transition:** callback context and sleeping rules differ. Do not perform firmware/SCMI transactions in a non-sleeping fast-switch path.
- **Firmware arbitration:** a request may be accepted but clamped by a firmware limit. Preserve requested, effective and observed values separately.
- **Pressure update delay:** scheduler accounting can temporarily lag a cap. Measure worst-case lag and identify the architecture's update source.
- **Nested constraints:** thermal, battery, user, firmware and QoS constraints can all constrain policy maximum. Debug the aggregate constraint, not only one writer.
- **CPU offline/online:** test policy reconstruction and pressure state reset/reapplication across hotplug.

Never report that a physical frequency changed solely because a QoS request returned success.

## 9. Failure-first engineering scenarios

1. **Throttling but no scheduler migration:** verify thermal pressure source, update cadence, capacity scale, policy CPU mask and scheduler topology. Do not immediately change load balancing.
2. **Audio XRUN after CPU cap:** correlate task runtime/placement, DSP clock, ICC bandwidth, DMA completion latency and ALSA deadlines. CPU frequency may be incidental.
3. **Pressure remains after cooling clears:** inspect stale pressure update, transition notification, CPU offline state and recovery path. Compare policy max, observed frequency and scheduler-visible capacity.
4. **Two clusters share one regulator:** independent CPUFreq policies may request incompatible operating points. Determine whether regulator coupling/firmware arbitrates and whether policy constraints reflect the coupled limit.
5. **Fast-switch regression:** a path that previously did not sleep now invokes a mailbox/SCMI request. This violates context assumptions and can deadlock or warn. Keep sleeping firmware control out of atomic fast-switch callbacks.

## 10. Observability and validation

Collect a common timeline, not isolated screenshots:

- thermal zone temperature, trip and governor target;
- cooling-device state and policy QoS min/max;
- CPUFreq requested/transition/observed frequency;
- scheduler thermal-pressure/capacity signals where exposed by the target architecture;
- CPU hotplug and migration events;
- task runtime, wakeup and run-queue latency;
- DSP frequency/firmware limits and ICC/NoC votes;
- DMA completion latency, audio period wakeups and XRUNs.

Use tracefs/perf and available tracepoints in the actual build; names/configuration vary. Add trace markers around platform-specific firmware transactions if standard events cannot expose the delay. Do not infer scheduler capacity from MHz alone.

Validation matrix:

- KUnit for pure cooling-state/frequency mapping and bounds.
- kselftest for exposed policy and sysfs behavior.
- KCSAN/lockdep for policy/hotplug/update races.
- KASAN for provider teardown and stale references.
- Stress CPU hotplug while applying thermal limits.
- Inject delayed/failed firmware transitions.
- Compare fast-switch and deferred paths where hardware supports both.
- HIL: calibrated thermal ramp, policy caps, scheduler placement and audio deadline characterization.

## 11. Lab A — normalized capacity and pressure model

This userspace model demonstrates the arithmetic concept only. It is not the kernel scheduler algorithm and must not be used to predict a real CPU's capacity.

```bash
cat > capacity_model.c <<'EOF'
#include <stdio.h>

int main(void)
{
    const unsigned int original = 1024;
    const unsigned int unavailable[] = {0, 128, 256, 384};
    for (unsigned int i = 0; i < sizeof(unavailable)/sizeof(unavailable[0]); i++) {
        unsigned int pressure = unavailable[i] > original ? original : unavailable[i];
        printf("pressure=%u remaining_capacity=%u\n",
               pressure, original - pressure);
    }
    return 0;
}
EOF
cc -Wall -Wextra -O2 capacity_model.c -o capacity_model
./capacity_model
```

Expected output:

```text
pressure=0 remaining_capacity=1024
pressure=128 remaining_capacity=896
pressure=256 remaining_capacity=768
pressure=384 remaining_capacity=640
```

## 12. Lab B — inspect the real implementation

```bash
git checkout v7.4-rc6
git grep -n "thermal_pressure" kernel/sched arch
git grep -n "arch_scale_cpu_capacity" arch
git grep -n "cpufreq_cooling" drivers/thermal
git grep -n "freq_qos" drivers/cpufreq drivers/thermal
git log --oneline -- kernel/sched/topology.c
git blame kernel/sched/topology.c
```

Expected: source locations and commit history. Exact output depends on tree content and configuration; no fixed line numbers are promised.

## 13. Exercises

- **Beginner:** Explain why frequency in MHz is not a universal scheduler capacity unit.
- **Intermediate:** Draw a shared-policy CPUFreq topology and show what changes when one CPU goes offline.
- **Advanced:** Design a trace experiment to measure delay between a thermal cap, hardware transition and scheduler-visible capacity reduction.
- **Staff:** For a CPU/DSP/GPU/NoC SoC, compare independent Linux caps, scheduler-aware pressure and firmware arbitration. Define fallback behavior if firmware telemetry stalls while audio is active. State what can be measured, what is inferred and what remains unknown.

## 14. References

- [CPUFreq documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/pm/cpufreq.rst)
- [CPUFreq core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/cpufreq)
- [CPUFreq cooling, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/cpufreq_cooling.c)
- [Scheduler source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/sched)
- [Arm64 topology source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/arch/arm64/kernel)
- [Scheduler documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/scheduler)
- [Thermal framework, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thermal)

**Evidence labels:** source behavior = inspected pinned code; documented rationale = commit/maintainer documentation; engineering interpretation = analysis; hypothetical proposal = experiment, not upstream functionality.
