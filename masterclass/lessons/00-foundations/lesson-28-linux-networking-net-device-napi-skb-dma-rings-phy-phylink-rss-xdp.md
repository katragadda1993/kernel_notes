# Lesson 28 — Linux networking: net_device, NAPI, SKB lifecycle, DMA rings, PHY/phylink, RSS and XDP

**Level:** beginner to advanced · **Study time:** 90–120 minutes · **Source baseline:** Linux v7.4-rc5  
**Focus:** SoC Ethernet MAC/PCS/PHY integration, DMA ownership, packet latency, multiqueue and safe recovery.

## Learning objectives
- Trace net_device registration, open, TX, RX, stop and unregister.
- Explain SKB linear data, headroom, fragments and ownership.
- Implement the NAPI interrupt-to-poll contract and respect its budget.
- Audit DMA descriptor publication/completion and mapping unwind.
- Distinguish MAC, PCS, PHY, phylink and MDIO.
- Explain RSS, GRO/GSO/TSO, native/generic XDP and AF_XDP prerequisites.
- Debug drops, stalls, link flaps, corruption and remove races.

## 1. Motivation and history
Ethernet MACs receive bursts independently of Linux scheduling. An interrupt per packet scales poorly at high packet rates, while doing an unbounded loop in hard IRQ context monopolizes the CPU. NAPI combines interrupt notification with bounded polling: the interrupt schedules a poll; the poll drains a queue up to a budget; when drained it completes polling and restores notification with a device-specific race-safe sequence. The budget is a work limit, not a latency guarantee.

## 2. Architecture and data flow

**TX:** socket/protocol → qdisc → `ndo_start_xmit()` → DMA-map SKB head/fragments → populate descriptors → order/publish ownership → ring doorbell → MAC → completion → unmap/free SKB → BQL accounting.

**RX:** MAC → DMA buffer/descriptor completion → IRQ schedules NAPI → poll validates descriptor → DMA sync/unmap as required → build SKB or run native XDP → GRO/stack → replenish ring → complete NAPI and re-enable RX IRQ.

```text
rtnetlink / ethtool / devlink (if implemented)
                  |
              net_device
                  |
       ndo_open / ndo_stop / ndo_start_xmit
                  |
           TX/RX queue pairs
             /          \
         TX ring       RX ring
             \          /
              MAC / PCS
                 |
             PHY / MDIO
                 |
              Ethernet
```

MAC, PCS and PHY can be integrated or separate. Do not assume a fixed topology across SoCs.

## 3. Objects and ownership
- `struct net_device`: interface identity, operations, features, queues and state.
- `struct net_device_ops`: lifecycle and packet callbacks.
- `struct napi_struct`: poll callback, weight and scheduling state.
- `struct sk_buff`: packet metadata; data may be linear and/or page-fragment backed.
- `struct netdev_queue`: TX queue state, qdisc and BQL.
- Driver rings: descriptor indices, DMA addresses, status and SKB references.

On `NETDEV_TX_OK`, the driver consumed the SKB and must eventually complete/free it. On `NETDEV_TX_BUSY`, it must not have consumed or partially published the SKB; the stack retains ownership and can retry. Returning BUSY after partial descriptor publication is a serious ownership bug.

## 4. Call paths and API walkthrough

### Registration/lifecycle
1. Allocate with `alloc_etherdev_mqs()` (or suitable variant).
2. Initialize private state, queue count, NAPI and hardware resources.
3. Register with `register_netdev()`.
4. `ndo_open`: allocate/prepare rings, configure DMA/MAC, request IRQs, enable NAPI and start PHY/phylink in an order appropriate to the hardware.
5. `ndo_stop`: stop TX queues, stop link activity, disable/drain NAPI, mask/synchronize IRQs, stop DMA and reclaim descriptors.
6. Remove: unregister and drain IRQ/work/timer/NAPI/DMA users before freeing private memory.

Sources: [netdevice.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/netdevice.h), [net/core/dev.c](https://github.com/torvalds/linux/blob/v7.4-rc5/net/core/dev.c), [netdevices.rst](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/netdevices.rst).

### NAPI
The IRQ handler acknowledges status and schedules NAPI rather than processing an unbounded burst. Poll handles no more than `budget` RX work units. If work remains, return `budget`; if drained, use `napi_complete_done()` according to the API contract and re-enable device interrupts only after closing the completion/new-packet race. TX completions may also be reclaimed in poll context, but do not confuse them with RX budget accounting.

Sources: [NAPI documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/napi.rst), [NAPI core](https://github.com/torvalds/linux/blob/v7.4-rc5/net/core/dev.c), [NAPI declarations](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/netdevice.h).

### DMA descriptor ownership
1. Map head/fragments with the DMA API, correct DMA device and direction; check every mapping.
2. Fill descriptor address, length and control fields.
3. Use the ordering required by the device contract (commonly `dma_wmb()` before publishing device ownership).
4. Ring the doorbell only after descriptor contents are visible.
5. On completion, establish CPU visibility (device-specific ordering, often `dma_rmb()`), unmap using the original device/direction/size and release SKB references.
6. On partial mapping failure, unwind every successful mapping and preserve SKB ownership.

Sources: [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst), [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api.rst).

### PHY, phylink and MDIO
MAC handles frame datapath; PCS handles physical coding/sub-layer functions; PHY handles line-side functions and link negotiation; MDIO is management access, not packet transport. phylink coordinates interface mode, MAC configuration and link state for fixed links, in-band status and external PHYs. Sources: [phylink documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/sfp-phylink.rst), [PHY API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/phy.h), [PHY drivers](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/net/phy).

### RSS, offloads and XDP
RSS hashes flows and uses an indirection table to distribute traffic among RX queues; queue-to-CPU and IRQ affinity must be considered together. GRO coalesces RX packets in software; GSO represents large packets for later segmentation; TSO delegates TX segmentation to capable hardware. Checksum metadata and advertised features must match actual hardware capability. Native XDP runs in supported driver RX paths before SKB allocation; generic XDP runs later in the SKB path. XDP actions include PASS, DROP, TX and REDIRECT. AF_XDP zero-copy requires driver/queue support and compatible UMEM/DMA constraints.

Sources: [AF_XDP](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/af_xdp.rst), [XDP redirect](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/redirect.rst), [network scaling](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/scaling.rst), [segmentation offloads](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/segmentation-offloads.rst).

## 5. SoC integration examples
- **PCIe NIC:** BAR/MMIO configures MAC/DMA; MSI-X can be assigned per queue; IOMMU maps descriptor and packet buffers. AER recovery must stop queues and quiesce DMA before ring reinitialization.
- **Timestamped audio-over-Ethernet:** queueing, coalescing, CPU affinity and PTP clock domain influence latency; NAPI budget is not an audio-period guarantee.
- **DSP/firmware offload:** define explicit ownership for pages/buffers, IOMMU permissions, completion, timeout and reset epoch. Firmware must not retain a page after Linux recycles it.
- **Interconnect/PM:** high-rate traffic may require bandwidth/clock votes. Never gate MAC/PCS clocks while IRQ, NAPI or DMA completion still accesses registers.

## 6. Debugging playbook

| Symptom | Inspect first |
|---|---|
| Interface up, no carrier | phylink state, PHY ID, MDIO, PCS, interface mode, reset/clock |
| RX counter rises, no stack packets | RX ownership, DMA/IOMMU, NAPI, XDP action, GRO/drop counters |
| TX stalls | ring indices, completion IRQ, BQL stop/wake, mapping errors, watchdog |
| Drops under load | per-queue stats, NAPI budget/time, coalescing, ring size, CPU/IRQ affinity, softnet_stat |
| High-rate corruption | DMA barriers/cache sync, SG mapping, mask, checksum/TSO metadata |
| Flap after suspend | PHY/PCS reset, phylink resume, clock/regulator/genpd and context restore |
| Crash on unbind | unregister order, napi_disable, synchronize_irq, cancel_work_sync, timer shutdown, DMA idle |

Useful commands (permissions/configuration dependent):
```sh
ip -details link show dev eth0
ethtool eth0
ethtool -S eth0
ethtool -k eth0
ethtool -l eth0
ethtool -x eth0
cat /proc/interrupts
cat /proc/net/softnet_stat
grep -E 'napi|net_dev|skb' /sys/kernel/tracing/available_events
```

## 7. Concurrency, lifetime and failure modes
Review lock order among ring locks, TX queue stop/wake, NAPI, phylink callbacks and PM. Do not sleep under spinlocks. NAPI poll can race stop/remove; disable and drain it before freeing rings. IRQ synchronization does not drain workqueues/timers. Stop DMA and prove hardware idle before unmapping/freeing buffers. Handle partial TX mapping failure. Check ring arithmetic and length overflow.

Common bugs: reusing a descriptor before ownership returns; unmapping with the wrong device/direction/size; returning BUSY after consuming the SKB; re-enabling RX IRQ too early; freeing rings while DMA is active; confusing raw PHY status with phylink state; advertising unsupported offloads.

## 8. Runnable lab
The companion C11 userspace model tests descriptor ownership, bounded ring behavior, NAPI budget accounting and XDP head-bound validation. It is not a NIC or DMA emulator.

```sh
cd lesson-28-networking-lab
make clean all check
```
Expected summary: `SUMMARY: 18 checks passed (userspace ownership model only)`.

Sanitizer:
```sh
gcc -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer net_model.c -o net_model_san
ASAN_OPTIONS=detect_leaks=1 ./net_model_san
```
See lab README and validation.log for the executed commands and limitations.

## 9. Exercises
**Beginner:** draw RX wire-to-socket path; explain NAPI budget; compare SKB ownership on TX_OK and TX_BUSY.  
**Intermediate:** unwind a three-fragment TX mapping when fragment three fails; tune RSS with IRQ affinity; compare native/generic XDP and AF_XDP zero-copy prerequisites.  
**Advanced:** design RX refill under memory pressure; diagnose RX stall after runtime resume; design PCIe AER teardown with NAPI active; build a validation matrix for checksum, TSO, GRO, VLAN, RSS, XDP redirect and IOMMU faults.

## 10. Knowledge check
1. Does RX hard IRQ normally drain the burst? **No, it schedules NAPI.**
2. Is NAPI budget measured in bytes? **No, it is poll work/packet accounting.**
3. May TX_BUSY consume the SKB? **No.**
4. Does MDIO carry Ethernet frames? **No.**
5. Is native XDP universal? **No, driver support is required.**
6. Does synchronize_irq prove DMA has stopped? **No, device DMA quiescence is separate.**

## 11. Source archaeology and references
Pinned v7.4-rc5 sources: netdevice lifecycle documentation; `net/core/dev.c`; `include/linux/skbuff.h`; NAPI docs; DMA API docs; phylink/PHY API; AF_XDP, scaling and segmentation-offload docs. Documented API contracts are separated from driver-specific descriptor behavior and engineering recommendations. No proprietary MAC/PHY history is inferred.

**Completion gate:** a userspace model is not NIC validation. Hardware sign-off requires DMA/IOMMU evidence, per-queue IRQ/NAPI traces, PHY/PCS state, XDP/offload testing, link-flap and reset tests, and teardown while traffic is active.
