# Lesson 107 — Linux Firmware Architecture: remoteproc, RPMsg, Mailbox, SCMI and Secure Firmware Lifecycle

**Level:** Advanced → Staff / subsystem engineer  
**Date:** 2026-12-10  
**Source baseline:** Linux v7.4-rc6, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`, unless stated otherwise.  
**Prerequisites:** Lessons 18, 26, 27, 67, 105–106; DMA, IRQ, runtime PM, clocks/resets, IOMMU, ALSA/ASoC and firmware update concepts.  
**Validation status:** Source-driven lesson and userspace protocol/lifecycle model. No target remote processor, DSP firmware, mailbox hardware or SCMI platform was exercised.

## 1. Learning objectives

By the end, you should be able to:

1. Separate remote-processor lifecycle management (remoteproc), message transport (RPMsg), signaling (mailbox) and platform resource control (SCMI).
2. Trace firmware loading, ELF resource-table parsing, carveout/DA allocation, virtio/RPMsg discovery and endpoint dispatch.
3. Explain how mailbox interrupts notify a remote CPU without confusing a doorbell with the payload transport.
4. Design bounded, versioned IPC messages with transaction IDs, timeout handling, backpressure and reset epochs.
5. Reason about shared-memory cache coherency, DMA address domains, IOMMU isolation and remote firmware trust.
6. Recover a DSP after a crash without allowing stale callbacks, DMA or transactions to corrupt a restarted instance.
7. Integrate clocks, resets, regulators, interconnect bandwidth and runtime PM with remoteproc and audio pipelines.
8. Validate behavior with tracepoints, dynamic debug, coredumps, KUnit, kselftest and fault injection.

## 2. Why these frameworks exist

Modern SoCs commonly combine application CPUs with DSPs, MCUs, sensor hubs, modem processors and security/management cores. The remote core may run bare metal or an RTOS, own local SRAM/peripherals, and communicate with Linux through shared memory plus hardware notification.

Historically, platform-specific boot and mailbox code tended to become entangled with client protocols. The Linux frameworks separate responsibilities:

- **remoteproc** models remote processor boot, shutdown, attach/detach, firmware loading, resource handling and crash reporting.
- **virtio/RPMsg** provides a message-oriented bus over shared-memory virtqueues; channels are dynamically announced when name-service support is negotiated.
- **mailbox** abstracts a controller-specific signaling channel. A mailbox interrupt typically means “inspect shared state/virtqueue”; it is not necessarily the message itself.
- **SCMI** is a standardized management protocol between an OS agent and a platform management entity for clocks, resets, regulators, performance, sensors and related services. It is not a replacement for RPMsg application IPC.

**Engineering interpretation:** the separation permits different remote processors and transports to reuse client drivers, but it also creates cross-framework lifetime and ordering boundaries. Correctness depends on the whole transaction across Linux, firmware, interconnect, cache hierarchy and power controller.

## 3. System architecture and data flow

```text
 Linux client (ASoC / sensor / accelerator / service)
                 |
          RPMsg client driver
                 |
       RPMsg endpoint + address
                 |
       virtio-rpmsg transport
        TX/RX virtqueues
                 |
        shared-memory buffers
                 |
      remote firmware RPMsg task
                 |
       DSP / MCU service logic

 Mailbox controller ---- doorbell/IRQ ---- virtqueue notification
                 |
 remoteproc lifecycle + firmware/resource-table handling
                 |
 reset / clock / regulator / power-domain operations

 SCMI agent ---- mailbox or shared-memory transport ---- SCP/management firmware
          clocks | resets | voltage | performance | sensors
```

The actual topology is platform-specific. A remoteproc driver may use a mailbox to notify virtqueues, a separate mailbox for shutdown, a reset controller for hold-boot, and SCMI for resource control. Do not assume one mailbox channel or one firmware image serves all functions.

## 4. remoteproc lifecycle and call-path reasoning

Pinned source:
- [remoteproc core — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_core.c)
- [ELF loader — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_elf_loader.c)
- [remoteproc public API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/remoteproc.h)
- [remoteproc documentation — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/staging/remoteproc.rst)

The common lifecycle is expressed through `struct rproc` and platform callbacks such as `start`, `stop`, `kick`, `parse_fw`, `sanity_check`, `get_boot_addr` and `da_to_va` (exact callback availability and semantics must be checked in the pinned header).

Conceptual sequence:

1. Platform probe allocates/registers an `rproc`, describes firmware name and hardware operations, and acquires reset/clock/mailbox resources.
2. `rproc_add()` publishes the processor to the framework.
3. A boot request reaches the core state machine; the core requests firmware through the firmware loader.
4. ELF segments and the resource table are validated and processed. Resource entries can describe carveouts, trace buffers and virtio devices; the platform implementation decides how device addresses map to memory.
5. The platform driver programs memory/boot address and releases the processor from reset.
6. Firmware initializes its virtio/RPMsg service and may announce channels.
7. A crash indication enters the remoteproc recovery path; the core coordinates stop/recovery and coredump handling according to policy.

Do not reduce this to “write ELF bytes and toggle reset.” Address translation, reserved memory, IOMMU mappings, resource-table ownership, cache maintenance and reset sequencing are part of the hardware contract.

### Attach versus boot

Some systems can discover a remote processor already started by trusted firmware. Attach means Linux takes control of a running instance without necessarily loading or restarting its image. A driver must distinguish attached state from Linux-booted state: blindly asserting reset during probe can destroy a service started by an earlier boot stage.

## 5. RPMsg: endpoints, queues and backpressure

Pinned source:
- [RPMsg core — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/rpmsg_core.c)
- [virtio RPMsg transport — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/virtio_rpmsg_bus.c)
- [RPMsg API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/rpmsg.h)
- [RPMsg documentation — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/staging/rpmsg.rst)

An RPMsg channel identifies a service by name and source/destination addresses. A driver binds through an `rpmsg_driver` ID table and receives a callback. The bus creates a default endpoint for a simple client; complex clients may create additional endpoints with `rpmsg_create_ept()`.

Important API distinctions:

- `rpmsg_send()`: may wait for a TX buffer; use only from a context allowed to sleep.
- `rpmsg_trysend()`: returns promptly when no TX buffer is available; callers must implement retry/backpressure.
- `rpmsg_sendto()` / `rpmsg_trysendto()`: select a destination explicitly.
- `rpmsg_destroy_ept()`: endpoint teardown must be coordinated with callbacks and client state.

The virtio transport moves messages through descriptor rings. Mailbox notification typically triggers the remote side or Linux side to inspect a queue. Queue ownership and memory ordering are separate from endpoint address routing.

**Protocol design:** use explicit version, opcode, payload length, transaction ID, sequence/epoch and status fields. Validate every length before parsing. Do not cast arbitrary remote bytes to a packed C structure and assume alignment, endianness or version compatibility.

## 6. Mailbox: signaling is not transport

Pinned source:
- [Mailbox framework — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/mailbox)
- [Mailbox client API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mailbox_client.h)
- [Mailbox controller API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mailbox_controller.h)

The client requests a channel, configures callbacks and sends a doorbell/message according to the controller contract. Controllers differ: some have FIFO payload registers, some only have a bit/doorbell, and some provide hardware acknowledgements. The mailbox framework cannot make all these semantics identical.

For a virtio/RPMsg design, the mailbox callback commonly schedules work to inspect a virtqueue. Avoid doing long parsing, firmware recovery or blocking RPMsg operations inside a mailbox/IRQ callback. A callback may be invoked in atomic context depending on the controller and client configuration; inspect the provider and flags rather than guessing.

## 7. SCMI: platform management plane

Pinned source:
- [SCMI protocol documentation — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/firmware-guide/arm)
- [SCMI core — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [SCMI clock protocol — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/clk/clk-scmi.c)
- [SCMI reset controller — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/reset)

SCMI provides protocol operations through a transport and management firmware. Linux consumers generally use framework providers (clock, reset, regulator, performance and sensor interfaces) rather than inventing private messages to the management processor.

A key architectural rule: do not hold a subsystem spinlock or other atomic-only lock across an SCMI call that can sleep or wait for a response. Model resource dependencies explicitly. If the DSP needs a clock before boot, request/enable it in the correct power sequence and unwind it on every failure path.

## 8. DSP/audio integration example

A typical audio path may look like:

1. ASoC machine/CPU/codec components establish DAI links and PCM runtime.
2. DSP component loads or attaches firmware through remoteproc.
3. RPMsg control channel configures topology, algorithms, stream IDs and buffer metadata.
4. DMAengine or platform DMA moves PCM samples between memory and DSP-facing hardware.
5. Mailbox signals command completion or virtqueue availability.
6. SCMI/clock framework controls DSP, interconnect and audio clock/performance resources.

Control and sample data should not automatically share one transport. RPMsg is suitable for bounded control messages; high-rate PCM data generally needs a separately designed DMA/shared-memory path with explicit buffer ownership, period notification and cache-coherency rules.

A 48 kHz stereo S32_LE stream has a nominal payload rate of 384,000 bytes/s per stream before framing/metadata. Multiple streams, channel counts and higher rates scale this demand; actual bus traffic can be higher due to alignment, copies and other clients. Do not infer DSP compute headroom from link bandwidth alone.

## 9. Concurrency, lifetime and reset epochs

At least five independent lifetimes exist:

- remoteproc object and platform resources;
- firmware instance and its resource table;
- RPMsg device/channel and endpoint;
- outstanding command/transaction;
- DMA buffer and remote ownership.

A robust client should use a monotonically changing generation/epoch whenever firmware is reset. Each request records the current epoch. A late response from the previous firmware instance is discarded rather than completing a new request that reused the same transaction ID.

Teardown ordering is critical:

1. Stop admitting new user/client requests.
2. Mark the service offline and advance the epoch.
3. Prevent new DMA submissions and stop/terminate the DMA engine according to its contract.
4. Quiesce the remote core or prove it can no longer access shared buffers.
5. Synchronize IRQ/mailbox/workqueue callbacks and RPMsg endpoint activity.
6. Complete or fail outstanding requests.
7. Unmap/free buffers only after remote DMA is impossible and required IOMMU invalidation has completed.
8. Release clocks, resets, power domains and references in reverse dependency order.

A reset acknowledgement is not automatically proof that all outstanding bus transactions have drained. The platform's hardware specification must define the quiescence condition.

## 10. Failure-first engineering scenarios

### Scenario A — DSP crashes while PCM is active

Possible sequence: DSP stops consuming descriptors, period notifications cease, ALSA reaches an XRUN, and remoteproc reports a crash. The recovery design must stop new periods, stop DMA safely, invalidate old RPMsg transactions, preserve userspace-visible stream semantics and restart only after firmware/DAI state is coherent.

**Do not** restart firmware while old DMA descriptors can still be fetched by the DSP.

### Scenario B — Mailbox interrupt arrives during remove()

A callback queues work while remove begins. Canceling work before preventing future callback scheduling can leave a use-after-free. First disable/serialize the notification source according to provider semantics, then synchronize callbacks and drain/cancel work before freeing state.

### Scenario C — Remote firmware sends malformed lengths

A compromised or corrupted remote can send a length larger than the shared buffer, stale transaction ID, unknown opcode or repeated message flood. Validate lengths/opcodes/versions, rate-limit expensive operations and keep user-visible interfaces narrow. RPMsg channel naming is not an authorization boundary.

### Scenario D — SCMI request times out during system suspend

The consumer may hold an inconsistent local view of a clock or reset state. Define timeout/error propagation, avoid lock inversion with PM callbacks, and reconcile actual provider state on resume rather than assuming the command succeeded or failed atomically.

### Scenario E — IOMMU fault after remote reset

A stale descriptor or firmware bug accesses an unmapped IOVA. Capture fault context and requester identity, quarantine affected buffers, and distinguish expected stale traffic from an isolation failure. Never “fix” this by permanently mapping all RAM.

## 11. Two design choices and their trade-offs

| Design | Advantages | Costs / risks |
|---|---|---|
| RPMsg control + separate DMA data plane | Small messages, high-throughput sample path, clear ownership | More buffer lifecycle, IOMMU and synchronization complexity |
| RPMsg for control and bulk payload copies | Simpler prototype and bounded transport semantics | Copies, queue pressure, latency and buffer-size constraints |

For a low-rate sensor service, a single RPMsg path may be adequate. For multi-channel audio or accelerator traffic, a dedicated DMA/shared-memory data plane is often more suitable. The correct choice depends on latency, throughput, power, memory pressure, security and the firmware ABI.

Why not put everything in one shared-memory structure? Because it couples ABI layout, cacheline ownership, firmware versions, security exposure and lifetime. A simpler structure can become a permanent cross-processor ABI that is difficult to evolve.

## 12. Observability and validation

Useful tools and evidence:

- `/sys/class/remoteproc/` state and firmware attributes (availability depends on configuration/platform).
- `/sys/bus/rpmsg/devices/` and relevant driver sysfs entries.
- `dmesg`, dynamic debug and remoteproc coredump facilities.
- tracefs events for IRQ, workqueue, scheduler, DMA and power activity where enabled.
- ftrace function graph around platform start/stop and client callbacks.
- IOMMU fault logs and DMA API debugging.
- lockdep, KASAN, KCSAN and kmemleak on suitable test builds.
- KUnit for parser, state-machine and epoch logic; kselftest for userspace-visible lifecycle and recovery behavior.

A useful experiment records timestamps for command submission, mailbox IRQ, RPMsg callback, DMA completion, ALSA period notification, runtime-PM transitions and crash/restart. Use a shared monotonic timebase where possible; remote firmware clocks may drift and need explicit synchronization.

## 13. Runnable userspace lab: transaction epochs and stale response rejection

This lab models the policy layer only. It does not emulate virtqueues, cache maintenance, DMA or real remoteproc hardware.

Create `ipc_epoch.c`:

```c
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

struct request {
    uint32_t epoch;
    uint32_t id;
    bool pending;
};

static bool complete(struct request *r, uint32_t epoch, uint32_t id)
{
    if (!r->pending || r->epoch != epoch || r->id != id)
        return false;
    r->pending = false;
    return true;
}

int main(void)
{
    struct request r = { .epoch = 7, .id = 42, .pending = true };

    printf("old-epoch response accepted=%d\n", complete(&r, 6, 42));
    printf("current response accepted=%d\n", complete(&r, 7, 42));
    printf("duplicate response accepted=%d\n", complete(&r, 7, 42));
    return 0;
}
```

Build/run:

```sh
cc -std=c11 -Wall -Wextra -Werror -O2 ipc_epoch.c -o ipc_epoch
./ipc_epoch
```

Expected output:

```text
old-epoch response accepted=0
current response accepted=1
duplicate response accepted=0
```

Add tests for transaction-ID wrap, epoch wrap policy, timeout racing with response, and reset racing with completion. Production code must use appropriate locking/atomic state and object references; this single-threaded model does not prove concurrency safety.

## 14. Debugging playbook

| Symptom | Evidence to collect | Likely classes of cause |
|---|---|---|
| RPMsg probe never occurs | remoteproc state, virtio devices, name-service logs | Firmware did not announce service, feature negotiation or resource table issue |
| `rpmsg_send()` stalls/fails | TX ring occupancy, remote consumer progress, timeout | Remote not draining buffers, queue starvation, crash |
| Messages arrive but wrong request completes | epoch/ID logs and reset timeline | Reused IDs or stale responses after restart |
| DSP boots but audio has no periods | DMA descriptors, IRQs, DAI/firmware state | Data-plane ownership, clock, route or notification issue |
| Crash recovery loops | coredump, reset reason, boot logs, resource release | Firmware defect, incomplete stop, invalid carveout or power sequencing |
| SCMI clock request fails | protocol status, provider logs, PM state | Unsupported domain, agent permissions, transport timeout or dependency ordering |

## 15. Common implementation mistakes

- Treating mailbox payload as the RPMsg message when the mailbox is only a doorbell.
- Calling blocking `rpmsg_send()` from atomic/IRQ context.
- Assuming every remote processor supports dynamic name service.
- Reusing transaction IDs across firmware restarts without an epoch.
- Freeing coherent/streaming DMA memory before remote quiescence.
- Assuming coherent allocation removes the need for ownership barriers.
- Holding a spinlock across SCMI or other sleepable firmware calls.
- Exposing unrestricted RPMsg access to userspace.
- Treating firmware crash recovery as a simple reset pulse.
- Assuming firmware resource-table addresses are CPU physical addresses.
- Failing to bound message size, rate and outstanding transaction count.

## 16. Exercises

**Beginner**
1. Draw remoteproc, virtio-RPMsg and mailbox responsibilities separately.
2. Explain why a mailbox interrupt does not prove a message was consumed.
3. Identify which operations can sleep in a basic RPMsg client.

**Intermediate**
4. Design a versioned command header with length, opcode, ID, epoch and status.
5. Trace an RPMsg send from client driver through endpoint and virtqueue to remote notification.
6. Build a failure-unwind table for clock enable, reset release, firmware load and endpoint creation.

**Advanced**
7. Design crash recovery for a DSP with two active ALSA streams and cyclic DMA.
8. Prove that no stale IOVA can be accessed after remoteproc stop; state the hardware quiescence assumptions.
9. Compare shared-memory bulk transfer with copied RPMsg payloads using p99 latency, bandwidth, power and attack surface.
10. Propose KUnit and fault-injection tests for timeout/response races, mailbox storms, malformed messages and restart loops.

## 17. References

All implementation links below are pinned to v7.4-rc6 unless explicitly marked otherwise:

- [remoteproc core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_core.c)
- [remoteproc ELF loader](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_elf_loader.c)
- [RPMsg core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/rpmsg_core.c)
- [virtio RPMsg transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/virtio_rpmsg_bus.c)
- [Mailbox client API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/mailbox_client.h)
- [SCMI implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [RPMsg documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/staging/rpmsg.rst)
- [Remoteproc documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/staging)
- [SCMI specification portal](https://developer.arm.com/Architectures/System%20Control%20and%20Management%20Interface)
- [Kernel firmware API](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api/firmware)

**Evidence labels:** framework responsibilities and API descriptions above are documented kernel behavior; cross-subsystem teardown ordering and epoch strategy are engineering recommendations; exact reset/quiescence guarantees are platform-specific and must be verified against hardware documentation. No proprietary firmware behavior is inferred.
