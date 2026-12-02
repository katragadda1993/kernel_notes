# Lesson 21 — I2C/SMBus: Adapter and Client Drivers, Transfers, DMA, Recovery and Lifetime

**Track:** Foundations → Bus frameworks → Driver lifecycle  
**Study time:** 90–120 minutes  
**Pinned baseline:** Linux **v7.4-rc5**, commit fe6ff8d5d675c01793b9f051d16055dd4aa75244  
**Prerequisites:** Lessons 14–20: DMA, DMAengine, platform drivers, IRQs, PM, PCIe and USB.

## Learning objectives

You should be able to distinguish controller/adapter and peripheral/client drivers; decode START, repeated START, STOP, ACK/NACK, stretching and arbitration; choose raw I2C or SMBus APIs; trace a client transfer through core locking and controller FIFO/DMA; advertise functionality and quirks accurately; understand firmware enumeration and mux adapters; handle timeout, recovery and runtime PM; use DMA-safe message buffers and the correct DMA mapping device; and prove safe probe-failure/remove lifetimes.

## 1. Engineering motivation and documented history

I2C is a two-wire, open-drain serial bus for inter-IC control. SDA carries data and SCL carries clock. Multiple devices share the wires, reducing pin count and board routing. Pull-ups establish the high level; devices actively pull a line low.

The NXP UM10204 specification records the original I2C specification release in **1982**. Later revisions added faster modes and clarified electrical/timing requirements. Reference: [NXP UM10204, I2C-bus specification and user manual](https://www.nxp.com/docs/en/user-guide/UM10204.pdf).

Linux separates two responsibilities:

- An **adapter driver** controls a physical I2C controller and publishes bus segments as **struct i2c_adapter**.
- A **client driver** implements one peripheral represented by **struct i2c_client**.

A Qualcomm GENI, DesignWare, i.MX LPI2C or GPIO bit-banged controller can host unrelated PMIC, codec, sensor, EEPROM and touchpad drivers. Peripheral drivers should not know the controller's FIFO registers or IRQ layout. The [Linux I2C/SMBus documentation pinned to v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/i2c.rst) describes this split.

## 2. Electrical and wire protocol

### 2.1 Open-drain behavior

- A device drives a line low or releases it; it does not normally drive the bus high.
- Pull-up resistance and total bus capacitance determine rise time.
- Weak pull-ups or excessive capacitance make edges too slow.
- Excessively strong pull-ups increase sink current and can violate low-level current limits.
- Different I/O voltage domains may require a compatible level shifter.

A board label saying 1.8 V or 3.3 V is not enough. Verify controller/target pin limits, pull-up rail, level shifting, rise/fall time and capacitance.

### 2.2 START, repeated START, STOP, ACK and NACK

~~~text
SCL  ───────┐   ┌─┐ ┌─┐ ┌─┐   ┌─┐ ┌─┐ ─────
            └───┘ └─┘ └─┘ └───┘ └─┘
SDA  ───────┐  address + W  register  ┌── address + R ─ data ─
            └─ START ────────────────┘  repeated START       STOP
~~~

- **START:** SDA transitions high-to-low while SCL is high.
- **Repeated START:** another START occurs without releasing the bus with STOP. Common between register-index write and data read.
- **STOP:** SDA transitions low-to-high while SCL is high.
- **ACK:** receiver pulls SDA low during the ninth clock.
- **NACK:** receiver leaves SDA high during the ninth clock. A final-byte NACK is normal; an address-phase NACK often means no target acknowledged.

A 7-bit address phase sends seven address bits plus R/W. Linux stores the **unshifted 7-bit address** in client and message structures. Example: target address 0x1a appears on the wire as 0x34 for write and 0x35 for read; Device Tree and Linux code still use 0x1a.

A common register read is START → address/write → register index → repeated START → address/read → data → master NACK on final byte → STOP. Represent it as two messages in one i2c_transfer(). Splitting write and read into two calls normally inserts STOP and can change device behavior.

### 2.3 Arbitration and clock stretching

With wired-AND open-drain signaling, a master transmitting logical 1 but observing SDA low while SCL is high loses arbitration. It must stop driving the bus. Linux commonly represents this as -EAGAIN, which the core may retry within the adapter retry/timeout policy.

A target may hold SCL low while completing internal work. The controller must honor stretching when the topology requires it. Disabling stretch detection can produce corrupted data or spurious NACKs when a bridge/serializer is still forwarding a remote transaction.

### 2.4 Common speed modes

| Mode | Nominal maximum |
|---|---:|
| Standard-mode | 100 kbit/s |
| Fast-mode | 400 kbit/s |
| Fast-mode Plus | 1 Mbit/s |
| High-speed mode | 3.4 Mbit/s |
| Ultra Fast-mode | 5 Mbit/s (unidirectional) |

A declared bus frequency is not proof that timing is met. Controller clock source, divider rounding, SCL high/low counts, SDA hold, rise/fall time, filters, pull-ups and stretching all matter.

## 3. Linux object model and enumeration

~~~text
SoC / PCI / USB controller
          |
     adapter driver
          | publishes
   struct i2c_adapter
          | enumerates firmware children / mux channels
   struct i2c_client  ---- matched by ----  struct i2c_driver
~~~

| Object | Responsibility |
|---|---|
| struct i2c_adapter | One bus segment and transfer algorithm |
| struct i2c_algorithm | Controller operations: xfer, smbus_xfer, functionality, optional target callbacks |
| struct i2c_client | One peripheral at an address |
| struct i2c_driver | Peripheral probe/remove/PM and matching |
| struct i2c_msg | One read/write message in a combined transfer |
| struct i2c_adapter_quirks | Controller limits: message count/length, repeated START, etc. |

An I2C controller is commonly a platform device described by DT or ACPI. A USB-to-I2C bridge may expose an adapter from a USB driver. The peripheral is a separate client.

### 3.1 Device Tree example

~~~dts
i2c2: i2c@12340000 {
        compatible = "acme,soc-i2c";
        reg = <0x12340000 0x1000>;
        interrupts = <GIC_SPI 84 IRQ_TYPE_LEVEL_HIGH>;
        clocks = <&gcc I2C2_CORE_CLK>;
        resets = <&gcc I2C2_RESET>;
        clock-frequency = <400000>;
        #address-cells = <1>;
        #size-cells = <0>;
        status = "okay";

        codec@1a {
                compatible = "acme,audio-codec";
                reg = <0x1a>;
                reset-gpios = <&tlmm 42 GPIO_ACTIVE_LOW>;
                AVDD-supply = <&vreg_codec_analog>;
                DVDD-supply = <&vreg_codec_digital>;
        };
};
~~~

The reg value is the 7-bit address, not an 8-bit address byte. The controller node describes adapter hardware; the child describes a peripheral. Binding schemas define allowed properties.

### 3.2 Enumeration and binding

1. Firmware enumeration creates the controller device.
2. The platform/PCI/USB controller driver initializes registers, clocks, reset, IRQ and optional DMA.
3. It fills struct i2c_adapter and registers it with i2c_add_adapter(), i2c_add_numbered_adapter() or devm_i2c_add_adapter().
4. I2C core enumerates firmware-described child clients.
5. Driver core matches each client against OF, ACPI or I2C ID tables.
6. The peripheral driver's probe runs.

I2C does not provide safe generic hardware discovery. Do not scan every address on a production bus and assume a quick command is harmless. Targets may have side effects, reserved addresses, write-only behavior or stateful commands.

### 3.3 Bus numbers and muxes

- Use i2c_add_adapter() when a dynamic bus number is appropriate.
- Use i2c_add_numbered_adapter() only when a stable number is a real platform requirement.
- Prefer firmware references and adapter lookup by firmware node over assuming a controller is always /dev/i2c-2.

A mux creates child adapters for downstream segments. A child transfer selects the mux channel and then uses the parent controller. Understand root-adapter versus segment locking before adding custom locking.

## 4. Client APIs: raw I2C versus SMBus

### 4.1 Raw combined transfer

~~~c
static int acme_read_reg(struct i2c_client *client, u8 reg, u8 *value)
{
        struct i2c_msg msgs[2] = {
                {
                        .addr = client->addr,
                        .flags = 0,
                        .len = 1,
                        .buf = &reg,
                },
                {
                        .addr = client->addr,
                        .flags = I2C_M_RD,
                        .len = 1,
                        .buf = value,
                },
        };
        int ret;

        ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
        if (ret < 0)
                return ret;
        if (ret != ARRAY_SIZE(msgs))
                return -EIO;

        return 0;
}
~~~

Semantics:

- i2c_transfer() returns negative errno or the number of messages completed.
- A positive short count is not full success. Check for exactly the requested count.
- i2c_transfer() acquires the adapter lock; normal clients must not call __i2c_transfer().
- One call preserves the combined transfer boundary.

### 4.2 SMBus helpers

Use SMBus helpers only when the peripheral protocol is SMBus:

- i2c_smbus_read_byte_data()
- i2c_smbus_write_byte_data()
- i2c_smbus_read_word_data()
- i2c_smbus_read_block_data()
- i2c_smbus_read_i2c_block_data()

SMBus defines command protocols and a maximum 32-byte block. I2C block and SMBus block operations are not interchangeable. An emulated block read is valid only for a device that documents a linear register region.

Check adapter capability with i2c_check_functionality(). For raw I2C, check I2C_FUNC_I2C. If a client uses 10-bit addressing, also require I2C_FUNC_10BIT_ADDR; a controller supporting raw I2C does not automatically support 10-bit address cycles.

Return conventions:
- i2c_transfer() returns message count or negative errno.
- i2c_smbus_xfer() returns zero or negative errno. Read-byte/word helpers return the data value or negative errno; write helpers return zero or negative errno.
- Read-block helpers commonly return byte count or negative errno.

Linux v7.4 includes a safer SMBus block-read API transition that accepts the destination buffer length and returns -EMSGSIZE if the target reports more data than the buffer can hold. Never allocate a short buffer and assume the target will behave.

### 4.3 Functionality and adapter quirks

The adapter functionality() callback returns I2C_FUNC_* bits. It must describe real controller capability, not only what one board uses.

The core also checks adapter quirks: maximum message count, maximum read/write length, combined write-then-read limits, no repeated START, no clock stretching and zero-length restrictions.

If hardware cannot perform a legal message/flag combination, reject it with -EOPNOTSUPP. Never silently alter the protocol.

## 5. Call-path walkthrough

### 5.1 Client register read

~~~text
Peripheral driver
  acme_read_reg()
    i2c_transfer(adapter, msgs, 2)
      acquire adapter segment lock
      __i2c_transfer()
        check suspended state and adapter quirks
        optional arbitration-loss retry loop
        adapter->algo->xfer() [master_xfer alias remains for compatibility]
          controller FIFO/DMA/IRQ/polling path
            START + address/write + register
            repeated START + address/read
            receive data, STOP
      release adapter segment lock
    verify returned message count == 2
~~~

Pinned source:
- [i2c_transfer() and __i2c_transfer(), v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-base.c#L2300) and [i2c_transfer() wrapper](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-base.c#L2372)
- [i2c_algorithm and adapter structures](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i2c.h#L530)
- [i.MX LPI2C controller implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/busses/i2c-imx-lpi2c.c#L783)

### 5.2 SMBus transfer

~~~text
i2c_smbus_read_byte_data(client, command)
  i2c_smbus_xfer()
    acquire adapter lock
    __i2c_smbus_xfer()
      validate parameters
      trace SMBus request
      use native adapter->algo->smbus_xfer() if available
      otherwise emulate SMBus protocol as I2C messages
        __i2c_transfer()
    release adapter lock
~~~

Pinned source: [SMBus core and emulation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-smbus.c#L331).

### 5.3 Adapter registration/removal

The adapter driver initializes hardware before publishing the adapter. Registration may create clients and invoke their probe functions immediately. Every field needed by a client transfer must be valid before adapter registration.

On failure after registration, remove the adapter first so clients stop using it, then release DMA channels, IRQs, clocks, power and private state in the required order. Never free private state while a transfer callback can still reach it.

Pinned source: [i2c_add_adapter(), i2c_add_numbered_adapter() and i2c_del_adapter(), v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-base.c#L1668).

## 6. Client-driver example: codec or sensor

A conventional register map commonly uses regmap:

~~~c
static const struct regmap_config acme_regmap_config = {
        .reg_bits = 8,
        .val_bits = 8,
        .max_register = 0xff,
};

struct acme_codec {
        struct regmap *regmap;
};

static int acme_codec_probe(struct i2c_client *client)
{
        struct acme_codec *priv;
        unsigned int chip_id;
        int ret;

        if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
                return dev_err_probe(&client->dev, -EOPNOTSUPP,
                                     "adapter lacks raw I2C support\n");

        priv = devm_kzalloc(&client->dev, sizeof(*priv), GFP_KERNEL);
        if (!priv)
                return -ENOMEM;

        priv->regmap = devm_regmap_init_i2c(client, &acme_regmap_config);
        if (IS_ERR(priv->regmap))
                return dev_err_probe(&client->dev, PTR_ERR(priv->regmap),
                                     "failed to create regmap\n");

        ret = regmap_read(priv->regmap, 0x00, &chip_id);
        if (ret)
                return dev_err_probe(&client->dev, ret,
                                     "failed to read chip ID\n");

        if (chip_id != 0x42)
                return dev_err_probe(&client->dev, -ENODEV,
                                     "unexpected chip ID 0x%x\n", chip_id);

        i2c_set_clientdata(client, priv);
        return 0;
}
~~~

A production codec driver normally integrates with ASoC, regulator/clock/reset frameworks, IRQ handling, runtime PM and firmware if applicable. Do not invent private sysfs ABI for controls that belong in ALSA controls or an existing subsystem.

Probe should validate required capabilities and hardware identity. A failed probe must leave no active transfer, IRQ, DMA request, clock or regulator reference.

## 7. Adapter-driver implementation

An adapter driver owns controller registers, FIFO, interrupt state, DMA channels and recovery logic. The controller is often a platform device.

Conceptual v7.4-rc5 skeleton:

~~~c
static int acme_i2c_xfer(struct i2c_adapter *adap,
                         struct i2c_msg *msgs, int num)
{
        struct acme_i2c *i2c = i2c_get_adapdata(adap);
        int ret, i;

        ret = pm_runtime_resume_and_get(i2c->dev);
        if (ret < 0)
                return ret;

        ret = acme_wait_bus_idle(i2c);
        if (ret)
                goto out_pm;

        for (i = 0; i < num; i++) {
                if (i && !(msgs[i].flags & I2C_M_NOSTART)) {
                        ret = acme_issue_repeated_start(i2c);
                        if (ret)
                                goto abort;
                }

                ret = acme_transfer_one_message(i2c, &msgs[i]);
                if (ret)
                        goto abort;
        }

        ret = num; /* number of messages completed */
        goto out_pm;

abort:
        acme_abort_and_restore_controller(i2c);
out_pm:
        pm_runtime_put_autosuspend(i2c->dev);
        return ret;
}

static u32 acme_i2c_functionality(struct i2c_adapter *adap)
{
        return I2C_FUNC_I2C | I2C_FUNC_SMBUS_EMUL;
}

static const struct i2c_algorithm acme_i2c_algorithm = {
        .xfer = acme_i2c_xfer,
        .functionality = acme_i2c_functionality,
};
~~~

This is architectural pseudocode, not a complete controller driver. A real implementation must handle message flags, 7/10-bit addressing, repeated START, final NACK, STOP, stretching, FIFO thresholds, interrupts, completion timeouts, arbitration loss, bus recovery, runtime PM and all supported quirks.

The v7.4-rc5 header introduces preferred .xfer and .xfer_atomic names while retaining union aliases .master_xfer and .master_xfer_atomic for compatibility. New code should use .xfer; older trees may expose only the legacy spelling.

### 7.1 Adapter registration

Before devm_i2c_add_adapter() or i2c_add_adapter():

- initialize adap.owner, adap.algo, adap.dev.parent, name and quirks;
- associate private data with i2c_set_adapdata();
- make registers, IRQ, clocks, reset and PM state usable;
- initialize bus recovery information;
- ensure DMA channels and IOMMU mapping device are correct if DMA is used.

Registration can trigger client enumeration and probe. A client can issue a transfer before controller probe returns. Treat adapter registration as publication of a live service.

## 8. DMA, FIFO and IOMMU integration

I2C transfers are often short, so PIO/FIFO is usually simpler for small messages. Some controllers use DMA above a threshold.

1. DMA only from a buffer safe for the DMA API.
2. Respect I2C_M_DMA_SAFE; do not DMA from a stack buffer or arbitrary caller buffer.
3. i2c_get_dma_safe_msg_buf() can provide a DMA-safe message buffer in process context; pair it with i2c_put_dma_safe_msg_buf() and report whether transfer succeeded.
4. Map/unmap through the correct DMA device. If a DMAengine channel has a per-channel IOMMU device, use dmaengine_get_dma_device(chan), not an assumption that chan->device->dev is always the mapping device.
5. Stop/synchronize DMA before unmapping or freeing buffers.
6. DMA completion is not automatically equivalent to I2C bus completion. The controller may still need to finish final byte, NACK, STOP and bus-idle transition.
7. For RX, verify final-byte NACK/STOP sequencing and DMA residue before reporting success.

The v7.4 i.MX LPI2C driver checks message length and I2C_M_DMA_SAFE, and maps through dmaengine_get_dma_device().

Pinned sources:
- [i.MX LPI2C DMA mapping change](https://github.com/torvalds/linux/commit/4906001042f89cc98f3b310254ab48a16132b17e)
- [DMA-safe I2C message helpers](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i2c.h#L996)
- [i.MX LPI2C transfer/DMA selection](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/busses/i2c-imx-lpi2c.c#L1047)

### 8.1 Practical SoC examples

- **Audio codec control:** I2C configures codec registers, PLLs, mixers and amplifiers; sample data normally travels over I2S/TDM/SoundWire and DMA, not continuous I2C payload.
- **Camera sensor:** I2C programs sensor registers while CSI-2 carries pixels. A GMSL serializer/deserializer may stretch SCL while forwarding remote transactions.
- **PMIC:** I2C controls rails, power sequencing and shutdown/restart. A late shutdown path may need explicitly supported atomic transfer; this does not make ordinary I2C calls safe in a hard IRQ.
- **DSP firmware:** I2C may configure a DSP or codec, but high-throughput shared memory/IPC belongs to DMA, mailbox, RPMsg or another data path.
- **PCIe/FPGA management:** an I2C controller may sit behind a PCIe bridge or be exposed by an FPGA. Reset/removal must quiesce transfers before BAR/MMIO or DMA resources disappear.
- **Interconnect/NoC:** if the controller binding exposes an interconnect path, a platform driver may need a bandwidth/clock vote around DMA or FIFO bursts. I2C register traffic is usually low bandwidth, so do not add a vote without platform evidence; when one exists, balance it with runtime PM and transfer teardown.

## 9. Timeouts, errors and recovery

### 9.1 Important error codes

| errno | Typical I2C meaning |
|---|---|
| -EAGAIN | Arbitration lost; core may retry |
| -ENXIO | Address phase did not receive ACK |
| -EREMOTEIO | Data phase was not acknowledged on controllers that distinguish it |
| -EREMOTEIO | Data phase was not acknowledged on controllers that distinguish it |
| -ETIMEDOUT | Controller/transfer exceeded timeout |
| -EBUSY | Bus remained busy beyond allowed limit |
| -EOPNOTSUPP | Requested operation/flags unsupported |
| -EBADMSG | SMBus PEC mismatch |
| -EPROTO | Target response violates protocol, e.g. invalid block length |
| -ESHUTDOWN | Adapter is suspended |
| -EINVAL | Invalid request rejected before I/O |

See [I2C/SMBus fault-code documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/i2c/fault-codes.rst).

Do not collapse every fault into -EIO. The I2C core uses -EAGAIN to identify arbitration loss and may retry it. Distinguish absent hardware (-ENXIO/-ENODEV), unsupported protocol (-EOPNOTSUPP) and controller timeout (-ETIMEDOUT).

### 9.2 Dynamic transfer timeouts in v7.4

A fixed one-second timeout is too generous for a tiny register read and can be too short for a large transfer at low bus frequency with clock stretching.

The v7.4 I2C core adds i2c_update_timeout(). It estimates wire time from about nine clock bits per byte (eight data plus ACK), bus frequency, a caller-supplied safety factor and a minimum floor. A userspace-configured adapter timeout takes precedence. The helper is conditional on CONFIG_I2C_DYNAMIC_TIMEOUT; when disabled it is a no-op stub.

Qualcomm GENI uses a 10x safety margin and a 300 ms floor for stretching and faulty devices that hold SCL low. This is controller policy, not a universal timeout.

Sources:
- [Core helper commit 6d49edd9](https://github.com/torvalds/linux/commit/6d49edd9a348b2d6549dac420152d30aeb970953)
- [Qualcomm GENI dynamic timeout commit 02d9f7b8](https://github.com/torvalds/linux/commit/02d9f7b8324d3a09b01c9a4c0ab0e6846e6691dc)
- [v7.4-rc5 core implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-base.c#L2016)

### 9.3 Stuck-bus recovery

Symptoms include SDA stuck low after a target resets mid-byte, SCL stuck low, BUS_BUSY forever, or transfers failing until controller/peripheral reset.

An adapter may provide i2c_bus_recovery_info. Generic SCL recovery can switch pinctrl to GPIO, pulse SCL and attempt STOP when electrical state permits. Some controllers provide hardware recovery.

Coordinate recovery with controller state and any other master. Do not bit-bang GPIO while the controller actively drives the pins. If target is unpowered, shorted or holding SCL low electrically, software pulses may not recover it.

### 9.4 Error-path checklist

- Did controller generate STOP or reset its state machine?
- Was IRQ acknowledged and completion reinitialized?
- Was DMA terminated/synchronized before unmap?
- Was runtime PM balanced on every exit?
- Was adapter lock released?
- Did controller report correct errno?
- Can a subsequent known-good transfer succeed?
- Was target reset/power sequencing required?

## 10. Concurrency, PM and lifetime

**Adapter/client concurrency:** I2C core serializes normal transfers through adapter/segment locks. Avoid a second lock order that deadlocks against IRQ threads, mux selection or runtime-PM callbacks. Protect client software state with an appropriate mutex; the adapter lock does not protect state outside a transfer.

**IRQ context:** normal I2C client APIs may sleep. Do not call i2c_transfer() from a hard IRQ. Use a threaded IRQ or workqueue. Optional adapter atomic callbacks serve the core's explicitly marked atomic-transfer mode; they do not make arbitrary client calls safe in generic atomic context.

**Runtime PM:** controller transfer callbacks commonly obtain a runtime-PM reference, enable clocks/resets, transfer and put autosuspend. System suspend must prevent new transfers before clocks or power domains disappear. Use i2c_mark_adapter_suspended()/i2c_mark_adapter_resumed() where appropriate.

**Probe/remove lifetime:** adapter registration may synchronously create clients and invoke probe. On adapter removal:
1. Stop new transfer requests and prevent new client probes.
2. Unregister adapter and let client devices unbind.
3. Ensure active transfers/callbacks completed.
4. Terminate/synchronize DMA before unmapping.
5. Release IRQs before unmapping registers.
6. Balance PM, clock, reset, regulator and interconnect references.
7. Free private adapter state only after no transfer callback can reach it.

devm_ handles cleanup but does not replace asynchronous DMA/IRQ/callback synchronization.

## 11. Debugging workflow

### Software inspection

~~~sh
# List adapters
i2cdetect -l

# Enumerated clients and driver bindings
ls -l /sys/bus/i2c/devices/
readlink /sys/bus/i2c/devices/2-001a/driver

# Adapter functionality and transfer tracing
cat /sys/kernel/debug/tracing/available_events | grep '^i2c:'
echo 1 > /sys/kernel/tracing/events/i2c/i2c_transfer/enable
cat /sys/kernel/tracing/trace_pipe
~~~

Use the actual bus/client path. Debugfs/tracing may not be enabled.

### Electrical inspection

Use a logic analyzer or oscilloscope to verify idle levels/pull-up voltage, START/STOP, 7-bit address and R/W bit, ACK/NACK, repeated START versus STOP, SCL frequency/stretching, rise/fall time/ringing, and whether the target releases lines after reset/power collapse.

### Avoid unsafe probing

i2cdetect may issue SMBus quick commands or other transactions not harmless to every device. Do not scan a production PMIC, EEPROM, codec or camera bus without confirming exact command effects and ownership. Never use i2cset or raw /dev/i2c-* concurrently with a bound kernel driver unless the device/test plan explicitly permits it.

### Debugging scenarios

**A — Codec ID read returns -ENXIO:** check rails/reset, pinmux, bus/segment, 7-bit address conversion, pull-ups and waveform ACK. Confirm controller clock and target reset. Do not shift 0x1a to 0x34 in DT.

**B — Register read returns stale/shifted bytes:** capture whether it uses repeated START. Check stretching, divider rounding, SDA hold/rise time and FIFO thresholds. Ensure client does not split combined transfer into two calls.

**C — Camera init intermittently reads garbage behind GMSL:** inspect whether deserializer stretches SCL while remote sensor responds. Compare controller stretch enable/timing with tunnel latency. Qualcomm CCI v7.4 fix is a concrete precedent.

**D — Adapter probe fails after a client has transferred and DMA/clock refs leak:** audit paths after adapter registration. Client probing can transfer before controller probe returns. On later failure remove adapter/clients first, then release lazily acquired DMA channels, IRQs, PM and clocks.

## 12. Upstream archaeology and trends

### 12.1 Current status checked 2026-12-02 13:18 IST

Official [kernel.org release index](https://www.kernel.org/) lists:
- Mainline **7.4-rc5** (2026-11-29)
- Stable **7.3.7** (2026-11-30)
- LTS **6.18.66** and **6.12.120** (2026-11-30)
- LTS **6.6.163** and **6.1.193** (2026-11-23)
- **5.15.227** and **5.10.276** marked EOL (2026-12-01)
- Latest listed linux-next **next-20261201** (2026-12-01)

Previous checkpoint: **2026-12-02 00:14 IST**, mainline head **693c2e04e3f1**. Fresh mainline commit search still returns 693c2e04e3f1 as newest visible commit. **No new Linus mainline merge after the previous checkpoint was identified.**

The linux-next tag/date is confirmed, but its browse endpoint returned HTTP 403; individual linux-next changes are not claimed as inspected.

### 12.2 v7.4 I2C merges — merged baseline, not new deltas

Current v7.4-rc5 includes two I2C pull requests:

1. [I2C v7.4 part 1 pull](https://lkml.iu.edu/2610.2/12065.html), merged as [bb436f2a8568](https://github.com/torvalds/linux/commit/bb436f2a8568d14f176475c79b0d5069f0a6f9e3). Includes SMBus block-read buffer safety, ACPI DMA-safe buffers, qcom-cci timing/clock-stretch updates, i.MX LPI2C DMA mapping-device selection, DesignWare FIFO threshold tuning and Novatek NT72676 controller support.
2. [I2C v7.4 part 2 pull](https://lists.openwall.net/linux-kernel/2026/10/25/895), merged as [25e7ab89f477](https://github.com/torvalds/linux/commit/25e7ab89f4774b0f842cee0e8a20c11f755924d5). Adds dynamic transfer timeouts, i.MX transfer-mode support, DesignWare block-read queueing, ACPI adapter-reference cleanup, IRQ/MMIO ordering in sh_mobile and a Rust I2C reference-safety fix.

Selected changes:

- **Dynamic timeout — merged mainline:** [core helper 6d49edd9](https://github.com/torvalds/linux/commit/6d49edd9a348b2d6549dac420152d30aeb970953) replaces one static budget with per-transfer budget based on bytes, bus frequency, safety factor and floor. [GENI use 02d9f7b8](https://github.com/torvalds/linux/commit/02d9f7b8324d3a09b01c9a4c0ab0e6846e6691dc) applies it to FIFO, SE-DMA and GPI transfers. Disabled config preserves static timeout; userspace I2C_TIMEOUT override takes precedence. Validate short/long transfers, stretching, arbitration retry and zero frequency.
- **DMA mapping device — merged mainline:** [i.MX LPI2C 49060010](https://github.com/torvalds/linux/commit/4906001042f89cc98f3b310254ab48a16132b17e) uses dmaengine_get_dma_device(chan) for map/unmap so per-channel IOMMU domains are respected. Validate actual channel device, map/unmap pairing and IOMMU faults.
- **SCL stretching — merged mainline:** [Qualcomm CCI 0265dfc5](https://github.com/torvalds/linux/commit/0265dfc5d2a8de303561ced996c46b38f95cb4ef) enables stretching because a GMSL serializer/deserializer can ACK locally but hold SCL while remote camera transaction completes. Without stretching, reads may be corrupt and writes dropped. This is controller-specific evidence, not proof every CCI revision needs identical timing.
- **SMBus block-read safety — merged mainline:** [68f38264](https://github.com/torvalds/linux/commit/68f382641f8c8034a7867f7ece8e29ca1ce18601) adds caller buffer-size checking and -EMSGSIZE for oversized responses. Review client buffer sizes and compatibility macro use when backporting.
- **Rust I2C safety — merged mainline:** [f0e53c16](https://github.com/torvalds/linux/commit/f0e53c16b1562f06775e46ceb263b72785363674) removes an unsound TryFrom<&Device> to &I2cClient conversion. New Rust abstractions must preserve C type/lifetime invariants.

### 12.3 Recent proposals/review — not merged

1. **Rockchip atomic polling/shutdown — proposed, reviewed:** [patch thread](https://lore-kernel.gnuweeb.org/linux-i2c/20261127-rk3x-atomic-transfer-fix-v1-1-076c94c07241%40collabora.com/). On RK3576 Sige5 shutdown, disable_irq() waits for another CPU through irq_work_sync() while the polling path holds a lock involved in IRQ serialization. Proposed one-line change uses disable_irq_nosync(); an already-running handler is serialized by controller lock. Heiko Stübner supplied Reviewed-by and noted CONFIG_DEBUG_ATOMIC_SLEEP should expose the sleepable call. Still proposal. Do not generalize disable_irq_nosync() to normal remove paths where in-flight handlers must be synchronized.
2. **R-Car DMA release on late probe failure — proposed/review:** [patch and review](https://lore-kernel.gnuweeb.org/linux-i2c/rc-b1-20261110-vc-182-eee62ef398fd%40gmail.com/). Clients can transfer during i2c_add_numbered_adapter() registration and lazily acquire DMA channels. If later Host Notify client creation fails, error path removes adapter but did not release channels before freeing private state. Proposed fix releases DMA after adapter deletion. Geert Uytterhoeven questioned the stated pre-Gen3 trigger because those controllers do not support DMA; scenario needs clarification and hardware/DT evidence. Not accepted or validated.
3. **IMG-SCB runtime-PM clock cleanup — proposed:** [patch](https://lore-kernel.gnuweeb.org/linux-i2c/20261126140522.3991135-1-congnt264%40gmail.com/). If adapter registration fails after init drops runtime-PM reference with autosuspend, pm_runtime_disable() can cancel timer while clocks remain enabled. Proposal disables runtime PM, checks suspended state and invokes runtime suspend when needed. No maintainer reply visible in inspected thread.

### 12.4 Evidence-backed trend observations

1. **Timeout policy is becoming transfer-aware — high confidence.** Core helper and GENI use message length and bus frequency with safety margin, user override and controller policy.
2. **I2C DMA is part of the broader DMA/IOMMU device model — high confidence.** i.MX LPI2C uses per-channel DMA device; R-Car review highlights lazy channel acquisition and failed-probe lifetime. Audit mapping device, termination, unmap and channel release together.
3. **Electrical behavior must be represented in controller programming — high confidence.** Qualcomm CCI's merged SCL-stretch fix and clock-map tolerance review show remote-target latency and clock-rate rounding can affect camera register correctness.
4. **Adapter lifecycle and PM rollback remain recurring review themes — medium/high confidence.** v7.4 ACPI reference fix, sh_mobile IRQ-before-unmap ordering, R-Car DMA proposal and IMG-SCB clock cleanup involve resources acquired across adapter publication and failure/removal. Probe must be treated as a transaction.
5. **Rust I2C abstractions are being tightened around object type and lifetime — medium confidence.** One merged unsafe-conversion removal is evidence of active safety work, not proof of broad Rust I2C driver migration.

### 12.5 Source archaeology distinctions

- **Documented fact:** NXP I2C specification defines electrical timing, addressing, START/STOP, stretching and arbitration. Linux docs define adapter/client split.
- **Observed v7.4-rc5 behavior:** i2c_transfer() takes adapter lock, checks suspended/quirk state, calls adapter algorithm and retries -EAGAIN within configured retry/time budget. SMBus core uses native callback or emulates with I2C messages.
- **Engineering interpretation:** correctness depends on protocol semantics plus controller-specific timing, DMA, PM and lifetime. Successful probe or one ACK does not prove repeated START, stretching, recovery or teardown correctness.

Line-level git blame was not available through connected GitHub actions. v7.4 pull messages, exact commits/diffs, pinned source files and mailing-list reviews were inspected instead.

## 13. Runnable lab

Companion lab: [lesson-21-i2c-lab](lesson-21-i2c-lab/README.md). It builds a deterministic C model of a two-message register read and tests return semantics and fault codes.

~~~sh
cd masterclass/lessons/00-foundations/lesson-21-i2c-lab
make clean all check
~~~

Expected summary:

~~~text
PASS: register read uses two messages and repeated START
PASS: address NACK maps to -ENXIO
PASS: arbitration loss maps to -EAGAIN (core may retry)
PASS: controller timeout maps to -ETIMEDOUT
PASS: short positive message count is rejected as -EIO by client helper
PASS: unsupported 10-bit addressing rejected before I/O
PASS: adapter message-count quirk enforced
SUMMARY: 0 failure(s)
~~~

The model is not Linux i2c-core, an adapter driver or a hardware emulator. It does not access MMIO, SDA/SCL, DMA, IOMMU or a physical target.

## 14. Exercises

### Beginner

1. Convert 7-bit address 0x1a into on-wire write/read address bytes. Explain why DT stores 0x1a.
2. Draw a register read using two messages and repeated START.
3. Explain address NACK versus data NACK.
4. Explain why i2c_transfer() returning 1 for a two-message request is not success.

### Intermediate

1. Add a controller quirk limiting combined write-then-read to two messages and a one-byte register index.
2. Compare SMBus byte-data read and raw I2C register read at wire level.
3. Add bus-recovery state machine that refuses GPIO recovery while controller still owns pins.
4. Trace an i.MX LPI2C DMA read and distinguish bus completion from DMA memory movement.

### Advanced

1. Implement adapter xfer() state machine with repeated START, final NACK, STOP, arbitration loss and timeout.
2. Add DMA threshold and prove buffers are DMA-safe and mapped through dmaengine_get_dma_device(chan).
3. Inject failure after adapter registration and after lazy DMA channel acquisition; prove balanced unwind.
4. Add runtime-PM suspend/resume and prove no transfer touches registers while controller is suspended.

### Senior/staff design exercise

Design camera-control I2C adapter for a SoC with DMA-capable controller, IOMMU-backed DMAengine channels, I2C mux, GMSL serializer/deserializer and multiple sensor clients. Specify adapter/mux topology, stretching/timing, PIO/DMA threshold and mapping, recovery/multi-master assumptions, PM/reset ordering, timeout/retry policy, probe-failure/remove ordering, and validation across sensor init, streaming, suspend/resume and bus-fault injection.

## 15. References

### Pinned Linux v7.4-rc5 source

- [I2C public header and structures](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/i2c.h)
- [I2C core transfer, registration and recovery](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-base.c)
- [SMBus helpers and emulation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-core-smbus.c)
- [i2c-dev userspace ioctl](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/i2c-dev.c)
- [i.MX I2C controller](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/busses/i2c-imx.c)
- [i.MX LPI2C DMA controller](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/busses/i2c-imx-lpi2c.c)
- [DesignWare I2C master](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/i2c/busses/i2c-designware-master.c)
- [I2C fault codes](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/i2c/fault-codes.rst)
- [I2C subsystem docs](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/i2c.rst)

### Specifications and development evidence

- [NXP UM10204 I2C-bus specification](https://www.nxp.com/docs/en/user-guide/UM10204.pdf)
- [I2C v7.4 part 1 pull](https://lkml.iu.edu/2610.2/12065.html)
- [I2C v7.4 part 2 pull](https://lists.openwall.net/linux-kernel/2026/10/25/895)
- [Rockchip atomic polling review](https://lore-kernel.gnuweeb.org/linux-i2c/20261127-rk3x-atomic-transfer-fix-v1-1-076c94c07241%40collabora.com/)
- [R-Car DMA release review](https://lore-kernel.gnuweeb.org/linux-i2c/rc-b1-20261110-vc-182-eee62ef398fd%40gmail.com/)
- [IMG-SCB runtime-PM cleanup proposal](https://lore-kernel.gnuweeb.org/linux-i2c/20261126140522.3991135-1-congnt264%40gmail.com/)

---

**Next lesson: Lesson 22 — SPI Controller and Peripheral Drivers, SPI-MEM, Transfers, DMA, Chip Select, Modes and Runtime PM.**
