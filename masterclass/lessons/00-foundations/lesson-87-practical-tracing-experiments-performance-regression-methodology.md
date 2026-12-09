# Lesson 87 — Practical tracing experiments and performance regression methodology

**Level:** Advanced / staff engineer · **Study:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Predecessor:** [Lesson 86 — Kernel tracing architecture](lesson-86-kernel-tracing-tracepoints-ftrace-perf-tracefs-driver-latency.md)

> Labs below are reproducible instructions and expected output shapes. They were not executed in this run.

## 1. Learning objectives

- Design a falsifiable tracing hypothesis rather than collect events indiscriminately.
- Capture bounded tracefs/trace-cmd data and preserve clock, event format, CPU and loss metadata.
- Use perf to distinguish CPU cost from off-CPU delay.
- Compare tracepoints, function-graph tracing and BPF by semantics, overhead and compatibility.
- Correlate device, IRQ, deferred work, framework and userspace milestones without inventing causality.
- Build repeatable baselines and statistically defensible regression gates.
- Diagnose audio/DSP and PCIe/NVMe latency while respecting reset generations, DMA ownership and runtime PM.

## 2. Engineering motivation and history

Tracing evolved from printk and ad hoc probes toward structured trace events, ftrace, perf and programmable BPF observation. These tools are complementary, not interchangeable:

- **Tracepoint:** deliberately placed semantic event with a defined payload.
- **ftrace:** observes eligible function call sites and can expose call paths; names and call structure are implementation-sensitive.
- **perf:** samples execution or counts PMU/software events; sampling is statistical, not a complete event log.
- **BPF:** filters and aggregates near the source, but adds verifier, attachment, map and lifetime constraints.
- **trace-cmd:** orchestrates tracefs/ftrace capture and reporting; it does not strengthen event semantics.

Documented source behavior: trace events expose format metadata in tracefs; ftrace supports configured function/event tracing; perf records sampled or counted events. Engineering interpretation: choose the narrowest mechanism that can falsify the hypothesis. A larger trace is not automatically better evidence.

## 3. Experiment contract: hypothesis before instrumentation

Create a manifest for every run:

| Field | Required content |
|---|---|
| Question | One falsifiable statement |
| Workload | Exact command, duration, input, concurrency |
| Platform | CPU, architecture, kernel build/config, firmware/device revision |
| State | Governor, thermal starting condition, PM state, IRQ affinity |
| Events | Exact event names and runtime formats |
| Clock | Selected trace clock and cross-domain limitations |
| Buffers | Per-CPU size, overwrite policy, loss counters |
| Repetitions | Warmups, measured runs, stopping rule |
| Metrics | p50/p95/p99/p99.9, max, throughput, failures |
| Observer | Disabled, attached-idle, recording overhead |
| Cleanup | Restore settings and remove only owned resources |

Example hypothesis: “The p99 DMIC period delivery delay is caused by scheduler runnable-to-running latency, not DMA completion or firmware response.” This is falsified if DMA completion-to-IRQ or DSP response already consumes the delay. Do not collapse every stage into “interrupt latency.”

## 4. End-to-end timeline and correlation keys

Record distinct milestones: request/period submit; DMA descriptor ownership handoff and doorbell; hardware completion; IRQ entry/ack; threaded IRQ/work completion; framework notification; task runnable; switch-in; userspace consumption.

Each record should carry stable device-instance ID, queue/stream ID, request sequence and reset/firmware generation. Do not use kernel pointers, IOVAs or DMA addresses as durable identifiers. Consider sequence wrap and object reuse.

For cross-CPU records preserve CPU ID and monotonic trace clock. Timestamp sorting does not prove causality: use explicit IDs and state transitions. Firmware timestamps require documented clock conversion or a correlation handshake; subtracting unrelated clocks is invalid.

## 5. Tool selection and trade-offs

| Mechanism | Strong use | Weakness |
|---|---|---|
| Tracepoint + trace-cmd | Semantic event timeline | Buffer volume, event loss, availability varies |
| Function-graph ftrace | Discover expensive call paths | High overhead, recursion/filtering, implementation churn |
| perf sampling | Attribute CPU cycles/instructions/cache behavior | Statistical; PMU availability/multiplexing |
| BPF tracepoint/fentry | In-kernel filtering and histograms | Verifier/attach compatibility, map pressure, lifecycle |
| Application timestamps | End-user latency | Cannot isolate kernel/device stages alone |

Prefer semantic tracepoints for durable instrumentation. Use function graph briefly to discover a path, then narrow capture. Use perf to explain CPU consumption, not exact event order. Use BPF only when aggregation justifies its compatibility and lifecycle costs.

## 6. Runnable lab A — inventory tracefs

    uname -a
    mount | grep -E 'tracefs|debugfs' || true
    sudo mount -t tracefs nodev /sys/kernel/tracing 2>/dev/null || true
    T=/sys/kernel/tracing
    test -r "$T/available_events" && head -40 "$T/available_events"
    grep -E 'sched:sched_(wakeup|switch)|irq:irq_handler_(entry|exit)' "$T/available_events"
    cat "$T/trace_clock"

Expected output shape (config-dependent):

    sched:sched_wakeup
    sched:sched_switch
    irq:irq_handler_entry
    irq:irq_handler_exit
    [local] global counter ...

If tracefs is unavailable or access denied, record that limitation. Do not silently substitute another clock or event set.

## 7. Runnable lab B — bounded trace-cmd capture

Install trace-cmd using the target distribution package manager. Inspect exact event names first.

    trace-cmd list -e | grep -E 'sched:sched_(wakeup|switch)|irq:irq_handler'
    sudo trace-cmd record -o sched.dat -e sched:sched_wakeup -e sched:sched_switch -- sleep 5
    trace-cmd report sched.dat | head -80

Expected output shape:

    CPU  TIME       TASK/PID   EVENT
    ...  ...        workload   sched_wakeup: comm=...
    ...  ...        workload   sched_switch: prev_comm=... next_comm=...

This is a tool smoke test, not a latency benchmark. Use a workload with known request IDs for request-level correlation. Preserve raw data, manifest and loss/overrun report.

## 8. Runnable lab C — scheduler latency parser

Pair a wakeup with the corresponding switch-in. A production parser must handle PID reuse, multiple wakeups, migration, wakeup variants, task exit, trace loss and clock semantics.

Pseudocode:

    pending = {}  # key: (pid, task_generation)
    for event in ordered_events:
        if event.type == "sched_wakeup":
            pending[key(event)] = event.timestamp
        elif event.type == "sched_switch" and event.next_pid in pending:
            latency = event.timestamp - pending.pop(key_for(event.next_pid))
            histogram.add(latency)

Expected output shape:

    samples=10000 lost=0
    runnable_to_running_us p50=... p95=... p99=... p99.9=...

This is deliberately simplified pseudocode, not a production parser. PID alone is not a unique lifetime key; wakeups can be coalesced or superseded. Validate with synthetic streams containing PID reuse, migration, duplicate wakeups and missing records.

## 9. Runnable lab D — perf CPU attribution

    perf list | head -80
    sudo perf record -o perf.data -g -- sleep 10
    sudo perf report --stdio --sort comm,dso,symbol | head -80

Expected output: sampled overhead attributed to command, DSO and symbol. Sleep is only a tool smoke test and should show little application CPU work. Replace it with a controlled workload for useful analysis.

For PMU experiments check event availability, privilege restrictions, multiplexing (time_enabled/time_running), CPU model and frequency. Do not compare raw counts from different PMU configurations as equivalent.

## 10. Runnable lab E — controlled benchmark

Use at least five warmups and twenty measured runs for an initial exploratory comparison; increase repetitions based on variance and tail confidence. Randomize A/B order to reduce thermal/time drift.

    for i in $(seq 1 5); do ./workload --warmup; done
    for i in $(seq 1 20); do ./workload --json --run "$i" >> baseline.jsonl; done

Expected output: one machine-readable record per run with workload version, platform manifest, throughput, latency distribution, error count and observer mode. The options shown are workload-specific, not universal Linux options.

Compare distributions, not just averages. Bootstrap confidence intervals or another justified method are needed for p99 differences; twenty samples are usually insufficient to estimate p99 robustly. Predeclare threshold and minimum practical effect.

## 11. Failure-first scenarios

### Missing completion event
Possible causes: event not enabled, wrong event name, trace overrun, wrong CPU/instance, device did not complete, or correlation-key mismatch. Check format, per-CPU loss, queue ownership/device status and independent IRQ counters. Absence in trace is not proof of absent hardware activity.

### Function-graph tracing removes the glitch
That is observer effect, not proof of a fix. It may alter timing, cache behavior, frequency residency or lock contention. Compare no-observer, tracepoint-only, ftrace and hardware-side evidence where available.

### Audio XRUN coincides with scheduler delay
Separate DMA completion, IRQ/threaded handler, ALSA callback, wakeup and consumer switch-in. Check PCM pointer/residue, period sequence and DSP mailbox response. A delayed userspace reader is not automatically a DMA underrun.

### PCIe completion disappears during reset
Include reset generation in request IDs. Distinguish intentional abort from stale completion, lost interrupt and dropped trace record. Validate AER/DPC state, queue drain, IRQ synchronization and removal order.

### Runtime-PM residency collapses
Instrumentation may keep CPUs/devices active, increase wakeups or extend a critical section. Measure PM counters and energy independently; timestamps alone do not establish a power regression.

## 12. Non-obvious engineering challenges

1. **Cross-CPU causal joins:** trace clocks and per-CPU buffers can mislead; request identity and explicit transitions are required.
2. **Observer-induced tail changes:** overhead is workload-dependent and can disproportionately affect p99/p99.9 while averages appear unchanged.
3. **Reset and identifier reuse:** request slots, PIDs and queue IDs recycle; generation-aware keys prevent false joins across teardown/reinitialization.

Also consider IRQ affinity changes, CPU hotplug, NAPI/workqueue migration, firmware clock drift, event backpressure, BPF map exhaustion and teardown while readers are active.

## 13. Debugging workflow

1. Reproduce with observer disabled; record failure rate and environment.
2. Add the narrowest semantic tracepoint set.
3. Verify formats, timestamps and loss counters before interpretation.
4. Correlate submit/complete/IRQ/deferred/framework/task stages.
5. Use perf to identify CPU cost after locating the delayed stage.
6. Add function graph only to a narrow function set if call-path detail is needed.
7. Compare instrumentation modes and quantify overhead.
8. Repeat under reset, hotplug, PM transitions and queue pressure.
9. Preserve raw traces, parser version, manifest and workload revision.
10. Propose a fix only after evidence distinguishes root cause from symptom.

## 14. Error handling and cleanup

- Save original trace clock, tracer, event enables, filters, buffer sizes and tracing state before changing them.
- Prefer a dedicated tracefs instance; do not overwrite another engineer's global session.
- Stop capture before deleting an instance or unloading an instrumented module.
- Ensure scripts trap signals and clean only resources they created.
- Treat partial trace files as incomplete, not zero-latency data.
- Bound map sizes, ring-buffer traffic, log volume and parser memory.
- Observer failure must never block IRQ, DMA completion, ALSA period delivery, block completion or driver remove.

## 15. Validation strategy

**KUnit:** histogram bucket boundaries, percentile math, generation matching, parser transitions and overflow handling.

**kselftest/integration:** tracefs instance create/destroy, privilege denial, interrupted capture, CPU hotplug and parser handling of lost/malformed events.

**Sanitizers/concurrency:** KASAN/KCSAN/lockdep on instrumented code; stress module unload, device reset/remove, CPU hotplug and BPF link detach.

**Fault injection:** shrink buffers, throttle consumers, force observer allocation failures, drop synthetic events, reuse IDs and interrupt capture. Verify explicit loss and safe cleanup.

**Performance:** compare disabled, attached-idle and full capture; report CPU overhead, memory, wakeups, energy, throughput, latency percentiles and loss.

These are validation plans, not claimed test results.

## 16. Exercises

**Beginner:** inventory scheduler/IRQ events; capture five seconds of wakeup/switch events; explain why missing trace events do not prove no device completion.

**Intermediate:** implement a parser with task lifetime keys and loss handling; compare tracepoint and function graph; create a repeatable benchmark manifest.

**Advanced/staff:** design a SoundWire/DMIC/DSP timeline with request sequence and firmware generation; design PCIe/NVMe correlation across MSI-X, blk-mq, reset and task wake; propose a CI regression gate controlling thermal drift, PM state, CPU placement, trace loss and observer overhead. State what evidence would disprove a scheduler-caused XRUN.

## 17. Pinned source references and archaeology

All implementation links are pinned to commit 292ac9b693fa0ccb541abb54c60a8507507ce364:

- [Documentation/trace](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace)
- [kernel/trace](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace)
- [include/trace](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace)
- [trace event headers](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace/events)
- [tools/perf](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf)
- [ftrace selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/ftrace)
- [trace events documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/events.rst)
- [ftrace documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/ftrace.rst)
- [perf documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation)

**Archaeology boundary:** these links support documented mechanisms and source organization. No fresh local git blame/full merge-graph investigation is claimed. Maintainer rationale is attributed only when supported by commit or documentation evidence.

## 18. Completion criteria

- [ ] Hypothesis and manifest retained with raw data.
- [ ] Event formats, clock and loss counters preserved.
- [ ] Instrumentation-disabled baseline collected.
- [ ] At least two instrumentation modes compared.
- [ ] Correlation keys survive PID/request reuse and reset.
- [ ] p50/p95/p99 and sample counts reported; p99 confidence justified.
- [ ] Cleanup and failure handling tested.
- [ ] No hardware causality claim without independent evidence.

**Execution status:** labs are instructions only. No kernel build, trace-cmd capture, perf recording, BPF program, KUnit, kselftest, sanitizer, benchmark, power measurement or physical hardware test was executed for this lesson.
