# Lesson 75 — CPUIdle Architecture, Governors and Platform Idle States

**Level:** Advanced / staff engineering · **Study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [`292ac9b693fa0ccb541abb54c60a8507507ce364`](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Path:** Systems foundations / power and architecture, with cross-links to SoC driver lifecycle capstone.

## Learning objectives

By the end, you should be able to:
1. Separate CPUIdle core, governor policy, driver state description and firmware/platform execution.
2. Trace a predicted idle interval through governor selection, state validation, driver entry and accounting.
3. Explain target residency, exit latency, disable flags, timer-stop states and coupled/hierarchical idle.
4. Compare PSCI, ACPI and Device Tree idle-state descriptions without assuming they are interchangeable.
5. Diagnose shallow residency caused by timers, IRQ affinity, QoS, topology, firmware rejection or incorrect state accounting.
6. Design safe CPU hotplug, suspend, interrupt and driver interactions around idle entry/exit.
7. Build a reproducible measurement and validation plan rather than inferring power from a state name.

## Why this subsystem exists

A CPU that has no runnable task can still consume substantial power if it repeatedly enters a shallow idle state. Deeper states often require longer entry/exit sequences, may stop local timers, and may depend on cluster/package coordination. The governor therefore predicts how long the CPU can remain idle and chooses among states subject to latency and state constraints. The driver translates the selected abstract state into an architecture/platform operation.

Historically, Linux separated policy from mechanism: governor heuristics should not encode SoC register sequences, while a platform driver should not independently decide workload policy. The separation permits generic policy to operate over platform-specific state tables. Exact implementation details evolve; this lesson pins claims to v7.4-rc6 rather than assuming future APIs.

## Architecture and data flow

```text
scheduler idle path
  -> cpuidle governor select()
       considers predicted idle interval, constraints and available states
  -> cpuidle core validates selected index / invokes driver
  -> cpuidle driver enter()/enter_s2idle()
       architecture or firmware operation (e.g. PSCI CPU_SUSPEND)
  -> return / wake
  -> core and driver account usage, time and state outcome
```

Keep four concepts distinct:

- **Governor:** policy and prediction. A selected state is a request, not proof that silicon reached it.
- **Core:** common state management, validation, accounting and integration with the idle loop.
- **Driver:** describes supported states and performs platform-specific entry.
- **Firmware/hardware:** may accept, reject, downgrade or implement the requested state according to topology and platform constraints. Do not infer undocumented behavior.

### State parameters

- **Exit latency:** expected time from wake event until execution can resume, as represented by the platform/kernel state description.
- **Target residency:** minimum useful idle duration for energy break-even. Entering for less time may waste energy.
- **Timer-stop property:** whether local timer operation is unavailable in the state; tick broadcast/wakeup routing may be needed.
- **Disable/availability:** software or platform policy can make a state unavailable.
- **Usage/time counters:** evidence about kernel accounting, not necessarily direct measurement of package rail energy or physical retention.

A simple selection model is:

`predicted_idle > target_residency` and `exit_latency <= allowed_latency`

This is explanatory, not a replacement for the exact governor implementation. Governors also account for prediction confidence, state ordering, timers and kernel-version-specific rules.

## Source walkthrough — pinned to v7.4-rc6

1. [CPUIdle documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/cpuidle.rst): terminology, governors, drivers and sysfs observability.
2. [Governor interface/core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governor.c): registration and governor lifecycle.
3. [CPUIdle core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle.c): common state dispatch and accounting.
4. [CPUIdle public interfaces](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/cpuidle.h): state/device/driver contracts.
5. [PSCI CPUIdle driver](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle-psci.c): firmware-mediated state entry.
6. [ACPI processor idle](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/acpi/processor_idle.c): ACPI processor idle integration.
7. [DT idle-state binding](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/devicetree/bindings/cpu/idle-states.yaml): declarative state properties and constraints.
8. [Tick broadcast implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/time/tick-broadcast.c): timer event delivery when local tick stops.
9. [CPU hotplug documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/cpu_hotplug.rst): online/offline lifecycle interactions.

### Call-path investigation

Start with the architecture idle loop and follow the call into CPUIdle. Then inspect the selected governor's callback, the core's index validation and the driver's entry callback. For PSCI, follow the state encoding and firmware call; distinguish the Linux state index from the firmware power-state parameter. For ACPI, inspect how the platform's processor idle descriptions become usable states. For DT, validate the binding and topology relationships before assuming a state is independently enterable.

Do not copy function names from another kernel release: follow the pinned tree. A useful source archaeology exercise is `git log --follow -- drivers/cpuidle/cpuidle-psci.c`, followed by `git blame` around state translation and comments. This environment did not provide a local upstream clone, so no blame-based historical attribution is claimed here.

## Platform description: PSCI, ACPI and Device Tree

| Mechanism | Description source | Entry mechanism | Main review concern |
|---|---|---|---|
| PSCI | firmware/platform-provided idle states, often DT-described | PSCI CPU_SUSPEND | firmware state encoding, affinity level, suspend context and return semantics |
| ACPI | firmware ACPI processor power-state tables | architecture/ACPI mechanism | table correctness, latency/power values, coordination and OS/firmware ownership |
| DT idle-states | explicit state nodes and CPU references | selected platform driver | binding validity, shared-state topology, timer-stop and domain coordination |

These are not three syntactic spellings of one contract. The platform determines which mechanism is authoritative. Never combine ACPI and DT assumptions or invent PSCI state encodings.

### Coupled and hierarchical idle

Some states require more than one CPU or a cluster to coordinate. A CPU entering a deep state alone may be insufficient or unsafe if sibling CPUs, shared caches, interrupt routing or cluster resources remain active. The framework's coupled-idle facilities and platform driver coordination exist to model such dependencies. Check the exact target driver's coordination protocol; do not assume every deep state is a CPU-local operation.

## Timer, IRQ and topology interactions

A deep state may stop the local timer. The kernel must arrange timer broadcast or another valid wake source before entry and restore the local timer correctly on exit. Frequent hrtimers, scheduler ticks, per-CPU work and IRQ affinity can repeatedly interrupt idle and prevent useful residency.

For an SoC:
- A DSP period interrupt routed to a busy CPU can prevent that CPU from reaching deep idle.
- A wake GPIO must reach an always-on interrupt controller if the functional domain is off.
- PCIe MSI delivery and interrupt-remapping state must be compatible with the chosen platform sleep/idle state.
- A shared cluster state may require all relevant CPUs to participate; CPU hotplug changes the participant set.

## Runnable labs

### Lab 1 — inventory state descriptions (read-only)

```sh
for d in /sys/devices/system/cpu/cpu0/cpuidle/state*; do
  [ -d "$d" ] || continue
  echo "== $d"
  for f in name desc latency residency disable usage time; do
    [ -r "$d/$f" ] && printf '%-12s %s\n' "$f" "$(cat "$d/$f")"
  done
done
```

Expected output: one block per state exposed for CPU0, with host-dependent names, constraints and counters. Missing attributes or no state directories do not prove hardware lacks idle capability; configuration, architecture and driver determine visibility.

### Lab 2 — compare per-CPU residency deltas

```sh
snapshot() {
  for d in /sys/devices/system/cpu/cpu*/cpuidle/state*; do
    [ -r "$d/usage" ] || continue
    printf '%s ' "$d"
    cat "$d/usage" "$d/time" 2>/dev/null | tr '\n' ' '
    echo
  done
}
snapshot > /tmp/idle.before
sleep 30
snapshot > /tmp/idle.after
diff -u /tmp/idle.before /tmp/idle.after || true
```

Expected output: changed counters for states used during the interval. This is a counter-delta exercise, not a power measurement. Repeat with a controlled workload and record CPU online state, governor, kernel, temperature and background activity. Counter units/semantics must be checked against the running kernel.

### Lab 3 — inspect policy and tick broadcast

```sh
cat /sys/devices/system/cpu/cpuidle/current_driver 2>/dev/null
cat /sys/devices/system/cpu/cpuidle/current_governor 2>/dev/null
grep -E 'tick_broadcast|cpu_idle' /sys/kernel/tracing/available_events 2>/dev/null
```

Expected output: current driver/governor if exported and available trace event names. No output can mean the interface or trace event is not configured. Do not write to state disable files or alter governors on a production machine.

## Failure-first debugging

1. **Deep state never selected:** inspect state availability, target residency, exit latency, latency QoS, predicted idle interval, pending timers and IRQ distribution. Distinguish governor rejection from driver entry failure.
2. **Governor selects deep state but residency stays low:** inspect timer wakeups, IRQs, sibling CPU activity, coupled-state coordination and firmware/platform return behavior.
3. **CPU appears resident but package power remains high:** inspect cluster/package coordination, other CPUs, memory controller, NoC, GPU/DSP, PCIe and always-on domains. CPU state counters are not package energy telemetry.
4. **Timer events are lost or delayed:** inspect timer-stop declaration, broadcast device, IRQ affinity and restore ordering. Validate under repeated idle/wakeup stress.
5. **CPU hotplug causes intermittent idle failures:** audit per-CPU data lifetime, governor notifications, coupled participant masks and state teardown/reinitialization.
6. **PSCI entry returns unexpectedly:** capture the exact requested state parameter, firmware return and platform logs; do not assume the state index equals firmware encoding.
7. **Audio/DSP breaks after deep idle:** validate retained SRAM/firmware state, mailbox generation, DMA ownership, wake IRQ route and codec/clock restoration before reopening streams.

## Concurrency, lifetime and non-obvious hazards

- **CPU hotplug:** per-CPU cpuidle state and coupled coordination can change while observers collect counters. Pin/validate CPU online state and use appropriate hotplug synchronization in kernel code.
- **Timer-stop race:** broadcast timer setup and local timer shutdown/restore must be ordered with interrupts and wake events. A late timer event can expose an entry/exit race.
- **IRQ affinity:** moving an IRQ to a housekeeping CPU may improve one CPU's residency but keep that CPU or shared package active. Measure the whole topology.
- **Firmware coordination:** firmware may reject or return from a requested state. Treat the return path as part of the contract; never assume a requested state was physically achieved.
- **Shared resources:** cluster power/cache/NoC dependencies make per-CPU optimization potentially misleading.
- **Instrumentation perturbation:** high-frequency tracing changes wakeup patterns. Compare narrow tracing against untraced baselines.

## Design trade-offs

| Approach | Benefits | Costs |
|---|---|---|
| Generic menu governor | workload-adaptive, portable | prediction error and timer/workload sensitivity |
| Conservative ladder policy | simple, lower prediction complexity | may miss deeper states or react poorly to variable idle intervals |
| Firmware-mediated PSCI | centralizes platform sequencing and silicon knowledge | firmware latency/opaque decisions and debugging dependency |
| Direct platform entry | explicit OS-visible mechanism | architecture-specific complexity and maintenance burden |
| CPU-local state | low coordination overhead | cannot represent shared cluster/package power costs accurately |
| Coupled/hierarchical state | models shared domains | synchronization, hotplug and latency complexity |

An apparently simpler driver that always requests the deepest state is wrong: it ignores predicted idle duration, exit-latency constraints, timers, sibling CPUs and platform coordination. An upstream implementation should use established governor/core and firmware interfaces rather than duplicate policy in a SoC driver.

## Observability and validation

- **Trace:** correlate scheduler idle entry/exit, CPUIdle state, IRQ/timer events, CPU hotplug and firmware return. Use only events available on the target kernel.
- **KUnit:** test state-table validation, state mapping and error paths in isolated helpers where test seams exist; it cannot prove physical silicon residency.
- **kselftest:** automate sysfs inventory and counter-delta sanity checks without assuming a particular number of states.
- **Fault injection:** where platform/test hooks permit, simulate firmware refusal, delayed return, IRQ storms and state disable changes. Do not fabricate a generic injection interface.
- **Stress:** repeated idle/wakeup, CPU hotplug, timer load, IRQ affinity changes, concurrent audio/DSP traffic and system suspend.
- **Hardware:** measure rail/package energy, wake latency distribution, state residency and workload performance. Record board revision, firmware, kernel config and thermal conditions.

Acceptance criteria: no lost timer/wakeup event; no stale per-CPU state access during hotplug; selected state and firmware request are traceable; physical residency is independently measured where possible; audio/DSP/PCIe data remains correct; and latency constraints are respected.

## Exercises

**Beginner**
1. Inventory CPUIdle states and explain latency versus target residency.
2. Explain why governor selection does not prove hardware residency.
3. Compare CPUIdle with system suspend.

**Intermediate**
1. Capture per-state counter deltas under idle and periodic-timer workloads.
2. Trace a CPUIdle selection into the driver entry callback in the pinned source.
3. Explain why timer broadcast is needed for a timer-stopping state.

**Advanced**
1. Review a PSCI state mapping and design tests for invalid/unsupported state returns.
2. Diagnose residency collapse after moving a DSP IRQ to one CPU.
3. Design a CPU-hotplug stress test for coupled idle coordination.

**Staff / architecture**
1. Design a policy for heterogeneous clusters with different exit-latency and shared-domain costs.
2. Compare firmware-mediated and OS-managed idle sequencing for observability, safety and maintainability.
3. Define a measurement plan that correlates CPU counters with package energy and end-to-end audio latency.

## References

- [CPUIdle documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/cpuidle.rst)
- [CPUIdle core, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle.c)
- [CPUIdle governor core, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governor.c)
- [PSCI CPUIdle driver, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/cpuidle-psci.c)
- [ACPI processor idle, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/acpi/processor_idle.c)
- [DT idle-states binding, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/devicetree/bindings/cpu/idle-states.yaml)
- [Tick broadcast, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/time/tick-broadcast.c)
- Lessons 72–74 and the driver lifecycle/capstone track.

**Validation status:** Labs are instructions only. No kernel build, cpuidle counter experiment, firmware call, CPU hotplug stress, KUnit, kselftest, energy measurement or physical hardware validation was executed for this lesson.
