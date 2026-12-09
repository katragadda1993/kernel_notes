# Lesson 101 — USB4 and Thunderbolt: Router Topology, Tunnels, NHI, Platform NHI and SoC Integration

**Date:** 2026-12-09 21:12 IST  
**Track:** USB / PCIe / DisplayPort / SoC interconnect / driver lifecycle  
**Level:** Advanced to staff  
**Source baseline:** Linux v7.4-rc6, pinned links below.  
**Status discipline:** The v4 14-patch platform-NHI series discussed below is **proposed/review**, not assumed merged or present in v7.4-rc6.

## Learning objectives

By the end, you should be able to:
1. Distinguish a USB4 router, port, lane/link, adapter, path and protocol tunnel.
2. Explain how USB3, PCIe and DisplayPort traffic share a routed fabric without confusing tunnel bandwidth with raw PHY line rate.
3. Trace Linux Thunderbolt discovery from NHI events through router/port enumeration and connection-manager policy.
4. Compare firmware/ICM-managed and software connection management, including security authorization and topology changes.
5. Explain why a platform/SoC-attached NHI should not be forced through PCI probe assumptions.
6. Design safe probe/unwind, interrupt, link-training, hot-unplug, runtime-PM and reset lifetimes.
7. Build a reproducible inspection lab using source, sysfs, debugfs and trace evidence without claiming hardware behavior that was not measured.

## 1. Why this architecture exists

USB4 is not simply “USB at a faster speed.” It defines a packet-switched fabric with routers and protocol adapters. A host router connects to device routers through a physical link; routers establish paths and tunnels for supported protocols. A single cable can carry multiple protocol classes, but they compete for finite link and adapter resources.

Thunderbolt generations and USB4 share substantial architectural concepts, while implementation, capability, security and connection-manager behavior differ by generation and platform. Never infer a device's exact capabilities from a connector shape or marketing label. Read router/port capability data and platform documentation.

**Engineering motivation:** A host may need to connect PCIe storage, a DisplayPort monitor and USB3 peripherals over one cable. Treating the connector as a single USB device would not represent independent protocol paths, resource allocation, authorization or topology changes.

## 2. Fabric vocabulary and data flow

- **Router:** forwards fabric packets; the host router is the root of the host-managed topology.
- **Port:** router attachment point. Port types/capabilities determine which adapters and links are present.
- **Adapter:** protocol-facing endpoint inside a router, such as PCIe, USB3 or DP.
- **Path:** configured forwarding relationship through routers.
- **Tunnel:** end-to-end logical transport built from one or more paths for a protocol.
- **NHI (Native Host Interface):** host-side interface used by the host CPU/driver to communicate with the host router and receive topology/events. Traditional PC implementations expose NHI as PCI function; SoCs can integrate a platform NHI.
- **Connection manager:** discovers topology, configures paths/tunnels, handles bandwidth/resource policy and security authorization. It may be firmware/ICM-managed or software-managed depending on platform.

Illustrative data flow:

`userspace driver (NVMe / DRM / USB)`
→ subsystem driver (PCI / DRM / USB)
→ protocol adapter
→ tunnel/path through routers
→ remote protocol adapter
→ downstream device.

Control plane is separate: NHI events and router operations feed the connection manager, which configures topology and policy. Do not conflate user payload completion with connection-manager control transactions.

## 3. Linux subsystem structure

Pinned source:
- [Thunderbolt core tree, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [NHI core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/nhi.c)
- [PCI NHI glue driver](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/pci.c)
- [PCI connection manager](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/icm.c)
- [Router implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [Tunnel implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tunnel.c)
- [Domain and control channel](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Thunderbolt documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/thunderbolt)
- [USB4 specification resources](https://www.usb.org/usb4)

The v7.4-rc6 PCI registration glue is in `pci.c`, while shared NHI ring/interrupt implementation is in `nhi.c`. The exact split between core, PCI transport/NHI and ICM is the subject of the proposed platform-NHI series below. The baseline must be read as it exists, not retroactively described using proposal architecture.

### Call-path investigation checklist

Names and exact ordering must be verified against the pinned tree before debugging a particular release:
1. Bus/PCI core discovers the NHI function (for a PCI-attached design) and invokes the driver's probe.
2. NHI setup maps registers, establishes DMA constraints, allocates rings/buffers and enables interrupt delivery.
3. NHI event processing reports hot-plug/topology/control-channel events to the Thunderbolt domain/core.
4. Router discovery reads router/port capabilities and constructs software objects.
5. Connection-manager policy selects authorization and topology configuration.
6. Tunnel construction programs path/adapter state; protocol subsystems then discover their logical endpoints.
7. Disconnect/reset unwinds protocol children, tunnels, router objects and NHI resources in dependency order.

Do not copy function names from another kernel version. Use `git grep`, `cscope`/clangd and call-site inspection to establish the target version's exact path.

## 4. PCI NHI versus platform NHI: the important 2026 design discussion

**Proposed/review evidence (not merged functionality):** [PATCH v4 00/14 — Add platform NHI driver and modularize PCIe NHI](https://lore.jethome.com/lkml/20261209061910.GD210128%40black.igk.intel.com/T/), posted 2026-12-05 and updated in the review thread through 2026-12-09. [Patch 9/14: make PCIe NHI support opt-in](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html).

The cover letter describes an existing architectural coupling: USB4 core, PCI-attached NHI and Intel Connection Manager are bundled with a hard PCI dependency. The proposal says newer ARM64 SoCs can integrate the USB4 host router/NHI as an ACPI-described platform device (the thread names MediaTek MT8901/MT8992 examples). It proposes:
- decoupling core framework from mandatory PCI;
- making PCIe NHI/ICM optional in a separate module;
- adding a platform NHI driver;
- refactoring internal interfaces and error/unwind paths;
- improving link-training timeout/disconnect handling.

**Classification:** Proposed/review as of this checkpoint. Do not tell a user that `CONFIG_USB4_PCI`, `thunderbolt_platform.ko`, or the proposed ACPI platform binding is available in v7.4-rc6 unless a later merged commit proves it.

### Why decouple?

Observed design pressure from the cover letter: the NHI transport is not universally a PCI function. Keeping core discovery tied to `struct pci_dev`, PCI registration and ICM-specific implementation prevents reuse by a platform controller and needlessly selects PCI code on a non-PCI SoC.

Engineering interpretation: the clean boundary is a transport/controller-facing NHI interface plus transport-specific front ends. Core should consume abstracted operations/events, not assume BARs, PCI config space, MSI-X vectors or PCI remove semantics. But the abstraction must not erase real hardware differences such as interrupt topology, DMA coherency, reset sequencing or firmware ownership.

## 5. Probe, resource and lifetime design

For a PCI NHI, expected resource categories include BAR mapping, DMA masks, interrupt vectors, ring memory, clocks/PHY resources where applicable, workqueues and domain/router objects. A platform NHI may instead use firmware-described MMIO, platform IRQs, clocks, resets, regulators, interconnect votes and an IOMMU attachment. These are examples of integration resources, not claims that every NHI has all of them.

A robust probe design:
1. Validate firmware description and compatible/resource set.
2. Map MMIO and acquire clocks/resets/PHY/power dependencies with managed APIs where suitable.
3. Set DMA mask and establish DMA/IOMMU assumptions before allocating hardware-visible memory.
4. Allocate rings and buffers; initialize software ownership before enabling interrupts.
5. Request IRQs, mask device sources, initialize hardware and clear stale status.
6. Register/publish the NHI/domain only after invariants hold.
7. Unmask event delivery last.

Failure unwind must reverse dependencies. A devm allocation does not automatically stop DMA, cancel work, synchronize threaded IRQs or wait for callbacks. Device-managed memory solves resource bookkeeping, not asynchronous lifetime.

## 6. Interrupts, rings and event ordering

The NHI has a control/event path distinct from the high-bandwidth tunneled payload path. On an event:
- hardware writes event state into a ring or status structure;
- driver observes ownership/validity with required DMA ordering;
- driver acknowledges/advances consumer state;
- deferred work performs operations that cannot run in hard IRQ context;
- domain/router state is updated and userspace may observe topology changes.

Audit the exact ring format, producer/consumer indices, phase/cycle semantics, interrupt masking and DMA barriers in the target source. Never assume an MMIO read is a DMA read barrier, or that a lock orders device writes. A lost event can leave topology stale; a duplicate/late event can target a removed router object.

**Failure-first questions**
- What if the NHI IRQ fires while probe is still publishing the domain?
- What if a disconnect arrives during router enumeration?
- What if an event buffer is recycled before deferred work consumes it?
- What if reset completes but a stale MSI arrives afterward?
- What if firmware owns the interrupt and the OS only receives an ACPI notification?

Use generation IDs or explicit state transitions where appropriate; do not invent them as existing kernel behavior unless source confirms them.

## 7. Tunnels, bandwidth and competing designs

Tunnel allocation is constrained by physical link capacity, protocol adapter capacity, lane/encoding overhead, reserved bandwidth and scheduling/policy. A DP tunnel may reserve isochronous bandwidth; PCIe and USB3 have different traffic and latency characteristics. Advertised link rate is not usable application throughput.

Two broad approaches:
- **Firmware/ICM connection manager:** firmware handles low-level topology/policy, potentially while host sleeps. Benefits: low-power autonomy and platform-specific integration. Costs: opaque policy, firmware version coupling, notification and recovery complexity.
- **Software connection manager:** kernel has more policy visibility and can integrate with Linux device lifecycle. Benefits: observability and control. Costs: host timing/power constraints, more kernel state and platform variation.

A simplistic “always allocate DP first” or “maximize PCIe bandwidth” policy can starve another protocol, violate latency guarantees or ignore platform constraints. A production policy needs capability discovery, reservation, fairness and rollback.

## 8. Security and authorization

PCIe tunneling is security-sensitive because it can expose DMA-capable devices behind an external connector. Authorization policy, user approval, secure levels and IOMMU isolation are separate layers:
- authorization decides whether a router/device may connect;
- connection manager configures tunnels;
- PCI core enumerates tunneled PCIe hierarchy;
- IOMMU constrains DMA address translation/isolation;
- device driver validates its own DMA and reset lifecycle.

An authorized device is not automatically trusted. A denied device should not leave stale tunnels or partially enumerated children. Surprise unplug must revoke access and tear down children without freeing memory still reachable by DMA.

## 9. SoC integration example

Consider an ARM64 SoC with a memory-mapped USB4 host router, platform NHI, shared interconnect, dedicated power domain and external retimer. A plausible dependency graph is:

`firmware enumeration`
→ platform NHI probe
→ power domain / clock / reset / PHY / interconnect setup
→ MMIO and IRQ setup
→ DMA/IOMMU attachment
→ NHI event engine
→ Thunderbolt domain and router discovery
→ connection manager
→ PCIe/USB3/DP tunnels
→ NVMe / USB / DRM consumers.

This is an integration model for reasoning, not a claim about any named proprietary design. Validate each edge from public binding, ACPI tables, DT schema, driver source and board measurements.

Questions to ask:
- Does the router DMA to system memory, and which device/IOMMU requester owns the stream?
- Is the NHI coherent, or must DMA API synchronization be used?
- Does the retimer require firmware loading before link training?
- Which power domain remains on for wake-on-connect?
- Is the interconnect vote held during active tunnel traffic?
- Who owns link retraining after system resume?
- Can firmware reset the router independently of the OS?

## 10. Runtime PM, suspend and recovery

Do not equate “no tunneled traffic” with “safe to power off.” Wake detection, router control channel, retimer state and firmware notifications may require resources to remain active.

A safe transition needs explicit policy:
1. prevent new tunnel/configuration operations;
2. drain or fail in-flight control transactions;
3. coordinate protocol children and PCIe/USB/DRM consumers;
4. establish whether remote routers can wake the host;
5. save/restore hardware state in documented order;
6. reinitialize event delivery and validate topology after resume;
7. reconcile stale software topology with actual hardware state.

A resume may restore the NHI but not every downstream router. Re-discovery and idempotent reconciliation are safer than assuming the old topology is still physically present.

## 11. Non-obvious failure scenarios

1. **IRQ/remove race:** NHI interrupt schedules work just as router/domain teardown begins. Need IRQ masking + synchronize_irq + work cancellation/drain + object references, in correct order.
2. **DMA after surprise unplug:** PCIe link disappears but internal NHI DMA may still be outstanding. Do not free event/ring buffers until controller-specific quiescence/reset or platform guarantee is established.
3. **Firmware reset mid-control transaction:** command times out, then late completion is mistaken for the next command. Use verified protocol sequencing and reject stale responses; ensure waiters wake on reset/remove.
4. **Runtime-PM reference leak:** one failed tunnel setup leaves a usage count elevated, preventing low-power state. Audit every success/error path and use balanced references.
5. **Bandwidth partial commit:** one router path is configured but the second fails. Roll back all programmed path/adapter state and keep software topology consistent.
6. **IOMMU mismatch:** platform NHI uses a different DMA requester/stream ID than expected; faults appear only on SoC integration. Verify firmware mapping and IOMMU group/stream identity rather than guessing from PCI examples.

## 12. Observability and validation plan

Collect correlated evidence:
- NHI interrupt/event counters and ring indices;
- router UUID/topology generation and port capabilities;
- tunnel protocol, path, bandwidth reservation and failure code;
- control request ID, timeout and completion status;
- PCIe enumeration/AER and IOMMU fault requester;
- runtime-PM usage, clock/power-domain state and interconnect votes;
- link-training state and retimer firmware status;
- userspace uevents and subsystem probe/remove timestamps.

Use tracepoints/dynamic debug where available. Avoid dumping sensitive device identifiers unnecessarily.

Suggested validation:
- KUnit for pure state transition, resource-unwind and bandwidth-allocation helpers;
- KASAN for use-after-free/out-of-bounds;
- KCSAN for unsynchronized shared state;
- lockdep for lock ordering;
- fault injection at every probe stage;
- repeated connect/disconnect and router reset;
- suspend/resume with and without wake enabled;
- concurrent PCIe/DP/USB3 tunnel requests;
- IOMMU fault injection only on a controlled platform;
- QEMU only for behaviors it actually models; physical signal/link/retimer claims require hardware.

## 13. Runnable source-inspection labs

These labs need a full kernel source checkout. They are commands, not reported results.

### Lab A — inspect architecture and recent history
```sh
git checkout v7.4-rc6
git log --oneline --decorate -30 -- drivers/thunderbolt
git grep -n "struct tb_nhi" drivers/thunderbolt
git grep -n "tb_domain" drivers/thunderbolt
```
Expected: commit subjects and symbol locations from the checked-out source. Exact counts vary by checkout.

### Lab B — inspect proposed review without applying it
Open the [v4 00/14 cover letter](https://lore.jethome.com/lkml/20261209061910.GD210128%40black.igk.intel.com/T/) and [patch 9/14](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html). Build a table of current baseline assumptions versus proposed abstractions. Do not cherry-pick or describe as merged.

### Lab C — inspect a live machine (if supported)
```sh
lspci -nn | grep -i -E 'thunderbolt|usb4|non-volatile'
find /sys/bus/thunderbolt/devices -maxdepth 2 -type f 2>/dev/null
find /sys/bus/thunderbolt/devices -maxdepth 2 -type l 2>/dev/null
dmesg -T | grep -i -E 'thunderbolt|usb4|nhi'
```
Expected: machine-dependent. Empty output can mean no supported host/router, no permissions, a different platform transport, or no device attached; it is not proof the kernel lacks USB4.

### Lab D — inspect config dependencies
```sh
grep -E 'CONFIG_USB4|CONFIG_PCI|CONFIG_IOMMU' .config
```
Expected: configuration symbols only. The proposed `CONFIG_USB4_PCI` must not be expected in v7.4-rc6 unless verified in the checked-out tree.

## 14. Common mistakes

- Calling USB4 a USB controller protocol only; it is a routed fabric with multiple protocol tunnels.
- Treating NHI as necessarily PCI; that is precisely the coupling challenged by the platform-NHI proposal.
- Assuming USB4 core, PCIe NHI and ICM can be split without defining stable interfaces and module dependencies.
- Assuming link speed equals tunnel payload throughput.
- Assuming PCIe authorization and IOMMU isolation are interchangeable.
- Using devm cleanup as a substitute for stopping DMA/IRQ/work.
- Treating successful probe as proof that link training, retimer firmware and runtime PM are correct.
- Calling an RFC/patch series “available in Linux” before merge/release.

## 15. Exercises

**Beginner**
- Draw host router, device router, adapters, ports, path and tunnel.
- Explain the difference between NHI and connection manager.
- Explain why USB3 and PCIe devices can appear through the same cable but enumerate in different Linux subsystems.

**Intermediate**
- Trace NHI event to router discovery in v7.4-rc6 with exact functions and locks.
- Compare PCI NHI resource acquisition with a platform driver's MMIO/IRQ/clock/DMA resources.
- Explain tunnel setup rollback when one path programming step fails.
- Build a matrix of firmware-managed versus software-managed connection-manager responsibilities.

**Advanced**
- Review the 14-patch proposal for API boundaries, symbol exports, module init/exit and error unwind.
- Design a generation-safe control transaction model for reset/disconnect.
- Propose an IOMMU and DMA-quiescence proof for platform NHI remove.
- Design fair bandwidth admission for simultaneous DP, PCIe and USB3 demand.

**Staff design review**
- Decide whether the NHI abstraction belongs at transport ops, device model, or a more explicit controller object. Defend portability, performance, module dependencies, testability and upstream review cost.
- Define how a platform NHI can share core router/tunnel logic without importing PCI config-space assumptions or Intel ICM assumptions.
- Specify a failure containment policy when link training repeatedly fails but firmware continues reporting connect events.

## 16. References and source archaeology

- [Thunderbolt kernel documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/thunderbolt)
- [Thunderbolt driver sources, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Linux PCI driver API, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/PCI)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [Runtime PM documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/runtime_pm.rst)
- [USB4/Thunderbolt platform-NHI v4 series](https://lore.jethome.com/lkml/20261209061910.GD210128%40black.igk.intel.com/T/)
- [USB4_PCI opt-in patch](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html)

Source archaeology commands:
```sh
git log --oneline v7.4-rc6 -- drivers/thunderbolt
git blame v7.4-rc6 -- drivers/thunderbolt/nhi.c
git log -S'tb_domain' --oneline -- drivers/thunderbolt
```
Separate **documented rationale** (commit/review text), **observed behavior** (pinned source) and **engineering interpretation** (your analysis). No proprietary hardware history is inferred.

---
**Validation statement:** No kernel build, module load, Thunderbolt/USB4 link test, tunnel allocation, PCIe hotplug, DP monitor test, IOMMU fault injection, suspend/resume, KUnit, kselftest or physical SoC test was run in this authoring session. The labs above are reproducible instructions, not claimed results.
