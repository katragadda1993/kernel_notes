# Lesson 27 — DSP Firmware and IPC: remoteproc, RPMsg, Mailbox, Shared Memory, SCMI and Audio Offload

**Level:** intermediate → advanced · **Suggested duration:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc5** (all source links below are pinned to this tag)  
**Track:** heterogeneous SoCs, audio/DSP, firmware lifecycle and driver reliability

## Learning objectives

By the end, you should be able to:

1. Separate the application-processor control plane, remote-processor lifecycle, message transport and sample-data plane.
2. Explain remoteproc firmware loading, resource tables, carveouts, virtio vrings and power-reference ownership.
3. Trace RPMsg channel discovery, endpoint addressing, TX-buffer ownership and RX callback context.
4. Design mailbox notification and shared-memory protocols without confusing notification with data transport.
5. Define versioned IPC messages, timeouts, reset epochs, sequence numbers and recovery behavior.
6. Integrate a DSP-backed ALSA/ASoC path while preserving PCM/DMA and firmware ownership boundaries.
7. Distinguish SCMI's protocol/transport architecture from RPMsg rather than treating them as interchangeable.
8. Plan secure memory isolation, crash recovery, teardown and validation.

## 1. Why this architecture exists

Modern SoCs combine application CPUs with DSPs, MCUs, sensor hubs, modem processors and real-time cores. Each processor may run a different firmware or OS and own resources that the application processor cannot directly operate with suitable latency or power efficiency. The remoteproc framework centralizes remote processor boot, firmware loading, shutdown and crash handling; RPMsg provides a message bus for processors that expose compatible virtio-based transport.

This is an asymmetric multiprocessing (AMP) system, not ordinary Linux SMP: remote cores do not automatically share Linux scheduling, locks, virtual address spaces or driver lifetimes. A shared physical-memory region is not automatically coherent, mutually trusted or safe to expose.

Documented historical context: the kernel's remoteproc/RPMsg documentation describes heterogeneous OMAP4-style configurations with Linux application CPUs and separate M3/DSP processors. This is an architectural example, not a claim about proprietary history of any particular SoC.

## 2. Keep four planes separate

```text
Linux user space / ALSA application
              |
       ALSA PCM / ASoC FE
              |
       ASoC BE / DSP component
         |             |
  control/config       sample data
         |             |
   RPMsg endpoint   DMA / SAI / TDM /
         |          SoundWire / HDA
   virtio-rpmsg           |
         |              DSP/codec
    vring + shared memory |
         |                |
  mailbox/doorbell <----> remote DSP
         |
  remoteproc lifecycle
  firmware, reset, power,
  clocks, carveouts, crash
```

- **Lifecycle plane:** remoteproc starts, stops, loads and recovers a processor.
- **Control plane:** RPMsg (or another documented IPC protocol) exchanges commands, events and status.
- **Notification plane:** mailbox/doorbell/interrupt tells the other side that shared state changed. It is not normally the payload itself.
- **Data plane:** DMA buffers, DSP-local memory, SAI/SAI-like serial interfaces, SoundWire, HDA or other hardware move samples.

SCMI is a separate standardized system-control protocol family commonly used for clocks, power domains, performance and sensors. Its transport can be mailbox/shared memory or another implementation. It is not an alias for RPMsg and a DSP audio command channel should not be relabelled SCMI.

## 3. remoteproc architecture and lifecycle

Pinned source:
- [remoteproc core](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/remoteproc)
- [remoteproc public API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/remoteproc.h)
- [remoteproc firmware/resource-table documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/staging/remoteproc.rst)
- [remoteproc Kconfig/Makefile](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/remoteproc)

The platform remoteproc driver describes hardware-specific operations and memory windows. The core coordinates firmware parsing, resource handling, virtio devices, power references and crash state.

Typical lifecycle:

1. Platform probe maps control registers, obtains clocks/resets/regulators, IRQs, mailbox and reserved-memory resources; it registers an `rproc`.
2. A firmware name and firmware-loading policy are established. Do not assume firmware is loaded merely because the platform device probed.
3. `rproc_boot()` acquires a power-use reference. The core requests firmware, parses supported ELF segments/resource table, prepares carveouts and resources, then invokes platform start operations.
4. Firmware starts at its architecture-defined entry point. Resource-table entries can describe carveouts, trace buffers and virtio devices/vrings.
5. For a virtio/RPMsg-capable remote, remoteproc creates the virtio device and RPMsg bus discovers announced services/channels.
6. Each successful boot use must be balanced by `rproc_shutdown()`. The processor is stopped only when the power-use count reaches zero.
7. Crash handling may transition the remote into a crashed state, collect trace/dump information and invoke recovery policy. Recovery must invalidate stale IPC assumptions before clients resume.

Important API ownership:
- `rproc_get_by_phandle()` returns a referenced handle; pair it with `rproc_put()`.
- `rproc_boot()` and `rproc_shutdown()` balance power references; they do not replace the object reference.
- A platform driver supplies hardware-specific start/stop and, where virtqueues are used, kick behavior through the version-specific `rproc_ops`.
- The exact API evolves; compile against the target kernel headers and inspect the pinned header rather than copying a callback signature from another release.

### Firmware and resource-table review

A firmware ELF is not merely a blob copied to an arbitrary address. Review:
- ELF class, machine, entry point and loadable segments.
- Device address (DA) versus Linux CPU physical address and IOVA.
- Reserved-memory carveouts and whether they are secure, cached, write-combined or device memory.
- Resource-table version and each resource's bounds, alignment and ownership.
- Virtio device/vring count, alignment, descriptor count and notification IDs.
- Trace buffers and crash-dump retention.
- Whether the remote can access only its assigned memory through an IOMMU/firewall.

Never trust a firmware-provided offset/length without overflow, alignment and region-bound checks. Never infer a carveout's role from a Device Tree node's human-readable name unless the binding explicitly defines that contract.

## 4. RPMsg and virtio message path

Pinned source:
- [RPMsg core](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/rpmsg)
- [RPMsg public API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/rpmsg.h)
- [virtio RPMsg transport](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/rpmsg/virtio_rpmsg_bus.c)
- [virtio core](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/virtio)
- [RPMsg documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/staging/rpmsg.rst)

A channel is identified by service name and source/destination addresses. A driver matches a service and receives an endpoint/callback. The RX callback receives a message for its local destination address. The callback must be bounded: validate length/version/sequence, copy or take a well-defined reference to data, queue expensive work, and return. Do not sleep in a callback unless the transport contract explicitly permits it.

TX ownership:
- `rpmsg_send()` may wait for a TX buffer and is a process-context API in the documented contract.
- `rpmsg_trysend()` fails immediately when no TX buffer is available.
- The caller's message storage is not a persistent shared-memory object; obey the API's copy/ownership contract.
- Endpoint destruction and remote removal must be synchronized with in-flight callbacks and work.
- A timeout is not proof that the remote did not execute the command. Retrying a non-idempotent command can duplicate side effects.

A robust protocol includes:
- Magic, protocol major/minor, message type and declared payload length.
- Sequence/request ID and response correlation.
- Firmware boot/session epoch.
- Capability negotiation and feature bits.
- Explicit endian and alignment rules.
- Status/error namespace, timeout policy and cancellation semantics.
- Bounds checks before every variable-length field.
- Idempotency key or duplicate suppression for retryable commands.

Do not cast an untrusted byte buffer directly to a packed C structure and assume alignment, endianness or length. Parse fields with checked helpers and validate the complete message before use.

## 5. Mailbox: notification, not necessarily payload

Pinned source:
- [Mailbox framework](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/mailbox)
- [Mailbox client API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/mailbox_client.h)
- [Mailbox controller API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/mailbox_controller.h)

A mailbox controller driver implements hardware channel operations; a client requests a channel and sends/receives notification data according to that controller's contract. Some controllers carry a small word, others signal a doorbell/interrupt. Neither implies the complete RPMsg payload is inside the mailbox register.

Typical virtqueue notification:
1. Producer writes descriptor/payload and updates shared ring state.
2. Correct DMA/cache synchronization and memory ordering make those writes visible to the consumer.
3. Producer kicks the remote via mailbox/doorbell.
4. Remote reads the ring, consumes buffers and updates used state.
5. Remote notifies Linux; IRQ/mailbox callback schedules virtqueue processing.
6. Buffer returns to the free pool only after the transport confirms completion.

For write-combined or non-coherent shared memory, use the platform/virtio/DMA APIs and barriers required by the memory mapping. A CPU memory barrier is not a substitute for cache maintenance on a non-coherent system. A mailbox interrupt is not itself a cache-coherency operation.

## 6. Shared memory, DMA and IOMMU

Never conflate these address spaces:
- DSP device address (DA)
- Linux physical address
- CPU virtual address
- DMA address/IOVA in the device's IOMMU domain

The remote processor may have a different address map and may not share the application CPU's page tables. Use remoteproc carveout mapping helpers and the platform's documented address translation. For buffers shared with DMA-capable hardware, identify the actual DMA mapping device and direction. If a DMAengine channel has a distinct mapping device, use the DMAengine API to obtain it.

Coherency checklist:
- Is memory coherent between AP and DSP?
- Is the IOMMU enabled for the DSP, and are mappings restricted?
- Who owns each cache line at each protocol state?
- Which API performs cache clean/invalidate or DMA sync?
- Are vring descriptor writes visible before the kick?
- Are payload writes visible before publishing the descriptor?
- Does the remote update completion before Linux reads it?
- Is memory retained or lost across DSP reset/system suspend?

A correct design documents ownership transitions, not just calls to `dma_sync_*`.

Security: remote firmware may be less trusted than Linux. Restrict IOMMU/firewall access, avoid exposing arbitrary physical addresses in user-facing messages, validate every length/offset, limit RPMsg channels and ioctl controls, and treat DSP-originated data as untrusted input.

## 7. Audio/DSP integration

Example control/data split:
- ALSA/ASoC configures a front-end stream and a DSP-backed back-end.
- ASoC/DPCM routes the stream to the DSP component/DAI.
- RPMsg sends topology, stream format, channel map, volume, start/stop and event commands.
- Firmware allocates DSP-local processing resources and acknowledges the negotiated format.
- Audio samples flow through a DMA buffer, shared memory, hardware audio port or interconnect chosen by the SoC architecture.
- DSP may process samples and send output through SAI/I2S/TDM, SoundWire, HDA or another interface.

A control-plane START acknowledgement does not prove that sample DMA is running. Correlate:
1. ALSA PCM state and FE/BE state.
2. DSP firmware ready/stream state and IPC sequence.
3. DMA descriptor/period completion and pointer movement.
4. DAI clocks, slot masks, port configuration and codec route.
5. DSP-to-output routing and physical clocks/data.

For 48 kHz stereo S32 containers, sample payload is 48,000 × 2 × 4 = 384,000 bytes/s before protocol/metadata overhead. Do not assume RPMsg should transport every PCM period; it is generally more appropriate for control/events than bulk continuous audio unless the architecture explicitly specifies otherwise.

## 8. SCMI: system control protocol, not RPMsg

Pinned source:
- [SCMI core](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/firmware/arm_scmi)
- [SCMI protocol headers](https://github.com/torvalds/linux/tree/v7.4-rc5/include/linux/scmi_protocol.h)
- [SCMI documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/firmware-guide/arm)

SCMI standardizes protocol operations such as clocks, performance domains, power domains, reset and sensors. A transport implementation carries SCMI messages; the transport is not the protocol itself. Mailbox/shared-memory transports may be used, but an SoC's DSP RPMsg channel is not automatically an SCMI channel.

For audio, a machine/CPU-DAI driver may depend on clocks, performance or power domains exposed through providers. Model dependencies through the relevant framework and device links rather than sending private RPMsg commands for resources already owned by SCMI/CCF/genpd.

## 9. Concurrency, lifetime and failure matrix

| Failure/race | Required behavior |
|---|---|
| Firmware request/ELF parse fails | Release only acquired carveouts/resources; never start remote |
| Remote boot fails after clocks enabled | Assert reset/power down in reverse acquisition order |
| RPMsg service absent | Defer/timeout according to policy; don't dereference missing endpoint |
| TX ring full | Backpressure or bounded retry; don't spin indefinitely |
| Late/stale response | Reject wrong sequence or boot epoch |
| DSP crashes during PCM | Stop new commands, quiesce DMA/DAI, mark streams failed, recover deliberately |
| IOMMU fault | Capture requester/address and isolate; do not blindly retry |
| System suspend with active stream | Coordinate PCM stop/retention policy, firmware state and transport |
| Endpoint removed during work | Prevent new submissions, destroy endpoint, drain/cancel work and release references in defined order |
| Driver remove while remote runs | Stop new clients, stop remote/transport, drain IRQ/work/callbacks, then free memory and clocks |

Locking rules:
- Never wait synchronously for an RPMsg response while holding a lock required by the RX callback that completes the wait.
- Do not call blocking `rpmsg_send()` from hard IRQ context.
- Avoid holding PCM/ASoC locks across firmware operations if the response path can re-enter those locks.
- Define a lock order across remoteproc state, transport, DSP component and PCM stream.
- Use completion/timeouts and a per-boot epoch to prevent an old response from completing a new request after crash/reboot.
- Ensure callbacks/work cannot access freed private data; use endpoint teardown plus explicit work cancellation/draining and references.

## 10. Debugging workflow

Useful commands (availability depends on kernel config and platform):
```sh
uname -a
dmesg -T | grep -Ei 'remoteproc|rpmsg|mailbox|firmware|iommu|scmi|dsp'
find /sys/class/remoteproc -maxdepth 2 -type f -print
find /sys/bus/rpmsg/devices -maxdepth 2 -type f -print
find /sys/bus/virtio/devices -maxdepth 2 -type f -print
cat /sys/class/remoteproc/remoteproc0/state
cat /sys/class/remoteproc/remoteproc0/firmware
```

Do not write `state` or `firmware` sysfs attributes on production hardware as a casual diagnostic; they can stop/restart a live DSP. First identify the exact remoteproc instance and platform recovery policy.

Debug sequence:
1. Did platform probe complete and register the remoteproc?
2. Was the intended firmware selected and accepted? Check ELF machine, segment DA, resource table and carveout bounds.
3. Did the remote leave reset and reach ready state? Check boot address, clocks, resets, power and watchdog.
4. Did virtio device and vrings appear? Verify resource table, alignment, descriptor count and notification IDs.
5. Did RPMsg name service announce the channel? Verify service name and address mapping.
6. Does a request reach RX? Compare sequence/epoch, endpoint addresses, ring counters and mailbox interrupts.
7. Does firmware return a valid response? Distinguish timeout, transport failure, remote error and stale response.
8. For audio, correlate IPC with PCM, DMA period, DAI clocks and physical output.
9. On crash, preserve logs/trace buffers before recovery if hardware permits; record IOMMU faults and reset reason.

Tracepoints/debugfs vary by configuration. Inspect available events rather than assuming a fixed tracepoint name:
```sh
grep -Ei 'remoteproc|rpmsg|mailbox|virtio|dma|snd|asoc' /sys/kernel/tracing/available_events
```

## 11. Runnable lab — protocol/lifetime model

Directory: [lesson-27-firmware-ipc-lab](lesson-27-firmware-ipc-lab/README.md)

The companion C11 model is deliberately a userspace protocol model, not a remoteproc, RPMsg or mailbox emulator. It demonstrates bounded message parsing, protocol version/length checks, request sequence and boot-epoch validation, timeout/restart stale-response rejection, and balanced boot/power references.

Build and run:
```sh
cd lesson-27-firmware-ipc-lab
make
./ipc_model
make sanitize
```

Expected behavior is a series of PASS lines for valid message acceptance, truncated/oversized/wrong-version rejection, stale sequence/epoch rejection, duplicate response rejection, and balanced boot/shutdown references. The exact output and test status must be taken from the committed validation log; do not infer hardware behavior from this model.

## 12. Exercises

**Beginner**
1. Draw the lifecycle/control/notification/data planes for a DSP-backed audio stream.
2. Explain the difference between `rproc_boot()`, `rproc_shutdown()`, `rproc_get_by_phandle()` and `rproc_put()`.
3. Decode a sample RPMsg header and reject invalid declared lengths.

**Intermediate**
4. Design a versioned START/STOP/SET_FORMAT protocol with sequence numbers and capability negotiation.
5. Trace a resource-table vring from firmware declaration to Linux virtio/RPMsg device creation.
6. Write a failure-unwind table for clocks, reset, mailbox, carveouts and endpoint creation.

**Advanced / staff**
7. Design DSP crash recovery while ALSA has playback and capture active. Define what happens to PCM buffers, FE/BE state, DMA, clocks, and outstanding IPC.
8. Prove no deadlock when a process waits for an RPMsg response and RX callback queues work.
9. Threat-model a compromised DSP with IOMMU, reserved-memory and user-facing RPMsg interfaces.
10. Design a stress test for repeated boot/shutdown, late channel announcement, ring exhaustion, lost notification, delayed response, DSP reset and system suspend.

## 13. Source archaeology and references

- [remoteproc framework documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/staging/remoteproc.rst)
- [RPMsg documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/staging/rpmsg.rst)
- [remoteproc core source](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/remoteproc)
- [RPMsg core and virtio transport](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/rpmsg)
- [Mailbox framework](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/mailbox)
- [SCMI implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/firmware/arm_scmi)
- [NXP i.MX DSP User Guide](https://www.nxp.com/docs/en/user-guide/UG10167.pdf) — vendor-specific architecture example; firmware and hardware details must be matched to the actual SoC release.

**Documented facts:** framework contracts and API semantics are taken from pinned kernel documentation/headers.  
**Observed source behavior:** call paths must be checked against v7.4-rc5 files linked above.  
**Engineering interpretation:** protocol epochs, idempotency, recovery ordering and threat-model recommendations are design guidance, not claims that every platform implements them identically.

---
**Completion gate:** do not sign off this lesson based only on the userspace model. A real platform validation needs firmware build identity, resource-table inspection, carveout/IOMMU evidence, mailbox/IRQ traces, remote crash/reboot tests, RPMsg stress and DSP-backed PCM playback/capture.
