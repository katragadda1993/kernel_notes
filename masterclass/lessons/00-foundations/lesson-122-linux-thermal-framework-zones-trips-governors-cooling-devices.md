# Lesson 122 — Linux Thermal Framework Internals: Zones, Trips, Governors and Cooling Devices

**Level:** Advanced → Senior → Staff  
**Source baseline:** Linux v7.4-rc6 (6 December 2026); all source links below are release-pinned.  
**Prerequisites:** Lessons 18, 107, 118–121 (clocks/regulators/PM; SCMI; sensor telemetry).  
**Status:** Instructional labs only. No kernel build, target-board test or thermal calibration is claimed.

## Learning objectives

By the end, you should be able to:

1. Trace a sensor sample through a thermal zone, trip evaluation, governor and cooling-device update.
2. Distinguish temperature measurement, trip crossing, mitigation vote, requested cooling state and achieved physical cooling.
3. Explain passive/active/hot/critical trips, hysteresis, polling and event-driven updates.
4. Read thermal-zone and cooling-device bindings from firmware description without assuming every platform uses the same topology.
5. Debug governor state, cooling-instance bounds, power-allocation inputs and asynchronous actuator latency.
6. Design tests for missing trips, stale samples, governor teardown, actuator failure and multi-device thermal contention.

## 1. Why this framework exists

Thermal management is a feedback-control problem spanning hardware sensors, firmware, kernel policy and actuators. A sensor driver alone cannot decide how a shared SoC should trade CPU throughput, DSP deadlines, GPU work, fan noise and energy. The thermal framework provides common abstractions for thermal zones, trips, governors, cooling devices and their bindings.

The framework evolved from board-specific temperature polling and ad-hoc throttling toward reusable policy and cooling-device interfaces. The documented interfaces are in the kernel thermal documentation; the exact implementation details below are observations of the v7.4-rc6 source tree, not claims about a particular vendor's silicon.

**Design motivation:** separate *what is hot* (zone/sensor), *when action is needed* (trip), *how policy chooses mitigation* (governor), and *which actuator can apply it* (cooling device). This makes policy reusable across CPUFreq, devfreq, fans and platform-specific cooling devices.

## 2. Architecture and data flow

```text
sensor driver / SCMI / hwmon
          |
          v
thermal zone: temperature + trip descriptors
          |
          v
trip crossing / hysteresis / update
          |
          v
thermal governor (step_wise / fair_share / power_allocator / user_space)
          |
          v
thermal instances: zone <-> cooling-device bindings and limits
          |
          v
cooling-device set_cur_state()
          |
          +--> CPUFreq / devfreq cooling
          +--> fan / PWM cooling
          +--> platform-specific actuator
          |
          v
physical response (frequency, power, airflow, workload admission)
```

A temperature update does not imply an immediate cooling transition. Work may be queued; a governor computes a target; a cooling device may clamp it; CPUFreq/devfreq or firmware may apply it asynchronously; hardware may have settling time. Record timestamps at each boundary when measuring control-loop latency.

### Four distinct states

- **Measured:** temperature and sample validity/freshness from the sensor.
- **Policy:** trip state and governor's requested mitigation.
- **Framework:** target/current cooling-device state as represented by the cooling-device API.
- **Physical:** actual frequency, voltage, power, fan RPM or junction-temperature response.

Never infer the last from the first three without platform-specific readback or measurement.

## 3. Core objects and semantics

- **Thermal zone:** represents a monitored thermal region and its temperature/trip operations.
- **Thermal trip:** threshold and type; passive trips generally request performance reduction, active trips often activate active cooling, hot/critical trips can invoke emergency handling. Exact platform policy and critical handling must follow the binding and implementation.
- **Hysteresis:** distinct rising and falling thresholds prevent rapid toggling around a boundary. It is not a substitute for sensor filtering or stable actuator control.
- **Thermal governor:** converts zone/trip state into cooling-device targets.
- **Cooling device:** actuator with a bounded state range; state meaning is device-specific (for CPU cooling, higher state usually means more throttling, but do not generalize blindly).
- **Thermal instance:** binding between a zone trip and a cooling device, including limits/weighting used by policy.

A thermal zone may have no passive or active trips. That is a valid configuration; code must not manufacture a trip descriptor from a NULL pointer. This is not merely defensive style: see the released NULL-dereference correction in the upstream checkpoint below.

## 4. Important call-path map (v7.4-rc6)

Start from these exact files:

- [Thermal core](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thermal)
- [Thermal core header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/thermal.h)
- [Thermal sysfs implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/thermal_sysfs.c)
- [Step-wise governor](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/gov_step_wise.c)
- [Power allocator governor](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/gov_power_allocator.c)
- [CPUFreq cooling](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/cpufreq_cooling.c)
- [Devfreq cooling](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thermal)
- [Thermal documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api/thermal)

Typical conceptual flow (verify exact function names and locking in the pinned tree):

1. Sensor provider reports a temperature through its thermal-zone operation or update path.
2. Thermal core obtains the current temperature and evaluates configured trips.
3. Trip state changes cause the zone/governor update path to run; depending on the path, updates may be scheduled rather than performed in the sensor callback.
4. Governor examines trip state and thermal instances, then computes target cooling states.
5. Core invokes cooling-device state changes subject to per-instance limits and device state bounds.
6. Cooling provider maps state to a concrete policy: CPU frequency cap, devfreq limit, PWM duty or platform action.
7. Provider/framework state and independent physical telemetry must be correlated to confirm effect.

For source archaeology, use `git log --follow -- drivers/thermal/gov_step_wise.c`, `git blame v7.4-rc6 -- drivers/thermal/gov_power_allocator.c`, and inspect the commit introducing each NULL/empty-trip guard. Separate commit-author rationale from your interpretation.

## 5. Governor choices: compare, do not cargo-cult

### Step-wise

Changes cooling state in steps as trip severity changes. It is comparatively understandable and can be robust with carefully selected bounds/hysteresis. It may react coarsely and can oscillate if sensor noise, delayed actuator response or badly chosen lower bounds interact.

### Power allocator

Uses a power-oriented control model to distribute a thermal budget among cooling actors. It depends on meaningful power models, actor weights, sustainable power and valid trip configuration. A missing trip or invalid actor model is not equivalent to a zero-temperature reading.

### Other policies

Fair-share and user-space policies have different assumptions and trust boundaries. User-space control adds flexibility but introduces scheduling, privilege, failure and response-time dependencies. Do not use a user-space daemon as the sole safety mechanism for a critical thermal limit unless the platform architecture explicitly guarantees an independent hardware failsafe.

**Trade-offs:** step-wise is simpler and often easier to validate; power allocation can coordinate actors against a budget but needs credible models and more careful validation. Latency, power, fairness, noise, memory and maintainability depend on the platform and workload.

## 6. Cooling-device implementation contract

A cooling provider exposes a finite state space and operations to read maximum/current state and apply a requested state. The thermal core can only reason correctly if the mapping is monotonic and documented for that provider.

For a CPUFreq cooling device, a state commonly maps to a frequency cap or a position in a frequency table. A shared CPUFreq policy may cover multiple CPUs; the cooling device must respect policy topology and hotplug changes. For devfreq, a cap can constrain an accelerator or memory controller. A fan provider may map state to PWM/RPM, with spin-up delay and minimum stable duty.

**SoC integration example:** a passive trip can request CPU and DSP cooling, while the memory/NoC path may be a separate devfreq/interconnect policy. If the DSP is already at minimum frequency, extra CPU throttling may not fix audio underruns caused by a saturated interconnect. Thermal policy and performance telemetry must be correlated with DMA completion latency and ALSA XRUN timestamps.

## 7. Firmware description and topology

Thermal zones, trip points, cooling maps, sensor phandles and cooling-device references are described by firmware interfaces such as Device Tree bindings or ACPI/platform mechanisms. Validate binding schemas and the actual board description. Do not copy a cooling map from another SoC and assume sensor IDs, units, trip temperatures or actuator state polarity match.

A sensor may be exposed via SCMI, hwmon or IIO and then connected to thermal policy. The sensor transport is not itself a governor. A cooling map is not proof that the actuator physically reaches its requested state.

## 8. Concurrency, lifetime and error handling

1. **Sensor update versus zone removal:** callbacks and queued work must not access a freed zone/provider. Understand unregister ordering and work cancellation/synchronization.
2. **Governor switch versus update:** policy state and thermal instances may be changing while updates are requested. Follow the core's locking and lifetime rules; do not add a second lock around callbacks without lock-order analysis.
3. **Cooling device hot-unplug:** a provider can disappear while a zone still has bindings. Error paths must detach instances and prevent stale callbacks.
4. **Actuator failure:** a successful framework state update is not necessarily a successful physical transition. Propagate provider errors and preserve observability.
5. **Sensor stale/error:** do not silently reuse an old plausible temperature as fresh. Keep sample age and validity distinct.
6. **Critical trip:** understand the platform's emergency action and hardware protection. A normal governor queue is not a guaranteed emergency response path.

Use lockdep for lock ordering, KASAN for lifetime, KCSAN for data races, and fault injection for provider errors. Avoid sleeping in atomic contexts; inspect callback context before adding I2C/SCMI transactions.

## 9. Failure-first engineering scenarios

- **No passive/active trip:** governor setup must remain valid; optional trip pointers must be checked before deriving descriptors or traversing instance lists.
- **Thermal update storm:** event-driven sensors can enqueue work faster than the policy/actuator can respond. Bound/coalesce updates only when intermediate events are not semantically required; count dropped/coalesced events.
- **Thermal throttling but audio still XRUNs:** investigate DMA starvation, NoC/ICC bandwidth, firmware arbitration, clock-domain coupling and scheduler latency; do not assume CPU frequency is the only bottleneck.
- **Actuator delayed or stuck:** compare requested state, provider readback and physical measurement. Add timeout/degraded-state reporting; never claim cooling succeeded solely because a request returned.
- **Suspend/resume:** sensor subscriptions, polling and cooling state may need restoration. Verify stale sample rejection and safe initial policy before normal workloads resume.

## 10. Observability and validation strategy

Inspect available tracepoints/events in the target configuration rather than assuming every trace event exists. Correlate:
- sensor acquisition timestamp and Linux receive timestamp;
- zone temperature and trip transitions;
- governor target and thermal-instance bounds;
- cooling-device requested/current state;
- CPUFreq/devfreq transitions and firmware limits;
- clock/regulator/interconnect state where observable;
- DMA completion latency, audio period deadlines and XRUNs.

Suggested experiments:
1. Sweep a synthetic sensor through a trip with noise around the threshold; verify hysteresis prevents chatter.
2. Exercise empty/no-passive-trip configurations and malformed trip tables.
3. Inject cooling-provider errors and delayed completion; verify policy state does not masquerade as physical success.
4. Race zone unregister, sensor callbacks and cooling-device unregister under KASAN/KCSAN/lockdep.
5. Stress event rates and quantify queue depth, coalescing, worst-case response latency and power.
6. Use KUnit for pure mapping/limit/state logic; kselftest for sysfs/userspace integration; hardware-in-loop for calibrated temperature and actual actuator response.

## 11. Runnable lab A — userspace hysteresis model

This is a policy model, not a model of the kernel thermal core. It demonstrates separate trip and clear thresholds.

```bash
cat > thermal_hysteresis.c <<'EOF'
#include <stdio.h>
#include <stdbool.h>

int main(void)
{
    const int trip_mc = 80000, clear_mc = 75000;
    const int samples[] = {74000, 79000, 80500, 79500, 77000, 74500};
    bool cooling = false;

    for (unsigned int i = 0; i < sizeof(samples)/sizeof(samples[0]); i++) {
        if (!cooling && samples[i] >= trip_mc)
            cooling = true;
        else if (cooling && samples[i] <= clear_mc)
            cooling = false;
        printf("%d mC -> %s
", samples[i],
               cooling ? "MITIGATE" : "NORMAL");
    }
}
EOF
cc -Wall -Wextra -O2 thermal_hysteresis.c -o thermal_hysteresis
./thermal_hysteresis
```

Expected output:

```text
74000 mC -> NORMAL
79000 mC -> NORMAL
80500 mC -> MITIGATE
79500 mC -> MITIGATE
77000 mC -> MITIGATE
74500 mC -> NORMAL
```

## 12. Runnable lab B — inspect a real kernel

```bash
git clone https://github.com/torvalds/linux.git
cd linux
git checkout v7.4-rc6

grep -R "thermal_zone_device_update" -n drivers/thermal include/linux
grep -R "set_cur_state" -n drivers/thermal
grep -R "trip_max" -n drivers/thermal/gov_power_allocator.c
git log --oneline -- drivers/thermal/gov_step_wise.c | head -20
git blame drivers/thermal/gov_power_allocator.c
```

Expected: source locations and history entries, not a predetermined line number. The exact output depends on the checked-out tree and git metadata.

## 13. Exercises

- **Beginner:** Explain the difference between a trip threshold and hysteresis; run Lab A and change thresholds.
- **Intermediate:** Trace a CPUFreq cooling state into a policy frequency cap. Document shared-policy and CPU-hotplug assumptions.
- **Advanced:** Add tests for empty trips, cooling-device bounds and provider error propagation to a local test model.
- **Staff design:** A SoC shares thermal budget across CPU, DSP, GPU and NoC. Compare independent caps, weighted power allocation and firmware-owned arbitration. Quantify latency, fairness, power, complexity and observability; design failure fallback and audio-deadline validation.

## 14. References

- [Thermal driver API docs, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api/thermal)
- [Thermal core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thermal)
- [Thermal API header, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/thermal.h)
- [Step-wise governor, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/gov_step_wise.c)
- [Power allocator governor, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/gov_power_allocator.c)
- [CPUFreq cooling, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thermal/cpufreq_cooling.c)
- [Thermal DT bindings, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/thermal)

**Evidence labels:** “Source behavior” means code observed in the pinned tree; “documented rationale” means maintainer documentation/commit explanation; “engineering interpretation” is analysis; “proposal” is a suggested experiment, not upstream behavior.
