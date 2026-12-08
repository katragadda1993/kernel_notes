# Lesson 71 — Hardware Accelerator Power, Thermal and Interconnect Co-design

**Level:** Advanced / staff engineering  
**Suggested duration:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Scope:** Runtime PM, OPP/devfreq, clock and regulator sequencing, interconnect bandwidth, thermal cooling, firmware/SCMI, accelerator queue policy and recovery.

> This lesson studies framework contracts and source paths, not a fictional SoC. Register sequences, safe voltages, bandwidth units, thermal limits and firmware behavior must come from the actual hardware documentation and target driver.

## 1. Learning objectives

By the end, you should be able to:

1. Draw the dependency graph from a consumer through clocks, regulators, power domains, interconnects and firmware-managed resources.
2. Distinguish runtime-PM state, device power state, clock rate, voltage, bandwidth vote and thermal cooling state.
3. Explain OPP selection and why voltage/frequency transitions must respect hardware ordering and regulator constraints.
4. Integrate devfreq/OPP with interconnect bandwidth and thermal policy without changing powered-off hardware.
5. Keep PM and bandwidth references alive for asynchronous DMA/firmware work.
6. Design queue-aware performance policy without creating unstable feedback loops.
7. Diagnose resume failures, stale votes, thermal throttling, firmware latency and provider/consumer probe-order problems.
8. Build a validation plan using tracepoints, debugfs, KUnit, kselftest, fault injection and hardware measurements.

## 2. Why this architecture exists

Modern SoCs share power and performance resources. A crypto engine, GPU, DSP, camera ISP and memory controller may be separate Linux devices but contend for the same PLLs, voltage rails, NoC paths, DRAM bandwidth and thermal headroom.

The frameworks intentionally separate policy from mechanism:

- **Runtime PM / genpd:** whether a device or power domain is active.
- **Common clock framework:** clock topology, prepare/enable and rate operations.
- **Regulator framework:** voltage/current constraints and supply relationships.
- **OPP:** valid operating points and their associated voltage/current/bandwidth metadata.
- **devfreq/cpufreq:** performance-state policy and transitions.
- **Interconnect framework:** aggregate bandwidth requests across shared paths.
- **Thermal framework:** cooling constraints and thermal-zone policy.
- **SCMI/firmware:** a transport to a management processor; firmware remains a separate authority with its own latency and failure modes.

These are not interchangeable “power APIs”. A device can be runtime active while thermally capped, have its clock running at a low OPP, hold an interconnect vote, or be logically suspended while an asynchronous child operation still needs resources. The driver must define the ordering and ownership.

## 3. System architecture and data flow

A conceptual SoC path:

```text
Crypto / DSP / GPU / camera consumer
        | runtime-PM reference
        v
Device power domain (genpd) ---- reset controller
        |
        +---- clocks / PLL / mux / gates
        |
        +---- regulators / voltage rails
        |
        +---- OPP / devfreq policy
        |
        +---- interconnect paths (average + peak bandwidth)
        |
        +---- DMA / IOMMU / memory controller
        |
        +---- firmware manager (SCMI / secure monitor / remote PM)
        |
        +---- thermal cooling constraints
```

A performance transition is a coordinated state change, not a single register write. A typical high-level sequence is:

1. Consumer obtains a runtime-PM reference and verifies the device is accessible.
2. Driver determines a target performance state from workload, QoS and thermal constraints.
3. OPP selection validates that the requested rate is supported and obtains associated voltage/bandwidth data.
4. Interconnect vote is raised when the transition requires more fabric bandwidth.
5. Voltage is raised before increasing frequency when required by the platform's electrical constraints.
6. Clock rate is changed and hardware/firmware lock or ready status is checked.
7. Unneeded bandwidth/voltage is reduced only after the new state is safely established.
8. Runtime-PM reference is released only when the device no longer owns asynchronous work.

The exact ordering is provider- and platform-dependent. Do not copy a generic sequence into a driver without reading the provider's contract and the OPP data.

## 4. Framework APIs and call paths

### 4.1 Runtime PM

Important interfaces include:

- `pm_runtime_resume_and_get(dev)`: resume and acquire a usage reference; check the returned error.
- `pm_runtime_get_if_active(dev)`: acquire a reference only if already active; useful where resuming/sleeping is not allowed.
- `pm_runtime_put_autosuspend(dev)`: release a reference and permit delayed autosuspend.
- `pm_runtime_set_autosuspend_delay()`, `pm_runtime_use_autosuspend()`.
- `pm_runtime_mark_last_busy()`.

Do not call a potentially sleeping resume path from hard IRQ context. An IRQ handler should acknowledge/record minimal state and defer work to a context that can acquire the required resources, unless the device is guaranteed powered and the operation is strictly atomic-safe.

**Asynchronous ownership rule:** if submit returns while hardware or firmware still accesses a request, the PM reference cannot be tied only to the submit function's stack lifetime. Transfer ownership to the request/job object and release it on the one terminal path after completion or proven abort.

### 4.2 OPP and devfreq

Useful interfaces and concepts:

- `dev_pm_opp_of_add_table()` / OPP table registration (exact helper availability depends on kernel/config and binding).
- `dev_pm_opp_find_freq_ceil()` / `dev_pm_opp_find_freq_floor()` for supported operating points.
- `dev_pm_opp_set_rate()` where the driver delegates an OPP-managed rate transition.
- `devfreq_add_device()`, `devfreq_update_target()`, `devfreq_suspend_device()`, `devfreq_resume_device()`.
- `struct devfreq_dev_profile` supplies status/target callbacks; governors choose a target but the driver must implement safe hardware transitions.

Do not run a devfreq target operation against powered-off registers. A recent proposed devfreq change addresses calls arriving from PM QoS, sysfs, cooling, OPP notifiers and governors while a device is suspended. See the upstream discussion in section 10. It is **proposed/review**, not a v7.4-rc6 API guarantee.

A robust design keeps suspend state serialized with target updates and defines what happens to pending policy changes. The policy must not race the device power transition.

### 4.3 Clock and regulator contracts

Clock framework concepts:

- `clk_prepare()` / `clk_unprepare()`: may sleep; establish prepared state.
- `clk_enable()` / `clk_disable()`: atomic-context constraints apply; do not assume they can sleep.
- `clk_set_rate()`, `clk_get_rate()`, `clk_round_rate()`.
- `devm_clk_get()`, `devm_clk_get_optional()` and managed enable helpers where appropriate.

Regulator concepts:

- `regulator_set_voltage()` and `regulator_set_voltage_triplet()`.
- `regulator_enable()` / `regulator_disable()`.
- `regulator_get_voltage()`.

The driver must handle regulator constraints, shared supplies, ramp delay, settling time, voltage coupling and errors. A failed voltage change is not permission to continue with a frequency that requires the higher voltage. Roll back only resources that were successfully acquired, and preserve a known-safe state if rollback itself fails.

### 4.4 Interconnect bandwidth

Typical consumer operations:

- `of_icc_get()` / `devm_of_icc_get()` to obtain a path (depending on API/config).
- `icc_set_bw(path, avg_bw, peak_bw)` to vote.
- `icc_put()` or managed lifetime to release the path.

The values and units must match the interconnect provider/API contract (commonly kB/s in the framework interface). Average and peak are not interchangeable: average describes sustained demand; peak constrains burst capacity. A peak vote does not guarantee a physically reserved bandwidth unless the provider/hardware defines that behavior.

For a DSP audio stream, derive demand from sample rate, channel count, sample width, memory traffic and buffering—not merely the PCM payload rate. Include descriptor fetches, read/write amplification, concurrent streams and shared DRAM traffic where the hardware architecture requires it.

### 4.5 Thermal integration

Thermal cooling devices constrain a device's performance state. A cooling state is a policy level, not necessarily a direct clock frequency. The devfreq cooling implementation maps cooling levels to frequency constraints using the OPP/devfreq model.

Never make a driver fight the thermal framework by repeatedly restoring a preferred high frequency after cooling has capped it. The driver reports capability and implements transitions; policy aggregation belongs in the framework/governor path.

## 5. Queue-aware performance policy

A simple policy can use queue depth, outstanding bytes and deadline pressure:

```text
load = outstanding_bytes / observation_window
target = clamp(performance_for(load, latency_target),
               thermal_min, thermal_max)
```

This is only a model. Real governors use framework-specific status and constraints.

Compare two designs:

| Design | Advantages | Risks |
|---|---|---|
| Fixed OPP for active workload | Predictable latency, simple validation | Wastes power; thermal throttling may still intervene |
| Queue/deadline-aware devfreq | Can reduce energy at low load and raise performance under pressure | Feedback oscillation, sampling delay, governor interaction and added state |

A third option is workload-class QoS (e.g. audio real-time versus batch crypto). It can protect latency but risks over-voting shared resources and starving other clients. Use bounded votes, hysteresis and explicit release.

Avoid a controller that increases frequency because queue depth rose, then immediately lowers it because the queue drained. Use a measured sampling interval, hysteresis, minimum residency where appropriate and a clear policy for thermal caps.

## 6. Failure-first engineering scenarios

### Scenario A — runtime suspend while DMA remains active

Submission returns; the PM usage count drops; autosuspend gates the accelerator or interconnect while descriptors remain device-owned.

**Correct investigation:** correlate submit, PM get/put, DMA map/unmap, IRQ, completion and runtime-suspend events. Keep request-owned references through completion/abort. A timeout alone does not prove bus-master quiescence.

### Scenario B — thermal cap races with resume

Cooling changes the maximum OPP while the device is suspended. A resume path restores a stale cached rate above the current cap.

**Correct investigation:** establish one serialized policy state, re-evaluate current constraints on resume and ensure the target callback never touches powered-off hardware. Do not cache an unconstrained target as the resume truth.

### Scenario C — interconnect vote released too early

A DSP command completes from the CPU's perspective, but firmware has queued a follow-on DMA burst. The driver drops the bandwidth vote on the first mailbox notification.

**Correct investigation:** define the firmware completion contract. Distinguish command accepted, processing complete, DMA complete and buffers reusable. Keep vote ownership until the documented final event.

### Scenario D — provider probe ordering

A clock, power-domain or interconnect provider is not synchronized when consumers begin probing. Boot firmware's initial resource state may be changed too early or a consumer may observe an incomplete provider state.

**Correct investigation:** inspect fw_devlink, provider/consumer relationships and the framework's sync-state behavior. The proposed shared sync_state series discussed in section 10 is not assumed present in the baseline.

### Scenario E — clock lock polling in atomic context

A PLL lock operation may take hundreds of microseconds. Busy-waiting in an atomic clock callback can monopolize CPU time and violate framework expectations.

**Correct investigation:** inspect whether the operation belongs in prepare versus enable, and use a sleepable polling API only in a sleepable callback. The Realtek RTD1625 review series in section 10 explicitly moved a potentially 500-us wait into prepare context.

### Scenario F — firmware/SCMI latency dominates boot or transitions

A provider reports hundreds of clocks and the SCMI clock driver discovers all of them synchronously, although Linux references only a small subset.

**Correct investigation:** measure protocol messages and probe dependency latency. Do not assume a proposed on-demand discovery design is available in the kernel release.

## 7. Observability

Collect timestamps and state transitions with tracepoints/ftrace and driver-specific trace events. Useful evidence includes:

- Runtime-PM usage count, active/suspended transitions and resume errors.
- Requested versus selected OPP/rate and the reason for the target.
- Regulator voltage requests/results and clock set-rate results.
- Interconnect average/peak votes and provider errors.
- Thermal zone temperature, trip, cooling state and effective cap.
- Queue depth, bytes in flight, deadline misses and completion latency.
- SCMI message count/latency and firmware status.
- DMA map/unmap counts, IOMMU faults and request generation.

Useful interfaces (availability is configuration/provider-dependent):

```sh
# Inspect runtime-PM state for a known device
D=/sys/bus/platform/devices/DEVICE
cat "$D/power/runtime_status" 2>/dev/null
cat "$D/power/runtime_active_time" 2>/dev/null
cat "$D/power/runtime_suspended_time" 2>/dev/null

# Inspect devfreq devices and their attributes
find /sys/class/devfreq -maxdepth 2 -type f 2>/dev/null | sort

# Inspect thermal zones and cooling devices
for f in /sys/class/thermal/thermal_zone*/temp; do
    printf '%s: ' "$f"; cat "$f"
done
find /sys/class/thermal -maxdepth 2 -type f 2>/dev/null | sort

# Inspect interconnect debugfs only when mounted and enabled
mount | grep debugfs
find /sys/kernel/debug/interconnect -maxdepth 3 -type f 2>/dev/null
```

Do not assume every system exposes the same sysfs attributes or debugfs layout. Record missing interfaces as unavailable, not as zero.

## 8. Runnable lab — characterize policy without changing hardware

This read-only shell script snapshots available devfreq, thermal and runtime-PM information. It deliberately does not write frequency, voltage, cooling or bandwidth controls.

```sh
#!/bin/sh
set -eu
echo "kernel: $(uname -r)"
echo "devfreq:"
for d in /sys/class/devfreq/*; do
    [ -d "$d" ] || continue
    echo "[$d]"
    for a in name governor cur_freq min_freq max_freq target_freq; do
        [ -r "$d/$a" ] && printf '  %s=' "$a" && cat "$d/$a"
    done
done
echo "thermal:"
for z in /sys/class/thermal/thermal_zone*; do
    [ -d "$z" ] || continue
    echo "[$z]"
    for a in type temp mode policy; do
        [ -r "$z/$a" ] && printf '  %s=' "$a" && cat "$z/$a"
    done
done
echo "runtime PM devices (platform):"
for p in /sys/bus/platform/devices/*/power/runtime_status; do
    [ -r "$p" ] || continue
    printf '%s=' "$p"
    cat "$p"
done
```

Run:

```sh
chmod +x snapshot-power.sh
./snapshot-power.sh
```

**Expected output:** kernel version and only the attributes exported by the running kernel/drivers. Empty sections can mean the subsystem/device is absent or not exposed. No hardware setting is modified.

## 9. Exercises

**Beginner**
1. Explain why runtime-PM active does not imply maximum performance.
2. Calculate raw PCM payload bandwidth for 4 channels, 96 kHz, 32-bit samples. Explain why the NoC vote may be higher.
3. Distinguish OPP, devfreq, interconnect and thermal cooling.

**Intermediate**
1. Draw the resource ownership graph for an asynchronous crypto request.
2. Define a state machine for suspend, resume, thermal cap and pending target update.
3. Design a queue-depth policy with hysteresis and bounded latency.
4. Explain how average and peak interconnect votes should be derived and validated.

**Advanced/staff**
1. Review a devfreq target callback for PM QoS/sysfs/governor updates racing runtime suspend.
2. Design a DSP firmware handshake that distinguishes accepted, processed and DMA-safe completion.
3. Propose failure injection for regulator failure, clock-lock timeout, ICC error, SCMI timeout and thermal emergency.
4. Compare fixed OPP, devfreq governor and workload QoS for latency, power, fairness, complexity and upstream acceptance.
5. Explain what happens if a provider cannot restore state after resume and how consumers avoid accessing registers in the failed state.

## 10. Upstream merge and trend watch — 2026-12-08 15:12 IST

### Release/tree status

Kernel.org currently lists:

- Mainline **7.4-rc6** (2026-12-06; pre-release).
- Stable **7.3.8**.
- LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**.
- **5.15.227** and **5.10.276** marked EOL.
- Latest listed linux-next: **next-20261207**.

Sources: [kernel.org](https://www.kernel.org/), [kernel archive](https://cdn.kernel.org/), [release lifecycle](https://www.kernel.org/releases.html). A linux-next snapshot is an integration tree, not a released kernel.

### Briefing: selected changes and review activity

1. **Proposed/review — devfreq suspend/update serialization (v7, Dec 5).**  
   [Patch discussion](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14508.html). The report describes PM QoS, sysfs, cooling, OPP notifiers and governors reaching `->target()` while the device is powered down. The proposed series serializes suspend count changes with devfreq locking, defers applicable updates and applies them on resume while preserving special passive-governor behavior. It also documents failure semantics for suspend/resume. Impact: GPU/DSP/camera drivers must not touch powered-off registers. It is not assumed merged in v7.4-rc6.

2. **Proposed/review — shared `sync_state` helper for clocks, interconnect and genpd (v4, Dec 6–7).**  
   [Maintainer-thread archive](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/16802.html). One provider device may expose several resource frameworks, but driver core currently has one sync_state callback slot. The series proposes a shared helper so clock, ICC and genpd frameworks can all participate once consumers have probed. This addresses callback collision and initial-state synchronization. Do not claim the helper exists in the baseline.

3. **Proposed/review — SCMI clock discovery on demand (RFC, Nov 13; ping Dec 2).**  
   [RFC with message-count and boot-time analysis](https://lkml.rescloud.iu.edu/2612.0/04231.html). The author reports synchronous discovery of all firmware clocks, with cost scaling as clock count × protocol messages × transport latency. A measured example cites 432 clocks, only four DT references and roughly 129 ms of SCMI clock traffic on the example platform. The proposal discovers on first use and optionally registers only DT-referenced clocks. It trades complete clock visibility/overlay flexibility and notifier semantics for reduced boot work. The author also reports issues found by review/static analysis to fix before a new version. This is RFC, not shipped behavior.

4. **Proposed/review — Realtek RTD1625 clock/reset support (v17, Nov 24; activity visible Dec 8).**  
   [v17 series](https://lists.openwall.net/linux-kernel/2026/11/24/257). Clock and reset share register space; the series uses an auxiliary device to separate reset-controller ownership. The PLL power-on sequence moved from `.enable()` to sleepable `.prepare()` because readiness polling can take up to 500 us; it replaces atomic polling with `regmap_read_poll_timeout()` and relies on prepare-lock serialization. This is a concrete framework-context lesson, but remains review activity, not baseline support.

5. **Merged mainline, already present before this checkpoint — v7.4-rc6 merge set.**  
   Linus history shows Dec 6 merges for trace, x86, sched, perf, locking, parisc, VFS, FireWire, BPF and I2C; latest individual commits remain Dec 7 `36727e3`, `13781ef`, `266bb18`. [Mainline history](https://github.com/torvalds/linux/commits). These were already in the v7.4-rc6 history before the 14:16 checkpoint; this is reconciliation/context, not a new post-checkpoint merge. No new Dec 8 mainline merge was confirmed in the retrieved history.

6. **Released/stable — stable and LTS updates.**  
   The Dec 6 stable/LTS releases listed above are published archives, distinct from the v7.4-rc6 development tree.

### Evidence-backed trend observations

- **Resource-provider synchronization is an active integration problem (medium confidence).** The shared sync_state v4 series spans clock, ICC and genpd; the separate SCMI RFC highlights provider discovery and fw_devlink critical-path costs. These are two related but distinct proposals, not proof of a merged generic solution.
- **Power-state races are recurring correctness risks (medium confidence).** The devfreq suspended-target series and earlier PM/runtime-PM driver fixes both show asynchronous policy sources outliving hardware accessibility. Treat every governor, sysfs, thermal and notifier callback as a potential concurrent target source.
- **Sleepable versus atomic clock operations are a real driver-design constraint (high confidence for the cited series).** RTD1625 review moved a long PLL lock wait to prepare context. Do not generalize the specific 500-us hardware wait to all PLLs.
- **Boot-time firmware protocol cost can dominate probe dependencies (emerging, platform-specific).** The SCMI RFC supplies a concrete 432-clock example; the proposed optimization has explicit visibility and dynamic-DT trade-offs. One RFC is not yet a broad ecosystem trend.
- **AI-assisted kernel engineering:** no new evidence in this checkpoint changes the previous assessment. Do not infer adoption trends from isolated mentions; human review, reproducers and tests remain decisive.

### Source archaeology and validation status

Lesson 71 references are pinned to v7.4-rc6. The review series above are linked by dated lore archives and classified as proposed/review. The source/maintainer rationale is distinguished from engineering interpretation in each section. No local upstream clone, git blame session, kernel build, devfreq operation, thermal stress test, SCMI measurement, KUnit, kselftest, sanitizer, benchmark or physical hardware experiment was executed in this run.

## 11. References — pinned baseline

- [Runtime PM documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)
- [OPP library documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/opp.rst)
- [Devfreq documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/devfreq.rst)
- [Common clock framework](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/clk.rst)
- [Regulator API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/regulator/consumer.rst)
- [Interconnect framework](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/interconnect.rst)
- [Thermal sysfs API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/ABI/testing/sysfs-class-thermal)
- [SCMI documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/firmware-guide/arm_scmi)
- [Driver core device links](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/device_link.rst)

## 12. Completion record

This is a teaching and design lesson. The read-only sysfs snapshot is a runnable lab, but it was not executed here. No kernel build, hardware transition, devfreq suspend/resume test, thermal stress, SCMI measurement, KUnit, kselftest, sanitizer or benchmark is claimed. Hardware-specific voltage/frequency limits and resource sequencing remain unverified until tested on the target SoC.
