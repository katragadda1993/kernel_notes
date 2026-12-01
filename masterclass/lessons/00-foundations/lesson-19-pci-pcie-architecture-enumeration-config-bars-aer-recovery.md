# Lesson 19 — PCI/PCIe Architecture, Enumeration, Configuration Space, BARs, AER, Reset and Recovery

**Stage:** 6 — bus, DMA and device integration  
**Estimated time:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc5**  
**Prerequisites:** Lessons 14–18 (DMA/IOMMU, DMAengine, platform drivers, IRQs, clocks and runtime PM)

## Learning objectives

By the end, you should be able to:

1. Draw a PCIe hierarchy containing a Root Complex, Root Port, switch and endpoint, and distinguish a host-controller driver from an endpoint function driver.
2. Explain BDF addressing, Type 0/Type 1 configuration transactions, ECAM, capabilities and extended capabilities.
3. Trace host-controller enumeration through **pci_host_probe()**, resource assignment and PCI driver matching.
4. Decode BAR type, width, prefetchability and size; explain why software must not casually probe BARs by writing all ones.
5. Distinguish CPU physical resources, PCI bus addresses, BAR MMIO and device DMA/IOVA addresses.
6. Bring up a PCI function using PCI core APIs, allocate MSI/MSI-X vectors and enable bus mastering only when the device is ready.
7. Read negotiated PCIe link speed/width and explain MPS/MRRS constraints.
8. Describe AER/DPC recovery, reset methods and driver error-recovery callbacks.
9. Debug link-down, completion-timeout, BAR assignment, MSI/DMA ordering, IOMMU and suspend/resume failures.
10. Apply these concepts to SoC Root Complexes, PCIe accelerators, NVMe, audio/DSP cards and PCIe endpoint designs.

## Why PCIe exists and why the Linux model looks this way

Conventional PCI was a shared parallel bus. PCI Express replaced that electrical topology with point-to-point serial links and packetized transactions. A PCIe fabric is a tree of links and bridges, but Linux deliberately presents much of it through a common PCI device model: **struct pci_dev**, **struct pci_bus**, **struct pci_driver**, configuration-space helpers and resource APIs.

The split between the **PCI core** and a **host-controller driver** is important:

- The host-controller driver knows the SoC-specific controller registers, PHY, clocks, resets, power domains, address-translation windows and configuration-space access mechanism.
- The PCI core performs bus scanning, device discovery, bridge bus-number management, resource assignment, capability discovery, generic driver matching and standard error-recovery coordination.
- A function driver knows the endpoint's device-specific registers, queues, firmware protocol and data path. It should not reimplement generic PCI enumeration or manually invent DMA addresses.

A Root Complex connects the CPU/memory system to the PCIe fabric. A Root Port is a bridge into that fabric. A switch has an upstream port and one or more downstream ports. Endpoints may be single-function or multifunction devices; SR-IOV can expose Virtual Functions.

## Architecture and data flow

~~~text
             CPU / memory / IOMMU
                     |
          SoC PCIe host controller (RC)
       config ops | outbound/inbound iATU
          PHY / refclk / reset / power
                     |
                 Root Port
                     |
                PCIe switch
                /         \
         Downstream       Downstream
            Port             Port
             |                 |
         NVMe SSD          DSP / FPGA
             |                 |
       BAR MMIO + DMA     BAR MMIO + DMA
       MSI/MSI-X          MSI/MSI-X
~~~

There are two address paths to keep separate:

- **CPU-to-device register path:** CPU accesses a BAR through a CPU-visible resource mapping. A host bridge may translate the PCI bus address to a CPU physical address; a DesignWare or vendor controller may use an outbound iATU window.
- **Device-to-memory DMA path:** the endpoint emits DMA transactions. The platform DMA/IOMMU configuration translates the device-visible DMA address (often an IOVA) to host memory. Inbound windows/iATU, IOMMU and DMA masks all matter.

A BAR is not a DMA buffer. A BAR's CPU resource address is not a substitute for **dma_addr_t**. Never pass a BAR address to **dma_map_*()** or treat an IOVA as a CPU pointer.

## 1. BDF and configuration space

A PCI function is named by:

- **Domain/segment:** separates independent PCI domains.
- **Bus:** 8-bit bus number within the domain.
- **Device/slot:** 5-bit device number.
- **Function:** 3-bit function number.

Example: **0000:5e:00.1** means domain 0000, bus 5e, device 00, function 1.

Common configuration-space fields include:

| Offset | Meaning |
|---:|---|
| 0x00 | Vendor ID and Device ID |
| 0x04 | Command and Status |
| 0x08 | Revision ID and Class Code |
| 0x0c | Cache line size, latency timer, header type |
| 0x10 onward | BARs (layout depends on header type) |
| 0x34 | Capability-list pointer for Type 0/Type 1 headers |
| 0x100 onward | PCIe extended-capability space when supported |

A Vendor ID read of 0xffff is commonly treated as no responding function, but configuration reads can also fail because a link is down, a device is disconnected or the host controller cannot complete the transaction. Do not interpret every all-ones read as proof that a device was never present.

**Type 0 configuration transactions** target functions on the directly attached bus. **Type 1 transactions** are forwarded through bridges to reach subordinate buses. With ECAM, software accesses configuration space through a memory-mapped region described by firmware (ACPI MCFG or a Device Tree host binding); some controllers use custom **pci_ops** and address-translation windows.

Capabilities form a linked list in standard configuration space. PCIe adds an extended-capability list beginning at offset 0x100. Examples include PCI Express, MSI, MSI-X, AER, ACS, ATS, PASID and Resizable BAR. Capability presence does not by itself mean the OS owns the associated service: firmware/ACPI **_OSC**, kernel configuration and platform quirks influence ownership.

## 2. Enumeration: from Root Complex to struct pci_dev

For a DesignWare-style Root Complex, the high-level host path in v7.4-rc5 is:

1. **dw_pcie_host_init()** allocates a **pci_host_bridge**, obtains resources, configures MSI support and iATU, initializes the controller and starts the link.
2. After the link is ready, it calls **pci_host_probe()**.
3. **pci_host_probe()** serializes scanning, calls **pci_scan_root_bus_bridge()**, claims preserved firmware resources if requested, assigns unallocated resources, configures PCIe bus settings and calls **pci_bus_add_devices()**.
4. Scanning discovers functions and bridges, reads configuration space, creates **struct pci_dev** objects, assigns bus numbers and recursively scans subordinate buses.
5. The device model matches a registered **pci_driver** against its **struct pci_device_id** table.
6. **pci_device_probe()** reaches **pci_match_device()** and **pci_call_probe()**, then the function driver's **.probe()** callback runs.

The host-controller driver is normally a **platform driver** because the controller is an SoC peripheral. The devices behind it are discovered by PCI enumeration and bind to **PCI drivers**. Do not confuse these two probe lifecycles.

### Firmware description

For Device Tree host bridges, the controller node commonly describes:

- **compatible**, controller registers and interrupts;
- **bus-range**;
- **ranges** for downstream PCI I/O and memory windows translated into CPU address space;
- **dma-ranges** for inbound DMA address translation where applicable;
- **clocks**, **resets**, **phys**, **power-domains**, **msi-map/msi-parent** and regulator supplies as required by that binding.

The endpoint functions are normally enumerated from PCI configuration space; they are not each described as a normal SoC Device Tree node. ACPI systems use host-bridge resources, MCFG/ECAM, **_CRS**, **_OSC** and interrupt-routing mechanisms instead.

### Source call path

Pinned to v7.4-rc5:

- [DesignWare host-controller initialization](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/controller/dwc/pcie-designware-host.c)
- [PCI scan, setup and host probe](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/probe.c)
- [PCI function-driver probe/remove](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/pci-driver.c)
- [PCI API declarations and structures](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pci.h)

## 3. BARs, resource windows and MMIO

A Base Address Register tells the PCI core what address space a function needs. A BAR can describe I/O-port space or memory space, 32-bit or 64-bit memory addressing, prefetchability and a size/alignment requirement.

A 64-bit BAR consumes two adjacent BAR slots. The low bits of a BAR encode attributes, so they must be masked before interpreting the address. The PCI core sizes BARs by temporarily writing all ones and reading the device's mask, then assigns a suitable resource inside a bridge/host window. **Do not perform BAR sizing writes from a casual userspace diagnostic tool or while a driver owns the device.**

The PCI core translates/records resources. A driver should use the PCI APIs:

~~~c
ret = pci_enable_device_mem(pdev);
if (ret)
    return ret;

ret = pci_request_regions(pdev, "example");
if (ret)
    goto err_disable;

bar0 = pci_iomap(pdev, 0, 0);
if (!bar0) {
    ret = -ENOMEM;
    goto err_regions;
}

/* Use readl()/writel() on the __iomem mapping. */
~~~

This is an abbreviated teaching example, not a complete driver. A real driver must set its DMA mask, allocate DMA memory, allocate/request IRQ vectors, initialize hardware and unwind every acquired resource. Use **pci_iomap()/pci_iounmap()** or managed equivalents; do not cast a BAR physical address into a pointer.

The sysfs **resource** file is useful for read-only inspection. **resource0** and similar files may be mmap-able when permitted, but mapping them is not a replacement for a kernel driver and can conflict with ownership. The lab only reads metadata and configuration space.

## 4. PCIe link training, speed, width and payload sizing

PCIe links train in hardware. The controller/PHY implements the LTSSM (Link Training and Status State Machine), equalization and lane negotiation. Linux normally observes the result through standard capability registers and controller-specific status/debug registers; it does not necessarily expose every internal LTSSM state.

- **LnkCap:** maximum speed/width the port advertises.
- **LnkSta:** currently negotiated speed/width.
- **LnkCtl2 / Target Link Speed:** target speed request, not proof that the link achieved it.

Theoretical encoded payload rate per lane, per direction, before TLP/DLLP and software overhead:

| Generation | Signaling | Encoding | Approx. rate/lane |
|---|---:|---|---:|
| Gen1 | 2.5 GT/s | 8b/10b | 250 MB/s |
| Gen2 | 5.0 GT/s | 8b/10b | 500 MB/s |
| Gen3 | 8.0 GT/s | 128b/130b | 985 MB/s |
| Gen4 | 16.0 GT/s | 128b/130b | 1.97 GB/s |
| Gen5 | 32.0 GT/s | 128b/130b | 3.94 GB/s |

Example: Gen3 x4 is about 3.94 GB/s in each direction before packet and implementation overhead. It is not a guarantee of application throughput.

**MPS (Max Payload Size)** limits the payload size a function may send in a TLP. The path must respect the supported limits of the participating devices/ports. **MRRS (Max Read Request Size)** controls the maximum read request size a requester issues; it is not the same as MPS. A smaller endpoint limit can require reducing a Root Port's MPS.

The v7.4 PCI pull includes [a saved-state fix for pcie_set_mps()](https://github.com/torvalds/linux/commit/581cf67cb6f66eabc6bcd7f61dd64b2559270507): the live Device Control register was changed but the saved copy was stale. After a Root Port reset/AER recovery, restore could put the Root Port back to a larger MPS than the endpoint below it, causing malformed TLPs. The fix updates saved Device Control state when MPS changes.

## 5. A PCI function driver's lifecycle

A typical function driver uses a PCI ID table and **struct pci_driver**. A simplified bring-up sequence is:

1. Enable memory decoding/device power with **pci_enable_device_mem()**.
2. Claim BAR resources with **pci_request_regions()**.
3. Set streaming and coherent DMA masks with **dma_set_mask_and_coherent()**.
4. Map required BARs with **pci_iomap()** or managed helpers.
5. Allocate descriptor rings and payload buffers through the DMA API.
6. Allocate vectors with **pci_alloc_irq_vectors()**; request handlers using **pci_irq_vector()**.
7. Initialize device-specific state and verify firmware/device readiness.
8. Set bus mastering with **pci_set_master()** only when DMA resources and device state are ready.
9. Start queues/engines and expose the device to ALSA, NVMe, netdev, DRM or another subsystem.

Use **PCI_IRQ_MSIX | PCI_IRQ_MSI | PCI_IRQ_INTX** when the driver supports the relevant fallback. MSI-X supports independently addressable vectors; MSI has different vector-allocation constraints. Free vectors with **pci_free_irq_vectors()** after device interrupts and in-flight handlers are quiesced.

The PCI API documentation explicitly describes MSI ordering guarantees for normal compliant devices. Hardware errata can still require a controller-specific workaround; see the VMD example below rather than adding arbitrary delays to every MSI handler.

### Teardown and lifetime

A safe teardown proof must cover all producers:

- prevent new subsystem requests;
- mask the device's interrupt source;
- stop DMA/queues and wait until the device can no longer access host buffers;
- drain/terminate DMAengine or device-specific work as applicable;
- synchronize and release IRQ handlers/vectors;
- clear bus mastering after DMA has stopped;
- release DMA mappings/buffers, BAR mappings and regions;
- disable the PCI function.

Exact ordering depends on the hardware protocol. If the completion interrupt is needed to prove DMA idle, keep the required handler alive until the transaction is drained. Never free a buffer merely because the driver has requested stop; establish that hardware no longer owns it.

**pci_disable_device()** is not a DMA-quiesce primitive. **devm_*** manages resources but does not stop firmware, DMA engines, workqueues or external callbacks on its own.

## 6. DMA, IOMMU and peer-to-peer DMA

The PCI function's DMA path still uses the DMA API from Lesson 14:

- **dma_set_mask_and_coherent()** negotiates what device addresses it can use;
- **dma_alloc_coherent()** or streaming map/sync APIs establish device-visible addresses;
- **pci_set_master()** enables the PCI bus-master bit;
- an IOMMU may translate IOVAs and isolate requesters;
- SWIOTLB may bounce transfers when direct addressing is not possible.

A device's 64-bit BAR does not imply it can perform 64-bit DMA. BAR decode and DMA addressability are separate contracts.

PCI peer-to-peer DMA (P2PDMA) is even more constrained. The PCI core checks topology, host-bridge support/allowlists, ACS redirection and mapping type. A GPU/NVMe/FPGA peer transfer must not be assumed safe just because both devices are on the same machine. Provider removal must revoke/unmap importing mappings before the provider's memory disappears.

## 7. MSI/MSI-X, AER and DPC

### MSI/MSI-X

The PCI core allocates vectors and programs the relevant capability. Drivers should use:

- **pci_alloc_irq_vectors()** or its affinity-aware variant;
- **pci_irq_vector()** to obtain Linux IRQ numbers;
- **request_irq()/request_threaded_irq()** for handlers;
- **pci_free_irq_vectors()** during teardown.

Do not derive Linux IRQ numbers from a PCI BDF or MSI-X table index. The mapping is allocated by the IRQ/MSI domains.

### AER recovery

Advanced Error Reporting classifies errors as correctable, non-fatal or fatal. Correctable errors are normally reported/cleared without a full function recovery. Non-fatal and fatal errors may invoke the PCI error-recovery framework.

A driver can provide **struct pci_error_handlers** callbacks:

- **error_detected()**: quiesce the device and report whether it can recover, needs reset or is disconnected. A frozen channel means normal MMIO/config access may be unsafe.
- **mmio_enabled()**: handle the stage where MMIO access is again permitted by the recovery flow.
- **slot_reset()**: reinitialize device-specific state after the upstream reset.
- **resume()**: restart normal operation after the hierarchy is declared recovered.
- **cor_error_detected()**: optional correctable-error notification.

The PCI core walks the affected hierarchy and combines driver recovery votes. Fatal errors require upstream recovery because the link is considered unreliable. The exact callback sequence depends on severity and votes; consult the pinned AER documentation and **pcie_do_recovery()** rather than assuming every error invokes every callback.

DPC (Downstream Port Containment) can contain a link failure below a port. AER and DPC are related but distinct: AER reports errors; DPC can isolate a downstream hierarchy.

### Reset methods

Function Level Reset (FLR) resets one function where supported. Other methods include PM reset and secondary-bus/hot reset. **pci_reset_function()** may affect more than one logical function depending on the available hardware reset method.

The v7.4-rc5 source documentation warns that reset can make configuration-space contents random. Reinitialize what the device requires: BAR/decoder state as appropriate, MSI/MSI-X, bus mastering, DMA queues, firmware state and device-specific registers. Do not assume that a successful reset automatically restores a usable function.

## 8. Real SoC and hardware cases from upstream

These are source-backed examples, not claims about proprietary designs.

### Intel VMD: MSI can outrun child DMA completion on affected parts

[Commit 7307899e](https://github.com/torvalds/linux/commit/7307899e381cb0c16245793a4adde7491d73a2b3) documents Meteor Lake VMD erratum MTL016. The VMD could deliver a child device's MSI before the child's posted DMA writes containing an NVMe completion entry had reached memory. The VMD demultiplexed the interrupt, the NVMe handler saw no completion and returned, and the I/O was recovered only by a block-layer timeout/poll.

The fix captures the initiating child device's configuration address and performs a read of that child before dispatching the demultiplexed interrupt. The commit explains that a read terminating at the VMD itself did not order against the child's writes. [Commit 2c88c2dc](https://github.com/torvalds/linux/commit/2c88c2dc18528489b403fe95741f5731e292f7ba) extends the workaround to Arrow Lake erratum ARL004.

This is **device/controller-specific erratum handling**, not a reason to add dummy reads or delays to every PCIe MSI handler. The commit message records measured tests on affected systems; this repository lab did not reproduce the hardware erratum.

### Qualcomm SoC Root Complex: block downstream accesses after link-down

[Commit 967a7329](https://github.com/torvalds/linux/commit/967a73293ae5f57af68e815942078e110c1f6d08) adds a hardware outbound blocker for supported Qualcomm controller revisions. After link-down, accesses to downstream BAR/config space could fail to complete and generate a storm of Completion Timeout AERs. The controller arms a pre-programmed outbound blocker from the link-down IRQ thread. A mutex serializes this with Root Port reset, which reinitializes the controller and blocker registers.

This is a good example of why a generic driver cannot simply keep polling an endpoint after link loss.

### i.MX95 Gen3 PHY margin

[Commit 5a642c81](https://github.com/torvalds/linux/commit/5a642c81b31bbd426edceb071ba50839c225220a) documents poor MPLLB bandwidth margins with the default setting across voltage/temperature test matrices. The driver applies a PHY override value of 140 for the affected i.MX95 implementation. This is a PHY/controller-specific tuning backed by the submitter's platform testing; do not copy the register value to unrelated SoCs.

### Endpoint/NTB MSI-X correctness

[Commit a5401ce3](https://github.com/torvalds/linux/commit/a5401ce3ab2356b7861f53d09205008b7a49d57e) fixes the virtual NTB endpoint function so it honors whether the peer selected MSI-X or MSI. Previously it could raise MSI when the host had configured MSI-X, causing writes to an invalid MSI address, IOMMU faults and missing doorbell interrupts.

## 9. Debugging workflow

Start with read-only evidence:

~~~bash
lspci -D -nn
lspci -D -t
lspci -s 0000:5e:00.0 -vv

cat /sys/bus/pci/devices/0000:5e:00.0/resource
cat /sys/bus/pci/devices/0000:5e:00.0/current_link_speed
cat /sys/bus/pci/devices/0000:5e:00.0/current_link_width
readlink /sys/bus/pci/devices/0000:5e:00.0/driver
readlink /sys/bus/pci/devices/0000:5e:00.0/iommu_group

dmesg -T | grep -Ei 'pci|pcie|aer|dpc|iommu|msi'
~~~

If **lspci** is unavailable, use the included read-only sysfs observer. **setpci** can read configuration registers, but do not write registers on a live device unless the exact register semantics and recovery plan are known.

### Symptom-to-hypothesis matrix

| Symptom | First checks | Common mistaken conclusion |
|---|---|---|
| Endpoint absent | host controller probe, link status, PERST#, refclk, PHY, power, bus range, config access | “The endpoint driver is broken” |
| BAR is zero/unassigned | BAR type/size, bridge windows, host ranges, resource conflicts | “The endpoint firmware did not implement BARs” |
| Link is x1/Gen1 instead of expected | both ends' LnkCap, LnkSta, lane wiring, equalization, refclk, PHY margins | “The PCI core chose a slower speed arbitrarily” |
| AER Completion Timeout storm after link-down | DPC/AER status, link state, controller's access-blocking behavior | “Clear AER counters and continue polling” |
| NVMe completion timeout despite MSI | DMA completion visibility, requester identity, VMD/controller errata, IOMMU and interrupt path | “Increase NVMe timeout first” |
| IOMMU faults on NTB doorbells | MSI vs MSI-X selected type, table/PBA, IOVA mapping and requester | “The IOMMU is randomly dropping interrupts” |
| Device fails after reset/resume | BARs, MPS saved state, MSI-X, bus master, PHY/clock/reset, firmware and DMA queue reinitialization | “A successful reset means the function is ready” |

**pcie_aspm=off**, **pci=noaer** and **pci=nomsi** are diagnostic controls, not generic fixes. Record the baseline and change one variable at a time. Disabling AER can hide evidence; disabling MSI can change the failure mode.

## 10. Concurrency, lifetime and error handling

- PCI rescan/remove is serialized by PCI core locking. Do not invent a second unsynchronized topology walker.
- AER recovery, runtime PM, hotplug and function-driver remove can overlap conceptually; callbacks must quiesce the driver's own work, DMA and firmware paths.
- A Root Port reset may affect subordinate functions. Coordinate across the hierarchy and avoid accessing downstream configuration space while the link is down.
- MSI/MSI-X vectors are resources with ownership and lifetime. Free them only after the device source is masked and handlers are synchronized.
- A 64-bit BAR consumes two BAR slots. Avoid integer truncation in window/address calculations.
- **pci_request_regions()** failure means another owner or resource conflict; do not map the BAR anyway.
- Check every return from device enable, region request, DMA mask setup, vector allocation, mapping and controller initialization.
- Probe rollback must undo only resources actually acquired. Remove must stop device-originated DMA before freeing memory.
- **pci_reset_function()** does not replace the driver's reinitialization sequence.
- For P2PDMA, wait for importing mappings/RCU readers to drain before releasing provider state.

## 11. Lab: read-only PCI inspection and deterministic PCI arithmetic

See [the lab directory](lesson-19-pci-pcie-lab/).

~~~bash
cd masterclass/lessons/00-foundations/lesson-19-pci-pcie-lab
make clean all check
./pci_sysfs_inspect 16
./pci_model
~~~

The sysfs observer reads vendor/device/class, driver and IOMMU-group links, NUMA node, resource metadata, allocated MSI IRQ entries and a read-only snapshot of configuration space. It walks the standard capability list to look for PCIe and checks the extended-capability list for AER when the configuration data is available.

The deterministic model validates BDF ranges, illustrative 32-bit/64-bit BAR masks, the minimum MPS supported along a path and Gen3 x4 encoded throughput. It does not write configuration space, size a live BAR, map a BAR, reset a device or retrain a link.

### Expected model output

~~~text
PASS BDF: 0000:5e:00.1
PASS BDF range validation
PASS 32-bit memory BAR mask -> size 0x1000
PASS 64-bit memory BAR mask -> size 0x10000000
PASS path MPS ceiling: 128 bytes (minimum supported along path)
PASS Gen3 x4 theoretical encoded rate ~= 3.94 GB/s per direction before TLP/DLLP overhead
PASS model: no config-space writes, BAR sizing writes, reset or link retraining
SUMMARY: 0 failure(s)
~~~

The sysfs observer's output is host-dependent. A virtualized container may expose only a limited 64-byte configuration read and no PCIe/AER extended capabilities. That is a valid limitation, not evidence that a physical PCIe link is Gen1 or absent.

## 12. Exercises

### Beginner

1. Decode **0000:5e:00.1** into domain, bus, device and function.
2. Explain why a 64-bit BAR consumes two BAR slots.
3. Explain why **resource** and **dma_addr_t** are different.
4. Use **lspci -tv** and identify the Root Port and downstream bridge hierarchy on a test machine.

### Intermediate

1. Trace **dw_pcie_host_init()** to **pci_host_probe()** and list the resources acquired before enumeration.
2. Explain how a 64-bit prefetchable BAR is assigned within a host/bridge window.
3. Write a PCI function driver's error-unwind table for failures at enable, request-regions, DMA-mask, BAR-map, IRQ-vector and device-start stages.
4. Explain how **pci_alloc_irq_vectors()** and **pci_irq_vector()** abstract MSI/MSI-X domains.

### Advanced / senior

1. A Gen3 x4 NVMe endpoint negotiates x1 Gen1 after warm reset. Design a measurement plan that separates PHY/link training, refclk, PERST#, power, LnkCap/LnkSta, controller firmware and endpoint behavior.
2. An AER fatal error freezes a hierarchy containing an FPGA DMA engine and an NVMe endpoint. Define the quiesce, reset, slot-reset and resume contracts. Include IOMMU, MSI-X and in-flight DMA ownership.
3. Design a PCIe Root Complex driver for a SoC with shared PHY/power domains, a firmware-owned reset, an IOMMU and multiple downstream ports. Explain why link-down access blocking and reset serialization may be required.
4. Review the VMD MTL016/ARL004 workaround. Explain why the child configuration read is relevant and why a fixed delay or a read to the VMD's own BAR is not an equivalent proof.
5. Design a P2PDMA topology policy for a PCIe accelerator and NVMe device. Account for host-bridge allowlists, ACS, IOMMU mapping type, provider removal and importer invalidation.

## 13. Knowledge check

1. What does BDF identify?
2. Why is the host-controller driver usually a platform driver while a downstream endpoint uses a PCI driver?
3. What does **pci_host_probe()** do after the controller link is ready?
4. Why must BAR sizing be performed by the PCI core under controlled conditions?
5. What does **pci_set_master()** change, and why should it not be the first probe operation?
6. What is the difference between MPS and MRRS?
7. What is the difference between AER and DPC?
8. Why can a successful function reset still leave a device unusable?
9. What is the correct high-level role of **error_detected()**, **slot_reset()** and **resume()**?
10. Why is the VMD MSI ordering workaround specific to affected devices?

## References — all source links pinned to v7.4-rc5 unless a commit is named

- [PCI core scan and resource assignment — drivers/pci/probe.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/probe.c)
- [PCI function driver probe/remove — drivers/pci/pci-driver.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/pci-driver.c)
- [PCI enable, regions, reset and power — drivers/pci/pci.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/pci.c)
- [PCI API and structures — include/linux/pci.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pci.h)
- [DesignWare Root Complex host driver](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/controller/dwc/pcie-designware-host.c)
- [PCI error recovery core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/pcie/err.c)
- [AER implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/pcie/aer.c)
- [PCI driver guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/PCI/pci.rst)
- [PCIe AER HOWTO and error injection](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/PCI/pcieaer-howto.rst)
- [PCI changes for v7.4 pull request](https://lkml.iu.edu/2610.2/14881.html)
- [PCI v7.4 merge commit](https://github.com/torvalds/linux/commit/17bb0e2f6c8043f70a693a5f3797471cbed354c8)
- [VMD Meteor Lake DMA/MSI ordering erratum](https://github.com/torvalds/linux/commit/7307899e381cb0c16245793a4adde7491d73a2b3)
- [VMD Arrow Lake DMA/MSI ordering erratum](https://github.com/torvalds/linux/commit/2c88c2dc18528489b403fe95741f5731e292f7ba)
- [Qualcomm link-down outbound blocker](https://github.com/torvalds/linux/commit/967a73293ae5f57af68e815942078e110c1f6d08)
- [PCI MPS saved-state fix](https://github.com/torvalds/linux/commit/581cf67cb6f66eabc6bcd7f61dd64b2559270507)
- [PCI P2PDMA RCU teardown fix](https://github.com/torvalds/linux/commit/1b82c6657e957f598b6e19e045e0bbd5cb370083)

**Validation policy:** the included lab results are userspace model and read-only sysfs observations on the recorded host only. They do not prove PCIe hardware behavior. No physical PCIe endpoint, Root Complex, AER injection, reset, link retraining, DMA or IOMMU test is claimed.
