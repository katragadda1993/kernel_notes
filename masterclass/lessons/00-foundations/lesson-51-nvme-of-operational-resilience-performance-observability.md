# Lesson 51 — NVMe-oF Operational Resilience, Recovery and Performance Engineering

**Source baseline:** Linux v7.4-rc6, tag [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Level:** Advanced/staff · **Duration:** 90 minutes · **Prerequisites:** Lessons 47–50, TCP/IP, block layer, NVMe-oF transports, DMA/IOMMU and tracing.

## Learning objectives

1. Separate discovery, Connect, controller, queue and namespace lifecycles.
2. Model reconnect/backoff and retry budgets without retry amplification.
3. Diagnose queue topology, CPU/NIC NUMA locality and p99/p99.9 latency.
4. Explain how multipath/ANA, transport reconnect and block-layer timeout interact.
5. Define safe recovery boundaries for outstanding requests and DMA.
6. Build an observability plan using block, NVMe, network and scheduler evidence.
7. Design fault-injection experiments with explicit pass/fail invariants.

## 1. Motivation and architecture

NVMe-oF extends the NVMe command model beyond a local PCIe attachment. The command semantics remain NVMe, but transport queues, network congestion, discovery, connection establishment and remote target lifecycle introduce failure domains that a local controller does not have. TCP, RDMA and FC have different resource and recovery mechanics; a transport-neutral upper layer does not make their failure modes identical.

A path may be reachable while a queue is stalled; a TCP connection can survive while the target backend is blocked; an RDMA QP can fail while memory registration still has in-flight work; and a controller can disappear while another path to the same namespace remains usable.

~~~text
Userspace / filesystem / io_uring
  -> block layer (request timeout, requeue, completion)
  -> NVMe namespace head (when multipath applies)
  -> controller path + NVMe queue
  -> fabrics transport (TCP / RDMA / FC)
  -> network/fabric
  -> target controller / nvmet
  -> namespace backend
~~~

Keep these objects distinct:
- **Discovery controller:** supplies discovery log entries; it is not the data namespace itself.
- **Subsystem:** groups controllers and namespaces under an NQN.
- **Controller:** one host-side relationship to a target subsystem.
- **Queue:** admin or I/O command/completion context.
- **Path:** a controller/transport route to a namespace.
- **Namespace head:** the block-facing object that can aggregate paths when multipath is enabled.

A reconnecting controller does not imply that the namespace head is newly created. Namespace removal is not equivalent to losing one controller path.

## 2. Lifecycle, discovery and retry policy

Use an explicit lifecycle state model:

~~~text
NEW -> CONNECTING -> LIVE -> QUIESCING -> DELETING
                    ^              |
                    +-- recovery --+
~~~

Recovery may transition a failed path through CONNECTING again, but only after old queue callbacks, timers, work and transport references have a defined ownership transition. A boolean connected flag is insufficient for concurrent connect, reset, remove and timeout operations.

Discovery refresh and controller reconnect are separate control loops. Discovery records are advisory until a connection and authorization succeed. Validate transport, address, service, NQN and policy before attempting Connect.

A robust retry policy needs bounded exponential backoff, jitter, per-controller and per-subsystem retry budgets, a global cap on simultaneous attempts, cancellation on remove/shutdown, and classification of permanent versus transient errors.

Illustrative policy:

~~~text
delay = min(cap, base * 2^attempt) + bounded_jitter
~~~

Use saturating arithmetic and cap the exponent. Reset the attempt counter only after a meaningful stable interval, not immediately after a TCP handshake. Do not blindly retry authentication failure, invalid NQN, unsupported parameters or persistent reservation conflicts as though they were packet loss. Retry amplification can overload a recovering target precisely when it has the least spare capacity.

## 3. Timeout propagation and retry budgets

A command can encounter multiple timers: application deadline, block request timeout, transport queue timeout, controller keep-alive, TCP retransmission and target/backend timeout. These timers do not have interchangeable semantics.

Define one end-to-end budget. A five-second application deadline cannot be honored if independent retry layers each restart a fresh five-second timer. Record elapsed time and remaining budget when handing work between layers. Avoid replaying non-idempotent operations when completion is ambiguous unless protocol and command semantics provide a safe recovery mechanism.

Distinguish: not sent; sent but no response; response received but completion not delivered; target committed but path failed before host observed completion. These states have different data-integrity implications.

## 4. Multipath and ANA interaction

ANA describes namespace accessibility from a controller path. Optimized/non-optimized are usable states with different preference; inaccessible and persistent loss require different handling. A network reachability probe is not an ANA state query. A healthy ANA path may still be overloaded; a failed TCP socket does not by itself prove the namespace is unavailable through every path.

Path selection policy must balance locality and path state, outstanding queue depth and service time, CPU/NIC NUMA affinity, failover convergence, tenant fairness and avoidance of oscillation.

Round-robin is simple but can send I/O to a remote NUMA node or slower non-optimized path. A latency-aware policy can improve tail latency but needs smoothing and hysteresis; otherwise it can oscillate or starve a path. Do not add a private heuristic without demonstrating why existing kernel policy is insufficient.

## 5. Queue topology, CPU and NUMA locality

For TCP, the data path may include socket processing, softirq/NAPI, skb allocation/copying, protocol processing and NVMe queue work. For RDMA, registration, QP/CQ processing and NIC DMA alter CPU and memory costs. FC has its own HBA and exchange lifecycle.

Inspect rather than assume:
- number of I/O queues and queue depth;
- CPU affinity of IRQs and completion processing;
- NIC/HBA NUMA node versus memory placement;
- queue-to-CPU mapping;
- RSS/RPS/XPS configuration where applicable;
- softirq saturation and scheduler delay;
- target-side CPU, backend and network bottlenecks.

A high queue count is not automatically faster. More queues consume memory and interrupt resources, increase target state and may worsen cache locality. Compare fewer deep queues against more shallow queues under the same workload and report throughput plus p50/p99/p99.9 latency.

## 6. Performance methodology

Use a controlled matrix: transport (only where hardware/configuration supports it), block size and read/write mix, queue count/depth, CPU/NIC/target NUMA placement, warm/cold cache conditions, and steady-state plus failure/recovery phases.

Measure IOPS and bandwidth; p50/p95/p99/p99.9 latency; CPU cycles and softirq time; retransmits, drops and congestion; queue occupancy and timeout/requeue counts; reconnect and ANA convergence time; target backend latency; errors and data-integrity counts.

Never compare transports with different backend, queue depth, CPU placement or caching and attribute the difference to transport alone.

## 7. Pinned source walkthrough

All links below are pinned to v7.4-rc6:
- [drivers/nvme/host/core.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/core.c) — controller state, timeout and reset coordination.
- [drivers/nvme/host/fabrics.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/fabrics.c) — fabrics configuration and controller connection lifecycle.
- [drivers/nvme/host/tcp.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c) — TCP queue, request and socket processing.
- [drivers/nvme/host/rdma.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/rdma.c) — RDMA queue and memory registration lifecycle.
- [drivers/nvme/host/fc.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/fc.c) — FC transport.
- [drivers/nvme/host/multipath.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/multipath.c) — namespace path selection and ANA handling.
- [drivers/nvme/target/](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/target) — target core and transports.
- [block/blk-mq.c](https://github.com/torvalds/linux/blob/v7.4-rc6/block/blk-mq.c) — request dispatch, timeout and completion infrastructure.

Trace the real call path for the target revision before relying on a function name from another release. Correlate block request identity with NVMe command/queue identity and transport events. Timestamps from different hosts require clock synchronization before calculating one-way latency.

## 8. Runnable observational lab

This lab does not alter controllers or inject failures. Run on a host where you are authorized to inspect devices:

~~~bash
uname -a
nvme list -v
nvme list-subsys
nvme discover -t tcp -a <target-address> -s <service-port>
~~~

Only run discovery against an authorized target. If nvme-cli or NVMe-oF is absent, record that limitation rather than configuring a target on a production host.

Inspect queue and interrupt topology:

~~~bash
grep -iE 'nvme|mlx|bnxt|qed|qla|lpfc' /proc/interrupts
cat /proc/softirqs
grep -E '^(NET_RX|NET_TX|BLOCK|SCHED):' /proc/softirqs
~~~

Inspect available trace events:

~~~bash
sudo trace-cmd list -e | grep -E '^(block|nvme|tcp|sock|napi):'
~~~

Trace only events actually listed by the running kernel; event names are configuration/version dependent. A safe block-only sample, if the event exists:

~~~bash
sudo trace-cmd record -e block:block_rq_issue -e block:block_rq_complete -- sleep 5
sudo trace-cmd report
~~~

Expected observation: the report contains issue/completion records only if the selected block device generated I/O during the window and the tracepoints are enabled. An empty trace is not proof the device is broken.

Optional disposable-lab performance run: use a disposable VM or dedicated test namespace, never a production block device. Use fio with a bounded runtime, fixed job count and explicit file on a test filesystem. Record fio version, filesystem, mount options, target, queue depth, block size, CPU affinity and cache policy. Do not use a raw NVMe device for destructive tests without explicit ownership and a verified backup.

## 9. Failure-first engineering scenarios

1. **Target restarts during outstanding writes.** Determine whether each command was never transmitted, transmitted with unknown outcome, or completed remotely. Do not equate TCP reconnect with safe replay.
2. **One ANA path becomes inaccessible.** Verify other paths' ANA state and namespace identity; avoid removing the namespace head while another path remains valid.
3. **RDMA QP fails with work requests outstanding.** Stop posting, drive transport error handling, drain/synchronize CQ callbacks, invalidate registrations only after device access ends, then unpin/release pages.
4. **Reconnect storm after fabric switch reboot.** Measure retry synchronization and target admission pressure; use bounded jitter/budgets in the responsible control plane rather than multiplying independent retries.
5. **p99 spikes only when audio DMA is active.** Correlate SoC interconnect/DRAM contention, IRQ affinity, CPU frequency, network softirq load and storage queue latency. Do not assume NVMe transport is the root cause.

## 10. Concurrency, lifetime and error handling

- Timeout, completion, reset, reconnect and remove may race. Establish one documented state machine and lock order.
- A request ID/tag can be reused; late completions must not be mistaken for a newer request. Verify generation/queue lifetime rules in the implementation.
- Stop producers before freeing request/transport state. Synchronize IRQ/CQ/NAPI/work callbacks before releasing referenced objects.
- RDMA memory registration and DMA mapping lifetime are separate from host bio lifetime.
- Controller reset is not necessarily target reset; path failure is not namespace deletion.
- Propagate permanent errors distinctly from retryable transport failures. Preserve the original failure cause in logs/counters.
- Avoid holding locks across waits that require a completion callback to acquire the same lock.

## 11. Alternatives and trade-offs

| Design | Benefits | Costs/risks |
|---|---|---|
| Fixed reconnect interval | Simple, predictable | Synchronizes storms; wastes resources |
| Exponential backoff + jitter | Dampens retry storms | Slower recovery for some clients; tuning complexity |
| Round-robin path selection | Low state/CPU cost | Ignores ANA preference, latency and locality |
| Latency/load-aware selection | Can improve tail latency | Measurement noise, oscillation and unfairness |
| More shallow queues | More parallelism and CPU distribution | More memory, IRQs and target state |
| Fewer deeper queues | Lower overhead | Head-of-line blocking and CPU bottlenecks |

Upstream acceptance favors correctness, existing subsystem policy and measured need over a new per-driver control plane. Do not duplicate multipath policy in a transport driver without a compelling, reviewable reason.

## 12. Validation strategy

- **KUnit:** state transition, retry arithmetic saturation, timeout-budget accounting and path eligibility helper tests.
- **kselftest/integration:** connect/disconnect, discovery refresh, namespace visibility and permission checks in a disposable VM.
- **Fault injection:** drop packets, delay completions, stop target, reset one controller, fail one path, force auth failure and exhaust queue resources.
- **Concurrency:** repeat connect/remove/reset/timeout while KASAN, KCSAN and lockdep are enabled.
- **Data integrity:** sequence-numbered writes plus end-to-end checksums across failover; distinguish acknowledged writes from ambiguous completions.
- **Performance:** repeat steady-state and recovery phases, report percentiles and variance, not just average bandwidth.

A test passes only when expected state transition, data integrity, bounded resource use and absence of stale callbacks are demonstrated.

## 13. Exercises

**Beginner**
1. Draw discovery → Connect → controller → queue → namespace.
2. Explain why successful ping does not prove I/O path health.
3. List three reasons a command may time out without proving it was not committed.

**Intermediate**
1. Design retry policy with capped exponential backoff and jitter.
2. Compare round-robin and locality-aware path selection.
3. Build a trace correlation table for block issue, transport send and completion.

**Advanced/staff**
1. Propose a generation-safe request lifetime design for timeout racing reconnect.
2. Design a test that distinguishes path failover from namespace removal.
3. Explain how to bound retry amplification across application, block, controller and transport layers.
4. Diagnose storage p99 degradation when audio DMA and network softirq load rise simultaneously.

## References

- [NVMe Base and Fabrics specifications](https://nvmexpress.org/specifications/)
- [Linux NVMe host documentation](https://docs.kernel.org/admin-guide/nvme.html)
- [Linux block multiqueue documentation](https://docs.kernel.org/block/blk-mq.html)
- [Kernel tracing documentation](https://docs.kernel.org/trace/index.html)
- [Linux NVMe mailing list](https://lore.kernel.org/linux-nvme/)
- Lessons 47–50 and the [driver lifecycle/capstone track](../../DRIVER-ENGINEERING-TRACK.md)

**Validation honesty:** The lesson is source-linked and commands are documented. No NVMe-oF target, transport connection, fio benchmark, fault injection, KUnit, kselftest, kernel build or physical hardware test is claimed for this lesson.
