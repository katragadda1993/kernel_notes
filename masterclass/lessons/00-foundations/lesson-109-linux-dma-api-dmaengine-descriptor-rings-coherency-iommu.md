# Lesson 109 — Linux DMA Architecture: DMA API, DMAengine, Descriptor Rings, Coherency and IOMMU

**Level:** Intermediate → Staff Engineer | **Date:** 2026-12-10 05:19 IST | **Source baseline:** Linux v7.4-rc6

## Learning objectives
1. Distinguish CPU virtual, CPU physical, DMA/bus and IOVA addresses.
2. Select coherent allocation, streaming mapping or DMAengine appropriately.
3. Explain descriptor ownership, cache synchronization and memory ordering as separate contracts.
4. Design cyclic audio DMA and reason about period deadlines.
5. Diagnose IOMMU faults, stale fetches, mapping leaks and teardown races.

## Motivation and history
A CPU pointer is not a device address. IOMMUs translate IOVAs; host bridges may translate bus windows; SWIOTLB can use bounce buffers; devices may have restricted DMA masks; non-coherent systems need explicit cache ownership transitions. The DMA API replaced fragile assumptions that CPU physical addresses could simply be programmed into devices. It is the portability boundary between driver intent and architecture-specific implementation.

## Address spaces
- CPU virtual: pointer dereferenced by CPU.
- CPU physical: system physical location.
- DMA address (dma_addr_t): address programmed into a device; may be an IOVA or bounce-buffer address.
- IOVA: device-visible address translated by an IOMMU.
- PCI BAR/MMIO address: register aperture, not a payload DMA address.

Never cast a pointer or use virt_to_phys() as a substitute for the DMA API.

## Architecture/data flow

~~~text
CPU driver -> DMA API -> IOMMU / SWIOTLB / bus translation
    |                         |
    +-- dma_addr_t ------------+
                              v
Device descriptor ring <- MMIO doorbell
    | reads/writes payload
    v
Completion status / IRQ -> driver validates ownership -> CPU consumes
~~~

Descriptor memory, payload memory and MMIO doorbells have related but distinct contracts.

## API selection

### Coherent allocations
- dma_alloc_coherent(dev, size, &dma_handle, GFP_KERNEL)
- dma_free_coherent(dev, size, cpu_addr, dma_handle)

Useful for control structures/rings concurrently accessed by CPU and device. Coherent does not mean ordered. Publish descriptor fields before OWN/VALID and ring the doorbell only with required ordering.

### Streaming mappings
- dma_map_single / dma_unmap_single
- dma_map_sg / dma_unmap_sg
- dma_sync_single_for_cpu / dma_sync_single_for_device
- dma_mapping_error

Use for payloads with explicit CPU/device ownership phases. Follow mapping direction and lifetime. Do not touch device-owned streaming memory without the required ownership transition/synchronization.

### DMAengine
A typical client obtains a channel using dma_request_chan(), configures it with dmaengine_slave_config(), prepares a descriptor (for example dmaengine_prep_slave_sg() or dmaengine_prep_dma_cyclic()), installs callback/context, submits with dmaengine_submit(), then starts queued work with dma_async_issue_pending(). Termination and synchronization must follow the exact API/provider contract.

DMAengine abstracts controller programming; it does not remove the client's responsibility for payload mapping, buffer lifetime or peripheral protocol.

## Descriptor ownership and ordering
Conceptual lifecycle:

~~~text
FREE -> CPU_PREPARED -> DEVICE_OWNED -> COMPLETED -> CPU_RECLAIMED -> FREE
~~~

Producer sequence:
1. Confirm slot is free.
2. Fill address, length, flags and cookie.
3. Perform required sync for streaming descriptor memory.
4. Apply required DMA write ordering before publishing ownership.
5. Set device-specific OWN/VALID.
6. Order publication before the MMIO doorbell using the appropriate accessors/barriers.
7. Do not modify device-owned fields.

Completion sequence:
1. Observe device ownership return/status.
2. Apply required read ordering before dependent fields.
3. Sync streaming memory for CPU where required.
4. Validate length/status before consuming payload.
5. Recycle only after all CPU consumers finish.

Do not blindly substitute smp_wmb() for DMA barriers: CPU-to-CPU and CPU-to-device ordering are different domains. Check the architecture and device contract.

## Cyclic DMA and ALSA
A cyclic transfer repeatedly traverses a ring divided into periods. DMAengine callbacks signal progress; ALSA period notifications wake userspace and update stream accounting. Callbacks must not sleep or perform blocking IPC/DSP work. Period bytes = frames × channels × bytes/sample; period duration = frames / sample rate. Callback and rearm latency must fit with margin. Lost completion can cause XRUN or stale data. A callback after teardown must never dereference freed runtime state.

## IOMMU and lifetime
The IOMMU constrains device-visible addresses but does not prove the device stopped issuing transactions. Safe teardown generally requires:
1. Stop new submissions.
2. Stop DMA and establish documented hardware idle/isolation.
3. Synchronize IRQ/completion paths.
4. Drain work/callback consumers.
5. Unmap/free only after device access is impossible.
6. Respect mapping API/provider IOTLB invalidation completion.

Timeout is not proof of quiescence. If hardware cannot prove idle, quarantine memory or isolate/reset the bus master before reuse. A reset that excludes an independent DMA engine may not stop it.

## Concurrency, PM and lifetime
- Never hold a spinlock across sleepable termination, runtime PM or synchronous work cancellation.
- Avoid synchronous termination from a callback/work item that termination waits for.
- Do not gate clocks/power while DMA may still access registers or memory.
- Coordinate system suspend across client, DMA provider, IOMMU and power/interconnect domains.
- Hot-unplug and PCIe recovery require ordinary remove-level lifetime discipline.
- Keep callback context alive until callbacks are impossible and drained.

## Design alternatives

| Design | Benefit | Cost/risk |
|---|---|---|
| Coherent descriptor ring + streaming payload | Simple control-ring visibility; bounded coherent use | Payload sync still needed; ordering still needed |
| Entire ring and payload coherent | Fewer cache ownership transitions | Coherent memory pressure; no removal of ordering/lifetime rules |
| Direct controller programming | Precise control | Duplicated controller details; portability/maintenance burden |
| DMAengine client | Reuses provider | Provider constraints and callback semantics must be understood |

A direct physical-address shortcut is often rejected because it fails with IOMMU, bounce-buffer, non-coherent and restricted-mask systems.

## SoC integration examples
- Audio DSP: cyclic DMA transports PCM periods; RPMsg usually carries control/telemetry. DMA ownership and ALSA period deadlines must agree.
- PCIe endpoint: descriptors use addresses in the requester's DMA domain; reset/AER must prevent stale fetch before unmap.
- Camera/display: scatter-gather and DMA-BUF attachments may have per-device mappings.
- Interconnect/power: bandwidth votes and clocks may be required before DMA and remain active through completion.

## Pinned upstream source walkthrough
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API reference, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/client.rst)
- [DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [DMA mapping implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/dma)
- [IOMMU framework](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/iommu)
- [ALSA PCM core](https://github.com/torvalds/linux/tree/v7.4-rc6/sound/core)
- [Memory barriers documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/wrappers/memory-barriers.rst)

## Runnable lab A — address-space model
Save as dma_addr_model.c:

~~~c
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
int main(void)
{
    uintptr_t cpu_va = (uintptr_t)0x7f001000;
    uint64_t dma_iova = UINT64_C(0x00000012a0001000);
    printf("CPU virtual: 0x%" PRIxPTR "\n", cpu_va);
    printf("device DMA : 0x%016" PRIx64 "\n", dma_iova);
    puts("Never cast CPU pointers into DMA addresses.");
    return 0;
}
~~~

Build/run:
~~~sh
cc -std=c11 -Wall -Wextra -Werror dma_addr_model.c -o dma_addr_model
./dma_addr_model
~~~
Expected output shows two different illustrative addresses and the warning. These constants are a teaching model, not hardware observations.

## Runnable lab B — descriptor state model
Implement a four-slot ring with FREE, CPU_PREPARED, DEVICE_OWNED and COMPLETED states. Reject publishing a non-prepared slot, completing a CPU-owned slot and reusing before reclaim. Add a generation per slot; reject completions from an older firmware generation after reset.

~~~sh
cc -std=c11 -Wall -Wextra -Werror ring_model.c -o ring_model
./ring_model
~~~
Expected invariants: illegal transitions rejected; valid prepare→publish→complete→reclaim succeeds; old-generation completion rejected. This models policy, not kernel DMA or hardware.

## Failure-first debugging
1. IOMMU fault after reset: correlate requester ID, IOVA, access direction, ring index, generation, map/unmap time, idle status and reset-domain topology.
2. Audio crackle at high channel count: correlate period duration, callback latency distribution, ring starvation, interconnect vote, bandwidth and IRQ coalescing.
3. ARM64-only corruption: inspect sync direction, cache-line sharing/alignment, descriptor barriers and CPU/device ownership.
4. Remove hangs: inspect termination callback context, workqueue dependencies, lock ordering, PM references and IRQ synchronization.
5. DMA never completes: inspect OWN bit, wrap/cycle protocol, DMA mask, IOMMU map, doorbell ordering, clocks/resets and interrupt routing.

## Non-obvious engineering challenges
- Reset is not isolation: prove every bus master in the reset domain stopped; otherwise quarantine.
- Coherent is not ordered: visibility and publication ordering are separate.
- Shared cache lines: CPU metadata sharing a line with device-written fields can make cache maintenance destructive on non-coherent systems.
- Callback reentrancy: synchronous termination can deadlock if called from a context it drains.
- IOVA reuse: early reuse can let stale transactions target a new allocation (temporal isolation failure).

## Observability and validation
Use DMA API debugging, IOMMU fault logs, dynamic debug, ftrace, perf and driver ring snapshots. Timestamp map, submit, doorbell, IRQ, completion, sync and unmap. Add KUnit tests for state transitions, wraparound, generation and error unwinding. Use kselftest for userspace-visible behavior. Stress reset, suspend, hot-unplug and concurrent streams. Fault-inject allocation/map failures and completion timeouts. KASAN finds CPU lifetime bugs; KCSAN finds CPU data races; neither proves hardware DMA stopped. Hardware acceptance requires bus-level evidence or documented controller idle/reset guarantees.

## Exercises
- Beginner: explain why virt_to_phys() is not a replacement for dma_map_single().
- Intermediate: extend the ring model with wraparound, partial completion and timeout/quarantine.
- Advanced: design multi-channel audio DMA; compare coherent/streaming descriptors, calculate period deadlines, define IOMMU lifetime and prove teardown through firmware crash + PCIe reset + runtime suspend.
- Staff: DMA idle never asserts after timeout. Design containment, account for quarantined memory pressure and specify evidence required before reuse.

## References
DMA API HOWTO/reference, DMAengine client/provider docs, IOMMU framework, ALSA PCM and DMAengine PCM source, all pinned above to v7.4-rc6.

**Evidence labels:** API/source links are upstream references. State-machine and failure analysis are engineering interpretation. Exact cache, reset, DMA-idle and IOMMU guarantees are architecture/provider/device-specific and require target-SoC validation.
