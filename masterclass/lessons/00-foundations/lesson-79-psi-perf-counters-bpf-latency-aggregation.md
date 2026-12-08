# Lesson 79 — PSI, perf Counters and BPF-Based Latency Aggregation

**Level:** Advanced → staff | **Suggested time:** 150–180 minutes  
**Baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)

## Learning objectives

By the end, you should be able to:
- Explain PSI some/full stall accounting and its scope limitations.
- Select PMU events only after checking CPU support, permissions and multiplexing.
- Build bounded latency histograms with BPF maps or ring buffers and account for loss.
- Correlate scheduler, IRQ, block and driver events without inventing causality.
- Design experiments that separate CPU saturation, memory pressure, I/O stalls and device/firmware latency.

## Why this matters

Lesson 78 established the event timeline. This lesson turns large event streams into useful evidence. Averages hide tail behavior; a p99 can be biased if the slowest samples are dropped. PSI summarizes time lost to resource pressure, perf samples hardware/software events, and BPF can aggregate selected semantic intervals. None is a universal root-cause detector.

Historically, PSI was introduced to quantify resource contention as stalled time rather than only utilization. The kernel documentation defines CPU, memory and I/O pressure interfaces and their trigger semantics. Hardware PMUs predate PSI and expose model-specific counters; portable tools must discover rather than assume event availability.

## Architecture and data flow

```text
workload / device
   |                         PSI accounting
   +--> runnable / reclaim / I/O stall --------------------+
   |                                                       |
   +--> tracepoints / PMU samples --> perf                  |
   |                                                       v
   +--> selected tracepoint --> BPF filter/key --> bounded map histogram
                                             \--> ring buffer (optional detail)
                                                        |
                                      counts + drops + configuration
                                                        |
                                      p50/p95/p99 + causal timeline
```

### Three different measurements

1. **PSI:** aggregate time tasks are stalled on a resource at a chosen scope. It is not a per-request timeline.
2. **PMU/perf:** sampled or counted events such as cycles, instructions, cache misses and context switches. Event meaning and availability vary by architecture and PMU.
3. **BPF aggregation:** application-defined intervals and keys. Correctness depends on attach point, key lifetime, map capacity, concurrency and event loss.

Never infer “memory bottleneck” from cache-miss count alone. A miss may be satisfied by another cache, and a high miss count may coexist with adequate memory-level parallelism.

## Source and API walkthrough

Pinned references:
- [PSI documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/accounting/psi.rst)
- [PSI implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/psi.c)
- [perf documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation)
- [BPF map documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/maps.rst)
- [BPF ring buffer documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst)
- [BPF tracing documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)

### PSI

Inspect `/proc/pressure/{cpu,memory,io}` and cgroup v2 `memory.pressure`, `cpu.pressure`, `io.pressure` where mounted. The `some` line represents time in which at least some tasks are stalled; `full` represents periods where all non-idle tasks in the scope are stalled. Read the documentation for exact accounting and kernel/configuration caveats.

PSI trigger file descriptors use a threshold/window request and poll notification. Treat trigger setup as a resource: close descriptors, handle write errors and avoid assuming a trigger proves which device caused pressure.

### perf

Start with `perf list`; inspect `perf stat` output for enabled/running time and multiplexing. Generic names are abstractions, not guaranteed identical microarchitectural events. Permissions may be controlled by `perf_event_paranoid`, capabilities and lockdown policy. Sampling has skid/period effects and overhead.

### BPF aggregation

A histogram map is often preferable to emitting every event. Per-CPU maps reduce contention but require aggregation and memory; shared maps simplify reads but can contend. A ring buffer preserves selected records but introduces producer backpressure/loss policy and consumer scheduling dependence. BPF verifier constraints, attach-point stability and kernel BTF/configuration must be checked.

For a duration histogram, choose explicit buckets (for example logarithmic microsecond ranges), saturating counters and a bounded key set. Include a generation/request key when identifiers can be reused after reset. Do not retain raw kernel pointers as long-lived identities.

## Labs (commands and expected observations; not executed here)

### Lab A — PSI before/after controlled workload

```sh
cat /proc/pressure/cpu
cat /proc/pressure/memory
cat /proc/pressure/io
# In another terminal, run a controlled CPU or memory workload.
sleep 10
cat /proc/pressure/cpu
```

Expected: totals/cumulative windows change only if corresponding stalls are accounted. CPU utilization alone need not imply CPU PSI full pressure. Do not run memory stress on a production machine.

### Lab B — discover and validate PMU events

```sh
perf list | less
perf stat -e task-clock,context-switches,cpu-migrations,page-faults -- sleep 5
```

Expected: perf reports counts and elapsed time if events are permitted. Some events may be unsupported or denied. Record kernel, CPU model, command, permissions and enabled/running time with results.

### Lab C — compare sampling and aggregate counters

```sh
perf stat -r 5 -e cycles,instructions,cache-misses -- ./workload
perf record -g -- ./workload
perf report
```

Expected: repeated measurements vary; cache-misses and IPC are workload/platform dependent. Sampling overhead and frequency scaling must be considered. Do not compare across different thermal states or CPUs as if they were identical.

### Lab D — BPF histogram design review

Implement on a disposable test kernel using libbpf/bpftool or the repository's available BPF skeleton workflow:
1. Attach to a stable, semantically appropriate tracepoint.
2. Capture timestamp and a bounded key (e.g. task identity plus request generation).
3. Store start/end state with explicit timeout/cleanup.
4. Update a logarithmic histogram in a map.
5. Export total observations, maximum bucket, map update failures and ring-buffer reserve failures.
6. Compare with independent trace/perf data.

No BPF source is claimed to have been compiled or run in this lesson. Pin toolchain, kernel BTF, config and attach-point schema before treating a lab as reproducible.

## Failure-first engineering scenarios

1. **PSI says I/O pressure, but NVMe is fast:** stalls may be elsewhere in the block/filesystem path, on another device, or due to queueing. Trace issue-to-complete and application wait separately.
2. **p99 improves while ring-buffer drops rise:** missing slow records create selection bias. The result is invalid until loss is bounded and independently checked.
3. **BPF key leaks after device reset:** request IDs are reused; add generation and bounded cleanup. A stale completion must not close a new request's interval.
4. **PMU counts change after CPU migration:** task-scoped versus CPU-scoped event semantics differ; multiplexing and migration must be recorded.
5. **Audio XRUN occurs with low CPU PSI:** investigate DMA period cadence, IRQ delivery, codec/NoC contention and DSP mailbox latency; low PSI does not clear hardware.
6. **Histogram map fills under burst:** bound keys, define eviction/overflow behavior and expose failed updates rather than silently dropping samples.
7. **Tracing perturbs the workload:** reduce event volume, aggregate in kernel, sample, and quantify overhead against an uninstrumented baseline.

## Concurrency, lifetime and error handling

- BPF map updates may be concurrent; choose per-CPU or atomic aggregation deliberately.
- Request state must be removed on completion, timeout, reset, cancellation and device removal. Use generation IDs to prevent ABA-style reuse.
- Do not dereference driver objects from a BPF program; correlate using stable trace fields and bounded IDs.
- Ring-buffer reserve can fail; count failures. Consumer lag is not proof of producer loss unless the mechanism reports it.
- Perf events can be multiplexed, throttled or denied. Preserve metadata and report those conditions.
- PSI trigger FDs and perf FDs need explicit close paths; cgroup removal and task exit alter scope/lifetime.

## Design trade-offs

| Design | Strength | Cost/risk |
|---|---|---|
| Emit every event to ring buffer | Rich forensic detail | High bandwidth, consumer lag, drops |
| Aggregate in BPF maps | Low output volume, histograms | Less detail, map contention/capacity |
| Per-CPU maps | Low contention | Memory and merge complexity |
| Shared map | Simple aggregation | Contention and atomic update cost |
| perf sampling | Statistical call stacks | Sampling bias, skid and overhead |
| Tracepoint timeline | Semantic ordering | High event volume; correlation still needed |

A maintainer may reject an apparently simpler always-on trace because overhead, privacy, stable ABI expectations and event volume are unacceptable. Prefer narrow, opt-in instrumentation with explicit loss accounting.

## Validation and observability plan

- KUnit: test bucket boundaries, overflow/saturation, key generation and cleanup helpers.
- kselftest: exercise PSI trigger lifecycle and cgroup scope behavior.
- Stress: concurrent completion, timeout, reset, hot-unplug and request-ID reuse.
- Fault injection: force allocation/map update failures; simulate ring-buffer consumer lag.
- Sanitizers: KASAN for lifetime, KCSAN for races, lockdep for locking; use only on suitable test builds.
- Cross-check: compare BPF histogram totals with tracepoint counts and perf measurements.
- Report: kernel commit/config, CPU/PMU model, workload, warm-up, run count, p50/p95/p99, drops, enabled/running ratio, temperature/frequency and tool versions.

## Hardware/SoC applications

- **DMIC/ALSA/SoundWire:** correlate DMA period, controller IRQ, ALSA callback, DSP mailbox sequence and userspace read. PSI is contextual pressure, not an XRUN explanation.
- **PCIe/NVMe:** correlate MSI-X, blk-mq tag, block completion and userspace wake. Include queue and CPU mapping.
- **DSP/remoteproc:** generation-tag IPC transactions across firmware restart; do not pair stale completion with a new command.
- **DMA/IOMMU:** include fault counters and reset generation; scheduler/PSI metrics cannot prove DMA quiescence.
- **Power/interconnect:** record OPP, thermal pressure and bandwidth votes alongside latency; frequency alone does not represent fabric contention.

## Exercises

**Beginner**
1. Explain PSI some versus full with an example.
2. Identify three reasons `perf stat` counts may be misleading.
3. Explain why a histogram requires bucket-boundary tests.

**Intermediate**
4. Design a PSI trigger for a cgroup and describe teardown.
5. Compare shared and per-CPU BPF histogram maps.
6. Correlate scheduler wake-to-run with a device completion timeline.

**Advanced/staff**
7. Design request-generation tracking across PCIe FLR and late MSI-X completion.
8. Prove whether a p99 regression is real when BPF ring-buffer drops occur.
9. Separate audio XRUN causes across DMA, IRQ, DSP, NoC and scheduler stages.
10. Propose a bounded observability design with privacy, overhead and loss budgets.

## Source archaeology: facts versus interpretation

**Documented behavior:** PSI exposes resource-stall accounting and trigger interfaces; perf exposes PMU/software event collection with platform-dependent event support; BPF maps and ring buffers have distinct concurrency and capacity semantics.

**Observed implementation:** inspect the pinned `psi.c`, perf tools and BPF map/ringbuf sources at the exact baseline before relying on details.

**Engineering interpretation:** combine independent evidence; no single pressure number or counter establishes root cause. No proprietary hardware behavior is inferred.

## References

- [PSI documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/accounting/psi.rst)
- [perf documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation)
- [BPF documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)
- [Linux v7.4-rc6 source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)

**Validation status:** instructional labs only. No build, perf, PSI workload, BPF compilation/execution, KUnit, kselftest, sanitizer, hardware test or benchmark is claimed.
