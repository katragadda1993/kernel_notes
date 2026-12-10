# Lesson 110 — DMAengine Provider Internals: Virtual Channels, Completion, Termination and Recovery

**Level:** Advanced → Staff Engineer | **Date:** 2026-12-10 06:10 IST | **Source baseline:** Linux v7.4-rc6

## Learning objectives

1. Explain provider/client responsibilities and the DMAengine ownership boundary.
2. Trace channel acquisition, configuration, descriptor preparation, submission, issue-pending and completion.
3. Distinguish a DMAengine cookie from a hardware descriptor index or firmware transaction ID.
4. Design virtual-channel scheduling over fewer physical engines.
5. Implement safe termination/synchronization and reason about callback context.
6. Diagnose starvation, lost completion, stale callback, reset and runtime-PM races.
7. Define tests that establish descriptor and buffer lifetime rather than merely proving an API returned success.

## Motivation and history

DMA controllers differ: some have per-channel registers, some share request muxes, some fetch linked descriptors, and some expose only a small number of physical engines. A peripheral client should express transfer intent without duplicating controller register programming, interrupt protocol and descriptor encoding.

DMAengine provides that boundary. The provider owns controller-specific channel allocation, descriptor encoding, hardware programming, IRQ handling and residue/status reporting. The client owns peripheral protocol, payload mapping/lifetime, submission policy and interpretation of completion. Neither side silently inherits the other's responsibilities.

**Documented fact:** the provider guide defines capabilities, dma_device operations, descriptor lifecycle and termination/synchronization expectations. **Observed API behavior:** dmaengine_submit() queues a prepared descriptor and returns a cookie; dma_async_issue_pending() makes queued work eligible to run. **Engineering interpretation:** a cookie is software accounting, not proof that hardware fetched or completed a descriptor.

## Architecture and data flow

~~~text
Peripheral client (ASoC / SPI / UART / memcpy)
  dma_request_chan() -> dma_chan
  dmaengine_slave_config()
  prep_*() -> async_tx_descriptor
  callback -> submit(cookie) -> issue_pending()
                                  |
                                  v
                         DMAengine core
                    cookie/status/capability helpers
                                  |
                                  v
                     Provider dma_device ops
              virtual-channel queue / scheduler / PM
                                  |
                                  v
                 physical channel + hardware ring
                                  |
                     descriptor fetch / payload DMA
                                  |
                       IRQ/status/residue update
                                  |
                     provider completion dispatch
                                  |
                          client callback
~~~

### Provider/client responsibility matrix

| Concern | Provider | Client |
|---|---|---|
| Channel registers and request mux | Owns | Describes slave config/request |
| Descriptor format and hardware queue | Owns | Requests transfer geometry |
| Payload mapping | Follow documented provider contract | Owns mapping and buffer lifetime |
| Cookie/status accounting | Implements provider hooks | Uses cookie/status |
| IRQ and hardware completion | Owns | Callback consumes completion |
| Peripheral FIFO semantics | Implements controller side | Chooses direction, width, burst |
| Teardown | Stops hardware and drains provider callbacks | Stops submissions and drains client consumers |

Do not assume every provider maps payloads identically. Read its prep implementation and the client guide before deciding who maps or unmaps a buffer.

## Client call path

1. dma_request_chan(dev, name) resolves the named channel through firmware/DT mapping and provider registration. Missing providers may defer probe. Preserve -EPROBE_DEFER; do not turn it into a permanent optional-channel failure unless the function is genuinely optional.
2. dmaengine_slave_config(chan, cfg) passes peripheral address, bus width, burst and direction-related configuration to provider device_config. Validate width, alignment and controller constraints.
3. dmaengine_prep_slave_sg(), dmaengine_prep_dma_cyclic() or another prep helper asks the provider to construct a descriptor. NULL means preparation failed; no cookie exists yet.
4. Set callback and callback parameter before submission. Callback context must remain alive until the provider guarantees it cannot run again.
5. dmaengine_submit(desc) transfers descriptor ownership to the DMAengine/provider queue and returns a cookie. The client must not free or mutate the descriptor after submit unless the documented reuse contract permits it.
6. dma_async_issue_pending(chan) asks the provider to start queued work. It is not a completion wait.
7. Completion updates provider cookie/status state and invokes the callback according to provider/core rules. The callback must be short and obey its execution-context constraints. Defer sleepable work.
8. Query residue/status only with documented accuracy and granularity. Never assume sample-accurate position unless the provider guarantees it.

## Provider implementation model

The provider registers struct dma_device with capability bits, channel list, directions, copy alignment and operation callbacks. Each exposed struct dma_chan has provider-private state, commonly embedded in a provider-specific channel object. A descriptor embeds struct dma_async_tx_descriptor, carries hardware metadata and is linked into pending/active/completed queues.

Typical operations:

- device_alloc_chan_resources / device_free_chan_resources: allocate and release per-channel resources.
- device_prep_slave_sg / device_prep_dma_cyclic / device_prep_dma_memcpy: validate and prepare descriptors.
- device_issue_pending: move queued descriptors toward hardware execution.
- device_tx_status: report cookie completion and residue.
- device_terminate_all: abort pending/active work; may be atomic and must not sleep.
- device_synchronize: wait until terminated hardware no longer accesses descriptors/buffers and callbacks are no longer running or scheduled.

The distinction is deliberate: termination may be asynchronous; synchronization is the barrier that drains outstanding activity. A provider that returns from terminate while hardware still owns a descriptor must not let the client free backing memory until synchronize establishes safety.

## Cookie accounting is not hardware identity

A cookie is a channel-scoped software completion token. Hardware may use ring slots, descriptor addresses, linked-list pointers or internal tags. A correct provider maps hardware completion back to the submitted cookie and handles wraparound with DMAengine cookie helpers. Do not compare cookies as unbounded integers or use them as globally unique transaction IDs.

For a multi-queue controller, protect channel-local accounting against concurrent IRQ and submit paths. The lock covers software queue/cookie transitions, but must not be held while invoking a callback that can re-enter the client or DMAengine.

## Virtual channels over physical engines

Assume eight logical clients share two physical engines.

| Design | Strength | Cost / failure mode |
|---|---|---|
| Static channel-to-engine mapping | Predictable latency, simple locking | Idle engines can coexist with queued work elsewhere |
| Work-conserving scheduler | Better utilization and throughput | Fairness, preemption and queue-state complexity |
| Priority + weighted round robin | Can protect audio deadlines | Requires bounded service and starvation analysis |
| Hardware queue per virtual channel | Isolation and simpler accounting | Hardware may lack enough queues; SRAM/IRQ cost |

A scheduler must specify request compatibility (direction/request line/width), engine ownership, priority, descriptor quantum, fairness, preemption support, queue depth and behavior when a high-priority request arrives during a non-preemptible transfer. Do not promise preemption if hardware cannot stop at a safe boundary.

A low-latency cyclic audio stream may need a reserved engine or bounded service latency. Bulk memcpy/storage may prefer throughput and batching. A global FIFO can cause priority inversion when a long non-preemptible transfer blocks a short PCM deadline.

## IRQ and completion execution context

The provider IRQ path typically acknowledges status, identifies completed descriptors, updates cookie state, moves descriptors to a completed list and dispatches callbacks according to the implementation. Callback context is provider-specific: inspect the provider and documentation; never infer all callbacks run in hard IRQ or tasklet context.

Hard IRQ constraints include no sleeping, blocking IPC, mutex acquisition or sleepable runtime-PM resume. An atomic-context callback should record bounded state and queue work for sleepable operations. Calling synchronous termination from a callback that termination waits for is a self-deadlock.

## Termination and synchronize contract

A robust client teardown sequence:

1. Block new submissions and prevent new callbacks from being armed.
2. Call dmaengine_terminate_async() where appropriate.
3. Call dmaengine_synchronize() from a context that may sleep, after asynchronous termination.
4. Drain client work items and callback-to-work handoffs.
5. Only then unmap/free buffers, release channel resources and destroy callback context.

dmaengine_terminate_sync() is context-sensitive. Do not call it from atomic context, from a callback it waits for, or while holding a lock required by provider completion. The provider must ensure hardware no longer accesses descriptors before synchronization returns.

A timeout is not proof of hardware stop. If the controller cannot confirm idle, use documented reset/isolation and quarantine memory until bus-master access is impossible.

## Non-obvious engineering challenges

### IRQ races with virtual-channel reassignment

A completion IRQ can race queue removal, engine reassignment and a new submission. Use explicit channel/engine states and a lock/atomic protocol covering ownership transfer. A generation can reject stale software completions but cannot prevent a late hardware write into reused descriptor memory.

### Reset during descriptor prefetch

Hardware may have prefetched descriptors before software clears its queue. Reset must cover the DMA engine and bus-master path; a peripheral reset alone may not. Establish ordering between stop request, idle indication, IRQ synchronization, reset assertion, IOMMU unmap and memory reuse. If hardware documentation does not guarantee the sequence, safe reclamation cannot be claimed.

### Runtime PM with queued work

A virtual channel can have queued descriptors while the physical engine is suspended. The provider must acquire/retain the relevant PM reference before register access and release it only when hardware and IRQ/completion work are quiescent. Never take a sleepable PM reference under a spinlock. Define whether issue_pending resumes synchronously, queues resume work or requires the client to hold a PM reference.

### Callback lifetime extends into client work

A callback may queue work that outlives the callback itself. Synchronizing DMAengine callbacks is insufficient if client work still references runtime state. Prevent new producers, then cancel/flush work without holding locks needed by workers.

## Error handling and common failures

- NULL prep descriptor: reject transfer and unwind mappings; never submit an uninitialized descriptor.
- Invalid slave config: validate address, width, burst, direction and alignment; fail early.
- Channel request deferral: preserve -EPROBE_DEFER and avoid dependency cycles.
- Cookie timeout: inspect hardware status, IRQ mask/ack, queue linkage and clock/reset state before retry.
- Wrong residue: document provider granularity; do not use stale residue as exact PCM pointer.
- Double completion: make descriptor state transition one-way and test duplicate IRQ/status.
- Terminate hang: inspect callback re-entry, lock inversion and synchronize semantics.
- Stale DMA after reset: prove bus-master quiescence before unmap/free; software queue-empty is insufficient.
- Starvation: measure per-channel wait and deadline misses; add bounded scheduling, not an unreviewed priority shortcut.

## SoC integration

- **ASoC PCM:** cyclic DMA periods feed ALSA period accounting. A provider callback should not issue blocking RPMsg commands to a DSP. Keep control and data planes separate.
- **SPI:** TX/RX may need paired channels; partial acquisition must unwind. Chip-select timing and FIFO thresholds remain SPI-controller responsibilities.
- **UART:** RX cyclic DMA coexists with idle/timeout detection and partial-period residue; userspace latency includes TTY delivery.
- **PCIe endpoint:** provider reset and PCIe function reset may be different domains. AER recovery must quiesce both client and DMA engine.
- **NoC/interconnect:** bandwidth votes may be required before high-rate DMA and must remain active through final completion, not merely until the doorbell.

## Pinned upstream source archaeology (Linux v7.4-rc6)

- [DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/client.rst)
- [DMAengine core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/dmaengine.c)
- [DMAengine public API/structures](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dmaengine.h)
- [DMA provider implementations and virtual-channel helpers](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/dma)
- [DMA API ownership rules](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA mapping implementation](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/dma)

Read dmaengine_terminate_async() and dmaengine_synchronize() beside provider device_terminate_all and device_synchronize. The provider guide requires synchronization to ensure no descriptor memory access and no outstanding completion callback remains.

## Runnable lab — virtual-channel scheduler and termination model

Save as vc_sched.c. This deterministic policy model has two physical engines and three virtual channels. It illustrates queue assignment and an asynchronous-terminate/synchronize boundary; it is not a hardware driver.

~~~c
#include <assert.h>
#include <stdio.h>

enum state { IDLE, QUEUED, ACTIVE, DONE, STOPPING };
struct vc { const char *name; enum state s; unsigned pending, done; };
static struct vc v[] = {
    { "audio", QUEUED, 2, 0 },
    { "spi", QUEUED, 2, 0 },
    { "bulk", QUEUED, 3, 0 },
};
static int owner[2] = { -1, -1 };

static void dispatch(void)
{
    for (int e = 0; e < 2; e++) {
        if (owner[e] != -1) continue;
        for (int i = 0; i < 3; i++) {
            int already_active = (owner[0] == i || owner[1] == i);
            if (v[i].pending && v[i].s != STOPPING && !already_active) {
                owner[e] = i; v[i].pending--; v[i].s = ACTIVE;
                printf("engine%d start %s\n", e, v[i].name);
                break;
            }
        }
    }
}
static void complete(int e)
{
    assert(owner[e] >= 0);
    int i = owner[e]; owner[e] = -1; v[i].done++;
    v[i].s = v[i].pending ? QUEUED : DONE;
    printf("complete %s count=%u\n", v[i].name, v[i].done);
}
static void terminate_async(int i)
{
    v[i].s = STOPPING; v[i].pending = 0;
    for (int e = 0; e < 2; e++)
        if (owner[e] == i) owner[e] = -1;
    puts("terminate requested (not yet synchronized)");
}
static void synchronize(int i, int callbacks_drained)
{
    assert(callbacks_drained);
    for (int e = 0; e < 2; e++) assert(owner[e] != i);
    puts("synchronize: no engine owner and callbacks drained");
    v[i].s = IDLE;
}
int main(void)
{
    dispatch(); complete(0); dispatch();
    terminate_async(1); synchronize(1, 1);
    dispatch(); complete(0); complete(1);
    puts("model complete");
    return 0;
}
~~~

Build/run:

~~~sh
cc -std=c11 -Wall -Wextra -Werror vc_sched.c -o vc_sched
./vc_sched
~~~

Expected output:

~~~text
engine0 start audio
engine1 start spi
complete audio count=1
engine0 start audio
terminate requested (not yet synchronized)
synchronize: no engine owner and callbacks drained
engine1 start bulk
complete audio count=2
complete bulk count=1
model complete
~~~

The model forcibly clears engine ownership on terminate only as an abstract stop-request transition. A real provider must not do this until its hardware stop protocol supports it. It omits prefetch, concurrent IRQs, real callbacks, PM and DMA mapping. Expected output is not a test result.

## Debugging and observability

1. Record per-channel cookie, submit/issue timestamps, engine assignment, hardware descriptor index and completion timestamp.
2. Trace IRQ status/ack, residue, cookie transition and callback dispatch separately.
3. Count queue depth, maximum wait, timeout, terminate duration, duplicate completion and starvation.
4. Use tracepoints/dynamic debug; avoid printk in high-rate IRQ paths.
5. Run DMAengine test client where supported; add KUnit tests for queue/cookie/virtual-channel state.
6. Inject prep/allocation failure, IRQ delay, duplicate completion, terminate during active transfer and reset while pending.
7. Run lockdep, KASAN and KCSAN; stress remove/unbind, runtime suspend/resume and multi-channel load.
8. On hardware correlate provider traces with interconnect/clock votes, IOMMU faults and peripheral FIFO status.

## Exercises

- **Beginner:** Draw the client API sequence and identify descriptor ownership before and after submit.
- **Intermediate:** Add per-channel priorities and a maximum consecutive service quantum; show bulk cannot starve audio.
- **Advanced:** Design a provider for eight virtual channels and two physical engines. Specify locking, PM references, IRQ dispatch, cookie wrap and termination.
- **Staff:** A callback triggers remove while another channel shares the physical IRQ. Propose teardown and a KUnit/fault-injection matrix proving no callback accesses freed state.

## References

Read the pinned v7.4-rc6 provider/client documentation and the actual provider driver for the target controller. Generic virtual-channel helpers do not replace understanding hardware stop, prefetch, residue and IRQ semantics.

**Validation status:** source and expected output are documented; no compilation/execution is claimed. No kernel build, DMAengine test client, physical controller, audio/SPI/UART transfer, runtime-PM, reset, KUnit, kselftest, KASAN or KCSAN run was performed. Local git log/blame and full lore archaeology were not available.


## Upstream case study — DMAengine fix pull bb13fcd7 (merged mainline)

A relevant provider fix pull is present in Linus's mainline history: [merge bb13fcd7f4385fdf64340e5561a26bd951bc3d78](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), titled dmaengine-fix-7.4. Its merge message describes error-handling/resource-leak fixes in STM32 and Renesas R-Car DMA drivers plus an IDXD minor-number cleanup.

Three instructive diffs:

1. **R-Car descriptor mapping lifetime:** [0ca154b10168d8874b871edf5510640c51b326c3](https://github.com/torvalds/linux/commit/0ca154b10168d8874b871edf5510640c51b326c3) adds dma_descriptor_unmap() in both the threaded completion path (before cookie completion) and channel reinitialization/termination cleanup. The commit message explains that missed unmaps can exhaust IOVA space or SWIOTLB bounce resources and later cause dma_map_* failures. Old behavior leaked mappings on those paths; new behavior releases descriptor-associated mappings before descriptor completion/recycling. Driver impact: descriptor lifetime is also DMA mapping lifetime. Validation should stress repeated completion, terminate/reinit, IOMMU and SWIOTLB configurations, and mapping-failure recovery. Backport carefully: preserve the provider's exact descriptor lifecycle and ensure no later hardware access.
2. **R-Car runtime-PM reference accounting:** [d3c108c095712a3b7eab292ef7ea9a57ff5cd5d7](https://github.com/torvalds/linux/commit/d3c108c095712a3b7eab292ef7ea9a57ff5cd5d7) replaces pm_runtime_get_sync() with pm_runtime_resume_and_get(). The commit message explains that get_sync increments the usage counter even when resume fails, so the failure path could leak a usage reference. The replacement keeps the counter balanced on failure. Impact: failed channel resource allocation must unwind PM state exactly once; validate injected resume failures and subsequent suspend eligibility.
3. **STM32 MDMA suspend failure unwind:** included in the merge diff, [bb13fcd7...](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78). When an active channel prevents suspend, the failure path now calls pm_runtime_put_sync() before returning -EBUSY. Impact: failure returns must balance acquired PM references. Validate repeated suspend veto/resume cycles and usage-count balance.

The same merge also frees an IDA minor number if IDXD cdev setup fails. This is a general partial-initialization lesson: every acquired namespace/resource identifier needs an unwind path.

**Classification:** these are merged-mainline fixes, not a claim that every fix is present in a particular stable/LTS backport. The kernel.org release index still labels 7.4-rc6 as the current RC; exact tagged-release inclusion and stable backports were not separately proven here.

**Engineering interpretation:** the changes reinforce three independent lifetime ledgers—DMA mapping, runtime-PM usage reference and allocated device number. Descriptor completion must not be mistaken for unmapping unless the provider's descriptor helper contract explicitly performs that release. PM reference balance is a resource invariant even when hardware refuses suspend. This cluster is evidence of concrete fixes in one pull, not proof of a multi-release trend.
