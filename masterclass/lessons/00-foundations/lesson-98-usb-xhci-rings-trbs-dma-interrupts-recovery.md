# Lesson 98 — USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery

**Level:** Advanced → Staff Engineer / SoC Architect  
**Estimated study time:** 180–220 minutes  
**Source baseline:** Linux v7.4-rc6 (all implementation links are tag-pinned)  
**Prerequisite:** Lessons 14–20 and 95–97, especially DMA ownership, IRQ teardown and PCIe queue recovery.

> Scope boundary: this lesson focuses on the host-controller side of USB, especially xHCI. USB device/gadget controller behavior is contrasted where it changes ownership. It does not claim that every USB controller implements xHCI or that QEMU models a physical SoC controller.

## 1. Learning objectives

By the end, you should be able to:

1. Separate USB bus protocol, host-controller hardware, HCD and USB core responsibilities.
2. Explain xHCI command, transfer and event rings, TRBs, cycle bits and producer/consumer ownership.
3. Trace URB submission through endpoint queues to hardware and completion back to a USB driver.
4. Reason about DMA mapping, descriptor publication, event-ring consumption and memory barriers.
5. Explain MSI/MSI-X or legacy interrupt delivery, event-ring segmentation and interrupt moderation.
6. Distinguish endpoint halt recovery, transfer cancellation, controller halt/reset and device disconnect.
7. Design teardown that prevents late DMA, stale events, callbacks after free and runtime-PM races.
8. Validate behavior with source inspection, usbmon, tracepoints, dynamic debug, KUnit and hardware experiments.

## 2. Why this matters: documented history and engineering motivation

USB began as a host-centric peripheral bus. The host schedules bus transactions; a device does not independently arbitrate for the bus as a PCIe endpoint can. USB 2.0 host-controller implementations historically used UHCI/OHCI/EHCI-specific schedule structures. USB 3.x introduced a more capable controller programming model through xHCI, intended to cover USB 2 and SuperSpeed devices through a unified host-controller interface.

**Documented fact:** xHCI defines command, transfer and event rings and TRB formats in the xHCI specification. The Linux xHCI driver implements that programming model in `drivers/usb/host/xhci*`.

**Observed source behavior:** Linux separates the generic HCD interface and USB core from the xHCI implementation. USB class/function drivers submit URBs; they do not directly program xHCI ring pointers.

**Engineering interpretation:** This separation is not bureaucracy. It permits the same USB storage, audio, HID and networking drivers to operate over different host-controller implementations. It also concentrates controller-specific DMA, doorbell, event-ring and recovery rules in the HCD.

References:
- [USB host-side API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/usb.rst)
- [USB core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/core)
- [xHCI host driver, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/host)
- [USB gadget API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/gadget.rst)

## 3. System architecture and data flow

```text
USB function/class driver (storage, HID, audio, network)
        |
        | usb_submit_urb() / usb_kill_urb()
        v
USB core: device/interface/endpoint, bandwidth, PM, URB lifetime
        |
        v
usb_hcd / HCD operations
        |
        v
xHCI driver: endpoint rings, command ring, event rings
        |                         ^
        | DMA descriptors/TRBs    | DMA-written event TRBs
        v                         |
xHCI controller <---- doorbells / interrupter registers
        |
        v
USB link, hubs, devices
```

The host controller is a DMA-capable bus master. The CPU prepares transfer TRBs in memory, publishes them with correct ordering, and notifies hardware through a doorbell. Hardware fetches descriptors and performs USB transactions. It writes completion events into an event ring and raises an interrupt (or the driver polls/handles it according to controller and driver policy).

### Three ring families

| Ring | Producer | Consumer | Purpose |
|---|---|---|---|
| Command ring | Host driver | Controller | Configure slots/endpoints, address device, stop/reset endpoint |
| Transfer ring | Host driver | Controller | Endpoint transfer requests |
| Event ring | Controller | Host driver | Command completion, transfer completion, port status and other events |

Do not confuse a transfer ring with a completion queue owned by the USB function driver. The HCD translates between URB lifetime and controller-specific ring entries/events.

## 4. TRB and cycle-bit reasoning

A TRB is a controller-defined descriptor containing fields such as parameter/address, status/length and control/type/flags. Exact layout varies by TRB type.

A ring is a circular sequence of TRB slots. The producer tracks its enqueue position and cycle state. The consumer tracks its dequeue position and expected cycle state. Link TRBs connect segments and can toggle cycle state when wrapping, depending on ring type and rules.

**Core invariant:** A slot must not appear owned by the controller until all descriptor fields and referenced buffers are valid and visible. Likewise, the CPU must not consume an event until it has established that hardware has published it.

A cycle bit is not a generic lock. It is a protocol-level ownership/generation indicator for ring traversal. It does not by itself solve buffer lifetime, CPU concurrency or cache coherency.

### Producer-side conceptual sequence

1. Reserve ring capacity under the ring's synchronization.
2. Map or obtain DMA addresses for transfer buffers.
3. Fill TRB fields, including length, type, chain/IOC semantics and cycle state as required.
4. Ensure descriptor writes are ordered before publishing ownership/doorbell.
5. Ring the endpoint doorbell.
6. Retain request and mapping lifetime until completion or cancellation has been fully synchronized.

### Consumer-side conceptual sequence

1. Observe the event-ring TRB cycle state against the consumer's expected cycle.
2. Ensure device writes are visible under the DMA coherency contract.
3. Decode completion code, slot, endpoint and transfer-event pointer.
4. Resolve the event to the correct request/TD without using a stale pointer.
5. Unmap/synchronize buffers as required and complete the URB exactly once.
6. Advance event dequeue state and notify hardware when required.

The actual Linux implementation has more details: command/transfer descriptors can span multiple TRBs, events may refer to a TRB within a TD, and ring segment handling must obey xHCI rules. Never implement a toy ring and assume it is a drop-in xHCI implementation.

## 5. Linux call paths and APIs

Pinned implementation entry points:

- [USB core URB submission, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/core/urb.c)
- [HCD core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/core/hcd.c)
- [xHCI ring implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci-ring.c)
- [xHCI memory allocation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci-mem.c)
- [xHCI driver, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci.c)
- [xHCI header structures, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci.h)
- [DWC3 core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [USB audio driver, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/sound/usb)

### URB lifecycle

The client driver allocates an URB, sets its pipe/transfer buffer/length/completion callback and submits it. USB core validates device and endpoint state, maps or prepares transfer data through the HCD path, then calls the HCD's enqueue operation. xHCI builds the transfer descriptor and rings the endpoint doorbell.

On completion, xHCI processes the event TRB, finds the corresponding transfer descriptor/request, handles completion status and residual length, and returns completion through the HCD/USB core path. The completion callback runs in the context documented for the particular HCD/USB core path; client drivers must not assume it can sleep unless the API contract explicitly permits it.

Cancellation is not merely deleting a software list node. The driver must coordinate with controller state: stop/abort the relevant transfer or endpoint as required, process resulting events, and ensure DMA no longer references the buffer before unmapping/freeing it.

Useful APIs:
- `usb_alloc_urb()`, `usb_free_urb()`
- `usb_fill_bulk_urb()`, `usb_fill_int_urb()`, `usb_fill_iso_urb()`
- `usb_submit_urb()`, `usb_unlink_urb()`, `usb_kill_urb()`
- `usb_anchor_urb()`, `usb_kill_anchored_urbs()`
- `usb_set_interface()`, `usb_clear_halt()`

Check exact semantics in the pinned USB API docs and source; do not assume `usb_unlink_urb()` is synchronous or that a completion callback has already finished when it returns.

## 6. DMA and ordering: descriptor publication is not just writel()

The xHCI controller reads TRBs and transfer buffers using DMA addresses. The driver must respect the DMA API, not cast a CPU pointer to a bus address.

- Coherent ring memory simplifies CPU/device visibility but still requires ordering between descriptor contents and ownership/doorbell publication.
- Streaming transfer buffers require correct mapping direction and lifetime. IN means device-to-memory; OUT means memory-to-device from the USB device perspective.
- On non-coherent systems, cache maintenance/synchronization matters for streaming mappings.
- A memory barrier orders CPU-visible operations; it does not replace DMA mapping/cache synchronization.
- A doorbell MMIO write is not a universal substitute for the required DMA write barrier.

Read the DMA API rules alongside the xHCI implementation:
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [Memory barriers, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/wrappers/memory-barriers.rst)

**Failure-first question:** What if the TRB's cycle bit becomes visible before the DMA address and length fields? Hardware may fetch a partially initialized descriptor. The correct fix is to follow the ring's publication ordering and DMA API contract, not to add arbitrary delays.

## 7. Interrupts, event rings and moderation

xHCI supports interrupters and event-ring configuration. A controller may use MSI/MSI-X or platform interrupt wiring; actual topology depends on controller integration and firmware.

An event interrupt does not mean one interrupt per URB. Interrupt moderation and event batching can reduce interrupt rate while increasing completion latency. Multiple event rings/interrupters can distribute work, but require correct vector routing and event-ring ownership.

Investigate independently:
1. Did the controller write the event TRB?
2. Is the event cycle bit observed correctly?
3. Is the interrupter pending/status bit set?
4. Did the parent interrupt controller route the IRQ?
5. Did the ISR/thread drain the event ring?
6. Did the event resolve to the expected TD/URB?
7. Did USB core deliver completion to the client?

A missing callback can arise at any boundary. Reading only `/proc/interrupts` does not prove event-ring progress.

## 8. USB audio and isochronous traffic

USB Audio Class streams commonly use isochronous transfers. They are time-sensitive and do not use the same retry expectations as bulk transfers. Periodic scheduling, packet sizes, interval, service opportunities, feedback and clock domains matter.

The USB audio driver translates ALSA PCM operations into USB transfers. A failure can present as:
- ALSA XRUN;
- packet-length/residual anomalies;
- feedback-rate drift;
- periodic scheduling/bandwidth rejection;
- missed service intervals;
- disconnect/reset during an active stream.

Do not label every audible click as “USB noise.” Correlate PCM period timing, URB submission/completion, packet status/actual length, host-controller event timing and codec/DSP clock state. For a SoC, also inspect interconnect bandwidth, memory contention, runtime PM and firmware IPC if the audio path crosses DSP or shared memory.

Pinned source:
- [USB Audio Class driver, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/sound/usb)
- [ALSA PCM documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/sound/kernel-api/writing-an-alsa-driver.rst)

## 9. Host controller versus gadget/device controller

| Concern | Host controller (xHCI) | Device/gadget controller |
|---|---|---|
| Bus scheduling | Host schedules transfers | Responds to host-scheduled traffic |
| Linux framework | HCD + USB core | UDC + gadget framework |
| Queue direction | Host submits commands/transfers | Gadget queues endpoint requests |
| Typical SoC IP | xHCI, DWC3 host mode | DWC3 device mode, other UDCs |
| Role change | Host/device role switch changes ownership | Must stop gadget endpoints and transition safely |

DWC3 is dual-role capable on many integrations, but exact role-switch implementation and resource sequencing are platform-specific. A role switch is a state transition, not just a mode bit: old endpoints, requests, interrupts, DMA and PHY state must be quiesced before new-role operation.

References:
- [USB role-switch framework, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/roles)
- [DWC3 source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [USB gadget API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/gadget.rst)

## 10. Failure-first engineering challenges

### A. Unlink races with event completion

The event may already be in the event ring while cancellation begins. A completion path and cancellation path can race to retire the same TD. Use the HCD's established synchronization and state machine; never free a TD merely because software marked it cancelled.

### B. Controller reset while DMA is outstanding

A software timeout does not prove the controller stopped bus mastering. Before ring memory or transfer buffers are reused/freed, follow controller halt/reset and platform-specific quiescence guarantees. If reset itself fails, the safe recovery may be to quarantine resources rather than free memory still reachable by hardware.

### C. Runtime suspend during active traffic

The runtime-PM usage count and HCD/controller state must prevent clocks or power domains from disappearing while transfers/events remain active. Wakeup-capable suspend is not identical to runtime idle. Test autosuspend under sustained URB churn and remote wakeup.

### D. Event-ring wrap and stale event

A stale cycle bit, wrong segment dequeue pointer or incorrect cycle toggle can make the CPU see an old event as new or miss a valid one. Instrument producer/consumer positions, cycle states and interrupter state; avoid logging every TRB in a timing-sensitive production path.

### E. Disconnect while completion callback resubmits

A client completion callback may resubmit work. Disconnect/remove must block new submissions, kill anchored URBs, synchronize callbacks/work and only then free private state. An anchor is useful bookkeeping, not a substitute for an explicit device state and lifetime model.

### F. Role switch while gadget endpoints are queued

The old role must stop new requests, terminate active DMA, drain callbacks and coordinate PHY/clock/reset changes. A role-switch notifier does not automatically prove that hardware has quiesced.

## 11. Alternative designs and trade-offs

| Design | Strength | Cost / risk |
|---|---|---|
| One event ring/interrupter | Simple ownership and debug | IRQ concentration, limited parallelism |
| Multiple interrupters/event rings | Parallel event processing and affinity | More memory, vector limits, routing complexity |
| Aggressive interrupt moderation | Lower CPU/IRQ overhead | Higher tail latency; audio/interactive impact |
| Low moderation | Lower completion latency | Higher interrupt rate and power |
| Bulk transfer | Retry/error recovery suited to reliable data | No fixed latency guarantee |
| Isochronous transfer | Time-bounded periodic service | Missed packet is generally not retried like bulk |
| Reset whole controller | Clears broad controller state | Disrupts unrelated ports/devices; expensive recovery |
| Stop/reset endpoint | Narrower fault containment | Requires endpoint/TD state to be understood |

A globally locked ring may look simpler but can serialize unrelated endpoints and increase interrupt latency. Per-ring or per-endpoint synchronization improves concurrency but makes reset, cancellation and shared controller state more subtle. Upstream designs favor a controller-specific state machine because hardware ownership and ordering cannot be safely reduced to a generic queue abstraction.

## 12. Source archaeology method

For the pinned tree, inspect history before proposing changes:

```sh
git checkout v7.4-rc6
git log --oneline -- drivers/usb/host/xhci-ring.c
git log --oneline -- drivers/usb/host/xhci.c
git blame -L 1,180 drivers/usb/host/xhci-ring.c
git log --oneline -- drivers/usb/core/urb.c
git log --oneline -- Documentation/driver-api/usb/usb.rst
```

For each relevant change, record:
- commit and diff;
- stated problem in commit message/review;
- observed before/after source behavior;
- whether it is merged, released or proposed;
- regression test and hardware evidence.

Do not infer why a proprietary SoC wired its PHY, reset or interconnect in a particular way without public documentation.

## 13. Runnable labs

All labs below are instructions and expected observations. **They were not executed in this authoring run.**

### Lab A — Inventory USB topology and drivers

```sh
lsusb -t
lsusb
lsusb -v -d <VID:PID>
for d in /sys/bus/usb/devices/*; do
  [ -e "$d" ] || continue
  printf '%s ' "$d"
  cat "$d/speed" 2>/dev/null || true
done
```

Expected: topology, interface/endpoint descriptors and negotiated speed where exposed. The exact devices depend on the host.

### Lab B — Observe URBs without changing device state

```sh
sudo mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
sudo modprobe usbmon
ls /sys/kernel/debug/usb/usbmon
sudo cat /sys/kernel/debug/usb/usbmon/0u
```

Expected: usbmon text records if usbmon/debugfs are enabled and traffic exists. Do not capture sensitive USB payloads on a production system. usbmon is not a direct view of every xHCI register or TRB.

### Lab C — Inspect source call paths

```sh
git checkout v7.4-rc6
git grep -n 'usb_submit_urb' drivers/usb/core
git grep -n 'urb_enqueue' drivers/usb/core
git grep -n 'xhci_urb_enqueue\|xhci_handle_event' drivers/usb/host
git grep -n 'xhci_ring_cmd_db\|xhci_ring_ep_doorbell' drivers/usb/host
git grep -n 'xhci_handle_event' drivers/usb/host/xhci-ring.c
```

Expected: source locations for generic submission, HCD enqueue, xHCI transfer setup, doorbell and event processing. Names and exact call graph should be confirmed in the checked-out tag.

### Lab D — Correlate audio behavior

1. Capture an audio stream through a known USB Audio device.
2. Record ALSA hw_params/period settings and actual stream format.
3. Capture usbmon records for the relevant bus/device.
4. Correlate URB interval, packet lengths/status and ALSA XRUN timestamps.
5. Repeat under CPU and memory pressure; do not change controller reset or power settings in the first experiment.

Expected: a timeline suitable for determining whether packet completion gaps correlate with application/ALSA scheduling or USB transfer behavior. No universal packet cadence is asserted.

## 14. Debugging playbooks

### Device enumerates but bulk I/O stalls
- Confirm endpoint address/type/max packet size and alternate setting.
- Check URB status, actual_length and completion frequency.
- Inspect endpoint halt/stall and clear-halt recovery.
- Check xHCI transfer event completion codes and controller health.
- Check disconnect/reset and runtime-PM transitions.

### SuperSpeed device falls back to high-speed
- Check negotiated speed and topology through `lsusb -t`.
- Inspect hub, cable, PHY, reference clock and link training evidence.
- Compare cold boot versus warm reconnect.
- Do not attribute fallback to xHCI ring logic without link evidence.

### Audio XRUNs under load
- Correlate ALSA period deadlines, URB completion timestamps and packet status.
- Inspect isochronous interval, packet size, feedback and bandwidth allocation.
- Check IRQ moderation, CPU affinity, memory/interconnect contention and runtime PM.
- Distinguish host scheduling delay from codec/DSP clock drift.

### Disconnect causes use-after-free
- Identify all URBs, anchors, work items, timers and callbacks.
- Block new submissions before cancellation.
- Synchronize completions and deferred work.
- Ensure controller DMA is quiesced before freeing ring/request memory.
- Test repeated disconnect/reconnect and reset while I/O is active.

## 15. Validation strategy and observability limits

Use the lightest tool that can answer the question:

- usbmon: USB transaction/URB-level observation, not raw xHCI register truth.
- tracepoints/ftrace: function and latency correlation; instrumentation can perturb timing.
- dynamic debug: targeted HCD/controller logs.
- `/proc/interrupts`: IRQ counts, not proof that the correct event was consumed.
- KASAN: memory lifetime bugs; KCSAN: data races; lockdep: lock-order issues.
- DMA API debugging: mapping misuse; it does not prove a device stopped issuing transactions.
- KUnit: ring arithmetic, state transitions and error-unwind helpers when isolated.
- kselftest/integration: bind/unbind, suspend/resume, disconnect/reconnect and userspace-visible behavior.
- hardware: PHY/link, electrical compliance, controller reset, role switch, wakeup and actual DMA behavior.

Suggested fault-injection matrix:
1. Fail URB allocation at each point.
2. Fail DMA mapping for one segment.
3. Delay or suppress completion.
4. Force endpoint stall and clear-halt.
5. Disconnect during active bulk and isochronous transfers.
6. Trigger runtime suspend/resume while idle and under queue churn.
7. Exercise controller reset while requests are outstanding.
8. Exercise role switch with active gadget requests.
9. Exhaust MSI vectors or force interrupt fallback where supported.
10. Stress event-ring wrap and high completion rate.

Do not claim these tests passed unless run on a matching source/configuration and hardware/emulator that actually models the target behavior.

## 16. Exercises

### Beginner
1. Draw the USB class driver → USB core → HCD → xHCI → device path.
2. Explain the producer and consumer of each xHCI ring.
3. Explain why the cycle bit is not a lock.
4. Compare bulk, interrupt and isochronous transfer semantics.

### Intermediate
1. Trace `usb_submit_urb()` to the xHCI enqueue path in v7.4-rc6.
2. Explain how a transfer event is associated with a TD/URB.
3. Describe the DMA direction for USB IN and OUT transfers.
4. Explain why an URB unlink cannot immediately free its transfer buffer.

### Advanced / Staff
1. Design a reset protocol that prevents DMA into freed ring segments if controller halt times out.
2. Analyze a race where event completion and unlink both attempt to retire the same TD.
3. Design event-ring/interrupter affinity for a multi-queue controller; quantify latency, IRQ cost and memory trade-offs.
4. Debug an ALSA USB-audio XRUN with packet status normal but late completions.
5. Design a DWC3 role-switch state machine with runtime PM, PHY and gadget/host request lifetime.
6. Propose KUnit helpers and hardware tests that distinguish descriptor ordering failure from cache-coherency failure.

## 17. References (pinned)

- [USB driver API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/usb.rst)
- [USB core URB implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/core/urb.c)
- [HCD core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/core/hcd.c)
- [xHCI ring implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci-ring.c)
- [xHCI memory implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci-mem.c)
- [xHCI controller implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/host/xhci.c)
- [DWC3 controller, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [Memory barriers, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/wrappers/memory-barriers.rst)
- [USB audio source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/sound/usb)

**Completion criterion:** From source, explain the full URB-to-TRB-to-event path; demonstrate descriptor and buffer ownership; show why cancellation, controller reset and disconnect are separate lifetime transitions; and provide evidence that DMA has stopped before ring or request memory is freed.
