# Lesson 121 — SCMI Sensor Protocol: Telemetry, Timestamping and Event-Driven Monitoring

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux `v7.4-rc6` (all kernel source links below are release-pinned)  
**Prerequisites:** Lessons 107, 118, 119 and 120  
**Status:** Teaching material and labs authored; execution and target-hardware validation are explicitly outstanding.

## 1. Learning objectives

By the end, you should be able to:

1. Explain SCMI Sensor protocol discovery, sensor descriptors, units, ranges and attributes.
2. Distinguish a synchronous reading, asynchronous/buffered reading and sensor notification.
3. Interpret timestamp fields without silently mixing firmware and Linux clock domains.
4. Trace the Linux SCMI sensor implementation and its consumer-facing operations.
5. Design bounded telemetry ingestion and safe callback/workqueue lifetimes.
6. Integrate telemetry with thermal policy without confusing a sample with a trip event.
7. Compare SCMI sensors with Linux IIO and direct device drivers.
8. Validate stale data, event loss, reset, suspend, overload and malformed firmware responses.

## 2. Why this matters: motivation and history

SCMI separates platform management policy and hardware control from operating systems. A management processor may own thermal sensors, voltage/current monitors, power counters or device-specific telemetry. Linux consumes standardized descriptions and readings rather than assuming a particular PMIC register map.

The engineering motivation is not simply to read a temperature. It is to make a policy decision using a value whose **identity, units, freshness, timestamp domain, error state and ownership** are understood. A stale but numerically plausible temperature can be more dangerous than an explicit read error.

**Documented fact:** SCMI defines a Sensor protocol with discovery, descriptions, readings and optional notification/buffered capabilities. Exact support depends on protocol version, attributes and firmware implementation.

**Observed-source task:** inspect the v7.4-rc6 implementation and public protocol operations linked below. Do not infer that every firmware implements every optional feature.

**Engineering interpretation:** telemetry should be treated as evidence with provenance and age, not as an unqualified scalar.

## 3. Architecture and data flow

```text
PMIC / thermal diode / DSP monitor / power monitor
                 |
          management firmware
       sensor discovery + sampling
          /                 \
 synchronous read       event / buffered data
          \                 /
           SCMI transport + protocol core
          shared memory / mailbox / IRQ
                     |
            Linux SCMI sensor protocol
                     |
          SCMI sensor client / thermal
                     |
     policy: cooling, devfreq, CPUFreq, DSP
                     |
       clock / regulator / ICC / workload
```

The sensor path is a control-plane telemetry path. It is not the audio PCM or DMA data path. An SCMI temperature notification does not stop a DMA engine, and a sensor reading does not prove that a regulator rail has settled.

### Sensor identity and descriptor

A sensor identifier is protocol-scoped. A descriptor may expose a name, unit/scale information, supported reading modes, update interval, range and attributes. Treat all firmware-provided lengths and identifiers as untrusted input until validated by the protocol implementation.

Never hard-code a sensor ID based only on one board's firmware. Discover it and validate the descriptor. Keep sensor identity separate from Linux thermal-zone numbering and IIO channel numbering.

### Readings and timestamps

A reading may contain a value and, where supported, a timestamp. A timestamp can originate in a firmware-defined clock domain. It must not automatically be compared to `ktime_get_ns()` or a trace clock.

Record at least:
- sensor ID and descriptor/version;
- value and protocol-defined scale/unit;
- firmware timestamp, if present;
- Linux receive timestamp;
- read/notification source;
- validity/error status;
- age at policy consumption.

If the firmware timestamp clock is not synchronized to Linux, use it for ordering/intervals only where its contract allows. Use Linux receive time to measure transport and scheduling delay, not to pretend it is the sample acquisition time.

## 4. API and call-path walkthrough

Use the pinned tree rather than relying on a current unpinned code browser:

- [SCMI sensor protocol implementation — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [Public SCMI protocol API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/scmi_protocol.h)
- [SCMI core — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/driver.c)
- [Thermal framework — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thermal)
- [SCMI documentation](https://docs.kernel.org/firmware-guide/arm/SCMI.html)
- [Arm SCMI specifications](https://developer.arm.com/Architectures/System%20Control%20and%20Management%20Interface)

Walk the actual symbols in the checked-out tree; names and optional operations must be confirmed against that release:

1. SCMI core discovers protocol availability and creates protocol handles.
2. Sensor protocol initialization queries sensor count/attributes and obtains descriptors.
3. A client obtains the sensor protocol operations from its SCMI handle.
4. A synchronous read allocates a transfer, sends the sensor-reading command, validates the response and returns a decoded value/status.
5. Notification support, if advertised and implemented, registers a client callback and enables the relevant remote event.
6. Transport receive validates and dispatches the event; client callback code must obey its documented execution context.
7. Any expensive policy work should be deferred only with explicit bounded queueing, coalescing and teardown synchronization.

Do not assume every callback runs in process context. Read the implementation and transport path before sleeping or taking mutexes.

## 5. Sampling strategies: compare designs

| Design | Advantages | Costs and risks |
|---|---|---|
| Periodic synchronous reads | Simple state model; explicit sampling cadence | Transport traffic, wakeups, read latency; polling may miss short excursions |
| Firmware notifications | Low idle overhead; prompt event-driven response | Event delivery/order/loss contract; callback lifetime and storm handling |
| Buffered/asynchronous sampling | Can preserve a sample sequence and reduce per-sample command overhead | Buffer sizing, overflow, timestamp interpretation and consumer backpressure |
| Hybrid notification + reconciliation | Fast trigger plus authoritative current-state query | More state and transport complexity; query itself may be delayed |

There is no universally best design. Choose based on sensor update rate, firmware guarantees, policy response deadline, transport cost, power and observability.

An apparently simpler design—poll every sensor at a high rate—can increase mailbox contention and wakeups while still missing a short transient between polls. Conversely, notifications alone are insufficient if the protocol does not guarantee replay or lossless delivery.

## 6. Thermal and SoC integration

Example: a DSP, codec and PCIe endpoint share a thermal zone and fabric. Firmware reports a rising temperature. Linux thermal policy may lower a cooling device's allowed state, which can constrain CPUFreq/devfreq or a DSP performance request. Interconnect votes and regulator/clock state are separate mechanisms.

Correct reasoning sequence:

1. Validate sensor identity, value, scale, validity and freshness.
2. Apply thermal-zone policy and hysteresis; do not invent thresholds in the driver.
3. Propagate constraints through the relevant cooling-device or performance framework.
4. Observe requested versus effective performance state.
5. Independently verify clock, voltage, ICC and workload effects.
6. Check audio deadline/XRUN behavior and DMA correctness separately.

**Failure-first question:** if the temperature drops after throttling, should performance immediately return to maximum? Usually policy hysteresis, rate limits and workload state matter; a single sample should not cause oscillation.

## 7. Concurrency, lifetime and error handling

At least five non-obvious hazards deserve explicit design review:

1. **Notification/remove race:** a callback may already be running while the client unregisters. Disable future delivery, synchronize in-flight callbacks and drain queued work before freeing client state.
2. **Stale sample after firmware restart:** queued pre-reset samples may arrive after rediscovery. Maintain a local firmware/session generation for queued work; do not pretend this changes the SCMI wire protocol.
3. **Timestamp-domain confusion:** firmware timestamp wrap, reset or clock discontinuity can make a newer sample appear older. Define per-session handling and never compare unrelated clocks blindly.
4. **Backpressure and memory exhaustion:** an unbounded work item per sample can turn an event storm into memory pressure and delayed thermal action. Use bounded queues, coalescing only when semantics permit, and explicit overflow counters.
5. **Suspend/runtime-PM interaction:** telemetry may stop while the device is suspended or the transport is unavailable. Define whether policy uses cached data, a wake-capable event, or an invalid/stale state. Never silently treat old data as fresh.
6. **Malformed firmware payload:** validate sensor IDs, lengths, scale and status before indexing arrays or doing arithmetic. Check multiplication/addition overflow and sentinel values.
7. **Read timeout:** a timeout means Linux did not obtain a response within its deadline; it does not prove firmware stopped sampling or executing the command.

Error policy should distinguish unsupported operation, invalid sensor, transient transport failure, stale/invalid reading and permanent protocol failure. Do not convert every error into zero degrees or reuse an old sample without an explicit maximum-age policy.

## 8. Runnable lab A — telemetry freshness and hysteresis model

This standalone C11 model demonstrates freshness rejection and two-threshold hysteresis. It does not emulate SCMI wire encoding or Linux thermal internals.

```c
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct sample {
    int milli_c;
    uint64_t received_ms;
    bool valid;
};

static bool fresh(const struct sample *s, uint64_t now_ms,
                  uint64_t max_age_ms)
{
    return s->valid && now_ms >= s->received_ms &&
           now_ms - s->received_ms <= max_age_ms;
}

int main(void)
{
    const int trip_high = 85000;
    const int trip_low = 78000;
    struct sample s = { .milli_c = 86000,
                        .received_ms = 1000, .valid = true };
    bool throttled = false;

    assert(fresh(&s, 1200, 500));
    if (!throttled && s.milli_c >= trip_high)
        throttled = true;
    assert(throttled);

    s.milli_c = 80000;
    if (throttled && s.milli_c <= trip_low)
        throttled = false;
    assert(throttled); /* hysteresis prevents immediate release */

    s.milli_c = 77000;
    if (throttled && s.milli_c <= trip_low)
        throttled = false;
    assert(!throttled);

    assert(!fresh(&s, 2000, 500));
    puts("PASS: freshness and hysteresis invariants");
    return 0;
}
```

Build and run:

```sh
cc -std=c11 -Wall -Wextra -Werror -O2 sensor_policy_model.c -o sensor_policy_model
./sensor_policy_model
```

Expected output (not executed in this publication):

```text
PASS: freshness and hysteresis invariants
```

The model proves only its local assertions. Real thermal policy, units, hysteresis and sensor freshness rules must come from the actual platform and framework configuration.

## 9. Runnable lab B — inspect the pinned upstream implementation

```sh
git clone https://github.com/torvalds/linux.git
cd linux
git checkout v7.4-rc6

git grep -n -i "sensor" drivers/firmware/arm_scmi
git grep -n "SCMI_PROTOCOL_SENSOR" include/linux
git grep -n -i "sensor.*notify\|notify.*sensor" drivers/firmware/arm_scmi
git grep -n -i "scmi.*sensor" drivers/thermal
```

Then inspect the sensor implementation and public protocol header. Confirm the actual command IDs, structure fields, supported asynchronous paths and callback context in this tag. Do not copy symbol names from a different kernel version.

Expected result: source locations for sensor protocol initialization, descriptor parsing, reading operations and any notification/buffer support present in this release. This is a source-navigation exercise, not a claim that a sensor or firmware is available on the host.

## 10. Debugging scenarios

- **Temperature appears frozen:** compare firmware sample timestamp, Linux receive time, notification count, sensor update interval and transport errors. Determine whether the sensor itself stopped, firmware cached a value or Linux stopped receiving events.
- **Thermal throttling oscillates:** inspect noisy samples, hysteresis, trip policy, workqueue delay, firmware limit notifications and performance-state readback. Correlate with clock/ICC and audio XRUN traces.
- **Only fails after suspend:** check sensor re-discovery, notification re-enable, transport availability, stale cached samples and callback/work drain.
- **Occasional absurd values:** validate scale/sign conversion, sentinel/error values, descriptor range, integer overflow, payload length and timestamp/session reset.
- **Event storm stalls policy:** count received/coalesced/dropped events, queue depth and callback duration. Bound work and preserve safety-relevant transitions according to the protocol contract.

## 11. Observability and validation matrix

| Test | What it can establish |
|---|---|
| KUnit | Descriptor parsing, scale conversion, freshness, timestamp wrap/session policy, error mapping and hysteresis |
| KCSAN / lockdep | Data races and lock-order defects in callback, policy and teardown paths |
| KASAN | Use-after-free/overflow in notification and queued-work lifetime |
| Fault injection | Read timeout, malformed response, unsupported sensor, event storm and partial subscription failure |
| Tracepoints | Receive-to-policy latency, event rate, queue depth, sample age and throttling response |
| Suspend/restart stress | Re-discovery, subscription restoration, stale event rejection and cleanup |
| Hardware-in-loop | Actual sensor accuracy/latency, firmware timestamp semantics, physical thermal response and audio deadlines |

Suggested trace record: sensor ID, value/unit, firmware timestamp, Linux receive timestamp, session generation, validity, queue/coalesce count and policy decision. Avoid logging raw untrusted payloads before validation.

A trace of a firmware report does not prove sensor calibration. A Linux policy decision does not prove a physical temperature change. A frequency request does not prove a physical clock transition.

## 12. Exercises

### Beginner
1. Explain the difference between a sensor descriptor, a reading and a notification.
2. Why can a valid numeric value still be stale?
3. Explain why firmware and Linux timestamps cannot be compared without a clock-domain contract.

### Intermediate
1. Extend Lab A to reject samples from an earlier firmware generation.
2. Add min/max range validation and explicit invalid-sample handling.
3. Draw synchronous-read and notification call paths from the pinned source.
4. Design a bounded event queue with a documented overflow policy.

### Advanced / Staff
1. A thermal event arrives while a DSP performance request is outstanding. Design reconciliation so stale completion cannot clear a newer thermal constraint.
2. Prove that remove cannot free sensor state while callback or queued work still references it.
3. Choose polling, notifications or buffered sampling for a battery-powered audio SoC; quantify expected wakeups, latency and queue memory.
4. Define behavior when firmware restarts and timestamps reset while old samples remain queued.
5. Build a validation plan separating sensor accuracy, transport latency, policy response, clock/rail behavior and PCM deadline correctness.

## 13. Interview cross-link

Questions 1327–1336 are added to the master interview bank: four fundamentals, three source/API implementation questions, two debugging scenarios and one design trade-off, each with an answer checkpoint. See [INTERVIEW-QUESTION-BANK.md](../../INTERVIEW-QUESTION-BANK.md).

## 14. Completion and evidence boundary

Lesson content, source navigation and validation plans are authored. The C model and source commands have **not** been executed here. No kernel build, KUnit, KCSAN, KASAN, firmware sensor test, thermal experiment, trace capture, audio test or physical sensor calibration is claimed. Firmware-specific sensor IDs, units, timestamp domain, notification guarantees and sampling behavior must be verified against the actual SCMI specification version and platform firmware contract.
