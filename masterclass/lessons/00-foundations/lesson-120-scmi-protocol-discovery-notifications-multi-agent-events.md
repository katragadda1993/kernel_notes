# Lesson 120 — SCMI Protocol Discovery, Notifications and Multi-Agent Event Semantics

**Level:** Advanced → Senior → Staff  
**Source baseline:** Linux v7.4-rc6 (tag-pinned links below)  
**Date:** 2026-12-10  
**Prerequisites:** Lessons 107 (firmware/SCMI overview), 118 (Performance protocol), 119 (transport transactions)

## 1. Learning objectives

By the end, you should be able to:

1. Explain SCMI base-protocol discovery, protocol version negotiation, attributes and implementation-defined optional commands.
2. Distinguish a protocol being present from a command being supported and from an operation being usable by a particular agent.
3. Trace protocol registration, handle acquisition, notification subscription, event delivery and teardown.
4. Design event consumers that tolerate delayed, duplicate, reordered, coalesced or unavailable notifications without corrupting authoritative state.
5. Reason about multi-agent ownership: Linux is one SCMI agent, not necessarily the only agent controlling a shared resource.
6. Build a KUnit/fault-injection plan for discovery failures, notification races, firmware restart and remove.
7. Correlate firmware events with CPUFreq/devfreq, thermal, regulator, clock, DSP and ALSA behavior without confusing control-plane evidence with physical measurements.

## 2. Why discovery and notifications exist

SCMI deliberately separates a common management transport and base protocol from functional protocols such as Performance, Clock, Power Domain, Reset and Sensor. A Linux image can therefore communicate with firmware that implements a subset of protocols and commands. Discovery avoids assuming that every firmware build exposes every optional capability.

Notifications solve a different problem. A request/response exchange tells Linux about the result of a request it initiated. A notification reports a state transition initiated elsewhere: another agent, thermal policy, platform firmware, a hardware fault or an autonomous controller. Polling can miss short-lived transitions or waste power; notifications reduce that cost but introduce asynchronous ordering and lifetime problems.

**Documented contract:** the SCMI specification defines protocol/version/attribute discovery and protocol-specific notification semantics. The exact guarantees are protocol- and version-specific; do not infer ordering, reliability, replay or delivery guarantees from the existence of a generic notification API.

**Engineering interpretation:** treat notifications as invalidation or event hints unless the relevant protocol explicitly defines them as a complete, ordered state record. Re-read authoritative state when the protocol requires it.

## 3. Architecture and data flow

```text
Linux client (CPUFreq / thermal / clock / DSP driver)
       |  protocol-specific handle + ops
       v
SCMI protocol implementation
       |  subscribe / enable / disable / event callback
       v
SCMI core: protocol registry, handle, event routing
       |  event identity, token/channel association
       v
Transport (Lesson 119): mailbox or shared-memory channel
       |  response/event receive
       v
Platform management firmware
       ^                 ^
       |                 |
 Linux agent         Other agent / autonomous policy
```

There are two distinct paths:

- **Discovery path:** client asks SCMI core for a protocol handle; core initializes/looks up the protocol implementation; base protocol queries firmware protocol version and attributes; protocol code derives supported operations.
- **Event path:** protocol client registers for a defined event; protocol/notification core enables the event with firmware as required; transport receives an asynchronous message; SCMI core validates and routes it; callback schedules or performs client work according to the callback-context contract.

Do not assume every notification uses the same wire message shape as an ordinary response. Event source, protocol ID, message ID, token rules and payload layout are defined by the SCMI specification and implementation.

## 4. Source map — exact v7.4-rc6 links

- [SCMI core driver and protocol discovery](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/driver.c)
- [Base protocol implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/base.c)
- [SCMI notification/event implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [Public SCMI protocol API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/scmi_protocol.h)
- [SCMI trace events](https://github.com/torvalds/linux/blob/v7.4-rc6/include/trace/events/scmi.h)
- [SCMI firmware documentation](https://docs.kernel.org/firmware-guide/arm/SCMI.html)
- [Mailbox framework](https://docs.kernel.org/driver-api/mailbox.html)
- [Arm SCMI architecture resources](https://developer.arm.com/Architectures/System%20Control%20and%20Management%20Interface)

The directory link is intentionally used for notification internals because implementation is split across protocol-specific and core files; verify the exact v7.4-rc6 tree rather than relying on a moving master URL.

## 5. Discovery: protocol, version, attributes and commands

The Base protocol provides the management-plane inventory. A robust client distinguishes these levels:

| Layer | Question | Safe conclusion |
|---|---|---|
| Transport | Can this channel exchange messages? | A transport path exists |
| Base protocol | Is the Base protocol available and usable? | Discovery can be attempted |
| Protocol list | Is protocol X reported? | Firmware advertises protocol X |
| Version | Which protocol version is reported? | Version-specific layout/semantics can be selected |
| Attributes | Which domain counts/features are reported? | Only the advertised attributes may be relied on |
| Command support | Is command Y implemented? | That command can be attempted under its contract |
| Operation result | Did this request succeed? | This transaction returned a status |
| Physical observation | Did hardware reach the intended state? | Requires independent readback/measurement evidence |

A common mistake is to infer support from a kernel config option or device-tree compatible string. Those describe Linux-side capability and hardware description, not necessarily the runtime firmware implementation.

### Version negotiation discipline

- Parse the reported version using the SCMI-defined encoding.
- Keep major-version compatibility rules distinct from minor-version feature additions.
- Do not assume an unknown future minor version is identical in every detail; follow the specification's forward-compatibility rules.
- Validate payload length and attributes before reading optional fields.
- Treat reserved bits/fields according to the specification; do not assign private meanings.
- Cache discovery only for the lifetime the core guarantees. Firmware restart or management-processor replacement may invalidate it.

### Optional commands

A protocol can be present while a particular command is unsupported. Use the SCMI-defined command-support discovery/return status. Do not probe destructive commands merely to test capability. Capability checks should be non-destructive and performed before registering dependent consumers where possible.

## 6. Notification lifecycle and API reasoning

The public SCMI protocol API exposes protocol-specific operations and notification registration interfaces. Exact names and callback structures vary by protocol and kernel version; inspect the v7.4-rc6 header and the target protocol implementation before coding.

A typical lifecycle is:

1. Acquire the protocol handle through the SCMI core.
2. Verify protocol version, domain IDs, attributes and event/command support.
3. Register a notifier/callback for the protocol event and relevant source/domain.
4. Enable the event at firmware if the protocol requires explicit subscription.
5. Receive event through core routing.
6. In callback context, copy only the required event data and avoid sleeping unless the API explicitly permits it.
7. Schedule work for slow operations: policy recomputation, OPP update, regulator/clock changes, DSP recovery or user-visible notification.
8. On stop/remove, disable/unregister the event and synchronize all in-flight callbacks/work before freeing client state.

A successful local notifier registration is not necessarily proof that firmware accepted event enablement. Keep registration state and remote enablement state separate, with rollback for partial failure.

### Callback-context rule

Never assume callbacks run in process context. Check the exact notifier implementation and call path. If a callback may run in atomic/IRQ context:

- Do not take a mutex or call sleeping APIs.
- Do not perform SCMI synchronous requests from the callback unless explicitly supported; a nested request can deadlock or exhaust transport resources.
- Copy bounded event data into client-owned storage.
- Queue work to a suitable workqueue.
- Define what happens if work is already pending: coalesce, count, queue separately or reread current state.

## 7. Multi-agent semantics: who owns the truth?

A resource may be visible to multiple agents:

- Linux requests a performance level.
- Thermal firmware caps the maximum.
- A secure-world agent changes a clock or power domain.
- An autonomous controller changes a state after a fault.
- Another OS/processor agent shares the management controller.

A Linux request is therefore a request inside a platform arbitration system, not necessarily an exclusive command.

Maintain a state tuple rather than one Boolean:

[
S = (requested, effective, limits, generation, timestamp, confidence)
]

- **requested:** what this Linux client asked for.
- **effective:** what the protocol can authoritatively report as current.
- **limits:** current minimum/maximum constraints.
- **generation:** local firmware/channel generation used to reject stale local work.
- **timestamp:** when the observation was obtained.
- **confidence:** requested, firmware-reported, hardware-readback or physically measured.

Do not expose a fabricated effective frequency by echoing the last request. Do not claim a local generation number protects against stale wire messages unless the protocol carries a corresponding identity or the transport is safely drained/reset before reuse.

## 8. Event ordering, coalescing and loss

Consider a DSP performance domain:

1. Linux requests level 5.
2. Thermal firmware reduces the maximum to level 3.
3. A notification is queued.
4. A completion for the original request arrives.
5. Linux receives the thermal event after the request completion.

If the client blindly applies the request completion as the latest truth, it can overwrite the thermal cap. Conversely, if it blindly applies an old notification after a newer readback, it can roll state backward.

A robust client should:

- Track request identity separately from domain state.
- Re-read authoritative limits/current level when the protocol says the event is only an indication.
- Serialize policy recomputation in one worker or use a carefully designed sequence/state mechanism.
- Never let a stale completion clear a newer constraint.
- Handle event coalescing: multiple events may be represented by one pending work item; the worker must fetch current state rather than assume one callback equals one unique transition.
- Detect loss if the protocol exposes sequence numbers/counters; otherwise use periodic reconciliation where required by the contract.
- Bound retries and avoid storms when firmware is unavailable.

**Do not invent ordering guarantees.** If the protocol does not promise total ordering between notifications and command responses, the Linux client must not rely on it.

## 9. Call-path walkthrough checklist

Use the pinned source tree and follow these questions:

1. Where does the SCMI core register protocol implementations?
2. How is a client given a protocol handle, and how is the handle lifetime protected?
3. Which Base protocol operation obtains protocol version/list/attributes?
4. Where is unsupported-command status translated into Linux errno?
5. Where are protocol-specific notification operations defined?
6. How is an event subscription associated with protocol ID, event ID and source/domain?
7. Which transport receive path distinguishes asynchronous events from ordinary responses?
8. What lock protects notifier registration/removal and callback traversal?
9. Can callback run concurrently with unregister or client remove?
10. What flush/synchronize operation guarantees no callback/work can access freed client state?

Use `git grep`, `git blame` and commit history on the exact release. A source comment is useful evidence but does not replace reading the lock/call path.

## 10. SoC examples

### DSP and audio

A thermal agent lowers a DSP's permitted performance level while ALSA playback is active. The event callback should not directly reprogram clocks or stop DMA. It should publish the constraint to a serialized policy worker, estimate whether the current stream can meet its deadline, request an allowed level if appropriate, and report/handle an XRUN if the data path cannot sustain the workload.

Correlate:
- SCMI event and request timestamps;
- firmware-reported limits/current level;
- CPUFreq/devfreq/OPP state;
- interconnect bandwidth votes;
- DMA period completion and callback latency;
- ALSA XRUN counters and application timestamps.

### PCIe and storage

A platform power controller may report a power-domain or performance constraint. Do not infer that a PCIe link retrained or NVMe queues stopped. Link state, controller state, DMA ownership and IOMMU mappings require their own evidence and lifecycle.

### Firmware restart

After a management firmware restart, rediscover protocol versions, domain counts, capabilities and notification subscriptions according to the platform contract. Recreate subscriptions only after the transport is ready. Drain or invalidate old event work; do not let an old callback update a newly initialized domain object.

## 11. Failure-first engineering scenarios

### Scenario A — notification races with remove

**Failure:** callback dereferences client data after devm memory is released.

**Required reasoning:** stop new event delivery; unregister remote/local subscription in the documented order; synchronize notifier callbacks; cancel/flush client work; only then release state. Devm frees memory but does not automatically synchronize arbitrary asynchronous callbacks.

### Scenario B — firmware sends an event storm

**Failure:** one work item per event exhausts memory/workqueue capacity and delays audio policy.

**Alternatives:**
- Queue every event: preserves event history but requires bounded storage/backpressure.
- Coalesce to one worker plus a latest-state read: lower memory and often appropriate for state-change hints, but loses intermediate transitions.
- Use a bounded ring with overflow counter: preserves a finite history and makes loss observable.

Choose based on whether the protocol event is edge/history-sensitive or level/state-oriented.

### Scenario C — stale event after restart

**Failure:** an event queued before reset executes after rediscovery and overwrites new firmware state.

**Mitigation:** local generation tagging on queued work, generation check before applying it, callback/work drain during restart, and protocol-defined transport reinitialization. A local generation tag cannot identify a stale wire packet unless the packet/transport lifecycle provides that distinction.

### Scenario D — partial subscription failure

**Failure:** local notifier registered but firmware event-enable command fails; client assumes monitoring is active.

**Mitigation:** maintain explicit states (unregistered, local-registered, remote-enabled, stopping); unwind each completed step; expose degraded monitoring rather than silently pretending full support.

### Scenario E — callback issues synchronous SCMI request

**Failure:** nested request waits on a transport/channel or lock needed by the event receive path.

**Mitigation:** callback records event and queues process-context work; worker performs follow-up query after callback/transport locks are released.

## 12. Alternatives and trade-offs

| Design | Latency/power | Complexity | Main risk |
|---|---|---|---|
| Polling | Periodic detection delay; extra wakeups | Low | Miss transient events; polling interval trade-off |
| Notifications | Low event latency; efficient when idle | Higher | Callback lifetime, loss/order and storm handling |
| Notification + reconciliation | Fast hints plus authoritative read | Medium/high | Extra queries and careful serialization |
| Firmware autonomous policy only | Can react without Linux scheduling | Lowest Linux traffic | Reduced Linux observability/control; workload deadlines may be opaque |

For a real-time audio DSP, notification plus reconciliation is often a sound starting design, but the final choice depends on protocol guarantees, event rate, transition latency and firmware ownership.

A subsystem may reject a seemingly simpler global notifier because events are protocol/domain-specific, callback context differs, clients have different lifetimes, or a global callback would create lock ordering and cross-device coupling.

## 13. Runnable lab A — event reconciliation model (C11)

This model illustrates why event delivery should trigger reconciliation rather than blindly overwrite the latest effective state. It is not an SCMI implementation and does not model concurrency or firmware ordering.

Create `scmi_event_model.c`:

```c
#include <assert.h>
#include <stdio.h>

struct domain {
        unsigned int requested;
        unsigned int effective;
        unsigned int max_allowed;
        unsigned int generation;
};

static void reconcile(struct domain *d)
{
        d->effective = d->requested;
        if (d->effective > d->max_allowed)
                d->effective = d->max_allowed;
}

int main(void)
{
        struct domain d = {
                .requested = 5, .effective = 5,
                .max_allowed = 7, .generation = 1
        };

        /* Thermal agent lowers the limit; event triggers reconciliation. */
        d.max_allowed = 3;
        reconcile(&d);
        assert(d.requested == 5);
        assert(d.effective == 3);

        /* A later request cannot silently bypass the active cap. */
        d.requested = 6;
        reconcile(&d);
        assert(d.effective == 3);

        puts("PASS: effective level remains within the reconciled limit");
        return 0;
}
```

Build and run:

```sh
cc -std=c11 -Wall -Wextra -Werror -O2 scmi_event_model.c -o scmi_event_model
./scmi_event_model
```

Expected output:

```text
PASS: effective level remains within the reconciled limit
```

This model proves only its arithmetic assertions. It does not validate SCMI wire semantics, callback ordering, locking or hardware state.

## 14. Runnable lab B — inspect the exact kernel source

```sh
git clone https://github.com/torvalds/linux.git
cd linux
git checkout v7.4-rc6

git grep -n "BASE_DISCOVER_LIST_PROTOCOLS" drivers/firmware/arm_scmi
git grep -n "BASE_DISCOVER_IMPLEMENTED_VERSION" drivers/firmware/arm_scmi
git grep -n "BASE_DISCOVER_VENDOR" drivers/firmware/arm_scmi
git grep -n "NOTIFY" drivers/firmware/arm_scmi
git grep -n "notifier" drivers/firmware/arm_scmi
git grep -n "protocol_register" drivers/firmware/arm_scmi
```

Expected: locations for Base discovery, notification-related code and protocol registration. If a symbolic name differs in the pinned tree, inspect the relevant header and protocol implementation; do not substitute a name from a newer kernel.

## 15. Observability and validation plan

**KUnit**
- Version parser and major/minor compatibility decisions.
- Protocol list and attribute length/bounds handling.
- Unsupported command mapping.
- Subscription state transitions and rollback after partial failure.
- Event source/domain validation.
- Coalesced event reconciliation and stale local generation rejection.
- Remove racing callback/work completion.

**Concurrency/sanitizers**
- KCSAN: notification callback versus state update/unregister.
- KASAN: callback/work use-after-free during remove/restart.
- Lockdep: notifier lock, SCMI transfer lock, client mutex and PM lock ordering.
- Fault injection: protocol absent, old version, malformed payload, remote enable failure, event storm, transport timeout, firmware restart and workqueue allocation pressure.

**Tracing**
- Record event receive, protocol/event/source identity, callback entry/exit, queue/coalesce count, reconciliation start/end and authoritative query result.
- Correlate with SCMI transfer events, thermal/devfreq/CPUFreq, clock, interconnect, DMA and ALSA events.
- Record dropped trace events and timestamp clock domain.
- Avoid printing untrusted firmware payloads without bounds validation.

**Hardware-in-the-loop**
- Verify firmware's actual notification reliability/order/replay contract.
- Induce a supported thermal/performance limit change.
- Verify readback and physical clock/rail separately.
- Exercise suspend/resume and firmware restart with active clients.
- Verify audio deadline behavior under the constrained performance state.
- Confirm callback and work drain before device memory is freed.

No software-only test proves a physical voltage, clock or bus transition.

## 16. Exercises

### Beginner
1. Explain protocol discovery versus command support.
2. Draw the difference between a request response and an asynchronous notification.
3. Explain why a local notifier registration does not prove firmware event enablement succeeded.

### Intermediate
1. Extend Lab A with a firmware generation and reject stale queued work.
2. Design a bounded event queue and document overflow policy.
3. Trace one protocol's notification subscription and callback context in v7.4-rc6.

### Advanced / Staff
1. Design a multi-agent DSP performance policy where thermal firmware can lower limits while Linux requests a higher level.
2. Prove remove safety when a callback is running, work is pending and firmware event-disable times out.
3. Decide between polling, notification and notification-plus-reconciliation using measured event rate, power and tail latency.
4. Design a restart protocol that rediscovers capabilities without allowing stale events to mutate new state.
5. Explain what evidence is needed to claim that a notification corresponds to a physical clock/voltage change.

## 17. Interview preparation and references

Read alongside Lessons 107, 118 and 119. The interview bank adds ten questions specifically on discovery, versioning, notifications, event lifetime and multi-agent state.

Primary references:
- [Arm SCMI architecture/specification resources](https://developer.arm.com/Architectures/System%20Control%20and%20Management%20Interface)
- [Linux v7.4-rc6 SCMI core](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [Linux SCMI documentation](https://docs.kernel.org/firmware-guide/arm/SCMI.html)
- [Linux notifier documentation](https://docs.kernel.org/driver-api/basics.html)
- [Linux workqueue documentation](https://docs.kernel.org/core-api/workqueue.html)
- [Linux trace events](https://docs.kernel.org/trace/events.html)

**Completion status:** lesson content and commands are prepared. The C model, source commands, kernel build, KUnit, KCSAN, KASAN, lockdep, firmware event/restart tests, trace capture and physical SoC/audio validation have not been executed in this publication operation.
