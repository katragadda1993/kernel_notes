# Lesson 97 — PCIe Root Complex, Host Controller Drivers, Firmware Discovery and Error Ownership

**Level:** Advanced → Staff Engineer / SoC Architect  
**Estimated study time:** 180–220 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Prerequisites:** Lessons 14, 16–18 and 94–96  
**Status:** Source-based lesson. Labs are instructions; no host-controller hardware test is claimed.

## 1. Learning objectives

By the end, you should be able to:

1. Distinguish a PCI Host Bridge, Root Complex, Root Port, RCiEP and downstream Endpoint.
2. Explain why the host bridge is platform-discovered while ordinary PCI functions are enumerated from configuration space.
3. Trace a DT-described host controller from platform probe through resource initialization, configuration access, address translation, MSI setup and `pci_host_probe()`.
4. Compare firmware-configured ACPI/ECAM systems with DT systems requiring a host-controller driver.
5. Interpret `ranges`, `dma-ranges`, bus ranges, ECAM and PCI configuration transactions without confusing their address domains.
6. Explain how INTx, MSI and MSI-X delivery depend on host-controller interrupt architecture.
7. Decide whether to reuse generic, DesignWare, Cadence or glue-driver infrastructure before writing new controller code.
8. Separate native AER/DPC ownership from firmware-first error reporting and platform recovery.
9. Design safe host-bridge removal, ECAM teardown, re-enumeration and reset sequencing.
10. Validate a Root Complex across boot firmware, Linux, IOMMU, endpoint driver and user space.

## 2. Why this subsystem exists

An endpoint driver cannot make a PCIe hierarchy work by itself. Before an endpoint can be discovered, Linux needs a representation of the host bridge, a way to access configuration space, resource windows, interrupt routing and a working Root Complex. On SoCs, the RC often depends on PHY calibration, clocks, resets, regulators, power domains, interconnect paths and firmware-owned state.

The host bridge is not normally discovered by scanning a bus: it is the mechanism that creates access to that bus. Firmware therefore describes it (for example through ACPI root-bridge objects/MCFG or Device Tree), or a platform driver creates and registers it.

**Documented history:** The kernel documentation now has a dedicated guide, *Writing PCI Host Controller Drivers*, authored by Manivannan Sadhasivam. It describes the RC topology, discovery, reuse of generic/IP-vendor drivers, resource initialization, configuration access, address translation and interrupt handling. This is a better starting point than copying an old vendor driver.

**Engineering interpretation:** Treat the Root Complex as a platform subsystem with a PCI-core interface, not as “another PCI endpoint driver.” Its probe ordering and remove semantics affect every downstream function.

## 3. Topology and ownership

```text
             CPU / coherent interconnect / IOMMU
                           |
                    PCI Host Bridge
                    (host bus domain)
                           |
                  Root Complex fabric
                 /         |          \
             Root Port 0 Root Port 1  RCiEP
                 |          |
              Switch?     Endpoint
              /          (NVMe / NIC /
          Endpoint Endpoint  accelerator)
```

- **Host Bridge:** connects CPU/system address space to the PCI hierarchy and owns bus/resource windows.
- **Root Complex:** the platform hardware implementing the host-side PCIe functions and translation/interrupt behavior.
- **Root Port:** a PCI-to-PCI bridge at the root of a downstream hierarchy.
- **RCiEP:** an endpoint integrated into the Root Complex.
- **Endpoint:** a discoverable PCI function below a Root Port.

A Host Bridge is represented in Linux by `struct pci_host_bridge`; buses and PCI devices are represented separately. Do not conflate a platform device for the controller with the PCI devices created during enumeration.

## 4. Two discovery models

### 4.1 ACPI / firmware-configured system

On standardized systems, firmware commonly initializes the Root Complex before Linux starts and describes root bridges and configuration-space access through ACPI interfaces such as MCFG/ECAM (or a platform-specific standardized mechanism). Linux parses the root bridge resources and creates the bus hierarchy. This often avoids a SoC-specific host-controller driver.

ECAM conventionally provides a memory-mapped configuration aperture. The bus/device/function/register tuple selects an offset in that aperture. The exact segment, bus range and base must agree with firmware descriptions.

### 4.2 Device Tree / platform-driver system

On many SoCs, Linux must bring up the controller itself. DT describes register regions, bus range, outbound windows, DMA windows, clocks, resets, power domains, PHYs, interrupts and sometimes per-port properties. The host controller driver sequences those resources and registers the bridge.

The current documentation uses separate host-bridge and Root Port nodes. Older combined-node conventions are deprecated in that guide. Always validate against the binding schema in the exact target kernel; a plausible DTS is not proof of a valid binding.

### 4.3 Reuse decision

Before writing a driver:

1. Can the controller use generic ECAM and firmware has configured it? Consider `CONFIG_PCI_HOST_GENERIC`.
2. Is the IP DesignWare or Cadence? Reuse the existing common core and platform glue where supported.
3. Is there an existing SoC-generation glue driver?
4. Only then justify a new host-controller implementation.

A new driver increases maintenance, error-path and cross-version costs. Reuse may still require platform-specific sequencing, but avoid forking generic configuration and enumeration logic unnecessarily.

## 5. Address translation: three distinct paths

### 5.1 Configuration space

Configuration reads/writes use `struct pci_ops` callbacks. ECAM can often use `pci_ecam_map_bus()`, `pci_generic_config_read()` and `pci_generic_config_write()`. Non-ECAM hardware may need a controller-specific transaction mechanism that selects bus/device/function/register and waits for completion.

A config accessor must handle invalid BDFs, absent devices, alignment/size rules, timeouts and controller state. Do not turn every timeout into a successful all-ones read without following the PCI core contract.

### 5.2 Outbound CPU-to-PCI windows

DT `ranges` describes windows used when CPU-originated I/O or MMIO accesses target PCI bus addresses. A window may have distinct CPU physical and PCI bus addresses. The translation offset matters:

`pci_bus_addr = cpu_phys_addr - (cpu_window_start - pci_window_start)`

The host bridge driver parses resource windows and programs the controller's outbound ATU/window registers. A wrong offset can make BAR accesses land at an unintended address even when enumeration succeeds.

### 5.3 Inbound PCI-to-system-memory windows

DT `dma-ranges` describes inbound translation for transactions initiated by downstream devices, including DMA. It is not interchangeable with outbound `ranges`, nor does it replace the DMA API or IOMMU mapping contract.

A useful review table:

| Path | Initiator | Translation description | Common failure |
|---|---|---|---|
| Config | CPU / PCI core | ECAM or `pci_ops` | wrong bus range, timeout |
| Outbound MMIO | CPU | `ranges` / outbound ATU | BAR access hits wrong system address |
| Inbound DMA | Endpoint | `dma-ranges`, IOMMU, inbound ATU | IOVA/RID mismatch or DMA fault |

Do not assume all SoCs implement all three with the same translation block. Confirm controller/IP and firmware documentation.

## 6. Probe call path and ordering

The conceptual sequence is:

```text
platform bus match
  -> host controller probe()
     -> allocate pci_host_bridge
     -> parse bridge windows / bus range
     -> acquire clocks, regulators, resets, PHYs, PM domains
     -> power up and deassert reset in documented order
     -> map controller/config registers
     -> configure config-space accessors
     -> configure outbound and inbound translation
     -> initialize INTx and MSI domains/parent IRQs
     -> initialize controller and link
     -> pci_host_probe(bridge)
        -> PCI core scans bus and discovers functions
        -> assigns/validates resources and configures devices
        -> drivers bind to discovered PCI functions
     -> post-enumeration platform steps
```

This is a dependency graph, not a universal fixed register sequence. The IP manual and binding define the actual order. For example, PHY power/calibration may need to precede controller link training; some firmware may retain parts of the RC state.

### Key API responsibilities

- `devm_pci_alloc_host_bridge()`: allocate bridge state tied to the host-controller device lifetime.
- `devm_platform_ioremap_resource_byname()` or equivalent: map named controller resources with resource validation.
- Clock/regulator/reset/PHY APIs: acquire and sequence suppliers; propagate `-EPROBE_DEFER` when a supplier is not ready.
- `pci_ecam_create()` / `pci_ecam_map_bus()`: ECAM setup and mapping where applicable.
- `struct pci_ops`: configuration read/write implementation.
- `pci_host_probe()`: register/scan the host bridge hierarchy.
- `pci_stop_root_bus()`, `pci_remove_root_bus()`, host bridge release APIs: teardown must follow exact target-kernel ownership contracts.

Do not cargo-cult API sequences from a different release. Read the pinned implementation and error labels.

## 7. Interrupt architecture

### INTx

Legacy INTx uses Assert/Deassert messages. The Root Complex routes INTA–INTD to system interrupt inputs, often with swizzling and an interrupt map/domain. The host driver must describe and demultiplex the correct interrupt source.

### MSI/MSI-X

MSI is a memory-write transaction addressed to a host interrupt controller. The Root Complex/SoC must route the write to an interrupt-remapping or MSI-controller block and then to the CPU interrupt controller. Linux commonly represents this through IRQ domains and MSI domains.

A host bridge can enumerate endpoints perfectly while MSI fails. Test INTx separately, then MSI and MSI-X, vector allocation limits, parent interrupt routing, affinity and IOMMU/interrupt-remapping integration.

**Do not assume** the MSI target address is a normal endpoint-visible RAM address or that every SoC uses the same MSI doorbell/parent IRQ arrangement.

## 8. Firmware-first versus native error ownership

ACPI `_OSC` negotiation and platform firmware policy can determine whether the OS or firmware controls PCIe native services such as AER/DPC. Firmware-first error handling may report errors through platform mechanisms (for example GHES/APEI) while retaining ownership of native port services. The endpoint driver still needs a coherent recovery contract, but it must not race firmware by independently programming registers that firmware owns.

**Proposed/review evidence, not released behavior:** the [v3 PCI/DPC ownership series](https://lists.openwall.net/linux-kernel/2026/11/18/2976) proposes making `host_bridge->native_dpc` the single decision for Linux DPC ownership. The cover letter explains current binding conditions and why DPC need not depend on the AER driver or MSI availability. It also ties DPC control requests to AER control according to PCI Firmware r3.3. This is a review-stage design discussion; do not assume the proposal is in v7.4-rc6.

Engineering rule: establish ownership before enabling or clearing service registers. Duplicate ownership can lose errors, race firmware recovery or violate platform policy.

## 9. Host bridge removal is a lifetime problem

**Important proposed/review evidence:** [PCI/ACPI v3 patch 12/13 — host bridge removal lifetime and ECAM teardown](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/20795.html), posted 2026-12-07, describes a subtle failure: root-bus removal drops device registration state but the initial reference may remain, so release callbacks and ECAM teardown do not occur as expected. Re-adding a bus can then encounter stale windows or ECAM state.

The patch discussion describes several independent lifetimes:

- root bus and host bridge references;
- bus-range resource storage;
- resource-tree parent/child relationships;
- ECAM configuration object and its mapping;
- config-space accesses already in flight;
- old bus references held by asynchronous users;
- SR-IOV VF bus and PF references;
- controller-specific CSR/DBI mappings.

The proposal introduces synchronous invalidation/removal of ECAM resources while retaining backing storage until the final release callback. It also uses bus references and config-access serialization to prevent an old bus reference from reaching a newly registered device at a reused ECAM address.

**Classification:** proposed/review, not merged/released. Do not backport or apply the series as a generic recipe without checking the final merged implementation.

This is the deeper design point: unmapping a register window, preventing new accesses, draining in-flight accesses and freeing the object are separate steps.

## 10. Failure-first engineering challenges

### A. Probe succeeds, but no endpoint enumerates

Check power domain, reset, PHY/link state, reference clock, bus range, config access and outbound/inbound windows separately. An empty scan is not proof that the endpoint is absent; configuration transactions may be misrouted or timed out.

### B. Enumeration succeeds, but BAR reads fail

Check outbound `ranges` translation, resource allocation, bridge windows, ATU programming and CPU mapping. Do not “fix” this by changing endpoint BAR sizes without evidence.

### C. DMA works only with an IOMMU disabled

Correlate endpoint requester ID, IOMMU domain, IOVA, inbound ATU and `dma-ranges`. The IOMMU and Root Complex can both participate in translation. Disabling isolation hides the bug and changes security properties.

### D. MSI fails while INTx works

Trace MSI write address/data, MSI domain hierarchy, parent interrupt, requester identity and firmware ownership. Do not conclude that endpoint MSI-X table programming is wrong until the host-side path is verified.

### E. Runtime suspend loses link or configuration

Determine which state the RC/PHY/endpoint retains, which clocks and power domains are shared, and whether wake signaling is routed. A blanket reset on resume can invalidate endpoint state or firmware assumptions.

### F. Remove/reprobe leaks resources or crashes

Audit reference counts, root bus removal, release callbacks, ECAM invalidation, resource-tree detachment, outstanding config accesses, child buses and devm mapping lifetime. Managed allocation does not make external references safe after remove.

## 11. Alternative designs and trade-offs

| Design | Benefit | Cost / risk |
|---|---|---|
| Firmware configures RC + generic host | Small Linux platform-specific surface | Firmware/ACPI description must be correct; OS may not control all features |
| Generic ECAM + platform glue | Reuses config access and PCI core | Still requires accurate windows, clocks, reset and IRQ integration |
| Vendor IP common core + SoC glue | Reuses complex ATU/MSI/link logic | Glue must respect common-core lifecycle and version |
| Fully custom host driver | Supports unique RC architecture | Highest maintenance, testing and review burden |
| Firmware-first AER | Firmware can coordinate platform-specific containment | OS diagnostics and recovery visibility may be indirect |
| Native AER/DPC | Direct OS policy and standardized recovery | Must negotiate ownership and correctly coordinate hierarchy |

The simplest apparent design—one platform driver that writes a few RC registers and calls bus scan—is rejected in mature upstream code because it ignores address windows, supplier dependencies, interrupt domains, hotplug, reset scope, removal and resource lifetime.

## 12. Runnable inspection labs

These are observational labs. Run on a development host; no PCIe reset or destructive operation is required.

### Lab 1 — Inventory the host hierarchy

```sh
lspci -t
lspci -nn
lspci -vv -s <BDF>
```

Expected: a topology tree and functions present on this machine. Root-port visibility varies by platform/firmware; absence of a visible Root Port does not prove there is no physical Root Complex.

### Lab 2 — Inspect firmware description

```sh
# Device Tree systems
find /proc/device-tree -iname '*pcie*' -o -iname '*pci*' 2>/dev/null

# ACPI systems
ls /sys/firmware/acpi/tables/MCFG 2>/dev/null
sudo acpidump -n MCFG 2>/dev/null
```

Expected: DT node names or an ACPI MCFG table where exposed. Tool availability and permissions vary. A missing MCFG file does not prove config space is unavailable; firmware may use another supported access mechanism.

### Lab 3 — Trace host-controller and ECAM source

In a Linux v7.4-rc6 checkout:

```sh
git checkout v7.4-rc6
git grep -n 'pci_host_probe' drivers/pci
git grep -n 'pci_ecam_map_bus\|pci_generic_config_read' drivers/pci
git grep -n 'dw_pcie_host_init\|dw_pcie_setup_rc' drivers/pci/controller
git log --oneline -- Documentation/PCI/controller/pci-controller-drivers.rst
```

Expected: source locations for host registration, generic ECAM and DesignWare host initialization. The exact output depends on the checked-out tree.

### Lab 4 — Review address translation in DTS

Choose a public upstream board DTS with a PCIe host node. Decode every `ranges` and `dma-ranges` tuple into PCI child address, CPU parent address and size. Write a script or table that calculates the offset. Do not copy a random vendor DTS and call it valid for another SoC.

No commands above were executed while preparing this lesson.

## 13. Debugging evidence and validation plan

Collect a synchronized timeline across:

- platform probe and supplier deferrals;
- regulator/clock/reset/PHY state;
- link training and negotiated speed/width;
- config-space transaction failures;
- resource window/ATU programming;
- INTx/MSI domain mapping and interrupt delivery;
- IOMMU faults (RID/domain/PASID/IOVA/access);
- endpoint driver probe and first DMA;
- runtime/system PM transitions;
- AER/firmware-first reports and recovery callbacks;
- remove/reprobe and release-callback completion.

Validation ladder:

1. Static DTS schema validation (`dt_binding_check`, `dtbs_check`) against the matching kernel tree.
2. Build with relevant host-controller, ECAM, MSI and IOMMU configs.
3. KUnit for translation arithmetic, error unwind, state transitions and reference ownership where code is factored for unit testing.
4. QEMU for supported generic PCI/ECAM enumeration and guest PCI behavior; do not claim it models a particular SoC RC PHY or analog link.
5. Hardware tests for cold boot, warm reboot, link retrain, hotplug, suspend/resume, MSI-X, IOMMU, reset and remove/reprobe.
6. Fault injection for clock/PHY/regulator deferral, partial IRQ allocation, ATU setup failure, link timeout, failed bridge registration and concurrent config access during removal.

Use lockdep, KASAN, KCSAN, DMA API debugging, dynamic debug, ftrace and IOMMU fault logs. Record what each tool cannot observe; instrumentation itself can perturb timing.

## 14. Exercises

**Beginner**
1. Draw the Host Bridge, Root Port, RCiEP and Endpoint distinction.
2. Explain why a host bridge cannot normally be discovered by scanning its own bus.
3. Explain `ranges` versus `dma-ranges`.

**Intermediate**
1. Trace `pci_host_probe()` back to the platform driver's probe path.
2. Decode a real DT host bridge's outbound and inbound windows.
3. Explain why INTx can work while MSI fails.
4. Compare ACPI firmware-configured and DT platform-driver initialization.

**Advanced / Staff**
1. Review the Dec 7 ECAM teardown proposal. Identify the independent references and why invalidation, in-flight access drain and final free are separate.
2. Design a remove/reprobe stress test with concurrent config access and SR-IOV VFs.
3. Build a firmware-first/native AER ownership matrix for ACPI `_OSC`, APEI/GHES, native AER and DPC.
4. Propose an observability schema correlating RC link events, endpoint requester ID, IOMMU faults and driver request generation.
5. Decide whether to extend DesignWare glue or write a new host controller; justify with maintainability, timing, power, feature coverage and upstream acceptance.

## 15. Pinned upstream references

All implementation links below are pinned to Linux v7.4-rc6, not a moving master branch:

- [PCI host-controller driver documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/controller/pci-controller-drivers.rst)
- [PCI ACPI information](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/acpi-info.rst)
- [PCI device-tree binding directory](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/pci)
- [PCI host bridge API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pci.h)
- [ECAM implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci)
- [ACPI PCI root bridge implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/acpi/pci_root.c)
- [DesignWare host implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/pci/controller/dwc/pcie-designware-host.c)
- [Generic host implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci/controller)
- [PCI error recovery documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci-error-recovery.rst)
- [ACPI _OSC specification context](https://uefi.org/specs/ACPI/6.5/)

**Completion criterion:** Explain, from source and platform evidence, how the RC is powered, how config/outbound/inbound transactions are translated, how interrupts reach CPUs, who owns error reporting, and how the host bridge and ECAM are safely removed while references or accesses may still exist.
