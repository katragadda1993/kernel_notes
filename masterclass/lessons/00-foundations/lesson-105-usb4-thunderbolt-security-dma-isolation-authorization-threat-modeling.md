# Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling

**Level:** Advanced → Staff engineer  
**Source baseline:** Linux v7.4-rc6, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`, unless a link names a different documentation version.  
**Prerequisites:** Lessons 101–104; especially PCIe/IOMMU, DMA API, USB4 connection management and teardown.  
**Status:** Source study and userspace models are instructional. No physical-device security claim or kernel test result is implied.

## Learning objectives

You should be able to:

1. Separate physical attachment, router discovery, device authorization, PCIe enumeration and DMA isolation as different security gates.
2. Explain Thunderbolt security levels and the Linux `authorized` and `iommu_dma_protection` interfaces.
3. Trace PCIe requester identity through PCI topology, IOMMU groups/domains and DMA mappings.
4. Explain why IOMMU translation is not equivalent to device authentication, firmware trust or protection from every side channel.
5. Design a threat model for malicious hot-plug devices, compromised endpoint firmware, stale DMA, reset and surprise removal.
6. Audit authorization policy, udev automation, userspace privilege and storage/filesystem consequences.
7. Validate isolation with safe negative tests, IOMMU fault evidence, KUnit and controlled hardware procedures.

## 1. Why this security boundary exists

USB4/Thunderbolt can tunnel PCIe. A connected device can therefore behave more like an externally attached PCIe endpoint than a simple USB peripheral. PCIe devices are bus masters: once programmed, they may issue DMA transactions without a CPU executing a load/store instruction for each transfer. Historically, systems that exposed host memory to externally accessible PCIe ports needed protection against malicious or compromised peripherals.

The important engineering distinction is that **authorization and DMA isolation solve different problems**:

- Authorization is a policy decision about whether a discovered device/topology should be enabled.
- IOMMU protection constrains the DMA addresses a requester can translate.
- PCIe ACS/topology and requester-ID isolation affect whether transactions can be attributed and isolated correctly.
- Firmware trust, device authentication and secure boot are separate trust questions.
- Driver correctness still determines which buffers are mapped and when mappings are revoked.

A device may be authorized but still require DMA isolation. Conversely, an IOMMU-protected device may be memory-confined while remaining an untrusted source of malformed transactions, protocol abuse, interrupt load or driver attack surface.

**Documented fact:** Linux Thunderbolt documentation describes user authorization and IOMMU DMA protection as distinct mechanisms. On supported systems, IOMMU protection may make legacy security levels redundant for DMA protection; that does not make authorization, firmware trust or policy universally redundant. See [Thunderbolt admin guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst).

## 2. Threat model: identify assets, actors and boundaries

### Assets

- Kernel text/data and privileged credentials.
- User process memory, page tables and confidential buffers.
- DMA buffers owned by NVMe, network, audio, GPU and accelerator drivers.
- Firmware command buffers and shared-memory IPC rings.
- IOMMU page tables, interrupt-remapping tables and device configuration.
- Persistent storage consistency and filesystem metadata.
- Availability: CPU, memory bandwidth, interrupt service, link and power budget.

### Adversaries and failure sources

1. Malicious external PCIe device with valid electrical/link behavior.
2. Compromised endpoint firmware that changes behavior after authorization.
3. Malformed or malicious DMA descriptors accepted by a buggy driver.
4. Device reset/hot-unplug while DMA or interrupts remain outstanding.
5. Malicious userspace policy helper or overly broad auto-authorization rule.
6. Firmware/connection-manager defects, stale topology or confused identity.
7. Benign hardware faults: IOMMU translation fault, link flap, power loss or surprise removal.

### Security boundaries

```text
Physical attach / Type-C policy
        |
USB4 router discovery and identity
        |
Authorization policy  <---- privileged userspace / firmware policy
        |
PCIe tunnel + enumeration
        |
PCIe requester identity / ACS topology
        |
IOMMU domain + IOVA mappings
        |
DMA API buffer ownership and driver validation
        |
Kernel subsystem and userspace data
```

Do not collapse these into one boolean called “secure”. Record the state and evidence for every layer.

## 3. Linux Thunderbolt authorization interfaces

Pinned sources:

- [Documentation/admin-guide/thunderbolt.rst, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [drivers/thunderbolt, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [drivers/thunderbolt/domain.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/domain.c)
- [drivers/thunderbolt/switch.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [PCI IOMMU group documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/vfio.rst)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)

The Thunderbolt sysfs hierarchy exposes domain/device attributes. Common inspection targets include:

- `/sys/bus/thunderbolt/devices/domainX/security`
- `/sys/bus/thunderbolt/devices/domainX/iommu_dma_protection`
- Device `authorized` attribute
- Device identity, generation and topology attributes where exposed by the running kernel/firmware.

Never assume every attribute exists on every platform or kernel. Discover it:

```sh
find /sys/bus/thunderbolt/devices -maxdepth 3 -type f -print 2>/dev/null
for f in /sys/bus/thunderbolt/devices/domain*/{security,iommu_dma_protection}; do
    [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done
```

The documented authorization interface allows a privileged policy to authorize a device by writing the supported value to its `authorized` attribute. Deauthorization may tear down the PCIe tunnel and cause PCI hot-remove. This is not a harmless toggle: active NVMe or other storage can lose access and corrupt in-flight application operations if not quiesced.

**Policy warning:** Do not create a broad auto-authorization rule merely because an IOMMU status attribute reads true. Evaluate device identity, user intent, platform topology, kernel support, IOMMU configuration and operational consequences. The upstream documentation includes an example udev rule for systems where IOMMU DMA protection is active; it is an example policy, not a universal security recommendation.

## 4. Authorization is not DMA isolation

### Authorization path

At a high level:

1. The connection manager discovers a router and its topology.
2. The device is represented in the Thunderbolt bus model.
3. Security policy decides whether the device may be enabled.
4. Authorization permits the relevant connection/tunnel operations.
5. PCIe tunneling and downstream enumeration can follow.

Exact helper names and ordering must be checked in the pinned source and the target kernel. Firmware-managed ICM and software connection-manager paths do not have identical ownership.

### DMA isolation path

1. PCI enumeration discovers a requester (normally identified through PCI requester ID/BDF and topology).
2. The IOMMU driver establishes a translation context/domain.
3. The device driver obtains DMA addresses through the DMA API.
4. The IOMMU maps device-visible IOVAs to permitted physical pages.
5. DMA transactions outside permitted mappings should fault or be blocked according to hardware and platform configuration.
6. On teardown, the driver stops new work, quiesces DMA, unmaps buffers and releases mappings only when the device can no longer access them.

The DMA API is the driver contract. Do not program physical addresses into a device because they happen to match DMA addresses on one machine. Use `dma_map_*`, `dma_alloc_coherent`, synchronization calls and the correct DMA device.

### What IOMMU does not prove

- It does not prove the endpoint firmware is authentic.
- It does not make a buggy kernel driver safe.
- It does not guarantee peer-to-peer transactions traverse the expected translation path on every topology.
- It does not prevent denial of service through link, interrupt or malformed traffic.
- It does not remove the need for ACS/group analysis or interrupt-remapping policy.
- It does not make stale DMA safe after unmap; device quiescence and invalidation ordering matter.
- It does not automatically protect CPU-accessible shared buffers from a confused-deputy bug in the driver.

## 5. Requester identity, IOMMU groups and topology

An IOMMU must associate incoming transactions with an isolation context. PCIe requester IDs are topology-derived. Bridges, multifunction devices, aliases, ACS capabilities and platform-specific remapping can affect isolation boundaries.

A group is an operational statement about the isolation granularity exposed by the platform/IOMMU stack, not a marketing label for one physical peripheral. Inspect the actual system:

```sh
find /sys/kernel/iommu_groups -maxdepth 3 -type l -print 2>/dev/null
lspci -nn -t
lspci -nn
dmesg | grep -Ei 'DMAR|IOMMU|AMD-Vi|Thunderbolt|AER'
```

If tools are unavailable, record that limitation; do not infer isolation from an empty listing. A device sharing an isolation group with another function cannot be assumed independently assignable or independently trusted.

**Design comparison**

| Design | Benefit | Cost / risk |
|---|---|---|
| Strict user authorization plus IOMMU | Defense in depth; explicit user intent and memory confinement | UX friction, device setup delay, policy complexity |
| Automatic authorization when DMA protection is reported | Convenient on a platform with reliable isolation | Trusts platform reporting and policy implementation; still exposes driver/protocol attack surface |
| Firmware/BIOS pre-boot authorization | Can support boot-critical docks and peripherals | Trust boundary and policy may be opaque to OS; must understand firmware ownership |
| No IOMMU protection, user authorization only | Simple compatibility on older systems | Authorization is not a memory translation boundary; a permitted bus master may have broad DMA reach |

There is no universally correct choice. The platform threat model, boot requirements, firmware, IOMMU topology and user experience determine policy.

## 6. Lifecycle: the hard security problem is revocation

A safe device-removal/revocation sequence is a protocol, not a single sysfs write:

1. Prevent new userspace work and new driver submissions.
2. Stop queues and mask device-generated interrupts where safe.
3. Synchronize IRQ handlers, NAPI/workqueues/tasklets and completion callbacks.
4. Request device/firmware quiescence or reset using the supported protocol.
5. Prove DMA is stopped; if that cannot be established, quarantine memory rather than reuse it.
6. Drain outstanding requests and complete/fail each exactly once.
7. Unmap streaming DMA buffers and release coherent rings only after no device access remains possible.
8. Tear down PCI functions/tunnels and release IOMMU mappings/domain references in the correct core-managed order.
9. Release driver objects after references, work and callbacks have drained.

The exact ordering depends on PCI error recovery, hotplug and bus-driver contracts. Never manually tear down core-owned IOMMU state behind the PCI/DMA framework.

### Failure-first scenarios

**Scenario A — endpoint keeps DMA after driver timeout**

A timeout does not prove the device stopped. A reset request can itself fail. Keep the buffer pinned/quarantined until reset or platform isolation proves bus mastering is impossible. Reusing it immediately converts a timeout into cross-process memory corruption.

**Scenario B — unplug during IOMMU invalidation**

The endpoint disappears while the driver is unmapping. Ensure device removal, DMA API teardown and IOMMU invalidation lifetimes are coordinated by the core. Test both normal removal and surprise removal; do not invent a driver-side shortcut around core synchronization.

**Scenario C — function reset changes requester behavior**

FLR or secondary-bus reset can invalidate device state and outstanding transactions. Re-establish queues and DMA mappings only after the function is recovered and its isolation context is valid. A stale completion from the old device epoch must not complete a new request.

**Scenario D — authorized NVMe device is deauthorized while mounted**

PCIe hot-remove can invalidate the block device. Application writes, filesystem writeback and journal transactions may be outstanding. User policy must coordinate safe unmount/eject; kernel removal paths still need robust I/O failure handling.

**Scenario E — IOMMU fault storm**

An endpoint may repeatedly issue invalid DMA. Capture requester ID, IOVA, access type, domain and timestamp; rate-limit logs where appropriate, contain the device and preserve enough evidence for diagnosis. Do not disable translation globally to “fix” the device.

## 7. SoC integration: firmware, NHI, IOMMU and power

A platform NHI on ARM64 may be described through Device Tree or ACPI and depend on:

- MMIO register windows and IRQ resources.
- DMA mask and IOMMU firmware association.
- Clocks, reset controls, power domains and PHY.
- Interconnect bandwidth votes and runtime PM.
- Firmware-owned connection management or mailbox/SCMI services.
- Wake IRQ and system-sleep sequencing.

The NHI's DMA requester identity and IOMMU attachment must be verified from platform firmware and IOMMU topology. Do not assume the host NHI's DMA protection automatically describes every downstream PCIe endpoint's requester context.

For DSP/audio integration, an external Thunderbolt PCIe audio/DSP device may DMA sample buffers while an internal DSP uses shared SRAM/DRAM and firmware IPC. Protect each DMA requester independently. A safe external PCIe IOMMU mapping does not validate firmware-controlled addresses in an internal DSP mailbox or shared-memory ring.

## 8. Safe inspection lab: inventory, do not authorize

This lab is read-only. It does not write sysfs, bind devices, change IOMMU policy or access configuration space.

```sh
#!/bin/sh
set -eu
root=/sys/bus/thunderbolt/devices
if [ ! -d "$root" ]; then
    echo "Thunderbolt sysfs hierarchy not present"
    exit 0
fi
for d in "$root"/domain*; do
    [ -d "$d" ] || continue
    echo "== $d =="
    for a in security iommu_dma_protection; do
        if [ -r "$d/$a" ]; then
            printf '%s=' "$a"
            cat "$d/$a"
        else
            printf '%s=<not exposed>\n' "$a"
        fi
    done
done
echo "== IOMMU group inventory =="
if [ -d /sys/kernel/iommu_groups ]; then
    find /sys/kernel/iommu_groups -maxdepth 3 -type l -print
else
    echo "IOMMU group sysfs not present"
fi
```

Run:

```sh
chmod +x thunderbolt-security-inventory.sh
sudo ./thunderbolt-security-inventory.sh
```

Expected behavior is environment-dependent. The script prints each exposed domain security attribute and IOMMU protection indicator, then any visible IOMMU group device links. On a machine without Thunderbolt or with different sysfs exposure it reports the hierarchy/attributes as absent. This is not a security certification and no specific output is claimed.

Optional topology inventory:

```sh
lspci -nn -t
find /sys/kernel/iommu_groups -maxdepth 3 -type l -print
dmesg | grep -Ei 'IOMMU|DMAR|AMD-Vi|Thunderbolt|AER'
```

## 9. Userspace model lab: policy is not isolation

Create a tiny decision model that deliberately keeps two booleans separate:

```c
#include <stdbool.h>
#include <stdio.h>

struct device_security {
    bool user_authorized;
    bool iommu_dma_protected;
};

static bool may_enumerate_pcie(const struct device_security *s)
{
    return s->user_authorized;
}

static bool dma_is_confined(const struct device_security *s)
{
    return s->iommu_dma_protected;
}

int main(void)
{
    const struct device_security cases[] = {
        { false, false }, { true, false },
        { false, true }, { true, true },
    };
    for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        printf("case%u enumerate=%u dma_confined=%u\n", i,
               may_enumerate_pcie(&cases[i]),
               dma_is_confined(&cases[i]));
    return 0;
}
```

Build/run:

```sh
cc -std=c11 -Wall -Wextra -Werror security-model.c -o security-model
./security-model
```

Expected logical output:

```text
case0 enumerate=0 dma_confined=0
case1 enumerate=1 dma_confined=0
case2 enumerate=0 dma_confined=1
case3 enumerate=1 dma_confined=1
```

This is intentionally not a Linux policy implementation. It demonstrates that authorization and DMA confinement are independent predicates. A real platform may impose additional prerequisites and firmware policy.

## 10. Debugging playbook

| Symptom | Evidence to collect | Avoid |
|---|---|---|
| Device enumerates despite unexpected policy | domain security, authorization state, firmware/ICM ownership, kernel version | Assuming enumeration proves DMA is safe |
| `iommu_dma_protection=0` | IOMMU boot config, DMAR/IVRS, requester mapping, firmware tables, kernel logs | Enabling arbitrary auto-authorize rule |
| IOMMU faults after hotplug | requester ID, IOVA, domain, access, reset epoch, outstanding DMA | Disabling IOMMU globally |
| NVMe disappears after deauthorization | block errors, filesystem state, outstanding I/O, PCI remove timeline | Treating authorization write as harmless |
| DMA continues after timeout | device status, bus-master state, reset result, IOMMU fault stream | Freeing/unmapping buffers solely because timer expired |
| Device shares an IOMMU group | PCI topology, ACS, requester aliases, group members | Assuming one function equals one isolation unit |

Useful instrumentation depends on kernel configuration and platform:
- `dmesg` and dynamic debug for Thunderbolt, PCI and IOMMU drivers.
- PCI sysfs topology and IOMMU groups.
- Available IOMMU fault tracepoints/events from tracefs.
- PCI AER counters and error-recovery logs.
- Driver-specific queue/timeout/reset tracepoints.
- KASAN/KCSAN/lockdep for software lifetime/race defects.
- DMA API debugging where supported.

Discover event names rather than assuming them:

```sh
grep -Ei 'iommu|thunderbolt|pci|dma' /sys/kernel/tracing/available_events 2>/dev/null
```

## 11. Testing strategy and observability gaps

### Unit tests

KUnit candidates:
- Authorization state transition validation.
- Generation/epoch handling for stale async completions.
- Probe/remove unwind state machine.
- Policy parser and deny-by-default behavior.
- DMA buffer ownership accounting in driver-private helpers.

Do not unit-test the hardware IOMMU by mocking a boolean and claiming isolation.

### Integration and fault tests

- Repeated connect/authorize/deauthorize with no active storage.
- PCIe endpoint reset while queues are idle, then with outstanding requests in a controlled test setup.
- IOMMU fault injection using a dedicated test device/platform facility; never arbitrary DMA against production memory.
- Surprise removal while driver work and IRQ completions are active.
- Suspend/resume with authorized device and wake policy.
- Firmware crash/restart and stale event delivery.
- Negative tests: unauthorized device must not reach the expected PCIe enumeration path; unmapped DMA must be rejected by the actual IOMMU hardware and produce attributable evidence.

### Security evidence checklist

A convincing report includes:
1. Exact kernel commit/config and boot parameters.
2. Firmware/BIOS and NHI versions.
3. PCI topology and requester IDs.
4. IOMMU groups/domains and relevant firmware mappings.
5. Authorization state before and after test.
6. The exact controlled DMA test method and target buffer.
7. IOMMU fault or successful bounded transfer evidence.
8. Hot-unplug/reset and teardown result.
9. Logs, timestamps, dropped-event accounting and limitations.

## 12. Common design mistakes

- Treating `authorized=1` as proof of DMA confinement.
- Treating `iommu_dma_protection=1` as proof of device authenticity.
- Assuming all Thunderbolt/USB4 systems expose identical attributes.
- Assuming every PCIe function has an independent IOMMU group.
- Assuming a timeout means hardware is idle.
- Unmapping and freeing memory before DMA quiescence.
- Automatically authorizing every device on a broad udev match.
- Deauthorizing an active storage tunnel without application/filesystem consequences.
- Assuming NHI and downstream endpoint requester contexts are the same.
- Treating a userspace model as proof of silicon/IOMMU behavior.

## 13. Exercises

### Beginner

1. Draw the separate authorization and DMA isolation paths.
2. Explain why an authorized device is not necessarily trusted.
3. Run the read-only inventory and document which attributes are absent or present.

### Intermediate

1. Inspect one real PCIe topology and map each endpoint to its IOMMU group.
2. Explain what happens to a PCIe NVMe device when a Thunderbolt tunnel is deauthorized.
3. Extend the C model with a third predicate for “device identity policy passed”; keep all predicates independent.

### Advanced

1. Trace the target v7.4-rc6 authorization path from sysfs store to tunnel/PCI topology changes.
2. Build a teardown state machine that handles timeout, reset, surprise removal and late completion without freeing DMA memory early.
3. Propose KUnit tests for state transitions and a hardware integration test for blocked unmapped DMA.

### Staff / architect

Design a secure ARM64 USB4 host integration. Include firmware ownership, NHI requester identity, IOMMU mappings, PCIe ACS/group constraints, wake IRQ, runtime/system PM, interconnect votes and external DSP/audio traffic. Compare strict authorization against policy-driven auto-authorization. State the threat assumptions, operational costs, evidence required and failure containment if reset cannot prove DMA quiescence.

## 14. Knowledge check

You have mastered the lesson if you can defend all of these statements:

- Authorization and DMA confinement are different security controls.
- IOMMU translation protects only the requester/context and mappings actually configured.
- PCIe topology and requester identity determine meaningful isolation boundaries.
- Revocation must coordinate driver I/O, DMA, interrupts, PCI removal and userspace/storage.
- Timeout is not proof of quiescence.
- A successful userspace model is not a hardware isolation test.

## 15. Source references

All implementation links below are pinned to Linux v7.4-rc6:

1. [Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
2. [Thunderbolt subsystem](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
3. [Thunderbolt domain implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/domain.c)
4. [Thunderbolt switch implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
5. [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
6. [IOMMU driver API documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api/iommu)
7. [PCI driver documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci.rst)
8. [VFIO documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api/vfio)
9. [IOMMU subsystem](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/iommu)

For source archaeology, compare the pinned files with the target vendor kernel using git history and blame. Record observed behavior separately from documented rationale and your own engineering interpretation. Do not infer proprietary firmware behavior from generic source.

---

**Validation record:** This lesson provides read-only inspection and userspace logic labs. No lab was compiled or executed in this publication; no physical Thunderbolt/USB4 device, PCIe DMA attack, IOMMU fault, reset, hot-unplug, KUnit, kselftest, KASAN or KCSAN test was run.
