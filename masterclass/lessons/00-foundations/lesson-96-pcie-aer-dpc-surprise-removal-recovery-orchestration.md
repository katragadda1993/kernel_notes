# Lesson 96 — PCIe Error Containment, AER, DPC, Surprise Removal and Recovery Orchestration

**Level:** Advanced → Staff Engineer  
**Estimated study time:** 180–220 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Prerequisite:** Lessons 94–95  
**Status:** Source-based lesson; labs are instructions, not claimed executions.

## 1. Learning objectives

By the end, you should be able to:

1. Distinguish PCIe correctable, non-fatal and fatal error reporting from actual recovery guarantees.
2. Explain AER ownership, Root Port reporting, hierarchy scope and the PCI error-recovery callback protocol.
3. Explain DPC containment separately from AER detection and software recovery.
4. Implement a driver recovery state machine without racing submission, IRQ, workqueue, runtime PM or DMA teardown.
5. Handle surprise removal where MMIO reads/writes may fail or return all-ones and device state cannot be trusted.
6. Build evidence-based recovery and validation plans, including reset scope, sibling functions and upper-layer consistency.

## 2. Why this engineering exists

PCIe is a packetized interconnect. Link, transaction and data-link errors are not equivalent to a clean function-level software error. A link can become unreliable while requests are outstanding; a downstream port may isolate traffic; a device may disappear without orderly driver cooperation.

Linux therefore separates error detection/containment from device-driver recovery. AER reports PCIe errors. DPC can contain downstream link failures. PCI core coordinates recovery callbacks for affected devices. The driver must freeze new work, preserve software consistency, decide whether it can recover, and rebuild state only when the framework says the channel/device is usable.

**Documented fact:** the PCI error recovery documentation defines callback phases and result codes. Fatal errors imply a reset path because the link is considered unreliable; non-fatal errors may permit recovery without reset if all affected drivers agree.

**Observed source behavior:** the PCI core walks affected devices and invokes the registered `pci_error_handlers`; AER-specific reporting and generic recovery are related but distinct paths.

**Engineering interpretation:** a driver should model recovery as a transaction with explicit admission control, request disposition, hardware quiescence and reinitialization—not as an arbitrary reset function called from an error log path.

## 3. Architecture and event flow

```text
PCIe Endpoint / Link / Switch
          |
          | TLP/DLLP/link error or surprise link loss
          v
Root Port / Downstream Port
          |
          +---- AER status + masks + severity
          |
          +---- DPC trigger / containment (where supported/configured)
          |
          v
PCIe service drivers / PCI error handling
          |
          v
PCI core recovery coordination
          |
          +--> error_detected()
          +--> mmio_enabled()       [when applicable]
          +--> slot_reset()
          +--> resume()
          |
          v
Endpoint driver state machine
          |
          +--> stop admission / freeze queues
          +--> account outstanding requests exactly once
          +--> establish device DMA quiescence or declare unrecoverable
          +--> rebuild BAR-dependent state, DMA rings, IRQs and firmware
          +--> resume upper layers only after consistency is restored
```

Do not assume every error traverses every callback. The callback sequence depends on severity, reset needs, channel state, bridge hierarchy and PCI core policy. Follow the documentation and exact target kernel implementation.

## 4. Key concepts and distinctions

### 4.1 AER severity

- **Correctable:** protocol/hardware recovery is expected to preserve functionality; normally logged/cleared without driver recovery.
- **Uncorrectable non-fatal:** an error occurred but the hierarchy may remain operational; the PCI recovery policy can allow a no-reset path if affected drivers agree.
- **Uncorrectable fatal:** the channel is treated as frozen/unreliable; reset is required by the recovery policy.

Severity is not a direct measure of application-visible damage. A correctable counter storm may still indicate degrading hardware or signal integrity. A fatal report does not by itself prove which software request was corrupted.

### 4.2 AER versus DPC

AER records/reports error status and severity. DPC is a containment mechanism associated with a Downstream Port: it can disable/contain the link below that port after a trigger. DPC is not a replacement for driver recovery callbacks, and DPC activation does not prove all endpoint DMA or internal firmware activity has stopped.

### 4.3 Surprise removal

Surprise removal means software cannot rely on a graceful device shutdown. The driver must not assume config-space or BAR MMIO access remains valid. Do not poll a dead device indefinitely, perform unsafe read-modify-write sequences, or wait for a completion that can no longer arrive.

### 4.4 Error result codes

The PCI recovery API uses results such as:

- `PCI_ERS_RESULT_CAN_RECOVER`: this driver believes recovery can continue without requesting a reset at this phase.
- `PCI_ERS_RESULT_NEED_RESET`: a reset is needed.
- `PCI_ERS_RESULT_DISCONNECT`: driver cannot recover and should be disconnected.
- `PCI_ERS_RESULT_RECOVERED`: recovery work completed at the relevant phase.

Return values are part of a hierarchy-wide protocol, not local status decoration. One function's request for reset can affect siblings/other functions in the affected hierarchy.

## 5. Driver state machine

A robust driver should make state transitions explicit. Example conceptual states:

| State | New submissions | MMIO allowed | DMA memory reusable |
|---|---|---|---|
| RUNNING | Yes | Yes | No, while requests active |
| QUIESCING | No | Only safe operations | No |
| FROZEN | No | No ordinary device access | No, absent quiescence proof |
| RESETTING | No | Only reset protocol permits | No |
| REINITIALIZING | No | Yes, controlled | Only after old engine quiescent |
| RECOVERED | Yes after resume gate | Yes | Old generation retired |
| DISCONNECTED | No | No | Only after hardware access impossible or isolated |

Use a state lock/atomic transition to close admission, but do not hold a spinlock across sleeping reset, firmware or PCI core operations. Keep a generation/epoch in request metadata so stale completions cannot complete newly reused tags.

### Recovery transaction (conceptual pseudocode)

```c
/* Illustrative pseudocode, not a drop-in driver implementation. */
error_detected(dev, state):
    mark_device_not_accepting_requests()
    freeze_upper_layer_queues()
    mask_or_disable_device_interrupts_if_mmio_is_safe()
    stop_new_dma_submissions()
    record_outstanding_requests_and_generation()

    if state == pci_channel_io_perm_failure:
        mark_disconnected()
        fail_outstanding_requests_once()
        return PCI_ERS_RESULT_DISCONNECT

    if driver_can_prove_channel_still_usable():
        return PCI_ERS_RESULT_CAN_RECOVER

    fail_or_requeue_requests_according_to_subsystem_contract()
    return PCI_ERS_RESULT_NEED_RESET

slot_reset(dev):
    /* PCI core says reset phase has occurred; revalidate resources. */
    verify_config_and_function_state()
    re-establish device-specific state
    allocate/reinitialize queues and DMA mappings
    request/restore IRQ topology as required
    return PCI_ERS_RESULT_RECOVERED or DISCONNECT

resume(dev):
    verify firmware/device ready and queue generation current
    unfreeze upper layer only after all invariants hold
```

Real drivers must follow the framework contract and must not duplicate reset operations that PCI core owns. Callback context and permitted operations must be checked in the pinned implementation before adding sleeps, config accesses or work cancellation.

## 6. API and call-path walkthrough

### 6.1 Registration

A PCI driver provides an error handler table through `struct pci_driver.err_handler`. If no error handler is registered, the PCI core cannot perform driver-specific recovery for that function; documentation notes that such devices will not be recovered.

Pinned source:
- [PCI error recovery documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci-error-recovery.rst)
- [AER HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pcieaer-howto.rst)
- [PCI driver structure and core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci)

### 6.2 Callback responsibilities

- `error_detected()`: stop normal operation, prevent new I/O, decide whether reset is needed or recovery is impossible.
- `mmio_enabled()`: where invoked, test whether limited MMIO access is available and perform permitted recovery steps; do not treat a successful read as proof the entire device is healthy.
- `slot_reset()`: restore function-specific state after framework reset.
- `resume()`: restart normal traffic only after all internal and upper-layer invariants are re-established.

Inspect `drivers/pci/pcie/`, `drivers/pci/pci.c`, `drivers/pci/pcie/aer.c` and the exact error-recovery implementation in the pinned tree. Do not transplant callback assumptions across kernel versions.

### 6.3 DPC

Inspect `drivers/pci/pcie/dpc.c` and PCIe port-service registration. DPC trigger handling and AER reporting can interact; avoid assuming one interrupt corresponds to one isolated error or that DPC automatically invokes the endpoint driver's recovery logic in a simple one-to-one fashion.

### 6.4 Config space and MMIO failure

During link loss, config reads can fail and drivers may observe all-ones values. Check return status from config access APIs; do not use a value-only heuristic where the API exposes an error code. BAR mappings can become unusable. A driver must respect PCI core's recovery phase and avoid speculative MMIO.

## 7. Non-obvious staff-level challenges

### Challenge A — DMA after containment

DPC containment blocks downstream link traffic according to hardware behavior, but the driver must not equate “link contained” with “all internal engines are idle and no write can arrive after recovery.” Endpoint local queues, firmware and posted transactions complicate proof. Establish device-specific stop/reset guarantees and IOMMU isolation before retiring mappings. If the device is physically gone, the system's PCIe/IOMMU topology and platform guarantees matter; document the proof boundary rather than inventing one.

### Challenge B — Multifunction endpoint and shared reset domain

A function-level error may affect a shared firmware engine, internal DMA scheduler or sibling function. FLR scope is defined by PCIe/device behavior, not by the driver's software object boundaries. Coordinate all functions and shared resources; do not reset a sibling's engine behind its driver's back.

### Challenge C — Upper-layer request accounting

NVMe, netdev, DRM and audio have different abort/requeue semantics. A request can race timeout, completion IRQ and recovery worker. Use a single ownership transition (e.g., atomic request state or locked state machine) so completion is exactly once. Do not blindly requeue writes whose device-side execution outcome is ambiguous.

### Challenge D — Recovery worker deadlock

A recovery callback waits for a workqueue to drain while the work item waits for a mutex held by the callback path. Design a lock graph and cancellation contract before using `cancel_work_sync()`. Do not hold callback-required locks while synchronously draining work.

### Challenge E — Firmware restart and stale responses

A DSP/accelerator may restart while mailbox completions from the old epoch are queued. Include firmware generation in command identity; reject stale replies before touching retired buffers. A firmware-ready bit alone is not proof that all old DMA has ceased.

## 8. Alternative designs and trade-offs

| Approach | Advantages | Risks/costs |
|---|---|---|
| Recover in callback synchronously | Direct sequencing | May violate context/latency expectations; deadlock risk |
| Schedule a private recovery worker | Allows complex sleepable work | Must coordinate with PCI core phase and avoid racing resume |
| Disconnect on ambiguous state | Strong containment and simpler safety proof | Availability loss and user-visible failure |
| Attempt in-place repair | Lower downtime | Requires evidence channel and device state remain trustworthy |
| FLR | Narrower reset than secondary bus reset | Shared engines may survive or be affected unexpectedly |
| Secondary bus reset | Broad hierarchy reset | Disrupts siblings and other devices |
| DPC containment | Limits propagation below port | Does not replace endpoint cleanup/recovery |

Upstream tends to favor generic PCI core recovery rather than a private parallel framework because hierarchy coordination, reset ownership and sibling devices belong to the bus subsystem. Device-specific exceptions need documented hardware evidence.

## 9. Debugging playbooks

### AER storm but no visible application failure

1. Capture AER severity, status, mask, requester/source ID and TLP header when valid.
2. Distinguish corrected errors from uncorrectable errors.
3. Correlate counters with link speed/width changes, load, temperature and platform logs.
4. Check whether firmware/BIOS owns or masks reporting.
5. Do not disable AER as the first “fix”; preserve evidence and assess signal integrity/platform firmware.

### Fatal error followed by endless timeout

1. Determine whether error_detected ran and what result each function returned.
2. Verify queue admission closed before outstanding request disposition.
3. Check reset scope and whether slot_reset was reached.
4. Inspect IRQ/workqueue drains for lock cycles.
5. Confirm device-ready and firmware-ready conditions before upper-layer resume.

### Surprise removal causes kernel crash

1. Find the first config/MMIO access after link loss.
2. Inspect error paths for unchecked config access and BAR dereference.
3. Ensure timers, work, IRQ and user entry points are gated.
4. Check reference lifetime independently of hardware availability.
5. Confirm remove/recovery paths are idempotent and serialized.

### IOMMU faults during recovery

Correlate timestamp, requester ID, domain/PASID, IOVA, access direction, queue, request tag, generation, last map/unmap, reset and isolation events. Do not “fix” by widening DMA masks or disabling the IOMMU without evidence.

## 10. Observability and validation

Recommended evidence:
- Kernel AER/DPC logs and PCI topology (`lspci -vv`, `lspci -t`).
- Dynamic debug for PCI service and device-driver recovery paths.
- Tracepoints/ftrace around callback entry/exit, queue freeze, reset, IRQ, request completion and firmware epoch.
- IOMMU fault logs including RID/domain/PASID/IOVA and request generation.
- Lockdep for callback/workqueue lock inversions; KASAN/KCSAN for lifetime/races.
- KUnit for state transitions, exactly-once completion, partial initialization unwind and stale generation rejection.
- kselftest/integration tests for userspace-visible disconnect/reconnect behavior.

Fault-injection ladder:
1. Inject software timeout and allocation failures.
2. Unit-test callback result aggregation and all state transitions.
3. Use QEMU/device emulation only for behaviors it actually models; do not claim it emulates electrical surprise removal or all AER/DPC hardware semantics.
4. On sacrificial hardware, test correctable/non-fatal/fatal reporting, DPC, FLR, hot-unplug and recovery with console and recovery path available.
5. Repeat under active DMA, firmware IPC, runtime PM, CPU hotplug and outstanding userspace I/O.

**Expected evidence, not a claimed result:** every request has exactly one terminal disposition; no stale generation reaches a new queue; no unsafe MMIO after channel failure; no mapping is freed before device access is impossible or isolated; recovery either returns a coherent running device or a clearly disconnected one.

## 11. Runnable inspection lab

On a development machine with pciutils and kernel debug symbols:

```sh
uname -a
lspci -t
lspci -nn
sudo lspci -vv -s <domain:bus:device.function>
dmesg -T | grep -Ei 'AER|DPC|PCIe Bus Error|pcieport'
grep -E 'CONFIG_PCIEAER|CONFIG_PCIE_DPC' /boot/config-$(uname -r) 2>/dev/null
```

Expected output is system-specific: PCI topology and capabilities for devices present, plus any logged AER/DPC events. Absence of AER messages does not prove the feature is unsupported or that the link is error-free. The config path may differ by distribution.

Inspect source from a v7.4-rc6 checkout:

```sh
git checkout v7.4-rc6
git grep -n 'struct pci_error_handlers' include/linux/pci.h
git grep -n 'error_detected\|slot_reset\|mmio_enabled' drivers/pci
git grep -n 'DPC' drivers/pci/pcie
git log --oneline -- Documentation/PCI/pci-error-recovery.rst
```

No command above was executed as part of preparing this lesson.

## 12. Common failure modes

- Treating correctable AER counters as harmless without trend analysis.
- Assuming AER and DPC are interchangeable.
- Performing ordinary MMIO after channel state is frozen.
- Assuming DPC or IRQ synchronization proves DMA quiescence.
- Returning CAN_RECOVER without a defensible channel/device-state basis.
- Reinitializing queues before stale work and completions are excluded.
- Completing or requeueing a request twice.
- Resetting one function while ignoring shared-function resources.
- Blocking in recovery while holding locks needed by workers.
- Assuming QEMU reproduces physical link loss and all platform containment semantics.

## 13. Practical integration examples

- **NVMe:** controller reset/reconnect must coordinate blk-mq request disposition, admin queue, I/O queues, DMA and namespaces.
- **Networking:** stop TX admission, account descriptors, coordinate NAPI/IRQ and carrier state; preserve upper-layer packet ownership rules.
- **Audio DSP:** freeze PCM/ASoC paths, stop period callbacks, invalidate firmware epoch, prove shared-buffer access has stopped before reinitializing streams.
- **PCIe accelerator:** coordinate sibling functions, shared firmware, PASID/SVA and IOMMU domains.
- **SoC/Root Complex:** platform error reporting, firmware-first handling and host-controller recovery may change what Linux observes. Verify platform documentation; do not infer proprietary behavior.

## 14. Exercises

**Beginner**
1. Explain AER severity versus DPC containment.
2. Draw the callback sequence for non-fatal and fatal errors.
3. Explain why a driver without err_handler cannot perform generic PCI recovery.

**Intermediate**
1. Write a state transition table for error_detected → slot_reset → resume.
2. Design exactly-once completion arbitration for IRQ, timeout and recovery.
3. Identify all MMIO/config-space operations that must be gated after surprise removal.

**Advanced / Staff**
1. Prove a DMA retirement condition after DPC + FLR using device and platform evidence.
2. Design recovery for a multifunction endpoint with shared DSP firmware.
3. Build a KUnit matrix for every callback result, partial initialization and stale generation.
4. Propose a trace schema that distinguishes link failure, containment, reset, firmware restart and upper-layer resume without exposing payload data.
5. Compare disconnect versus attempted in-place recovery under ambiguous write completion and quantify availability, integrity and complexity costs.

## 15. Pinned references

- [PCI error recovery — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci-error-recovery.rst)
- [PCIe AER HOWTO — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pcieaer-howto.rst)
- [PCI driver API — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/PCI/pci.rst)
- [PCI core — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci)
- [AER implementation — v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/pci/pcie)
- [PCI header — v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pci.h)
- [PCIe Base Specification](https://pcisig.com/specifications)

**Completion criterion:** demonstrate, from the PCI core contract and endpoint/platform evidence, how the driver prevents unsafe access, accounts every outstanding operation once, and either restores a coherent device or disconnects it safely.
