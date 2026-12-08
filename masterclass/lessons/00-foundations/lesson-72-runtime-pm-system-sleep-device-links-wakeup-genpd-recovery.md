# Lesson 72 — Runtime PM and System Sleep: Device Links, Wakeup, GenPD and Recovery

**Level:** Advanced / staff engineer · **Duration:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Status:** Source walkthrough and labs documented; execution status is stated per lab.

## Learning objectives

By the end, you should be able to:
1. Distinguish runtime idle/suspend/resume from system suspend/resume and explain their coordination.
2. Trace PM-core ordering across suppliers, consumers, parent devices and generic power domains.
3. Select and balance runtime-PM APIs for synchronous and asynchronous I/O.
4. Design wakeup-capable devices without losing events or leaving IRQs armed against an unpowered block.
5. Reason about suspend phases, noirq constraints, firmware handshakes and rollback.
6. Diagnose deadlocks, usage-count leaks, late DMA, stale completions and resume failures.
7. Build a repeatable validation matrix using tracepoints, fault injection, KUnit and kselftest.

## Why this matters: engineering motivation and history

Linux has several overlapping power-management layers because a device's useful low-power state is not the same as the system's sleep state. Runtime PM lets an idle device save power while the rest of the machine remains active. System sleep coordinates the whole device graph for suspend-to-idle, suspend-to-RAM or hibernation. Parent/child and supplier/consumer dependencies ensure that a bridge, clock, regulator, interconnect or firmware service remains available while a dependent device is quiesced or restored.

The runtime-PM framework evolved to centralize usage accounting, callbacks, autosuspend and coordination with system sleep instead of leaving every subsystem to invent a private idle timer. Device links later made supplier dependencies visible to driver core, including probe ordering and PM ordering. Generic power domains (genpd) model shared power islands; they do not replace each consumer's own DMA, IRQ and functional-state protocol.

**Documented behavior:** kernel PM documentation describes runtime PM/system-sleep interaction and multi-phase system sleep callbacks.  
**Observed source behavior:** the pinned PM core owns usage counts, runtime status, callback dispatch and device ordering.  
**Engineering interpretation:** the driver's PM callbacks are state transitions in a distributed dependency graph, not merely places to toggle a clock.

## Architecture and data flow

```text
Userspace / subsystem request
          |
          v
Driver admission gate ---- reject or queue new work
          |
          v
Quiesce producers (queues, ALSA, netdev, work, firmware IPC)
          |
          v
Drain or abort in-flight work; prove DMA/device quiescence
          |
          v
Runtime PM usage reference reaches zero
          |
          v
runtime_idle -> runtime_suspend
          |
          +--> clocks / regulators / genpd / interconnect policy

System sleep:
PM core -> prepare -> suspend -> suspend_late -> suspend_noirq
        -> platform/firmware sleep entry
        -> resume_noirq -> resume_early -> resume -> complete
```

The exact callbacks supplied by a driver/subsystem depend on its PM ops and the target sleep state. Do not assume every device implements every callback. Device hierarchy and device-link ordering affect supplier/consumer sequencing; async suspend can overlap independent branches, not violate dependencies.

## Runtime PM: state and API walkthrough

Relevant public interfaces include:
- `pm_runtime_enable()`, `pm_runtime_disable()`
- `pm_runtime_get_sync()` (legacy semantics: a negative return does **not** automatically undo the usage-count increment)
- `pm_runtime_resume_and_get()` (preferred synchronous get-and-resume helper; on failure it undoes the usage count)
- `pm_runtime_get_if_active()`, `pm_runtime_get_if_in_use()`
- `pm_runtime_put()`, `pm_runtime_put_sync()`
- `pm_runtime_put_autosuspend()`, `pm_runtime_mark_last_busy()`
- `pm_runtime_set_autosuspend_delay()`, `pm_runtime_use_autosuspend()`
- `pm_runtime_barrier()`, `pm_runtime_set_suspended()`, `pm_runtime_set_active()`

Typical synchronous I/O path:

1. Validate device state and acquire a runtime reference using `pm_runtime_resume_and_get()`.
2. If acquisition fails, return the error without touching registers.
3. Serialize against reset/remove and verify the device generation/state.
4. Map buffers and submit work only after the hardware and required interconnect path are usable.
5. Keep the PM reference until the device no longer needs clocks, power or fabric bandwidth.
6. On completion, unmap/release DMA ownership, mark last busy and put/autosuspend.
7. Every error path releases exactly the resources it acquired.

For asynchronous work, the submitter cannot simply put the PM reference when the function returns. Transfer ownership to the request object and release it exactly once from completion, cancellation after quiescence, or a reset path that has proven the engine can no longer access memory.

### The usage-count trap

`pm_runtime_get_sync()` increments the usage count even if resume fails. A caller that returns directly on a negative result leaks the reference. Prefer `pm_runtime_resume_and_get()` for the common pattern, or explicitly balance the old API. Never pair a successful get with multiple puts from competing completion and timeout paths.

### Runtime callback context

Runtime callbacks may sleep unless the device is configured for IRQ-safe runtime PM. If a callback is invoked in an atomic/IRQ-sensitive context, it must not call sleepable operations. Do not use an IRQ-safe flag as a shortcut to avoid designing a threaded work path. A hard IRQ handler should normally acknowledge/latch the event and schedule a thread/work item that can acquire the necessary resources.

## System sleep phases

Common driver PM operations include:
- `prepare`: stop new userspace/subsystem activity, coordinate runtime PM and prepare the device.
- `suspend`: save state and move to a state compatible with the target sleep.
- `suspend_late`: late device quiescence after ordinary suspend callbacks.
- `suspend_noirq`: final phase after device IRQ handlers have been disabled; strict atomic/no-interrupt constraints apply.
- `resume_noirq`, `resume_early`, `resume`, `complete`: restore hardware and reopen admission in a safe order.

A typical robust sequence is: close admission; stop queues; stop/flush work; ask firmware to quiesce; stop DMA; wait for idle or reset and prove bus-master access is stopped; save registers; arm only valid wake sources; then enter the low-power state. Resume reverses dependencies: restore supplier power/clocks/interconnect first, restore register state, re-establish IOMMU/DMA context if lost, clear stale status, configure wake/IRQ state, restart firmware/queues and only then publish the device as operational.

The PM core may disable runtime PM during system sleep and resume devices that were runtime-suspended before sleep. Do not assume a device returns in the same runtime state it had before system sleep. Consult the pinned documentation for the exact policy and exceptions.

## Device links and supplier/consumer ordering

A device link represents a dependency such as:
- consumer needs a clock/reset/regulator provider;
- PCIe endpoint depends on its host bridge;
- DSP depends on mailbox, reserved-memory and power-domain suppliers;
- audio codec depends on clocks, regulators and SoundWire controller;
- accelerator depends on IOMMU and interconnect providers.

Use firmware-described dependencies and framework-managed links where possible. A device link can influence probe deferral, runtime PM and system-sleep ordering. It does not automatically prove that a firmware transaction, DMA engine or remote processor has stopped. Avoid inventing links for resources already managed by a framework unless the dependency is real and correctly described.

## Wakeup sources and event races

Wakeup is a protocol:
1. Determine whether the device may wake the system for this sleep state.
2. Keep the minimum hardware/parent resources needed for detection.
3. Configure device wake capability and interrupt routing.
4. Record a wake event using the appropriate wakeup-source mechanism.
5. Avoid losing a latched event while clocks/IRQ are being restored.
6. Disable wake mode only after the system has resumed far enough to safely access the device.

A wake-capable GPIO/IRQ may be in an always-on domain while the functional device is powered off. The wake interrupt path must not blindly read registers in the powered-down functional block.

## GenPD, clocks, regulators and interconnects

GenPD coordinates shared power islands and may attach performance states/OPPs. Clock and regulator frameworks manage their own references and constraints. Interconnect requests express bandwidth demand; they are not proof that DMA is complete. Keep votes through the last possible hardware memory transaction, not merely until a firmware command is acknowledged.

For a DSP audio stream, the host may need: DSP power-domain reference, core/bus clocks, voltage/OPP, NoC average/peak vote, IOMMU mapping, mailbox/IRQ and shared-memory cache protocol. Runtime suspend is legal only after the stream has stopped, DSP has relinquished shared buffers and stale notifications are handled.

## Failure-first engineering scenarios

### 1. Suspend while DMA is still active
A completion timeout occurs. Do not unmap/free the buffer because a timer expired. Mask/stop the engine, poll or wait for documented idle, reset if necessary, and verify the bus master cannot issue more transactions. If PCIe, use the correct reset/recovery sequence and account for AER/FLR semantics. Only then unmap and release PM/ICC references.

### 2. IRQ arrives during resume
The interrupt can be latched while clocks are off or before status registers are restored. Keep a wake-capable parent path, clear stale status in a documented order, and avoid enabling normal IRQ delivery before the device state machine is ready. Generation counters can reject stale software completions, but cannot substitute for hardware interrupt acknowledgement.

### 3. Device-link cycle or supplier never becomes active
Probe deferral may repeat indefinitely or a dependency cycle may prevent sync. Inspect device links, fw_devlink state, supplier probe errors and deferred-probe reasons. Do not paper over a real supplier dependency with arbitrary sleeps.

### 4. Firmware crash during system suspend
The host may wait for a mailbox acknowledgement that can never arrive. Use bounded waits, detect crash/reset state, invalidate the old IPC generation and follow a recovery path that does not access powered-off registers. Resume must not mistake an old completion for a new boot handshake.

### 5. Usage-count leak or double put
Autosuspend never happens, or the device powers off while a second path still uses it. Instrument every get/put ownership transfer. Use a per-request state machine and one completion owner; test success, submit failure, timeout, cancellation, reset and remove.

### 6. Audio pop/XRUN after resume
The PCM stream may be marked running before codec clocks, SoundWire bank state, DMA pointer and DSP route are restored. Resume the dependency chain before restarting PCM; revalidate stream parameters and pointer state. Decide whether the correct recovery is seamless resume, XRUN, or explicit userspace restart—do not silently replay stale periods.

## Concurrency, lifetime and lock ordering

- Never hold a spinlock while calling sleepable runtime-PM, regulator, clock-prepare or firmware operations.
- Avoid PM callback recursion: a supplier resume can trigger consumer activity that calls back into the supplier.
- Define lock order among driver state mutex, PM core locks, IRQ spinlocks, queue locks and firmware IPC serialization.
- Cancel work synchronously before freeing state, but do not wait for work while holding a lock that the worker needs.
- Ensure IRQ handlers are synchronized before MMIO mappings and private data are released.
- PM references, DMA mappings, interconnect votes and firmware session handles need explicit ownership.
- System sleep must serialize against runtime PM and userspace entry points; use framework helpers rather than private flags that race with PM core.

## Error handling and common mistakes

| Mistake | Consequence | Better approach |
|---|---|---|
| Negative `pm_runtime_get_sync()` returned without put | Usage-count leak | Use `pm_runtime_resume_and_get()` or balance explicitly |
| Put PM ref at async submit return | Hardware loses power mid-DMA | Transfer ref to request lifetime |
| Assume timeout means stopped | DMA-after-free/IOMMU fault | Prove quiescence or reset |
| Access registers in noirq/IRQ context without power | Bus fault/hang | Use always-on wake path or defer |
| Resume consumer before supplier | Failed register/IPC access | Model dependency and ordering |
| Enable IRQ before clearing/restoring state | Stale or lost event | Restore, clear, then enable in documented order |
| Wait for firmware forever | Suspend/remove hang | Bounded timeout and crash-aware recovery |
| Restart PCM before codec/DSP ready | XRUN/pop/stale DMA | Restore full audio dependency graph |

## Practical labs

### Lab A — Read-only runtime-PM inventory

On a system with sysfs runtime-PM enabled:

```sh
for d in /sys/bus/*/devices/*; do
    [ -r "$d/power/control" ] || continue
    printf '%s control=' "$d"
    cat "$d/power/control"
    for f in runtime_status runtime_usage runtime_active_time runtime_suspended_time autosuspend_delay_ms; do
        [ -r "$d/power/$f" ] && printf '  %s=' "$f" && cat "$d/power/$f"
    done
done
```

Expected: device paths and whichever attributes the kernel exports. Attribute availability varies by configuration/device; this is observation, not proof of hardware state.

### Lab B — Observe system-sleep tracepoints

```sh
mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
T=/sys/kernel/tracing
grep -E 'device_pm_callback|rpm_' "$T/available_events" | head
# Enable only events present on this kernel:
echo 1 > "$T/events/power/device_pm_callback_start/enable"
echo 1 > "$T/events/power/device_pm_callback_end/enable"
cat "$T/trace_pipe"
```

Run in a controlled test environment while suspending/resuming. Expected events depend on kernel config and tracepoint availability. Disable events after capture. Do not assume tracepoint names exist on every branch.

### Lab C — Userspace PM reference-accounting model

```c
// pm_model.c: illustrates reference balance only; not a Linux PM-core emulator.
#include <assert.h>
#include <stdio.h>
struct device { int usage; int active; };
static int get(struct device *d, int resume_ok)
{
    d->usage++;
    if (!d->active && !resume_ok) {
        d->usage--;             /* resume_and_get-style rollback */
        return -5;
    }
    d->active = 1;
    return 0;
}
static void put(struct device *d) { assert(d->usage > 0); d->usage--; }
int main(void)
{
    struct device d = {0, 0};
    assert(get(&d, 0) == -5 && d.usage == 0);
    assert(get(&d, 1) == 0 && d.usage == 1);
    put(&d);
    assert(d.usage == 0);
    puts("PM reference model: PASS");
    return 0;
}
```

Build/run: `cc -Wall -Wextra -Werror -O2 pm_model.c -o pm_model && ./pm_model`  
Expected output: `PM reference model: PASS`. This validates only the toy model's assertions.

## Observability and validation plan

Use PM tracepoints, ftrace/function graph, dynamic debug, device-link/deferred-probe diagnostics, IRQ counters, DMA/IOMMU fault logs, runtime-PM sysfs counters and subsystem traces. Correlate timestamps across kernel, firmware and userspace with a monotonic clock; never log secrets or assume clocks share a time base.

Validation matrix:
- Repeated runtime idle/resume under I/O and queue saturation.
- System suspend while runtime-suspended and while active.
- Wakeup event at each suspend/resume boundary.
- Supplier probe failure and late supplier registration.
- Firmware crash/timeout during suspend and resume.
- PCIe link loss/AER/FLR with in-flight requests.
- Audio PCM start/stop, XRUN, SoundWire re-enumeration and DSP restart.
- DMA/IOMMU fault injection, KASAN/KCSAN, lockdep and DEBUG_ATOMIC_SLEEP.
- KUnit for state transitions and ownership; kselftest for user-visible suspend/wakeup behavior.
- Measure suspend latency, resume latency, energy, lost events and recovery success—not only callback return codes.

## Alternative designs and trade-offs

**Always resume all devices during system resume:** simple and predictable; costs energy and resume time. Preserving previously runtime-suspended devices can be more efficient on kernel-controlled sleep paths but is only correct when wakeup/power-level semantics and platform handoff permit it.

**Synchronous PM get in every path:** easier to reason about, but adds latency and can sleep. Asynchronous PM/queued work can improve throughput, but requires explicit reference ownership, cancellation and teardown rules.

**Driver-private dependency sequencing:** sometimes necessary for device-internal state, but duplicates framework behavior and risks ordering bugs. Prefer device links, genpd, clock/reset/regulator and subsystem APIs for externally visible dependencies; retain private sequencing only for hardware protocol details.

## Exercises

- **Beginner:** explain the difference between runtime suspend and system suspend; inspect runtime_status and usage attributes.
- **Intermediate:** modify Lab C to model two asynchronous requests where each owns one PM reference; inject submit failure and timeout.
- **Advanced:** design a DSP driver suspend/resume state machine with mailbox crash detection, DMA quiescence, IOMMU context restore, ICC votes and stale-generation rejection. Provide lock ordering and a fault-injection plan.
- **Staff design review:** compare full-power resume with preserving runtime-suspended state for a PCIe accelerator and an always-on audio wake detector. Quantify the latency/energy/complexity trade-offs and state the assumptions that must be validated on silicon.

## Exact upstream source and references

Pinned to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`:
- [Documentation/power/runtime_pm.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)
- [Documentation/driver-api/pm/devices.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/pm/devices.rst)
- [drivers/base/power/runtime.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/runtime.c)
- [drivers/base/power/main.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/main.c)
- [drivers/base/core.c — device links](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/core.c)
- [drivers/base/power/domain.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/domain.c)
- [include/linux/pm_runtime.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_runtime.h)
- [include/linux/pm.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm.h)

Read also the current [runtime PM documentation](https://www.kernel.org/doc/html/latest/power/runtime_pm.html) and [device PM documentation](https://www.kernel.org/doc/html/latest/driver-api/pm/devices.html). When targeting another release, verify APIs and callback behavior against that exact tree.

## Validation status

The shell/C labs above are reproducible instructions. They were **not executed in this authoring run**. No kernel build, suspend/resume cycle, wakeup test, runtime-PM transition, firmware handshake, PCIe recovery, audio stream test, KUnit, kselftest, sanitizer or physical hardware experiment is claimed.

## Knowledge check

1. Why can `pm_runtime_get_sync()` leak a usage reference on failure?
2. Why must an asynchronous DMA request retain a PM reference after submit returns?
3. What is the purpose of `suspend_noirq` and what operations are unsafe there?
4. How do device links affect supplier/consumer ordering?
5. Why does a wake IRQ need a powered path separate from the functional block?
6. Why is a timeout insufficient proof that DMA has stopped?
7. What state must be invalidated after a remote-processor crash?
8. When is restoring every device to full power on system resume preferable?
9. How would you diagnose a device that never autosuspends?
10. How would you test a wake event arriving during resume?

## Interview cross-link

See [INTERVIEW-QUESTION-BANK.md questions 837–846](../../INTERVIEW-QUESTION-BANK.md).
