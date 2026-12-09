# Lesson 100 — USB Type-C, USB Power Delivery, UCSI, TCPM and Connector Policy

**Level:** Advanced → Staff / SoC integration  
**Checkpoint:** 2026-12-09 20:14 IST  
**Source baseline:** Linux v7.4-rc6 (tag-pinned links below).  
**Prerequisite:** Lessons 98–99 (xHCI and gadget/UDC lifetimes).  
**Labs:** Reproducible instructions; not executed in this run.

## Learning objectives

By the end, you should be able to:
1. Separate connector detection, Type-C policy, USB data-role selection, PD power negotiation and high-speed lane routing.
2. Trace a TCPM/TCPCI design and a firmware-managed UCSI design without conflating their ownership.
3. Explain CC1/CC2, orientation, Rp/Rd, attach states, source/sink, VCONN and PD contract transitions.
4. Diagnose power-role/data-role mismatch, silent PPM completion, stale notifications and suspend/resume IRQ storms.
5. Design safe teardown and role/alt-mode changes across controller, PHY, mux, retimer, regulator, firmware and userspace.
6. Build an evidence-based fault-injection and validation plan.

## 1. Why this subsystem exists

USB Type-C standardized a reversible connector and a Configuration Channel (CC) used to detect attachment, cable orientation and initial source/sink relationship. USB Power Delivery (PD) adds a message protocol for negotiating power contracts and coordinating features such as alternate modes. The connector is not itself a USB protocol engine: a Type-C port controller may implement CC detection, while a separate PD PHY/controller and USB host/device controller implement other parts.

Linux therefore separates a **connector class** (representation and policy-facing API), **TCPM** (software Type-C/PD policy state machine for suitable controllers), **TCPCI** (common register-level interface for compliant port controllers), and **UCSI** (firmware/PPM command interface). This split is not accidental duplication: some systems expose a relatively simple controller that needs OS policy; others contain an autonomous controller/EC/firmware policy engine and expose commands/events to the OS.

Documented architecture: the Type-C class intentionally provides a common userspace-facing representation; port drivers register ports/partners/cables and report role, identity and alternate-mode state. See the pinned Type-C documentation below.

## 2. Architecture and ownership

```text
USB-C receptacle / CC pins
       |
       +--> TCPC (I2C/SPI) + PD PHY ----> TCPM policy state machine
       |                                      |
       |                                      +--> Type-C class
       |                                      +--> USB role switch
       |                                      +--> VBUS/VCONN regulators
       |                                      +--> Type-C mux / retimer
       |
       +--> EC / PPM firmware ------------> UCSI transport driver
                                              |
                                              +--> UCSI core
                                                    |
                                                    +--> Type-C class
                                                    +--> role/connector events

Type-C orientation --> orientation switch
Data role ----------> USB host/device role switch
PD alternate mode --> mode mux + retimer + display/USB4 subsystem
Power role ---------> source/sink policy + VBUS/VCONN power path
USB controller -----> xHCI host or DWC3/UDC peripheral path
```

**Critical distinction:** power role (Source/Sink) is not data role (DFP/UFP). A port may be a power source while acting as USB device, or consume power while acting as USB host, depending on negotiated capabilities and policy. Never derive one role from the other.

### Component boundaries

- **Type-C connector class:** models port, partner, cable, plugs and alternate modes. It is not a PD policy engine.
- **TCPM:** runs policy/state machines when OS controls a compatible TCPC/PD PHY.
- **TCPCI:** abstracts common TCPC registers; board/controller drivers supply transport and quirks.
- **UCSI core:** translates UCSI commands and notifications to Linux connector objects. A transport-specific driver communicates with PPM over ACPI, I2C, PCI or another platform mechanism.
- **USB role switch:** selects host/device data path; it does not negotiate PD power.
- **Type-C mux/switch/retimer:** routes SuperSpeed/DP/USB4 lanes and orientation. Mux mode and orientation are separate logical controls even when one physical chip implements both.
- **Regulator/power-supply/charger drivers:** control/report actual power-path resources; connector state alone does not prove VBUS is electrically valid.
- **DWC3/xHCI/UDC:** own controller mode and transfer lifecycle; connector policy requests a role change but must not free controller DMA state itself.

## 3. CC and attach fundamentals

A Type-C port presents CC pins. Rp advertises source current capability; Rd indicates a sink. The port controller detects attach/detach and cable orientation based on CC state. A dual-role port can toggle between source and sink detection. Accessory terminations can indicate audio/debug accessory modes; these must not be mistaken for ordinary USB attachment.

After attach:
1. Determine partner and orientation.
2. Establish initial default power relationship and safe 5 V behavior.
3. Enable the appropriate VBUS/VCONN path when policy requires it.
4. Determine data role and configure USB host/device controller.
5. If PD is supported, exchange capabilities and negotiate a contract.
6. If alternate mode is supported, discover identities/SVIDs/modes and configure mux/retimer after a valid configuration is agreed.

Do not assume a high-voltage PD contract exists because the cable is attached. Do not assume USB 3.x lane routing is valid merely because USB 2.0 enumeration succeeds.

## 4. Power Delivery: messages and contract reasoning

PD communication uses structured messages over the CC channel. At a conceptual level:
- Source_Capabilities advertises source PDOs.
- Request selects an acceptable operating point.
- Accept acknowledges the request.
- Power supply transition and PS_RDY indicate completion of the transition.
- Reject/Wait/Soft_Reset/Hard_Reset lead to different recovery paths.

The policy engine must consider partner capabilities, cable identity/current rating, board power budget, thermal limits and local regulator/charger constraints. A PDO in a partner's advertised list is not automatically safe for this board.

**Engineering interpretation:** treat the PD contract as a distributed agreement with asynchronous acknowledgements, not a synchronous register write. The kernel must reconcile protocol state, measured/controlled power path and published connector state. A timeout is not evidence that the partner did not act; after timeout, state may be uncertain and require protocol recovery or re-discovery.

## 5. TCPM / TCPCI call-path walkthrough

For a TCPCI-based design, inspect the target driver and follow this conceptual path:
1. I2C/SPI TCPC probe initializes regmap/IRQ/resources and registers a TCPM port.
2. TCPM obtains controller operations and port capabilities.
3. TCPC alert IRQ reports CC/PD status changes.
4. TCPM reads status/message registers and advances its state machine.
5. TCPM requests VBUS/VCONN or role changes through configured callbacks/resources.
6. Connector class notifications update role, partner and cable representation.
7. USB role switch and mux/retimer consumers configure data path.

APIs and structures to inspect in the pinned source: `tcpm_register_port()`, `tcpm_unregister_port()`, `struct tcpc_dev`, `struct tcpm_port`, `typec_register_port()`, `typec_set_orientation()`, `typec_set_pwr_role()`, `typec_set_data_role()`, `usb_role_switch_set_role()`, `typec_set_mode()`. Check exact prototypes and error semantics in the target tag; do not copy signatures from a different kernel version.

Why not put all policy in a board driver? That couples protocol logic to each SoC, duplicates corner cases, makes compliance fixes inconsistent and impedes reuse. Why not force TCPM on every platform? Autonomous PD controllers and firmware-managed systems already own policy; running a second state machine risks conflicting commands and incorrect power transitions.

## 6. UCSI / PPM call-path walkthrough

UCSI defines an OS-to-Platform Policy Manager interface, not a single transport. A UCSI transport driver supplies command/notification transport; UCSI core handles command lifecycle and connector reporting.

Conceptual path:
1. Transport probe maps shared memory/ACPI operation region or bus endpoint and registers the UCSI interface.
2. UCSI core initializes PPM, obtains capabilities and registers connector objects.
3. PPM notification indicates command completion or connector change.
4. UCSI core reads connector status and reports role/partner/alternate-mode state.
5. Userspace sees the Type-C class objects under `/sys/class/typec/`.

A silent or lost PPM completion can leave a synchronous command waiting even if firmware has completed the operation. Recovery must distinguish lost notification from failed command, serialize access to shared command buffers, and avoid replaying non-idempotent commands blindly.

**Concurrency/lifetime:** ACPI notification/work, command timeout, transport IRQ and remove can overlap. Stop new commands, disable/flush notifications and work, complete/cancel waiters, detach connector objects and only then release transport resources. A devm mapping does not synchronize asynchronous callbacks.

## 7. Alternate modes, muxes and retimers

DisplayPort/USB4 alternate modes require discovery and negotiation, followed by lane assignment and hardware configuration. The connector class separates:
- orientation switch (flip lane mapping),
- mode mux (USB/DP/other lane mode),
- retimer (signal conditioning/equalization),
- USB data-role switch (host/device controller selection).

One physical chip may implement several functions, but logical ownership should remain separated. The Type-C class documentation explains why orientation and mode are separate APIs: port policy owns orientation while alternate-mode drivers own mode selection.

A common failure is configuring the mux before negotiation completes or restoring USB mode during an active DP mode. Another is reporting an alternate mode as active before retimer/mux programming succeeded. Roll back to a safe state if hardware configuration fails; publish state only when the owning subsystem's contract allows it.

## 8. SoC integration: power, firmware and audio/display

A realistic SoC path can include:
- TCPC on I2C with alert GPIO/IRQ.
- PD PHY integrated in PMIC.
- VBUS boost regulator and discharge path.
- VCONN switch/current limit.
- USB2 PHY plus SuperSpeed PHY.
- DWC3 controller with xHCI or UDC role.
- orientation/mode mux and retimer.
- EC/SCMI/firmware-mediated power or mux controls.
- DisplayPort bridge/DRM and USB audio endpoints.

Build a dependency graph before writing code. Probe deferral is expected when regulator, PHY, mux, retimer, firmware transport or role-switch provider is not ready. Avoid circular supplier/consumer dependencies. Firmware ownership must be explicit: Linux should not manipulate a power rail or mux that firmware concurrently controls unless the interface defines arbitration.

Power-budget example (illustrative, not a board specification): if a system can supply 45 W total and internal thermal/power policy reserves 18 W, the external PD policy must not promise a 60 W PDO merely because the partner requests it. The actual policy must use board-approved limits and the negotiated cable rating.

Audio connection example: a Type-C analog audio accessory mode is not USB Audio Class. A USB headset instead enumerates through the USB host path; DP Alt Mode may use the same connector concurrently with USB lanes depending on pin assignment. Keep connector detection, USB audio enumeration and codec routing separate.

## 9. Failure-first engineering scenarios

### A. PD contract says 9 V, board remains at 5 V
Possible causes: source accepted request but power transition/PS_RDY never completed; regulator/charger path failed; measurement is stale; firmware owns the rail; command completion was lost. Capture PD message sequence and power-supply/regulator events. Never infer electrical voltage solely from a Type-C sysfs attribute.

### B. Data role says host, no USB device enumerates
Check role-switch provider, xHCI/DWC3 controller state, PHY power, orientation, mux and clocks. Confirm the controller actually completed role transition. A role notification is not proof of link training.

### C. Orientation works at USB2 but SuperSpeed fails
USB2 D+/D- path may not depend on the same SuperSpeed mux. Inspect orientation switch state, mux pin assignment, retimer configuration, lane mapping and high-speed PHY. Validate both plug orientations.

### D. Suspend/resume produces an IRQ storm
Determine whether the TCPC alert is level-triggered and remains asserted, whether status was acknowledged, and whether the controller/IRQ wake configuration was restored in the right order. Do not mask the IRQ permanently as a workaround without preserving wake and event semantics.

### E. UCSI command hangs during remove
Race among synchronous command waiter, PPM notification, timeout worker and transport teardown. Ensure all waiters reach a terminal state and callbacks are synchronized before freeing shared memory. Never wait for completion after destroying the notification source.

### F. PD hard reset while DP Alt Mode active
The partner/cable/mode state may become invalid. Tear down or revalidate mux/retimer and display link state according to the policy engine's state transitions; do not leave a stale active-mode object or route lanes based on pre-reset assumptions.

## 10. Lab 1 — inspect Type-C objects and role state

On a system with Type-C support:
```sh
ls -l /sys/class/typec/
find /sys/class/typec -maxdepth 3 -type f | sort
for f in /sys/class/typec/port*/{power_role,data_role,port_type,orientation}; do
  [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done
```
Expected: zero or more port objects. Attributes depend on controller/firmware capabilities and kernel configuration. No Type-C port is a valid result on systems without connector-class registration. Do not write role attributes during this inspection lab.

## 11. Lab 2 — inspect UCSI/TCPM configuration and logs

```sh
zgrep -E 'CONFIG_(TYPEC|TYPEC_TCPM|TYPEC_TCPCI|TYPEC_UCSI|USB_ROLE_SWITCH)' /proc/config.gz 2>/dev/null || true
dmesg -T | grep -Ei 'ucsi|tcpm|tcpc|typec|pd|role.switch|retimer'
ls -l /sys/bus/platform/drivers/ 2>/dev/null | grep -Ei 'ucsi|tcpm'
```
Expected: configuration and log output only for enabled/discovered components. An absent driver name does not prove hardware is absent; it may be built-in, ACPI-enumerated or firmware-owned.

## 12. Lab 3 — controlled PD/role observation

On a dedicated development board with approved power instrumentation:
1. Record initial connector, power-supply, regulator and role state.
2. Attach a known-good sink/source and rated cable.
3. Capture TCPC/PD debug trace if the driver supports it; do not enable raw message logging on production systems.
4. Correlate Source_Capabilities, Request, Accept, PS_RDY with measured VBUS and reported power role.
5. Repeat with a cable/partner with lower capability.
6. Unplug during negotiation and verify all work/waiters terminate.
7. Repeat suspend/resume with wake enabled and disabled.

Expected: a trace showing the platform-specific attach/contract transitions and safe detach. No universal PDO, timing or voltage trace is promised. Do not use improvised loads or probe live high-voltage VBUS without rated equipment and lab procedures.

## 13. Validation strategy

- **KUnit:** isolate PDO selection/budget logic, command state transitions, timeout/recovery and role-state invariants.
- **kselftest/integration:** sysfs connector appearance, notification delivery, repeated attach/detach, suspend/resume and role changes.
- **Fault injection:** lost PPM notification, delayed command completion, TCPC I2C error, regulator failure, mux failure, partner detach mid-negotiation, PD hard reset, IRQ stuck asserted.
- **Concurrency:** KCSAN/lockdep for state/notification locks; KASAN for transport and connector lifetime; workqueue/IRQ teardown stress.
- **Tracing:** correlate TCPC IRQ, command ID, PD message, regulator event, role-switch request, mux operation, USB controller state and userspace uevent using timestamps and a connection-generation ID.
- **Hardware:** validate CC orientation, VBUS/VCONN current limits, discharge, PD contract, PHY/link training, retimer and thermal behavior with appropriate instruments.

A debugfs log is not a proof of electrical behavior. A successful PD message exchange is not proof the regulator delivered the promised rail. A Type-C class role value is not proof the USB controller and mux reached the same state.

## 14. Design alternatives and trade-offs

| Design | Strength | Cost / risk |
|---|---|---|
| TCPM + TCPCI OS policy | Reusable policy, transparent state machine, easier kernel tracing | OS must meet timing/IRQ requirements; more software state and power-management complexity |
| Autonomous PD controller + UCSI/firmware | Firmware can manage low-power/always-on behavior; less host timing dependence | Opaque policy, transport/notification recovery, firmware version dependencies |
| Board-specific monolithic driver | Quick prototype for a unique fixed design | Duplicated policy, weak portability, difficult review/upstream acceptance |
| Separate connector/mux/role/power providers | Clear ownership, reuse, subsystem interfaces | Dependency ordering and cross-subsystem transaction/rollback are harder |

An upstream-friendly design generally uses existing Type-C class, TCPM/UCSI, regulator, PHY, mux, role-switch and power-supply frameworks rather than exposing private board policy through ad hoc sysfs knobs.

## 15. Beginner / intermediate / advanced exercises

**Beginner**
- Explain CC, Rp, Rd, orientation, source/sink and DFP/UFP.
- Draw the difference between TCPM and UCSI.
- Explain why a Type-C connector can expose USB2 but fail SuperSpeed.

**Intermediate**
- Trace a TCPCI alert from I2C IRQ through TCPM to Type-C class and USB role switch.
- Design a state table for detach during PD negotiation.
- Explain why mux orientation and alternate-mode selection are separate controls.
- Calculate a safe source PDO selection from a hypothetical board power budget and cable rating.

**Advanced / Staff**
- Design UCSI command-generation IDs to reject stale completion/notification after reset and reconnect.
- Specify a rollback protocol if PD contract succeeds but VBUS regulator programming fails.
- Review a firmware-owned mux/retimer design for ownership conflicts and probe dependencies.
- Define a suspend/resume ordering that preserves wake detection while avoiding a stuck level IRQ.
- Propose observability fields that allow a field report to distinguish CC attach, PD contract, role switch, mux state and actual USB link state.

## 16. Source archaeology checklist

On a full Linux checkout pinned to v7.4-rc6:
```sh
git log --oneline v7.4-rc6 -- drivers/usb/typec/tcpm
git log --oneline v7.4-rc6 -- drivers/usb/typec/ucsi
git log --oneline v7.4-rc6 -- drivers/usb/typec/class.c
git blame v7.4-rc6 -- drivers/usb/typec/tcpm/tcpm.c
git blame v7.4-rc6 -- drivers/usb/typec/ucsi/ucsi.c
```
For each design decision, label: **documented rationale** (commit/maintainer text), **observed behavior** (code path), and **engineering interpretation** (your conclusion). Review lore threads and maintainer replies before describing a proposal as accepted. Do not infer undocumented proprietary EC/PMIC behavior.

## 17. Pinned upstream references

- [Type-C connector class documentation — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/usb/typec.rst)
- [Type-C class implementation — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/typec/class.c)
- [TCPM implementation — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/typec/tcpm/tcpm.c)
- [TCPCI core — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/typec/tcpm/tcpci.c)
- [UCSI core — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/typec/ucsi/ucsi.c)
- [UCSI ACPI transport — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/typec/ucsi/ucsi_acpi.c)
- [Type-C mux and retimer APIs — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/usb/typec)
- [USB role-switch API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/usb/roles/class.c)
- [Regulator framework — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/regulator)
- [Linux USB mailing list](https://lore.kernel.org/linux-usb/)
- [Linux Type-C/PD specification resources](https://www.usb.org/usb-charger-pd)

---
**Validation statement:** This lesson was authored from pinned source documentation and current review evidence. The commands are labs, not claimed execution. No kernel build, PD analyzer capture, TCPC I2C transaction, power measurement, role swap, suspend/resume or physical board validation was run.
