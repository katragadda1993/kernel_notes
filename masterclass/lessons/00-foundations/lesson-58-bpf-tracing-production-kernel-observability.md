# Lesson 58 — BPF Tracing and Production Kernel Observability

**Level:** Intermediate → Staff  
**Estimated study:** 100–130 minutes  
**Pinned source baseline:** Linux v7.4-rc6, `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Status:** Source-guided lesson. Commands are reproducible instructions; no execution is claimed.

## Learning objectives

1. Select tracepoints, fentry/fexit, kprobes/kretprobes and raw tracepoints based on semantic stability and overhead.
2. Trace attachment from libbpf/BPF link APIs to kernel tracing infrastructure.
3. Choose ring-buffer events, perf events, per-CPU maps or aggregate counters with explicit loss and ordering semantics.
4. Correlate scheduler, IRQ/NAPI, block, DMA-facing driver and audio events without confusing timestamps or causal order.
5. Measure instrumentation overhead and identify observer effects.
6. Deploy, replace, detach and roll back probes without leaking links, FDs, pinned objects or stale map schemas.
7. Diagnose missing events, recursion, symbol changes, verifier rejection, buffer pressure and teardown races.

## Why this matters

Kernel debugging often has a visibility gap: userspace sees a late completion, while the cause may be an IRQ delay, NAPI backlog, workqueue stall, runtime-PM transition, DMA completion delay, firmware response or lock contention. A single log line rarely establishes causality.

Tracing evolved from static tracepoints and ftrace function tracing toward programmable BPF attachment and structured event transport. The design trade-off is deliberate: tracepoints provide named semantic events; dynamic probes can observe implementation details but are more sensitive to code movement, inlining and compiler changes.

**Documented fact:** tracepoints are explicit instrumentation sites with defined event fields.  
**Observed source behavior:** BPF tracing programs attach through type- and attach-specific kernel paths; BTF enables typed attachment where supported.  
**Engineering interpretation:** prefer a tracepoint for a stable subsystem event, fentry/fexit for typed function-boundary investigation, and kprobe only when no suitable semantic hook exists. This is a recommendation, not a kernel ABI guarantee.

## Architecture and event flow

```text
kernel event / function entry / exit
             |
   tracepoint / ftrace / kprobe
             |
      BPF tracing program
             |
  filter + timestamp + correlation IDs
             |
 per-CPU map / ringbuf / perf event
             |
       userspace consumer
             |
 timeline + loss/overhead accounting
```

The probe's execution context constrains what it may do: helpers and memory access depend on program type, sleepability and kernel configuration. A tracing program is not automatically allowed to sleep or perform arbitrary allocation.

## Choosing an attachment mechanism

| Mechanism | Strength | Risk / limitation |
|---|---|---|
| Static tracepoint | Named semantic event; trace format discoverable | Event fields and availability vary by kernel/config |
| fentry/fexit | Typed function boundary; generally lower overhead than breakpoint-style probes | BTF/function availability; implementation boundary can change |
| kprobe/kretprobe | Broad dynamic reach | Symbol/inlining/blacklist sensitivity; missed instances and higher perturbation possible |
| raw tracepoint | Lower-level arguments and less event-format mediation | More kernel-internal coupling; argument interpretation must be verified |
| perf event | Sampling and hardware/software counters | Sampling loss, PMU constraints and multiplexing |

Do not claim one mechanism is universally fastest. Measure the target kernel, architecture, attach mode, event rate and workload.

## Source map — pinned to v7.4-rc6

- [Documentation/trace/tracepoints.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/tracepoints.rst)
- [Documentation/trace/ftrace.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/ftrace.rst)
- [Documentation/bpf/libbpf](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)
- [kernel/trace/bpf_trace.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/bpf_trace.c)
- [kernel/trace/trace_events.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/trace_events.c)
- [kernel/trace/ftrace.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/ftrace.c)
- [kernel/bpf/ringbuf.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/ringbuf.c)
- [samples/bpf](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/samples/bpf)
- [tools/testing/selftests/bpf](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)

## API and call-path walkthrough

### Tracepoint

1. Inspect available events under `/sys/kernel/tracing/events` (or mounted tracefs).
2. Read the event's `format` file; never assume field offsets or names from another kernel.
3. Enable the event using tracefs, perf or a BPF tracepoint program.
4. The tracepoint callsite invokes registered probes. A BPF program receives the event context defined by that tracepoint.
5. Filter early, emit only fields needed for the question, and count failed event reservations.

### fentry/fexit

1. Build/load a tracing program with an attach target supported by the running kernel and its BTF.
2. libbpf resolves target BTF/function metadata and creates the link.
3. fentry runs at function entry; fexit runs on return and can inspect arguments/return value subject to program type and kernel support.
4. Use typed context where available; do not assume a static function is a stable contract.
5. Keep the BPF link alive intentionally; close/unpin it during rollback.

### kprobe/kretprobe

Dynamic probes instrument a symbol/instruction boundary. Verify the exact symbol in the target build (including compiler/LTO/inlining effects). A kretprobe may have finite instance capacity; missed return instances are a correctness/observability issue, not merely a cosmetic counter.

### Ring buffer versus perf buffer

- BPF ring buffer supports shared multi-producer event transport and preserves a single reservation order across producers, but consumers can fall behind and reservations can fail.
- Perf-event arrays are per-CPU transport channels with per-CPU ordering and CPU-local capacity behavior.
- Per-CPU maps are often better for high-rate aggregates; they avoid per-event payload transport but userspace snapshots are not globally atomic.
- A global shared map may create cacheline contention. A ring buffer may preserve richer detail at higher memory and CPU cost.

Count lost events explicitly. “No event observed” is not proof that the event did not happen.

## Practical lab A — tracefs inventory

```bash
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
T=/sys/kernel/tracing
test -d "$T/events" && find "$T/events" -maxdepth 2 -name format | head
grep -E '^(name|ID|format):' "$T/events/sched/sched_switch/format" 2>/dev/null
cat "$T/available_tracers" 2>/dev/null
cat "$T/available_filter_functions" 2>/dev/null | head
```

Expected: trace event format metadata and available tracer/function inventories if the running kernel enables them. Missing files can indicate config, permissions or mount differences; do not treat that as a kernel defect.

## Practical lab B — bounded function/event tracing

Use bpftrace only if installed and permitted. First inspect the tracepoint format and available probes:

```bash
sudo bpftrace -l 'tracepoint:sched:sched_switch'
sudo bpftrace -lv 'tracepoint:sched:sched_switch'
sudo bpftrace -l 'kprobe:try_to_wake_up'
```

A short-lived observation (validate field names against local metadata):

```bash
sudo bpftrace -e 'tracepoint:sched:sched_switch { @[comm] = count(); }'
```

Stop with Ctrl-C. Expected: a per-command count map. This is an aggregate, not a causal latency trace. Do not run indefinitely on a production target.

## Practical lab C — correlate audio and networking

On a disposable test host, collect a bounded trace window for:
- `sched:sched_switch` and `sched:sched_wakeup`
- relevant IRQ/softirq events
- `net:netif_receive_skb` or available NAPI events
- block request issue/complete events
- ALSA PCM/XRUN tracepoints if present in the target build
- driver-specific tracepoints or narrowly scoped fentry probes

Record the kernel build ID, config, CPU topology, trace clock, event filters, buffer size, workload and dropped-event counters. Correlate using monotonic timestamps and stable request/stream identifiers where available. Do not infer a DMA completion from a software function return unless the driver contract proves it.

## Failure-first investigations

1. **Events disappear under load:** inspect ring/perf lost counters, reservation failures, per-CPU buffer overruns, consumer scheduling and filter cost. Increase buffer capacity only after estimating memory and latency impact.
2. **Tracing changes the bug:** compare no-probe, low-rate tracepoint and detailed function-probe runs. Measure cycles, p99 and event rate; sampling or aggregate counters may be more appropriate.
3. **fentry attach fails after kernel update:** inspect target BTF, function existence, BTF ID, module BTF and attach support. CO-RE field relocation does not guarantee function/attach compatibility.
4. **Unload hangs or UAF occurs:** audit BPF link/FD/pin lifetime, perf event references, userspace readers and map references. Detach does not imply all in-flight callbacks or consumers are already quiescent.
5. **kretprobe misses returns:** inspect maxactive/instance pressure, recursion and target execution rate. A missing return event can bias latency distributions.
6. **Audio XRUN coincides with network burst:** correlate scheduler wake-to-run, IRQ/NAPI CPU placement, workqueue delays, memory pressure and PCM period deadline. Avoid concluding “network caused it” from timestamp overlap alone.

## Concurrency, lifetime and error handling

- Tracepoint registration/unregistration has synchronization requirements; use supported APIs and let the tracing framework manage probe lifetime.
- BPF links, program FDs, map FDs, pinned objects and userspace consumers are separate references.
- A ring-buffer record is not a durable log. The consumer must handle loss, process restart and schema versioning.
- Per-CPU data avoids some contention but migration/preemption and snapshot semantics must be understood for the chosen map/API.
- Probe callbacks must obey context restrictions; avoid sleeping, unbounded loops, expensive string formatting and high-cardinality map keys.
- Teardown order: stop new attachment/production, detach or disable the probe, drain/stop consumer, release links/FDs/pins deliberately, then remove versioned maps only when no consumer depends on them.
- Handle partial load/attach failure with reverse-order cleanup. Keep the last known-good program available for rollback.

## Observability design: two viable architectures

**A. Detailed event stream:** tracepoint/fentry → ring buffer → userspace timeline. High diagnostic fidelity and cross-event correlation, but higher event bandwidth, memory pressure and observer effect.

**B. In-kernel aggregation:** per-CPU histograms/counters → periodic userspace snapshots. Lower overhead and bounded output, but less forensic detail and weaker cross-CPU ordering.

A practical system uses a staged strategy: aggregate by default, enable narrow event streams during a bounded incident window, and expose lost-event and instrumentation-cost counters.

## Debugging and validation plan

- `trace-cmd list -e`, `perf list`, `bpftool feature probe`, `bpftool prog show`, `bpftool link show`, `bpftool map show`.
- BPF verifier logs and libbpf debug output for load/attach failures.
- Compare no instrumentation, tracepoint-only, fentry and kprobe runs.
- Stress attach/detach while generating events; test consumer pause, process crash and map capacity exhaustion.
- Run relevant `tools/testing/selftests/bpf` and tracing tests on a disposable kernel.
- Use KASAN/KCSAN/lockdep where the probe lifecycle or target driver is under development; test PREEMPT_RT and multiple architectures where relevant.
- Fault-inject consumer stalls and buffer pressure; never fabricate loss-free results.

## Exercises

**Beginner:** inspect tracefs and explain one scheduler event's format and context.

**Intermediate:** write a tracepoint program that aggregates wake-to-run latency by CPU; document migration and timestamp limitations.

**Advanced:** design a bounded incident recorder correlating IRQ/NAPI, block completion and ALSA XRUN events. Compare ringbuf and per-CPU histogram designs and quantify observer effect.

**Staff design review:** a probe on a hot audio callback emits one event per period while a network burst emits tens of thousands per second. Propose adaptive sampling/aggregation, loss accounting, schema versioning, secure access and rollback. State what evidence would falsify the design.

## Knowledge check

1. Why is a tracepoint generally preferable to a kprobe when a suitable semantic event exists?
2. What does BTF add to fentry attachment, and what does it not guarantee?
3. Why can a ring buffer lose events even when the BPF program is verifier-safe?
4. Why are per-CPU counters not a globally atomic snapshot?
5. How can tracing itself change an audio deadline or network p99?
6. Why does closing a userspace FD not necessarily prove all references to a pinned object are gone?

## References

- [Linux tracing documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace)
- [BPF documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)
- [BPF selftests, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [libbpf API documentation](https://github.com/libbpf/libbpf)
- [bpftrace documentation](https://bpftrace.org/docs/)
- [Kernel tracing overview](https://docs.kernel.org/trace/index.html)

## Validation status

This lesson's labs are instructions only. No build, tracefs capture, bpftrace run, BPF load/attach, perf benchmark, BPF selftest, KUnit, KASAN/KCSAN or physical audio/NIC/DMA experiment was executed for this lesson.
