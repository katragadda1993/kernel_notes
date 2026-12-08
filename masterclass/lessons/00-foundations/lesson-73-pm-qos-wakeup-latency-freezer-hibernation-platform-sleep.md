# Lesson 73 — PM QoS, Wakeup Latency, Freezer, Hibernation and Platform Sleep

**Level:** Intermediate → Advanced → Staff  
**Estimated study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 71–72; runtime PM, device links, genpd, clocks, regulators, DMA and IRQ ownership.

> This lesson distinguishes verified source behavior, documented framework contracts, engineering interpretation and hypothetical platform proposals. The labs are reproducible instructions; no execution or hardware result is claimed.

## Learning objectives

By the end, you should be able to:
1. Explain PM QoS latency constraints and how they constrain system suspend-state selection.
2. Distinguish wakeup capability, wakeup enablement, wakeup events and wakeup-source accounting.
3. Explain freezer users, kernel threads, workqueues and the risks of freezing a task that owns progress needed by suspend.
4. Compare suspend-to-idle, platform deep suspend and hibernation.
5. Trace hibernation image creation, storage, restore and the separate boot/restore-kernel phases.
6. Debug wake IRQ routing, firmware handoff, resume ordering and failed image restore.
7. Design a validation matrix that includes latency, energy, data integrity, DMA quiescence and recovery.

## 1. Why this matters

Runtime PM asks whether one device can be idle while the system remains running. System sleep asks whether a much larger set of CPUs, devices, buses and firmware services can enter a coordinated low-power state. PM QoS expresses latency constraints; wakeup policy expresses which events must bring the system back; the freezer creates a quiescent userspace/kernel-task boundary; platform firmware may then enter a deeper state. Hibernation instead saves a memory image and powers down, then restores execution from that image.

These are related but not interchangeable mechanisms:
- A latency constraint does not itself make a device wake-capable.
- A wakeup-capable device is not necessarily configured as a wake source.
- A wake event does not imply that the functional device's main register bank is powered.
- Freezing tasks does not stop a DMA engine or remote processor.
- A successful hibernation image write does not prove that the image can be restored on a later boot.

## 2. Historical and architectural motivation

Linux evolved from basic suspend hooks toward a device PM core, wakeup-source accounting, QoS constraints and hibernation support. The design separates policy (which sleep depth is acceptable), device mechanics (how each device suspends), and platform mechanics (how the SoC/firmware enters the selected state). This separation allows generic drivers to participate without hard-coding board-specific sleep registers.

**Documented contract:** PM QoS latency constraints represent a maximum acceptable resume latency. Lower permitted latency can rule out deeper states. The platform's actual state menu and measured latency remain platform-specific.

**Engineering interpretation:** A latency number is not an energy guarantee. A platform may have several states with similar latency but different residency thresholds, exit energy and firmware overhead. Measure the actual platform.

## 3. PM QoS model and call-path walkthrough

Relevant v7.4-rc6 sources:
- [include/linux/pm_qos.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_qos.h)
- [kernel/power/qos.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/qos.c)
- [drivers/cpuidle/governors/menu.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/cpuidle/governors/menu.c)
- [Documentation/power/pm_qos_interface.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/pm_qos_interface.rst)

Conceptual path:
1. A consumer adds or updates a PM QoS request.
2. The QoS core aggregates active requests for the relevant class.
3. CPU idle/system-sleep policy consults constraints when choosing a state.
4. A state whose exit latency violates the constraint must not be selected.
5. Request removal/update changes the aggregate; the policy must observe the new constraint.

Do not confuse CPU latency QoS, device-specific resume latency QoS, frequency QoS and throughput/bandwidth requests. They have different consumers and units. Inspect the exact class and call path before interpreting a sysfs value.

### Design trade-off

**Per-device latency request:** precise ownership and can be tied to a device's active requirement; more bookkeeping and risk of leaked requests.

**Global latency request:** simple for a platform-wide requirement; over-constrains unrelated devices and can prevent deep idle for the entire system.

Prefer the narrowest scope that expresses the actual dependency. Remove/update requests on every success, error, close and teardown path.

## 4. Wakeup sources: capability, policy and event are separate

Pinned sources:
- [drivers/base/power/wakeup.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/wakeup.c)
- [include/linux/pm_wakeup.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_wakeup.h)
- [Documentation/driver-api/pm/devices.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/pm/devices.rst)

The driver/platform describes wake capability; userspace/system policy controls whether wakeup is enabled; the IRQ/event path reports a wake event and the PM core accounts for it. Device-specific APIs include `device_init_wakeup()`, `device_may_wakeup()`, `pm_wakeup_event()` and `pm_stay_awake()/pm_relax()` (use the API appropriate to the event and target kernel).

Typical wake path:
1. Configure an always-on or retained interrupt route.
2. Program device wake detection while the functional block is accessible.
3. Ensure the interrupt controller and power domain preserve the wake route.
4. Enter sleep only after pending wake events are checked.
5. On wake, restore suppliers and clocks before any handler touches ordinary device registers.
6. Identify and acknowledge the wake source; clear stale status without losing a new event.

**Failure-first:** If the wake IRQ handler reads a register in a power-gated domain, it can fault, return all ones or wedge the bus. The top-level wake path may need to record the event and defer functional register access until resume.

## 5. Freezer: quiescing tasks is not quiescing hardware

Pinned sources:
- [kernel/freezer.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/freezer.c)
- [include/linux/freezer.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/freezer.h)
- [kernel/power/process.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/process.c)

The freezer is used to stop selected tasks from changing userspace-visible state during system transitions and hibernation. Kernel threads that participate must use freezer-aware mechanisms where appropriate and must not hold resources that prevent the freezer or suspend path from making progress.

Important distinction:
- Frozen task: scheduler does not let that task run normally until thawed.
- Quiesced driver: submissions are blocked and asynchronous activity is drained.
- Quiesced device: hardware no longer accesses memory or generates unexpected work.
- Quiesced remote processor: firmware has acknowledged a protocol-specific stop or reset is asserted and bus mastering is disabled.

A frozen userspace process does not stop PCIe DMA, SoundWire traffic, DSP firmware or a mailbox controller.

### Deadlock example

A suspend thread waits for a work item. The worker is frozen while waiting for a completion that only the suspend thread can produce. The system cannot make progress. Analyze wait-for graphs and freezer-aware waits; do not blindly mark every thread freezable.

## 6. Suspend-to-idle versus platform deep suspend

Pinned documentation:
- [Documentation/admin-guide/pm/sleep-states.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/sleep-states.rst)
- [kernel/power/suspend.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/suspend.c)
- [drivers/base/power/main.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/main.c)

**Suspend-to-idle (s2idle):** software-coordinated idle. Devices are suspended through normal device PM ordering, CPUs enter idle and wake events return execution. It is generally more portable but may retain more platform power.

**Platform deep sleep (for example ACPI S3 or a firmware-described SoC state):** platform-specific handoff can power down more domains and memory interfaces. It has stricter firmware, wake routing and context-restoration requirements.

The name exposed by `/sys/power/mem_sleep` is platform-dependent. Do not assume every machine implements deep sleep or ACPI S3.

## 7. Hibernation: image creation and restore

Pinned sources:
- [kernel/power/hibernate.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/hibernate.c)
- [kernel/power/snapshot.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/snapshot.c)
- [kernel/power/swap.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/swap.c)
- [Documentation/power/swsusp.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/swsusp.rst)

Conceptual hibernation flow:
1. Userspace is notified and tasks are frozen.
2. Devices are prepared and suspended in the required order.
3. The kernel creates a snapshot of memory state, excluding pages that cannot or should not be restored as ordinary RAM.
4. The image is written to configured storage.
5. The machine powers down.
6. A later boot starts a restore-capable kernel, locates the image and validates it.
7. The restore path maps/copies snapshot pages and resumes the saved kernel context.

The restore kernel is not simply the saved kernel continuing from the point where power was removed. Bootloader/initramfs/resume-device configuration and image compatibility matter.

### Hibernation safety

- Reserve/configure the correct resume device and offset for the target deployment.
- Ensure storage and encryption keys are available early enough.
- Treat image integrity/authenticity as a security boundary; do not assume a raw image is trusted.
- A kernel update, changed memory layout, firmware change or incompatible hardware state can invalidate assumptions.
- A failed restore must fall back safely to a normal boot without corrupting the only usable root filesystem.

**Never run hibernation experiments on a production machine or valuable data without a tested backup and recovery route.**

## 8. Platform firmware and SoC integration

For ACPI systems, platform sleep entry is coordinated through ACPI firmware interfaces and wake GPE/interrupt configuration. For DT-based SoCs, PSCI, SCMI, genpd and platform-specific firmware may coordinate CPU and device power states. These are not interchangeable APIs.

DSP/audio example:
- Stop new PCM submissions.
- Drain or abort DMA with a hardware-defined quiescence guarantee.
- Stop DSP streams and await a bounded firmware handshake.
- Preserve the always-on wake path if required.
- Suspend codec/DAI/SoundWire components in dependency order.
- Resume clocks/regulators and controller before restarting remote firmware.
- Re-establish stream state and validate a new firmware generation before publishing the PCM path.

PCIe example:
- Stop queue submissions and mask device interrupts.
- Drain outstanding requests; do not equate host task freeze with endpoint DMA stop.
- Follow PCI core and platform PME/wake configuration.
- On resume, validate link, config space, BAR accessibility, MSI/MSI-X state and device-specific reset recovery before restarting queues.

## 9. Concurrency, lifetime and failure-first analysis

At least these cases must be reviewed:
1. **QoS request leak:** a driver error path leaves a latency constraint active, preventing deep idle indefinitely.
2. **Wake event race:** an event arrives between status check and final sleep entry; use the platform/PM core's established wakeup protocol.
3. **Freezer deadlock:** a freezable worker owns progress needed by suspend or waits on a task that is already frozen.
4. **DMA after freeze:** the device continues bus mastering after userspace is frozen; buffer lifetime is violated if memory is reclaimed.
5. **Hibernation restore mismatch:** changed firmware/device state makes saved register assumptions invalid.
6. **Wake IRQ before supplier resume:** handler touches an unpowered clocked register bank.
7. **Thermal/QoS conflict:** a latency request prevents deep idle while thermal policy constrains performance; diagnose policy interaction rather than forcing a state.

For every async operation define: submitter, hardware owner, completion authority, timeout/reset arbitration, PM/QoS references, DMA lifetime and terminal callback. A timeout is not proof of hardware quiescence.

## 10. Debugging and observability

Useful interfaces/tools (availability/configuration vary):
- `cat /sys/power/state`
- `cat /sys/power/mem_sleep`
- `cat /sys/power/pm_wakeup_irq`
- `cat /sys/kernel/debug/wakeup_sources` (debugfs/config dependent)
- `cat /sys/devices/system/cpu/cpuidle/current_driver` and per-state statistics where present
- `cat /sys/kernel/debug/suspend_stats` where configured
- `trace-cmd record -e power -e irq -e sched sleep 5` (tracepoint availability varies)
- ftrace power events, dynamic debug, PM test modes, lockdep, KASAN/KCSAN and function-graph tracing.

Do not assume a debugfs file exists on every kernel. Record kernel config, exact state, wake source, timestamps, device PM callbacks, IRQ and firmware generation. Clock domains may differ; correlate using trace timestamps and explicit synchronization markers.

## 11. Runnable labs

### Lab A — Read-only sleep capability inventory

```sh
uname -a
cat /sys/power/state
cat /sys/power/mem_sleep 2>/dev/null || true
cat /sys/power/disk 2>/dev/null || true
cat /sys/power/pm_wakeup_irq 2>/dev/null || true
```

Expected output: kernel identity plus the sleep states supported by that machine. Values are hardware/configuration dependent; no specific state is guaranteed.

### Lab B — Inspect wakeup-source accounting

```sh
sudo mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
sudo cat /sys/kernel/debug/wakeup_sources
```

Expected output: a table of registered wakeup sources and event/active counts on kernels that expose it. Absence of the file is not proof that wakeup support is absent.

### Lab C — Inspect PM QoS interfaces without changing policy

```sh
find /sys/devices -path '*/power/*latency*' -o -path '*/power/*wakeup*' 2>/dev/null | head -80
grep -R . /sys/devices/*/power/wakeup 2>/dev/null | head -40
```

Expected output: available per-device attributes; device inventory and permissions vary. Do not write arbitrary latency or wakeup values on a production system.

### Lab D — Disposable VM suspend experiment

Use a disposable QEMU/VM with a known-good snapshot and console access. First inventory supported sleep modes, then test only a mode explicitly supported by the guest/platform. Capture dmesg and power trace events before and after. Do not claim guest results represent physical SoC deep sleep.

## 12. Exercises

**Beginner**
1. Explain the difference between wakeup-capable and wakeup-enabled.
2. Compare s2idle and hibernation.
3. Explain why freezer does not stop DMA.

**Intermediate**
1. Trace one PM QoS request from add/update to policy aggregation and removal.
2. Draw the wake IRQ path for an always-on GPIO controller and a power-gated DSP.
3. Explain how a freezable worker can deadlock suspend.

**Advanced**
1. Design an async DMA suspend protocol with bounded drain, timeout, reset and proven quiescence.
2. Analyze hibernation restore with a changed PCIe topology and firmware revision.
3. Build a test matrix for wake IRQ storms, lost wake events, QoS leaks, hibernation image corruption and resume failures.

**Staff-level design review**
Compare global latency constraints with per-device QoS. Quantify system-wide idle residency loss, wake latency, energy, ownership complexity and user-visible SLA. Explain which evidence would justify a global constraint.

## 13. Validation plan

Use KUnit for pure state/aggregation helpers where practical; kselftest for user-visible PM interfaces; PM test modes for callback-order diagnosis; tracepoints for callback and wake latency; fault injection for failed device suspend/resume and storage/image errors; KASAN/KCSAN/lockdep for lifetime/race issues. On target hardware, repeat cold boot, warm boot, runtime PM, s2idle, deep sleep, hibernation, wake IRQ, PCIe recovery, audio/DSP restart and repeated cycles.

Acceptance criteria:
- No DMA or firmware access to reclaimed memory.
- Every PM/QoS/wakeup reference is balanced.
- Wake events are neither lost nor spuriously attributed.
- Resume restores suppliers before consumers.
- Failed hibernation restore safely falls back to normal boot.
- Measured latency and energy satisfy explicit platform requirements.

## 14. Source references

All implementation links are pinned to commit `292ac9b693fa0ccb541abb54c60a8507507ce364` (v7.4-rc6):
- [PM QoS API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/pm_qos.h)
- [PM QoS core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/qos.c)
- [Wakeup core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/power/wakeup.c)
- [Freezer](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/freezer.c)
- [System suspend](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/suspend.c)
- [Hibernation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/hibernate.c)
- [Snapshot](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/snapshot.c)
- [Swap/image I/O](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/power/swap.c)
- [PM QoS documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/pm_qos_interface.rst)
- [System sleep states](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/pm/sleep-states.rst)
- [Hibernation documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/swsusp.rst)

---
**Execution status:** labs not run in this authoring session. No kernel build, suspend/resume, hibernation, wake IRQ, PM QoS write, QEMU or physical hardware result is claimed.
