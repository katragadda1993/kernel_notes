# Lesson 39 — Linux Tracing and Performance Engineering

> Advanced lesson · 60 minutes · Source baseline: Linux v7.4-rc5

## Outcomes
Choose tracepoints, ftrace, perf, kprobes and eBPF based on the diagnostic question; reconstruct wakeup-to-run latency; measure distributions and observer overhead; account for lost events, CPU migration and clock domains; build reproducible performance experiments.

## 60-minute plan
| Minutes | Topic |
|---|---|
| 0–5 | Scheduler/eBPF recap and objectives |
| 5–15 | Trace architecture and event sources |
| 15–27 | tracefs, ftrace and perf workflows |
| 27–40 | Timeline reconstruction and latency math |
| 40–50 | DMA, audio, PCIe and firmware case studies |
| 50–57 | Observer effect, failure injection and experiment quality |
| 57–60 | Knowledge check |

## 1. Why multiple tracing mechanisms?

A log tells what code chose to print. A counter tells how many. A profile estimates where sampled execution time accumulates. A trace records a sequence of timestamped events. These answer different questions.

Linux has complementary facilities:
- **Tracepoints:** intentionally placed semantic event hooks.
- **ftrace:** function tracing, function-graph tracing and trace infrastructure.
- **perf:** PMU/software-event sampling, counters and tracepoint recording.
- **kprobes:** dynamic instrumentation at implementation locations.
- **eBPF:** filtered, aggregated or correlated event processing.

No observer is free. Instrumentation consumes CPU, cache, buffer bandwidth and can perturb locks and timing. Prefer the least intrusive mechanism that can falsify your hypothesis.

## 2. Architecture

```text
hardware / IRQ / scheduler / driver
          |
 tracepoint / ftrace / probe / PMU
          |
 per-CPU trace or perf buffers
          |
 tracefs / perf.data / BPF maps
          |
 decode -> correlate -> hypothesis
          |
 controlled experiment -> validation
```

A missing record does not prove an event never occurred. It may have been filtered, overwritten, dropped, outside the attachment window, or decoded with an invalid clock assumption.

## 3. Mechanism selection

| Mechanism | Best use | Cost/risk |
|---|---|---|
| Tracepoint | Semantic event and defined fields | Only where event exists |
| Function tracer | Which functions ran | High event volume |
| Function graph | Call nesting and duration | Can perturb hot paths severely |
| perf sampling | CPU hotspots and PMU behavior | Statistical, not every call |
| kprobe | Specific implementation point | Version/inlining fragility |
| eBPF | In-kernel filtering/aggregation | Verifier/context limits and map contention |

Prefer a tracepoint over a kprobe when its event semantics answer the question. Function boundaries are not necessarily hardware transaction boundaries.

## 4. tracefs and ftrace lab

Check the environment; do not assume paths or config:
```bash
mount | grep -E 'tracefs|debugfs'
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
T=/sys/kernel/tracing
cat $T/available_tracers
cat $T/available_events | head
cat $T/trace_clock
```

Bounded scheduler trace:
```bash
T=/sys/kernel/tracing
sudo sh -c "echo 0 > $T/tracing_on"
sudo sh -c "echo nop > $T/current_tracer"
sudo sh -c "echo > $T/trace"
sudo sh -c "echo sched:sched_wakeup >> $T/set_event"
sudo sh -c "echo sched:sched_switch >> $T/set_event"
sudo sh -c "echo 1 > $T/tracing_on"
sleep 1
sudo sh -c "echo 0 > $T/tracing_on"
sudo cat $T/trace | head -80
```

Expected: timestamped wakeup/switch records if enabled and permitted. Field formatting varies by version. Clean up:
```bash
sudo sh -c "echo 0 > $T/tracing_on; echo > $T/set_event; echo nop > $T/current_tracer"
```

Use PID/event filters and trace instances to bound scope. A narrow trace reduces perturbation and makes results easier to reproduce. Function graph tracing is useful for selected call paths but tracing every function on a busy machine can overwhelm buffers and alter timing.

## 5. perf workflows

```bash
perf list | head -60
perf stat -e task-clock,context-switches,cpu-migrations,page-faults -- sleep 2
perf record -g -- ./your_workload
perf report
sudo perf sched record -- ./your_workload
sudo perf sched latency
sudo perf sched timehist
```

- `perf stat`: aggregate counters for a bounded run.
- `perf record`: sampled execution profile; call graphs depend on unwind support.
- `perf sched`: scheduler timeline and runnable delay.
- PMU events vary by microarchitecture; document CPU model and event encoding.

Sampling is not an exact count of every function call. A high sample share suggests CPU cost, not necessarily end-to-end latency root cause.

## 6. Wakeup-to-run analysis

Simplified path:
```text
IRQ/timer/producer -> try_to_wake_up()
 -> sched_wakeup -> runnable queue
 -> scheduler selection -> sched_switch
 -> task executes
```

For correlated task events:
[
L_{runnable}=t_{switch_in}-t_{wakeup}
]
This is runnable-to-running delay, not total application response time. It excludes work before wakeup and after scheduling. Correlate PID/TID, CPU, priority, cgroup, migration and timestamp. A task may wake on one CPU and run on another.

For deadline-sensitive workloads report p50, p90, p99, p99.9, max, sample count and duration where sample size supports it. A single maximum from a short run is not a stable bound.

## 7. SoC and driver case studies

### Audio period deadline
Correlate DMA completion, IRQ/threaded IRQ, ALSA period notification, task wakeup/switch, next buffer submission, runtime-PM and clock events. A driver callback timestamp does not mean the last sample has reached the analog output; DSP, codec and FIFO pipelines add latency.

### PCIe DMA timeout
Correlate request ID, descriptor publication, doorbell, MSI/MSI-X, completion, timeout work and reset. Use safe request/generation IDs; never log secrets or raw DMA addresses. Trace absence cannot prove the device stopped DMA.

### Firmware IPC
Correlate mailbox send, interrupt, workqueue, response and timeout. Sequence numbers and reset generations distinguish late replies from a previous firmware epoch. Separate firmware processing time from host scheduling delay.

## 8. Five failure-first engineering challenges

1. **Observer effect:** function_graph makes a rare lock race disappear. Repeat with tracepoints, perf sampling and no tracing; compare overhead and failure rate.
2. **Buffer loss:** IRQ storms overrun per-CPU buffers. Record lost-event counters and consumer throughput; do not treat a truncated trace as complete.
3. **Clock mismatch:** device timestamps and host trace clock appear out of order. Calibrate domains and record conversion uncertainty; never subtract incomparable clocks.
4. **Causality inversion:** slow userspace consumption appears to cause a timeout, but DMA was stalled earlier. Build a dependency graph and find the first blocked edge.
5. **Instrumentation race:** added logging changes cache/lock timing. Use progressively lighter instrumentation and stress/replay to compare failure rates.

## 9. Concurrency, lifetime and security

Per-CPU buffers reduce cross-CPU contention but do not create a single global order. IRQ/NMI context restrictions apply to producers and BPF programs. Probe detach must synchronize callbacks before freeing state. Trace/perf access can reveal sensitive kernel activity; enforce least privilege. Avoid unbounded formatting, allocation or blocking in hot paths. Sequence/generation IDs aid diagnosis but never replace synchronization.

## 10. Experimental discipline

Record exact kernel commit/config, compiler, perf/ftrace versions, CPU model, workload and input, warmup, repetitions, duration, affinity, frequency/thermal state, NUMA placement, enabled events, filters, buffer sizes and lost records.

Relative overhead:
[
O=rac{T_{instrumented}-T_{baseline}}{T_{baseline}}	imes100\%
]
Only compare like-for-like runs. Report throughput and tail latency as well as average overhead. Use KUnit for deterministic helpers, kselftest for user-visible behavior, fault injection/stress for lifecycle races, lockdep/KASAN/KCSAN where relevant, and perf/ftrace for timing evidence. None proves absence of all races.

## 11. Pinned source archaeology

- [ftrace documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/ftrace.rst)
- [Trace events documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/events.rst)
- [perf documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/perf.rst)
- [trace.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/trace/trace.c)
- [ftrace.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/trace/ftrace.c)
- [scheduler trace events](https://github.com/torvalds/linux/blob/v7.4-rc5/include/trace/events/sched.h)
- [perf sched documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/tools/perf/Documentation/perf-sched.txt)

These links pin a reference baseline; confirm exact fields and functions against the target kernel. No local git checkout/blame was available, so no git log/blame result is claimed.

## 12. Exercises

**Beginner:** Enable sched_wakeup/sched_switch and identify one PID's wakeup and switch-in. Run perf stat idle and under CPU load; explain changes.

**Intermediate:** Capture a bounded PID trace and compute runnable-to-running intervals including migration. Compare with perf sched timehist and explain missing events.

**Advanced:** Design a low-overhead audio deadline investigation correlating DMA, IRQ, scheduler and firmware IPC without recording PCM payloads. Then test whether instrumentation changes a rare timeout's incidence using baseline and instrumentation tiers.

## Knowledge check

1. Does missing trace event prove hardware did not complete? **No; filters, loss, overwrite and attachment scope can hide it.**
2. Is wakeup-to-switch the whole application response time? **No; it is only runnable-to-running delay.**
3. Why prefer tracepoint to kprobe? **Semantic stability when it answers the question.**
4. Why report p99 and lost events? **Averages hide tail stalls; loss invalidates inference.**
5. Does perf sampling count every call? **No, it samples statistically.**

## Takeaways
Choose the least intrusive event source that can falsify the hypothesis. Correlate semantic events, measure the observer, track clocks/migration/reset generations, and never confuse software trace evidence with proof of DMA quiescence.

**Next:** Lesson 40 — Kernel testing and reliability: KUnit, kselftest, fault injection, sanitizers, syzkaller and reproducible regression diagnosis.
