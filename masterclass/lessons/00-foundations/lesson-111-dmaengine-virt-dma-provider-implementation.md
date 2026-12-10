# Lesson 111 — DMAengine Provider Implementation: virt-dma, Descriptor Queues, Residue, Cyclic Callbacks and KUnit

**Date:** 2026-12-10  
**Source baseline:** Linux v7.4-rc6 (all source links below are tag-pinned)  
**Prerequisite:** Lessons 109–110  
**Track:** DMA/provider implementation; driver lifecycle/capstone; systems, concurrency and validation paths

> Scope discipline: this lesson explains the generic virt-dma helper layer and a provider design method. It does not claim that every DMA controller uses virt-dma, that every provider reports byte-accurate residue, or that the illustrative C11 model reproduces hardware.

## Learning objectives

By the end, you should be able to:

1. Separate the DMAengine core, virt-dma bookkeeping and controller-specific register/descriptor programming.
2. Trace preparation → submission/cookie assignment → issue → hardware completion → callback → descriptor reclamation.
3. Explain how a provider maps hardware completion identity to DMAengine cookie state.
4. Design correct residue semantics for queued, active, cyclic and terminated transfers.
5. Define descriptor ownership and locking across submit, IRQ, tasklet/work and teardown.
6. Design KUnit state-machine tests and hardware validation for error, reset and concurrency paths.

## Why this layer exists

DMA controllers differ radically: some expose one hardware channel per client, some multiplex virtual channels over fewer engines, and some use linked lists, rings or firmware-managed queues. DMAengine gives peripheral drivers a common client API. A provider still needs reusable software machinery for descriptor queues, cookies, completion callbacks and cleanup.

The virt-dma helpers factor out common bookkeeping for providers that choose this model. They do **not** abstract away hardware programming, interrupt acknowledgement, stop semantics, residue accuracy, bus mastering or reset guarantees.

**Engineering motivation:** duplicating queue/cookie/callback machinery in every provider creates subtly different lifetime and locking rules. Reuse can improve consistency, but only if the provider obeys the helper's context and ownership contract. A simpler private list may be justified for a very small controller; it becomes expensive when cyclic transfers, cancellation, callbacks and virtual-channel scheduling interact.

## Architecture and ownership layers

```text
ALSA / SPI / UART / memcpy client
        |
        | dma_request_chan, prep, submit, issue_pending
        v
DMAengine client API (include/linux/dmaengine.h)
        |
        v
DMAengine core (cookie/status/dispatch contracts)
        |
        v
Provider virtual channel (often virt-dma)
  submitted list | issued list | completed/free list
        |
        v
physical engine scheduler / channel allocator
        |
        v
controller registers + HW descriptors + IRQ
        |
        v
completion identity / residue / error status
        |
        +--> mark cookie complete; queue callback
        +--> reclaim descriptor only after no HW/software user
```

Keep three identities separate:

- **DMAengine cookie:** software completion sequence scoped to a channel.
- **Provider descriptor object:** kernel object containing metadata and often a hardware descriptor.
- **Hardware identity:** ring slot, descriptor address, tag, queue index or completion record returned by the controller.

A cookie is not necessarily written into hardware. The provider must maintain an unambiguous mapping between hardware completion and the software descriptor/cookie.

## Source map (exact v7.4-rc6 links)

- [DMAengine provider documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [DMAengine client API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dmaengine.h)
- [DMAengine core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/dmaengine.c)
- [virt-dma implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/virt-dma.c)
- [virt-dma declarations](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/virt-dma.h)
- [DMAengine provider test client](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/dma)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)

Read the implementation and header together. Helper names alone do not establish whether a callback is atomic, whether a lock is held, or whether a descriptor is safe to free. Those details must be checked in the pinned implementation and the target provider.

## Descriptor state machine

A useful conceptual state machine is:

```text
ALLOCATED
   | prep succeeds
   v
PREPARED (client owns until submit contract transfers it)
   | tx_submit: assign cookie / enqueue submitted
   v
SUBMITTED
   | issue_pending / scheduler selects it
   v
ISSUED
   | provider programs HW and publishes ownership
   v
ACTIVE
   | HW completion or error is observed
   v
COMPLETED (cookie/status updated; callback queued/invoked)
   | callback/lifetime contract satisfied
   v
RECLAIMABLE -> FREED
```

Cancellation branches from SUBMITTED, ISSUED or ACTIVE. A cancellation return is not automatically proof that hardware has stopped fetching descriptors. The provider must implement its controller's abort/idle/reset protocol and then synchronize callbacks before freeing memory.

### virt-dma roles

The v7.4-rc6 implementation provides helpers around a virtual channel and its descriptor queues. Typical provider integration includes:

- Initialize the virtual channel and its lock/list machinery during channel setup.
- Embed the virtual descriptor in a provider-specific descriptor structure.
- Prepare the provider descriptor and attach callback/flags through the DMAengine descriptor contract.
- Submit through the virt-dma submit helper so cookie and queue bookkeeping remain consistent.
- Move eligible work to hardware from the provider's issue-pending operation.
- On hardware completion, use the appropriate completion helper to update software completion state and schedule client callback handling.
- Free descriptors only through a path that matches the helper's queue ownership and callback lifetime.

Do not mechanically copy a provider snippet across kernel versions. Confirm signatures and semantics in the pinned header/source and the target tree.

## Detailed call-path walkthrough

### 1. Preparation

Client calls a prep operation such as `dmaengine_prep_slave_sg()`, `dmaengine_prep_dma_cyclic()` or a provider-supported memcpy operation. The provider validates direction, alignment, burst, address width, segment count, period geometry and controller limits.

Provider responsibilities:

- Allocate descriptor metadata in a context compatible with the API.
- Map or accept already-mapped payload addresses according to the client/provider contract.
- Build hardware descriptor fields with correct endianness and alignment.
- Initialize all software list nodes and completion metadata.
- On any partial failure, unwind every allocation/mapping exactly once.

A prep function must not silently truncate a length or accept an unsupported SG shape. Return NULL/error according to the API contract.

### 2. Submission and cookie accounting

The client calls `tx->tx_submit(tx)`. The provider's submit operation uses its queue helper to assign/track a cookie and enqueue the descriptor. It must not start hardware merely because submission happened: the client may batch several descriptors before issue.

Cookie wrap is intentional. Compare cookies using DMAengine helpers, not naive integer greater-than arithmetic. A stale hardware completion must never complete a newer descriptor just because a ring slot was reused.

### 3. Issue and hardware publication

The provider's `device_issue_pending` operation transfers eligible submitted descriptors to the issued queue and schedules hardware work. For a physical engine, the scheduler selects a virtual channel, reserves the engine, writes descriptor base/doorbell and applies the hardware-required ordering.

The exact ordering is controller-specific. Typical requirements include:

1. Finish descriptor fields and payload ownership transitions.
2. Ensure descriptor memory is visible to the device (DMA API sync where required).
3. Apply the required DMA write barrier before publishing ownership/doorbell.
4. Program MMIO with the appropriate accessor and ordering.
5. Record active descriptor/engine ownership before enabling an interrupt or allowing an immediate completion.

Do not assume a CPU spinlock orders device DMA. CPU-to-CPU locking, DMA visibility and MMIO ordering are different contracts.

### 4. Completion path

The interrupt handler should identify and acknowledge the controller event according to hardware rules, capture enough identity/status to disambiguate the completed descriptor, and defer work if bookkeeping/callback processing may sleep or be expensive.

The provider then:

- validates that the completion belongs to the currently active generation/descriptor;
- reads residue/status before clearing registers if hardware requires it;
- detaches the descriptor from the active engine;
- updates cookie completion state exactly once;
- queues/invokes the callback using the helper/API contract;
- schedules the next eligible descriptor;
- frees/recycles only when neither hardware nor callback path can reference it.

A shared IRQ may report no device event. A completion bit may be level-triggered or write-one-to-clear; follow the controller specification and provider source, not a generic template.

### 5. Status and residue

Residue is the remaining transfer amount, not necessarily a simple total-length minus a software counter. Depending on hardware, a provider may derive it from:

- a current descriptor byte counter;
- current address versus end address;
- a linked-list position plus in-descriptor residue;
- a FIFO/engine counter;
- only descriptor-granular completion.

Document the granularity and accuracy. If hardware cannot report exact bytes, report the strongest truthful value allowed by the API/provider contract; never manufacture precision. For cyclic DMA, status must be interpreted with the cyclic semantics and current period position.

### 6. Cyclic callback path

Audio PCM commonly uses a cyclic buffer split into periods. The engine repeatedly traverses the ring. A period interrupt means a boundary has been reached; it does not mean the entire cyclic descriptor is complete.

For every period event, validate:
- the active stream generation still matches;
- period index progression is plausible;
- the event is not duplicated or stale after reset;
- callback context is suitable for the client;
- the buffer remains mapped and owned by the device until the appropriate handoff;
- XRUN/error handling does not race with stop/close.

Do not free a cyclic descriptor on the first period callback.

## Two implementation designs and trade-offs

| Design | Strengths | Costs / risks |
|---|---|---|
| virt-dma helpers | Shared cookie/queue/callback patterns; less bespoke bookkeeping; easier consistency across channels | Provider must understand helper lock/context rules; not suited to every unusual hardware model |
| Private provider queues | Can match hardware ring, priority and completion model directly; fewer abstraction layers for tiny engines | More duplicated lifetime/cookie/callback code; greater review and maintenance burden; easy to get cancellation wrong |

For a controller with a straightforward per-channel queue, virt-dma is usually attractive. For firmware-owned queues, completion records that do not map cleanly to one descriptor, or sophisticated preemption, a custom queue may be justified. Explain the reason in code comments and review documentation; do not reject an abstraction solely because it appears verbose.

## Concurrency, lifetime and failure-first review

### Challenge A — completion races with terminate

**What if** IRQ observes completion while a task-context terminate path removes the active descriptor? A descriptor can be completed twice, freed while the IRQ uses it, or left permanently queued.

Required design: define one serialization mechanism for active-engine state and completion ownership; make state transitions idempotent; mask/stop/synchronize according to the controller contract; do not hold a lock while waiting for an IRQ/work path that needs that lock.

### Challenge B — reset and stale completion

**What if** a controller reset clears hardware state but a posted interrupt or delayed work item from the old run arrives after a new descriptor is submitted? Ring slot reuse can make the stale event look current.

Required design: use a generation/epoch where the hardware/protocol permits; quiesce IRQ and work; drain/ack stale status; only then rebuild queues and publish the new generation. A software epoch cannot distinguish stale hardware events unless the event path can associate them safely with the generation.

### Challenge C — callback re-entry and remove

**What if** a client callback triggers stop/close while provider work is scheduling another descriptor? Synchronous termination from a callback may wait for itself or deadlock on a provider lock.

Required design: document callback context, never wait for callback drain while executing the callback being drained, stop new submissions first, and separate fast state transition from sleepable synchronization.

### Challenge D — IOMMU/cache/resource leak

**What if** descriptor allocation succeeds but payload mapping or hardware descriptor allocation fails? Or abort cleanup frees the descriptor but misses a mapping? Repeated failures can exhaust IOVA/SWIOTLB or coherent memory.

Required design: explicit acquisition ledger; reverse-order unwind; DMA API debug/IOMMU/SWIOTLB stress; never infer mapping release from cookie completion unless the descriptor helper contract explicitly owns that release.

### Challenge E — runtime PM and physical engine arbitration

**What if** virtual channel A releases an engine while channel B is waiting, and autosuspend gates the shared clock between scheduler decision and doorbell? Per-vchan PM references can also overcount a shared physical engine.

Required design: define whether PM ownership is per physical engine, controller or transfer; acquire/resume before register access; release only after hardware idle and IRQ/work drain; ensure scheduler and PM transitions share a coherent state machine.

## Error handling and common failure modes

- **Descriptor allocation failure:** return failure before queue publication; leave no cookie/queue residue.
- **DMA mapping failure:** check mapping result; unwind only mappings actually acquired.
- **Unsupported alignment/burst/length:** reject rather than truncate.
- **IRQ with unknown descriptor:** record bounded diagnostics, acknowledge safely, avoid completing arbitrary queue head.
- **Timeout:** timeout is evidence of missing progress, not proof of hardware quiescence.
- **Reset failure:** keep resources quarantined if bus mastering/descriptor fetch cannot be proven stopped.
- **Callback backlog:** bound queueing and measure callback latency; do not silently drop cyclic periods.
- **Remove:** reject new work, stop hardware, synchronize IRQ, drain callbacks/work, then release descriptor and payload memory.

## Practical labs

### Lab 1 — inspect actual helper usage

Against a local Linux v7.4-rc6 tree:

```sh
git checkout v7.4-rc6
git grep -n 'vchan_init\|vchan_tx_prep\|vchan_tx_submit\|vchan_cookie_complete' -- drivers/dma
git grep -n 'vchan_cyclic_callback\|vchan_get_all_descriptors\|vchan_dma_desc_free_list' -- drivers/dma
sed -n '1,260p' drivers/dma/virt-dma.h
sed -n '1,360p' drivers/dma/virt-dma.c
```

Expected observation: multiple providers reuse virt-dma helpers but retain controller-specific hardware descriptor programming and IRQ logic. The exact provider set depends on the checked-out tag; inspect the output rather than assuming every driver uses the helper.

### Lab 2 — inspect DMAengine test-client availability

```sh
grep -E 'CONFIG_DMA_ENGINE|CONFIG_DMATEST' .config
find drivers/dma -maxdepth 2 -iname '*test*' -o -iname '*dmatest*'
```

Where supported, build/load the DMAengine test client using the target tree's Kconfig and module instructions. Use only a safe test controller/channel. Record channel, transfer size, iterations, timeout, errors and provider identity. Do not run destructive tests on production peripherals.

### Lab 3 — deterministic C11 ownership model

Save as `desc_model.c`:

```c
#include <assert.h>
#include <stdio.h>

enum state { PREPARED, SUBMITTED, ACTIVE, COMPLETE, FREED };
struct desc { enum state s; unsigned cookie; unsigned generation; };

static void submit(struct desc *d, unsigned cookie)
{
    assert(d->s == PREPARED);
    d->cookie = cookie;
    d->s = SUBMITTED;
}
static void issue(struct desc *d)
{
    assert(d->s == SUBMITTED);
    d->s = ACTIVE;
}
static void complete(struct desc *d, unsigned generation)
{
    assert(d->s == ACTIVE);
    if (generation != d->generation) {
        puts("stale completion rejected");
        return;
    }
    d->s = COMPLETE;
}
static void reclaim(struct desc *d, int hw_quiesced, int callbacks_drained)
{
    assert(d->s == COMPLETE);
    assert(hw_quiesced && callbacks_drained);
    d->s = FREED;
}
int main(void)
{
    struct desc d = { .s = PREPARED, .generation = 7 };
    submit(&d, 41);
    issue(&d);
    complete(&d, 6);
    assert(d.s == ACTIVE);
    complete(&d, 7);
    reclaim(&d, 1, 1);
    puts("descriptor lifecycle model complete");
    return 0;
}
```

```sh
cc -std=c11 -Wall -Wextra -Werror desc_model.c -o desc_model
./desc_model
```

Expected output:

```text
stale completion rejected
descriptor lifecycle model complete
```

This is a sequential ownership model, not a concurrent kernel test. It deliberately treats hardware quiescence and callback drain as explicit proof inputs. It does not test real virt-dma locks, IRQ context, DMA mapping, MMIO or reset behavior.

## Observability and validation strategy

Instrument independent events: prep result, cookie assignment, queue depth, engine assignment, descriptor publish, IRQ status/ack, hardware identity, residue, cookie completion, callback entry/exit, terminate request, synchronize completion and PM reference transitions.

Recommended experiments:

1. KUnit: legal/illegal state transitions, cookie wrap comparisons, duplicate completion rejection, queue rollback after allocation failure and generation mismatch.
2. KUnit or provider-local tests: active descriptor plus terminate; callback pending plus synchronize; two vchans competing for one engine.
3. DMAengine test client: repeated memcpy/SG where hardware safely supports it; compare data and error counts.
4. Fault injection: allocation failure at each acquisition step, delayed IRQ, missing completion, reset during transfer and PM resume failure.
5. Stress: parallel clients, cyclic stream start/stop loops, runtime suspend/resume, module unbind and hot-unplug where supported.
6. Diagnostics: lockdep, KASAN, KCSAN, DMA API debug, IOMMU fault logs, ftrace/tracepoints and IRQ latency histograms.
7. Hardware: correlate descriptor generation/index with controller status, IOMMU requester/IOVA and interconnect/clock state. Hardware-specific stop/idle proof must come from the controller specification and measured behavior.

A passing memcpy test does not prove cyclic audio, abort, reset, cache coherency or remove safety.

## Exercises

- **Beginner:** Explain why cookie, provider descriptor and hardware ring slot are distinct identities.
- **Intermediate:** Add SG segment validation and a complete reverse-order failure-unwind table to a hypothetical provider.
- **Advanced:** Design residue reporting for a linked-list engine that reports current descriptor plus byte offset but has no total queued-byte counter.
- **Advanced:** Implement a KUnit state-machine test plan for duplicate IRQ, terminate during completion and callback re-entry.
- **Staff:** Two virtual channels share one physical engine and PM domain. Design fairness, runtime-PM references, reset generation and remove synchronization; state which properties are proven by software and which require hardware guarantees.

## Six learning paths: placement

1. **Kernel foundations:** C object lifetime, locking, memory ordering and execution context.
2. **Architecture and core:** DMA address translation, IOMMU, cache and interrupt architecture.
3. **Device/driver engineering:** provider registration, channel resources, descriptors, IRQ and PM.
4. **Multimedia/SoC:** cyclic PCM, DSP data plane, SPI/UART and NoC/interconnect budgets.
5. **Firmware and virtualization:** firmware-owned DMA queues, remote reset and isolation.
6. **Observability/testing/upstream:** KUnit, DMAengine test client, fault injection, tracing and review.

Driver lifecycle capstone extension: implement a mock provider state machine, add failure injection at every allocation/mapping step, prove terminate/synchronize/remove ordering, then port the design to a real controller only after its descriptor/IRQ/reset specification is available.

## References

Use the v7.4-rc6 source map above, then inspect the target provider's binding, hardware manual, errata, MAINTAINERS entry and recent subsystem review history. For an SoC audio controller, follow the client from ASoC PCM setup through DMAengine submission, controller IRQ, period notification and XRUN. For PCIe, distinguish endpoint bus-master quiescence from host-side descriptor bookkeeping. For DSP firmware, distinguish RPMsg control-plane reset from actual DMA data-plane stop.

**Validation statement:** The commands and expected output above are instructional. This lesson's C11 program was not compiled or executed in this run. No kernel build, DMAengine test-client, KUnit, kselftest, DMA API debug, sanitizer, physical controller, audio, SPI/UART, IOMMU, PM or reset test is claimed. Local git blame and complete lore-thread archaeology remain unverified.
