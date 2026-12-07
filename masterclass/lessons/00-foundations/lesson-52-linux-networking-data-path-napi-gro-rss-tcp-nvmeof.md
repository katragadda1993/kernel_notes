# Lesson 52 — Linux Networking Data Path for NVMe-oF: NAPI, GRO, RSS/RPS/XPS, TCP and Zero-Copy Trade-offs

**Source baseline:** Linux v7.4-rc6, tag [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). All source links are pinned to this tag.  
**Level:** Intermediate to staff · **Duration:** 90–120 minutes · **Prerequisites:** Lessons 47–51, TCP/IP, block/NVMe, DMA/IOMMU, IRQs and tracing.

## Learning objectives

1. Trace received NVMe/TCP data from NIC DMA through NAPI, GRO, IP/TCP and socket delivery to the NVMe/TCP parser.
2. Distinguish RSS, RPS, RFS, XPS, IRQ affinity and application CPU affinity.
3. Explain NAPI budget/poll semantics, interrupt masking/rearming and softirq pressure.
4. Understand skb ownership, page-pool recycling, GRO, GSO/TSO and checksum offload.
5. Diagnose retransmission, socket-memory pressure and backpressure without confusing them with an NVMe command timeout.
6. Compare copy-based, scatter-gather and zero-copy designs, including lifetime and cache-coherency costs.
7. Build a p99/p99.9 measurement plan while audio/DSP DMA competes for CPU, DRAM and interconnect resources.

## 1. Motivation and history

NVMe-oF preserves NVMe command semantics but transports command and data through a networking stack. A successful link and low ping time say little about storage completion latency. Receive processing may be delayed by interrupt moderation, NAPI polling, softirq saturation, GRO batching, TCP reassembly, socket memory pressure, scheduler delay or target work. Transmit adds qdisc, pacing, NIC queue selection, DMA mapping and completion processing.

Linux adopted NAPI polling to reduce per-packet interrupt overhead under load while retaining low-load responsiveness. RSS distributes flows in hardware; RPS/RFS steer receive processing in software; XPS influences transmit queue selection. These mechanisms solve different placement problems and can conflict if tuned independently.

**Engineering motivation:** one NVMe/TCP flow may be constrained by one RSS bucket/CPU even when the host has many cores. Adding queues is not automatically beneficial: it can increase cache misses, IRQ overhead, memory use and locality costs. Measure the full path before tuning.

## 2. Receive and transmit architecture

~~~text
NIC RX descriptor ring
  -> NIC DMA writes packet buffer
  -> MSI-X / interrupt moderation
  -> driver IRQ handler schedules NAPI
  -> NAPI poll: RX completion + napi_gro_receive()
  -> GRO / Ethernet -> IP -> TCP
  -> TCP sequence/reassembly + socket receive queue
  -> nvme-tcp socket callback / worker / PDU parser
  -> NVMe command/data processing
  -> block completion on host

Host transmit:
NVMe/TCP PDU -> socket/TCP -> IP -> qdisc
  -> driver TX queue (XPS/queue mapping)
  -> DMA map + descriptor ownership -> NIC
  -> TX completion / unmap / skb release
~~~

This is conceptual. Exact paths vary by NIC driver, offloads, NAPI mode and configuration. Do not assume every driver uses page_pool or every packet follows identical GRO behavior.

### Placement mechanisms

| Mechanism | Decision | Evidence/control |
|---|---|---|
| RSS | NIC hashes flow to RX queue | NIC indirection table, ethtool |
| IRQ affinity | CPU receives queue interrupt | /proc/irq/*/smp_affinity_list |
| NAPI | Driver polls RX/TX completions | driver poll method, softirq |
| RPS | Software selects receive CPU | rx-N/rps_cpus |
| RFS | Steer toward consuming application CPU | rps_sock_flow_entries, rps_flow_cnt |
| XPS | Select TX queue from CPU/socket mapping | tx-N/xps_cpus, xps_rxqs |
| GRO | Aggregate compatible received packets | napi_gro_receive() |
| GSO/TSO | Defer/accelerate segmentation | skb metadata, NIC feature flags |

RSS is not RPS; IRQ affinity is not application affinity; XPS does not guarantee a particular hardware queue. Flow tuple/hash, indirection table, queue count and CPU topology matter.

## 3. Source/API walkthrough — v7.4-rc6

- [NAPI documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/napi.rst)
- [NAPI core](https://github.com/torvalds/linux/blob/v7.4-rc6/net/core/dev.c)
- [netdevice API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/netdevice.h)
- [skb definitions/helpers](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/skbuff.h)
- [page_pool API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/net/page_pool.h)
- [RSS/RPS/RFS scaling](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [Segmentation offloads](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/segmentation-offloads.rst)
- [TCP receive implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_input.c)
- [TCP socket receive](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp.c)
- [NVMe/TCP host transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [NVMe/TCP target transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/tcp.c)

### NAPI lifecycle

A typical driver completes an RX descriptor, obtains a buffer whose DMA ownership has returned to CPU, and schedules NAPI from its IRQ handler. The handler may mask or otherwise control queue interrupts. Its poll routine reaps completions up to the supplied budget, replenishes buffers and passes packets to GRO. If work remains, poll returns the budget so polling continues. When drained, the driver completes NAPI and safely rearms interrupts according to device semantics.

The NAPI contract and hardware interrupt behavior must both be respected. A simplistic unmask/complete sequence can race with a new completion on some devices. Inspect the actual driver. The use of napi_complete_done() and IRQ rearm ordering is not interchangeable boilerplate.

### GRO, TCP and NVMe/TCP

GRO combines compatible packets to reduce per-packet overhead; it does not turn TCP into a message protocol. TCP still performs sequence validation, reassembly, ACK/congestion processing and socket delivery. NVMe/TCP parses protocol data units from a byte stream. A PDU may span skb boundaries and an skb may contain bytes beyond one PDU: never assume one skb equals one NVMe command.

### DMA and ownership

For streaming DMA, descriptor ownership and DMA API synchronization must be correct before CPU reads received bytes or NIC reuses a buffer. Coherent descriptor memory does not remove ordering requirements. Page-pool recycling changes allocation/reuse behavior, not the ownership protocol. IOVA, CPU virtual and physical addresses remain distinct.

## 4. Socket memory and backpressure

The NIC receive path can be healthy while a higher layer is blocked. TCP receive memory, socket receive queues, application consumption, NVMe/TCP worker scheduling and target processing form a chain of bounded queues. When a consumer falls behind, backpressure propagates through receive-window behavior and socket memory accounting; queueing can increase latency before a hard timeout appears.

Do not respond to every stall by increasing socket buffers. Larger buffers absorb bursts but can hide overload, increase memory footprint and worsen tail latency. Compare bounded buffering plus admission control against larger buffering under the same offered load.

## 5. Zero-copy and offload trade-offs

| Design | Benefits | Costs/risks |
|---|---|---|
| Copy into transport-owned buffers | Simple ownership, predictable lifetime | CPU cycles, bandwidth, cache pollution |
| skb scatter-gather/page fragments | Fewer copies | Fragment limits, refcount/lifetime complexity |
| MSG_ZEROCOPY-style send | Can reduce payload copy for supported socket workloads | Completion notifications, pin/reference lifetime; not automatically used by NVMe/TCP |
| NIC TSO/checksum offload | Less CPU per byte/packet | Device-specific bugs, fallback and observability complexity |
| RDMA transport | Direct registered-memory movement where supported | Registration cost, IOMMU/CQ/QP teardown and different failure model |

Zero-copy is not zero work: mapping, pinning, cache maintenance, reference tracking and completion still cost time. For audio/DSP systems, copying small latency-sensitive buffers may be safer if it avoids long-lived pins or complex reset handling. Measure CPU, DRAM bandwidth, p99 latency and power.

## 6. Failure-first debugging scenarios

1. **p99 spikes, average throughput normal:** correlate per-queue IRQ/NAPI CPU time, GRO batching, TCP retransmits, socket queueing, NVMe request latency and target backend. Per-flow distributions matter; averages conceal head-of-line stalls.
2. **One NVMe/TCP flow saturates one CPU:** inspect RSS hash/indirection and NIC queue count first. RPS may move protocol work but adds cross-CPU handoff/cache traffic. Compare RSS-only, RSS+RPS and RFS under identical load.
3. **RX packets arrive but storage commands stop:** inspect TCP sequence/retransmission, socket receive queue, NVMe/TCP PDU parsing/work scheduling and command state. A block timeout alone does not prove NIC packet loss.
4. **DMA corruption after interface reset:** prove queues are stopped, NAPI/IRQ work synchronized, descriptors retired, DMA unmapped and page-pool buffers unreachable before memory reuse. Netdev unregister alone does not prove device DMA has ceased.
5. **Audio XRUNs coincide with network bursts:** correlate audio period deadlines, DMA completion/IRQ latency, CPU frequency, softirq load, DRAM/interconnect contention and NUMA locality. Separate CPU starvation from memory-bandwidth contention.

## 7. Runnable observational labs

These inspect the current host. Start read-only; tuning is deliberately not automated.

### Lab 1 — NIC queues and offloads

~~~bash
ip -br link
ethtool -l eth0
ethtool -k eth0
ethtool -x eth0
ethtool -S eth0
~~~

Replace eth0 with the real interface. Some drivers do not expose every statistic or RSS table. Expected result: interface identity, supported/current channels, feature flags and driver counters. “Operation not supported” is a capability result, not proof of a fault.

### Lab 2 — queue/CPU steering

~~~bash
grep -iE 'eth|enp|ens|mlx|ice|ix' /proc/interrupts
for f in /sys/class/net/eth0/queues/rx-*/rps_cpus; do
    printf '%s: ' "$f"; cat "$f"
done
for f in /sys/class/net/eth0/queues/tx-*/xps_cpus; do
    printf '%s: ' "$f"; cat "$f"
done
~~~

Expected result: IRQ counts by CPU and hexadecimal CPU masks. Missing/empty files may mean a feature is unconfigured or not exposed.

### Lab 3 — TCP and softirq pressure

~~~bash
nstat -az | grep -E 'TcpRetransSegs|TcpExtTCPTimeouts|TcpExtListenOverflows'
cat /proc/net/softnet_stat
cat /proc/softirqs
ss -tin
~~~

Take timestamped before/after samples during a controlled workload. softnet_stat fields are kernel-version dependent and hex encoded; decode against matching source/docs, not a guessed universal field map.

### Optional controlled performance experiment

Use a disposable host/target pair and dedicated test namespace/file. Compare one flow with multiple flows; vary queue count/placement one dimension at a time. Record offered load, IOPS, bandwidth, CPU, IRQ distribution, retransmits, p50/p99/p99.9, audio XRUN count and data checksum. Never benchmark a mounted production filesystem or a device containing valuable data.

No benchmark result is asserted by this lesson.

## 8. Observability and validation

- ethtool statistics/RSS, /proc/interrupts, /proc/softirqs, nstat, ss -tin and tc -s qdisc establish a baseline.
- Check available tracepoints before tracing: trace-cmd list -e | grep -E '^(napi|net|tcp|block|nvme):'.
- Use perf or BPF only when installed/permitted; account for overhead and validate packet-header semantics after encapsulation/decapsulation.
- Inject link loss, target pause, packet loss/reordering and queue reset in a disposable lab. Verify no double completion, no DMA after unmap, bounded memory/retries and checksum correctness.
- KASAN checks lifetime, KCSAN races, lockdep lock ordering. A userspace traffic test cannot prove DMA teardown correctness.

## 9. Non-obvious engineering challenges

1. **NAPI completion/IRQ race:** RX completion can arrive as polling finishes. Interrupt rearm and poll completion must obey driver/device semantics or packets can stall.
2. **Queue/CPU topology mismatch:** RSS queue, MSI-X CPU, NAPI CPU, RPS CPU, application CPU and NUMA memory can disagree. More queues can worsen locality.
3. **Buffer recycling across reset:** page_pool/skb references can outlive queue teardown. Freeing the pool before in-flight references return risks UAF or DMA into reused pages.
4. **Backpressure inversion:** larger socket buffers can postpone drops but increase queueing delay and memory pressure, making storage timeouts more likely.
5. **Shared SoC fabric contention:** NIC, NVMe, DMIC and DSP DMA can compete for DRAM/interconnect bandwidth even when CPU utilization is low.

## 10. Exercises

- **Beginner:** draw RX/TX paths; explain RSS vs RPS vs XPS; inventory a NIC with read-only labs.
- **Intermediate:** calculate per-queue packet/interrupt deltas and correlate with softirq CPU time and TCP retransmits. Propose a single-variable placement experiment.
- **Advanced:** design a NIC reset state machine proving NAPI/IRQ quiescence, descriptor retirement, DMA unmap and page-pool lifetime. Add a fault-injection matrix.
- **Staff design:** compare RSS-only, RSS+RFS and software steering for one NVMe/TCP flow plus DMIC capture. Define latency, CPU, power and memory acceptance criteria; explain why the most complex policy may be rejected.

## 11. Source archaeology and evidence discipline

The NAPI contract and scaling documentation explain the public model; driver source establishes actual interrupt and descriptor ordering. NVMe/TCP source shows the transport parses a stream, not packet-sized commands. Keep three evidence levels separate: documented API contract, observed implementation and engineering inference. Do not infer proprietary NIC/SoC topology from generic Linux code.

Recent mainline packet-metadata fixes are relevant to observability: [b940234](https://github.com/torvalds/linux/commit/b940234) preserves skb transport-header state for ESP offload, and [90224f1](https://github.com/torvalds/linux/commit/90224f1) avoids use of an unset inner transport header. These are merged mainline fixes in the v7.4-rc6 history, not new networking architecture. They reinforce that BPF/telemetry consumers must validate metadata after encapsulation/decapsulation.

## References

- [Linux networking scaling](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [NAPI](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/napi.rst)
- [Segmentation offloads](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/segmentation-offloads.rst)
- [Networking documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/networking)
- [NVMe/TCP host](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [Driver API documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/driver-api)
