# Lesson 99 — USB Gadget Framework, UDC and DWC3 Dual-Role Lifecycle

**Level:** Advanced → Staff Engineer / SoC Architect  
**Estimated study time:** 180–220 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Status:** Teaching labs are instructions; no build or hardware result is claimed.

## Learning objectives

By the end, you should be able to:
1. Distinguish USB host/HCD from peripheral/gadget/UDC responsibilities.
2. Trace configfs gadget composition through function, composite and UDC binding.
3. Explain EP0 setup, data and status stages and endpoint request ownership.
4. Follow `usb_ep_queue()` to a controller-specific request/TRB and completion.
5. Reason about DWC3 host/device/OTG modes, role-switch policy and PHY sequencing.
6. Prove request, DMA, IRQ, workqueue and controller lifetime across disconnect, unbind and reset.
7. Design validation for descriptor correctness, control-transfer races, PM and role changes.

## 1. Why this subsystem exists

USB defines a host-centric bus: the host schedules transactions, while a peripheral responds to host-issued tokens and control requests. Linux therefore has two distinct software roles. The host stack owns enumeration and scheduling through HCDs; the peripheral stack exposes functions through gadget drivers backed by a USB Device Controller (UDC).

The gadget framework lets a product expose standard USB functions without each function driver implementing controller registers. Composite gadgets combine functions such as CDC Ethernet, serial, mass storage and FunctionFS. The UDC driver translates endpoint requests and EP0 protocol state into controller-specific hardware operations.

**Documented architecture:** USB gadget and UDC APIs separate function behavior from controller hardware. **Observed implementation:** the v7.4-rc6 composite layer binds a gadget to a registered UDC and dispatches setup requests to function/configuration handlers. **Engineering interpretation:** this separation is what allows one gadget function to work across different UDC IP, but it does not make DMA, endpoint capabilities or role-switch behavior identical.

Pinned references:
- [USB gadget API documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/gadget.rst)
- [USB gadget configfs, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/usb/gadget_configfs.rst)
- [USB composite framework, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/gadget/composite.c)
- [UDC core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/gadget/udc/core.c)
- [DWC3 gadget implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [USB role-switch framework, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/roles)

## 2. Architecture and data flow

```text
Userspace configfs / FunctionFS / legacy gadget loader
                 |
                 v
       Gadget composition (composite)
                 |
          usb_function
       bind / set_alt / disable
                 |
       usb_ep_enable / queue
                 v
             UDC core
       usb_gadget / usb_ep / usb_request
                 |
          UDC driver (DWC3)
                 |
       endpoint command + TRB/ring
                 |
       DMA + event/interrupt handling
                 |
       DWC3 controller + PHY + link
                 |
              USB host
```

The host initiates every bus transaction. A gadget's IN endpoint sends data when polled by the host; an OUT endpoint receives host-sent data. “IN” and “OUT” are always relative to the host. A peripheral must not assume that queueing an IN request causes immediate wire activity.

### Responsibilities

| Layer | Owns |
|---|---|
| Gadget function | Class/protocol behavior, endpoint selection, request payloads |
| Composite | Configurations, interfaces, descriptors, setup dispatch |
| UDC core | Generic gadget/endpoint/request contract and registration |
| UDC driver | Hardware endpoint state, DMA, event handling, controller quirks |
| PHY/role/PM | Electrical link, role policy, clocks/resets/power sequencing |

## 3. Gadget composition and binding

A configfs-based gadget is assembled in userspace. A typical flow is:

1. Mount configfs and create a gadget directory.
2. Set vendor/product identifiers and strings.
3. Create configurations and function instances.
4. Link function instances into a configuration.
5. Select an available UDC by writing its name to the gadget's `UDC` attribute.

Example (illustrative; function availability and UDC capabilities vary):

```sh
mount -t configfs none /sys/kernel/config
cd /sys/kernel/config/usb_gadget
mkdir g1
cd g1
echo 0x1d6b > idVendor
echo 0x0104 > idProduct
mkdir strings/0x409
echo "00000001" > strings/0x409/serialnumber
echo "Example" > strings/0x409/manufacturer
echo "Composite gadget" > strings/0x409/product
mkdir configs/c.1
mkdir functions/acm.usb0
ln -s functions/acm.usb0 configs/c.1/
ls /sys/class/udc
# Only after reviewing the selected UDC and platform state:
echo <udc-name> > UDC
```

Do not execute the final bind on a production-connected device without understanding its current role and host-visible effects. Binding can cause a host to enumerate a new USB device and may expose functions or data.

**Descriptor engineering:** device, configuration, interface, endpoint, string and class-specific descriptors must agree. Interface numbers, alternate settings, endpoint addresses, transfer type, packet size, interval and speed-specific companion descriptors must be internally consistent. The UDC's endpoint capabilities constrain what can be enabled. A function cannot assume any arbitrary endpoint number or transfer type is available.

## 4. EP0 control-transfer state machine

Endpoint zero is mandatory and handles enumeration and standard/class/vendor control requests. A control transfer has setup, optional data, and status stages. Direction is encoded in bmRequestType; wLength determines whether a data stage exists.

A typical SET_CONFIGURATION or class request path is conceptually:

1. Controller receives SETUP packet and reports it to the UDC driver.
2. UDC driver decodes setup packet and invokes gadget setup handling.
3. Composite layer handles standard requests or routes to the selected function.
4. Function may queue an EP0 request for a data stage.
5. UDC completes the data/status sequence and reports completion.
6. Composite/function state is updated only when protocol stage semantics permit it.

Important distinctions:
- A setup callback is not equivalent to a completed control transfer.
- A new SETUP packet can preempt/abort an earlier control transfer.
- A zero-length status stage still has protocol significance.
- Delayed status is an explicit protocol state, not an arbitrary sleep.
- Stall is a protocol response; it is not a substitute for internal error handling.

Source walk:
- [composite_setup(), v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/gadget/composite.c)
- [UDC gadget API/core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/gadget/udc/core.c)
- [DWC3 EP0 implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/dwc3/ep0.c)

## 5. Endpoint request lifecycle

A function obtains an endpoint, enables it with a descriptor, allocates a request, supplies buffer/length/completion context and queues it. The UDC driver maps/prepares DMA as appropriate, programs controller descriptors and starts the transfer. On completion, it reports status and actual length through the request callback.

Useful API family:
- `usb_ep_autoconfig()`, `usb_ep_enable()`, `usb_ep_disable()`
- `usb_ep_alloc_request()`, `usb_ep_free_request()`
- `usb_ep_queue()`, `usb_ep_dequeue()`
- `usb_gadget_giveback_request()` (UDC-side completion contract)

Exact contracts are defined in the pinned headers and gadget API documentation; do not transplant assumptions from a different kernel version.

**Ownership invariant:** once queued, request/buffer/controller state must remain valid until completion or a documented dequeue/disable path has synchronized hardware and callback ownership. A function must not free a request merely because it changed a software flag to “cancelled.”

## 6. DWC3 and dual-role integration

DWC3 IP can be integrated in host, peripheral or dual-role configurations. The Linux DWC3 core coordinates gadget and host sides with glue, role policy, PHYs and platform resources. Actual supported modes depend on SoC integration, firmware description, board wiring and kernel configuration.

Inspect:
- [DWC3 core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/dwc3/core.c)
- [DWC3 gadget, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/dwc3/gadget.c)
- [DWC3 EP0, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/dwc3/ep0.c)
- [DWC3 glue drivers, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [USB role-switch API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/usb/role.h)

A role switch is a coordinated transition, not a register write:
1. Stop accepting new operations in the old role.
2. Disable/disconnect endpoints or stop host scheduling as appropriate.
3. Drain or abort requests and prove DMA quiescence.
4. Synchronize IRQs, callbacks, timers and deferred work.
5. Change controller mode and configure PHY/VBUS/power policy.
6. Start the new role and publish availability.
7. Roll back safely if any stage fails.

Role policy may come from connector/Type-C, extcon, firmware or platform wiring. Do not infer a Type-C policy from the mere presence of a DWC3 controller.

## 7. SoC resource ordering

A real platform may require regulators, clocks, resets, interconnect bandwidth, PHY initialization, power domains and VBUS control. The correct ordering is integration-specific and must be derived from the binding, glue driver and hardware documentation.

For an audio-capable peripheral or DSP bridge, consider:
- USB controller DMA into system memory;
- IOMMU stream/requester identity;
- interconnect bandwidth and memory QoS;
- shared PLL/clock constraints with audio codec;
- DSP firmware IPC that consumes received buffers;
- runtime-PM references spanning request lifetime.

A successful USB enumeration does not prove that bulk/isochronous traffic, DMA translation or low-power transitions are correct.

## 8. Concurrency, lifetime and failure-first cases

### A. New SETUP arrives while EP0 data request is queued
The old control transfer may be superseded. The implementation must retire the old request exactly once, prevent stale callback state from modifying the new setup transaction and obey the UDC's EP0 sequencing. Test back-to-back requests with varied wLength and direction.

### B. Role switch races with endpoint completion
The completion ISR/tasklet/work and role-switch worker may both observe the request. Define one terminal owner, prevent new queueing, drain callbacks, and do not free buffers until DMA is impossible. IRQ masking alone is not DMA quiescence.

### C. Runtime suspend during an active request
A request may need clocks, PHY, controller registers and an active power domain until completion. Runtime-PM references must cover the true hardware activity window. Avoid holding a PM reference forever on a lost completion; timeout recovery must still establish safe hardware state before dropping it.

### D. UDC unbind while function callback is executing
Unbind/remove must prevent new callbacks, stop endpoints, dequeue outstanding requests, synchronize controller IRQ/work and only then release function/UDC private state. Device-model reference lifetime and hardware DMA lifetime are separate proofs.

### E. Reset or firmware crash during DMA
A reset can invalidate endpoint/ring state while the device may retain bus-master capability. Do not recycle descriptor memory until the controller/platform guarantees no further access. If reset cannot establish that guarantee, quarantine memory or require a stronger platform reset.

### F. Host cable removal during system suspend
Wakeup and disconnect signaling may be lost or deferred depending on PHY/controller/board capability. Validate wake IRQ routing, PHY retention, role policy and resume ordering; do not assume a generic runtime-PM test proves system-sleep correctness.

## 9. Design alternatives and trade-offs

| Design | Benefits | Costs |
|---|---|---|
| Generic composite function | Reuse and upstreamable class behavior | Requires fitting standard function abstractions |
| Custom monolithic gadget | Fast prototype and full control | Duplicated descriptors/state/PM; difficult maintenance |
| configfs composition | Runtime composition without custom kernel module | Userspace policy and deployment complexity |
| Fixed platform gadget | Reproducible embedded product configuration | Less runtime flexibility |
| Centralized role policy | One authority for Type-C/extcon/firmware | Coordination and notifier ordering |
| Independent role decisions in glue/function | Superficially simple | Conflicting transitions and double ownership |

A subsystem maintainer may reject a controller-specific shortcut that bypasses UDC core because it duplicates generic endpoint/request semantics and makes functions non-portable. Conversely, hardware-specific sequencing belongs in the UDC/glue layer when it cannot be represented by generic gadget abstractions.

## 10. Runnable labs (instructions, not executed)

### Lab A — Inventory gadget and UDC state

```sh
ls -l /sys/class/udc/
ls -l /sys/class/usb_role/ 2>/dev/null || true
zcat /proc/config.gz 2>/dev/null | grep -E 'USB_GADGET|USB_DWC3|USB_CONFIGFS'
dmesg | grep -Ei 'dwc3|udc|gadget|role'
```

Expected: available UDC devices and relevant configuration/log evidence if exposed by the platform. Empty directories do not prove the hardware lacks gadget capability; configuration and driver binding must also be checked.

### Lab B — Inspect gadget composition safely

```sh
find /sys/kernel/config/usb_gadget -maxdepth 4 -print 2>/dev/null
find /sys/class/udc -maxdepth 2 -type f -print
```

Expected: current configfs gadget objects and UDC attributes where configfs is mounted and supported. Do not write a UDC bind/unbind attribute during inventory.

### Lab C — Source call path

```sh
git checkout v7.4-rc6
git grep -n 'usb_ep_queue' drivers/usb/gadget
git grep -n 'usb_gadget_giveback_request' drivers/usb/gadget
git grep -n 'composite_setup' drivers/usb/gadget
git grep -n 'dwc3_gadget_ep_queue\|dwc3_ep0' drivers/usb/dwc3
git grep -n 'usb_role_switch' drivers/usb
```

Expected: function-to-UDC request path, giveback sites, composite setup routing and DWC3 endpoint/EP0 implementation. Confirm exact symbols and call chain in the checked-out tag.

### Lab D — Controlled host-side descriptor observation

On a disposable development board configured as a gadget and a separate host:
```sh
# On the host, after connecting the development board:
lsusb -t
lsusb -v
sudo modprobe usbmon
sudo cat /sys/kernel/debug/usb/usbmon/0u
```

Expected: host-visible descriptors and USB transaction records if usbmon/debugfs are enabled. Do not capture production payloads. No particular descriptor output is universal.

## 11. Debugging playbooks

**UDC exists but host sees no device**
- Confirm actual role and connector policy.
- Check VBUS/session-valid and PHY/link state from supported diagnostics.
- Check gadget UDC binding and pull-up/connect sequencing.
- Inspect controller events and IRQ routing.
- Check clocks/resets/regulators and role-switch state.

**Enumeration succeeds but function stalls**
- Compare host requests with descriptors and alternate settings.
- Inspect EP0 setup dispatch, endpoint enable and request queue result.
- Check endpoint maxpacket/transfer type and UDC capability.
- Correlate request status/actual length and controller events.

**Works until autosuspend**
- Trace runtime-PM usage, active requests, PHY retention and wake capability.
- Check controller context save/restore and endpoint reinitialization.
- Reproduce with controlled autosuspend delay; compare with PM disabled only as a diagnostic, not as the final fix.

**Role switch causes UAF or DMA fault**
- Capture state transitions with request IDs/generations.
- Identify callback, IRQ, work and PM references.
- Prove controller DMA stop before freeing request/ring memory.
- Stress repeated role changes and unplug during queued traffic.

## 12. Observability and validation

- Dynamic debug: targeted DWC3/UDC state logs; avoid unbounded hot-path logging.
- usbmon: host-side URB/transaction view, not a complete view of peripheral-side controller internals.
- ftrace/tracepoints: correlate request queue, completion, role and PM latency where instrumentation exists.
- `/proc/interrupts`: IRQ counts only; not proof of endpoint event consumption.
- DMA API debugging and IOMMU fault logs: mapping/address-domain evidence, not proof that DMA stopped.
- KASAN/KCSAN/lockdep: lifetime, races and lock-order checks.
- KUnit: descriptor/state-machine/request-retirement helpers where logic is isolated.
- kselftest/integration: configfs bind/unbind, repeated connect/disconnect, suspend/resume and role transition.
- Hardware: PHY, VBUS, wakeup, reset, DMA and electrical behavior.

Suggested fault matrix:
1. Fail each request allocation and DMA mapping stage.
2. Delay completion while role switch begins.
3. Inject SETUP preemption during EP0 data.
4. Disconnect during queued IN and OUT requests.
5. Force runtime suspend/resume with no traffic, then with active traffic.
6. Fail controller reset and verify memory is not prematurely reused.
7. Repeat bind/unbind and module/device removal under KASAN/KCSAN/lockdep.
8. Validate both host and gadget modes on supported dual-role hardware.

## 13. Exercises

**Beginner**
- Draw the gadget function → composite → UDC call path.
- Explain why a peripheral cannot initiate an arbitrary USB transfer.
- Decode bmRequestType, bRequest, wValue, wIndex and wLength for a control request.

**Intermediate**
- Trace one configfs ACM function from creation through UDC binding.
- Explain how endpoint autoconfiguration chooses an endpoint and why descriptors must match controller capabilities.
- Design a request state machine that handles queue, completion, dequeue and disconnect.

**Advanced / Staff**
- Design a dual-role transition protocol with explicit state, generation number, PM reference and DMA-quiescence proof.
- Review whether a proposed DWC3 glue change belongs in UDC core, role-switch core or platform glue.
- Specify a fault-injection and validation plan for EP0 preemption, role-switch races, reset failure and wakeup.

## 14. Source archaeology tasks

Use the pinned tree and record evidence, not assumptions:
```sh
git log --oneline -- drivers/usb/gadget/udc/core.c
git log --oneline -- drivers/usb/gadget/composite.c
git log --oneline -- drivers/usb/dwc3/gadget.c
git blame -L 1,220 drivers/usb/gadget/udc/core.c
```

For each design decision separate (1) commit/maintainer-stated rationale, (2) observed code behavior and (3) your engineering interpretation. Review relevant lore.kernel.org/linux-usb threads before claiming a proposed change is accepted. Do not infer proprietary SoC reset or PHY history.

## 15. References

- [Linux USB gadget API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/gadget.rst)
- [Configfs gadget, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/usb/gadget_configfs.rst)
- [UDC core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/gadget/udc)
- [Composite framework, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/gadget/composite.c)
- [DWC3, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/dwc3)
- [USB role-switch API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/usb/role.h)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [Linux USB mailing list](https://lore.kernel.org/linux-usb/)
