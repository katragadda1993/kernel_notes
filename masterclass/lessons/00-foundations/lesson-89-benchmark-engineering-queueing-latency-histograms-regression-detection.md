# Lesson 89 — Benchmark engineering: queueing, latency histograms and regression detection

**Checkpoint:** 2026-12-09 09:13 IST  
**Level:** Advanced → Staff engineer · **Study time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Predecessor:** [Lesson 88 — PMU counters, frequency and statistical benchmarking](lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md)

> Labs are reproducible instructions and expected-output shapes. They were not executed in this run. No hardware behavior or benchmark result is claimed.

## Learning objectives

1. Model a driver pipeline as a queueing system and apply Little's Law without confusing averages with tail guarantees.
2. Distinguish throughput, service time, response time, queueing delay and deadline-miss probability.
3. Build latency histograms with explicit clock, unit, overflow, sample-loss and identity policies.
4. Explain coordinated omission and choose an arrival model that matches production.
5. Design paired, randomized A/B experiments with uncertainty and predeclared regression criteria.
6. Diagnose queue saturation and backpressure in DMA, PCIe/NVMe, ALSA and firmware IPC paths.
7. Design a regression gate that rejects invalid measurements instead of silently reporting a pass.

## 1. Why benchmark engineering is a kernel skill

A driver can pass functional tests while failing under realistic arrival rates. A DMA engine may sustain average bandwidth but miss burst deadlines; an NVMe queue may deliver high throughput while p99 completion time grows; an audio pipeline may meet average period time but produce occasional XRUNs. These are queueing and measurement problems as much as API problems.

The engineering progression is from fixed-size microbenchmarks and average throughput toward workload-representative distributions, open-loop load generation, trace correlation and repeatable regression testing. The objective is not to maximize one number. It is to make a falsifiable claim about a specified workload and operating envelope.

### Terms that must not be conflated

- **Arrival rate (λ):** requests offered per second.
- **Throughput (X):** requests completed per second. Under stable conditions it may approach λ, but offered load and achieved throughput diverge under overload.
- **Service time (S):** time receiving service, excluding queue wait where the boundary permits that separation.
- **Queueing delay (Wq):** time waiting before service.
- **Response time (W):** queue wait plus service and other stages inside the measurement boundary.
- **Queue depth (L):** average number of outstanding requests in the measured system.
- **Deadline miss:** response time exceeds a workload-specific deadline. A mean below the deadline says little about miss probability.

Little's Law for a stable system is **L = λW**. It relates consistent long-run averages; it does not promise that a particular queue depth guarantees p99 latency. If λ is offered load but the system rejects or drops requests, use completed throughput and define the population precisely.

## 2. Architecture: model the whole pipeline

A useful hardware-driver timeline is:

~~~text
arrival → admission → software queue → descriptor preparation
        → DMA/device queue → interrupt/completion → deferred work
        → framework callback → consumer
~~~

Each transition can add waiting, execution, scheduling or synchronization. An end-to-end histogram answers whether the user-visible objective was met; per-stage histograms help locate delay. Both are useful, but stage percentiles cannot simply be summed to obtain an end-to-end percentile.

### Audio capture

~~~text
DMIC samples → DMA period completion → IRQ → threaded IRQ/work
            → ALSA period notification → userspace wakeup → processing
~~~

Do not infer that an ALSA callback timestamp equals the hardware sample timestamp. Buffer position, period size, DMA residue and firmware timestamps can describe different points. Include stream/reset generation and a monotonically increasing descriptor or period sequence to avoid joining stale completions to a new stream.

### PCIe/NVMe

~~~text
block request → blk-mq dispatch → driver queue → doorbell
             → controller service → MSI-X/poll completion → block completion
~~~

Join by request/tag plus queue identity and controller/reset generation. Tags can be reused. A parser keyed only by tag can pair different requests and manufacture or hide a latency outlier.

### Firmware IPC

~~~text
client request → mailbox/RPMsg queue → firmware acceptance
              → remote processing → response → client completion
~~~

Record request sequence, firmware boot generation, channel and timeout/cancel outcome. Firmware restart invalidates old sequence identity unless generation is part of the key.

## 3. Queueing theory for driver engineers

### Little's Law example

Suppose a stable queue completes 40,000 requests/s and averages 80 outstanding requests:

~~~text
W = L / X = 80 / 40000 = 0.002 s = 2 ms
~~~

This is the average time in the defined system boundary. It does not imply every request takes 2 ms, that service time is 2 ms, or that p99 is 2 ms.

If queue depth rises from 80 to 160 while throughput stays at 40,000/s, average response time in that boundary becomes 4 ms. This can indicate extra waiting rather than useful parallelism. This is an illustrative calculation, not a measurement.

### Saturation and backpressure

Below saturation, concurrency can improve utilization. Near saturation, small arrival-rate increases can cause rapidly growing queues. Beyond sustainable service capacity, the system must queue, throttle, reject, drop or time out work.

- **Bounded queue + explicit admission failure:** predictable memory use and visible overload; callers must handle retry/backpressure.
- **Unbounded queue:** superficially simple, but turns overload into memory growth and long tail latency.
- **Blocking producer:** propagates pressure but may be illegal or harmful in IRQ/atomic context and can deadlock if completion needs the blocked producer.
- **Drop/coalesce:** suitable only when semantics allow loss or replacement; generally unsafe for lossless audio samples or storage writes.

A software queue of 128 requests does not imply 128 hardware operations can execute. Hardware tags, descriptor rings, DMA channels, firmware credits, IOMMU capacity and interrupt moderation may be tighter limits. Measure each layer's occupancy and rejection reason.

## 4. Latency histograms that can be trusted

A histogram is a lossy summary. Its design must be explicit. Record:

- clock source, conversion, monotonicity and cross-CPU behavior;
- measurement boundaries and units;
- bucket boundaries, underflow/overflow and sample-loss counts;
- sample count, offered rate, completed throughput, drops and timeouts;
- queue depth, CPU affinity, PM/thermal state and kernel build;
- request identity sufficient to avoid reuse collisions.

Logarithmic buckets are useful when latency spans nanoseconds to seconds. Fixed linear buckets can waste resolution when a long tail exists. HDR-style histograms are useful, but configuration and significant-digit precision affect quantile error. Never report more precision than the representation supports.

p50 is the median; p95/p99/p99.9 describe progressively rarer tails. A p99 estimate from 100 observations is controlled by only a few upper observations and is unstable. Tail quantiles require enough observations and uncertainty intervals. Correlated samples from one burst or thermal phase are not independent trials.

Do not average p99 values across runs and call the result a global p99. Merge compatible raw histograms or samples, then compute the quantile. For paired experiments, preserve the pairing and analyze per-pair differences.

### Coordinated omission

A closed-loop generator often sends the next request only after the previous response. During a stall, the generator also stops issuing requests. It omits requests that would have arrived during the stall and can understate latency under a fixed external arrival process.

- **Closed-loop:** models a client waiting for completion before issuing more work.
- **Open-loop:** schedules arrivals independently of completions; reveals overload and queue growth but requires bounded generation and an explicit late-arrival/drop policy.
- **Rate-controlled/burst:** models periodic or bursty device traffic; specify burst size, interval and phase.

Do not correct a benchmark with synthetic latency without documenting the model. Better: record scheduled arrival, actual issue and completion timestamps separately.

## 5. API and call-path walkthrough

For block I/O, follow blk-mq dispatch and the driver completion path in the target source revision. For perf, use the perf_event_open userspace ABI and report enabled/running time as Lesson 88 requires. For tracepoints, inspect event format files under tracefs and retain those formats with every capture.

Pinned v7.4-rc6 sources:
- [blk-mq design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/block/blk-mq.rst)
- [Block layer](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/block)
- [NVMe host driver](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/nvme/host)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)
- [Trace event documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/trace/events.rst)
- [perf tools](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/perf)
- [ALSA documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/sound)

Prefer a semantic tracepoint at a stable subsystem transition. Temporary fentry/function-graph probes expose implementation details and may change between releases or add measurable overhead. A driver tracepoint can include queue ID, descriptor sequence, direction and reset generation. Do not expose DMA addresses, raw firmware memory or sensitive payloads to unprivileged readers.

Define enqueue, admission/dispatch, hardware ownership handoff, completion observation, framework completion and consumer-visible completion. Use one clock domain where possible. If hardware and CPU clocks differ, document synchronization/calibration and drift. Never subtract unrelated timestamps because they look numerically similar.

## 6. Failure-first engineering challenges

### A. Queue reset with outstanding requests

If a PCIe function resets and reuses tags while old completions can still arrive, a tag-only histogram corrupts pairing. Drain/abort according to the controller contract, advance a reset generation and reject stale completions. Quiesce DMA and synchronize IRQ/work before freeing queue memory.

### B. Backpressure deadlock in IRQ context

If a full queue makes completion wait for space, but only completion can free entries, the system deadlocks. Never apply a sleeping admission policy blindly in hard IRQ context. Use bounded nonblocking admission, deferred processing, credits or subsystem-appropriate error semantics.

### C. Runtime PM phase bias

If A runs with a warm device and B includes resume latency, or instrumentation keeps the device active, the comparison is invalid unless that is the intended objective. Measure cold/resume and warm phases separately, record PM state, and report discarded warm-up samples.

### D. DMA ownership and coherency

If CPU timestamps a descriptor before the ownership barrier or reads completion before required DMA synchronization, the apparent latency may include stale data or be invalid. Follow DMA API mapping direction, barriers and sync operations. A timestamp does not replace DMA ordering.

### E. Firmware restart and stale response

If a delayed response arrives after firmware reboot and request IDs restart, include boot generation in the correlation key. Cancel outstanding transactions and ensure timeout/work callbacks cannot reference freed channel state.

### F. Trace loss under overload

If the slowest requests are exactly those whose records are lost, the histogram is biased toward fast completions. Treat loss as invalidation or a separately reported failure, not zero latency. Compare driver counters, hardware counters and independent completion totals.

## 7. Alternatives and trade-offs

| Design | Benefit | Cost / boundary |
|---|---|---|
| Per-request trace events | Detailed causal timeline | High event volume, loss and overhead |
| In-kernel histogram/BPF map | Low export volume, online aggregation | Quantile precision, verifier/map contention, less forensic detail |
| Periodic occupancy counters | Low overhead, production-friendly | Cannot reconstruct individual tail latency |
| Userspace open-loop generator | Explicit arrival process | Generator may bottleneck; clock/scheduler noise |
| Closed-loop benchmark | Simple; models serialized clients | Coordinated omission during stalls |

A robust program uses low-overhead counters for continuous health, semantic tracepoints for targeted diagnosis, and controlled external workloads for release decisions. A global lock around every histogram update is simple but serializes CPUs and perturbs latency. Per-CPU aggregation reduces contention but needs defined merge semantics and loss accounting.

## 8. Runnable lab — queueing and coordinated-omission simulator

This C11 userspace model compares closed-loop service time with fixed-rate open-loop arrivals. It is synthetic, not a kernel or hardware measurement.

Save as queue_lab.c:

~~~c
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <inttypes.h>

#define N 10000
static uint64_t closed[N], open_loop[N];

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t service_us(unsigned i)
{
    return (i % 997 == 0) ? 5000 : 100; /* synthetic long-tail spike */
}

int main(void)
{
    uint64_t free_at = 0, open_sum = 0, closed_sum = 0;
    for (unsigned i = 0; i < N; i++) {
        uint64_t s = service_us(i);
        closed[i] = s;
        closed_sum += s;
        uint64_t arrival = (uint64_t)i * 150; /* fixed 150-us arrivals */
        if (free_at < arrival)
            free_at = arrival;
        free_at += s;
        open_loop[i] = free_at - arrival;
        open_sum += open_loop[i];
    }
    qsort(closed, N, sizeof(closed[0]), cmp_u64);
    qsort(open_loop, N, sizeof(open_loop[0]), cmp_u64);
    printf("requests=%u\n", N);
    printf("closed_loop mean_service_us=%" PRIu64
           " p99_response_us=%" PRIu64 "\n",
           closed_sum / N, closed[N * 99 / 100]);
    printf("open_loop mean_response_us=%" PRIu64
           " p99_response_us=%" PRIu64 "\n",
           open_sum / N, open_loop[N * 99 / 100]);
    puts("note=synthetic model; no kernel or hardware measurement");
    return 0;
}
~~~

Build and run:

~~~sh
cc -std=c11 -O2 -Wall -Wextra -Werror queue_lab.c -o queue_lab
./queue_lab
~~~

Expected output shape (numeric values are generated by execution; none are claimed here):

~~~text
requests=10000
closed_loop mean_service_us=... p99_response_us=...
open_loop mean_response_us=... p99_response_us=...
note=synthetic model; no kernel or hardware measurement
~~~

Open-loop arrivals continue during service spikes, so queueing delay accumulates. Closed-loop waits for each operation and does not create the same queue. Extend with finite capacity, rejected arrivals, multiple workers, variable arrivals and warm-up phases.

Optional observation on a disposable host:

~~~sh
uname -a
perf list
sudo perf stat -r 10 -e task-clock,cycles,instructions,context-switches,cpu-migrations -- ./queue_lab
~~~

Record event availability and enabled/running time. Permission failure or unsupported events are platform limitations, not zero counts. Do not run stress on a production device.

## 9. Debugging playbook

1. State the user-visible failure and deadline.
2. Define request population and exact measurement boundaries.
3. Verify offered load, completed throughput, drops and timeouts.
4. Check occupancy at every layer; find the first growing queue.
5. Validate trace loss, timestamp domains and identity uniqueness.
6. Split response into queue wait and service stages where possible.
7. Correlate CPU scheduling, IRQ, DMA, firmware, PM and thermal state.
8. Repeat randomized A/B trials; retain raw data and manifests.
9. Confirm the suspected mechanism with an independent signal or controlled intervention.
10. Report uncertainty and limitations.

Common failures: comparing different workload mixes; using tag/PID alone; mixing hardware and CPU clocks; ignoring dropped arrivals; reporting p99 from too few samples; averaging per-run percentiles; ignoring PMU multiplexing; uncontrolled thermal state; and treating an empty bucket as proof of no events.

## 10. Validation strategy

- **KUnit:** test histogram boundaries, overflow, generation matching and queue admission state transitions.
- **kselftest:** exercise telemetry ABI, permissions, invalid parameters and repeatable workload setup.
- **Fault injection:** allocation failure, queue-full, timeout, completion-after-reset and firmware restart.
- **Stress:** vary queue depth, producer count, CPU affinity, interrupt moderation and suspend/resume.
- **Sanitizers:** KASAN for lifetime, KCSAN for races, lockdep for lock ordering, on supported configurations.
- **Observability audit:** compare driver counters, framework completions, hardware counters and trace loss. An unexplained mismatch blocks a trustworthy latency claim.

## 11. Exercises

**Beginner**
1. Calculate average response time for L=24 and X=12,000/s. Explain why it is not p99.
2. Draw the audio capture pipeline and mark three distinct timestamps.
3. Explain open-loop versus closed-loop workload behavior.

**Intermediate**
1. Extend the lab with finite queue capacity and rejection counters.
2. Add per-stage histograms; explain why stage p99 values cannot be summed into end-to-end p99.
3. Create a request key using queue, tag, sequence and reset generation.

**Advanced / Staff**
1. Design a bounded DMA submission queue that never blocks in hard IRQ context; specify backpressure and completion semantics.
2. Design a PCIe reset test proving no stale completion is joined to a new request.
3. Define a p99.9 regression gate with sample sufficiency, paired randomized runs, uncertainty and invalid-run rules.
4. Propose low-overhead production telemetry and a separate forensic trace mode. State what each can and cannot prove.

## 12. References and evidence labels

Pinned source links above are the v7.4-rc6 baseline. See also [kernel benchmarking documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation).

- **Verified source/documentation:** cited upstream code/docs define interfaces and implementation behavior for the pinned revision.
- **Engineering interpretation:** queueing models, measurement boundaries and recommendations are analytical guidance.
- **Hypothetical scenarios:** reset races, queue saturation and instrumentation bias are failure cases to test, not claims about a proprietary device.

**Next:** Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets for hardware pipelines.
