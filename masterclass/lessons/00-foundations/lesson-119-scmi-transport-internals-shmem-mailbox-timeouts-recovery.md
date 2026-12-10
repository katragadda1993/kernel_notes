# Lesson 119 — SCMI Transport Internals: Shared Memory, Mailbox Signaling, Timeouts and Recovery

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux v7.4-rc6 (all kernel source links below are tag-pinned)  
**Date:** 2026-12-10  
**Prerequisites:** Lessons 107 (remoteproc/RPMsg/mailbox/SCMI architecture) and 118 (SCMI Performance protocol, OPP mapping and fast channels).

> Scope boundary: Lesson 107 introduced the firmware IPC families; Lesson 118 followed Performance protocol semantics. This lesson concentrates on the SCMI transport/core transaction machinery: channel ownership, shared-memory publication, mailbox signaling, transfer identity, completion, timeout, teardown and recovery. It does not assume a particular SCP, secure monitor, mailbox controller or PMIC implementation.

## 1. Learning objectives

By the end, you should be able to:

1. Trace a synchronous SCMI protocol call from a protocol operation through the core transfer allocator to a transport channel and response completion.
2. Explain the shared-memory channel state machine and why message publication, doorbell signaling and response consumption need explicit ordering.
3. Distinguish protocol message IDs, transfer tokens/sequence IDs, channel identity and firmware domain IDs.
4. Explain why timeout is not equivalent to cancellation or proof that firmware stopped processing a request.
5. Analyze polling, interrupt-driven mailbox completion and fast-channel trade-offs.
6. Design bounded teardown and recovery for a transport reset while requests are outstanding.
7. Build a transport-independent fault model and identify what KUnit, tracepoints, lockdep, KCSAN and hardware tests can and cannot prove.

## 2. Why this layer exists: engineering motivation and history

SCMI separates platform-management protocols from the physical transport. A Performance, Clock, Reset or Power protocol consumer should not need to know whether a platform uses a mailbox doorbell, shared memory, another supported transport, or firmware-specific signaling. The transport abstraction permits protocol reuse across SoCs and management processors.

This separation is useful but not magic. A transport is a distributed boundary between Linux and independently executing firmware. The two sides can observe different timing, reset state and cache visibility. The Linux caller can time out while firmware is still running; an interrupt can arrive late; a response can be stale after channel reuse; and a management processor can reboot without the Linux CPU rebooting.

**Documented contract:** SCMI defines protocol messages, message headers, channel behavior and transport requirements. Linux implements a core and transport interface; platform firmware implements the management authority. The exact hardware signaling and coherency contract comes from the selected transport binding and platform documentation.

**Source-observed behavior:** In v7.4-rc6, the SCMI core manages protocol discovery and transfer bookkeeping, while the shared-memory transport implements channel access and signaling. The mailbox framework is a signaling mechanism; it is not itself the SCMI message format.

**Engineering interpretation:** Treat each request as a transaction with a bounded lifetime and a generation. A timeout changes the caller's knowledge, not necessarily firmware execution. Recovery must prevent a response from an old channel generation from being mistaken for a new request.

## 3. Architecture and ownership

```text
Protocol client (perf / clock / reset / power)
             |
       protocol operation
             |
       SCMI core / xfer pool
       token + message ID + completion
             |
       transport interface
             |
   channel state + shared memory
       |                 |
   payload/header     status/response
       |                 |
       +---- mailbox ----+
             doorbell / IRQ
             |
     management firmware
             |
       platform resources
```

| Resource/state | Owner | Lifetime boundary |
|---|---|---|
| Protocol operation and domain ID | Protocol client/framework | Client registration to unregister |
| Transfer object and token | SCMI core | Allocation through response/timeout cleanup |
| Channel object | SCMI core/transport | Channel setup through transport teardown |
| Shared-memory region | Transport/platform resource | Mapping/setup through synchronized teardown |
| Doorbell/IRQ | Mailbox controller and transport client | Request channel setup through IRQ release |
| Firmware processing | Management firmware | Independent of Linux caller timeout |
| Physical clock/rail/reset | Platform management authority | Platform-defined policy and hardware state |

Never conflate the protocol message ID (which selects an operation) with the token (which identifies a transaction) or the channel (which selects a communication path).

## 4. Source archaeology — pinned v7.4-rc6 sources

- [SCMI core and protocol registration: drivers/firmware/arm_scmi/driver.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/driver.c)
- [SCMI shared-memory transport: drivers/firmware/arm_scmi/shmem.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/shmem.c)
- [SCMI transport interface: drivers/firmware/arm_scmi/common.h](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/common.h)
- [SCMI mailbox transport: drivers/firmware/arm_scmi/mailbox.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/firmware/arm_scmi/mailbox.c)
- [SCMI shared-memory protocol definitions: include/linux/scmi_protocol.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/scmi_protocol.h)
- [Mailbox framework API: include/linux/mailbox_client.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mailbox_client.h)
- [Mailbox controller API: include/linux/mailbox_controller.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mailbox_controller.h)
- [SCMI trace events: include/trace/events/scmi.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/trace/events/scmi.h)
- [SCMI firmware interface documentation](https://docs.kernel.org/firmware-guide/arm/SCMI.html) (documentation URL is rolling; implementation links above are pinned).

Use these files as an evidence map, not as permission to assume every platform follows one identical wire-level sequence. Start with the transport ops and channel setup, then follow the xfer allocation/send/wait/response paths. For a real platform, inspect the actual DT/ACPI binding, mailbox controller driver and firmware specification.

## 5. Transaction lifecycle and call path

A typical synchronous protocol operation follows this conceptual path (names and exact branches must be checked in the pinned source):

1. A protocol client invokes an operation, for example a Performance or Clock operation.
2. The protocol implementation prepares a message ID, payload and target protocol/domain.
3. The SCMI core allocates a transfer object from its bounded pool and assigns a token valid for the protocol's transaction rules.
4. The core associates the transfer with the selected channel and publishes the request through the transport interface.
5. The shared-memory transport writes the message header/payload and updates channel status according to the SCMI shared-memory layout.
6. The transport signals firmware using its configured mailbox/doorbell mechanism (or a supported polling arrangement).
7. Firmware consumes the request, executes the operation and publishes response status/payload.
8. Firmware signals completion; the Linux transport/IRQ path observes the channel and the core matches the response to the outstanding transfer.
9. The waiter is completed, response data is validated/copied, and the transfer is returned to the pool.
10. Error and timeout paths must release Linux resources without assuming that remote execution was cancelled.

**Important distinction:** The mailbox callback is not the protocol response parser. It signals or reports transport activity; SCMI core logic validates message identity and completes the matching transaction.

## 6. Shared-memory publication and memory ordering

A shared-memory channel generally contains a header/status area and a payload area. The precise fields and ordering are defined by the SCMI shared-memory transport specification and Linux's implementation. The essential producer/consumer rule is:

- Do not signal firmware before the complete request is visible.
- Do not consume a response before its status and payload are visible.
- Do not substitute a compiler barrier for the architecture/device memory-ordering primitives required by the mapping.
- Do not assume cache coherency merely because both agents can address the same physical memory.

Conceptual producer sequence:

```text
write payload and header
        |
required write ordering / cache maintenance as mapping requires
        |
publish channel status
        |
required ordering
        |
ring mailbox/doorbell
```

Conceptual consumer sequence:

```text
mailbox interrupt or poll indication
        |
read channel status with required ordering
        |
validate response/token/length
        |
read response payload
        |
complete only the matching live transaction
```

The exact Linux accessors and barriers must follow the pinned transport code and memory type. A normal cached mapping, a coherent shared region and an I/O mapping do not have interchangeable rules. For non-coherent systems, cache maintenance and ownership transfer are part of the firmware interface contract.

**Failure-first question:** What if the doorbell interrupt reaches firmware before the payload cache line is visible? The remote side may observe stale or partial content. Conversely, if Linux observes a completion flag before the response payload is visible, it may parse stale bytes. Validate ordering against both CPU architecture and interconnect/firmware coherency documentation.

## 7. Transfer IDs, concurrency and stale responses

The transfer token identifies an outstanding transaction within the protocol's allowed namespace. It is not a globally unique lifetime identifier. Correctness depends on allocation rules, channel association, response matching and cleanup.

Consider this failure:

1. Linux sends request A with token T.
2. Firmware is delayed.
3. Linux times out A and frees/reuses T.
4. Linux sends request B using T.
5. A's late response arrives.
6. If matching is insufficient across the channel/reset lifecycle, A can be confused with B.

A robust design must obey the protocol's response matching rules and the core's in-flight bookkeeping. If the protocol does not provide a generation field, recovery must prevent reuse on a channel until the old transaction can no longer be mistaken for a new one (for example, by draining/resetting the channel under a proven transport contract). Do not invent a private wire field: Linux and firmware must agree on the protocol.

**Concurrency checklist**
- Is token allocation protected against concurrent senders?
- Can multiple channels complete independently?
- Is the outstanding-transfer table safe for IRQ context?
- Does the completion path validate protocol ID, message ID and token?
- Can timeout and IRQ completion race to finalize one transfer?
- Does teardown prevent new senders before draining existing transfers?
- Can an old IRQ execute after the channel has been reinitialized?

Use a single terminal-state transition for each transfer (completed, timed out, aborted or transport-failed). A second terminal path must not complete/free it again.

## 8. Timeout is not cancellation

A timeout means the Linux waiter stopped waiting within its deadline. Unless the transport and firmware protocol explicitly define cancellation and acknowledge it, the remote request may still be executing.

Consequences:
- The firmware may still change a clock, reset or power domain after the caller returns an error.
- Retrying a non-idempotent operation can apply it twice.
- A late response can race with channel reuse.
- A caller may begin rollback while the original remote action is still in progress.

For an idempotent “set level to X” operation, retry semantics may be safer than for “pulse reset” or “increment counter”; still verify the protocol contract. For a reset or power transition, readback/notification and a recovery state machine may be required.

A driver must not equate `-ETIMEDOUT` with “hardware remained unchanged.” Record the requested operation, timeout, channel health and later observed state separately.

## 9. Interrupt-driven, polling and fast-channel approaches

| Design | Latency/throughput | Power | Complexity and risk |
|---|---|---|---|
| Mailbox IRQ completion | Low idle CPU cost; event-driven | Usually efficient when idle | IRQ lifetime, lost/spurious interrupt and completion races |
| Polling completion | Can be predictable for short bounded operations | Burns CPU/bus cycles; may delay other work | Poll interval, timeout and CPU contention |
| SCMI fast channel | Avoids ordinary message round trip for supported operations | Can reduce control-path overhead | Strict address/width/order/rate/lifetime contract; less rich transaction observability |
| Firmware-autonomous policy | Firmware can arbitrate multiple agents locally | Can optimize platform power | Linux may have less visibility into transition timing and actual state |

A simpler “poll a status register forever” design is not acceptable: it can hang a CPU, violate timeout requirements and consume power. A “one IRQ means the last request succeeded” design is also wrong when channels or requests can overlap.

Use ordinary SCMI transactions when request/response semantics, errors and notifications matter. Use fast channels only when firmware advertises them and the platform contract provides all required mapping, access, ordering and rate-limit details. Use firmware autonomy only when Linux can still observe enough state to meet its workload and recovery obligations.

## 10. Three non-obvious engineering challenges

### 10.1 Timeout/IRQ double finalization

The timeout thread and response IRQ can race. If both free the transfer or return its token, the next transaction may corrupt the in-flight table. Use the core's synchronization/state transition; test the exact interleaving with a deterministic model and KCSAN where possible.

### 10.2 Firmware reset with requests outstanding

The management processor may reboot while Linux remains alive. Old shared-memory status and pending mailbox interrupts may survive long enough to be observed after reinitialization. Quiesce new requests, mark the channel unavailable, synchronize IRQ/callback paths, drain or invalidate outstanding transfers, reinitialize shared memory per contract, establish a new channel generation in Linux bookkeeping, then re-enable clients. A generation counter in Linux helps local state but cannot replace firmware protocol guarantees.

### 10.3 Shared-memory coherency and ordering

A CPU barrier cannot clean a non-coherent cache, and cache maintenance cannot by itself order a doorbell against every device access. Determine memory attributes, ownership direction, cache-line granularity, DMA/I/O accessor requirements and firmware visibility from the binding and architecture. Test on non-coherent configurations if supported.

### 10.4 Teardown and deferred callbacks

A transport remove path can race with mailbox callbacks, IRQ work, protocol clients and timeout waiters. Release order must prevent callback access to freed channel memory. Disable new protocol operations, stop transport submissions, synchronize callback/IRQ execution, resolve outstanding xfers, release mailbox channel and only then free mappings/state. Devm allocation does not automatically synchronize remote callbacks.

### 10.5 Backpressure and bounded resources

The xfer pool and firmware command queue are finite. If clients retry every timeout without backoff, a slow or crashed firmware can cause pool exhaustion and amplify a control-plane outage. Use bounded concurrency, clear error propagation, sensible retry classes and telemetry for pool occupancy/latency. Do not silently turn resource exhaustion into unbounded waits.

## 11. SoC integration case study: audio DSP, DMA and shared power control

Assume Linux controls an audio DSP through SCMI while the DSP moves PCM data through a DMA engine:

- ALSA/ASoC starts a stream and configures DMA descriptors.
- DSP firmware requests or receives a performance level.
- Linux SCMI client asks management firmware to change the performance domain.
- Management firmware may coordinate PLL, voltage, power island and interconnect policy.
- DMA continues to access memory independently of the SCMI control transaction.

The SCMI response does not prove that the DSP met its next audio period deadline. Instrument at least: request timestamp, response timestamp, performance notification/readback, DMA period IRQ, PCM pointer, XRUN, interconnect vote and thermal cap. If firmware restarts, use a separate IPC epoch for DSP data-plane messages and ensure stale DMA descriptors cannot be consumed after recovery. SCMI transaction tokens and RPMsg/DSP sequence numbers are different namespaces.

**Hypothetical recovery proposal (not a generic upstream API):**
1. Mark DSP control state RECOVERING and reject new stream start/configure requests.
2. Stop or gate DMA through its documented provider contract; verify bus-master quiescence.
3. Synchronize IRQ and completion workers; invalidate old DSP IPC epoch.
4. Re-establish SCMI transport/channel health independently of the DSP protocol.
5. Restore power/clock/reset/performance state using platform-owned policy.
6. Boot firmware, negotiate a fresh DSP IPC epoch and rebuild stream state.
7. Restart DMA only after descriptor ownership and firmware readiness are proven.
8. Report discontinuity/XRUN to ALSA if the audio deadline cannot be preserved.

Never reset the SCMI management processor merely because the DSP crashed; they may be separate failure domains.

## 12. Debugging scenarios and failure signatures

| Symptom | Candidate cause | Evidence to collect |
|---|---|---|
| All SCMI clients time out | Shared transport/channel/firmware failure | Channel status, mailbox IRQ counts, transport traces |
| One protocol times out | Protocol-specific message/domain mismatch or firmware handler | Protocol ID, message ID, domain ID, response status |
| First request works; later requests hang | Channel not returned to free state or stale status | Shared-memory state transitions and token lifecycle |
| Timeout followed by wrong response | Late response/token reuse race | Request/response token timeline and reset boundary |
| Works on coherent platform only | Cache visibility or memory attribute mismatch | Mapping type, cache maintenance and ordering review |
| Suspend/resume breaks SCMI | mailbox/channel/runtime-PM ordering | PM trace, channel reinitialization and IRQ wake configuration |
| Audio XRUN despite successful SCMI call | Transition latency, thermal cap, NoC/DMA bottleneck | Correlate SCMI and PCM/DMA/ICC timelines |

Common mistakes:
- Treating mailbox completion as protocol success.
- Treating timeout as remote cancellation.
- Reusing a token before old response ambiguity is resolved.
- Reading shared memory with ordinary loads when transport accessors are required.
- Releasing a mailbox channel before callback synchronization.
- Retrying non-idempotent commands blindly.
- Assuming a successful performance request proves physical frequency/voltage.
- Using a Linux-local generation number as if firmware had negotiated it.

## 13. Runnable labs

### Lab A — Transaction-state model (userspace C11)

This model is deliberately transport-independent. It demonstrates that timeout and late completion must compete for one terminal state. It does **not** emulate SCMI shared memory, mailbox hardware or firmware.

Create `scmi_xfer_model.c`:

```c
#include <assert.h>
#include <stdio.h>

enum state { FREE, IN_FLIGHT, COMPLETED, TIMED_OUT, ABORTED };

static int finish(enum state *s, enum state terminal)
{
        if (*s != IN_FLIGHT)
                return 0;
        *s = terminal;
        return 1;
}

int main(void)
{
        enum state x = IN_FLIGHT;
        assert(finish(&x, TIMED_OUT) == 1);
        assert(finish(&x, COMPLETED) == 0); /* late IRQ loses */
        assert(x == TIMED_OUT);

        x = IN_FLIGHT;
        assert(finish(&x, COMPLETED) == 1);
        assert(finish(&x, TIMED_OUT) == 0); /* timeout loses */
        assert(x == COMPLETED);

        puts("PASS: exactly one terminal transition wins");
        return 0;
}
```

Build/run:

```sh
cc -std=c11 -Wall -Wextra -Werror -O2 scmi_xfer_model.c -o scmi_xfer_model
./scmi_xfer_model
```

Expected output:

```text
PASS: exactly one terminal transition wins
```

This single-thread model proves only the state-machine rule. It does not prove kernel locking, memory ordering or IRQ correctness.

### Lab B — Inspect pinned source

```sh
git clone https://github.com/torvalds/linux.git
cd linux
git checkout v7.4-rc6

git grep -n "struct scmi_xfer" drivers/firmware/arm_scmi
git grep -n "shmem" drivers/firmware/arm_scmi
git grep -n "mbox" drivers/firmware/arm_scmi
git grep -n "do_xfer" drivers/firmware/arm_scmi
git grep -n "TRACE_EVENT.*scmi" include/trace/events/scmi.h
```

Expected result: source locations for transfer objects, shared-memory transport, mailbox signaling and SCMI trace events. Exact line numbers vary only if you change the checked-out revision.

### Lab C — Trace on a supported running system

First inspect available events; do not assume a specific tracepoint exists in every build:

```sh
sudo mount -t tracefs nodev /sys/kernel/tracing 2>/dev/null || true
grep -i scmi /sys/kernel/tracing/available_events
```

If SCMI events are listed, enable only the event names actually present, reproduce a benign operation supported by the platform, then inspect `trace`. Do not issue arbitrary reset/power commands on a production device. If no SCMI trace events are available, use dynamic debug or add temporary instrumentation in a disposable test kernel.

## 14. Validation strategy

**KUnit candidates**
- Transfer state terminal transition: response versus timeout.
- Token allocator wraparound and in-flight uniqueness.
- Response header validation: wrong protocol/message/token/length.
- Channel state transitions: free → busy → response → free.
- Teardown rejects new requests and drains outstanding requests.
- Retry policy classifies idempotent versus non-idempotent operations.

**Concurrency and sanitizers**
- KCSAN: concurrent timeout/IRQ completion and channel state.
- KASAN: callback/IRQ use-after-free during remove.
- Lockdep: channel lock versus mailbox callback/PM lock ordering.
- Fault injection: allocation failure, mailbox send failure, timeout, malformed response, firmware reset and late interrupt.
- Stress: concurrent Performance/Clock/Reset clients, suspend/resume, CPU hotplug where relevant, repeated transport bind/unbind.

**Hardware/firmware validation**
- Measure request-to-response latency distribution, not only average.
- Verify shared-memory visibility on each supported coherency configuration.
- Test firmware reset while requests are outstanding.
- Confirm mailbox IRQ behavior after timeout and channel reinitialization.
- Verify whether the firmware guarantees cancellation, ordering or idempotence for each operation.
- Correlate SCMI with DMA/PCM deadlines and power/clock readback.

A KUnit pass cannot prove firmware follows the wire protocol. A trace showing response completion cannot prove the physical PLL or rail reached a requested value. Record those as separate evidence layers.

## 15. Exercises

### Beginner
1. Draw the ownership boundary between SCMI core, transport, mailbox controller and firmware.
2. Explain the difference between protocol ID, message ID, token and channel.
3. Modify Lab A to add an ABORTED state and test all terminal-state pairs.

### Intermediate
1. Add a bounded outstanding-transfer table to the userspace model and reject duplicate live tokens.
2. Design a response validator that checks protocol, message, token and payload length before completing a waiter.
3. Compare IRQ completion and polling for a short clock request under CPU idle and high interrupt load.

### Advanced / Staff
1. Propose a channel reset algorithm when firmware restarts with 8 outstanding requests and 2 late mailbox interrupts. Define the point after which token reuse is safe.
2. Review a non-coherent shared-memory platform: list the exact evidence needed to choose accessors, cache maintenance and barriers.
3. Design a fault-injection matrix for a DSP audio system where SCMI Performance, Clock and Reset clients share one transport but DMA runs independently.
4. Explain how you would prove teardown safety when mailbox callbacks, timeout waiters and protocol clients can all be active.

## 16. References and review checklist

- Linux v7.4-rc6 SCMI core, shared-memory and mailbox files linked above.
- [SCMI specification and Arm architecture resources](https://developer.arm.com/Architectures/System%20Control%20and%20Management%20Interface).
- [Linux mailbox framework documentation](https://docs.kernel.org/driver-api/mailbox.html).
- [Linux firmware/SCMI documentation](https://docs.kernel.org/firmware-guide/arm/SCMI.html).
- [Linux trace events documentation](https://docs.kernel.org/trace/events.html).
- Lessons 107 and 118 in this masterclass.

Before approving a transport patch, ask: Who owns each object? What is the terminal state? What can still execute after timeout? How is stale response ambiguity prevented? What orders payload publication against doorbell signaling? What synchronizes teardown? What is observable, and what still requires firmware/hardware evidence?

**Completion status:** This lesson is source-guided and includes runnable/model labs. The userspace C lab, source commands, kernel build, KUnit, sanitizers, firmware tests, trace capture and physical hardware validation have not been executed in this publication run.
