# Lesson 112 — DMAengine Provider Reliability, KUnit, Fault Injection and Trace-Based Validation

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux v7.4-rc6 (release-pinned source links)  
**Prerequisite:** Lessons 109–111  
**Status:** Teaching material and reproducible test plans; no test execution is implied.

## Learning objectives

1. Turn a DMA provider lifecycle into explicit invariants and testable transitions.
2. Select KUnit, DMAengine test-client, kselftest and hardware-in-loop tests for the right claims.
3. Inject allocation, mapping, timeout, IRQ and PM failures without confusing synthetic faults with hardware evidence.
4. Correlate cookies, hardware tags, residue, IRQ timestamps and callback latency.
5. Design reset/remove tests that prove descriptor and payload lifetime safety.
6. Report reproducible performance and reliability evidence rather than a single throughput number.

## Engineering motivation and documented history

DMAengine separates controller-specific providers from peripheral clients. The abstraction makes controllers reusable, but creates an observability boundary: clients see cookies and callbacks; providers see hardware descriptors, status, IRQs and bus transactions. A successful memcpy test cannot establish cyclic audio correctness, reset safety or correct behavior under IOMMU pressure.

The framework provides common prep/submit/issue/terminate operations while providers implement controller-specific scheduling and completion. The API does not promise exact byte residue, independent virtual-channel execution or preemptible transfers on every controller. Those properties are hardware-specific.

- **Documented behavior:** DMAengine contracts and test-client documentation are linked below.
- **Observed behavior:** inspect the selected provider's queue, IRQ and terminate implementation.
- **Engineering interpretation:** model descriptor, mapping, PM reference, IRQ/work item and channel reservation as independent resource obligations.
- **Hypothetical design:** the state machine below is a proposed validation model, not a kernel implementation.

## Architecture: stimulus to bus

    KUnit / DMATEST / kselftest / HIL
                   |
            DMAengine client
         prep -> submit -> issue
                   |
           provider channel state
      pending -> issued -> active -> done
                   |
         hardware descriptor / tag
                   |
          DMA engine + IOMMU
                   |
          IRQ/status -> completion
                   |
        cookie/residue -> callback
                   |
          client validates payload

A second control plane handles runtime PM, clocks, resets, system suspend and remove. A test is incomplete if it validates only the data plane.

## Exact upstream source map — Linux v7.4-rc6

- [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/client.rst)
- [DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [DMAengine test documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/dmatest.rst)
- [DMAengine core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/dmaengine.c)
- [virt-dma implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/virt-dma.c)
- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [KUnit documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/dev-tools/kunit/index.rst)
- [Fault injection documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/fault-injection)
- [Trace event documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/events.rst)

## Call-path and test-layer walkthrough

### Client submission

The client prepares a transaction with a provider operation such as device_prep_dma_memcpy(), configures callback metadata, submits it to obtain a cookie, then calls dma_async_issue_pending(). Submission is not proof hardware started. A provider may queue work until a physical channel becomes available.

Assertions: prep failure yields no usable descriptor; submit occurs once; issue-pending is not completion; client payload and callback context outlive provider access.

### Provider execution and completion

Provider code translates software descriptors into hardware descriptors, publishes them with required ordering, starts the engine, and handles status/IRQ. Completion reconciles hardware identity with software cookie identity. Do not infer a hardware tag from a cookie unless the implementation defines that relationship.

Assertions: each descriptor completes at most once; no descriptor is reclaimed while hardware can fetch it; residue is bounded and has documented granularity; cyclic notifications do not free the cyclic descriptor.

### Termination and synchronization

Asynchronous termination requests a stop but does not by itself prove callbacks/work have drained. Synchronization must obey provider/client context rules. Never call a sleeping synchronization operation while holding a lock required by the IRQ, tasklet, workqueue or callback being synchronized.

Assertions: after the provider's documented synchronization point, no callback can touch retired client context and hardware cannot access reclaimed descriptors or payloads. If hardware cannot confirm idle, quarantine memory or escalate to reset/isolation rather than freeing optimistically.

## Test strategy: choose the right tool

| Layer | What it can prove | What it cannot prove alone |
|---|---|---|
| KUnit | State transitions, error unwind, cookie/tag bookkeeping, residue arithmetic | Real bus ordering or silicon idle |
| DMAengine test-client | Supported memcpy/memset/interrupt/cyclic operations and payload checks | Every peripheral protocol or reset race |
| kselftest | Userspace orchestration, sysfs/debugfs/PM workflows | Internal invariants without instrumentation |
| Fault injection | Error-path cleanup under controlled injected failures | Actual electrical/device failure equivalence |
| HIL | Real DMA, IOMMU, IRQ, PM, reset and throughput behavior | Universal behavior across other SoCs |

Do not enable destructive fault injection on production or a channel used by another client. Identify the exact DMA channel and device before running DMATEST.

## KUnit design: state machine and invariants

A provider-specific KUnit suite should isolate pure logic from MMIO and real DMA. Suggested test seam:

- Descriptor state: allocated, prepared, submitted, issued, active, completed, reclaimed.
- Generation: increment on controller reset; completion from an older generation is stale.
- Resource ledger: descriptor allocation, payload mapping, PM reference and channel reservation are separate ownership flags.
- Completion: reject duplicate completion; never transition reclaimed to completed.
- Residue: test zero, full, partial, wraparound and unsupported/unknown residue cases.
- Termination: pending-only, active, IRQ-in-flight, callback-in-flight and reset-in-progress.

Illustrative pseudocode (adapt to provider types; not drop-in kernel code):

    KUNIT_ASSERT_EQ(test, desc->state, DESC_ACTIVE);
    provider_model_reset(&model);
    KUNIT_EXPECT_EQ(test, complete(&model, old_tag, old_gen), -ESTALE);
    KUNIT_EXPECT_EQ(test, model.live_mappings, 0);

The test must not claim mappings are zero until the model's explicit unmap transition runs. A model validates accounting logic, not controller bus-master quiescence.

## Runnable lab A — userspace reliability state model

Create dma_reliability_model.c with a descriptor generation, state enum, mapping flag and completion counter.

    cc -std=c11 -Wall -Wextra -Werror -O2 dma_reliability_model.c -o dma_reliability_model
    ./dma_reliability_model

Expected model output (not an executed result):

    duplicate completion: rejected
    stale generation completion: rejected
    reclaim before quiescence: rejected
    reclaim after quiescence and unmap: accepted

Acceptance properties:
- Duplicate IRQ/completion does not double-release.
- Old generation cannot complete a new descriptor.
- Mapping remains live until modeled quiescence and unmap.
- Failed allocation/map rolls back only resources actually acquired.

## Runnable lab B — inspect and run DMAengine test-client safely

First inspect configuration and available channels on a dedicated test system:

    grep -E 'CONFIG_DMA_ENGINE|CONFIG_DMATEST' .config
    ls -l /sys/class/dma/
    grep -R . /sys/class/dma/*/device 2>/dev/null

Build with relevant DMAengine and test-client configuration enabled. Follow the v7.4-rc6 DMATEST documentation for module parameters and channel selection; do not copy a channel name from another platform. Load/configure the client only after confirming the selected channel is not claimed by audio, storage, networking or another critical client.

Expected outcome is platform-dependent. A supported channel may report successful transfer checks; unsupported operations may be unavailable. Record kernel config, provider, channel, transfer size, iteration count, direction, result and full dmesg. Never fabricate a pass.

## Trace and performance methodology

Collect a timeline with logical events: request, prep, submit(cookie), issue, channel allocation, hardware start, IRQ/status, residue sample, callback, terminate request, synchronize return, unmap and free. Use tracepoints available in the target build, function tracing/dynamic debug where safe, and provider-specific events if maintained. Discover event names rather than assuming a fixed event exists.

Measure distributions, not only averages:
- submit-to-start latency;
- start-to-IRQ latency;
- IRQ-to-callback latency;
- end-to-end completion latency;
- cyclic period jitter and missed deadlines;
- throughput versus transfer size and queue depth;
- fairness across clients and worst-case wait;
- PM resume overhead and energy/idle impact where instrumentation exists.

For audio, compare callback/period timing against PCM period budget. For PCIe/storage, correlate DMA completion with link/reset/AER and IOMMU events. For DSP, correlate firmware epoch and DMA generation.

## Failure-first scenarios and non-obvious challenges

1. **Lost interrupt:** hardware completed but no IRQ arrives. Determine whether status is latched, masked, coalesced or lost; use bounded polling/recovery only if hardware semantics permit. Do not blindly resubmit and duplicate writes.
2. **Duplicate/late interrupt after reset:** validate generation/tag and clear status according to device semantics before resource reassignment.
3. **IOMMU fault under memory pressure:** correlate requester ID, IOVA, direction, descriptor, map/unmap timeline and fault status. A model cannot prove IOTLB invalidation completion.
4. **Runtime suspend with queued work:** PM reference must cover register access and active hardware; avoid holding a PM reference forever for an idle virtual channel.
5. **Callback/remove race:** callback may queue client work that outlives the descriptor. Cancel/drain client work before freeing callback context.
6. **Cyclic audio under contention:** memcpy throughput can look healthy while audio misses deadlines. Measure worst-case period jitter and arbitration latency.
7. **Resource exhaustion:** descriptor pool, IOVA space, SWIOTLB bounce buffers or PM usage can leak independently. Maintain separate counters and failure-unwind tests.

## Design trade-offs

**A — KUnit-heavy model tests:** fast, deterministic and good for rare transitions; risk is divergence from provider code. Keep model transitions close to implementation boundaries and add integration tests.

**B — hardware test-client first:** validates actual controller transfers; slower, hardware-dependent, potentially disruptive, and poor at deterministically forcing races.

**Recommended layered approach:** KUnit for logic/error unwind, DMATEST for supported data-path operations, kselftest for orchestration, fault injection for failure paths, HIL for actual quiescence/PM/IRQ/IOMMU claims. Upstream acceptance favors focused tests fitting subsystem infrastructure over a parallel generic framework without demonstrated need.

## Common failure modes

- Treating submit success as hardware start.
- Treating callback arrival as proof every payload byte is valid.
- Testing only memcpy while shipping cyclic audio.
- Counting a model's synthetic IRQ as hardware evidence.
- Freeing callback context before asynchronous work drains.
- Stressing a shared production DMA channel.
- Reporting mean throughput without tail latency or fairness.
- Ignoring config, silicon revision and firmware identity in results.

## Exercises

**Beginner**
1. Draw prep/submit/issue/complete and label object ownership.
2. Explain why KUnit and DMATEST answer different questions.

**Intermediate**
3. Add tests for duplicate completion, stale generation and map-failure unwind.
4. Build a trace table correlating cookie, hardware tag and timestamps.

**Advanced**
5. Design a deterministic lost-IRQ test without arbitrary sleeps.
6. Define a safe provider reset sequence and the proof needed before unmapping payloads.
7. Compare fairness and audio deadline behavior for round-robin versus priority-aware arbitration.

**Staff**
8. Propose an evidence package for upstream: KUnit, DMATEST, lockdep, sanitizers, PM/reset stress, performance distributions and hardware-specific assumptions.

## Source archaeology tasks

- Inspect provider history with git log -- drivers/dma/<provider>.c and rationale with git blame on completion/terminate paths in a local tree.
- Search lore.kernel.org for the provider review thread and record maintainer objections around locking, residue semantics and test scope.
- Compare provider implementation against v7.4-rc6 contract; do not project newer mainline behavior backwards.

**Validation record:** Commands and expected properties are instructional. This lesson's C model was not compiled, DMATEST was not run, and no KUnit, kselftest, fault injection, tracing, benchmark, sanitizer or hardware test is claimed.
