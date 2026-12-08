# Lesson 78 — Scheduler Tracing and Performance Diagnosis

**Level:** Advanced / staff engineering  
**Duration:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Learning paths:** Core kernel/concurrency; advanced operations/observability; device/driver engineering; SoC buses/power; multimedia/firmware  
**Prerequisites:** Lessons 75–77; scheduler, CPU hotplug, IRQ affinity and CPUIdle fundamentals.

## 1. Learning objectives

By the end, you should be able to:

1. Reconstruct a task's wakeup-to-run timeline from scheduler tracepoints.
2. Distinguish device/IRQ completion latency, runnable delay, on-CPU execution and userspace completion.
3. Use tracefs, ftrace, `perf sched`, `perf stat`, PSI and `/proc/schedstat` without treating any one metric as a root cause.
4. Correlate IRQ, workqueue, block, networking and scheduler events using timestamps and stable identifiers.
5. Design low-overhead, bounded captures and quantify observer effect.
6. Diagnose audio period jitter, DSP mailbox delays and PCIe/NVMe completion stalls.
7. Turn a performance claim into a reproducible experiment with controls, percentiles and falsifiable hypotheses.

## 2. Why this matters; history and source archaeology

Linux tracing evolved from printk-style debugging and function tracing toward tracepoints, ftrace, perf events, BPF and structured subsystem instrumentation. The design goal is not merely more logs: it is a typed, low-overhead event stream that can be filtered, buffered, correlated and consumed by different tools.

The v7.4-rc6 tracing merge [530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d) contains maintainer-described fixes for tracing reader-lock IRQ safety, panic-time best-effort buffer dumping, RCU-safe event-filter freeing and eventfs descriptor lifetime. These are not cosmetic: instrumentation can itself deadlock, race with teardown or corrupt the evidence during a crash. The merge message explains why filter freeing must always pass through RCU reclamation and why the ring-buffer reader lock needs IRQ-safe handling.

**Documented rationale:** tracing is used in atomic, interrupt and panic contexts; its own synchronization/lifetime rules must work there.  
**Observed source behavior:** event filters are RCU-protected and trace buffers have reader-lock paths.  
**Engineering interpretation:** a tracing capture is trustworthy only when the instrumentation path is safe under the workload being diagnosed. Never enable every event indiscriminately on a timing-sensitive target.

## 3. Measurement model: decompose the latency

For a device-driven task, define a timeline:

- (t_0): device event / hardware completion (may not be directly observable).
- (t_1): IRQ entry.
- (t_2): threaded IRQ, NAPI or deferred worker begins.
- (t_3): completion is published and consumer task is woken.
- (t_4): task becomes runnable.
- (t_5): task is scheduled on CPU.
- (t_6): userspace consumes data or submits next work.

Then distinguish:

- **Device/IRQ service:** (t_2-t_1), only when both endpoints are instrumented.
- **Wake-to-run delay:** (t_5-t_4), scheduler tracepoints can estimate this.
- **On-CPU service:** intervals between switch-in and switch-out, excluding sleep/preemption.
- **End-to-end latency:** (t_6-t_0), requires a trustworthy device/userspace correlation point.

A scheduler trace cannot reveal an uninstrumented device completion timestamp. Do not label wake-to-run as “IRQ latency” or “driver latency”.

### Core tracepoints

Pinned to the v7.4-rc6 source:

- [include/trace/events/sched.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace/events/sched.h): `sched_waking`, `sched_wakeup`, `sched_wakeup_new`, `sched_switch`, migration events.
- [kernel/sched/core.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c): wakeup, enqueue, reschedule and context-switch paths.
- [kernel/sched/fair.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/fair.c): fair-class placement, balancing and selection.
- [kernel/trace/trace.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/trace.c): trace infrastructure.
- [kernel/trace/ring_buffer.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/ring_buffer.c): per-CPU ring-buffer implementation.
- [Documentation/trace/ftrace.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/ftrace.rst)
- [Documentation/trace/events.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/events.rst)
- [Documentation/accounting/psi.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/accounting/psi.rst)

## 4. Tool selection: use the least invasive instrument that answers the question

| Tool | Best question | Main limitation |
|---|---|---|
| `perf sched record/timehist` | Which tasks wait to run, and for how long? | Sampling/event availability and symbol/config dependencies |
| tracefs scheduler events | Exact wake/switch/migration sequence | Can generate high event volume |
| function/function_graph tracer | Which functions consume time? | Intrusiveness; recursion/overhead and symbol availability |
| `perf stat` | Did cycles, instructions, migrations or context switches change? | Aggregate counters do not explain causality |
| PSI | Is CPU/memory/I/O pressure stalling work? | System/cgroup aggregate, not a per-task timeline |
| `/proc/schedstat` | Are scheduling/balancing counters changing? | Versioned counters; not a latency histogram |
| BPF trace programs | Custom correlation and aggregation | Verifier, attach-point, map and overhead constraints |

Prefer tracepoints over function-graph tracing for first-pass scheduler diagnosis. Function tracing is a second-stage tool after a bounded hypothesis exists.

## 5. Lab A — discover tracefs safely

Run on a disposable Linux VM or target. These commands are read-only except that mounting tracefs changes the mount namespace/system mount table. Do not overwrite an existing tracing session.

```sh
mountpoint -q /sys/kernel/tracing || sudo mount -t tracefs tracefs /sys/kernel/tracing
T=/sys/kernel/tracing
cat $T/available_events | grep -E '^(sched|irq|workqueue|block):' | head -40
cat $T/trace_clock
cat $T/tracing_on
```

Expected: event names such as `sched:sched_switch` and `sched:sched_wakeup` if configured. Event availability depends on kernel configuration. If tracefs is already mounted elsewhere, locate it rather than mounting a second instance.

Inspect event schemas before filtering:

```sh
cat $T/events/sched/sched_wakeup/format
cat $T/events/sched/sched_switch/format
```

Do not assume field names or widths across kernel versions; the `format` file is the runtime contract.

## 6. Lab B — bounded scheduler capture

First save current settings and ensure no other engineer owns the trace instance. Prefer a private trace instance if supported by the target.

```sh
T=/sys/kernel/tracing
sudo sh -c 'echo 0 > "$1/tracing_on"; echo nop > "$1/current_tracer"; : > "$1/trace"' sh "$T"
sudo sh -c 'echo 1 > "$1/events/sched/sched_wakeup/enable"; echo 1 > "$1/events/sched/sched_switch/enable"; echo 1 > "$1/tracing_on"' sh "$T"
# Run a short, repeatable workload in another terminal.
sudo sh -c 'echo 0 > "$1/tracing_on"; cat "$1/trace" > /tmp/sched-trace.txt' sh "$T"
```

Expected: timestamped wakeup and switch records, if events are enabled and the workload generates them. The capture is not a benchmark; tracing changes timing. Disable only the events you enabled and restore previous settings. Never blindly write global tracing knobs on a shared production system.

For a private instance, inspect `instances/` and use its own `events`, `trace` and `tracing_on` files. Do not assume instance support on every kernel/configuration.

## 7. Lab C — perf scheduler timeline

```sh
perf version
sudo perf sched record -- sleep 5
sudo perf sched timehist
sudo perf sched latency
```

Expected: if perf is installed, permissions allow access and required tracepoints exist, timehist/latency reports show task scheduling intervals. Exact columns vary by perf version. If `perf sched record` fails, inspect `perf list`, kernel perf permissions, tracefs and perf/kernel version compatibility; do not substitute fabricated output.

For a controlled application, record only the workload:

```sh
sudo perf sched record -- ./your_reproducer --duration 5
sudo perf sched timehist
```

Use identical input, CPU affinity, power policy and warm-up for baseline and candidate runs.

## 8. Lab D — PSI and scheduler counters

```sh
cat /proc/pressure/cpu
cat /proc/pressure/memory
cat /proc/pressure/io
cat /proc/schedstat | head
cat /proc/stat
```

Take before/after snapshots around the same workload. PSI `some` means at least some tasks are stalled; `full` indicates all non-idle tasks in the measured scope are stalled (interpret the documented semantics for the kernel version). PSI is not a per-task profiler. Do not compare cumulative counters without taking deltas and accounting for system uptime/CPU count.

## 9. Correlating real driver pipelines

### Audio / DMIC / SoundWire

Instrument or identify: controller IRQ, DMA period completion, ALSA period callback, DSP mailbox completion, userspace wake/read. Correlate with scheduler wakeup/switch and workqueue events. Separate:
- hardware period arrival and DMA residue;
- IRQ delivery and threaded handler delay;
- period callback duration;
- consumer wake-to-run;
- userspace scheduling and copy/processing time.

A missing device timestamp prevents exact attribution of pre-IRQ latency. Do not infer an XRUN cause from a large scheduler wake-to-run interval alone.

### PCIe / NVMe

Correlate MSI-X IRQ, blk-mq completion, block request issue/complete, task wakeup and userspace completion. Capture effective IRQ affinity and queue mapping alongside trace data. A queue on CPU A with completion thread on CPU B may incur cross-CPU wakeups/cacheline transfer; this is a hypothesis to test, not a universal defect.

### DSP / firmware IPC

Correlate mailbox send, firmware acknowledgement, IRQ, workqueue dispatch, completion object and consumer wake. Add a sequence/generation identifier in driver tracepoints if existing events cannot distinguish stale completions after reset. Never log sensitive payloads or keys.

## 10. Correlation and clock discipline

Use a common trace clock for events in one trace instance. Cross-system timestamps (firmware logs, external analyzer, userspace wall clock) need explicit synchronization and uncertainty bounds. Do not subtract timestamps from unrelated clock domains without calibration.

Prefer stable correlation keys:
- PID/TID plus task start identity for task events (PID reuse exists);
- request/queue/tag for block I/O;
- IRQ number plus CPU and device instance;
- monotonically increasing request sequence/generation for driver/firmware;
- per-CPU event order where global order is not guaranteed.

Trace buffers are per-CPU; timestamp ordering does not eliminate cross-CPU causality ambiguity. Use explicit request IDs and synchronization edges.

## 11. Failure-first scenarios

1. **Wakeup without a nearby switch:** task may be preempted by higher priority work, affinity-constrained, throttled or runnable on another CPU. Inspect wake flags, target CPU, migration, priority and runqueue pressure.
2. **Long IRQ-to-userspace time:** split hard IRQ, threaded IRQ/NAPI/work, completion publication, scheduler delay and userspace work. Do not attribute all time to scheduler.
3. **Trace disappears during stress:** per-CPU buffer overwrite, tracing disabled, filters, CPU hotplug or instance teardown. Check lost-event counters and capture configuration.
4. **Tracing fixes the bug:** observer effect changes lock contention, cache behavior and scheduling. Reduce events, use sampling/counters, compare tracing-off and tracing-on baselines.
5. **Stale completion after device reset:** PID/timestamp correlation can falsely join old/new requests. Use request generation IDs; quiesce IRQ/work and prove DMA stopped before freeing request memory.
6. **BPF probe loses events:** map contention, ring-buffer reservation failure, verifier/attach mismatch or consumer backpressure. Count drops explicitly and bound data.
7. **CPU migration appears as latency:** distinguish task migration from device IRQ migration and NUMA page movement; inspect all three.

## 12. Concurrency, lifetime and error handling

- Tracepoint callbacks must obey the event's execution context; do not sleep in atomic contexts.
- BPF/perf consumers must handle event loss and map/ring-buffer capacity.
- Driver tracepoints must not dereference objects after teardown; publish identifiers or hold a valid reference for the event's lifetime.
- Do not call expensive formatting, allocate with sleeping GFP flags or take sleeping locks from IRQ paths.
- Remove/disable probes before freeing associated state; synchronize outstanding callbacks and work.
- Trace buffer overwrite is not a kernel failure but invalidates completeness assumptions.
- Permission failures, missing tracepoints, lockdown restrictions and perf paranoia are environment constraints, not evidence of zero events.

## 13. Non-obvious staff-level design challenges

### A. Instrumentation changes the system

Function-graph tracing every function can alter cache residency, IRQ-off time and lock contention. Compare trace-off, narrow tracepoint and detailed function trace. If the result changes materially, use lower-overhead counters or hardware trace.

### B. Cross-CPU causality is not a simple sorted list

A wakeup on one CPU and switch-in on another must be linked by task identity and event semantics. Clock synchronization and ring-buffer ordering matter. A sorted text dump alone does not establish a happens-before relation.

### C. Teardown and reset can invalidate correlation

After PCIe FLR or DSP restart, request IDs may be reused. Include a generation counter in driver tracepoints; reject completions from prior generations. This is an engineering proposal when the driver lacks such an identifier, not a claim that all upstream drivers implement it.

### D. Backpressure creates measurement bias

A BPF ring buffer or userspace trace consumer can drop events under load. Report lost samples and buffer pressure. A histogram built from incomplete tail events can falsely suggest a latency improvement.

## 14. Alternative investigation strategies

**Strategy 1 — tracepoint-first:** low overhead, stable semantic events, excellent for wake/switch and subsystem boundaries. Less detail inside a function.

**Strategy 2 — function/function_graph:** detailed call path and inclusive/exclusive function time. More overhead, recursion/filters complexity and greater observer effect.

**Strategy 3 — perf counters/sampling:** useful for cycles, instructions, cache misses and statistical profiles. Sampling can miss rare tail events and does not itself explain causal ordering.

**Strategy 4 — BPF custom aggregation:** targeted histograms and correlation IDs without retaining every event. Requires careful loss accounting, map sizing, verifier-compatible code and attach-point stability.

A maintainer may reject a new tracepoint if an existing event already exposes the semantic boundary, if the event adds unacceptable hot-path overhead, or if it exposes unstable/private implementation details. Prefer existing tracepoints and justify new instrumentation with a concrete consumer and measured cost.

## 15. Validation plan

1. Verify tracepoint availability and event format on the exact target kernel.
2. Run a deterministic userspace wake/sleep reproducer; compare expected wakeup-to-run intervals.
3. Capture a bounded workload with tracepoint-first and perf sched.
4. Compare trace-off/on latency and CPU overhead.
5. Force buffer pressure in a disposable VM; verify lost-event accounting.
6. If driver instrumentation is added, test reset/remove races, request-generation reuse and concurrent completion.
7. Use KUnit for pure correlation/state helpers; kselftest for tracefs/perf interface behavior; KCSAN/lockdep for concurrent teardown; KASAN for event-object lifetime.
8. For audio/NVMe hardware, validate p50/p95/p99/p99.9, XRUN/timeout counts, throughput, CPU utilization, IRQ distribution and energy under identical workload/power settings.

No test result is claimed by this lesson. Labs are instructions until executed on a named kernel/target.

## 16. Exercises

### Beginner
- Explain the difference between `sched_wakeup` and `sched_switch`.
- Find tracefs and inspect the format of both events.
- Explain why PSI cannot identify one slow task.

### Intermediate
- Derive wake-to-run latency for one TID and handle migration.
- Compare `perf sched timehist` with scheduler trace events.
- Design a bounded capture for an audio period callback.

### Advanced
- Add a request sequence/generation ID to a hypothetical DSP completion tracepoint; define lifetime and privacy rules.
- Distinguish queue service time from scheduler delay in an NVMe pipeline.
- Quantify tracing overhead and lost-event bias.

### Staff / maintainer
- Review a proposed tracepoint for hot-path overhead, semantics, ABI/tooling expectations and data sensitivity.
- Design a cross-CPU correlation protocol that survives reset, PID reuse and buffer loss.
- Produce a regression report that another engineer can reproduce without access to proprietary firmware internals.

## 17. Knowledge check

1. Why is wake-to-run not equivalent to IRQ latency?
2. Which tracepoint marks runnable transition and which marks context switch?
3. Why inspect event `format` files?
4. How can tracing perturb the result?
5. What evidence is required before claiming a scheduler regression?
6. Why do BPF ring-buffer drops invalidate naive tail-latency conclusions?
7. How would you correlate a DMA completion with a userspace read?
8. What must be synchronized before driver trace state is freed?

## 18. References

- [Linux v7.4-rc6 ftrace documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/ftrace.rst)
- [Linux v7.4-rc6 event tracing documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/events.rst)
- [Linux v7.4-rc6 perf documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation)
- [Linux v7.4-rc6 PSI documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/accounting/psi.rst)
- [Tracing merge 530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d)
- [Kernel trace event documentation](https://docs.kernel.org/trace/events.html)

**Completion criterion:** learner can produce a bounded, reproducible scheduler timeline, explicitly state what it cannot prove, and separate hardware service, IRQ/deferred processing, scheduler delay and userspace work.
