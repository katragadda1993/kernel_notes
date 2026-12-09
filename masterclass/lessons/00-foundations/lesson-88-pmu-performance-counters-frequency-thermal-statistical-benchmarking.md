# Lesson 88 — PMU Performance Counters, Frequency, Thermal Effects and Statistical Benchmarking

**Checkpoint:** 2026-12-09 08:11 IST  
**Source baseline:** Linux v7.4-rc6, tag commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Level:** Advanced → Staff engineer · **Study time:** 150–180 minutes

> This lesson is about measurement validity. A counter value is not automatically a performance explanation. A benchmark is not evidence until workload, platform state, event semantics, multiplexing, uncertainty and observer effects are controlled.

## Learning objectives

By the end, you should be able to:
1. Explain the CPU PMU, generic perf events, raw events, software events and uncore counters.
2. Interpret cycles, instructions, IPC, cache misses and branch events without overclaiming causality.
3. Use `perf stat`, `perf list`, `perf record`, `perf sched` and `perf_event_open()` appropriately.
4. Detect event multiplexing and understand enabled/running time scaling.
5. Separate CPU frequency, invariant reference cycles, wall time, thermal throttling and package power.
6. Design repeated, randomized A/B experiments and report uncertainty and tail latency.
7. Correlate CPU counters with DMA, IRQ, audio, DSP, PCIe and NVMe stages.
8. State what cannot be concluded from unavailable or unsupported PMU events.

## 1. Why this matters: engineering motivation and history

Performance-counter hardware predates Linux's modern perf interface. Architectures expose different PMU generations and event encodings: x86 architectural events and model-specific events, Arm PMUv3 events, and uncore/interconnect/LLC monitoring units. Linux's perf subsystem provides a common event lifecycle and userspace ABI while retaining architecture-specific event maps and constraints.

The key historical engineering tension is portability versus fidelity. A generic event such as `PERF_COUNT_HW_CPU_CYCLES` is easier to move between systems, but its exact counting semantics still depend on the PMU and execution state. A raw event can expose model-specific detail but sacrifices portability and can be wrong when copied between CPU models.

**Documented facts:** perf's userspace ABI is described in the kernel perf documentation and `perf_event_open(2)`. PMU drivers register hardware capabilities and event constraints; the generic perf core schedules events onto available counters.

**Observed source behavior:** the perf core tracks event enabled/running time and scales counts when an event is multiplexed. Hardware PMU drivers provide architecture-specific event programming and constraints.

**Engineering interpretation:** never compare raw counter totals across different CPU models as if they were physically identical measurements. Record PMU identity, kernel, microcode/firmware, event definition and privilege filters.

## 2. Measurement architecture

```text
Workload / driver / kernel
        |
        +---- wall-clock / application latency
        |
        +---- perf_event_open() or perf tool
                    |
              generic perf core
                    |
          PMU scheduling / multiplexing
                    |
       architecture PMU driver + hardware
                    |
       counts, enabled time, running time
                    |
       perf stat / record / script / report
                    |
       normalized metrics + uncertainty
```

There are several distinct measurements:

- **Wall time:** elapsed time seen by the caller; includes scheduling, blocking, interrupts and device waits.
- **CPU task time:** time the task executes on CPU; does not include time blocked waiting for a device.
- **Cycles:** PMU-defined cycle event. Depending on architecture/event, frequency and halt behavior matter.
- **Reference cycles:** where supported, a reference-rate event intended to be less sensitive to core frequency changes. Verify exact event semantics for the CPU.
- **Instructions:** retired instructions, not source statements or useful work.
- **IPC:** instructions divided by cycles over a compatible counting interval. IPC is a symptom/summary, not a diagnosis.
- **Cache events:** event definitions differ. A cache miss count does not directly equal DRAM bytes or stall cycles.
- **Uncore events:** may count shared LLC, memory-controller or interconnect activity; attribution to one process is often not straightforward.

## 3. perf API and call-path walkthrough

### 3.1 Userspace interface

The syscall is `perf_event_open()`. The caller supplies `struct perf_event_attr`, including:
- `type` and `config` (event selection),
- `size` (ABI structure size),
- `disabled`, `pinned`, `exclude_kernel`, `exclude_user`,
- `sample_period` / `sample_freq`,
- `read_format`, including enabled/running time where requested.

A file descriptor represents the event. It can be attached to a task, CPU, or both according to the syscall arguments. Grouping events can request that they be scheduled together, but group constraints can make the group unschedulable.

Simplified lifecycle:

1. Validate attributes, permissions and target.
2. Resolve event type and PMU.
3. Allocate event/context and attach to task or CPU context.
4. Schedule event when context runs and PMU capacity permits.
5. Read counts and timing metadata; sampling events may produce records through a ring buffer.
6. Disable, detach and close the descriptor.

Do not infer that a successful open means an event is continuously running. A multiplexed event may spend part of the interval unscheduled.

### 3.2 Multiplexing and scaling

If an event is enabled for (T_e) but actually runs for (T_r), a common scaled estimate is:

[
C_{scaled}=C_{raw}\frac{T_e}{T_r}
]

This estimates the count as if the event had run for the whole enabled interval, under assumptions that the sampled intervals are representative. If (T_r) is tiny, the estimate is noisy. Multiplexing can also distort ratios when events are not measured over matching intervals.

**Rule:** report raw count, time-enabled, time-running and scaled count. Prefer smaller event groups or separate runs when too many events compete for counters.

### 3.3 Source/API map

All links below are pinned to the v7.4-rc6 commit:
- [include/uapi/linux/perf_event.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/perf_event.h)
- [kernel/events/core.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/events/core.c)
- [kernel/events/ring_buffer.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/events/ring_buffer.c)
- [arch/x86/events/core.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/arch/x86/events/core.c)
- [arch/arm64/kernel/perf_event.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/arch/arm64/kernel/perf_event.c)
- [Documentation/admin-guide/perf-security.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/perf-security.rst)
- [Documentation/userspace-api/perf_ring_buffer.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/userspace-api/perf_ring_buffer.rst)
- [tools/perf/Documentation/perf-stat.txt](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf/Documentation/perf-stat.txt)

For a source archaeology exercise, inspect `perf_event_open` validation, event installation, context scheduling, PMU callbacks and read-format handling. Use `git blame` on the target release and follow commit messages before attributing motivation. The current code path is observable behavior; only commit messages, documentation and review discussion establish documented rationale.

## 4. Frequency, idle and thermal effects

A CPU can change operating frequency and voltage based on load, policy, firmware and thermal limits. A benchmark that warms the CPU differently between A and B can report a false regression or false improvement.

Keep these quantities separate:
- **Requested frequency/policy:** policy intent, not proof of delivered frequency.
- **Reported current frequency:** interface-specific estimate; may be sampled or derived.
- **APERF/MPERF or architecture-specific counters:** useful on supported x86 systems, with model/privilege caveats.
- **Reference cycles:** not interchangeable with wall-clock time.
- **Thermal state:** temperature and throttle status; a single temperature sample does not reconstruct prior throttling.
- **Package/SoC power:** RAPL or platform-specific energy domains where available; energy attribution can be shared and approximate.

On Arm SoCs, CPUFreq, thermal cooling devices, firmware DVFS and interconnect/devfreq can interact. A DSP or PCIe workload can change shared power/thermal budgets even when the measured CPU task is unchanged. Never assume a CPU-frequency governor alone describes the complete SoC operating point.

### Failure-first questions

- What if CPU frequency changes between baseline and candidate? Record policy, residency and supported reference counters; rerun with controlled conditions where permitted.
- What if the SoC thermal controller throttles the memory or interconnect rather than the CPU? Capture relevant thermal/devfreq telemetry and correlate device latency.
- What if pinning the benchmark to one CPU changes cache locality and IRQ placement? Record affinity and IRQ affinity; use a deliberate, repeatable placement plan.

Do not disable thermal protection or force unsafe voltages/frequencies to make a benchmark look stable.

## 5. Runnable labs

These labs are instructions. No commands below were executed as part of publication.

### Lab A — Establish event availability and platform identity

```bash
uname -a
lscpu
perf version
perf list | less
```

Expected: kernel/architecture/CPU topology, perf version and a list of events supported by the local kernel/tool/PMU. Event names vary. If `perf` is missing, install the matching distribution package; if access is denied, inspect perf security policy rather than weakening it blindly.

### Lab B — Repeatable basic counter run

```bash
taskset -c 2 perf stat -r 10 \
  -e task-clock,context-switches,cpu-migrations,page-faults \
  -- ./your_cpu_bound_workload
```

Expected: repeated measurements and summary statistics for software events. Replace CPU 2 with an allowed CPU. This does not require assuming a specific hardware PMU event.

Then, only if supported by `perf list`:

```bash
taskset -c 2 perf stat -r 10 \
  -e cycles,instructions,branches,branch-misses \
  -- ./your_cpu_bound_workload
```

Inspect the output for “not supported”, “not counted”, or multiplexing percentages. A low running percentage is a warning, not a result to hide.

### Lab C — Observe enabled/running time and reduce event pressure

```bash
perf stat -vv -e cycles,instructions,cache-references,cache-misses \
  -- ./your_cpu_bound_workload
```

Expected: event counts plus diagnostic details when supported. Compare a large event set against smaller runs. If event groups cannot fit on the PMU, separate the runs and do not calculate IPC from unrelated intervals.

### Lab D — Sampling and attribution

```bash
perf record -g -- ./your_cpu_bound_workload
perf report
```

Expected: a sampled call graph if symbols, permissions and unwind support allow it. Sampling can miss short functions and is not an exact execution trace.

### Lab E — Scheduler and system noise

```bash
perf sched record -- ./your_workload
perf sched latency
```

Expected: scheduler latency analysis if the kernel/tool supports required tracepoints. This measures runnable scheduling delay, not device execution time.

## 6. Statistical benchmark design

A defensible experiment needs:
1. **Predeclared metric:** e.g. throughput, median latency, p99 latency, energy/op.
2. **Controlled workload:** fixed input, duration, concurrency and warm-up.
3. **Controlled platform:** CPU affinity, IRQ affinity, governor/policy, thermal starting state, memory/NUMA placement, background load.
4. **Randomized order:** alternate or randomize A/B runs to reduce time-order bias.
5. **Enough independent repetitions:** avoid treating millions of correlated requests in one run as millions of independent samples.
6. **Raw data:** retain every run, not only the best result.
7. **Uncertainty:** report confidence intervals or bootstrap intervals appropriate to the distribution; latency is often skewed.
8. **Practical threshold:** define the smallest effect worth acting on before seeing results.

For tail latency, report sample count and quantile uncertainty. p99 from a few hundred requests is weak evidence. Use a histogram or raw observations and a method suitable for quantile intervals. Compare paired runs when the design genuinely pairs conditions.

A useful table:

| Run | Variant | Order | Wall time | Throughput | p50 | p99 | Cycles/op | Thermal notes |
|---:|---|---:|---:|---:|---:|---:|---:|---|
| 1 | A | 1 | ... | ... | ... | ... | ... | ... |
| 2 | B | 2 | ... | ... | ... | ... | ... | ... |

Never invent values. Fill the table from actual runs and preserve raw output.

## 7. Driver and SoC integration examples

### Audio / DMIC / DSP

Measure separate stages:
- DMA descriptor submission,
- hardware completion indication,
- IRQ entry/exit,
- threaded/deferred completion,
- ALSA period notification,
- DSP IPC response,
- userspace wakeup and scheduling.

CPU cycles/op can reveal expensive software processing, but it cannot prove the ADC/DMIC clock is correct or the DMA engine delivered valid samples. Validate PCM content and hardware counters independently. For two 96-kHz streams, account for channel count, sample width, period size, bus framing and DSP workload; do not infer bandwidth from CPU IPC.

### PCIe / NVMe

Use per-queue request identifiers, tags and reset generations to correlate CPU submission, doorbell, MSI-X, completion processing and block-layer completion. PMU LLC/uncore events may be shared and cannot always be attributed to one endpoint. A reset can intentionally abort requests; do not label every absent completion a lost interrupt.

### Interconnect / power

CPU PMU data alone misses fabric contention and memory-controller pressure. Where supported, inspect interconnect/devfreq, memory-controller and platform energy counters. Record whether counters are per-core, per-cluster, package or shared.

## 8. Concurrency, lifetime and error handling

- Perf events can be inherited across task creation; account for child workload scope and event lifetime.
- CPU hotplug can change per-CPU event availability and scheduling.
- PMU counters are scarce shared resources. Pinned groups can fail to schedule; avoid treating this as zero activity.
- Sampling ring buffers can overflow. Track lost samples and never silently discard them.
- NMI/IRQ sampling paths have strict context constraints; do not add arbitrary sleeping or allocation to callbacks.
- Driver reset/unbind invalidates device state even if userspace perf descriptors remain open.
- PM transitions can stop or alter counters. Mark experiment intervals and correlate PM events.
- Permission failures are not a reason to set permissive system-wide policy on production machines.

## 9. At least three non-obvious engineering challenges

1. **Multiplexing bias:** two events measured in different time slices may see different phases of a bursty workload. A scaled count does not repair non-representative sampling.
2. **Shared uncore attribution:** memory-controller or LLC activity can be caused by another core/device; per-process attribution may be impossible.
3. **Thermal hysteresis:** equal starting temperatures do not guarantee equal internal thermal history, cooling state or throttling residency.
4. **Observer effect:** high-rate sampling can consume cycles, perturb cache state and increase power; compare with a no-instrumentation baseline.
5. **Reset-generation ambiguity:** device queue slots and tags are reused. Include reset epoch and request sequence when joining records.
6. **Counter errata and semantics:** hardware events may be model-specific, affected by errata or count speculative/retired activity differently. Consult vendor PMU documentation for the exact processor.

## 10. Debugging scenarios

### Scenario A — IPC improves but audio latency worsens

Do not conclude the driver got faster. Check CPU frequency/reference cycles, task placement, IRQ affinity, period deadlines, DSP response, interconnect contention and p99/p99.9. IPC can rise while a task waits longer for a device.

### Scenario B — A benchmark shows 25% fewer cache misses after a patch

Check event availability, PMU model, multiplexing, cache event definition, warm-up, input size and whether the run used the same CPU/NUMA placement. Confirm with wall time and memory traffic if available.

### Scenario C — NVMe throughput regresses only after several minutes

Investigate thermal throttling, power limits, queue depth, IRQ migration, CPU frequency, PCIe link state and device temperature. Separate CPU bottleneck from endpoint/fabric bottleneck.

### Scenario D — perf reports “not counted”

Inspect permissions, PMU event support, counter constraints, pinned groups and multiplexing. Reduce simultaneous events and test each event independently.

## 11. Observability, fault injection and validation strategy

- `perf test` and `perf list` for local tool/PMU capability checks.
- `perf stat -r` and preserved raw output for repeated measurements.
- tracefs/ftrace for stage boundaries, but account for trace loss and overhead.
- KUnit for driver counter bookkeeping or pure aggregation logic, not for claiming physical PMU accuracy.
- kselftest/perf tests for userspace ABI and tool behavior.
- KASAN/KCSAN/lockdep are for memory/concurrency defects, not performance proof.
- Fault-inject unavailable PMU events, permission failures, event-group scheduling failures and interrupted capture cleanup in test harnesses.
- Stress CPU hotplug, runtime PM and device reset only on a controlled test system with recovery access.

A proposed CI gate should retain kernel commit/config, CPU/SoC model, firmware versions, perf version, event list, affinity, governor, thermal telemetry, workload hash, raw samples, lost-record counts and analysis script revision.

## 12. Exercises

### Beginner
1. Run `perf list` and classify ten events as hardware, software, tracepoint or PMU-specific.
2. Run `perf stat` ten times and report median and range.
3. Explain why task-clock differs from wall-clock.

### Intermediate
1. Measure cycles/instructions in a separate run from cache events. Explain why.
2. Design an A/B benchmark with randomized order and fixed CPU affinity.
3. Explain how multiplexing changes an event count and when scaling is unreliable.

### Advanced / Staff
1. Design an end-to-end DMIC benchmark separating DMA, IRQ, ALSA, DSP and userspace delays.
2. Explain why shared LLC/uncore counters cannot automatically be attributed to one PCIe device.
3. Design a CI regression gate for p99 NVMe latency that handles thermal drift and quantile uncertainty.
4. Review a proposed driver optimization that improves IPC but increases energy/op; decide what additional measurements are required.

## 13. Knowledge check

- Why is IPC not a direct measure of useful work?
- What does time-running/time-enabled tell you?
- Why can two PMU events not be compared if they were multiplexed over different workload phases?
- Why is CPU frequency not equivalent to reference-cycle rate?
- What evidence would distinguish CPU starvation from DMA/device latency?
- Why are p99 and p99.9 claims weak without sample count and uncertainty?

## 14. References

- [perf wiki](https://perf.wiki.kernel.org/)
- [perf_event_open(2)](https://man7.org/linux/man-pages/man2/perf_event_open.2.html)
- [perf-stat(1)](https://man7.org/linux/man-pages/man1/perf-stat.1.html)
- [Linux perf security](https://docs.kernel.org/admin-guide/perf-security.html)
- [Linux perf ring buffer](https://docs.kernel.org/userspace-api/perf_ring_buffer.html)
- [Linux v7.4-rc6 perf UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/perf_event.h)
- [Linux v7.4-rc6 perf core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/events/core.c)
- [Linux v7.4-rc6 x86 PMU](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/arch/x86/events/core.c)
- [Linux v7.4-rc6 arm64 PMU](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/arch/arm64/kernel/perf_event.c)

**Validation record:** Documentation/labs authored. No perf capture, PMU counter read, benchmark, kernel build, KUnit, kselftest, thermal/power experiment or physical hardware test was executed during this session.
