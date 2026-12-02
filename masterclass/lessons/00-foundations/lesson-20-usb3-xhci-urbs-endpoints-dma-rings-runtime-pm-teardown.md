# Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown

**Track:** peripheral buses, high-speed I/O and driver lifecycle  
**Stage:** 6/7/10  
**Source baseline:** Linux **v7.4-rc5** unless a commit is explicitly named  
**Suggested duration:** 90–120 minutes  
**Prerequisites:** Lessons 08, 14, 16, 17, 18 and 19

## Learning objectives

By the end of this lesson, you should be able to:

1. Explain the USB host/hub/device topology and the configuration/interface/alternate-setting/endpoint hierarchy.
2. Distinguish control, bulk, interrupt and isochronous transfers and choose the right transfer type for a workload.
3. Trace USB enumeration from a port-status change through address assignment, descriptor reads, configuration selection and interface-driver binding.
4. Explain why USB drivers bind to **interfaces**, not generally to the whole physical USB device.
5. Trace **usb_submit_urb()** through usbcore, HCD DMA mapping, **xhci_urb_enqueue()**, transfer-ring TRBs, the xHCI doorbell and event-ring completion.
6. Explain xHCI command, transfer and event rings, Link TRBs, cycle bits, interrupters and the DMA ordering contract.
7. Allocate, anchor, submit, cancel and free URBs without use-after-free or callback races.
8. Distinguish asynchronous unlink, synchronous kill and poison semantics.
9. Integrate USB isochronous transfers with an ALSA/ASoC audio pipeline and diagnose missed service intervals.
10. Coordinate runtime PM, suspend/resume, disconnect, endpoint recovery and host-controller teardown.

## 1. Why USB has this architecture

USB is host-controlled. The host schedules bus transactions; hubs form a tree below the host; devices expose configurations, interfaces and endpoints. This is different from buses where an endpoint can independently initiate arbitrary bus transactions.

The Linux USB documentation records that host-side USB support began in the early Linux 2.2 series and grew to support multiple host-controller implementations. The host-side API separates:
- **usbcore**, which owns enumeration, descriptors, configurations, interface binding, URB lifetime and generic transfer APIs;
- **host-controller drivers (HCDs)**, which own hardware registers, DMA rings, interrupts and controller-specific recovery;
- **USB interface drivers**, which implement device/class functionality through usbcore rather than touching HCD registers.

That separation is the key portability contract: a USB class or vendor driver should normally work across xHCI and other HCD implementations without knowing how a particular controller represents its rings.

Source: [Linux USB Host-Side API — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/usb/usb.rst).

## 2. USB topology and descriptors

~~~text
SoC / PCI host controller
        |
       HCD
        |
   Root hub / port
        |
      Hub
    /  |   \
 Device A  Device B
   |          |
Configuration 1
   |
 Interface 0 (alternate setting 0/1)
   |
 Endpoints: EP0 control, EP1 bulk IN, EP2 bulk OUT, EP3 interrupt IN
~~~

The descriptor hierarchy is:

- **Device descriptor:** USB version, VID/PID, class information, endpoint-zero packet size and descriptor counts.
- **Configuration descriptor:** power attributes and the set of interfaces available in that configuration.
- **Interface descriptor:** one function of the device, with class/subclass/protocol and alternate settings.
- **Alternate setting:** another endpoint/format/bandwidth arrangement for the same interface. USB Audio uses this heavily when selecting a streaming format.
- **Endpoint descriptor:** endpoint number, direction, transfer type, maximum packet size and interval.
- **BOS / SuperSpeed companion descriptors:** additional device and endpoint capability information for newer USB generations.

A USB function driver normally binds to a **usb_interface**. A composite device can expose multiple interfaces, and different interface drivers can bind to different functions of the same physical device. Endpoint zero is the default control endpoint used for Chapter 9 requests and remains special throughout the device lifetime.

Do not confuse:
- endpoint number with Linux IRQ number;
- USB device address with a PCI BDF;
- interface number with endpoint number;
- USB endpoint direction with CPU pointer direction;
- a USB transfer descriptor (TD) with one URB. One URB can be represented by multiple xHCI TRBs/TDs.

Reference: [USB Chapter 9 definitions — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/uapi/linux/usb/ch9.h).

## 3. USB 2.x and USB 3.x in a host controller

USB 2.0 high-speed is 480 Mbit/s. SuperSpeed Gen 1 is 5 Gbit/s; SuperSpeedPlus Gen 2 is 10 Gbit/s, and USB 3.2 Gen 2x2 can use two lanes for up to 20 Gbit/s. These are signalling rates, not application payload throughput. Protocol overhead, packet sizes, scheduling, hubs, host-controller implementation and device firmware all matter.

An xHCI controller supports USB 2 and SuperSpeed ports. Linux commonly represents the USB 2 and USB 3 root hubs as a primary HCD and a shared HCD. The xHCI core must initialize and run both HCD views. In v7.4-rc5, the PCI xHCI path creates the shared HCD when the controller has SuperSpeed ports; xHCI start/reinitialization runs the primary and shared HCDs.

This is not two independent physical controllers. It is one xHCI controller exposed through two USB root-hub views for the different protocol port groups.

Source:
- [xHCI PCI probe/remove and PM — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-pci.c#L717)
- [xHCI run/stop — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci.c#L627)

## 4. Enumeration and interface-driver binding

A simplified path for a newly connected device is:

~~~text
Port status change
  -> HCD reports root-hub status
  -> hub event work runs
  -> hub port reset / link and speed checks
  -> hub_port_init()
       -> address-zero control transfers
       -> read device descriptor
       -> assign USB address
       -> read configuration descriptors
  -> usb_new_device()
       -> usb_enumerate_device()
       -> choose/set configuration
       -> register interface devices
  -> USB bus matching against usb_device_id tables
  -> interface driver's probe()
~~~

In the v7.4-rc5 source:
- **hub_port_init()** handles reset/address/initial descriptor work in drivers/usb/core/hub.c.
- **usb_new_device()** completes device enumeration and registration.
- **usb_set_configuration()** activates the selected configuration and creates the interface view that can bind to interface drivers.

A probe can fail or defer for device-specific reasons. A USB driver should validate the active alternate setting and endpoint descriptors before allocating requests. It must not assume endpoint numbers, maximum packet sizes or intervals from a product name.

Source:
- [hub_port_init() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hub.c#L4920)
- [usb_new_device() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hub.c#L2657)
- [USB host-side API — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/usb/usb.rst)

## 5. The four USB transfer types

| Transfer | Scheduling / behavior | Typical use | Driver concern |
|---|---|---|---|
| Control | Setup, optional data, status stages; host-managed | Enumeration, class/vendor commands | Correct setup packet, timeout and status stage |
| Bulk | Uses available bus time; retries/error detection | Storage, firmware download, large data | Throughput, queue depth, short packets and backpressure |
| Interrupt | Periodic service opportunity; bounded latency, not a CPU interrupt per USB packet | HID input, status endpoints | Interval, polling rate, endpoint bandwidth |
| Isochronous | Periodic service with bounded latency; delivery is time-sensitive and not retried like bulk | USB Audio/Video | Per-packet status, scheduling, jitter and lost periods |

An interrupt endpoint is still a USB endpoint serviced by the host controller. It does not mean the USB device directly asserts a CPU interrupt. The xHCI controller generates an event/interrupt for the host when work or port state needs service.

Isochronous transfers are especially important for audio. A packet can fail without the whole URB being a single all-or-nothing transaction. Inspect each **iso_frame_desc[i].status** and **actual_length**, along with URB-level status and error count.

## 6. URB lifecycle: the central host-side API

A USB Request Block (URB) describes an asynchronous transfer. It carries the device/pipe, buffer and length, transfer flags, completion callback/context, status, actual length and optional isochronous packet descriptors.

Typical bulk-IN outline:

~~~c
urb = usb_alloc_urb(0, GFP_KERNEL);
if (!urb)
        return -ENOMEM;

buf = usb_alloc_coherent(udev, buf_len, GFP_KERNEL, &dma);
if (!buf) {
        usb_free_urb(urb);
        return -ENOMEM;
}

usb_fill_bulk_urb(urb, udev, usb_rcvbulkpipe(udev, ep_in),
                  buf, buf_len, complete, priv);
urb->transfer_dma = dma;
urb->transfer_flags |= URB_NO_TRANSFER_DMA_MAP;

usb_anchor_urb(urb, &priv->submitted);
ret = usb_submit_urb(urb, GFP_KERNEL);
if (ret) {
        usb_unanchor_urb(urb);
        /* release the buffer and URB on the error path */
}
~~~

This is a pattern, not a complete driver. The endpoint address must come from the active interface descriptor. The buffer/URB/context must remain valid until completion has finished. The matching coherent-buffer release is **usb_free_coherent()** with the same device, size and DMA handle.

For ordinary kmalloc/vmalloc-backed buffers, usbcore/HCD mapping is normally handled through the HCD DMA mapping path. If the driver supplies an already DMA-mapped buffer, it must set the appropriate DMA fields/flags and obey the USB API contract. Do not manually derive a DMA address from a CPU pointer.

### Submission and completion

1. Driver prepares an idle URB and submits it.
2. **usb_submit_urb()** validates the pipe/endpoint/device state and enters the HCD path.
3. HCD maps the transfer buffer if needed and calls its **urb_enqueue()** operation.
4. xHCI creates private TD state, adds TRBs to the endpoint transfer ring and rings the endpoint doorbell.
5. The controller consumes TRBs and later writes a Transfer Event TRB to an event ring.
6. xHCI handles the event, resolves the TD/URB, calculates transfer status/actual length and gives the URB back through usbcore.
7. usbcore invokes the driver's completion callback. The callback must not sleep.

The return value of **usb_submit_urb()** reports whether the request was accepted for queueing. After a successful submission, the driver must not treat **urb->status** as a live polling variable; inspect it in completion.

**mem_flags** describes the allocation context used by the submission path:
- use **GFP_KERNEL** from a sleepable process context;
- use **GFP_ATOMIC** when submitting from a completion/atomic context;
- do not call a sleepable API from a hard IRQ or while holding a spinlock.

Sources:
- [usb_submit_urb() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c#L375)
- [HCD DMA mapping — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hcd.c#L1386)
- [HCD giveback — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hcd.c#L1731)
- [struct urb and helper APIs — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/usb.h#L1638)

## 7. xHCI architecture: command, transfer and event rings

~~~text
USB interface driver
  -> usb_submit_urb()
  -> usbcore / HCD
  -> xhci_urb_enqueue()
  -> endpoint Transfer Ring (TRBs)
  -> endpoint doorbell
  -> xHC consumes TRBs and performs USB transactions
  -> Event Ring receives Transfer Event TRB
  -> MSI/MSI-X or controller interrupt
  -> xhci_irq() / event-ring processing
  -> handle_tx_event()
  -> usb_hcd_giveback_urb()
  -> driver's completion callback
~~~

xHCI uses several distinct ring types:

- **Command ring:** host commands such as Enable Slot, Address Device, Configure Endpoint, Stop Endpoint and Reset Endpoint.
- **Transfer ring:** per-endpoint request work, represented by Transfer Request Blocks (TRBs). A TD can consist of multiple TRBs.
- **Event ring:** controller-to-host events such as command completion, transfer completion and port-status change.
- **Link TRB:** connects ring segments and carries the cycle-state transition at wrap.

A TRB is 16 bytes in the xHCI data structures. The cycle bit distinguishes entries from the current producer/consumer lap from stale entries left by a previous lap. A ring consumer must not treat an entry as new merely because its memory contains nonzero data.

The producer publishes a TRB only after its fields are written. In v7.4-rc5 **xhci_queue_trb()** uses a write memory barrier before publishing the final control/ownership field. This is the same class of hardware-ordering problem studied in Lesson 14: descriptor contents must be visible before ownership is handed to the device.

The event-ring consumer checks the cycle state before accepting an event, processes owned events, advances the dequeue pointer and updates the event-ring dequeue pointer register. Interrupt moderation and multiple interrupters affect latency/CPU load, but do not change the ownership contract.

Sources:
- [xHCI ring allocation — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-mem.c#L372)
- [Event ownership and dispatch — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c#L143)
- [Transfer event handler — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c#L2704)
- [Event TRB dispatch — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c#L3045)
- [TRB publication barrier — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c#L3306)
- [xHCI IRQ entry — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c#L3236)

## 8. DMA and cache ownership

The HCD owns the hardware DMA descriptors/rings. The USB function driver owns its URB, transfer buffer and callback context. Those are separate lifetimes.

For a USB bulk or isochronous payload:
- USB **IN** means the device sends data to host memory, so the DMA direction is from the device's point of view **DMA_FROM_DEVICE**.
- USB **OUT** means host memory is sent to the device, so the DMA direction is **DMA_TO_DEVICE**.
- If usbcore/HCD maps the URB buffer, let that path manage the mapping.
- If the driver uses **usb_alloc_coherent()**, preserve the DMA handle and set the URB fields/flags correctly.
- Never free the transfer buffer while an URB or completion callback can still reference it.

The xHCI ring memory is controller-visible memory. The HCD uses the DMA API for ring segments and contexts. A CPU virtual address is not a TRB DMA address. The ring's DMA address is what the controller consumes.

On non-coherent systems, the DMA API handles cache maintenance for mapped buffers. Coherent descriptor allocation does not remove the need for ordering barriers when ownership bits or doorbells are published.

## 9. Cancel, kill, poison and anchor semantics

| API | Meaning | Key rule |
|---|---|---|
| **usb_unlink_urb()** | Asynchronous cancellation request | It can return **-EINPROGRESS**; completion still arrives later |
| **usb_kill_urb()** | Synchronously cancel and wait for completion callback to finish | May sleep; not for hard IRQ/atomic context |
| **usb_poison_urb()** | Kill and reject future submissions until unpoisoned | Useful during teardown/reconfiguration |
| **usb_anchor_urb()** | Track a set of in-flight URBs | Anchor holds a reference |
| **usb_kill_anchored_urbs()** | Kill and drain anchored requests | Use after stopping new submissions |
| **usb_poison_anchored_urbs()** | Drain and poison anchored requests | Future submit attempts fail until unpoisoned |

Important details from the current source documentation:
- **usb_unlink_urb()** is asynchronous. The HCD may invoke completion during unlink, so do not hold a lock needed by the completion callback while calling it.
- **usb_kill_urb()** waits until the callback has completed and temporarily rejects resubmission while it is killing the URB.
- **usb_poison_urb()** keeps the URB unusable until **usb_unpoison_urb()**.
- Anchors hold references and are intended to make groups of requests trackable without a separate driver list.

Sources:
- [usb_unlink_urb() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c#L672)
- [usb_kill_urb() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c#L711)
- [usb_poison_urb() — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c#L758)
- [Anchored URB drain/poison — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c#L820)

## 10. Disconnect and lifetime: the hard part

A robust disconnect path must prevent new I/O, stop completion-time resubmission, drain every submitted URB, and only then release buffers/context.

A practical sequence is:

1. Mark the interface instance as disconnecting under the driver's state synchronization.
2. Stop new userspace/subsystem operations and prevent completion callbacks from resubmitting.
3. Kill or poison the anchored URBs from a sleepable context.
4. Wait for callbacks/work items and any separate firmware/DMA producer to stop.
5. Clear interface data and release coherent buffers, URBs, references and private state.
6. Do not access the interface/device after the disconnect lifetime ends.

A completion callback must:
- inspect **urb->status** and **actual_length**;
- handle **-ENOENT**, **-ECONNRESET** and **-ESHUTDOWN** as cancellation/shutdown paths rather than blindly resubmitting;
- avoid sleeping;
- avoid dereferencing a context that disconnect can free;
- use **GFP_ATOMIC** if it resubmits from completion;
- coordinate the resubmit gate with disconnect so a submit cannot occur after the final anchor drain.

Do not assume that **usb_kill_anchored_urbs()** alone fixes a driver race if the completion callback can create a new URB or re-anchor after the drain. The driver's disconnected flag, callback synchronization and resubmit admission must form one coherent protocol.

A disconnect is not the same as a normal completion. It may race with endpoint halt recovery, a control request during probe, runtime suspend, hub work and HCD command timeouts.

## 11. Runtime PM, system sleep and wakeup

USB runtime PM is coordinated by usbcore and the device model. Interface drivers that need the device active around an operation should use the USB autosuspend usage helpers from sleepable context, for example **usb_autopm_get_interface()** and the matching **usb_autopm_put_interface()**.

Do not:
- call the sleepable autosuspend get helper from a completion callback or hard IRQ;
- leave the usage reference held after an operation completes;
- assume runtime active means the PHY/link is in U0 at every instant;
- confuse USB link U1/U2/U3 states with Linux runtime-PM or system-sleep states.

System suspend may preserve device state, reset/re-enumerate a device, or lose host-controller context depending on the platform and power event. xHCI PCI suspend/resume must account for controller power loss and reinitialization. The shared HCD views must be resumed consistently.

For USB Audio, the driver must stop or suspend isochronous traffic in the correct order with ALSA/ASoC, keep period buffers alive until URBs are returned, and avoid treating a missed isochronous packet as a bulk-style retry. A resume may require endpoint/alternate-setting reconfiguration and a new stream start.

Source:
- [USB autosuspend API declarations — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/usb.h#L811)
- [USB runtime-PM implementation — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/driver.c#L1792)
- [xHCI PCI suspend/resume — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-pci.c#L822)

## 12. USB Audio / DSP integration example

For a USB Audio isochronous IN stream:
- The active alternate setting defines the isochronous endpoint and packet geometry.
- The driver submits multiple URBs to keep future service intervals queued while earlier URBs complete.
- Each URB contains multiple isochronous packet descriptors.
- Completion inspects per-packet status/actual length and passes completed samples to the audio pipeline.
- Buffer ownership must be handed between HCD and CPU according to the DMA mapping contract.
- The ALSA period cadence, USB service interval and packet aggregation must be related carefully; a USB microframe is not automatically an ALSA period.
- On stop/disconnect, stop new submissions, drain URBs, synchronize deferred processing and only then free PCM/URB buffers.

Example timing calculation (illustrative only): 48 kHz, stereo, 32-bit containers is 384,000 bytes/s. A 4 KiB period represents about 10.67 ms of audio. That period duration does **not** imply one 4 KiB USB packet; a high-speed or SuperSpeed isochronous endpoint normally transports smaller scheduled packets and the driver aggregates them into software periods.

For DSP offload, include mailbox/RPMsg firmware stop/acknowledgement in the teardown graph. USB disconnect does not prove a DSP has stopped reading shared buffers.

## 13. Debugging workflow

| Symptom | First checks | Likely classes of failure |
|---|---|---|
| Device not enumerated | **dmesg**, **lsusb -t**, hub port status, speed, reset and descriptor reads | PHY/port power, signal integrity, reset timing, Chapter 9 response |
| Probe succeeds, first URB fails | Endpoint descriptor, active alternate setting, pipe direction, **urb->status** | Wrong endpoint, stale altsetting, stall, bandwidth/packet geometry |
| Bulk transfer stalls | usbmon S/C/E records, URB length/short packet, endpoint halt | Device firmware, short packet handling, endpoint STALL, timeout |
| Audio crackles/XRUN | isoch per-packet status, interval, queued URBs, completion latency, ALSA period trace | Missed service interval, under-queued URBs, packet errors, PM race |
| Disconnect hangs in **usb_kill_urb()** | task stack, xHCI command timeout, endpoint state, usbmon and xHCI trace events | HCD command timeout, stranded TD, completion not returned |
| Works after cold boot, fails after S4 | xHCI resume path, endpoint bandwidth accounting, port/link flags | Stale host-controller software state, lost power/context |
| Only fails on one SoC | PHY/clock/reset/power sequencing, DWC3/xHCI quirks, IOMMU and DMA constraints | Controller integration or silicon-specific erratum |

Useful commands (read-only unless noted):

~~~sh
lsusb -t
lsusb -v -d VVVV:PPPP
dmesg -w
cat /sys/kernel/debug/usb/usbmon/0u
grep -i xhci /proc/interrupts
find /sys/kernel/tracing/events -maxdepth 2 -iname '*xhci*'
~~~

**usbmon** and tracefs may be unavailable until the relevant kernel configuration/modules and debugfs/tracefs mounts are present. Capturing traffic can expose device data; handle traces appropriately.

For driver tracing, correlate:
- USB bus/device/interface and endpoint address;
- URB submit/completion/unlink timestamps;
- xHCI slot/endpoint/TRB DMA address and cycle state;
- IRQ/event-ring progress;
- runtime-PM transitions;
- disconnect, reset and re-enumeration;
- ALSA period/XRUN or firmware IPC events.

## 14. Source archaeology: recent USB fixes in the v7.4-rc5 baseline

These are **merged mainline changes already present in the selected source baseline**, not new merges after the 2026-12-02 00:14 IST upstream checkpoint.

### A. Give back stranded TDs and clean EP0 after disconnect

[Commit 6895dbdc19d9](https://github.com/torvalds/linux/commit/6895dbdc19d927a2872bd4f111e1911874d5dce4) fixes a v7.3 regression. Some HID devices briefly disconnect during enumeration while the USB core is still probing another interface. The same usb_device/xHCI virtual device/EP0 can be resuscitated rather than fully destroyed.

- **Old behavior:** xHCI avoided endpoint recovery after root-port disconnect and assumed all URBs/endpoints would be dropped. Halted TDs could remain unreturned; interface probe waited through repeated control-transfer timeouts.
- **New behavior:** cancel/give back TDs on disconnected endpoints, clean EP0 so it can be reused after a brief disconnect, and reject new URBs on endpoints marked for drop.
- **Call path:** transfer-event handling → halted-endpoint recovery → cancelled-TD processing/giveback → usbcore completion; new submissions are rejected in **xhci_urb_enqueue()**.
- **Impact:** root-port hotplug/re-enumeration, HID probe and endpoint lifetime. The commit carries stable tags.
- **Risk/validation:** test short disconnect during multi-interface enumeration, direct root-port and external-hub paths, EP0 reuse, re-enumeration and repeated bind/unbind. The commit message includes a PFU HHKB keyboard reproducer and maintainer/tester reports; this repository did not run that hardware test.

### B. Keep port state flags correct when the hub polls

[Commit bb261776d1a2](https://github.com/torvalds/linux/commit/bb261776d1a29768b8fd84eb4f42d99dafa29c93).

- **Old behavior:** xHCI updated **link_inactive**/**connected** mainly from port-change events. If multiple port changes happened before the hub cleared old change bits, the hub could learn the current state by polling while xHCI's internal flags remained stale.
- **New behavior:** **xhci_get_port_status()** also updates those flags from the current PORTSC state when polled.
- **Call path:** **xhci_hub_control()** → **xhci_get_port_status()** → update internal port flags.
- **Impact:** prevents a later STALL from being treated as a stale disconnected/inactive port and incorrectly setting **EP_DROP_PENDING**.
- **Backport/risk/validation:** keep the PORTSC reset guard and controller semantics together; test event-driven and poll-only status updates, reset completion, reconnect and a subsequent endpoint STALL.

### C. Fix endpoint accounting on allocation failure

[Commit 3149e8b3237f](https://github.com/torvalds/linux/commit/3149e8b3237f58d4dd440fc64c45c93404c4b064).

- **Old behavior:** for controllers with **XHCI_EP_LIMIT_QUIRK**, the default control endpoint was counted before virtual-device allocation. If allocation failed, Disable Slot cleanup had no installed virtual device from which to release the reservation.
- **New behavior:** undo the endpoint reservation under the xHCI lock on the allocation-failure path.
- **Call path:** **xhci_alloc_dev()** → endpoint reservation → **xhci_alloc_virt_device()** failure → decrement accounting → Disable Slot.
- **Impact:** repeated enumeration/allocation failures no longer leak the software endpoint budget.
- **Validation:** inject virtual-device allocation failures on a controller with the quirk and verify endpoint budget returns to baseline.

### D. Clear stale periodic bandwidth state after S4

[Commit d1ec1859f3b8](https://github.com/torvalds/linux/commit/d1ec1859f3b8641e3e5c5953cc7dd8e63b54339f).

- **Old behavior:** optimized hibernation resume recreated virtual devices/TT data but retained root-hub bandwidth tables, leaving stale periodic endpoint accounting.
- **New behavior:** **xhci_rh_bw_cleanup()** clears root-hub/TT interval bandwidth data and resume resets active endpoint accounting.
- **Impact:** USB interrupt/isochronous endpoint admission and bandwidth calculations after S4.
- **Validation:** compare periodic endpoint allocation before and after repeated S4 cycles, including hubs/TTs and isochronous audio.

### E. DWC3 Xilinx ZynqMP teardown ordering

[Commit 6c6508e742b4](https://github.com/torvalds/linux/commit/6c6508e742b47539224eb18cb23f7ed5d401dcb6).

- **Old behavior:** probe could leave the PHY powered and resets deasserted if a later stage failed; devres-only cleanup would run after clocks were disabled, and shutdown does not call **devres_release_all()**.
- **New behavior:** register cleanup with **devm_add_action_or_reset()** and explicitly release it before clock gating on error/remove/shutdown. The reset action is guarded by the PHY condition so a missing PHY does not assert resets that were never acquired/asserted.
- **Impact:** SoC DWC3 lifecycle and power sequencing, especially ZynqMP.
- **Validation:** inject failure after PHY/reset initialization, then remove and shutdown with clocks available during reset assertion. No ZynqMP hardware test was performed here.

The USB/Thunderbolt fixes pull [f11fe7603df0](https://github.com/torvalds/linux/commit/f11fe7603df07fbb9fa02b0d385c1696c87a6dab) brought these and other fixes into the v7.4 development line. Greg Kroah-Hartman's pull message notes that many small fixes were found with Anthropic scans; this is evidence of AI-assisted bug finding in that pull, not evidence that generated patches bypassed normal maintainer review.

## 15. Proposed/review item — xHCI command timeout and unbind hangs

[November 4 discussion: tear down the host on Reset Endpoint / Set TR Dequeue timeout](https://lore-kernel.gnuweeb.org/linux-usb/20261104105003.3ca4a3ac.michal.pecio@gmail.com/T/).

**Status: proposed/review, not merged in v7.4-rc5.**

The proposal explains that command-ring timeout handling aborts a command and turns it into a No-Op TRB. The original command handler then never runs. Stop Endpoint timeout already causes host teardown, but Reset Endpoint and Set TR Dequeue Pointer timeout could leave endpoint state/TDs stuck; a driver waiting in **usb_kill_urb()** during unbind may then wait indefinitely.

The author reproduced the hang by suppressing a Set TR Dequeue doorbell in an AMD xHCI controller passed through to a QEMU/KVM guest. Maintainer discussion suggested a broader policy of treating most xHCI command timeouts as controller failure, with a possible 7.5 follow-up; the original narrow patch was not presented as an urgent stable fix. Do not backport or describe the proposal as released behavior.

Engineering interpretation: a timeout is not just a request error if the HCD cannot prove that command/endpoint state has been restored. URB cancellation, TD giveback and controller liveness are one recovery contract. For a real USB Audio hang, capture xHCI command/transfer traces and task stacks before assuming this exact proposed issue is the cause.

## 16. Concurrency and error-handling checklist

- Do not reuse an URB until its previous completion has finished.
- Do not free the transfer buffer or callback context before the URB is idle.
- Do not hold a lock needed by completion while calling **usb_unlink_urb()**.
- Never call **usb_kill_urb()** from hard IRQ/atomic context.
- Distinguish **-EPIPE** endpoint STALL from **-ENODEV** disconnect and **-ESHUTDOWN** controller/device shutdown.
- Check every **usb_submit_urb()** return; a failed submit does not become a successful asynchronous completion.
- On failed submit after anchoring, unanchor and release only resources that are no longer in flight.
- Do not treat a short bulk packet as an error unless the transfer contract requires **URB_SHORT_NOT_OK**.
- For isochronous transfers, inspect packet descriptors individually.
- Do not gate a PHY/clock before controller and endpoint activity is quiesced.
- On suspend/resume, restore controller, endpoint, bandwidth and device state in the order required by the HCD/device contract.
- Test hot-unplug while transfers, completion callbacks, runtime suspend and interface probe/disconnect are active.

## 17. Lab — URB lifecycle, xHCI ring cycle model and compile-only interface driver

See [Lesson 20 lab README](lesson-20-usb-lab/README.md).

### Build and run

~~~sh
cd masterclass/lessons/00-foundations/lesson-20-usb-lab
make clean all check
make KDIR=/path/to/kernel/headers module
sh usb-observe.sh
~~~

The userspace model covers:
- normal completion and anchor/HCD reference release;
- asynchronous unlink followed by completion;
- synchronous kill blocking callback-time resubmit;
- poison/unpoison behavior;
- a segmented transfer-ring model with a Link-TRB slot and cycle-bit wrap;
- per-packet isochronous status accounting.

The external module is a compile-only USB interface-driver skeleton with a reserved example VID/PID. It enumerates active interface endpoints but does not submit transfers. It must not be loaded as a real device test.

### Actual validation in the authoring environment

- Host: Linux 6.18.64 x86-64; GCC 14.2.0.
- Userspace C model: built with **-O2 -g -Wall -Wextra -Werror -std=c11**; all six tests passed and six consecutive executions passed.
- ASan/UBSan model run passed with leak detection enabled.
- Shell observer passed **sh -n** and ran; **/sys/bus/usb/devices**, debugfs usbmon and xHCI tracepoint directories were unavailable in the container.
- External module built with **W=1** against **/usr/src/linux-headers-6.12.107+deb13-amd64**; compile, MODPOST and link passed. **modinfo** confirmed the USB alias and 6.12.107 vermagic; **readelf** confirmed ELF64 x86-64 ET_REL.
- The module was not loaded because the running kernel is 6.18.64 and the available build headers are 6.12.107. No actual USB device bound to the example ID.
- No real USB transfer, xHCI controller, usbmon capture, USB Audio stream, disconnect fault injection, runtime PM, S4, arm64, full v7.4-rc5 kernel build or physical hardware validation was performed.

## 18. Exercises

### Beginner

1. Draw the device/configuration/interface/alternate-setting/endpoint hierarchy for a composite USB device.
2. Explain why an interrupt endpoint is not a direct CPU IRQ.
3. For bulk IN, bulk OUT and isochronous IN, identify the DMA direction and the fields you inspect at completion.
4. Explain why **usb_submit_urb()** returning zero does not mean the payload has completed.

### Intermediate

1. Trace **usb_submit_urb()** through usbcore and the HCD to xHCI transfer-ring insertion.
2. Explain the role of the Link TRB and cycle bit when a producer wraps a segmented ring.
3. Compare unlink, kill and poison for a driver with eight outstanding URBs.
4. Design a USB interface probe path that discovers bulk IN/OUT endpoints from the active alternate setting and unwinds every allocation failure.
5. Explain how **usb_autopm_get_interface()** and its matching put protect an operation from runtime suspend.

### Advanced / senior

1. A USB Audio device disconnects while a completion callback is preparing to resubmit an isochronous URB. Design a lock/state/refcount protocol that proves no URB can be submitted after disconnect drain completes.
2. A root-port disconnect happens while EP0 is servicing a HID class request during multi-interface enumeration. Explain how TD giveback and EP0 cleanup must interact with usbcore re-enumeration.
3. An xHCI command timeout occurs while a driver is in **usb_kill_urb()** during unbind. Identify the state that must be proven before the driver can safely free URB context and buffers.
4. A device works after cold boot but fails after S4 with periodic endpoint bandwidth errors. Trace host-controller bandwidth accounting and endpoint recreation.
5. Design a USB Audio/DSP shutdown graph that includes ALSA, isochronous URBs, xHCI endpoint state, DMA buffers, DSP firmware IPC and runtime-PM resources.

## 19. Knowledge check

1. What object does a USB driver normally bind to: usb_device or usb_interface?
2. Which four USB transfer types exist?
3. Why can one URB require multiple xHCI TRBs?
4. What does the cycle bit protect against?
5. Why must an URB remain alive until completion?
6. Why is **usb_unlink_urb()** not sufficient before freeing a buffer?
7. What does **usb_kill_urb()** wait for?
8. What is the difference between kill and poison?
9. Why is an isochronous packet error not necessarily equivalent to a failed bulk URB?
10. Why can a USB disconnect expose an xHCI command-ring or endpoint-recovery bug?

## References — pinned source and maintainer evidence

- [Linux USB Host-Side API — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/usb/usb.rst)
- [URB overview — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/usb/URB.rst) (the document itself notes that it is a quick overview and may not be fully current)
- [USB core URB lifecycle — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/urb.c)
- [HCD DMA mapping and giveback — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hcd.c)
- [Hub enumeration — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/core/hub.c)
- [xHCI core — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci.c)
- [xHCI rings/events — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-ring.c)
- [xHCI memory/ring allocation — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-mem.c)
- [xHCI PCI integration and PM — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/usb/host/xhci-pci.c)
- [USB Chapter 9 definitions — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/uapi/linux/usb/ch9.h)
- [xHCI disconnected TD/EP0 fix — 6895dbdc](https://github.com/torvalds/linux/commit/6895dbdc19d927a2872bd4f111e1911874d5dce4)
- [xHCI polled port-state fix — bb261776](https://github.com/torvalds/linux/commit/bb261776d1a29768b8fd84eb4f42d99dafa29c93)
- [USB/Thunderbolt fixes pull — f11fe760](https://github.com/torvalds/linux/commit/f11fe7603df07fbb9fa02b0d385c1696c87a6dab)
- [xHCI command-timeout proposal/review — November 4, 2026](https://lore-kernel.gnuweeb.org/linux-usb/20261104105003.3ca4a3ac.michal.pecio@gmail.com/T/)
