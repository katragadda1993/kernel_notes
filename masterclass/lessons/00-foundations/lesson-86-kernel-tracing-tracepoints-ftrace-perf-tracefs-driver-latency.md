# Lesson 86 — Kernel Tracing: Tracepoints, ftrace, perf, tracefs and Driver Latency

**Level:** Advanced / Staff engineer  
**Checkpoint:** 2026-12-09 06:16 IST  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 84–85. The six learning paths and driver lifecycle/capstone remain active.

> Evidence discipline: source behavior is tied to the pinned tree; rationale is attributed only to documentation or commit text; design recommendations are engineering interpretation. Labs are instructions, not claimed execution.

## Learning objectives

By the end, you can choose tracepoints, function tracing, function-graph tracing, perf sampling or BPF instrumentation; configure tracefs without clobbering another session; correlate scheduler, IRQ, DMA, PCIe, ALSA and firmware events; account for clock domains and lost records; and propose an upstream-quality tracepoint with a stable event contract.

## 1. Why this matters

“Audio pops”, “NVMe stalls” and “DMA is slow” are symptoms, not diagnoses. A transaction has multiple intervals: userspace submission, driver acceptance, descriptor publication, device completion, interrupt delivery, deferred completion, task wakeup and userspace scheduling. A timestamp without a defined event boundary, clock, correlation key and loss model can create false causality.

## 2. Architecture and data flow

    kernel event site / function / PMU
       |-- static tracepoint --> trace event subsystem
       |-- ftrace callback --> function/function-graph tracer
       |-- perf event --> per-CPU perf buffers
       |-- BPF attachment --> BPF program, maps or ring buffer
                         |
                 per-CPU buffers
                         |
          tracefs / perf / trace-cmd / libbpf
                         |
     correlate timestamp + CPU + stable request identity
                         |
             latency distribution and diagnosis

These mechanisms are related, not interchangeable.

- **Tracepoint:** explicit semantic event chosen by subsystem maintainers; usually the best starting point for stable meaning.
- **ftrace function tracer:** observes function entry; broad, but function names and call paths are implementation details.
- **Function graph:** observes entry/return nesting and duration; can be expensive on deep or high-frequency paths.
- **perf:** sampling and event collection; useful for CPU attribution and PMU data where supported, but sampling does not prove device completion time.
- **BPF fentry/kprobe:** programmable in-kernel filtering/aggregation; attach availability, verifier constraints and target lifetime matter.

No mechanism automatically creates transaction-level correlation across kernel, hardware and firmware.

## 3. History and source archaeology

Tracing evolved from function instrumentation toward common event tracing, tracefs controls, perf integration and BPF attachment. The pinned ftrace documentation describes dynamic ftrace call-site recording and runtime patching. Eligibility depends on compiler, architecture and configuration; notrace annotations, inlining and unavailable symbols can exclude functions.

Pinned source references:
- [ftrace documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/ftrace.rst)
- [event tracing documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/events.rst)
- [trace core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/trace.c)
- [ftrace implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/ftrace.c)
- [scheduler trace events](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace/events/sched.h)
- [IRQ trace events](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/trace/events/irq.h)
- [ftrace selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/ftrace)
- [perf documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation)

**Merged mainline:** Linus merged trace-v7.4-rc5 as [530b129](https://github.com/torvalds/linux/commit/530b129) on Dec 6, 2026; the perf urgent pull [7ec0451](https://github.com/torvalds/linux/commit/7ec0451) also entered the v7.4-rc6 history. These merge records prove integration, not that a particular API was newly introduced. Inspect the diffs before attributing behavioral changes.

**Observed source behavior:** eligible function call sites are recorded for dynamic ftrace and may be enabled/filtered at runtime. Trace events expose event formats and enable controls. Per-CPU buffering avoids serializing every producer through one global event queue.

**Engineering interpretation:** use semantic tracepoints for subsystem contracts; function tracing to discover unexpected call paths; perf sampling to locate CPU cost; BPF when in-kernel aggregation is justified. Do not build a production ABI around an incidental private function name.

## 4. Lab A — bounded tracefs experiment

Use a disposable VM/development host. Root privileges may be needed. Do not overwrite an existing tracing session.

    mount | grep -E 'tracefs|debugfs'
    sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
    cd /sys/kernel/tracing
    cat tracing_on
    cat current_tracer
    cat available_tracers
    cat available_events | head -40

If another service owns tracing, stop; do not change its state. Otherwise create a dedicated instance if supported:

    sudo mkdir instances/lesson86
    cd instances/lesson86
    cat available_events | grep -E 'sched/sched_switch|sched/sched_wakeup|irq/irq_handler_entry|irq/irq_handler_exit'

Enable only events listed on this kernel:

    sudo sh -c 'echo 0 > tracing_on'
    sudo sh -c 'echo nop > current_tracer'
    sudo sh -c 'echo 1 > events/sched/sched_wakeup/enable'
    sudo sh -c 'echo 1 > events/sched/sched_switch/enable'
    sudo sh -c 'echo 1 > tracing_on'
    sleep 2
    sudo sh -c 'echo 0 > tracing_on'
    sudo cat trace | head -80

Illustrative output shape (IDs and timestamps vary; this is not a test result):

    worker-123 [002] .... 123.456: sched_wakeup: comm=worker pid=456 ...
    worker-456 [002] .... 123.457: sched_switch: prev_comm=... next_comm=worker ...

Wakeup-to-switch is not automatically end-to-end application latency.

Restore and remove the instance:

    cd /sys/kernel/tracing/instances/lesson86
    sudo sh -c 'echo 0 > tracing_on'
    sudo sh -c 'echo 0 > events/sched/sched_wakeup/enable'
    sudo sh -c 'echo 0 > events/sched/sched_switch/enable'
    cd /sys/kernel/tracing
    sudo rmdir instances/lesson86

If cleanup fails, inspect state and resolve it manually; never blindly reset global tracer state.

## 5. Lab B — function tracing and perf

Check eligible symbols first:

    cd /sys/kernel/tracing
    cat available_filter_functions | grep -E 'dma|irq|snd|nvme' | head

Only on a disposable host, choose one known symbol from that list:

    echo function | sudo tee current_tracer
    echo target_function | sudo tee set_ftrace_filter
    echo 1 | sudo tee tracing_on
    sleep 1
    echo 0 | sudo tee tracing_on
    sudo cat trace
    echo nop | sudo tee current_tracer
    echo | sudo tee set_ftrace_filter

Replace target_function with an actual listed symbol. Function-graph adds return-path instrumentation and may perturb hot paths.

Perf example (event syntax and permissions vary):

    perf list | grep -E 'sched:sched_switch|irq:irq_handler_entry'
    sudo perf record -a -e sched:sched_switch -e sched:sched_wakeup -- sleep 3
    sudo perf script | head -60

Expected result is a perf data file and decoded records if the events and permissions are available. Do not infer hardware completion time from CPU samples.

## 6. Driver call-path walkthrough

For an audio DMA transaction, define explicit boundaries:
1. driver fills descriptor;
2. DMA ordering/synchronization completes;
3. driver rings device doorbell;
4. device completes and asserts interrupt;
5. IRQ handler acknowledges and checks status;
6. deferred/threaded completion updates stream state;
7. ALSA period notification wakes userspace.

Use a stable stream/queue identifier and monotonically increasing request sequence, not a raw kernel pointer. If firmware can reset, include a boot generation. If a queue slot is reused, include a generation/sequence so late completion cannot join a new request.

For PCIe/NVMe correlate queue ID + command ID + generation. For DSP/RPMsg correlate endpoint + request sequence + firmware generation. Timestamp proximity alone is not identity.

## 7. Measurement validity: clocks, buffers, overhead

- Trace timestamps use a selected trace clock. CPU migration and clock choice affect cross-CPU comparisons.
- Per-CPU buffers can lose records. Inspect per-CPU statistics/overrun indicators and report loss with every result.
- Buffer size trades memory for retention; it does not solve sustained producer overload.
- Formatting and userspace reads cost CPU. BPF aggregation can reduce export volume but moves work into kernel execution.
- PMU sampling frequency, skid, multiplexing and privilege filters affect interpretation.
- Device timestamps, firmware counters and host trace clocks may be separate domains. Calibrate or do not subtract them directly.

## 8. Failure-first scenarios

1. **Lost IRQ vs delayed scheduler:** trace device status/IRQ entry and scheduler wakeup separately. Verify coalescing, affinity and event loss before blaming scheduling.
2. **Buffer overflow:** high-rate DMA records disappear. Reduce event volume, aggregate, increase bounded buffers and retain loss counters. Missing trace record does not prove hardware silence.
3. **Runtime PM perturbation:** instrumentation changes residency or timing. Compare enabled/disabled runs and ensure debug callbacks do not retain PM references.
4. **CPU migration:** timestamps appear reversed across CPUs. Verify trace clock and correlate with sequence IDs plus scheduler events.
5. **Recursion:** tracing a function used by tracing/logging can recurse or deadlock. Avoid printk in hot callbacks and respect notrace/recursion protections.
6. **Firmware reset:** stale response arrives after restart. Include generation and trace mailbox send/receive plus reset boundaries.
7. **Hot-unplug:** a reader follows a stale device pointer. Export copied scalar identity, never dereferenceable pointers.

## 9. Design alternatives

| Mechanism | Strength | Cost / risk |
|---|---|---|
| Static tracepoint | Stable semantic meaning; low when disabled | Requires source change and upstream review |
| ftrace | Rapid call-path discovery | Function details less stable; can perturb |
| perf sampling | CPU attribution | Statistical; misses rare events |
| BPF aggregation | Flexible filtering/export | Verifier, attach compatibility and callback overhead |
| Driver counters | Cheap summary | No temporal causality |

Maintainers may reject a tracepoint that leaks unstable internal details or creates a permanent ABI burden. Put events at meaningful state transitions, document units and identity, keep payloads bounded, and avoid pointers.

## 10. Validation and observability

- KUnit: test event payload construction and sequence/generation rollover helpers.
- ftrace selftests: run tools/testing/selftests/ftrace on a matching build.
- perf: compare loss, sampling overhead and CPU cost with tracing off/on.
- Stress: stream start/stop, suspend/resume, CPU hotplug, PCIe reset and device removal.
- Fault injection: delayed IRQ, dropped firmware response, queue timeout and allocation failure.
- KASAN/KCSAN/lockdep: callback lifetime, races and lock ordering.
- Report p50/p99/p99.9/max, event loss, CPU overhead, memory footprint and workload. An average alone does not establish real-time behavior.

## 11. Common failure modes

- Enabling all function tracing on a production host.
- Forgetting to restore tracer/filter/event state.
- Treating wakeup-to-run as I/O end-to-end latency.
- Ignoring per-CPU overrun/lost-event counters.
- Joining records only by PID or queue slot.
- Subtracting firmware and host timestamps without calibration.
- Sleeping, allocating heavily or taking driver locks from IRQ-context callbacks.
- Using printk as structured tracing.

## 12. Exercises

**Beginner**
1. Explain tracepoint vs ftrace vs perf sampling.
2. Enable only sched_wakeup and sched_switch in a private instance.
3. Explain why a missing record may be buffer loss.

**Intermediate**
1. Build a wakeup-to-run histogram and state limitations.
2. Design a DMA submit/complete event schema.
3. Compare function-graph with a static driver tracepoint.

**Advanced / Staff**
1. Design a cross-CPU PCIe completion timeline with queue/command generations.
2. Diagnose p99 audio period delay without perturbing runtime PM.
3. Prove callback cleanup during remove/module unload.
4. Quantify observer overhead and event-loss bounds at peak IRQ rate.
5. Propose a minimal upstream tracepoint series and justify payload stability.

## References

All implementation links are pinned to commit 292ac9b693fa0ccb541abb54c60a8507507ce364:
- ftrace.rst; events.rst; kernel/trace/trace.c; kernel/trace/ftrace.c
- include/trace/events/sched.h; include/trace/events/irq.h
- tools/testing/selftests/ftrace; tools/perf/Documentation
- [trace-v7.4-rc5 merge](https://github.com/torvalds/linux/commit/530b129)
- [perf urgent merge](https://github.com/torvalds/linux/commit/7ec0451)

**Next:** Lesson 87 — practical tracing experiments, trace-cmd/perf/BPF comparison, tracepoint design and performance regression methodology.
