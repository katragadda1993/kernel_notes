# Lesson 74 — Linux Device Power Policy and Wakeup Debugging in Practice

**Level:** Intermediate → Advanced → Staff  
**Estimated study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 71–73: OPP/devfreq, runtime PM, system sleep, PM QoS, wakeup sources, freezer and hibernation.

> Evidence labels: **Source fact** means behavior visible in the pinned tree; **documented contract** means kernel documentation/API contract; **engineering interpretation** is analysis; **experiment** is a proposed test, not a reported result. No platform-specific state or hardware behavior is inferred.

## Learning objectives

1. Diagnose why a system reaches s2idle but not a deeper platform state, or wakes immediately.
2. Trace PM QoS requests to their policy consumers without confusing CPU latency QoS, device resume latency, frequency QoS and interconnect bandwidth.
3. Explain cpuidle governor selection, driver state entry and residency accounting.
4. Use wakeup-source statistics, PM trace events, ftrace and suspend statistics to construct a timestamped evidence chain.
5. Reproduce policy behavior in a disposable VM and separate software policy failures from firmware/board limitations.
6. Design safe driver fixes for leaked QoS requests, wake IRQ ordering and asynchronous DMA/firmware activity.

## 1. Why this matters

“Deep sleep does not work” is not a diagnosis. It can mean the kernel rejected a target state due to a latency constraint, a device remained busy, a wake event arrived, a platform callback failed, firmware rejected the transition, or the machine entered and immediately exited the state. These cases have different owners and remedies.

A low-power state trades energy for entry/exit latency and state-loss complexity. For an audio DSP, a deep state may lose SRAM/context and require firmware reload; for PCIe, link state and endpoint wake routing matter; for a DMA engine, a device cannot be powered off merely because the submitting task is idle.

**History/design motivation:** Linux separates generic PM policy and device lifecycle from architecture/platform entry. This permits common policy and tracing while platform drivers describe hardware-specific states. cpuidle similarly separates governor choice from the cpuidle driver that executes a state. The separation is deliberate: a generic governor cannot know every board's retention, interrupt-routing or firmware constraints.

## 2. Power-policy decision chain

```text
userspace / kernel workload
       | device activity, QoS requests, wakeup events
       v
PM QoS aggregation -----> latency constraints
       |                         |
       v                         v
runtime PM / device busy     cpuidle governor
       |                         |
       v                         v
device suspend callbacks    cpuidle driver state
       |                         |
       +----------+--------------+
                  v
        system-sleep / platform policy
                  |
       ACPI / PSCI / firmware / SoC
                  |
           physical low-power state
```

This is a conceptual map, not one universal call chain. CPU idle and system suspend are distinct mechanisms. CPUIdle selects per-CPU idle states during normal operation; system sleep coordinates the device hierarchy and platform. A device's PM QoS request may constrain a policy consumer, but does not itself program a wake pin or guarantee a physical wake path.

### Three layers to identify

- **Policy:** what state is acceptable given latency, residency, QoS and device constraints?
- **Mechanism:** which cpuidle driver, PM callback, interrupt controller or firmware call enters it?
- **Observation:** what proves the state was selected, entered, exited and why?

Do not infer physical residency from a sysfs state name alone. Validate counters and platform-specific evidence.

## 3. PM QoS: find the request owner

Relevant pinned sources:
- [include/linux/pm_qos.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_qos.h)
- [kernel/power/qos.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/qos.c)
- [Documentation/power/pm_qos_interface.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/pm_qos_interface.rst)
- [drivers/cpuidle/governor.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governor.c)
- [drivers/cpuidle/cpuidle.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle.c)

The request lifecycle is conceptually: initialize request → add/update to a class → aggregate active constraints → policy consumer reads/uses the aggregate → update/remove request. Exact API and class semantics must be checked in the target kernel release.

Common debugging targets:
- CPU latency QoS requests (often exposed through the PM QoS interface).
- Per-device resume-latency constraints.
- Frequency min/max constraints.
- Interconnect bandwidth requests (not interchangeable with latency QoS).
- Device wakeup policy (separate from QoS).

A leaked request is an ownership bug. Search for every add/update/remove path, including probe failure, stream close, timeout, reset, runtime suspend and remove. Never “fix” a stuck system by globally deleting a constraint without finding its owner.

## 4. CPUIdle: governor versus driver

Pinned sources:
- [drivers/cpuidle/governor.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governor.c)
- [drivers/cpuidle/cpuidle.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle.c)
- [include/linux/cpuidle.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/cpuidle.h)
- [Documentation/admin-guide/pm/cpuidle.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/cpuidle.rst)

The governor predicts idle duration and selects an allowed state using exit-latency/residency information and constraints. The driver performs the architecture/platform-specific entry. A state may be disabled, unavailable on a CPU, rejected due to latency constraints, or selected but fail to achieve expected physical residency.

Read the actual state's description, latency, target residency, usage and time counters where exported. Compare deltas over a controlled interval; absolute counters since boot can mislead. Per-CPU differences matter on heterogeneous systems and when CPUs have different interrupt/workload patterns.

**Trade-off:** a conservative governor avoids expensive short-lived deep entries but sacrifices energy; an aggressive policy saves energy for long idle windows but risks latency and immediate wake penalties. Tuning must use measured workload distributions, not a single idle benchmark.

## 5. Wakeup-source debugging

Pinned sources:
- [drivers/base/power/wakeup.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/wakeup.c)
- [include/linux/pm_wakeup.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_wakeup.h)
- [Documentation/driver-api/pm/devices.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/pm/devices.rst)

Inspect `/sys/kernel/debug/wakeup_sources` when debugfs is available. Compare event_count, active_count, wakeup_count, expire_count, last_change and total_time/max_time fields as provided by the running kernel. The exact debugfs columns are version-dependent.

A source with rising event_count is a lead, not proof that it caused a particular failed state. Correlate its timestamp and device IRQ with PM trace events and suspend logs. A wake-capable device, wake-enabled policy and a recorded wake event are three different facts.

For GPIO/IRQ wake paths, verify the always-on power domain, interrupt parent, wake routing and trigger/polarity configuration. Early resume handlers must not read functional MMIO while its domain is off. A wake event may be latched by an always-on block and delivered later; confirm this in the hardware/firmware contract rather than assuming it.

## 6. Trace a failed transition

Useful interfaces (availability/configuration vary):
- `/sys/power/mem_sleep`: available system suspend variants and current selection.
- `/sys/power/state`: supported system sleep entry points.
- `/sys/power/pm_test`: staged PM-core test modes on kernels/configurations that expose it.
- `/sys/power/pm_trace`: last-device/last-bitmap style debugging aid; can leave RTC-like data altered and is not a timestamped trace.
- `/sys/kernel/debug/wakeup_sources`: wakeup accounting.
- `/sys/kernel/tracing/events/power/`: power tracepoints if enabled.
- `/sys/kernel/tracing/trace` and trace_pipe: ftrace buffers.

Start read-only. Record kernel version, config, selected sleep mode, boot parameters, device topology and a baseline. Enable only relevant events; trace volume can perturb timing. Capture PM callback, device runtime status, IRQ, workqueue and CPU idle events where present. Keep clock sources/time correlation in mind.

### Read-only inventory lab

```sh
uname -a
cat /sys/power/state
cat /sys/power/mem_sleep 2>/dev/null || true
cat /sys/power/pm_test 2>/dev/null || true
cat /sys/power/pm_async 2>/dev/null || true
grep -H . /sys/devices/system/cpu/cpu*/cpuidle/state*/{name,desc,latency,residency,usage,time,disable} 2>/dev/null
grep -H . /sys/kernel/debug/wakeup_sources 2>/dev/null | head -80
```

Expected result: a host-dependent inventory of supported sleep modes, cpuidle states/counters and wakeup-source records. Missing files mean the interface/configuration is unavailable; they do not prove the hardware lacks a capability. No particular state count or counter value is promised.

### Tracefs lab (read-only setup except trace buffer controls)

```sh
mountpoint -q /sys/kernel/tracing || mount -t tracefs tracefs /sys/kernel/tracing
cd /sys/kernel/tracing
grep -E '^(suspend_resume|device_pm_callback_start|device_pm_callback_end|wakeup_source_activate|wakeup_source_deactivate|cpu_idle)$' available_events
```

Then, only on a disposable test machine and after saving existing tracing configuration, enable the event names actually listed by `available_events`. Clear the trace, perform one controlled test, stop tracing and preserve the trace. Do not blindly write guessed event paths or overwrite a production tracing session.

## 7. Staged experiments and PM test modes

PM test modes can isolate phases (for example freezer, devices, platform or processors), but names/semantics depend on the kernel. Consult the running kernel's `/sys/power/pm_test` and the pinned documentation before use. These modes are not equivalent to entering the final physical sleep state.

Recommended experiment:
1. Use a disposable VM or development board with console/recovery access.
2. Save dmesg, trace configuration and current `mem_sleep` selection.
3. Run the least invasive available PM test stage.
4. Advance one stage at a time; compare the first failing phase and device callback.
5. For real suspend, arrange a known wake source and recovery path.
6. Repeat at least enough times to expose intermittent races; record success/failure counts and environmental conditions.
7. Restore every temporary sysfs/debugfs setting.

Never test hibernation or deep suspend on a machine without a known recovery route and preserved data.

## 8. Failure-first investigations

### A. Deep state never selected
Check state availability/disable flags, governor, target residency, exit latency, CPU topology, pending timers, per-CPU interrupts and QoS requests. Identify the consumer of the constraint. Do not remove constraints globally.

### B. Immediate wake after entry
Correlate wakeup-source counters, IRQ counts, GPIO/PMIC/RTC events and platform firmware logs. Distinguish a genuine external event from a stale latched status bit or incorrectly configured trigger. Clear status only in the documented order.

### C. Suspend aborts at a device
Find the first callback failure, not the final generic “failed to suspend” message. Inspect runtime-PM references, pending work, device links, supplier state, regulator/clock/ICC errors and async callback completion. A timeout must not be treated as DMA quiescence.

### D. CPUIdle residency is unexpectedly low
Compare per-CPU state usage/time deltas, timer wakeups, IRQ distribution, scheduler activity and latency constraints. A busy housekeeping CPU can dominate package residency even when application CPUs appear idle.

### E. DSP/audio causes wake storms
Trace period IRQs, mailbox notifications, codec jack detection and wake-enabled GPIOs. Decide which events must wake the system. Do not disable a legitimate safety/wakeup route to improve residency.

## 9. Non-obvious concurrency and lifetime hazards

1. **QoS request teardown race:** a sysfs/thermal/governor update races with driver remove. Serialize ownership and ensure callbacks cannot touch freed driver state.
2. **Wake IRQ versus power sequencing:** an IRQ can arrive while clocks/functional MMIO are unavailable. Use an always-on latch/IRQ path and defer register access until safe.
3. **CPU hotplug and idle policy:** state availability and per-CPU data can change while CPUs online/offline. Do not cache per-CPU state pointers beyond their lifetime.
4. **Async firmware/DMA:** task freeze or mailbox acknowledgement alone is insufficient. Close admission, drain requests, establish documented hardware quiescence, synchronize IRQ/work and only then unmap/free.
5. **Trace perturbation:** high-volume tracing changes timing and can hide or create races. Begin with narrow event sets and compare traced versus untraced behavior.

## 10. Design alternatives

| Design | Advantages | Costs / risks |
|---|---|---|
| Global latency constraint | Simple, conservative system-wide bound | Unrelated devices/CPUs may lose deep states; poor ownership visibility |
| Per-device constraint | Scope and lifetime follow consumer | Requires balanced references and correct policy mapping |
| Always-on wake controller | Can wake while functional domain is off | Extra retained power, routing/firmware complexity |
| Keep functional domain powered | Simple wake handling, lower resume latency | Higher idle power |
| Governor tuning | Workload-adaptive and centralized | Prediction errors, platform variability, difficult reproducibility |

An upstream driver should not add a private global policy knob if an existing PM QoS, cpuidle or wakeup framework expresses the contract. Framework integration improves composability and reviewability. Conversely, a generic framework cannot invent board-specific wake wiring or retention behavior.

## 11. Observability and validation plan

- **KUnit:** test helper logic for request ownership, policy state transitions and error unwind without pretending to emulate physical residency.
- **kselftest:** exercise exposed PM interfaces, permissions, suspend stages and expected return/error behavior in a disposable environment.
- **Tracing:** correlate PM callback start/end, wake source, IRQ, CPU idle and workqueue activity.
- **Fault injection:** provider callback failure, regulator/clock error, delayed firmware ACK, missing IRQ, QoS update during remove and wake event at each transition boundary.
- **Stress:** repeated suspend/resume, CPU hotplug, stream open/close, runtime PM, wake storms and concurrent QoS updates.
- **Hardware validation:** measure state residency, exit latency, energy, wake reliability and device data integrity with a controlled workload.

Acceptance criteria: no leaked QoS/wakeup/PM reference; no functional MMIO while powered off; no DMA-after-free; deterministic identification of the first failed phase; wake route works from intended states; and measured latency/energy claims include methodology and uncertainty.

## 12. Exercises

**Beginner**
1. Inventory available CPUIdle and system sleep states.
2. Explain why missing `mem_sleep` or debugfs does not prove lack of hardware support.
3. Identify the distinction between a QoS request and a wakeup event.

**Intermediate**
1. Capture one PM trace and identify the first failed device callback.
2. Compare per-CPU idle-state counter deltas under a controlled idle workload.
3. Find the owner of an active latency request without deleting it.

**Advanced**
1. Design a race-safe QoS request lifecycle for an audio DSP driver with open/close, reset and remove paths.
2. Design an always-on wake IRQ path for a power-gated PCIe or audio controller.
3. Create a fault-injection matrix for wake events during each suspend/resume phase.

**Staff / architecture**
1. Compare global QoS, per-device QoS and firmware-mediated latency policy across a heterogeneous SoC.
2. Propose instrumentation that distinguishes policy rejection, failed entry, immediate wake and inaccurate residency accounting.
3. Define a measurable energy/latency/reliability acceptance gate for s2idle versus deep suspend.

## References

- [Linux v7.4-rc6 PM QoS interface](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/pm_qos_interface.rst)
- [Linux v7.4-rc6 CPUIdle documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/cpuidle.rst)
- [Linux v7.4-rc6 CPUIdle governor core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governor.c)
- [Linux v7.4-rc6 CPUIdle core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle.c)
- [Linux v7.4-rc6 PM QoS implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/qos.c)
- [Linux v7.4-rc6 wakeup implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/wakeup.c)
- [Linux v7.4-rc6 PM trace events](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace/events)
- Lessons 71–73 and the driver lifecycle/capstone track.

**Validation status:** commands and experiments above are instructions only. No kernel build, PM QoS mutation, suspend/resume, wake IRQ, cpuidle benchmark, KUnit, kselftest, sanitizer or physical hardware experiment was executed for this lesson.
