# Lesson 102 — USB4 Connection Manager: Router Discovery, Authorization, Control Transactions, Tunnel Allocation and Recovery

**Track:** Stage 10 — USB4 fabric and platform NHI  
**Level:** Advanced → Staff/Subsystem Engineer  
**Estimated study time:** 3–4 hours  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.  
**Status discipline:** Code behavior below is tied to the pinned tree. December 2026 patch series are explicitly review-stage unless a merge is cited.

## 1. Learning objectives

By the end, you should be able to:

1. Explain how a connection manager (CM) reconciles physical topology with Linux router objects.
2. Distinguish router discovery, configuration, authorization, path programming and protocol enumeration.
3. Trace software-CM and firmware/ICM control paths without assuming they share identical ownership.
4. Explain why command completion, asynchronous notifications and topology events are separate signals.
5. Design generation-safe transactions and exactly-once completion across timeout, disconnect and reset.
6. Diagnose PCIe tunnel setup preconditions, USB3/DP resource contention and link-training timeouts.
7. Review the proposed platform-NHI split for transport abstraction, module dependency and teardown hazards.
8. Build a validation plan using tracing, KUnit, fault injection, lockdep, KASAN/KCSAN and hardware evidence.

## 2. Why this subsystem exists — history and motivation

Thunderbolt evolved from a point-to-point high-speed interconnect into a routed fabric that can carry PCIe and DisplayPort; USB4 adds standardized router and protocol-adapter concepts and USB3 tunneling. A Linux connection manager must coordinate routers and paths while preserving the ownership rules of firmware-managed implementations.

The 2019 USB3 tunnel implementation discussion describes discovery of existing tunnels created by boot firmware as well as software creation between USB3 downstream/upstream adapters: [original USB3 tunnel patch discussion](https://lkml.indiana.edu/hypermail/linux/kernel/1910.2/08071.html). This is a useful historical reminder: enumeration is not always proof that Linux created the topology.

A 2020 router-operation-proxy discussion documents why an ICM-managed router may require operations to pass through firmware: direct register access can race the firmware's own connection manager. It also describes an asynchronous NVM-authentication reply arriving around router restart/connected notification: [router operation proxy discussion](https://lkml.indiana.edu/hypermail/linux/kernel/2011.2/06219.html).

**Documented rationale:** firmware may own router policy and serialize operations.  
**Observed code:** v7.4-rc6 has distinct software-CM and ICM paths.  
**Engineering interpretation:** never infer ownership from the physical register being readable. Establish whether firmware, Linux or a hardware state machine is authoritative before writing it.

## 3. The mental model: four separate planes

| Plane | Main question | Example |
|---|---|---|
| Physical/link | Are lanes and ports trained and connected? | Router port state, retimer/link training |
| Topology/control | Which routers/ports exist and how are they related? | Router discovery, UUID, route |
| Policy/security | Is the partner/router authorized for the requested capability? | Authorization and security level |
| Data path | Which protocol path/tunnel is active and with what resources? | PCIe, USB3, DP tunnel |

A robust debug report records all four. “Device missing” is not a useful root cause until the failure is placed in one plane.

## 4. Architecture and transaction flow

```text
NHI interrupt / firmware notification
             |
       event + work
             |
       domain / CM policy
             |
   topology reconciliation
       /             \
 router discovery   disconnect/reset
       |
 capability + identity reads
       |
 configuration / authorization
       |
 protocol-specific resource checks
       |
 path construction and programming
       |
 tunnel activation
       |
 PCI core / USB core / DRM display stack
```

This is a conceptual flow, not a claim that every firmware CM uses every Linux step. ICM may report an already managed topology; the software CM performs more policy and register operations itself.

### Identity is not authorization

A router UUID/UID identifies a router/domain relationship. It does not prove that a downstream PCIe tunnel is safe to enable. Authorization, security level, adapter state and IOMMU isolation are separate checks.

### A tunnel is not a bandwidth guarantee

A path can be programmed while payload performance is constrained by link rate, lane bonding, protocol overhead, adapter capabilities, retimer behavior and competing DP/PCIe/USB3 reservations. Treat nominal link speed and application throughput as different measurements.

## 5. Source map pinned to v7.4-rc6

- [Thunderbolt subsystem directory](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Core/domain topology](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/domain.c)
- [Router/switch handling](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [Connection manager / ICM](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/icm.c)
- [Tunnel construction](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tunnel.c)
- [Control channel](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/ctl.c)
- [USB4 router registers and operations](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/usb4.c)
- [Thunderbolt ABI documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/ABI)

Use these links to verify exact function names and call paths; do not copy APIs from a newer patch series into a v7.4-rc6 implementation.

## 6. Detailed call-path investigation

### 6.1 Domain and topology lifetime

Start with `domain.c`, `tb.c`, `switch.c` and `nhi.c`. Build a call graph from NHI registration/interrupt setup to domain start, router discovery and device publication. Record which functions run in IRQ context and which are deferred to workqueues.

A topology object has more than one lifetime:
- hardware router presence;
- Linux device-model registration;
- references held by asynchronous work;
- tunnel/path objects;
- child PCI/USB/display devices.

A disconnect notification can invalidate the first while the others still exist. Removal must stop new work, drain in-flight operations, detach children and only then release backing state.

### 6.2 Software CM versus ICM

Inspect `icm.c` and `tb.h`. ICM communicates with firmware through mailbox/control mechanisms and receives asynchronous events. Software CM directly performs supported router operations through the core.

Do not assume that a successful mailbox write means a topology event has been consumed. Likewise, do not assume a notification is the completion of the command that happened to be in flight when it arrived.

**Transaction ledger (recommended design tool):**

| Field | Purpose |
|---|---|
| transaction ID | Correlate response with request |
| router reference | Keep target alive while transaction is active |
| topology generation | Reject stale response after reset/re-enumeration |
| expected response class | Avoid matching unrelated notification |
| deadline/state | Timeout and terminal-state arbitration |
| completion owner | Guarantee exactly one waiter/callback completion |

This table is an engineering model for review, not a claim that the kernel struct contains every field.

### 6.3 Router discovery and configuration

Read `switch.c` and `usb4.c` to trace identity/capability reads and configuration state. Check the exact sequence used by the target source. Do not assume a discovered router is configured, authorized, or ready for tunnel creation.

A failure at each stage should preserve its own errno and diagnostic context:
- link/port not ready;
- router capability read failure;
- configuration-valid/ready timeout;
- authorization rejection;
- adapter not in required state;
- path resource unavailable;
- programming/activation failure.

### 6.4 Tunnel construction

Inspect `tunnel.c` plus protocol-specific helpers. Build a table for each tunnel:
- source/destination router and adapter;
- direction and path hops;
- resource allocation at every hop;
- activation order;
- rollback order;
- ownership of the resulting child device.

PCIe tunnel setup must validate PCIe adapter/link state before programming. A 2026 stable-backport discussion documents a check for PCIe adapter Detect state before tunnel setup: [upstream commit 69a7b98770b7e80deec0465d97710611a0e51774](https://github.com/torvalds/linux/commit/69a7b98770b7e80deec0465d97710611a0e51774). This is a released/stable backport reference, not evidence that all adapters or platforms behave identically.

## 7. Failure-first engineering: non-obvious cases

### Case A — router disappears during tunnel allocation

1. CM begins path setup and holds references to router/port objects.
2. A disconnect/reset event arrives while programming is in flight.
3. A late success response arrives after topology generation changed.
4. Naive code publishes a tunnel against a dead router or frees state still referenced by completion work.

**Required property:** response handling validates transaction identity and current generation; teardown prevents new operations and drains in-flight references before freeing. A timeout alone does not cancel hardware execution.

### Case B — firmware owns registers

If Linux directly writes a router register while ICM is managing it, firmware may overwrite or interpret the state concurrently. Use the documented proxy/CM interface where required. Never “fix” a race by adding an arbitrary delay.

### Case C — authorization succeeds but PCIe enumeration fails

Authorization is not enumeration. Inspect PCIe adapter state, tunnel programming, host bridge/PCI core, config access, resource windows, MSI and IOMMU requester mapping independently. Avoid logging only “authorized”.

### Case D — duplicate identity causes host-to-host loop detection

The December 2026 UUID proposal explains a case where deriving a host Domain UUID from a non-unique UID can make each peer identify the other as itself, preventing lane bonding. The proposed correction changes host UUID behavior and therefore sysfs identity and thunderbolt-net MAC behavior: [v3 UUID proposal](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/18879.html). It remains proposed/review in this checkpoint; do not assume it is in v7.4-rc6.

### Case E — wakeup link training exceeds timeout

The platform-NHI v4 series proposes a longer lane-up timeout and a separate shorter unplugged-state wait based on reported resume behavior: [patch 12](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14290.html), [patch 13](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14284.html). These are proposed changes. Increasing a timeout can mask a real fault and increase user-visible recovery latency; validate state-specific timing rather than globally sleeping longer.

## 8. Concurrency, lifetime and error handling checklist

- IRQ handler must acknowledge/record hardware events according to the controller's semantics and defer sleeping operations.
- Workqueue callbacks need stable references to domain/router/port objects.
- A transaction timeout races with a normal response; terminal completion must be exactly once.
- Reset/disconnect must invalidate outstanding operations without freeing memory still used by hardware or firmware.
- Work cancellation must account for self-requeue and callbacks waiting on locks held by the remover.
- Firmware mailbox response and asynchronous notification queues require separate accounting.
- Error unwind follows reverse dependency order: stop publication, stop new requests, quiesce device/event source, drain IRQ/work/callbacks, release tunnels/children, unmap DMA and release resources.
- If hardware cannot be proven quiescent, quarantine memory rather than returning DMA-visible pages to the allocator.

Use lockdep for lock-order cycles; KCSAN for unsynchronized shared state; KASAN for lifetime bugs; DMA API debugging/IOMMU logs for mapping faults. None alone proves hardware quiescence.

## 9. Design alternatives and trade-offs

| Design | Advantages | Costs / rejection reasons |
|---|---|---|
| One global CM worker | Simple serialization and state reasoning | Head-of-line blocking; slow router stalls unrelated topology |
| Per-router workers | Parallel discovery and recovery | Cross-router tunnel allocation needs ordering/locking; more lifetime complexity |
| Firmware/ICM CM | Firmware can coordinate low-power/platform policy | Less observability; command/event loss and firmware version dependencies |
| Software CM | Linux can trace and control policy | Must avoid firmware-owned register races; PM and protocol policy complexity |
| Direct register operations | Low overhead and clear hardware visibility | Unsafe when firmware owns router operations |
| Proxy/mailbox operations | Preserves firmware arbitration | Async response correlation, timeout and restart complexity |

An upstream design may intentionally keep internal types private and export a narrow helper rather than expose a bus type or structure. This reduces accidental coupling and makes a platform transport possible without pretending it is PCI. The v4 platform-NHI cover letter documents this encapsulation direction.

## 10. SoC and silicon integration examples

### ARM64 platform NHI
Map MMIO and IRQs from firmware description; establish DMA mask/IOMMU stream identity; acquire clocks, resets, PHY and power-domain dependencies; handle a wake IRQ from an always-on domain if the primary NHI domain is gated. A wake interrupt only signals that work may be needed; it does not imply the main register block is powered.

### PCIe/NVMe tunnel
Tunnel activation is only one stage. Confirm PCIe adapter Detect/Link state, enumerate downstream, establish BAR/resource mapping, MSI/MSI-X and IOMMU isolation. A tunnel can be active while PCI enumeration fails.

### DisplayPort plus PCIe contention
A DP stream can consume fabric bandwidth while an NVMe tunnel requests capacity. Record requested/reserved/available bandwidth and actual throughput. Do not invent a universal fairness policy; follow hardware/spec capabilities and target driver behavior.

### Audio and USB3
USB3 tunneled traffic can carry an audio interface, but audio XRUN diagnosis must include USB scheduling, isochronous packet completion, host controller, ALSA period deadline and DSP/codec clock domains. USB4 tunnel activation does not prove audio timing.

## 11. Runnable labs (instructions, not executed results)

### Lab A — inspect source and call paths
```sh
git checkout v7.4-rc6
git log --oneline -- drivers/thunderbolt
git grep -n -E 'tb_domain|tb_switch|tb_tunnel|icm' drivers/thunderbolt
git blame drivers/thunderbolt/tunnel.c
```
Expected: commit history and matching source locations. Exact counts depend on checkout.

### Lab B — map software CM and ICM ownership
```sh
git grep -n -E 'icm|mailbox|select_cm|tunnel' drivers/thunderbolt
```
Create a table: caller, context, lock, target object, completion path, error unwind.

### Lab C — inspect platform proposal without applying it
Read [v4 cover letter](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14278.html), [patch 9/14](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html), [patch 12/14](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14290.html) and [patch 13/14](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14284.html). Diff each against v7.4-rc6 before deciding what exists in baseline.

### Lab D — inspect host identity and topology
```sh
find /sys/bus/thunderbolt/devices -maxdepth 2 -type f 2>/dev/null
dmesg -T | grep -i -E 'thunderbolt|usb4|nhi|router|tunnel'
```
Machine-dependent. Empty output does not prove absence of USB4 support.

### Lab E — controlled fault-injection plan
On a disposable test system only, inject failures after each allocation/registration stage in a local test branch. Repeatedly connect/disconnect and suspend/resume. Capture lockdep, KASAN/KCSAN, trace events, PCI enumeration and IOMMU faults. Do not deliberately disrupt a production storage tunnel.

## 12. Observability plan

Correlate:
- NHI event sequence and ring indices;
- domain/router UUID and topology generation;
- CM mode (software/ICM) and firmware protocol version;
- transaction ID, command, timeout and response;
- port state transitions and link-training duration;
- authorization/security result;
- tunnel protocol, path hops and resource allocation;
- PCIe enumeration/AER and IOMMU requester ID;
- runtime-PM usage, wake IRQ, clock/power state;
- child-device add/remove and userspace uevents.

Avoid using a router UUID as a permanent identity if the relevant proposal changes its semantics. Sysfs ABI and thunderbolt-net MAC compatibility must be reviewed explicitly.

## 13. Exercises

**Beginner**
1. Draw the four planes and place router discovery, authorization, tunnel activation and PCI enumeration in the correct plane.
2. Explain why a firmware-created tunnel may exist before Linux discovers the device.
3. Explain why command completion and topology notification are not interchangeable.

**Intermediate**
1. Trace one software-CM and one ICM path in v7.4-rc6.
2. Produce a failure matrix for router configuration and PCIe tunnel activation.
3. Explain how a disconnect invalidates a transaction without immediately freeing its objects.
4. Compare a global CM worker with per-router workers.

**Advanced**
1. Design transaction generation handling for timeout racing with late firmware response.
2. Review the platform-NHI series for resource ownership, module dependency and teardown.
3. Propose a test that distinguishes an authorization failure from PCIe adapter not-ready.
4. Analyze UUID stability and its effect on sysfs and thunderbolt-net identity.

**Staff design review**
1. Define an exactly-once completion invariant across command response, notification, timeout and remove.
2. Specify the proof required before tunnel/path memory and DMA resources can be freed.
3. Design observability sufficient to distinguish firmware, fabric, PCIe and IOMMU failure domains.
4. Explain which operations may safely run in parallel across routers and which require fabric-wide serialization.

## 14. Interview cross-link

See Questions **1137–1146** in [INTERVIEW-QUESTION-BANK.md](../../INTERVIEW-QUESTION-BANK.md): four fundamentals, three implementation/source questions, two debugging scenarios and one staff-level design trade-off.

## 15. References

- [Thunderbolt sources v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Thunderbolt documentation v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/thunderbolt)
- [2019 USB3 tunnel design discussion](https://lkml.indiana.edu/hypermail/linux/kernel/1910.2/08071.html)
- [2020 ICM router-operation proxy rationale](https://lkml.indiana.edu/hypermail/linux/kernel/2011.2/06219.html)
- [USB4 platform NHI v4 cover letter](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14278.html)
- [PCIe NHI opt-in patch](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html)
- [Host router UUID v3 proposal](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/18879.html)
- [Stable PCIe adapter-state fix](https://github.com/torvalds/linux/commit/69a7b98770b7e80deec0465d97710611a0e51774)

**Validation statement:** This lesson and source/review analysis were authored; no kernel build, USB4 tunnel allocation, Thunderbolt enumeration, PCIe hotplug, IOMMU fault injection, suspend/resume, KUnit, kselftest or physical SoC experiment was executed. All labs are reproducible instructions, not reported results.
