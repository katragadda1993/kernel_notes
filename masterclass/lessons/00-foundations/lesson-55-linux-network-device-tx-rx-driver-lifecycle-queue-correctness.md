# Lesson 55 — Linux Network Device TX/RX Driver Lifecycle and Queue Correctness

**Level:** Advanced / senior-driver engineering  
**Duration:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc6**, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 14, 17, 18, 52–54; Capstones 13 and 15.  
**Validation statement:** This lesson is a source-guided design/lab guide. No kernel build, module load, NIC traffic test, DMA test, reset or hardware experiment was run while authoring it.

## Learning objectives

By the end, you should be able to:

1. Trace an skb from qdisc into `ndo_start_xmit()`, through DMA mapping and descriptor publication, to completion and reclamation.
2. Explain the ownership contract: after successful submission the driver owns the skb; it must consume/free it exactly once, while `NETDEV_TX_BUSY` means it did not consume it.
3. Design multi-queue TX/RX rings with explicit producer/consumer indices, DMA ordering and queue-local synchronization.
4. Explain BQL sent/completed accounting and the queue stop/wake race.
5. Trace RX descriptor replenishment, DMA sync, NAPI polling, GRO handoff and page-pool recycling.
6. Build a reset/remove ordering that prevents DMA-after-free, stale completions, double unmap and old work mutating a new queue generation.
7. Distinguish generic networking contracts from device-specific descriptor and register behavior.

## 1. Why this matters

A network driver is not simply a function that writes bytes to a register. It is an ownership protocol among qdisc, the networking core, the driver, DMA, the NIC, IRQ/NAPI and memory allocators. Most catastrophic failures occur at transitions: skb ownership, descriptor publication, completion, queue stop/wake, reset and removal.

The netdevice model has evolved from a single transmit path toward multiqueue devices, NAPI polling, segmentation/offload, BQL and page-pool based RX reuse. These abstractions exist because modern NICs have many hardware queues and must amortize interrupts and allocation costs without losing fairness or correctness. The generic contract is documented in the kernel networking documentation and `include/linux/netdevice.h`; actual descriptor formats, doorbell ordering and reset behavior remain hardware/driver-specific.

**Design rule:** model each buffer and descriptor as a state machine. A single integer ring index is not an ownership proof.

## 2. Architecture and data flow

### TX path

```text
socket / protocol
  -> skb
  -> qdisc enqueue/dequeue
  -> dev_queue_xmit()
  -> netdev queue selection
  -> ndo_start_xmit(skb, netdev_queue)
  -> map skb head/fragments for DMA
  -> fill descriptor(s)
  -> publish ownership / ring doorbell
  -> NIC fetches descriptors and reads packet data
  -> TX completion interrupt or NAPI poll
  -> unmap DMA, release skb, update BQL
  -> wake stopped subqueue when capacity is available
```

Call-path landmarks (verify exact inline/helper path in the pinned tree; offloads and qdisc choice alter intermediate calls):
- `net/core/dev.c`: `__dev_queue_xmit()`, `sch_direct_xmit()`, `dev_hard_start_xmit()`, `netdev_start_xmit()`.
- Driver `net_device_ops.ndo_start_xmit`: queue-local admission and descriptor submission.
- Completion: driver IRQ/NAPI handler, descriptor reclaim, DMA unmap and skb release; there is no universal NIC completion implementation.
- BQL: `netdev_tx_sent_queue()` and `netdev_tx_completed_queue()` feed dynamic queue limits. Use the queue associated with the completed hardware queue.

### RX path

```text
driver allocates/recycles RX buffer
  -> DMA map/sync for device
  -> RX descriptor posted; NIC owns buffer
  -> NIC DMA writes packet and completion metadata
  -> IRQ schedules NAPI (mask/suppress device interrupt as required)
  -> poll(): inspect completion, sync/unmap for CPU, build skb or XDP frame
  -> GRO / netif_receive_skb*()
  -> replenish ring and return buffer to device ownership
  -> complete NAPI and rearm interrupt using device-specific race-safe sequence
```

The driver must obey the DMA API for streaming mappings and the exact NIC descriptor ownership protocol. Coherent descriptor memory does not remove the need for memory ordering before publishing ownership or ringing a doorbell.

## 3. Source/API walkthrough (v7.4-rc6)

Pinned source:
- [include/linux/netdevice.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/netdevice.h) — `struct net_device_ops`, `ndo_start_xmit`, queue helpers and netdev TX interfaces.
- [net/core/dev.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/core/dev.c) — generic TX dispatch, queue selection and NAPI core integration.
- [include/linux/skbuff.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/skbuff.h) — skb head/fragments, length and ownership helpers.
- [include/linux/dma-mapping.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dma-mapping.h) — DMA mapping interfaces.
- [Documentation/networking/driver.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/driver.rst) — driver requirements.
- [Documentation/networking/napi.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/napi.rst) — NAPI contract.
- [Documentation/networking/page_pool.rst](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/page_pool.rst) — page-pool lifecycle.
- [net/core/netdev_tx_queue.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/core/netdev_tx_queue.c) — TX queue/BQL implementation.
- [drivers/net/ethernet/intel/ixgbe/ixgbe_main.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/net/ethernet/intel/ixgbe/ixgbe_main.c) — concrete multi-queue descriptor implementation (one example, not a universal design).

### TX ownership contract

`ndo_start_xmit()` returns `NETDEV_TX_OK` when the skb has been consumed by the driver (queued or dropped with accounting); the driver must not later return it to the stack. `NETDEV_TX_BUSY` is a backpressure signal: the skb was not consumed and the stack may retry. Returning BUSY after mapping or partially publishing descriptors creates a leak/double-submit hazard. The safest admission sequence checks ring capacity before taking ownership, or has a carefully reversible reservation protocol.

For each skb:
- Map linear head and every non-linear fragment using the correct DMA API and direction.
- Check every mapping failure.
- Record the exact mapping type, length and DMA address needed for unmap.
- Handle checksum/TSO/VLAN metadata only when the device capability and negotiated features permit it.
- Do not assume one skb equals one descriptor.
- Do not free until hardware can no longer read the packet.

### Descriptor publication and ordering

A common conceptual sequence is: write address/length fields; issue the architecture/device-required DMA write barrier; set ownership/valid bit; ring MMIO doorbell with the correct accessor/order. The precise order depends on the hardware contract. `dma_wmb()` orders writes to DMA-visible coherent memory; it is not a substitute for streaming DMA cache synchronization. A posted MMIO write may need a documented readback in a device-specific sequence.

Never copy a barrier sequence from another NIC without checking its descriptor specification and driver precedent.

### Completion and BQL

Completion reclaims only descriptors known to be completed by hardware. It unmaps exactly the mappings recorded at submission, frees the skb once, and accounts completed bytes with `netdev_tx_completed_queue()`. Submission accounts bytes with `netdev_tx_sent_queue()`. BQL is feedback about bytes outstanding in the device queue; it is not a hardware DMA fence and does not make reset safe.

GSO means skb length and wire packet count can differ. Keep accounting semantics consistent with the networking core and target driver. Do not substitute descriptor count for byte count.

### Queue stop/wake race

A naïve sequence can lose a wakeup:
1. Producer observes ring full and stops subqueue.
2. Completion concurrently frees descriptors and wakes queue.
3. Producer's stop executes after the wake.
4. Queue remains stopped despite available descriptors.

Use the established driver pattern appropriate to the ring and queue lock: stop, recheck capacity, and arrange for completion to wake when capacity becomes available. Inspect the selected upstream driver rather than inventing a lockless pattern. Queue state and ring indices must have a documented synchronization scheme.

### RX and NAPI

The IRQ handler normally acknowledges/masks the device-specific cause and schedules NAPI; packet work is done in poll context within budget. If work remains, keep polling scheduled. If drained, complete NAPI and re-enable interrupts in the hardware-required order, handling an arrival racing with rearm. Budget exhaustion is not the same as ring exhaustion.

RX buffer lifetime is separate from descriptor lifetime. GRO, skb fragments, XDP redirect or AF_XDP may retain page-backed memory after the descriptor has been recycled. Page-pool return must happen only when the final consumer releases the page. DMA sync direction and cacheline constraints matter on non-coherent systems.

## 4. Concurrency, lifetime and error handling

Maintain a per-ring ownership ledger, for example:

| Resource | CPU-owned state | Device-owned state | Reclaim condition |
|---|---|---|---|
| TX skb | prepared/mapped | descriptor published | completion or proven DMA quiescence |
| TX descriptor | free/prepared | NIC owns valid entry | completion with matching ring generation |
| RX page | allocated/synced for device | posted to RX ring | packet completion, then final skb/XDP/page-pool reference |
| NAPI instance | scheduled/polling | not a DMA owner | poll completed and IRQ rearm synchronized |
| queue generation | current epoch | old epoch retired | all IRQ/NAPI/work/completions from old epoch drained |

### Failure-first scenarios

1. **Reset during TX DMA:** stopping the netdev queue does not stop a bus master. Mask/stop the device, use the hardware reset/idle guarantee, synchronize IRQ/NAPI/work and only then unmap/free buffers.
2. **Old completion after ring reinitialization:** ring index reuse can make an old completion look like a new packet. Use hardware-supported queue reset/flush guarantees and generation/cookie validation where the device provides enough information. A software generation counter cannot distinguish stale hardware entries if the descriptor itself carries no generation and the ring was not truly quiesced.
3. **RX page retained by GRO/XDP:** removing a descriptor does not imply the page is unused. Respect page-pool and skb/XDP reference lifetime.
4. **Queue stop/wake lost race:** serialize stop/recheck with completion or use a proven ring pattern; test under SMP and interrupt load.
5. **DMA mapping failure halfway through a fragmented skb:** unwind only successfully mapped segments; never use the requested SG count as the mapped count.
6. **Runtime suspend while queue work is pending:** block new submissions, drain/stop queue and NAPI, synchronize callbacks, then gate clocks/power. Resume must restore rings and device state before queue wake.

### Teardown ordering (generic safety checklist, adapt to hardware)

1. Mark device/rings as stopping; prevent new TX and control requests.
2. Stop netdev queues and detach/disable upper-layer traffic as appropriate.
3. Mask device interrupt generation and stop bus mastering using the device-defined procedure.
4. Wait for hardware idle/reset completion; a CPU memory barrier alone cannot stop DMA.
5. Synchronize IRQ handlers, disable/synchronize NAPI and cancel work/timers.
6. Reclaim completed and aborted descriptors exactly once; unmap all streaming DMA mappings.
7. Drain skb/page-pool/XDP/AF_XDP references and release queue resources.
8. Release IRQ vectors, MMIO/resources and finally net_device/private memory in the framework-correct order.

Probe failure uses the reverse partial-acquisition ledger. devres can release mapped resources, but it cannot prove that hardware or asynchronous callbacks have stopped using them.

## 5. Alternative designs and trade-offs

**One global TX lock vs per-queue locks:** a global lock simplifies ordering but serializes CPUs and harms throughput/cache locality. Per-queue locking scales and localizes contention but requires explicit queue mapping, reset coordination and lock ordering. Lockless rings can reduce lock cost but increase memory-ordering and teardown complexity; only use when the device and algorithm have a proven single/multi-producer contract.

**Copy RX vs page-pool recycling:** copybreak can reduce retained-page pressure for small packets and simplify lifetime, at the cost of CPU/memory bandwidth. Page-pool plus skb fragments/XDP can reduce allocation and copy cost for large/high-rate traffic, but extends page lifetime and complicates reset/remove. Measure packet-size distribution, CPU, cache misses, DRAM bandwidth and tail latency.

**Interrupt-per-packet vs NAPI:** per-packet IRQ is simple but does not scale at high packet rates. NAPI amortizes interrupts and supports batching, but poll budgets and CPU placement can increase latency for low-rate traffic or starve competing softirq work if poorly tuned.

## 6. Practical labs

### Lab A — read-only NIC and queue inventory

Run on a Linux host; replace `eth0` with an interface you own:

```bash
ip -details link show dev eth0
ethtool -i eth0
ethtool -l eth0
ethtool -k eth0
ethtool -S eth0
find /sys/class/net/eth0/queues -maxdepth 2 -type f | sort
grep -iE 'eth0|<driver-name>' /proc/interrupts
```

Expected: driver/bus identity, configured channel counts, feature flags, driver-defined counters, queue directories and interrupt/vector lines. Exact fields vary by driver; no fixed counter names are guaranteed.

### Lab B — trace packet/softirq activity (if tracefs events are available)

```bash
sudo trace-cmd list -e | grep -E 'net:|napi:'
sudo trace-cmd record -e net:net_dev_queue -e net:netif_receive_skb sleep 5
sudo trace-cmd report | head -80
```

If event names are absent, inspect `available_events` and use only events present on the running kernel. Tracing changes timing; do not treat a trace as a zero-overhead measurement.

### Lab C — inspect a real driver source path

```bash
git checkout v7.4-rc6
git grep -n 'ndo_start_xmit' -- drivers/net/ethernet
git grep -n 'netdev_tx_sent_queue\|netdev_tx_completed_queue' -- drivers/net/ethernet
git grep -n 'napi_schedule\|napi_complete_done' -- drivers/net/ethernet/intel/ixgbe
```

Expected: candidate implementation sites. Follow the selected driver's probe/open/stop/reset/remove functions and draw ownership transitions; do not assume ixgbe is representative of every device.

### Lab D — optional disposable VM traffic experiment

Use two VMs or a disposable namespace/veth topology. Capture baseline counters, run a bounded UDP/TCP workload, then compare per-queue counters, IRQ distribution, softirq CPU, drops and latency. Never run destructive reset or queue reconfiguration on a production interface. For DMA/reset validation use a supported test NIC and vendor/device documentation.

## 7. Debugging matrix

| Symptom | First evidence | Likely classes of cause |
|---|---|---|
| TX queue stuck | qdisc stats, queue state, ring producer/consumer, BQL sent/completed | lost wake, completion not serviced, device stopped |
| TX timeout | netdev watchdog, IRQ/NAPI counters, PCIe/AER, device health | lost interrupt, hung DMA, firmware/device fault |
| RX drops | driver counters, softnet_stat, NAPI budget, ring refill | ring starvation, CPU overload, allocation failure |
| Corruption only under load | DMA API debug, IOMMU faults, descriptor dump, cache sync audit | wrong DMA direction/length, ordering, premature reuse |
| Crash on remove | KASAN, work/IRQ trace, open refs, page-pool refs | callback after free, stale completion, incomplete quiescence |
| p99 latency spikes | per-queue IRQ/NAPI CPU, qdisc, softirq, NUMA, DRAM/interconnect | queue imbalance, CPU contention, batching/backpressure |

## 8. Validation strategy

- **KUnit:** ring index wrap, descriptor state machine, partial-map unwind, generation transition and stop/wake model.
- **kselftest:** interface lifecycle, namespace/veth traffic, feature toggles where supported, repeated link down/up.
- **Stress:** parallel TX/RX, small and jumbo frames, GSO/TSO/checksum combinations, queue-count changes, CPU hotplug and suspend/resume on test hardware.
- **Fault injection:** DMA mapping failure, allocation failure, firmware timeout, lost/masked interrupt, reset during outstanding TX, RX refill starvation and hot-unplug where hardware supports safe testing.
- **Sanitizers:** KASAN for lifetime, KCSAN for data races, lockdep for lock order, DMA API debugging and IOMMU fault reporting.
- **Performance:** throughput plus p50/p99/p99.9, CPU/softirq time, IRQ distribution, drops, power and memory bandwidth. Compare identical workload and offload settings.

A software ring model can validate arithmetic and state transitions; it cannot prove DMA ordering, bus-master quiescence or device errata behavior.

## 9. Exercises

**Beginner**
1. Explain why `NETDEV_TX_BUSY` cannot be returned after the skb has been consumed.
2. Draw the TX path from qdisc to NIC completion.
3. Explain why descriptor memory coherence does not remove the need for a DMA barrier.

**Intermediate**
4. Add an ownership ledger for an skb with one linear head and three fragments.
5. Explain the queue stop/recheck/wake race and identify the relevant synchronization in one upstream driver.
6. Compare NAPI budget exhaustion with a fully drained RX ring.

**Advanced**
7. Design a reset state machine that prevents old IRQ/NAPI/completion activity from mutating newly initialized rings.
8. Propose copybreak versus page-pool thresholds for a mixed small-control/large-storage workload; define measurements rather than guessing.
9. Diagnose an RX corruption report that appears only with IOMMU enabled and non-coherent DMA.

**Staff / architecture**
10. Design a multi-queue NIC integration for NVMe/TCP plus low-latency DMIC audio. Allocate IRQ/NAPI/CPU/NUMA resources, bound memory retention, define reset domains and state what software QoS cannot guarantee about DRAM/interconnect arbitration.

## 10. Source archaeology and evidence discipline

Use the pinned `net/core/dev.c`, netdevice header, NAPI/page-pool documentation and the selected driver's history. The generic API establishes the contract; a driver commit explains a particular device's descriptor workaround. When investigating a fix, inspect the original bug report, commit rationale and review thread. Separate:
- **Documented fact:** API/doc/source behavior at v7.4-rc6.
- **Observed behavior:** what the selected driver actually does in its call path.
- **Engineering interpretation:** why a pattern helps or what risk it creates.
- **Hypothesis:** a proposed fix that still needs a reproducer and validation.

Do not infer proprietary NIC firmware or silicon history from generic Linux code.

## References

- [Linux networking driver documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/networking)
- [NAPI documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/napi.rst)
- [Page-pool documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/page_pool.rst)
- [Scaling documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [Netdevice API header, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/netdevice.h)
- [Intel ixgbe driver, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/net/ethernet/intel/ixgbe)

## Next lesson

**Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing:** attach modes, verifier constraints, redirect/devmap/cpumap, UMEM ownership, fill/completion rings, DMA/IOMMU constraints and teardown.
