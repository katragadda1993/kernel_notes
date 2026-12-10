# Lesson 113 — DMA Performance Characterization and Multi-Client Bandwidth Arbitration

**Level:** Advanced → Senior/Staff  
**Source baseline:** Linux v7.4-rc6 (release-pinned links below)  
**Purpose:** Move from provider correctness (Lessons 109–112) to measurable system performance. This lesson does not assume a particular SoC arbitration policy or bus topology.

## Learning objectives

By the end, you should be able to:
1. Separate payload throughput, service latency, completion latency, jitter and deadline-miss rate.
2. Build a measurement plan that identifies whether the bottleneck is the DMA engine, memory, interconnect, IRQ path, CPU scheduling or client queueing.
3. Estimate bandwidth and deadline budgets for cyclic audio and bulk clients.
4. Compare fixed priority, round-robin, weighted fair service and time/credit-based admission without assuming hardware preemption.
5. Design repeatable experiments with controls, distributions, trace correlation and explicit validity limits.
6. Explain why an average-bandwidth calculation cannot prove a real-time deadline.

## Why this matters: engineering motivation and history

DMA was introduced to decouple data movement from CPU copy loops, but it did not make the memory system infinite or contention-free. A modern SoC may have multiple bus masters (DSP, GPU, display, PCIe, USB, storage and audio) sharing DRAM controllers, NoC links, SMMU/IOMMU translation resources and power-managed interconnect paths. The DMA controller can be idle while a downstream fabric or memory channel is saturated.

**Documented architectural fact:** Linux exposes interconnect bandwidth voting through the interconnect framework; the framework models paths between providers and consumers rather than prescribing a universal arbitration algorithm. Likewise, DMAengine provides transfer submission/completion abstractions, not a universal cross-client QoS scheduler.

**Observed source behavior:** the interconnect consumer API allows a consumer to obtain a path and request average/peak bandwidth; provider implementation and hardware semantics remain platform-specific. DMAengine clients submit work through channel APIs, while actual channel allocation/arbitration belongs to the provider/controller.

**Engineering interpretation:** measure the whole path and name the resource whose service time is being measured. Do not infer DRAM utilization from DMA byte counts alone.

## System model and data flow

```text
PCM / SPI / NVMe / DSP clients
       | submit + deadline/priority intent (if supported)
       v
DMAengine channels / controller queues
       | descriptor fetch + payload requests
       v
NoC / interconnect QoS + bridges
       | arbitration, outstanding limits, clock/power state
       v
DRAM controller / SRAM / device endpoint
       |
       v
completion IRQ -> provider bookkeeping -> callback -> client wakeup
```

Potential bottlenecks are independent:
- **Admission/queueing:** no physical channel available; software queue wait dominates.
- **Descriptor fetch:** ring placement, descriptor traffic or fetch latency limits issue rate.
- **Engine:** transfer width, burst constraints, outstanding transaction limit or fixed service quantum.
- **Fabric:** competing masters, QoS class, topology hops, bridge buffering.
- **Memory:** DRAM row/bank conflicts, refresh, read/write turnaround, cache traffic.
- **Completion:** interrupt moderation, shared IRQ load, threaded IRQ scheduling, callback/workqueue delay.
- **Power:** interconnect/DRAM/engine frequency transitions or runtime-PM resume add variable latency.

## Metrics: define before measuring

For transfer i record timestamps from a monotonic clock or trace clock with a clearly defined clock domain:
- t_submit: client submits descriptor.
- t_start: provider/hardware actually begins service (only if observable).
- t_irq: completion interrupt is observed.
- t_callback: client callback begins.
- t_consume: client/user-visible data becomes available.

Derived metrics:
- queue wait = t_start − t_submit
- service time = t_irq − t_start
- completion-path latency = t_callback − t_irq
- end-to-end latency = t_consume − t_submit
- payload throughput = completed payload bytes / measured wall interval
- cyclic jitter = observed period interval − configured period interval
- deadline slack = deadline − completion/consumption time
- miss ratio = missed deadlines / expected deadlines

Report p50, p90, p99, p99.9, maximum, sample count and confidence/measurement limitations. Averages hide tail behavior. A maximum from a short run is not a hard upper bound.

### Worked budget (illustrative, not hardware data)

For 4 channels of 48 kHz, 32-bit samples, stereo:
`4 × 48,000 × 4 bytes × 2 = 1,536,000 bytes/s` (1.536 MB/s payload, excluding framing/descriptor/other traffic).

A 1 ms period contains 48 frames per channel. The payload per period is:
`48 × 4 × 2 × 4 = 1,536 bytes`.

A small payload does not guarantee easy service: the deadline also includes queue wait, arbitration, memory service, IRQ delivery, callback scheduling and client processing. If the actual period deadline is 1 ms, the driver must establish a defensible budget for every stage and reserve margin for worst-case contention. Do not treat the arithmetic as a measured guarantee.

## API and source walkthrough

Pinned references:
- [DMAengine client API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dmaengine.h)
- [DMAengine core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/dmaengine.c)
- [DMAengine provider guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [DMAengine client guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/client.rst)
- [Interconnect consumer API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/interconnect.h)
- [Interconnect framework documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/interconnect.rst)
- [Trace events documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/events.rst)
- [ftrace documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/ftrace.rst)

Typical client flow is prepare → submit → issue_pending → provider schedules hardware → IRQ/status processing → cookie completion → callback. A callback timestamp is not necessarily the instant the final payload beat reached the endpoint; it is a software observation point. Provider-specific hardware counters/status may be needed to separate transfer completion from IRQ latency.

For interconnect-aware drivers, `icc_get()` obtains a path and `icc_set_bw()` communicates average and peak bandwidth intent. Error handling must account for absent optional paths, deferred probe, failed votes and teardown. A bandwidth vote is not proof that the fabric guarantees a deadline; inspect the provider and SoC documentation.

## Arbitration designs: compare, do not assume

| Policy | Strength | Cost / failure mode |
|---|---|---|
| Fixed priority | Predictable preference for critical traffic; simple hardware | Low-priority starvation; priority inversion if a long non-preemptible transfer owns the engine |
| Round-robin | Simple fairness among active queues | Equal turns do not imply equal bandwidth when transfer sizes differ; audio deadline may be missed |
| Weighted round-robin / credits | Proportional service and tunable shares | Needs accounting, burst/quantum bounds and robust behavior as clients enter/leave |
| Deadline-aware admission | Can reject or defer work that would violate reserved budgets | Requires trustworthy service-time bounds; complexity and policy may not fit generic DMAengine |
| Static engine partition | Isolation and low arbitration overhead | Wastes capacity when a partition is idle; inflexible across workloads |

**Important:** most DMA controllers cannot preempt a descriptor already executing. Bound the maximum non-preemptible transfer size/quantum before claiming a high-priority client's worst-case wait. A software scheduler cannot preempt hardware unless the controller explicitly supports it.

Why a simpler “always prioritize audio” policy may be rejected: it can starve storage or networking indefinitely, hide overload rather than solve it, and may not control contention downstream of the DMA controller. Upstreamable designs generally need clear hardware semantics, measurable benefit, bounded policy complexity and a reusable abstraction rather than SoC-specific assumptions in generic DMAengine core.

## Practical lab A — bandwidth and deadline calculator

Create `dma_budget.py`:

```python
#!/usr/bin/env python3
streams = 4
rate = 48_000
channels = 2
bytes_per_sample = 4
period_ms = 1
payload = streams * rate * channels * bytes_per_sample
period_bytes = payload * period_ms / 1000
print(f"payload={payload:.0f} B/s")
print(f"period_payload={period_bytes:.0f} bytes")
print(f"period_deadline={period_ms:.3f} ms")
```

Run:
```sh
python3 dma_budget.py
```

Expected output:
```text
payload=1536000 B/s
period_payload=1536 bytes
period_deadline=1.000 ms
```

This is arithmetic only. It does not model bus overhead, contention, cache traffic, clock transitions or hardware service guarantees.

## Practical lab B — analyze measured latency samples

Save actual measured queue/service/callback timestamps as CSV columns `submit_ns,start_ns,irq_ns,callback_ns`. Then use:

```python
#!/usr/bin/env python3
import csv, statistics
rows = list(csv.DictReader(open("dma_trace.csv", newline="")))
queue = [(int(r["start_ns"])-int(r["submit_ns"]))/1000 for r in rows]
service = [(int(r["irq_ns"])-int(r["start_ns"]))/1000 for r in rows]
callback = [(int(r["callback_ns"])-int(r["irq_ns"]))/1000 for r in rows]
def report(name, values):
    s = sorted(values)
    def pct(p): return s[min(len(s)-1, int((len(s)-1)*p))]
    print(f"{name}: n={len(s)} mean={statistics.mean(s):.2f}us "
          f"p50={pct(.50):.2f}us p99={pct(.99):.2f}us max={s[-1]:.2f}us")
if not rows:
    raise SystemExit("no samples")
report("queue", queue); report("service", service); report("irq_to_callback", callback)
```

Run: `python3 analyze_dma.py`. Expected behavior: three distribution lines using the input data. No numeric output is specified because measurements must come from the target system. Reject missing/negative timestamps and document clock synchronization before using this on real traces.

## Observability and experiment plan

1. Establish a quiet baseline with one client; capture CPU frequency, interconnect/DRAM frequency where observable, PM state, IRQ affinity and kernel configuration.
2. Add clients one at a time: cyclic audio, SPI, storage, DSP and CPU memory traffic. Keep payload size and duration controlled.
3. Capture provider-specific counters and tracepoints. Use tracefs/ftrace/perf where supported; correlate submit, IRQ and callback. Do not assume every provider exposes start-of-transfer or bytes-served tracepoints.
4. Repeat at least enough times to characterize variance; report sample count and tails, not only average throughput.
5. Change one variable at a time: burst/quantum, outstanding depth, IRQ moderation, CPU affinity, interconnect vote, clock policy.
6. Verify data integrity and deadline behavior alongside throughput. A faster benchmark that corrupts data or starves a client is a regression.
7. Use a control experiment: disable a competing master or pin a clock only if the platform supports safe control and record that the experiment changes the system.

Useful inspection commands (availability depends on config/platform):
```sh
mount -t tracefs nodev /sys/kernel/tracing 2>/dev/null || true
grep -E 'dma|irq|workqueue|sched' /sys/kernel/tracing/available_events
cat /proc/interrupts
cat /sys/kernel/tracing/trace_clock
```
Do not enable broad function tracing on a production latency-sensitive system without measuring tracing overhead.

## Failure-first engineering scenarios

1. **Audio glitches only during NVMe writes:** distinguish DMA-controller arbitration from DRAM/NoC saturation, IRQ CPU contention and userspace scheduling. Correlate period sequence numbers, XRUN time, IRQ timestamps, interconnect votes and storage load.
2. **Average bandwidth is below theoretical capacity but p99 latency explodes:** inspect long non-preemptible descriptors, DRAM refresh/turnaround, queue head-of-line blocking, power-state exits and IRQ coalescing. Average utilization does not identify a tail-latency bottleneck.
3. **Bandwidth collapses after runtime suspend/resume:** verify interconnect vote restoration, clock parent/rate, regulator/reset ordering, PM reference balance and whether the provider resumes before clients restart. Never assume a vote survives power collapse.
4. **A high-priority stream starves bulk clients:** inspect fixed-priority starvation and whether the high-priority queue remains continuously runnable; consider bounded service quanta or weighted credits if hardware allows.
5. **Measurements disagree across CPUs:** verify trace clock, timestamp source, CPU migration, clock conversion and event loss. Do not subtract unsynchronized clocks.

## Concurrency, lifetime and error handling

- A trace event may observe a descriptor before the device sees its doorbell; instrument the correct publication/doorbell boundary.
- Descriptor batching improves efficiency but increases queueing delay and can worsen real-time latency.
- IRQ affinity changes completion CPU cost but does not change bus arbitration.
- Interconnect bandwidth votes have consumer lifetime and PM ordering; release paths must not race active transfers.
- Reset must quiesce hardware and drain IRQ/work/callback paths before descriptor or mapping reuse.
- Handle failed channel acquisition, failed vote, partial configuration, timeout and client cancellation. Roll back only resources actually acquired.
- Keep measurement instrumentation bounded and avoid allocation/printing in hot IRQ paths.

## Non-obvious challenges and validation proposals

**Challenge A — head-of-line blocking:** a large bulk descriptor can delay a short latency-sensitive descriptor even when the latter has higher software priority. Experiment with descriptor quantum limits only where hardware supports splitting safely; measure throughput cost.

**Challenge B — shared downstream bottleneck:** per-engine fairness can be perfect while all engines contend for one NoC/DRAM path. Compare engine-local queue metrics with fabric counters; do not add a controller scheduler to fix a downstream-only bottleneck.

**Challenge C — power-state interaction:** a bandwidth vote may raise interconnect clocks but not necessarily DRAM policy or every bridge. Compare fixed-performance and normal governor modes, and report the power cost and thermal duration.

**Challenge D — observation effect:** tracepoints, polling and debug counters consume CPU/bus bandwidth. Compare instrumented and uninstrumented baselines; use sampling or hardware counters where available.

KUnit proposal: test a pure arbitration/accounting model (credit refill, starvation bounds under stated assumptions, queue insertion/removal, overflow, cancellation). It cannot prove silicon service latency. kselftest proposal: orchestrate supported clients and validate no data corruption, timeouts or unbounded starvation. HIL proposal: run simultaneous PCM/SPI/storage/DSP traffic on the target SoC with controlled clock/PM states and retain raw traces.

## Exercises

**Beginner**
1. Recalculate payload and period bytes for 2-channel 96 kHz, 24-bit samples stored in 32-bit containers.
2. Explain why throughput and latency are different metrics.
3. Identify which timestamps can be measured by a generic DMAengine client and which need provider/hardware instrumentation.

**Intermediate**
1. Compare fixed priority and weighted round-robin under a non-preemptible transfer.
2. Design a CSV schema that preserves channel, cookie, hardware tag and reset generation.
3. Propose a controlled experiment separating IRQ scheduling delay from hardware service time.

**Advanced / Staff**
1. Derive a worst-case queue-wait bound given a maximum non-preemptible transfer quantum and known active clients; state every assumption.
2. Design an audio/storage QoS strategy that prevents starvation and quantify power/throughput trade-offs.
3. A NoC counter reports saturation but DMA engine counters do not. Propose experiments that isolate the bottleneck without changing several variables at once.
4. Review an interconnect vote failure during resume: specify the rollback and the safe policy for restarting PCM.

## References and source archaeology

- Linux DMAengine documentation and source links above (v7.4-rc6).
- [Interconnect framework documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/interconnect.rst).
- [Trace event documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/events.rst).
- [Linux kernel performance documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/perf).
- [DMAengine subsystem tree](https://git.kernel.org/pub/scm/linux/kernel/git/vkoul/dmaengine.git/).

**Source archaeology status:** this lesson links the release-pinned API and documentation paths for reproducibility. A local `git log`/`git blame` and complete lore review were not available in this run; no historical rationale beyond documented API behavior is asserted.

**Validation record:** Lab A's expected output follows directly from the arithmetic but was not executed in this run. Lab B requires actual trace CSV and was not run. No kernel build, DMA benchmark, trace capture, hardware experiment, KUnit, kselftest, KASAN or KCSAN run is claimed.
