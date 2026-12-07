# Lesson 53 — Linux TCP Internals and Congestion Control for NVMe-oF

**Level:** Intermediate → advanced → staff  
**Suggested study time:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc6**, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Scope:** TCP connection and data lifecycle, ACK/SACK, loss recovery, RTO, CUBIC/BBR, pacing, qdisc, socket memory, NVMe/TCP deadlines and cross-layer diagnosis.

> This lesson studies the TCP layer beneath Lesson 52's NIC/NAPI path. It does not repeat RX queue steering or GRO fundamentals. TCP is a reliable ordered byte stream, not an NVMe command transport: NVMe/TCP framing is implemented above the stream and below the block request lifecycle.

## 1. Learning objectives

By the end, you should be able to:
1. Trace an application send through TCP write queues, segmentation, qdisc/device transmit and ACK processing.
2. Distinguish receiver flow control (rwnd), sender congestion control (cwnd), pacing and qdisc scheduling.
3. Explain RTT estimation, RTO backoff, SACK/RACK/TLP concepts and why retransmission is not an application-level retry.
4. Compare CUBIC and BBR from their actual Linux implementations rather than simplistic “loss vs bandwidth” slogans.
5. Relate TCP retransmission and socket backpressure to NVMe/TCP command deadlines without confusing their semantics.
6. Design measurements that separate network queueing, congestion, host CPU delay, target delay and storage completion delay.
7. Identify request, skb, socket, timer and transport lifetime obligations during disconnect/reset.

## 2. Why these mechanisms exist — brief history

TCP's congestion control evolved because reliable retransmission alone cannot prevent senders from overloading a shared network. Congestion control limits in-flight data based on network feedback; receiver flow control separately prevents overrunning the peer's receive buffer. Linux exposes congestion-control algorithms through a pluggable framework, while the core TCP state machine owns sequencing, ACK processing, timers and retransmission.

CUBIC became a widely deployed loss-based algorithm with a cubic congestion-window growth function. BBR introduced a model based on delivery-rate and minimum-RTT estimates and uses pacing to control the send rate. They are different control strategies, not interchangeable “speed modes”; fairness depends on competing flows, bottleneck AQM, RTT, policers and implementation version.

**Documented facts:** algorithm descriptions and Linux implementation comments are linked below.  
**Observed code:** the v7.4-rc6 source contains separate congestion-control operations and TCP timer/ACK paths.  
**Engineering interpretation:** an NVMe/TCP deployment should select and validate congestion control against its actual fabric, competing traffic and latency objective; a sysctl change is not a universal fix.

## 3. End-to-end data path

```text
NVMe/TCP transport writes bytes to socket
        |
        v
TCP send buffer / write queue
        |
        +--> congestion window (cwnd) and peer receive window (rwnd)
        |
        +--> congestion-control callbacks / pacing rate
        |
        v
TCP packetization and segmentation (GSO where applicable)
        |
        v
qdisc (e.g. fq) -> driver TX queue -> NIC DMA -> wire
        |
        v
peer NIC RX -> TCP validation/reassembly -> socket receive queue
        |
        v
NVMe/TCP parser reconstructs PDU from stream
        |
        v
target command processing -> backend I/O -> response PDU
        |
        v
host TCP ACK/data receive -> NVMe/TCP completion -> block request
```

An ACK can acknowledge TCP bytes without proving the remote NVMe command has completed or reached durable media. Likewise, a TCP retransmission recovers missing stream bytes; it is not permission to replay an NVMe command at the application layer.

## 4. Four independent limits that engineers often conflate

- **rwnd:** receiver-advertised flow-control window; protects receiver memory.
- **cwnd:** congestion-control limit on bytes in flight; protects the network path.
- **pacing:** controls when eligible packets are released, smoothing bursts.
- **qdisc/device queues:** schedule and buffer packets locally before transmission.

A connection can be rwnd-limited, cwnd-limited, application-limited, pacing-limited, qdisc-backlogged, device-queue-limited or receiver/CPU-limited. `ss -ti` provides useful snapshots, but a snapshot alone does not prove the bottleneck.

## 5. Source/API call-path walkthrough

All links are pinned to **v7.4-rc6**.

### 5.1 TCP send and ACK processing
- [tcp.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp.c) — socket send/receive entry points and core TCP operations.
- [tcp_output.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_output.c) — packet transmission, write-queue processing, retransmission output and segmentation decisions.
- [tcp_input.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_input.c) — incoming segment validation, ACK/SACK processing, RTT/loss signals and congestion-state transitions.
- [tcp_timer.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_timer.c) — retransmission and other TCP timers.
- [tcp_cong.c](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_cong.c) — congestion-control registration/selection framework.

Conceptual path: socket send queues data; TCP decides what can be sent under rwnd/cwnd and pacing; output code constructs/segments skbs and hands them to IP/qdisc. Incoming ACKs update acknowledged data, RTT/loss state and congestion control. Timer expiry can trigger retransmission and backoff. Exact function names and call paths should be rechecked against the pinned tree when doing line-by-line archaeology.

### 5.2 CUBIC and BBR
- [CUBIC](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_cubic.c)
- [BBR](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_bbr.c)
- [TCP congestion-control documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/tcp_congestion_control.rst)

CUBIC computes congestion-window growth from elapsed time since the last congestion event, with TCP-friendly behavior. BBR estimates bottleneck delivery bandwidth and propagation RTT from ACK feedback, derives a pacing rate and controls in-flight data. BBR's source comments describe STARTUP, DRAIN, PROBE_BW and PROBE_RTT phases. Do not generalize these descriptions across BBR versions without inspecting the exact implementation.

### 5.3 Pacing and qdisc
- [sch_fq](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_fq.c)
- [qdisc core](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_generic.c)
- [TCP sysctl documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/ip-sysctl.rst)

BBR's implementation documentation recommends fair-queue pacing; without fq, TCP can use internal pacing timers, with different resource and scheduling consequences. fq is not a magic low-latency switch: rate limits, flow classification, queue limits and competing traffic still matter.

### 5.4 NVMe/TCP boundary
- [NVMe/TCP host transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [NVMe/TCP target transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/tcp.c)

The transport must handle PDU framing across a byte stream. TCP segmentation boundaries are not NVMe PDU boundaries. A TCP ACK only confirms receipt of sequence-space bytes at the peer TCP stack; it does not certify target command execution, backend completion or persistence.

## 6. CUBIC versus BBR — design comparison

| Dimension | CUBIC | BBR |
|---|---|---|
| Primary signal | Congestion/loss and elapsed time | ACK-derived delivery rate and RTT model |
| Window/rate | Congestion-window growth | Model-derived cwnd and pacing rate |
| Queue behavior | Can build queues before loss/AQM feedback | Attempts to estimate bottleneck and propagation delay |
| Main risk | Bufferbloat under deep queues; loss response | Model error, fairness/interactions and version-specific behavior |
| Best evaluation | Loss/AQM/fairness under real competing flows | Delivery-rate/RTT stability, policers and competing algorithms |

No algorithm is universally superior. Evaluate mixed CUBIC/BBR flows, RTT asymmetry, shallow/deep buffers, ECN/AQM, policers and failover. Compare tail latency and fairness, not only throughput.

## 7. Timeout semantics: do not collapse the clocks

A single NVMe command can be influenced by:
1. Application/service deadline.
2. Block request timeout.
3. NVMe controller/queue timeout.
4. NVMe/TCP transport request timeout.
5. TCP retransmission timer and recovery.
6. Target command/backend timeout.

These timers protect different state machines. If a block timeout fires while TCP is still recovering, upper layers may begin abort/reset while lower layers retain skb/socket/request references. Retry multiplication can extend latency far beyond the application's deadline.

For writes with ambiguous completion, determine whether bytes were unsent, sent but not processed, processed with response lost, or committed by the backend. Do not blindly replay an ambiguous operation.

## 8. Runnable observational labs

### Lab A — inspect algorithms and per-socket state

```bash
uname -r
cat /proc/sys/net/ipv4/tcp_available_congestion_control
sysctl net.ipv4.tcp_congestion_control
sysctl net.ipv4.tcp_recovery
ss -tin
```

Expected: available algorithms depend on kernel config/modules; the system default is printed; `ss` shows active TCP state when connections exist. No particular algorithm or live connection is assumed.

### Lab B — inspect pacing/qdisc and retransmission counters

```bash
tc -s qdisc show
nstat -az | grep -E 'TcpRetransSegs|TcpExtTCPTimeouts|TcpExtTCPLoss'
cat /proc/net/netstat
```

Expected: qdisc counters may be zero on an idle interface; counter names vary by kernel/tools. Capture before/after deltas, not lifetime totals alone.

### Lab C — controlled namespace experiment (optional, disposable host)

Use a disposable VM with iproute2, iperf3 and permission to create namespaces. Do not alter production sysctls or production routes.

```bash
sudo ip netns add tcp53a
sudo ip netns add tcp53b
sudo ip link add v53a type veth peer name v53b
sudo ip link set v53a netns tcp53a
sudo ip link set v53b netns tcp53b
sudo ip -n tcp53a addr add 192.0.2.1/24 dev v53a
sudo ip -n tcp53b addr add 192.0.2.2/24 dev v53b
sudo ip -n tcp53a link set lo up
sudo ip -n tcp53b link set lo up
sudo ip -n tcp53a link set v53a up
sudo ip -n tcp53b link set v53b up
```

Run an iperf3 server/client inside the namespaces using your distribution's supported `ip netns exec` commands. Compare one variable at a time: algorithm (only if available), qdisc, injected delay/loss via netem, and competing flow count. Record RTT, retransmits, cwnd, pacing rate, throughput and p50/p99/p99.9 application latency. Cleanup:

```bash
sudo ip netns del tcp53a
sudo ip netns del tcp53b
```

Expected: results depend on VM scheduling, veth, qdisc and kernel configuration. No numerical result is asserted here. If a command fails, record the missing capability rather than substituting guessed output.

## 9. Failure-first debugging scenarios

1. **Throughput is high but NVMe completion p99 is poor:** inspect qdisc backlog, RTT inflation, retransmission, target service time and host scheduling separately.
2. **TCP retransmissions rise but NIC reports no drops:** investigate path loss, switch/peer counters, reordering, offload/observer correctness and ACK path.
3. **Block timeout fires during TCP recovery:** correlate block request, NVMe command ID, transport request and TCP socket timestamps; prove exactly-once completion and reference lifetime.
4. **BBR improves throughput but harms another tenant:** evaluate queue discipline, fairness, RTT mix and per-tenant shaping; do not infer fairness from a single-flow test.
5. **Reconnect storm after fabric outage:** use bounded exponential backoff with jitter and a retry budget; ensure TCP and NVMe layers do not independently amplify retries.
6. **DMIC XRUNs coincide with storage spikes:** correlate NIC IRQ/softirq, TCP pacing/qdisc, DRAM/interconnect contention, audio period deadlines and DSP DMA. Require controlled A/B evidence.

## 10. Non-obvious engineering challenges

- **Timer lifetime:** retransmission, delayed ACK and transport timeout callbacks can race with socket teardown. Cancel/synchronize timers and work before releasing state.
- **Ambiguous completion:** TCP byte acknowledgment and NVMe command completion are different facts; replay semantics must be protocol-aware.
- **Queueing delay:** larger socket/qdisc buffers can hide drops but increase latency and memory footprint.
- **Pacing resource cost:** timer-driven pacing and fq scheduling have CPU/cache/queue implications; measure at target flow count.
- **Cross-layer retry amplification:** TCP recovery, NVMe reconnect, multipath and application retry can multiply load during an outage.
- **SoC contention:** network, NVMe, DMIC and DSP DMA may share memory/interconnect resources even when CPU utilization is low.

## 11. Observability and validation plan

- Collect `ss -ti`, `nstat`, `tc -s qdisc`, NIC counters and `/proc/softirqs`.
- Check available events first: `trace-cmd list -e | grep -E '^(tcp|sock|qdisc|net|nvme|block):'`.
- Correlate timestamps across host, target and backend; account for clock synchronization error.
- Use packet capture carefully: offloads mean host captures may not match wire packet boundaries.
- Run KASAN for lifetime, KCSAN for races, lockdep for ordering and fault injection in disposable systems.
- For transport tests, validate data with sequence numbers/checksums and record uncertain write outcomes separately.
- Do not use a successful ping as evidence of storage health.

## 12. Exercises

- **Beginner:** explain rwnd/cwnd/pacing/qdisc; inspect active algorithm and socket state.
- **Intermediate:** compare CUBIC and BBR on a controlled veth/netem topology; explain observed fairness and queueing.
- **Advanced:** draw the block timeout → NVMe/TCP request → TCP socket/timer lifetime graph; design teardown that prevents double completion/UAF.
- **Staff:** define an end-to-end NVMe-oF deadline budget under mixed traffic and DMIC/DSP load. Compare fq+BBR, fq+CUBIC and deployment defaults. Define acceptance thresholds for p99.9, fairness, CPU, power and recovery time.

## 13. Source archaeology and evidence discipline

Use `git log` and `git blame` on the pinned v7.4-rc6 TCP and congestion-control files before explaining a behavior's history. Read the commit message and linked review thread for any claimed motivation. The algorithm's source comments are documented rationale; observed branch behavior is implementation evidence; a proposed deployment tuning is engineering interpretation. Do not invent vendor/network topology history.

## References (pinned)
- [TCP congestion control documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/tcp_congestion_control.rst)
- [TCP sysctl documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/ip-sysctl.rst)
- [TCP input](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_input.c)
- [TCP output](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_output.c)
- [TCP timers](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_timer.c)
- [CUBIC](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_cubic.c)
- [BBR](https://github.com/torvalds/linux/blob/v7.4-rc6/net/ipv4/tcp_bbr.c)
- [FQ qdisc](https://github.com/torvalds/linux/blob/v7.4-rc6/net/sched/sch_fq.c)
- [NVMe/TCP host](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [NVMe/TCP target](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/tcp.c)
- [Kernel release lifecycle](https://www.kernel.org/releases.html)
