# Lesson 54 — Linux qdisc, Traffic Control, AQM, ECN, BQL and Network Backpressure

**Level:** Intermediate → Staff  
**Estimated study time:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc6**, tag `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Scope:** host networking queues, NIC TX completion, storage/audio QoS and queueing latency. This is not a claim that one qdisc guarantees hard real-time behavior.

## 1. Learning objectives

By the end, you should be able to:
- Trace skb enqueue/dequeue through a qdisc and the driver TX path.
- Distinguish queue management, scheduling, shaping, policing and congestion signaling.
- Explain FIFO, fq, fq_codel, CoDel, RED, ECN, HTB and TBF and choose a measured baseline.
- Explain Byte Queue Limits (BQL), driver queue stop/wake and completion feedback.
- Diagnose bufferbloat and cross-traffic interference using queue sojourn time and tail latency.
- Design a bounded experiment for NVMe/TCP alongside latency-sensitive audio/DSP traffic.
- Identify races involving TX completion, queue stop/wake, reset, runtime PM and device removal.

## 2. Why these mechanisms exist

A link can sustain high throughput while applications experience long delays because packets wait in queues. Increasing buffers can reduce drops during bursts but can also increase standing queue delay and memory use. A single FIFO lets a bulk flow delay latency-sensitive packets behind it (head-of-line blocking).

Linux separates several jobs:
- **qdisc scheduling:** decides which eligible skb is transmitted next.
- **AQM:** detects persistent queueing and signals/drops before a queue stays full.
- **Shaping:** intentionally delays traffic to enforce a configured rate.
- **Policing:** measures and drops/marks traffic exceeding a rate; it does not queue to smooth the rate.
- **BQL:** dynamically limits bytes queued in a driver/NIC TX queue using completion feedback; it is not a network-wide bandwidth limiter.

History/design rationale: Linux traffic control grew as a modular framework so scheduling disciplines and classifiers can be selected without hard-wiring one policy into every device driver. CoDel's documented motivation is controlling standing queue delay rather than merely queue length. BQL addresses excessive device transmit queueing where the driver can submit more bytes than the device needs to keep busy. These motivations are documented in the pinned kernel documentation and source comments; they do not prove a specific deployment will benefit.

## 3. Architecture and data flow

Typical transmit path (details vary by device, qdisc bypass and offload):
1. Protocol constructs an skb and reaches the netdevice transmit interface.
2. The selected root/classful qdisc classifies/enqueues the skb.
3. A qdisc dequeue decision selects an skb when the device queue is eligible.
4. Core networking calls the driver's `ndo_start_xmit()` path.
5. Driver maps skb fragments for DMA, fills descriptors, orders descriptor visibility and rings the device doorbell.
6. NIC fetches/transmits data and reports completion.
7. Driver reclaims descriptors, unmaps DMA as appropriate and reports completed bytes to BQL.
8. Driver wakes a stopped subqueue when capacity is available.

Receive-side feedback is distinct: remote congestion control reacts to ACK/loss/ECN; local qdisc/AQM decisions affect packets before they leave this host. Do not conflate local TX queue delay with peer TCP receive-window limitation.

## 4. Mechanisms and trade-offs

| Mechanism | Primary job | Useful property | Cost/caveat |
|---|---|---|---|
| pfifo/fifo | Basic queue | Simple, low overhead | Standing queue delay; head-of-line blocking |
| fq | Per-flow scheduling/pacing support | Flow isolation and pacing integration | Hash collisions, flow state and workload dependence |
| fq_codel | Flow queueing + CoDel AQM | Controls persistent delay while sharing capacity | Hash/flow classification and CPU cost |
| CoDel | AQM based on packet sojourn time | Targets delay, not fixed queue length | Requires appropriate traffic/ECN behavior; not a hard latency bound |
| RED | Early probabilistic drop/mark | Early congestion indication | Parameter sensitivity; tuning can be difficult |
| ECN | Mark instead of drop where supported | Congestion signal without mandatory loss | End-to-end negotiation and correct device/path support required |
| HTB | Hierarchical rate shaping | Class hierarchy and guarantees/ceilings | Configuration complexity and token accounting |
| TBF | Token-bucket shaping | Simple rate/burst cap | Can create bursts and queue delay; one bucket model |
| BQL | Bounds bytes outstanding in driver queue | Feedback-driven device queue limit | Driver must report completion accurately |

No discipline is universally best. Compare default policy, fq_codel and fq under representative traffic. CAKE is widely used in Linux deployments but is not a generic in-kernel default assumption; check whether the target kernel config includes it.

### AQM versus shaping

AQM controls queue growth and signals congestion. Shaping deliberately holds packets until tokens/rate budget permit transmission. A shaper can itself create a queue; pair it with an appropriate queue-management strategy when latency matters. Policing is different: it generally drops or marks excess packets rather than smoothing them.

### ECN

With ECN-capable endpoints and path, congestion can be signaled by marking instead of dropping. The receiver reports congestion information in ACK feedback and the sender reduces its sending behavior according to its congestion-control algorithm. ECN is not guaranteed end-to-end: middleboxes, tunnels, device offloads and endpoint configuration can affect it. Verify negotiation and CE counters rather than assuming that setting a sysctl enables ECN everywhere.

## 5. BQL and the NIC driver contract

BQL uses the netdev queue's dynamic limit accounting. In the driver TX path, bytes are accounted when work is submitted and completed bytes are reported when descriptors are reclaimed. Common APIs include:
- `netdev_tx_sent_queue()`
- `netdev_tx_completed_queue()`
- `netdev_tx_reset_queue()`
- `netif_txq_maybe_stop()` / `netif_txq_completed_wake()` where used by the driver and available in the pinned tree.

Inspect the exact v7.4-rc6 definitions and call sites before using a helper in a driver. A conceptual sequence is: reserve/check queue capacity → map and publish descriptors → account bytes consistently → stop queue if needed → on completion reclaim/unmap → report completed bytes → wake queue if allowed.

A wrong byte count can either starve the NIC (limit too small/stale accounting) or allow excessive buffering (limit not enforced). Do not add BQL calls to an arbitrary driver without understanding its queue ownership and existing accounting.

## 6. Source walkthrough — pinned to v7.4-rc6

- [Traffic control documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/tc-actions-env-rules.rst)
- [Network scaling documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [FQ qdisc](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_fq.c)
- [FQ-CoDel](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_fq_codel.c)
- [CoDel implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_codel.c)
- [RED implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_red.c)
- [HTB implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_htb.c)
- [TBF implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_tbf.c)
- [BQL/netdev queue APIs](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/netdevice.h)
- [Net core transmit path](https://github.com/torvalds/linux/blob/v7.4-rc6/net/core/dev.c)
- [CoDel documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/codel.rst)
- [NVMe/TCP host transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)

Follow the call path from qdisc enqueue/dequeue in net/core/dev.c into qdisc_ops and then to ndo_start_xmit. For BQL, inspect the netdev queue state/accounting helpers and a real NIC driver's TX completion implementation. Use git blame/log on the pinned source and read the original commit/review discussion before attributing design intent.

## 7. Hands-on lab A — inventory only

Choose a disposable Linux VM or development host. Replace `$DEV` with the interface under test. These commands inspect state; they do not alter production queues.

```bash
DEV=eth0
ip -s link show dev "$DEV"
tc -s qdisc show dev "$DEV"
tc -s class show dev "$DEV"
ethtool -S "$DEV"
ethtool -k "$DEV"
```

Expected: interface counters, active qdisc (often a default such as fq_codel or another distribution/device policy), qdisc statistics if supported, and NIC-specific counters. Empty class output is normal for a non-classful qdisc. Counter names vary by driver.

## 8. Hands-on lab B — disposable veth and qdisc

Run only in a disposable VM with iproute2 and (optionally) iperf3. This creates a private network namespace and veth pair; it does not modify the host's physical interface. Root privileges are required.

```bash
sudo ip netns add tc-lab
sudo ip link add veth-host type veth peer name veth-lab
sudo ip link set veth-lab netns tc-lab
sudo ip addr add 198.18.0.1/24 dev veth-host
sudo ip link set veth-host up
sudo ip netns exec tc-lab ip addr add 198.18.0.2/24 dev veth-lab
sudo ip netns exec tc-lab ip link set lo up
sudo ip netns exec tc-lab ip link set veth-lab up

# Observe the default, then replace it only on this disposable veth.
sudo tc -s qdisc show dev veth-host
sudo tc qdisc replace dev veth-host root fq_codel
sudo tc -s qdisc show dev veth-host

# Cleanup
sudo ip netns del tc-lab
sudo ip link del veth-host 2>/dev/null || true
```

Expected: a namespace and connected veth pair, followed by fq_codel qdisc statistics (statistics may remain zero without traffic). Do not claim latency improvement without generating controlled traffic and measuring it. For a shaping/AQM comparison, use a separate disposable run with netem or a rate-limited class and record the exact configuration.

## 9. Hands-on lab C — BQL observation

```bash
DEV=eth0
find "/sys/class/net/$DEV/queues" -path '*/byte_queue_limits/*' -type f -print 2>/dev/null
for f in /sys/class/net/$DEV/queues/tx-*/byte_queue_limits/*; do
    [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done
```

Expected: files only where the driver/kernel exposes BQL state. Missing files do not prove BQL is absent in every form; inspect driver source and kernel configuration. Do not write limits during this observational lab.

## 10. Debugging scenarios

1. **Throughput is high but p99 latency is poor:** capture qdisc backlog/sojourn stats, NIC TX queue behavior, RTT and application latency. Compare default, fq and fq_codel under the same flow mix.
2. **Audio XRUNs during bulk NVMe/TCP transfer:** correlate ALSA period deadlines, IRQ/softirq placement, NIC queue delay, qdisc backlog, DRAM/interconnect bandwidth and DSP DMA. A qdisc only controls network packet queues; it cannot reserve DRAM bandwidth or guarantee audio scheduling.
3. **NIC TX queue stalls after reset:** verify descriptor ownership, DMA unmap, completion accounting, BQL reset and queue stop/wake ordering. Ensure old completions cannot update a newly initialized queue generation.
4. **ECN counters stay zero:** verify endpoint negotiation, route/tunnel behavior, qdisc marking support, NIC offloads and receiver CE feedback. Do not infer ECN from sysctl configuration alone.
5. **Queue grows despite shaping:** check class attachment, filter/classification, token rate/burst, hardware offload and whether the measured queue is before or after the shaper.

## 11. Non-obvious engineering challenges

- **Completion/reset race:** completion from a previous device generation must not wake or account bytes against a reinitialized TX queue. Quiesce DMA/IRQs and synchronize callbacks before resetting accounting.
- **BQL accounting correctness:** submitted/completed byte mismatch creates either queue starvation or excessive device buffering. Include GSO skb byte accounting and multi-queue behavior.
- **Runtime PM:** a queue wake or deferred TX path must not access registers after the device power domain has suspended. Define PM ownership for outstanding descriptors and completion IRQs.
- **AQM is not a real-time guarantee:** packet sojourn-time control cannot bound CPU scheduling, firmware service, DRAM arbitration or audio DMA latency.
- **ECN across tunnels/offloads:** encapsulation and header metadata must be correct; an observer can misinterpret skb headers or offload state.
- **Resource exhaustion:** per-flow qdisc state, filters, classes and backlog memory need limits. Reconnect storms can create traffic bursts even with a healthy steady-state policy.

## 12. Validation and observability

- Read-only: `tc -s qdisc`, `tc -s class`, `ip -s link`, `ethtool -S`, `ss -ti`, `nstat -az`, `/proc/softirqs`.
- Check available tracepoints before use: `trace-cmd list -e | grep -E '^(net|qdisc|skb|tcp|napi):'`.
- Use packet capture with awareness that GRO/GSO/TSO make host skb boundaries differ from wire frames.
- For driver work use KASAN for lifetime, KCSAN for races, lockdep for locking, DMA API debugging and fault injection in a disposable environment.
- Compare p50/p99/p99.9, throughput, drops/marks, CPU, memory, power and fairness. Repeat runs and report variance.
- Validate queue stop/wake and BQL accounting across reset, link-down, runtime suspend and hot-unplug. Use the actual NIC driver and hardware for DMA claims.

## 13. Exercises

- **Beginner:** distinguish qdisc, AQM, shaping, policing and BQL; inspect the active qdisc on a VM.
- **Intermediate:** compare FIFO and fq_codel with a bulk flow plus latency probe in a disposable namespace; explain queue delay and drops.
- **Advanced:** trace a selected NIC's ndo_start_xmit and TX completion paths; audit DMA map/unmap and BQL sent/completed byte accounting.
- **Staff:** propose isolation for NVMe/TCP bulk traffic and audio-control traffic. Compare per-class shaping, fq_codel, CPU/IRQ affinity and platform interconnect QoS. Define p99.9, fairness, power and recovery acceptance criteria; state which guarantees the kernel cannot provide alone.

## 14. Knowledge check

1. Why can a large FIFO increase p99 latency while improving burst tolerance?
2. How does fq_codel combine flow scheduling and AQM?
3. How does ECN differ from packet drop?
4. Why is shaping not the same as policing?
5. What feedback does BQL use, and what breaks if completion bytes are wrong?
6. Why does a qdisc not guarantee audio DMA deadlines?
7. What must a NIC driver quiesce before resetting BQL and waking queues?

### Answer checkpoints

1. More buffering absorbs bursts but can create standing queue delay and head-of-line blocking.
2. It maintains per-flow queues and applies CoDel delay control to manage persistent queueing.
3. ECN marks congestion for endpoints that negotiate/use it; drop signals congestion through loss and may trigger retransmission.
4. Shaping queues/delays to enforce a rate; policing typically drops/marks excess traffic.
5. BQL compares bytes queued to bytes completed; inaccurate accounting can starve the device or permit excessive buffering.
6. qdisc governs packet scheduling only; CPU, firmware, DRAM/interconnect and device DMA scheduling are separate resources.
7. Stop submissions, stop device DMA, synchronize IRQ/NAPI/work and completions, retire descriptors/unmap DMA, then reset queue accounting and restart under a new valid queue state.

## 15. References

- [Linux traffic control manual](https://man7.org/linux/man-pages/man8/tc.8.html)
- [tc-fq_codel](https://man7.org/linux/man-pages/man8/tc-fq_codel.8.html)
- [tc-codel](https://man7.org/linux/man-pages/man8/tc-codel.8.html)
- [Kernel CoDel documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/codel.rst)
- [Kernel networking scaling, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [Linux netdevice API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/netdevice.h)
- [Kernel source and history, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/net/sched)

## Validation status

This lesson documents runnable, bounded labs. No lab, qdisc change on a physical interface, iperf benchmark, kernel build, KUnit, kselftest, NIC reset or audio/DSP hardware test is claimed as executed in this authoring run.
