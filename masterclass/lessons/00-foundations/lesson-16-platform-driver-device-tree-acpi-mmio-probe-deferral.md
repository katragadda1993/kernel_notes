# Lesson 16 — Platform Driver Model, Device Tree/ACPI Resources, MMIO, Probe Deferral and Binding

**Track:** Linux foundations + device-driver engineering  
**Duration:** 60 minutes  
**Pinned source baseline:** Linux **v7.4-rc5**  
**Previous lesson:** [Lesson 15 — DMAengine provider internals](lesson-15-dmaengine-provider-internals-virt-dma-cyclic-residue-audio-pcm.md)

## Learning objectives

By the end of this lesson, you should be able to:

1. Explain why the platform bus exists and distinguish device enumeration from driver binding.
2. Trace a firmware-described SoC peripheral from Device Tree or ACPI into a platform device and then into a driver's probe callback.
3. Explain the platform driver's match order and when platform_driver_probe() is inappropriate.
4. Obtain memory and IRQ resources without hard-coded physical addresses.
5. Use the managed MMIO mapping APIs and portable readl()/writel() accessors correctly.
6. Distinguish an absent optional resource from a supplier that is not ready and must return -EPROBE_DEFER.
7. Order clocks, resets, power domains, MMIO, IRQs and subsystem registration safely.
8. Design remove/unbind so devres cleanup cannot race DMA, interrupts, workqueues or firmware callbacks.

## 60-minute plan

| Time | Activity |
|---|---|
| 00–05 | Recap DMAengine and identify the next driver boundary |
| 05–15 | Platform bus, device enumeration and driver matching |
| 15–27 | Device Tree/ACPI resources and the probe call path |
| 27–39 | MMIO, clocks, reset, power domains and error unwinding |
| 39–49 | Deferred probe, supplier dependencies and teardown |
| 49–55 | Debugging case study and practical lab |
| 55–60 | Exercises, knowledge check and next lesson |

## 1. Why the platform bus exists

Many SoC peripherals are not independently discoverable through a self-describing bus such as PCI or USB. An audio controller, I2S/TDM block, DMA controller, timer, GPIO controller or system-control block may be wired directly into the CPU's physical address map. Linux still needs a standard device model for these blocks.

The platform bus is a pseudo-bus for devices with relatively little bus infrastructure. Its device is normally described by resources such as memory ranges and IRQs; its driver supplies probe/remove and the normal device-model integration. Enumeration is intentionally performed outside the driver. This separation matters:

- **Enumeration** answers: which device exists, where are its resources, and what firmware node describes it?
- **Matching** answers: which driver is compatible with that enumerated device?
- **Probe** answers: can this driver acquire its dependencies and safely initialize the device?
- **Remove/unbind** answers: can all activity be stopped before driver-owned state is released?

The platform bus is not a license for a driver to guess physical addresses or probe arbitrary register locations. Legacy probe-the-hardware drivers are discouraged where firmware or bus enumeration can describe the device.

Pinned reading: [Platform Devices and Drivers, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/platform.rst).

### Device versus driver

Conceptually:

~~~c
struct platform_device {
        const char *name;
        int id;
        struct device dev;
        unsigned int num_resources;
        struct resource *resource;
};

struct platform_driver {
        int (*probe)(struct platform_device *pdev);
        void (*remove)(struct platform_device *pdev);
        void (*shutdown)(struct platform_device *pdev);
        struct device_driver driver;
        const struct platform_device_id *id_table;
};
~~~

The exact v7.4-rc5 declarations are in [include/linux/platform_device.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/platform_device.h). The real structures contain additional fields and configuration-dependent details; the abbreviated declarations above are for orientation.

A platform device may remain registered while a driver is unbound. The same device can later bind to another matching driver or bind again after the driver is reloaded. Therefore, do not confuse device lifetime with one successful probe lifetime.

## 2. Firmware enumeration: Device Tree and ACPI

### Device Tree path

A firmware node describes hardware properties, not Linux implementation choices. A typical SoC node may contain:

- compatible strings identifying the programming model;
- reg ranges and address/size cells inherited from the parent bus;
- interrupts or interrupts-extended;
- clocks and clock-names;
- resets and reset-names;
- power-domains;
- dmas and dma-names;
- iommus, interconnects, pinctrl, supplies and wakeup properties where required by the hardware.

For a simple bus, OF platform population walks available child nodes and creates platform devices. Not every node becomes a platform device: a child on I2C becomes an I2C client, a child on SPI becomes an SPI device, and other buses have their own enumeration logic.

A simplified path is:

~~~text
flattened Device Tree from firmware
          |
          v
unflattened OF nodes
          |
          v
of_platform_populate()
          |
          v
of_platform_bus_create()
          |
          v
of_platform_device_create_pdata()
          |
          v
platform_device / device_add()
~~~

The v7.4-rc5 implementation in [drivers/of/platform.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/of/platform.c) checks node availability and the OF_POPULATED flag, allocates a platform device, associates the firmware node, prepares its DMA mask and registers it. Resource translation is handled through OF address/IRQ helpers; drivers should consume the resulting resources rather than reimplementing bus address translation.

### Binding ABI rules

A Device Tree binding is an ABI shared with boot firmware, bootloaders and other software. It should describe the hardware contract rather than mirror the current driver's internal data structures.

Important review rules from [writing-bindings.rst, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/devicetree/bindings/writing-bindings.rst):

- Use a specific vendor-prefixed compatible.
- Put the most specific compatible first; add a fallback only when the hardware programming model is genuinely compatible.
- Do not invent a fallback merely to reuse a driver.
- Define property types, counts, ordering and constraints.
- Use phandles rather than relying on sibling node names.
- Do not add nodes only to instantiate a driver if the child has no independent hardware resources.
- Do not break a published binding without an explicit ABI rationale.

### Illustrative Device Tree node

The following is deliberately fictional. Addresses, interrupt IDs and phandle arguments are placeholders, not a real SoC binding and not a board-ready DTS:

~~~dts
#include <dt-bindings/interrupt-controller/arm-gic.h>
#include <dt-bindings/interrupt-controller/irq.h>

audio_ctrl@12340000 {
        compatible = "example,lesson16-platform-demo";
        reg = <0x0 0x12340000 0x0 0x1000>;

        interrupt-parent = <&gic>;
        interrupts = <GIC_SPI 123 IRQ_TYPE_LEVEL_HIGH>;

        clocks = <&gcc 42>;
        clock-names = "core";
        resets = <&gcc 43>;
        reset-names = "core";

        status = "okay";
};
~~~

The parent bus must define the correct address/size cells and ranges. The clock, reset and interrupt providers must exist and their specifier cells must match their bindings. A real submission needs a YAML schema under Documentation/devicetree/bindings/, a validated example, and dtbs_check results.

### ACPI path

On ACPI systems, firmware describes devices through namespace objects and resources. A platform device may be created from an ACPI-described device when it is not enumerated by a more specific bus. The driver can match using an ACPI hardware ID (HID) or compatible ID (CID), and resources commonly originate from _CRS. Device properties may be supplied through _DSD or firmware-node interfaces.

Use the common firmware-node property APIs when the property is meaningful across both firmware descriptions:

- device_property_read_u32()
- device_property_read_string()
- device_property_present()
- fwnode_property_read_*()

The implementation is in [drivers/base/property.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/property.c). This lets a driver avoid duplicating all property reads behind CONFIG_OF and ACPI-specific branches. Bus-specific resource translation and interrupt handling still use the appropriate framework APIs.

## 3. Driver matching and the probe call path

The platform bus match routine in [drivers/base/platform.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/platform.c) uses this order:

1. driver_override, when configured;
2. OF compatible-table match;
3. ACPI match;
4. platform_device_id table;
5. fallback comparison of platform device name and driver name.

That ordering explains why a specific firmware match can bind even when the platform device's generated name differs from the driver name.

A simplified binding path is:

~~~text
platform_device registered OR platform_driver registered
                    |
                    v
             driver core attach
                    |
                    v
             platform_match()
                    |
                    v
             platform_probe()
                    |
          +---------+----------+
          |                    |
          v                    v
    OF clock defaults     PM-domain attach
          |                    |
          +---------+----------+
                    |
                    v
             driver->probe()
                    |
                    v
       successful bind / device links
~~~

The generic driver-core path is in [drivers/base/dd.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/dd.c). Before invoking the driver's probe, the core checks supplier links, binds pinctrl, configures DMA where the bus requires it, prepares driver sysfs state and activates the PM domain. The platform bus also attaches a generic power domain before calling the platform driver's probe.

### platform_driver_register() versus platform_driver_probe()

Use platform_driver_register() for normal drivers. It supports devices appearing later, deferred probing and normal bind/unbind.

platform_driver_probe() is a run-once convenience for a known non-hotpluggable device that is already registered. The probe may be placed in init memory, so the interface suppresses later binding and is incompatible with deferred probing. Do not use it for a normal Device Tree/ACPI driver whose clock, reset, IRQ or power-domain provider may appear later.

## 4. Resource acquisition and MMIO

### Memory resources

Do not hard-code a physical address and call ioremap() in a platform driver. The platform resource already represents the translated address range and ownership boundary.

Typical APIs:

- platform_get_resource(pdev, IORESOURCE_MEM, index)
- platform_get_resource_byname(pdev, IORESOURCE_MEM, name)
- devm_platform_ioremap_resource(pdev, index)
- devm_platform_ioremap_resource_byname(pdev, name)
- devm_platform_get_and_ioremap_resource(pdev, index, &res)

In v7.4-rc5, devm_platform_ioremap_resource() obtains the indexed memory resource and delegates to devm_ioremap_resource(). That helper reserves the region and creates an MMIO mapping. The return value is an __iomem pointer or an ERR_PTR; always check IS_ERR() and return PTR_ERR().

### MMIO access rules

Use readb/readw/readl/readq and writeb/writew/writel/writeq for normal device register access. Do not dereference an __iomem pointer as ordinary RAM and do not use memcpy()/memset() on an I/O address. Use memcpy_toio(), memcpy_fromio() or memset_io() for the device-memory copy operations they support.

Important distinctions:

- __iomem is an address-space annotation; Sparse can catch accidental ordinary-pointer use.
- readl()/writel() provide portable access semantics and ordering appropriate to the generic MMIO API.
- Relaxed accessors remove some ordering guarantees; use them only after proving the surrounding protocol does not require those guarantees.
- A PCI or other interconnect may post writes. If the device specification requires the write to have reached the device before continuing, read back from an appropriate register on the same device.
- A CPU memory barrier is not automatically a device-register readback.
- For non-posted resources, the resource may carry IORESOURCE_MEM_NONPOSTED. devm_ioremap_resource() and the platform wrapper can select the architecture-appropriate mapping behavior. Do not force ioremap_np() on PCI BARs.

Pinned reading: [Bus-Independent Device Accesses, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/device-io.rst). The documentation specifically warns that failing to use the higher-level mapping wrappers can make drivers unusable on platforms with stricter I/O mapping requirements.

### IRQ resources

Use platform_get_irq() for a required IRQ and platform_get_irq_optional() when the hardware/firmware description legitimately allows the IRQ to be absent. Named resources can use platform_get_irq_byname() or its optional form.

Always propagate -EPROBE_DEFER. Never pass a negative return value to request_irq(). An IRQ number is a Linux virtual IRQ, not a physical interrupt-controller line number. The IRQ domain maps firmware/controller specifiers into Linux IRQ numbers.

This lesson focuses on acquiring the IRQ resource. The next lesson covers irq_domain, irqchip, threaded handlers, MSI/MSI-X, affinity and interrupt-controller implementation.

## 5. Clocks, resets, regulators and power domains

A peripheral can have a valid MMIO range while its power domain is off or its clock is unavailable. Reading the ID register before the hardware is powered and clocked may return an invalid value, time out or cause a bus error.

A typical probe sequence is hardware-specific, but often resembles:

1. Obtain regulators and power-domain association.
2. Resume/activate the device if runtime PM is used.
3. Obtain required clocks; enable them in the documented order.
4. Obtain reset controls and deassert reset only when prerequisites are ready.
5. Map MMIO resources.
6. Configure DMA masks and any IOMMU-related settings.
7. Obtain/request IRQs and initialize hardware.
8. Register the subsystem-facing interface only after the device is usable.

For optional resources, use the optional getter only if the hardware can genuinely operate without that resource. Optional does not mean "ignore every error": -EPROBE_DEFER must still propagate when a provider exists but has not registered yet.

Common APIs include devm_clk_get_optional(), clk_prepare_enable(), clk_disable_unprepare(), devm_reset_control_get_optional_exclusive(), reset_control_deassert(), devm_regulator_get_optional(), regulator_enable() and devm_add_action_or_reset(). The action helper is useful when a successful enable needs a matching disable during probe failure or unbind.

The platform core's platform_probe() attaches the generic PM domain before invoking the driver's probe. The v7.4-rc5 implementation calls dev_pm_domain_attach() with attach-power-on and detach-power-off flags. A driver that performs its own runtime-PM operations must still balance references and respect the provider's sequencing contract.

## 6. Probe deferral: dependency is not failure

Suppose an audio controller needs a clock from a clock-controller platform device. The audio device can be enumerated before the clock provider has completed probe. The clock getter may return -EPROBE_DEFER. This does not mean the clock is optional or permanently absent. It means the consumer cannot safely finish probe yet.

The driver core has a deferred-probe pending list and an active retry list. When a supplier successfully probes, the core triggers retry work for deferred devices. It also checks device-link supplier dependencies before entering the driver's probe callback.

Correct pattern:

~~~c
clk = devm_clk_get(dev, "core");
if (IS_ERR(clk))
        return dev_err_probe(dev, PTR_ERR(clk),
                             "failed to get core clock\n");
~~~

dev_err_probe() preserves the error and records a useful deferred-probe reason. It avoids noisy repeated logs for -EPROBE_DEFER and helps diagnose why a consumer is waiting.

Do not:
- convert every error to -EPROBE_DEFER;
- hide -EPROBE_DEFER by treating all IS_ERR() results as an optional clock;
- poll/sleep in probe waiting for a supplier to appear;
- use platform_driver_probe() when deferral is required;
- return success with half-initialized hardware just to avoid a defer;
- create child devices or publish a user interface before the driver knows it can finish probe safely.

Inspect the deferred-device diagnostics available in the target kernel configuration, device-link state, supplier probe logs and the provider's own failure path. A permanently failed provider can leave consumers deferred indefinitely; that is not solved by increasing retry frequency.

## 7. Error handling, devres and remove

Managed resources simplify error unwinding, but they do not replace the hardware lifecycle.

devm resources are released in reverse acquisition order after probe failure or driver detach. This is useful for mappings, clocks and reset actions, but a managed IRQ or buffer can still be unsafe if the device can access it asynchronously.

A robust remove sequence for a DMA-capable audio controller is conceptually:

1. Prevent new ALSA/ASoC operations and new stream starts.
2. Stop the peripheral request source and mask device interrupts.
3. Stop or terminate DMA; prove the controller is no longer fetching descriptors or writing payloads.
4. Acknowledge/clear pending device interrupt status as specified.
5. Synchronize the IRQ and deferred callbacks/workqueues.
6. Stop firmware/IPC users and release their references to shared buffers.
7. Unregister subsystem interfaces and release remaining driver-owned state.
8. Allow devres to unmap MMIO and release clocks/resets/regulators only after the hardware is quiescent.

The exact order depends on the controller's reset and power sequencing. Do not blindly reset or gate the clock before a bus master has stopped. If reset is the only reliable way to stop DMA, prove that reset also terminates outstanding transactions and that the interconnect has drained them before unmapping/freeing memory.

Device lifetime and driver-binding lifetime are separate. A reference acquired when a device is registered should normally be released when that device is unregistered, not on every driver unbind. This distinction appears in the recent virtio OF-node lifetime fix discussed in the upstream section below.

## 8. Practical source walkthrough

Pinned v7.4-rc5 files:

| File | What to inspect |
|---|---|
| [platform.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/platform.rst) | Platform bus contract and enumeration |
| [platform_device.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/platform_device.h) | Structures and resource helper declarations |
| [platform.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/platform.c) | platform_match(), platform_probe(), IRQ and MMIO helpers |
| [dd.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/dd.c) | really_probe(), supplier checks and deferred retry |
| [of/platform.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/of/platform.c) | OF platform-device creation/population |
| [property.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/property.c) | Firmware-node property abstraction |
| [device-io.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/device-io.rst) | MMIO access, ordering and mapping modes |
| [devres.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/devres.rst) | Managed resource lifetime |

Trace these functions in order: of_platform_populate() → of_platform_bus_create() → of_platform_device_create_pdata() → device registration → platform_match() → platform_probe() → dev_pm_domain_attach() → the driver's probe(). For deferral, continue through really_probe(), driver_deferred_probe_add(), driver_deferred_probe_trigger() and deferred_probe_work_func().

## 9. Lab — build an illustrative platform driver

The lab directory contains:

- lesson16_platform.c — an OF/ACPI-matchable platform driver using managed clock/reset actions, devm_platform_ioremap_resource(), platform_get_irq_optional() and readl();
- example.dts — a fictional firmware node showing reg, interrupts, clocks and resets;
- Makefile and build instructions.

The compatible string, ACPI HID and register layout are intentionally fictional. The driver must not be loaded or bound to real hardware. The sample only demonstrates compile-time API use and module alias generation. The ID register offset is an illustrative placeholder; real offsets must come from a real hardware specification.

Recorded build environment: GCC 14.2.0, Linux host 6.18.64, external-module headers 6.12.107+deb13-amd64.

Build:

~~~sh
cd lesson-16-platform-driver-lab
make -C /usr/src/linux-headers-6.12.107+deb13-amd64 M="$PWD" W=1 modules
modinfo ./lesson16_platform.ko
readelf -h ./lesson16_platform.ko
~~~

Expected validation:
- Kbuild compile, MODPOST and module link succeed with W=1.
- modinfo lists OF alias example,lesson16-platform-demo and ACPI alias EXM0001.
- readelf reports ELF64, x86-64 and a relocatable object.
- Do not run insmod: the module was built against 6.12.107 headers while the host is 6.18.64, and the firmware identifiers are fictional.
- dtc and Sparse were not available in the authoring environment; the example DTS was not compiled or schema-validated.

The exact recorded output and source are in the lab directory. This validates an external-module compile against 6.12.107 headers only; it is not a v7.4-rc5 kernel build and does not prove runtime probe, MMIO, clock, reset, IRQ, PM or hardware behavior.

## 10. Debugging scenarios

### Scenario A — Audio controller remains in deferred state

Symptoms:
- The platform device exists.
- The driver matches.
- Probe logs show failure to get the core clock or reset.
- The device remains unbound.

Investigation:
1. Confirm the clock/reset provider device exists and its driver actually completed probe.
2. Check the consumer's phandle and argument cells against the provider binding.
3. Check whether the provider itself is deferred on a regulator, power domain or parent clock.
4. Inspect the deferred-probe reason and device-link supplier state.
5. Verify the consumer propagates -EPROBE_DEFER rather than silently treating it as absence.
6. Confirm the provider eventually registers and triggers a retry.

### Scenario B — Probe succeeds, first readl() returns all ones

Possible causes:
- wrong translated reg address or resource size;
- bus clock disabled or power domain inactive;
- reset not deasserted;
- wrong compatible selected a different register layout;
- access to an unpowered/interconnect-isolated block;
- endian or register-width mismatch;
- the read is from a reserved/unimplemented offset.

Debug sequence:
- inspect the DT/ACPI resource and the platform resource as Linux sees it;
- verify clock rate, reset state and PM-domain activation;
- read only a documented, side-effect-free identification register;
- compare the mapping size with the register offset;
- inspect interconnect/firewall access errors and bus fault logs;
- do not spray writes to unknown offsets.

### Scenario C — Works on one board, fails on another with the same driver

Check:
- compatible specificity and fallback correctness;
- parent-bus ranges/address cells;
- interrupt-parent and IRQ trigger;
- clock/reset names and provider readiness;
- IORESOURCE_MEM_NONPOSTED requirements;
- PM-domain and runtime-resume sequencing;
- silicon revision/errata and register endianness.

Do not add board-name checks to the driver when the variation belongs in firmware description, match data or a subsystem framework.

### Scenario D — Unbind during active audio DMA causes memory corruption

Treat it as a lifetime failure until proven otherwise:
- record stream state and every DMA descriptor/buffer owner;
- race STOP/hw_free with period IRQ and callback execution;
- verify the controller is not bus-mastering before unmap/free;
- synchronize IRQ/tasklet/workqueue and firmware callbacks;
- check whether devres release order matches the actual hardware stop sequence;
- validate with DMA API debug, lockdep, KASAN/KCSAN and repeated bind/unbind stress on a safe target.

## 11. Exercises

### Beginner
1. Explain the difference between platform device enumeration and driver matching.
2. Why is devm_platform_ioremap_resource() preferable to hard-coded ioremap()?
3. Why should a driver not use platform_driver_probe() if its clock provider may probe later?

### Intermediate
4. Trace the OF platform-device creation path and identify where the firmware node is attached.
5. Explain the match order in platform_match().
6. A required clock getter returns -EPROBE_DEFER. Show the correct error path and explain how the driver core retries it.
7. Explain why readl()/writel() and a CPU memory barrier solve different problems.

### Advanced
8. Design the probe/remove ordering for an audio controller that has a runtime PM domain, three clocks, two resets, an IRQ, a DMAengine channel and firmware-shared memory.
9. A provider is registered but its power domain is not resumed. How do you distinguish a provider-registration dependency from a runtime-PM sequencing bug?
10. Review a patch that calls of_node_put() in remove(). Determine whether the reference is owned by the device, the driver or one probe attempt, and identify the correct release point.

## 12. Knowledge check

**Q1. Does a Device Tree node always create a platform_device?**  
No. Enumeration depends on the parent bus and bus-specific population logic. I2C, SPI, PCI and other buses have their own device types.

**Q2. Does a successful resource mapping prove the peripheral is powered?**  
No. Mapping reserves/maps the resource; clocks, resets, power domains and interconnect access are separate.

**Q3. Is -EPROBE_DEFER equivalent to -ENODEV?**  
No. Deferral means a dependency may become available and the core should retry. -ENODEV/-ENXIO generally means the device or resource is not usable/present for this driver.

**Q4. Can devm free a DMA buffer while hardware still accesses it?**  
It can release the allocation when devres unwinds, but that does not make it safe. The driver must first stop bus mastering and synchronize all asynchronous users.

**Q5. Why can a normal MMIO write need a readback?**  
The interconnect may post the write. A read from the same device can flush it when the hardware protocol requires completion before continuing.

## 13. Takeaways

- Firmware enumeration, driver matching, probe and remove are distinct lifecycle stages.
- Device Tree and ACPI are hardware descriptions; do not make driver-private assumptions into firmware ABI.
- Use platform resource helpers and the generic MMIO API.
- Propagate supplier-not-ready errors as -EPROBE_DEFER and keep optional absence distinct.
- The platform core may attach the power domain before the driver probe; the driver still owns its clock/reset/runtime-PM sequencing.
- devres handles resource cleanup, not device quiescence.
- A correct remove path stops DMA, interrupts, callbacks and firmware access before memory or MMIO is released.

## 14. Upstream checkpoint and source archaeology

See the dated [UPSTREAM-TREND-WATCH.md](../../UPSTREAM-TREND-WATCH.md) checkpoint for 2026-12-01 05:12 IST. Relevant evidence includes:
- [Clock fixes merged after v7.4-rc5](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d): Exynos clock-provider deferral and runtime-PM sequencing; Qualcomm Glymur PCIe/USB power-domain handling.
- [Virtio OF-node lifetime fix](https://github.com/torvalds/linux/commit/b31ad78b6fc87209556621f615020fc02390f005): release the OF-node reference at device unregister, not each driver unbind.
- [Vhost worker teardown synchronization](https://github.com/torvalds/linux/commit/803b45f83129f5140c84b4fa5d8614f4a36ce6b3): wait for concurrent queueing before freeing workers.
- [ACPI ARM64 static-table IRQ mapping probe-deferral RFC v2](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html): proposed, not merged.

### References

1. [Platform driver documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/platform.rst)
2. [Platform-device API, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/platform_device.h)
3. [Platform bus implementation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/platform.c)
4. [Driver core and deferred probe, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/dd.c)
5. [OF platform enumeration, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/of/platform.c)
6. [Unified firmware properties, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/property.c)
7. [Device I/O and MMIO, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/device-io.rst)
8. [Device Tree binding design rules, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/devicetree/bindings/writing-bindings.rst)
9. [Device-managed resources, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/driver-model/devres.rst)
10. [ACPI device enumeration documentation](https://docs.kernel.org/firmware-guide/acpi/namespace.html)
11. [Kernel release index](https://www.kernel.org/)
12. [ACPI static-table IRQ deferral RFC v2, 2026-11-30](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html)

**Next lesson:** Lesson 17 — Interrupt Subsystem: IRQ domains, irqchip, threaded IRQs, MSI/MSI-X, affinity, interrupt ordering and safe teardown.
