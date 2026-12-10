# Lesson 118 — SCMI Performance Protocol Internals: OPP Mapping, Fast Channels, DVFS and Firmware Arbitration

**Level:** Advanced / Senior / Staff  
**Date:** 2026-12-10  
**Source baseline:** Linux v7.4-rc6; links are pinned to this tag.  
**Prerequisites:** Lessons 18, 67, 105–108 and 114–117. Lesson 107 already introduces remoteproc/RPMsg/mailbox/SCMI responsibilities. This lesson goes deeper into the SCMI Performance protocol, Linux protocol operations, CPUFreq/OPP translation, fast channels and asynchronous state observation.

## Learning objectives

1. Separate a performance domain, performance level, frequency and Linux OPP.
2. Trace protocol discovery and the SCMI performance operation table into CPUFreq.
3. Explain level set/get, limit set/get, transfer completion and asynchronous state changes.
4. Explain firmware-advertised levels, level-indexing mode and OPP mapping.
5. Distinguish ordinary message transfers, polling completion and fast channels.
6. Reason about shared performance domains, CPU policy masks, QoS limits and firmware notifications.
7. Design timeout, retry, reset-epoch and observability strategies without assuming undocumented firmware behavior.
8. Validate DVFS against audio/DSP deadlines, interconnect demand, thermal limits and measured hardware state.

## 1. Why this layer exists

A Linux driver does not necessarily own the PLL, voltage regulator, clock mux or power controller that determines a device's operating point. On many SoCs, a management processor or secure firmware owns those controls. Linux requests a performance state through a standard protocol; firmware arbitrates among agents, safety constraints, thermal policy and platform-specific dependencies.

SCMI separates the requesting agent from the resource manager. The Performance protocol describes performance domains and their available levels, permits level/limit requests, and can expose notifications and fast-channel access. It does not promise that every request is applied immediately, nor does it turn a firmware performance level into a universal frequency unit.

**Documented contract:** SCMI protocol messages carry little-endian fields and protocol-defined domain/level identifiers. The platform firmware implements the management authority and may advertise optional capabilities.

**Source-observed behavior:** Linux v7.4-rc6 drivers/firmware/arm_scmi/perf.c discovers domains and levels, builds internal OPP records, maps public operations through scmi_perf_proto_ops, and uses message transfers or advertised fast-channel addresses where supported.

**Engineering interpretation:** treat a firmware request as a distributed control-plane transaction. A successful transport exchange proves the protocol operation completed according to its response; it does not independently prove the physical rail, clock or workload deadline.

## 2. Architecture and ownership

~~~text
CPUFreq / OPP / thermal / device driver
             |
       scmi-cpufreq or consumer
             |
      scmi_perf_proto_ops
             |
       SCMI protocol core
       transfer IDs / sequence /
       timeout / response routing
             |
    mailbox or shared-memory transport
             |
  SCP / management firmware / secure world
             |
  PLL + voltage + clock + power + interconnect policy
             |
         hardware domains
~~~

| Object | Primary owner | Important boundary |
|---|---|---|
| Linux OPP table / CPUFreq policy | Linux framework and driver | Candidate frequencies and policy limits |
| SCMI performance domain | Platform firmware description | Domain identifier and capabilities |
| Performance level | SCMI protocol/firmware | Opaque protocol value unless mapped |
| Transport channel | SCMI transport driver | Sequence, payload, completion and timeout |
| Physical PLL/rail | Platform management authority | Actual programming and safety arbitration |
| Audio/DSP deadline | Client workload and subsystem | Must be measured independently |

A performance domain can cover more than one CPU or device. Never assume a CPU's domain is private to that CPU. CPUFreq policy sharing must match firmware's shared-domain topology.

## 3. Pinned source archaeology

- [SCMI Performance protocol implementation — perf.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/perf.c)
- [SCMI protocol operation interfaces — scmi_protocol.h, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/scmi_protocol.h)
- [SCMI CPUFreq consumer — scmi-cpufreq.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/cpufreq/scmi-cpufreq.c)
- [SCMI transport/core — driver.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/driver.c)
- [SCMI shared-memory transport — shmem.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/shmem.c)
- [SCMI trace events — include/trace/events/scmi.h, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/trace/events/scmi.h)
- [SCMI documentation — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/firmware-guide/arm)

The Performance implementation defines command IDs for domain attributes, level description, limits, level set/get, notifications and fast-channel description. Protocol version and advertised domain flags matter: a client must not assume set_perf, limits, notifications or fast channels exist merely because the protocol is present.

### Public operation table

The pinned struct scmi_perf_proto_ops includes:

- num_domains_get() and info_get() — discover domains and capabilities.
- limits_set() / limits_get() — request or read domain performance bounds.
- level_set() / level_get() — operate on protocol performance levels.
- freq_set() / freq_get() — map device frequency requests through the OPP relationship.
- device_opps_add() — add firmware-described OPPs for a Linux device.
- transition_latency_get() and rate_limit_get() — expose timing constraints.
- fast_switch_possible() and fast_switch_rate_limit() — describe fast-path availability and minimum request interval.
- est_power_get() and power_scale_get() — provide energy-model information where supported.

These methods are not interchangeable. level_set() speaks the protocol's performance-level domain; freq_set() translates a frequency request through the device/domain OPP mapping. A driver should normally consume the appropriate framework-facing API rather than inventing raw SCMI messages.

## 4. Domain discovery and OPP translation

During protocol initialization, Linux obtains the number of performance domains and queries each domain's attributes and supported levels. The implementation stores internal records containing performance value, power estimate, transition latency, indicative frequency and level index. It uses indexed/hash mappings to translate between protocol values and Linux OPP entries.

The important distinction is:

- **Performance value:** protocol-defined level. It can be opaque and need not equal MHz.
- **Level index:** position/identifier used in an indexing mode.
- **Indicative frequency:** a platform-provided frequency association, when present.
- **Linux OPP frequency:** frequency used by CPUFreq/OPP consumers after unit conversion and mapping.

Do not cast a firmware level directly to Hz. In indexed-level mode, translate through the discovered OPP mapping; invalid or missing mappings are errors, not permission to guess.

The CPUFreq driver uses device_opps_add() to populate device OPP information and determines which CPUs share a firmware performance domain. Its policy mask and OPP sharing information must agree with platform topology. A mismatch can create duplicate control policies for one physical domain or incorrectly serialize independent domains.

### Frequency units

The CPUFreq table uses kHz in its policy interface. SCMI Performance frequency helpers use Hz in the pinned implementation. The consumer converts at the boundary. Check multiplication/division for overflow and rounding; do not silently truncate an unsupported rate into a different OPP.

## 5. Request path: ordinary message transfer

Conceptual freq_set() path:

1. CPUFreq selects a target table index.
2. scmi_cpufreq_set_target() reads the selected frequency and converts kHz to Hz.
3. The SCMI performance operation maps the frequency to a domain performance level.
4. The protocol implementation validates domain capabilities and obtains a transfer object.
5. The request payload is encoded little-endian with the domain and requested level.
6. SCMI core/transport sends the request, tracks sequence/transfer identity and waits or polls according to the selected mode.
7. Firmware responds; transport routes the response to the matching transfer.
8. Linux returns the protocol/transport result. Actual operating point may be observed separately through freq_get() or a notification.

**Important source comment:** the pinned CPUFreq target_index path explicitly notes that freq_set is not necessarily synchronous: the actual OPP change can happen asynchronously and may be notified if events are subscribed. Do not tell userspace that a request-return timestamp is the physical transition timestamp.

poll=true is not a magic instant guarantee. It selects a polling completion behavior where supported; it does not remove firmware execution time, arbitration or hardware settling.

## 6. Fast channels: lower overhead, stricter contract

The Performance protocol can describe fast-channel shared-memory addresses for operations such as level get/set and limits get/set. In the pinned perf.c, the implementation uses I/O accessors for mapped fast-channel locations and emits scmi_fc_call trace events. A set operation may also require a doorbell/notification mechanism supplied by the transport/platform.

| Ordinary SCMI message | Fast channel |
|---|---|
| Structured transfer and response path | Direct shared-memory register-like access |
| Transfer ID/sequence and response routing | Often write plus optional doorbell; completion semantics differ |
| More transport overhead/latency | Lower overhead when advertised and correctly implemented |
| Easier request/response correlation | Must honor advertised rate limit and platform ordering |
| Suitable for slower control operations | Useful for high-frequency DVFS when supported |

A fast channel is not a license to write arbitrary shared memory. Address, width, alignment, access method, doorbell, allowed rate and lifetime come from the protocol/transport contract. Use the framework implementation; do not map undocumented addresses from a firmware log.

## 7. Limits, notifications and multi-agent arbitration

Linux thermal or QoS policy may constrain a domain while another firmware agent also applies limits. limits_set() requests bounds; it does not mean Linux has exclusive control. limits_get() and notification support help distinguish requested policy from effective constraints.

The CPUFreq SCMI driver registers a limit-notification path and uses frequency QoS to reflect firmware-originated constraints into Linux policy. A firmware limit change can constrain future CPUFreq choices even when no Linux thermal governor initiated it.

For a DSP, a firmware agent can cap the DSP domain because of thermal, power or system policy. The audio driver must detect the cap and measure whether remaining compute budget still meets PCM period deadlines.

## 8. Failure-first engineering scenarios

1. **Request accepted, level changes later:** freq_set returns success, but freq_get still reports the old level briefly. This can be valid asynchronous behavior. Correlate request, response, notification and readback timestamps.
2. **Shared domain described incorrectly:** two CPUs share one firmware performance domain but Linux constructs separate policies. Verify domain IDs, policy masks and OPP sharing. Avoid duplicate independent control of one shared resource.
3. **Fast-channel rate limit violated:** a governor emits requests faster than the firmware-advertised interval. Read fast_switch_rate_limit() and test sustained patterns; lower software call latency does not imply higher physical transition throughput.
4. **Firmware reset during an in-flight transfer:** a late response or stale notification must not complete a newly allocated transaction with a reused sequence. Inspect transfer lifecycle, transport teardown and channel reinitialization.
5. **Audio deadline misses despite a successful DVFS request:** firmware may cap the DSP domain, or the transition may complete after the next PCM period begins. Measure transition latency and workload execution time.
6. **Thermal cap races stream startup:** a stream requests high performance while a firmware limit notification arrives. Define which state is authoritative, update policy without lock inversion, and keep the audio path safe at the lower supported level.
7. **Fast-channel mapping removed while callbacks remain:** stop new users and drain protocol/transport callbacks before unmapping shared memory.

## 9. Error handling, concurrency and lifetime

- Propagate -EOPNOTSUPP for an unadvertised operation; do not silently fall back to a guessed command.
- Treat unknown domain IDs and missing OPP mappings as errors.
- Bound waits and distinguish transport timeout, protocol error and a valid but delayed state change.
- Do not hold a spinlock across SCMI operations that can sleep or wait for transport completion.
- Serialize client policy state independently of transport serialization; one transport lock does not make an entire DVFS policy transaction atomic.
- Avoid retry storms. A timeout retry can race with the original operation still being processed by firmware. Retry only according to documented idempotency and transport semantics.
- During remove, unregister CPUFreq/OPP consumers and notifications before releasing protocol handles or transport resources.
- For firmware restart, stop new requests, mark the domain unavailable, drain outstanding transfers, re-discover capabilities/levels, rebuild mappings if they can change, then reopen the client path.
- Never free shared memory or unmap fast-channel registers while firmware or an outstanding transport callback can still access them.

## 10. SoC integration: audio DSP, interconnect and thermal

1. PCM client computes a workload requirement from channel count, sample format, rate, algorithm topology and measured execution time.
2. Driver requests a supported performance level through the appropriate framework.
3. Interconnect bandwidth is requested separately; compute frequency does not guarantee memory bandwidth.
4. Firmware/thermal limits can cap either resource.
5. DMA buffers and descriptor ownership remain governed by the DMA API; changing DSP OPP does not transfer DMA ownership.
6. Performance notification/readback updates observability and policy state.
7. On stream stop, release performance and bandwidth votes only after DSP processing and DMA are quiescent.
8. On firmware crash, invalidate the old service epoch and do not reuse stale completions.

Compare policies:

- **Fixed high performance while streaming:** simple and predictable but wastes power and can worsen thermal headroom for other blocks.
- **Measured workload + margin + bounded OPP changes:** better energy efficiency but requires execution-time telemetry, transition-latency knowledge and robust fallback when firmware limits change.
- **Firmware-autonomous DVFS:** can coordinate hidden shared resources but may make Linux deadline reasoning harder. Choose based on documented firmware guarantees and measured end-to-end behavior.

## 11. Lab A — deterministic OPP/domain policy model

Save as scmi_opp_model.py:

~~~python
#!/usr/bin/env python3
# Educational model only; not a wire-compatible SCMI implementation.
OPPS = [
    {"level": 100, "hz": 400_000_000, "power_mw": 120},
    {"level": 200, "hz": 800_000_000, "power_mw": 260},
    {"level": 300, "hz": 1_200_000_000, "power_mw": 510},
]
def choose_level(request_hz, min_hz, max_hz):
    legal = [o for o in OPPS if min_hz <= o["hz"] <= max_hz]
    if not legal:
        raise ValueError("no OPP inside effective limits")
    return min(legal, key=lambda o: abs(o["hz"] - request_hz))
for req in (500_000_000, 900_000_000, 1_300_000_000):
    print(req, choose_level(req, 400_000_000, 1_000_000_000))
~~~

Run: python3 scmi_opp_model.py

Expected model output (illustrative, not executed):

~~~text
500000000 {'level': 100, 'hz': 400000000, 'power_mw': 120}
900000000 {'level': 200, 'hz': 800000000, 'power_mw': 260}
1300000000 {'level': 200, 'hz': 800000000, 'power_mw': 260}
~~~

The model demonstrates that effective limits can exclude a nominally closer high OPP. It intentionally does not model firmware arbitration, asynchronous completion, transport retries or physical clock measurement.

## 12. Lab B — inspect real source and trace a request

~~~bash
git checkout v7.4-rc6
git grep -n "struct scmi_perf_proto_ops" include/linux/scmi_protocol.h
git grep -n "scmi_perf_level_set\\|scmi_perf_domain_init_fc" drivers/firmware/arm_scmi/perf.c
git grep -n "scmi_cpufreq_set_target\\|scmi_cpufreq_fast_switch" drivers/cpufreq/scmi-cpufreq.c
git grep -n "scmi_xfer_begin\\|scmi_xfer_response_wait" include/trace/events/scmi.h
~~~

On a disposable SCMI-enabled test system, inspect available events:

~~~bash
grep -E '^scmi:' /sys/kernel/tracing/available_events
~~~

If present and permitted, enable SCMI transfer/fast-channel events, run a bounded CPUFreq workload, and correlate request IDs, protocol IDs, message IDs, sequence numbers, poll mode and in-flight count. Not every event is enabled in every build.

## 13. Debugging exercise

**Symptom:** a DSP audio stream starts cleanly, then XRUNs after thermal throttling begins, although the SCMI freq_set call returned zero.

Hypotheses and proof plan:

1. Request accepted but transition asynchronous: compare request/response, level notification and freq_get timestamps.
2. Firmware limit changed: inspect limits notifications and frequency-QoS/platform telemetry.
3. Wrong shared-domain topology: compare firmware domain IDs with Linux policy masks.
4. Compute improved but memory starved: correlate interconnect votes, NoC counters and DMA latency.
5. Transition latency exceeds audio margin: measure per-period DSP execution time and actual OPP transition delay.
6. Firmware transport is timing out/restarting: correlate SCMI transfer IDs with mailbox/transport error and reset logs.

A successful freq_set return is evidence about the request operation, not proof of audio deadline compliance. A root cause requires synchronized measurements.

## 14. Validation strategy

- **KUnit:** test OPP/level translation, invalid domain/level handling, min/max limit intersection, unit conversion overflow and state-machine behavior.
- **kselftest/integration:** exercise CPUFreq policy changes and notifications on a disposable SCMI platform; record firmware version and domain topology.
- **Fault injection:** transport timeout, malformed/unsupported response, missing OPP, firmware reset while transfer pending, and notification during policy teardown.
- **Tracing:** SCMI transfer begin/response wait, fast-channel calls, CPUFreq transitions, thermal events, scheduler latency, audio period callbacks and DMA completion.
- **Stress:** concurrent policy requests from CPUs sharing a domain, repeated thermal limit changes, suspend/resume and firmware restart.
- **Hardware:** measure actual clock/rail state with platform-supported counters or instruments; compare against firmware telemetry and PCM deadline outcomes.

No test is claimed as run by this authoring step.

## 15. Exercises

- **Beginner:** Explain why a performance level is not necessarily a frequency. Identify units at the CPUFreq/SCMI boundary.
- **Intermediate:** Extend Lab A with a firmware min/max notification and shared-domain CPU mask. Reject requests when no OPP remains legal.
- **Advanced:** Design a transport-reset state machine that drains outstanding transfers, invalidates stale notifications, rediscovers OPPs and restores DSP policy without freeing memory still reachable by firmware.
- **Staff:** Propose a deadline-aware DSP policy using measured execution-time distributions, transition latency, thermal limits and interconnect bandwidth. Define experiments that could falsify the policy.

## 16. Knowledge check

1. Why can a successful freq_set return precede the physical frequency change?
2. What is the difference between a performance value, level index and indicative frequency?
3. Why must CPUFreq policy masks match SCMI performance-domain sharing?
4. What does a fast-channel rate limit protect?
5. Why is a fast channel not equivalent to an unrestricted MMIO register?
6. How should a client distinguish an unsupported operation from a transport timeout?
7. Why can a DVFS transition fail to prevent an audio XRUN?
8. What must be drained before a firmware transport is reset or removed?

## References

- [SCMI protocol documentation, Linux v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/firmware-guide/arm)
- [Performance protocol implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/perf.c)
- [SCMI protocol operations](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/scmi_protocol.h)
- [SCMI CPUFreq driver](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/cpufreq/scmi-cpufreq.c)
- [SCMI transport core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/driver.c)
- [SCMI shared-memory transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/shmem.c)
- [SCMI trace events](https://github.com/torvalds/linux/blob/v7.4-rc6/include/trace/events/scmi.h)
- [Kernel OPP framework documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/opp.rst)

**Source archaeology limitation:** exact source behavior above was inspected in pinned GitHub files. Full historical rationale for each implementation choice, local git blame, complete subsystem pull-request review and all relevant lore threads were not completed. Do not infer proprietary firmware arbitration behavior.
