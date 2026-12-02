# Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux Controller/Target Drivers

**Track:** Peripheral buses and SoC integration  
**Estimated study time:** 90–120 minutes  
**Source baseline:** Linux `v7.4-rc5`  
**Prerequisites:** Lessons 16–18 (device model, MMIO, IRQs and power), Lesson 20 (USB request lifetime), Lesson 21 (I2C/SMBus), Lesson 22 (SPI/DMA)

> **Terminology:** The Linux I3C core uses “master” in many public structure and callback names in this source baseline. Newer protocol and architecture discussions commonly say *Controller* and *Target*. This lesson uses Controller/Target in prose while preserving exact kernel API names such as `struct i3c_master_controller` and `struct i3c_master_controller_ops`.

## 1. Learning objectives

By the end of this lesson, you should be able to:

1. Explain why I3C adds dynamic addressing, Common Command Codes (CCCs), In-Band Interrupts (IBIs), Hot-Join and HDR modes while retaining a path for legacy I2C devices.
2. Distinguish a Linux I3C master-controller driver from an I3C peripheral/client driver, and distinguish both from an I3C controller operating in Target mode.
3. Trace `i3c_master_register()` through firmware-node parsing, bus-mode selection, reset of old dynamic addresses, event disabling, static-address preassignment, DAA and child-device registration.
4. Explain PID/BCR/DCR discovery and why the controller must track dynamic-address slot ownership.
5. Use the v7.4-rc5 client APIs `i3c_device_get_info()`, `i3c_device_do_xfers()` and the IBI request/enable/disable/free lifecycle correctly.
6. Explain why IBI slots are preallocated, why the handler runs in workqueue context, and why disable must drain pending callbacks before freeing storage.
7. Distinguish Hot-Join from an ordinary IBI and describe how the core queues DAA work.
8. Determine whether an HDR mode is usable by intersecting controller, bus and target capabilities.
9. Identify the mainline status and limits of I3C hub support and I3C Target-mode support in Linux v7.4-rc5.
10. Debug DAA failures, lost IBIs, address collisions, mixed I2C/I3C bus problems, HDR rejection, DMA overrun, suspend races and driver teardown.

## 2. Why I3C exists: engineering motivation and history

I2C made two-wire peripheral control inexpensive and widespread, but modern sensor, memory-module, PMIC and management workloads need more throughput, lower overhead and a wake/event mechanism without adding another interrupt wire. I3C was designed to improve this control-plane role while allowing supported legacy I2C targets to coexist on a mixed bus.

The MIPI Alliance's public I3C FAQ describes the intended benefits: higher data rates, lower power for many workloads, built-in device discovery/configuration and IBI as an in-band wake/event mechanism. It is an informative FAQ, not the normative specification. Use the licensed MIPI specification and its version-specific errata for electrical and protocol sign-off:

- [MIPI I3C / I3C Basic FAQ](https://www.mipi.org/resources/I3C-frequently-asked-questions)
- [MIPI FAQ PDF, public release edition, 22 August 2022](https://resources.mipi.org/hubfs/FAQs/mipi-I3C-v1-1-1-and-I3C-Basic-v1-1-1-FAQ-v1-Public.pdf)

The FAQ also documents clarifications introduced in I3C v1.1.1, including Hot-Join state-machine requirements and HDR-DDR transfer termination behavior. Do not mix requirements from I3C v1.0, v1.1.1 and v1.2 without checking the actual target/controller revision.

### 2.1 I2C versus I3C at a glance

| Property | Legacy I2C | I3C SDR (typical) |
|---|---|---|
| Wires | SDA and SCL | SDA and SCL |
| Address model | Static 7-bit or 10-bit address | Dynamic 7-bit address for I3C Targets; PID identifies the Target during discovery |
| Discovery | Usually board/firmware enumeration | Controller performs Dynamic Address Assignment (DAA) |
| Events | Usually a separate interrupt GPIO or polling | In-Band Interrupt (IBI) can use the bus wires |
| Device commands | Register protocol is device-specific; SMBus adds standard helpers | Standard CCC namespace plus private transfers |
| Data phases | Open-drain signalling | Open-drain arbitration/control phases and push-pull data phases as specified |
| High-rate modes | Fast-mode/Fast-mode Plus and extensions | SDR and optional HDR modes, subject to controller, bus and Target capability |
| Coexistence | Native I2C bus | Legacy I2C Targets may coexist in a mixed I3C bus when electrical and timing constraints permit |

Do not assume every I2C behavior carries over unchanged. In particular, mixed-bus timing, spike-filter capability, clock stretching, 10-bit I2C addressing and HDR restrictions matter. The Linux v7.4-rc5 Device Tree schema explicitly says 10-bit I2C children are not supported in this I3C bus description because they cannot be represented properly through the DEFSLVS command.

### 2.2 Physical signalling is not the Linux API

I3C uses the same two signal names, SDA and SCL, but the signalling phases are not simply “faster I2C.” In SDR, the Controller manages the clock; arbitration and control phases use the signalling rules required by the specification, while data phases can use push-pull operation. IBI and Hot-Join are target-originated requests on the same bus wires. HDR modes have additional framing, command and integrity rules.

A Linux driver should not bit-bang these details unless it is explicitly implementing a controller. A peripheral/client driver submits transfers through the I3C core; the controller driver owns the registers, FIFO/rings, timing, IRQ and DMA behavior.

## 3. I3C identifiers and protocol control

### 3.1 PID, BCR and DCR

During discovery, the Controller learns information about a Target:

- **PID — Provisioned ID:** 48-bit identifier. It includes manufacturer and part/instance-related fields. PIDs on one bus must be unique for normal ENTDAA arbitration/discovery.
- **BCR — Bus Characteristics Register:** advertises bus-level behavior/capabilities, including whether the Target can request an IBI and whether it has an HDR capability field.
- **DCR — Device Characteristics Register:** classifies the device type.
- **Static address:** optional legacy-compatible address a Target may have before DAA.
- **Dynamic address:** the 7-bit address assigned for I3C operation.

The PID is not the Linux dynamic address. The dynamic address can change after reset, re-enumeration or DAA. A driver must not cache a dynamic address in private state and assume it is permanent across bus maintenance or system hibernation.

### 3.2 Common Command Codes (CCCs)

CCCs have a protocol-defined command namespace separate from a Target's private register protocol. They are either:

- **Broadcast CCC:** sent to all relevant Targets, for example RSTDAA, ENTDAA, ENEC and DISEC.
- **Direct CCC:** addressed to a specific dynamic address, for example reading Target information or setting an address where supported.

The Controller must check whether a command is supported before relying on optional CCC behavior. Linux v7.4-rc5 exposes Controller-side helpers:

- `i3c_master_supports_ccc_cmd(master, cmd)`
- `i3c_master_send_ccc_cmd(master, cmd)`

The latter obtains runtime PM, takes the bus maintenance lock, sends the CCC through the controller operation and releases the lock/PM reference. It is not a generic “send any register command” function for a peripheral driver.

For ordinary Target-private transactions, a client driver uses `i3c_device_do_xfers()` with a `struct i3c_xfer`. The target's register framing is device-specific.

### 3.3 Dynamic Address Assignment (DAA)

DAA is a bus-management operation, not a static scan of a list of guessed addresses.

A simplified conceptual sequence is:

1. The Controller establishes bus timing and knows the legacy I2C devices and their LVR constraints.
2. It resets stale dynamic addresses where required (RSTDAA), including addresses potentially left by firmware/bootloader state.
3. It disables event sources while establishing a predictable bus state (DISEC for relevant events).
4. Firmware-described preferred addresses are reserved in the Linux address-slot table.
5. A Target with a known static address may receive a dynamic address through SETDASA (or a supported static-address assignment method).
6. The Controller issues ENTDAA for Targets that still need a dynamic address.
7. Targets participate in PID-based arbitration; the Controller assigns one free dynamic address to the winning Target and retrieves its identifying information.
8. The core creates/updates `i3c_dev_desc` objects, reconciles address slots and registers the discovered I3C devices.
9. The I3C bus is also exposed as an I2C adapter so legacy I2C client drivers can continue to use the normal I2C subsystem.

This is a conceptual sequence. The exact operations and supported assignment methods depend on Target capabilities and the controller implementation.

#### Linux source call path

Pinned to [`v7.4-rc5/drivers/i3c/master.c`](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master.c):

```text
controller driver's probe()
  -> i3c_master_register() / i3c_master_register_fwnode()
     -> i3c_master_check_ops()
     -> initialize master device and bus
     -> fwnode_populate_i3c_bus()
     -> derive pure/mixed bus mode from I2C LVR data
     -> allocate workqueue (Hot-Join and device registration work)
     -> i3c_master_bus_init()
        -> attach firmware-described I2C devices
        -> controller ops->bus_init()
           -> controller calls i3c_master_set_info()
        -> set slow open-drain timing
        -> RSTDAA broadcast
        -> set normal open-drain timing
        -> DISEC relevant events
        -> reserve/preassign requested dynamic addresses
        -> DAA for remaining Targets
     -> register master device and I2C adapter
     -> register discovered I3C devices through registration work
```

`i3c_master_register_fwnode()` rejects `secondary=true` in this baseline because secondary-controller support is not implemented there. It also copies DMA mask/parameters from the parent device into the master device, which matters for controller DMA setup.

`i3c_master_bus_init()` checks that the controller's `bus_init()` called `i3c_master_set_info()`. If it did not, registration fails with `-EINVAL`; a controller must publish its own I3C device information rather than leaving the core with uninitialized identity/capability state.

`i3c_master_do_daa_ext(master, rstdaa)` obtains runtime PM, takes the bus maintenance lock, rejects shutdown, optionally sends RSTDAA, invokes `master->ops->do_daa()`, reconciles dynamic addresses and queues device-registration work. The wrapper `i3c_master_do_daa()` calls this without the optional reset.

### 3.4 Address-slot ownership

The Linux core tracks address-slot states. Firmware may request an initial dynamic address with `assigned-address`; legacy I2C devices also occupy addresses. A controller must not allocate an address already occupied by an I2C Target, an I3C Target or a reserved slot.

A collision can happen even when two different PIDs exist: two firmware nodes can request the same `assigned-address`, or a requested address can collide with a legacy I2C child. The correct result is an error such as `-EBUSY`, not silent reassignment that breaks firmware expectations.

### 3.5 Device Tree example

The exact v7.4-rc5 generic binding is [`Documentation/devicetree/bindings/i3c/i3c.yaml`](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/devicetree/bindings/i3c/i3c.yaml):

```dts
#include <dt-bindings/i3c/i3c.h>

i3c@d040000 {
        compatible = "cdns,i3c-master";
        reg = <0x0d040000 0x1000>;
        clocks = <&coreclock>, <&i3csysclock>;
        clock-names = "pclk", "sysclk";
        interrupts = <3 0>;
        #address-cells = <3>;
        #size-cells = <0>;
        i2c-scl-hz = <100000>;

        /* Legacy I2C child: address, zero, LVR. */
        eeprom@57 {
                compatible = "atmel,24c01";
                reg = <0x57 0x0 (I2C_FM | I2C_FILTER)>;
                pagesize = <0x8>;
        };

        /* I3C child: static address, PID upper/lower cells. */
        sensor@68,39200144004 {
                reg = <0x68 0x392 0x144004>;
                assigned-address = <0x0a>;
        };

        /* I3C child with no static address. */
        sensor@0,39200124004 {
                reg = <0x0 0x392 0x124000>;
                assigned-address = <0x0c>;
        };
};
```

The three I3C address cells encode static address and PID fields; the `assigned-address` property requests a dynamic address. For a child with a static address, the core can use SETDASA. Without a static address, the target is discovered through DAA and the requested address can be applied afterward using the supported method.

The binding describes `i3c-scl-hz` (defaulting to 12.5 MHz when not otherwise constrained) and `i2c-scl-hz`; not all controllers support both controls. Mixed-bus frequency must respect the LVRs and the electrical limits of every attached legacy device.

## 4. Linux object model: Controller, bus and Target client

The key v7.4-rc5 structures are in [`include/linux/i3c/master.h`](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/master.h) and [`include/linux/i3c/device.h`](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/device.h).

| Object | Role |
|---|---|
| `struct i3c_master_controller` | Controller device, operations, bus, workqueue, runtime-PM and Hot-Join state |
| `struct i3c_master_controller_ops` | Controller implementation callbacks for bus init, DAA, CCC, transfers, IBI, Hot-Join and speed |
| `struct i3c_bus` | Address slots, device lists, bus mode and synchronization |
| `struct i3c_dev_desc` | Core-private descriptor with PID/BCR/DCR, dynamic address, IBI state and controller-private data |
| `struct i3c_device` | Device-model object exposed to an I3C peripheral/client driver |
| `struct i3c_driver` | Peripheral driver with `probe`, `remove` and `id_table` |

A platform/PCI controller driver allocates and initializes the `i3c_master_controller`, supplies `i3c_master_controller_ops`, configures hardware, and registers the controller. A peripheral driver binds to an `i3c_device` after DAA and device registration.

### 4.1 Controller operation contract

The `struct i3c_master_controller_ops` in v7.4-rc5 includes callbacks such as:

- `bus_init()` / `bus_cleanup()`
- `attach_i3c_dev()` / `reattach_i3c_dev()` / `detach_i3c_dev()`
- `do_daa()`
- `supports_ccc_cmd()` / `send_ccc_cmd()`
- `i3c_xfers()` and `i2c_xfers()`
- `attach_i2c_dev()` / `detach_i2c_dev()`
- `request_ibi()` / `free_ibi()` / `enable_ibi()` / `disable_ibi()` / `recycle_ibi_slot()`
- `enable_hotjoin()` / `disable_hotjoin()`
- `set_speed()` and optional device NACK retry configuration

The core checks the mandatory operations before registration. A controller driver must not advertise an operation that its hardware cannot perform safely. For example, reporting HDR-DDR support when the controller cannot preserve the required framing/CRC/termination semantics is a protocol bug, not merely a missing optimization.

### 4.2 Peripheral/client driver matching

An I3C device can be matched using manufacturer/part fields from PID, extra PID information or DCR class. The `I3C_DEVICE()` and `I3C_CLASS()` helpers build entries for `struct i3c_device_id`.

A simplified peripheral driver skeleton:

```c
static int sensor_probe(struct i3c_device *i3cdev)
{
        struct i3c_device_info info;
        struct sensor_data *data;
        u8 command[2] = { 0x01, 0x00 };
        struct i3c_xfer xfer = {
                .rnw = false,
                .len = sizeof(command),
                .data.out = command,
        };
        int ret;

        i3c_device_get_info(i3cdev, &info);
        if (!info.dyn_addr)
                return -EINVAL;

        data = devm_kzalloc(i3cdev_to_dev(i3cdev), sizeof(*data), GFP_KERNEL);
        if (!data)
                return -ENOMEM;
        i3cdev_set_drvdata(i3cdev, data);

        ret = i3c_device_do_xfers(i3cdev, &xfer, 1, I3C_SDR);
        if (ret)
                return ret;

        return 0;
}

static const struct i3c_device_id sensor_ids[] = {
        I3C_DEVICE(0x392, 0x144, NULL),
        { },
};

static struct i3c_driver sensor_driver = {
        .driver.name = "example-i3c-sensor",
        .probe = sensor_probe,
        .id_table = sensor_ids,
};
module_i3c_driver(sensor_driver);
```

This is an API-shape example, not a complete sensor protocol driver. The two command bytes are synthetic. Real code must validate PID fields and target limits, define register framing, handle short/failed transfers, check the device's required bus mode and implement remove/shutdown behavior.

`i3c_device_do_xfers()` uses `struct i3c_xfer` and an explicit mode such as `I3C_SDR`. It returns a negative errno on failure. It is not a replacement for a sensor's register protocol, and the driver must not assume one transfer maps to one physical frame in every controller implementation.

## 5. In-Band Interrupts (IBI)

An IBI lets a Target request Controller attention on the I3C bus wires. It avoids a dedicated interrupt pin for supported use cases. It is not identical to a PCIe MSI: the Target first makes an in-band bus request and the Controller arbitrates/handles it according to I3C protocol rules.

The Target must advertise IBI request capability in BCR. Some Targets can provide a payload/mandatory data byte; the Controller and client must honor the advertised capability and maximum length.

### 5.1 Linux client lifecycle

The v7.4-rc5 client API is in [`include/linux/i3c/device.h`](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/device.h):

```text
i3c_device_request_ibi(dev, setup)
    -> allocate/preallocate slots and payload storage
    -> controller ops->request_ibi()

 i3c_device_enable_ibi(dev)
    -> runtime-PM get
    -> normal-use bus lock + per-device ibi_lock
    -> controller enable + protocol event enable

 hardware receives IBI
    -> controller IRQ/ring identifies Target and payload
    -> i3c_master_queue_ibi(desc, slot)
    -> generic IBI workqueue
    -> client handler(dev, payload)
    -> recycle slot; decrement pending count

 i3c_device_disable_ibi(dev)
    -> disable in controller/protocol
    -> wait for pending IBI work to drain

 i3c_device_free_ibi(dev)
    -> release slots and buffers after disable/drain
```

The `struct i3c_ibi_setup` contains `max_payload_len`, `num_slots` and a handler. The core copies the setup fields; the setup structure itself may be stack-allocated. The handler is called from workqueue context and may sleep, but should remain short so it does not delay other queued IBIs.

### 5.2 Why preallocated slots matter

The Controller may receive an IBI in interrupt context. It cannot rely on an unbounded `GFP_KERNEL` allocation there. The client requests a finite slot pool in advance. Each slot has a payload buffer and work item. If the pool is too small or the client handler is too slow, the controller can run out of slots and IBIs can be rejected/lost according to controller policy.

Capacity planning should consider:

- Maximum IBI payload length from the Target/controller contract.
- Burst rate and maximum callback service time.
- Number of Targets that can raise events concurrently.
- Whether the hardware has an IBI status/data ring and how quickly it must be drained.
- Wakeup and runtime-PM policy.

A robust client handler should copy only the data it needs into a driver-owned queue and schedule the heavier processing elsewhere. Do not retain the IBI payload pointer after the callback unless the API explicitly transfers ownership (the v7.4 API does not).

### 5.3 Error and lifetime rules

- `i3c_device_request_ibi()` rejects missing handler/zero slots and checks BCR capability.
- `i3c_device_enable_ibi()` must only follow a successful request.
- `i3c_device_disable_ibi()` waits for pending IBI handlers to complete.
- `i3c_device_free_ibi()` should be called after disabling IBIs.
- If enable fails, free the resources that were successfully requested; do not pretend the IBI is enabled.
- If disable fails, do not free the callback/payload state while hardware can still deliver it. Recover the controller or use the framework's teardown path to establish that no new IBI can be queued and pending work is drained.

## 6. Hot-Join

Hot-Join is a special Target-originated request from a device that does not yet have a dynamic address. It uses the reserved Hot-Join address (7-bit `0x02`) and is not an ordinary IBI payload from an already-addressed Target.

After a Hot-Join request, the Controller must eventually run DAA so the new Target can receive a dynamic address. MIPI's FAQ explains that the Controller can ACK or NACK the request under the clarified v1.1.1 behavior, but it must preserve the Target's readiness for the subsequent ENTDAA procedure when the request has been accepted/raised. Multiple Hot-Joining Targets can participate in the arbitration/DAA process.

Linux v7.4-rc5 separates the hardware notification from the potentially sleepable DAA operation:

- Controller driver calls `i3c_master_queue_hotjoin(master)` from the event path.
- Core queues `master->hj_work` on the master's workqueue.
- `i3c_master_hj_work_fn()` checks `shutting_down` and invokes `i3c_master_do_daa()`.
- DAA obtains runtime PM and the bus maintenance lock before mutating address/device state.

The core exposes `i3c_master_enable_hotjoin()` and `i3c_master_disable_hotjoin()`. Hot-Join work must be cancelled/synchronized during master shutdown. Do not perform a complete DAA scan in a hard IRQ handler.

## 7. HDR modes and capability intersection

HDR is optional. The usable transfer mode is not determined by the controller register alone.

For Linux v7.4-rc5, the usable mode is the intersection of:

1. Controller capability (`master->this->info.hdr_cap`).
2. Bus-mode allowance (pure or mixed bus constraints).
3. Target capability (`BCR` advertises HDR capability and GETHDRCAP supplies mode bits).

The helper `i3c_device_get_supported_xfer_mode()` reports the result, and `i3c_dev_do_xfers_locked()` validates a requested non-SDR mode against the same result. The v7.4 fix [b968be9e](https://github.com/torvalds/linux/commit/b968be9e719302c6d74beb16224e9d956d26433d) made reporting and validation consistent. A mixed-limited or mixed-slow bus cannot use HDR modes because legacy I2C devices without the required spike filtering cannot be isolated from HDR traffic. Mixed-fast has a narrower permitted set than a pure I3C bus.

Do not infer HDR support from the controller IP version alone. Query the Target's capability and the bus configuration. The controller must implement the actual HDR framing, timing, command and CRC/termination requirements.

The HCI driver added HDR-DDR support in the v7.4 baseline. A driver should only request a mode reported by `i3c_device_get_supported_xfer_mode()` and should handle `-EOPNOTSUPP` cleanly.

## 8. Controller driver internals

### 8.1 DesignWare I3C master example

Pinned source: [`drivers/i3c/master/dw-i3c-master.c`](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/dw-i3c-master.c).

The DesignWare driver demonstrates the main responsibilities:

- Probe resources, clocks, resets, IRQ and runtime PM.
- Set up controller registers and hardware capability limits.
- Implement `bus_init()` and publish controller identity/capability with `i3c_master_set_info()`.
- Implement `do_daa()` by allocating transfer state, preparing the Device Address Table (DAT), enqueueing an ENTDAA command and waiting for completion.
- Implement CCC and private-transfer paths.
- Configure IBI state in the DAT and route IBI threshold events.
- Use the transfer queue/IRQ handler to complete requests.

The driver rejects ENTDAA through the ordinary `send_ccc_cmd` path because DAA has a dedicated controller callback and hardware sequence. This is a useful example of why the core API distinguishes DAA from arbitrary CCC transmission.

### 8.2 MIPI I3C HCI

Pinned source:

- [`drivers/i3c/master/mipi-i3c-hci/core.c`](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/mipi-i3c-hci/core.c)
- [`drivers/i3c/master/mipi-i3c-hci/dma.c`](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/mipi-i3c-hci/dma.c)

HCI uses command/response and transfer rings. The driver must coordinate ring producer/consumer state, DMA descriptors, IRQ processing and IBI status/data rings. This is where the lessons from DMAengine and xHCI become directly reusable:

- Descriptor ownership and producer/consumer pointers.
- DMA mapping device and direction.
- Memory ordering before publishing descriptors/doorbells.
- Ring stop and status polling before suspend.
- IRQ synchronization before freeing ring memory.
- IBI slot recycling only after the core's work item has completed.

Not every I3C controller uses DMA or DMAengine. The controller's own FIFO/ring architecture determines the implementation.

## 9. I3C hubs and virtual downstream buses

The v7.4 I3C pull introduced core APIs for I3C hub support. The generic core can represent downstream hub ports as virtual I3C master controllers. Transfers and CCCs are forwarded through the hub to the parent physical bus, and IBI state must be shared with the parent-facing descriptor so the physical controller can deliver the event to the correct logical client.

Pinned source:

- [`drivers/i3c/hub.c`](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/hub.c)
- [`include/linux/i3c/hub.h`](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/hub.h)
- [I3C hub API commit 9d60a0ea](https://github.com/torvalds/linux/commit/9d60a0eafae188d2189f03501681f7c8f9503404)

Important design points observed in the merged code:

- A virtual controller can register using a firmware node different from its parent device's node (`i3c_master_register_fwnode()`).
- Child Targets behind ports share the parent controller's dynamic-address space; the hub helper reserves Device Tree assigned addresses in the parent bus.
- Hub private transfers/CCCs/IBIs are forwarded through parent-facing descriptors.
- The virtual bus lock and parent bus lock can be nested. The core assigns lockdep classes by hub depth so legitimate parent/child lock nesting can be distinguished.
- Broadcast RSTDAA is not forwarded blindly through a virtual hub port because that could reset the hub's own parent-bus dynamic address.

The pull message says core support was being introduced while individual hub drivers were still being worked on. Do not infer that every I3C hub is supported by a complete in-tree driver merely because the generic hub core exists.

## 10. Controller Target mode: important mainline-status distinction

There are two meanings of “Target driver”:

1. **Peripheral/client driver:** a Linux driver for a sensor/PMIC/memory device that is a Target on a Controller-owned bus. This is supported by the v7.4-rc5 I3C core through `struct i3c_driver` and `struct i3c_device`.
2. **Linux controller operating in Target mode:** the local SoC/controller responds as an I3C Target to an external Controller. This requires a separate target-controller/function framework.

The second item is **not present in the pinned Linux v7.4-rc5 mainline baseline**. The historical [I3C target-mode v9 series](https://lkml.iu.edu/2403.1/00775.html) proposed a target-controller library, target-function library, configfs binding and TTY-over-I3C example. Treat that series as proposed/review history, not a released API. Do not write a v7.4-rc5 driver using `i3c_target_ctrl_*()` or `include/linux/i3c/target.h`; those interfaces are not in this baseline.

For a product needing local Target mode, verify the exact upstream branch and controller IP support first. If the framework is absent, the engineering task includes upstreaming/maintaining the target core and controller/function integration, not just adding a peripheral `struct i3c_driver`.

## 11. DMA, IOMMU and power-management failure modes

### 11.1 HCI short-read buffer overrun

The HCI controller writes complete 32-bit words. A read of a length not divisible by four can therefore write up to three bytes beyond the exact destination length unless the driver uses a safe bounce buffer and copies only the requested bytes back.

The v7.4 fix [b1a25e8e](https://github.com/torvalds/linux/commit/b1a25e8e143ef880450e6399fb0733b66a1c29f0) removed an incorrect condition that only used the bounce buffer when an IOMMU was present. The overrun is a controller transfer-width property, not an IOMMU property. The commit documents a SLUB redzone overwrite reproduced with IOMMU disabled.

**Debug:** test read lengths 1, 2, 3, 4, 5, 7 and 8; enable SLUB redzones/KASAN; test with IOMMU on and off; verify the mapped length, bounce-buffer size, copy-back length and unmap path.

### 11.2 HCI ring suspend ordering

The v7.4 fix [9796ccba](https://github.com/torvalds/linux/commit/9796ccba1254f6bd3b7e6b650ad28ffc56daf6e9) explains that clearing RUN/STOP and ENABLE in one write does not satisfy the HCI ring-stop sequence. The driver now clears RUN/STOP under the controller lock, polls until `RING_STATUS_RUNNING` clears, synchronizes the IRQ handler, drains any remaining IBI ring entries, disables interrupt signals and only then clears ENABLE.

**Debug:** reproduce suspend with an active transfer and pending IBI; trace ring status, IRQ in-flight state, IBI producer/consumer pointers and runtime-PM callbacks. A suspend callback must not free or power down ring resources while the controller or IRQ handler can still access them.

### 11.3 IBI free callback and runtime PM

The HCI fix [1570265b](https://github.com/torvalds/linux/commit/1570265b225757e3684a7c13c36915823f62675d) notes that `free_ibi()` can be called without a preceding successful `disable_ibi()` and without runtime PM resumed (for example, after resume failure or descriptor re-enumeration). The old path touched hardware through a helper that required runtime PM. The fix removes the device from the IBI lookup table under the controller lock and frees software resources without accessing powered-off registers.

**Engineering rule:** a teardown callback must know whether hardware is accessible. Do not assume that a prior disable callback always ran or that runtime PM is active.

### 11.4 MCTP I3C mutex error-path fix

[Commit 750eb5ab](https://github.com/torvalds/linux/commit/750eb5ab457e62e221a9c8521e2274f14c85b387) fixes `mctp_i3c_read()`: `netdev_alloc_skb()` can fail before `mi->lock` is acquired, so jumping to an error label that unconditionally unlocks the mutex was incorrect. The fix returns `-ENOMEM` directly. The commit says Clang's thread-safety analyzer detected the bug.

This is a small but valuable example: error labels must reflect the exact acquisition state of every lock/reference/resource. “All errors go to one cleanup label” is only safe when the cleanup label knows which resources were acquired.

## 12. Concurrency, locking and lifetime

| State/resource | Typical protection | Teardown requirement |
|---|---|---|
| Address slots and bus maintenance | I3C bus rw-semaphore: normal-use read lock, maintenance write lock | Stop new traffic before DAA/reset/address-table mutation |
| Per-device IBI configuration | `desc->ibi_lock` | Serialize request/enable/disable/free |
| Controller transfer queue and registers | Controller spinlock / IRQ-safe lock | Stop ring/engine, synchronize IRQ, then free queue state |
| IBI slots and callback work | Slot pool lock, workqueue, pending counter/completion | Disable source, drain callbacks, recycle slots, then free |
| Hot-Join and device registration work | Master workqueue | Mark shutting down and cancel/flush work synchronously |
| Runtime-PM references | PM usage count and callbacks | Balance every get/put, including failure paths |
| Hub parent/child routing | Hub routing mutex plus parent/virtual bus locks | Preserve lock order and address ownership across removal |

### 12.1 Normal-use versus maintenance lock

The core exposes `i3c_bus_normaluse_lock()` and `i3c_bus_maintenance_lock()` in this baseline. Conceptually, ordinary transfers/read-only state access use the read side; operations that can change the address map or device topology (DAA, reset and related maintenance) use the write side. A controller or hub driver must not bypass this serialization.

### 12.2 Safe controller removal sequence

A robust remove path should follow the hardware's requirements, but the proof obligations are:

1. Prevent new peripheral/client operations and Hot-Join scheduling.
2. Mark the master shutting down so queued DAA work cannot start new work.
3. Disable Hot-Join and Target event sources while registers are still powered.
4. Disable IBI generation for each client and drain pending IBI callbacks.
5. Stop accepting new controller transfers; complete or fail outstanding transfers exactly once.
6. Stop DMA/rings, synchronize the controller IRQ and any workqueues.
7. Unregister I3C and I2C children/adapter while any required shutdown I/O is still possible.
8. Release DMA mappings/buffers, IRQs, clocks, resets, regulators and MMIO in an order consistent with hardware dependencies.
9. Unregister the master and release final references.

The ADI I3C fix in the v7.4 pull explicitly moves IRQ release before master unregister because unregister can cause callbacks/teardown that must not race a live IRQ. This is a reminder to inspect each controller's exact order rather than copying a generic sequence blindly.

## 13. Debugging playbook

### Case A — I3C Target never appears after boot

1. Confirm controller probe, clocks, resets, power domain and IRQ.
2. Check `bus_init()` calls `i3c_master_set_info()`.
3. Verify RSTDAA, bus speed and ENTDAA command completion.
4. Check PID uniqueness and address-slot collisions.
5. Verify target's BCR/DCR/PID response and whether it has a static address.
6. Inspect firmware `reg` and `assigned-address`; validate with dt-schema.
7. Confirm controller DAT/ring/IRQ status and that core registration work ran.

### Case B — IBI is advertised but no callback arrives

1. Read BCR and confirm IBI request capability.
2. Confirm `i3c_device_request_ibi()` succeeded and slot count/payload size are sufficient.
3. Confirm `i3c_device_enable_ibi()` succeeded and ENEC/controller interrupt state is enabled.
4. Check controller IBI status/data ring and address-to-device mapping.
5. Verify `i3c_master_queue_ibi()` is called and slot work is not lost.
6. Check pool exhaustion, callback service time and pending count.
7. Ensure runtime PM/wakeup policy permits IBI while suspended.

### Case C — HDR transfer returns `-EOPNOTSUPP`

1. Check controller HDR capability.
2. Check target BCR HDR-capability bit and GETHDRCAP response.
3. Check bus mode: pure, mixed-fast, mixed-limited or mixed-slow.
4. Call `i3c_device_get_supported_xfer_mode()` and compare the bitmask with the requested mode.
5. Verify controller HCI/firmware implementation and transfer length/framing.

### Case D — IBI or DMA fails only after suspend/resume

1. Check HCI ring RUN/STOP and ENABLE sequencing.
2. Confirm ring stopped before IRQ synchronization and memory release.
3. Inspect IBI ring entries left at suspend.
4. Check runtime-PM references and whether `free_ibi()` touched powered-off registers.
5. Re-run short reads with IOMMU on and off and lengths not divisible by four.

### Case E — Mixed I2C/I3C bus works with one sensor but not the full board

1. Read every legacy I2C device's LVR and address.
2. Confirm bus mode/frequency is safe for the slowest legacy Target.
3. Check address-slot conflicts and 10-bit I2C limitations.
4. Check whether HDR is correctly disabled for the selected mixed-bus mode.
5. Verify pull-ups, bus capacitance, trace topology and hub port routing on the actual board.

## 14. Common failure modes

- Treating a PID as a dynamic address or caching a dynamic address permanently.
- Running DAA concurrently with ordinary transfers or hub forwarding.
- Ignoring I2C address slots/LVR when adding I3C targets.
- Assuming all CCCs are mandatory or supported by every Target.
- Requesting IBI without checking BCR or allocating enough slots.
- Freeing IBI payload/handler state before pending work is drained.
- Running DAA or CCC sequences in hard IRQ context.
- Assuming Hot-Join is an ordinary IBI from an already-addressed Target.
- Advertising HDR based only on controller capability.
- Assuming every controller uses DMAengine or the same DMA mapping device.
- Using a short HCI read buffer directly when the controller writes whole DWORDs.
- Disabling HCI rings without waiting for RUNNING to clear and synchronizing IRQs.
- Touching registers in `free_ibi()` after runtime resume failed.
- Confusing a Linux peripheral/client driver with a Linux controller operating in Target mode.
- Assuming generic hub core support means every hub device has a merged vendor driver.

## 15. Runnable lab

The companion [`lesson-23-i3c-lab`](lesson-23-i3c-lab/README.md) models address-slot ownership, PID ordering, preferred dynamic-address reservation, DAA maintenance exclusion, CCC error handling, IBI slot exhaustion/drain, Hot-Join, HDR capability intersection and shutdown.

Build and run:

```sh
cd masterclass/lessons/00-foundations/lesson-23-i3c-lab
make clean all
make test
make sanitize
```

Expected final line:

```text
SUMMARY: 29 checks, 0 failure(s)
```

The model uses a deterministic PID sort as a simplified arbitration result. It does not emulate SDA/SCL electrical behavior, real CCC framing, parity/T-bit, CRC, timing, controller registers, DMA, IOMMU, runtime PM or hardware IRQs. See the lab README and validation log for exact scope and tested environment.

## 16. Exercises

### Beginner

1. Decode a 48-bit PID into manufacturer/part-related fields using the helpers in `include/linux/i3c/device.h`.
2. Draw the RSTDAA → DISEC → static address assignment → ENTDAA → child registration sequence.
3. Explain why an I3C Target with no static address can still be discovered.
4. Identify which Device Tree cells describe an I3C Target PID and which property requests its dynamic address.

### Intermediate

1. Extend the C model to detect two Targets requesting the same preferred dynamic address and ensure no address is silently double-allocated.
2. Add a test for IBI free attempted while enabled and prove that the operation is rejected.
3. Add a mixed-fast bus case that permits HDR-DDR but rejects HDR-TSP, and compare it with pure and mixed-limited modes.
4. Trace `i3c_device_request_ibi()` and `i3c_device_disable_ibi()` in `drivers/i3c/device.c`; draw the lock and runtime-PM ownership at every error return.
5. Explain why `i3c_master_queue_hotjoin()` only queues work instead of running DAA in the controller IRQ handler.

### Advanced / senior

1. Review the HCI short-read bounce-buffer fix. Construct a test matrix for lengths 1–9 with IOMMU enabled and disabled; prove no byte beyond the requested destination is modified.
2. Review the HCI suspend-ring fix. Build a state diagram that includes RUN_STOP, RING_STATUS_RUNNING, IRQ active/inactive, pending IBI ring entries and ENABLE. Identify every race if the order changes.
3. Design an I3C hub with two downstream virtual buses and a shared parent dynamic-address space. Define address reservation, parent/child lock ordering, IBI descriptor sharing and removal semantics.
4. Design a firmware update path for a DSP management target: use I3C for discovery/control/status, mailbox/RPMsg for firmware handshake and shared-memory/DMA for bulk payload. Explain why sending the whole image as a series of I3C private transfers may be a poor architecture.
5. For a SoC with I3C HCI, IOMMU, runtime PM and wake-capable IBI, prove the ordering of ring stop, IRQ synchronization, IBI drain, DMA unmap, clock/power-domain collapse and resume reinitialization.
6. Assess the historical I3C Target-mode v9 series. Identify which controller and function abstractions are required, why it is not interchangeable with `struct i3c_driver`, and what must be validated before proposing a rebase to a current mainline tree.

## 17. References

### Linux v7.4-rc5 source

- [I3C core/master](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master.c)
- [I3C device core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/device.c)
- [Master/controller API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/master.h)
- [Device/client API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/device.h)
- [DesignWare I3C controller](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/dw-i3c-master.c)
- [MIPI I3C HCI core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/mipi-i3c-hci/core.c)
- [MIPI I3C HCI DMA](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/master/mipi-i3c-hci/dma.c)
- [I3C hub core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i3c/hub.c)
- [I3C hub API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i3c/hub.h)
- [Generic I3C Device Tree binding](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/devicetree/bindings/i3c/i3c.yaml)
- [DesignWare I3C Device Tree binding](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/devicetree/bindings/i3c/snps%2Cdw-i3c-master.yaml)
- [I3C master driver API documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/i3c/master-driver-api.rst)
- [I3C device driver API documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/i3c/device-driver-api.rst)

### Selected merged commits and review history

- [I3C v7.4 merge 3ad1536d](https://github.com/torvalds/linux/commit/3ad1536d831a104b4134924d418b072b3f175e81)
- [I3C hub API 9d60a0ea](https://github.com/torvalds/linux/commit/9d60a0eafae188d2189f03501681f7c8f9503404)
- [HDR mode capability intersection b968be9e](https://github.com/torvalds/linux/commit/b968be9e719302c6d74beb16224e9d956d26433d)
- [HCI ring suspend ordering 9796ccba](https://github.com/torvalds/linux/commit/9796ccba1254f6bd3b7e6b650ad28ffc56daf6e9)
- [HCI short-read bounce buffer b1a25e8e](https://github.com/torvalds/linux/commit/b1a25e8e143ef880450e6399fb0733b66a1c29f0)
- [HCI IBI free/runtime-PM fix 1570265b](https://github.com/torvalds/linux/commit/1570265b225757e3684a7c13c36915823f62675d)
- [MCTP I3C mutex error-path fix 750eb5ab](https://github.com/torvalds/linux/commit/750eb5ab457e62e221a9c8521e2274f14c85b387)
- [Historical I3C Target-mode v9 proposal, March 2024](https://lkml.iu.edu/2403.1/00775.html) — not present in v7.4-rc5 mainline.

## 18. Knowledge check

You are ready to proceed when you can answer, without looking at the lesson:

- Why is PID not the same as a dynamic address?
- Why does the core reserve I2C addresses before DAA?
- Why is DAA protected by the bus maintenance lock?
- Why are IBI slots preallocated and drained before free?
- Why does Hot-Join schedule work instead of doing DAA in hard IRQ context?
- Why is HDR support the intersection of controller, bus and Target capabilities?
- Why can an HCI read overrun a buffer even when no IOMMU is enabled?
- Why is the v7.4-rc5 I3C peripheral-driver API not the same thing as a controller Target-mode API?
- What must be stopped and synchronized before controller removal?
