# Lesson 33 — Linux Virtualization, Virtio, VFIO, IOMMU Isolation and SR-IOV

**Source baseline:** Linux v7.4-rc5 (teaching baseline); links below pin the baseline.  
**Suggested time:** 90–120 minutes.  
**Learning paths:** 2, 3, 4, 5 and 6; driver lifecycle/capstone.

## Learning objectives

By the end, you should be able to:
- Trace KVM's userspace ABI from VM creation to vCPU execution and distinguish KVM acceleration from a complete VMM.
- Explain virtio split/packed virtqueues, descriptor ownership, notifications, DMA mapping and vhost acceleration.
- Explain why VFIO assigns an IOMMU isolation boundary rather than merely handing a PCI function to a process.
- Distinguish an IOMMU group, device, IO address space, guest physical address and host physical address.
- Describe SR-IOV PF/VF lifecycle, interrupt remapping, reset constraints and migration limits.
- Design safe teardown/recovery when a guest, host driver, IOMMU and physical device disagree about ownership.

## 1. Why virtualization exists — and why passthrough is hard

Virtualization multiplexes hardware among isolated guests while preserving useful device semantics and performance. CPU virtualization uses hardware-assisted privilege/translation mechanisms; device virtualization must additionally virtualize registers, interrupts, DMA, reset, errors and firmware state.

Three broad designs are common:

| Design | Data path | Strength | Cost / risk |
|---|---|---|---|
| Emulated device | Guest MMIO/PIO intercepted by VMM | Portable, observable, easy to migrate | Trap overhead; device model complexity |
| Paravirtual device (virtio) | Shared queues between guest and host backend | Efficient, explicit contract, portable | Guest/backend cooperation; queue correctness |
| Direct assignment (VFIO) | Guest controls assigned physical function/VF | Near-native device behavior | IOMMU/reset/interrupt isolation and migration constraints |

A fourth pattern, mediated devices or vendor-specific virtual functions, shares a physical accelerator through a device-specific scheduler. It is not equivalent to assigning a complete independent PCI function.

### Historical/design rationale

KVM entered mainline in Linux 2.6.20 (2007), using Linux as the host process/resource foundation while hardware virtualization extensions execute guest code. Virtio evolved as a standardized paravirtual I/O contract to avoid emulating every legacy device register and bus transaction. VFIO replaced unsafe ad-hoc userspace device access with a framework built around IOMMU isolation and device ownership. SR-IOV standardizes PCIe physical functions and lightweight virtual functions, but it does not magically make each VF independently resettable or migratable.

Facts above are historical context; the exact platform's interrupt remapping, reset topology, ACS and migration support must be verified from hardware and firmware documentation. Never infer isolation from the presence of a VF alone.

## 2. Architecture and address domains

```mermaid
flowchart TB
  VMM[QEMU / VMM userspace] --> KVM[KVM ioctl + vCPU run]
  KVM --> CPU[Hardware virtualization]
  VMM --> Q[virtio device model / vhost backend]
  Q <--> G[Guest virtio driver]
  G --> VR[virtqueue descriptors]
  VR --> H[Host backend / vhost]
  H --> HOST[Host storage / network / accelerator]
  VMM --> VFIO[VFIO device interface]
  VFIO --> IOMMU[IOMMU domain + IOVA mappings]
  IOMMU --> PF[Assigned PCI function or VF]
  PF --> HW[DMA / MSI-X / device engine]
```

Keep these address spaces distinct:

- **GVA:** guest virtual address translated by guest page tables to **GPA**.
- **GPA:** guest physical address visible to the guest OS.
- **HPA:** host physical memory address.
- **IOVA:** address issued by a DMA-capable device and translated by the host IOMMU.
- **Guest IOMMU:** may expose a virtual IOMMU to the guest; nested translation can compose guest IOVA/GPA with host mappings.

A guest DMA address is not automatically a host physical address. The hypervisor must establish a safe mapping and enforce permissions. Interrupt remapping similarly prevents a device from targeting arbitrary host interrupt destinations.

## 3. KVM: control plane and vCPU execution

KVM is a kernel accelerator/API; QEMU or another VMM provides machine construction, firmware, device models, memory layout and lifecycle policy.

Typical userspace sequence:
1. `open("/dev/kvm")`, query `KVM_GET_API_VERSION`, check capabilities.
2. `KVM_CREATE_VM` creates a VM fd.
3. Register guest memory with `KVM_SET_USER_MEMORY_REGION`.
4. Create vCPU with `KVM_CREATE_VCPU`; mmap the `kvm_run` shared page.
5. Configure architecture-specific registers/control state and optional irqchip/routing.
6. Loop on `KVM_RUN`; inspect `kvm_run.exit_reason` for MMIO, I/O, HLT, shutdown, internal error or other exits.
7. VMM emulates or services exits, injects interrupts and resumes the vCPU.

The exact setup differs by architecture and machine type. Do not copy x86 control-register setup into arm64. KVM API is a UAPI; consult the pinned documentation and headers.

**Call path (conceptual):** userspace KVM_RUN ioctl → KVM vCPU run path → architecture-specific guest entry → VM exit → exit reason/handler → return to userspace when emulation/service is required. A guest can execute many instructions without a userspace exit; not every guest operation traps.

Important structures/APIs:
- `struct kvm`, `struct kvm_vcpu`, `struct kvm_run`
- `KVM_CREATE_VM`, `KVM_CREATE_VCPU`, `KVM_RUN`
- `KVM_SET_USER_MEMORY_REGION`, `KVM_IRQFD`, `KVM_IOEVENTFD`
- Architecture-specific MMU, interrupt and nested-virtualization code

Source baseline:
- [KVM API documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/virt/kvm/api.rst)
- [KVM x86 implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/arch/x86/kvm)
- [KVM arm64 implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/arch/arm64/kvm)
- [KVM core](https://github.com/torvalds/linux/tree/v7.4-rc5/virt/kvm)

## 4. Virtio and virtqueue ownership

Virtio makes the guest driver and backend cooperate through queues. A split virtqueue has:
- descriptor table: buffer address/length/flags/next;
- available ring: guest publishes buffers for backend consumption;
- used ring: backend publishes completed buffers for guest reclamation.

A packed ring combines descriptor and ownership/wrap information differently. Feature negotiation controls layout and optional behavior; do not assume split and packed indices are interchangeable.

Typical transmit-like flow:
1. Driver obtains free descriptor(s), maps payload for the correct DMA device/domain.
2. Fill descriptor chain; publish available entry and index with required ordering.
3. Notify backend only when suppression/event logic says a kick is required.
4. Backend consumes descriptor, performs operation and publishes used entry.
5. Guest observes completion, validates ID/length, unmaps and returns descriptor to free list.

The device/backend must not read a descriptor before the guest publishes it, and the guest must not consume used data before observing the producer's publication. Use virtio-defined barriers and accessors; a CPU lock alone does not establish device-visible ordering.

Important Linux APIs:
- `virtio_find_vqs()`, `virtqueue_add_sgs()`, `virtqueue_kick_prepare()`, `virtqueue_notify()`
- `virtqueue_get_buf()`, `virtqueue_disable_cb()`, `virtqueue_enable_cb_prepare()`
- `virtio_device_ready()`, `del_vqs()`
- vhost backend: `vhost_dev`, `vhost_virtqueue`, eventfd notification and memory-table handling

vhost moves parts of the backend data path into the host kernel to reduce userspace scheduling/copy overhead. It does not remove queue validation, memory pinning, IOTLB invalidation or teardown obligations.

Source:
- [virtio core](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/virtio)
- [virtio ring implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/virtio/virtio_ring.c)
- [vhost implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/vhost)
- [virtio specification](https://docs.oasis-open.org/virtio/virtio/v1.3/virtio-v1.3.html)

## 5. VFIO, IOMMU groups and iommufd

VFIO allows a userspace driver (often a VMM) to control a device while the kernel maintains device and DMA isolation. The IOMMU group represents the minimum isolation unit exposed by the platform's topology and isolation capabilities. It can contain more than one function. ACS topology, bridges, multifunction devices and firmware setup can affect grouping.

Modern VFIO supports device cdev and iommufd-based flows; legacy group/container interfaces remain relevant for compatibility. The conceptual flow is:
1. Identify device and its IOMMU group; ensure every device in the group is safely detached/owned.
2. Bind the device to vfio-pci or an appropriate VFIO bus driver.
3. Open VFIO device interface and bind an iommufd context / IO address space.
4. Map guest RAM into IOVA ranges with explicit read/write permissions.
5. Configure device regions, interrupts and reset; pass the device fd to VMM.
6. On teardown, stop guest submissions, stop device DMA, invalidate mappings and drain interrupts before releasing memory/device ownership.

Do not treat `VFIO_NOIOMMU` as secure passthrough. It explicitly lacks DMA isolation and is unsuitable for safely assigning a DMA-capable device to an untrusted guest.

Source:
- [VFIO driver API documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/vfio.rst)
- [IOMMUFD documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/userspace-api/iommufd)
- [VFIO core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/vfio/vfio_main.c)
- [VFIO PCI](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/vfio/pci)
- [IOMMU groups](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/iommu)

## 6. SR-IOV, interrupts and reset

A PF owns physical function management and can expose VFs. VFs have their own PCI function identity and resources, but share physical silicon, firmware, power and often reset domains. The PF driver typically enables/disables VFs through PCI SR-IOV APIs; a VF driver binds independently.

- `pci_enable_sriov()` / `pci_disable_sriov()`
- `pci_num_vf()`, `pci_iov_virtfn_devfn()`
- MSI-X vector allocation and interrupt remapping must be considered per function.
- FLR is function-level reset, not proof that shared PF/VF resources or firmware state are isolated.
- A PF reset can disrupt VFs; device-specific reset semantics must be documented and tested.

**Non-obvious design question:** Is one VF a true isolation boundary for queue state, memory, interrupts, error reporting, reset and firmware? Build an explicit resource ownership matrix; do not answer from PCI enumeration alone.

## 7. Migration: what must move?

Live migration requires capturing/restoring all guest-visible state and coordinating dirty memory, CPU state, virtual device state and in-flight I/O. Generic virtio devices may support migration through VMM/device-state protocols. A directly assigned device can migrate only if its device/driver exposes a reliable state save/restore interface and the platform supports compatible destination hardware. SR-IOV does not imply migration support.

Migration blockers include:
- in-flight DMA not quiesced or replayable;
- queue indices/descriptors inconsistent at snapshot;
- device firmware state not exportable;
- destination lacks compatible device/firmware/interrupt topology;
- dirty guest memory or IOMMU mappings not tracked;
- reset/restore path not deterministic.

Treat migration as a protocol with explicit pre-copy, stop-and-copy, restore and resume phases, not a single ioctl.

## 8. Concurrency, lifetime and error unwind

| Resource | Owner | Must be quiesced before release |
|---|---|---|
| VM/vCPU fd and `kvm_run` mapping | VMM process + KVM refs | vCPU threads and irq routing |
| Virtqueue descriptor/buffer | guest driver until published; backend until used completion | backend worker, notification and DMA |
| vhost memory/IOTLB | vhost backend | in-flight accesses and invalidation callbacks |
| VFIO device | VFIO core + bus driver + userspace fd | guest access, IRQs, DMA and reset |
| IOMMU mapping/pinned pages | iommufd/VFIO | device bus mastering and outstanding transactions |
| PF/VF resources | PF driver/firmware/device | dependent VF queues, interrupts and shared reset |

A safe teardown ordering is a proof obligation:
1. Stop new guest requests and VMM queue kicks.
2. Mask guest-visible interrupts and synchronize host IRQ handlers/work.
3. Stop queue engines; disable bus mastering or perform device reset only using documented semantics.
4. Prove DMA is idle (device status, completion/drain or reset guarantee); a timeout alone is not proof.
5. Drain vhost workers, callbacks and delayed work; prevent stale queue-generation completions.
6. Unmap IOVAs and invalidate IOTLB only after DMA cannot continue; release pinned pages.
7. Release VFIO/device/PF/VF state and finally VMM references.

**Never** unmap guest memory while a physical device can still DMA to its IOVA. A late completion after queue recreation must not be accepted merely because its queue index/CID is reused; use lifecycle generations or guaranteed quiescence.

## 9. Failure-first engineering — Think Beyond the Driver

At least three non-obvious scenarios to design and test:

1. **Guest reset while a PCIe device has posted writes in flight.** What proves writes are drained before IOVA reuse? Compare device FLR, bus reset and queue-stop mechanisms; build a reset epoch and quarantine memory until a documented idle boundary. Test with IOMMU fault logging and delayed completion injection.
2. **VF reset while PF firmware reconfigures shared resources.** Define PF/VF ownership, serialization, mailbox protocol versioning and failure rollback. Inject firmware timeout halfway through VF enable/disable; verify no orphaned vectors, queues or stale sysfs devices.
3. **Virtqueue notification suppression loses a wakeup on weakly ordered hardware.** Review descriptor/index publication barriers and event-index logic. Compare polling, interrupt-only and adaptive moderation; measure CPU cost versus tail latency. Test wraparound, index rollover and producer/consumer concurrency.
4. **Migration begins while vhost has an IOTLB invalidation pending.** Define the ordering between stop, worker drain, memory-table update and snapshot. Test repeated map/unmap while traffic is active; assert no stale host mapping is used after invalidation.
5. **IOMMU group includes an apparently unused bridge/function.** Determine topology/ACS isolation rather than bypassing the group restriction. Compare whole-group assignment, firmware/topology remediation and paravirtual fallback; never claim security based on an unsafe override.

## 10. Debugging and observability

Useful host-side evidence:
- `lspci -nnk -vv`, `lspci -t`, `readlink /sys/bus/pci/devices/0000:BB:DD.F/iommu_group`
- `find /sys/kernel/iommu_groups -maxdepth 3 -type l`
- `dmesg` for IOMMU faults, AER, VFIO and reset messages
- `trace-cmd`/ftrace for IRQ, workqueue, scheduler and IOMMU events when enabled
- KVM tracepoints and perf/kvm tools for VM exits and vCPU scheduling
- vhost/virtio statistics, queue indices, eventfd counts and backend latency
- `/sys/bus/pci/devices/.../sriov_totalvfs`, `sriov_numvfs`, `virtfn*`

Debug sequence:
1. Establish exact host kernel, firmware, IOMMU mode, device BDF and group.
2. Prove isolation topology and binding state before assigning.
3. Check guest memory registration and IOVA permission/range.
4. Correlate guest driver queue state with host backend/device completions.
5. Inspect IRQ vector delivery and interrupt remapping.
6. On reset/hang, capture outstanding requests and queue generation before teardown; never free first and inspect later.

## 11. Runnable lab

Directory: [lesson-33-virtualization-lab](lesson-33-virtualization-lab/).

This is a deterministic userspace model of virtqueue ownership, IOVA permission checks and teardown gates. It is deliberately not a KVM, IOMMU or VFIO emulator.

```sh
make clean check
make clean check CFLAGS='-O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer'
```

Expected output:
```
Virtualization lifecycle model: 10 assertions passed
SUMMARY: 0 failure(s)
```

The model checks descriptor publication/consumption, invalid used IDs, DMA permission/range, rejecting unmap while DMA is active, and refusing release before queue/device quiescence. Actual execution status must be recorded in the lab validation log; no kernel or hardware test is implied.

## 12. Exercises

- **Beginner:** Draw the GVA→GPA→HPA path for a guest CPU load and the guest IOVA→host IOVA→HPA path for assigned-device DMA.
- **Intermediate:** Add a second outstanding virtqueue descriptor and handle out-of-order completion without double-free.
- **Advanced:** Design a VFIO reset state machine with stop-submission, IRQ drain, DMA-idle proof, IOMMU unmap and rollback after timeout.
- **Staff:** Evaluate whether an SR-IOV NIC VF is safe to assign and migrate. Produce a matrix covering isolation, queue resources, interrupts, reset domains, firmware state, error reporting and destination compatibility.

## 13. Knowledge check

1. Why is KVM not itself a complete VMM?
2. What is the difference between split and packed virtqueues?
3. Why must descriptor publication use virtio-defined ordering?
4. Why can one IOMMU group contain multiple PCI functions?
5. Why is VFIO no-IOMMU mode not secure passthrough?
6. Does SR-IOV guarantee independent reset or migration? Why not?
7. What must happen before unmapping guest memory from an assigned device?
8. Why is a queue index or CID insufficient to reject every stale completion after reset?
9. How does vhost change the data path, and which lifetime obligations remain?
10. What device state must a migration protocol capture beyond guest RAM?

### Answer checkpoints

1. KVM supplies kernel virtualization primitives and vCPU execution; the VMM supplies machine model, firmware, devices, policy and lifecycle.
2. Split uses separate descriptor/available/used structures; packed uses combined descriptors with wrap/ownership flags.
3. It orders producer data before ownership publication and prevents consumer use before completion publication.
4. Hardware topology and isolation constraints may prevent safe independent DMA isolation; group is the minimum assignable unit.
5. It lacks IOMMU DMA translation/isolation and can permit device DMA into arbitrary host memory.
6. No. PF/VF may share reset, firmware, power and migration state.
7. Stop new I/O, mask/synchronize interrupts, stop device DMA and prove idle, drain workers/completions, then invalidate/unmap.
8. Identifiers are reusable; stale events need quiescence or generation/epoch validation.
9. vhost moves backend processing into kernel; IOTLB, memory pinning, worker drain, notification and teardown remain.
10. vCPU/device registers, queue state, interrupt state, in-flight I/O semantics, firmware state and compatible device configuration.

## 14. Upstream source archaeology and evidence

This lesson uses v7.4-rc5 as the source baseline. VFIO documentation describes the group-based isolation model and its userspace setup; modern kernel code also has device-cdev/iommufd paths. Do not collapse these interfaces into one generic sequence. The pinned VFIO core shows explicit rejection of unsafe assumptions around no-IOMMU mode and checks cache-coherency capability for IOMMU-backed registration.

The pinned virtio ring implementation documents compatibility quirks in DMA mapping: some legacy virtio devices bypass the DMA API, while systems with a physical IOMMU or Xen require mapping. This is a deliberate compatibility constraint, not a pattern for new drivers. New implementations should follow the current virtio/DMA contract and device-specific feature negotiation rather than copy old quirks.

The kernel VFIO API and KVM API are UAPIs; review compatibility against the target release. Proposed changes and linux-next behavior must be classified separately from released functionality.

## References

- [KVM API — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/virt/kvm/api.rst)
- [VFIO documentation — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/vfio.rst)
- [IOMMUFD documentation — v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/userspace-api/iommufd)
- [virtio ring — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/virtio/virtio_ring.c)
- [vhost — v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/vhost)
- [VFIO core — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/vfio/vfio_main.c)
- [PCI SR-IOV API — v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/pci/iov)
- [Virtio specification 1.3](https://docs.oasis-open.org/virtio/virtio/v1.3/virtio-v1.3.html)
- [OASIS virtio overview](https://www.oasis-open.org/committees/virtio/)

