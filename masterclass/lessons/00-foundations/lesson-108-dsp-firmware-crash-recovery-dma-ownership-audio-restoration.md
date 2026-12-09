# Lesson 108 — DSP Firmware Crash Recovery, DMA Ownership and Audio Pipeline Restoration

**Level:** Advanced → Staff / subsystem engineer  
**Date:** 2026-12-10 04:14 IST  
**Source baseline:** Linux v7.4-rc6 tag `292ac9b693fa0ccb541abb54c60a8507507ce364`; verify every symbol against the target vendor tree.  
**Prerequisites:** Lessons 26–27, 67, 107; DMA API, IOMMU, IRQ/workqueues, runtime PM, remoteproc, RPMsg, ALSA PCM and ASoC.  
**Validation status:** Source-driven lesson and deterministic C11 recovery-policy model. No DSP, firmware, DMA engine or audio hardware was exercised.

## 1. Learning objectives

You will be able to:

1. Construct a failure-safe DSP recovery state machine from crash detection through stream restoration.
2. Distinguish remote CPU reset from proof that its bus-master DMA has stopped.
3. Define buffer ownership across Linux, DMA hardware and remote firmware.
4. Prevent stale IRQ, workqueue and RPMsg completions from crossing a firmware restart.
5. Coordinate remoteproc, mailbox, IOMMU, clocks/resets, ASoC and ALSA lifetimes.
6. Design recovery observability, fault injection and KUnit tests with falsifiable acceptance criteria.

## 2. Why this is difficult

A DSP crash is not just a failed RPC. It can leave several independently progressing agents: an application CPU, a DMA engine, an interrupt controller, a firmware scheduler, a shared-memory queue and ALSA's period accounting. The DSP may stop executing while a DMA engine continues fetching descriptors. Conversely, a DSP reset may also reset a peripheral or interrupt source, making a completion interrupt disappear.

The historical architectural separation matters:

- remoteproc owns remote-processor lifecycle and crash reporting.
- DMAengine / DMA API describe host-side DMA resources and mappings.
- RPMsg is a control/message transport, not proof of sample-buffer ownership.
- ASoC models CPU DAI, codec DAI, platform and machine relationships.
- ALSA PCM owns user-visible stream state, period notification and XRUN semantics.

Do not assume one framework can infer another framework's hardware quiescence.

## 3. The recovery state machine

A conservative conceptual state machine is:

`RUNNING → DETECTED → QUIESCING → DMA_SAFE → IPC_INVALIDATED → RESETTING → BOOTING → REBINDING → STREAMS_RESTORED`

Any failed proof moves to `QUARANTINED`, not directly to `RUNNING`.

- **DETECTED:** record crash reason, firmware generation, active stream IDs and outstanding requests.
- **QUIESCING:** reject new PCM starts and control commands; stop queue submissions.
- **DMA_SAFE:** obtain a hardware-specific guarantee that no descriptor fetch or payload access can continue. A timeout or remoteproc state transition alone is insufficient unless platform documentation defines that guarantee.
- **IPC_INVALIDATED:** prevent old callbacks from completing new requests; cancel/flush work and retire transactions exactly once.
- **RESETTING/BOOTING:** sequence reset, clocks, regulators, power domains and firmware authentication using platform-defined ordering.
- **REBINDING:** rediscover RPMsg services, renegotiate protocol version/capabilities and allocate fresh stream identities.
- **STREAMS_RESTORED:** rebuild DAI/DSP configuration and DMA rings, then permit userspace restart or controlled auto-restart policy.

This is a design model, not a universal upstream remoteproc state sequence.

## 4. Buffer ownership: the non-negotiable invariant

For each descriptor and payload, document exactly one owner at a time:

| State | Owner | Required rule |
|---|---|---|
| Prepared | Linux driver | Firmware/device must not fetch it |
| Published | DMA device / DSP | CPU must not modify device-owned fields |
| Completed | Linux after validated completion | Completion must match current generation and descriptor |
| Quarantined | Recovery coordinator | Do not recycle until DMA access is impossible |
| Reclaimed | Linux allocator | Safe to unmap/free/reuse |

Use the DMA API correctly. CPU virtual, physical and DMA addresses are different domains. Streaming mappings require the appropriate `dma_sync_*_for_device()` and `dma_sync_*_for_cpu()` transitions when the mapping is not coherent; coherent allocation removes cache-maintenance requirements but not ordering, ownership or lifetime requirements.

Pinned source references:

- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [remoteproc core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_core.c)
- [remoteproc ELF loader](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_elf_loader.c)
- [RPMsg core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/rpmsg_core.c)
- [virtio RPMsg transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/virtio_rpmsg_bus.c)
- [ASoC PCM core](https://github.com/torvalds/linux/blob/v7.4-rc6/sound/soc/soc-pcm.c)
- [ALSA PCM core](https://github.com/torvalds/linux/blob/v7.4-rc6/sound/core/pcm_native.c)

## 5. Call-path and API reasoning

A typical implementation has platform-specific entry points, but the responsibilities should be traceable:

1. Hardware watchdog, mailbox notification or remoteproc crash IRQ identifies the fault.
2. Hard IRQ does only bounded acknowledgement/capture; it schedules threaded IRQ or work when recovery can sleep.
3. Recovery coordinator changes the generation and blocks new requests under a short state lock.
4. Stop PCM/DAI activity using the driver's supported ALSA/ASoC shutdown path; do not call sleeping operations from hard IRQ.
5. Stop DMA submissions, mask/synchronize relevant IRQs, drain callbacks and obtain a documented hardware idle/reset guarantee.
6. Cancel/flush work outside locks needed by that work. Never wait for a worker while holding a lock the worker must acquire.
7. Invalidate RPMsg transaction table and endpoints; late replies must fail generation and transaction checks.
8. Invoke remoteproc/platform reset and boot operations through the framework's supported lifecycle, not ad-hoc register writes that race framework state.
9. Recreate channels and reinitialize firmware services, DAI configuration and DMA rings.
10. Publish recovered state only after all prerequisites succeed.

Useful APIs to inspect in the target tree include `rproc_report_crash()`, `rproc_boot()`, `rproc_shutdown()`, RPMsg send/endpoint APIs, `dma_map_single()`, `dma_unmap_single()`, `dma_sync_*()`, `synchronize_irq()`, `cancel_work_sync()`, `snd_pcm_stop_xrun()` and ASoC DAI trigger/prepare callbacks. Exact availability, context and ownership must be verified at the pinned version; do not transplant a call sequence from a different kernel release.

## 6. Restart epochs and exactly-once completion

Assign a monotonically increasing generation to each firmware instance. A request key is `(generation, transaction_id)`; a completion is accepted only if both match a live request. On crash, atomically advance the generation before allowing new work. Retire old requests exactly once and wake waiters with a defined error such as `-EPIPE` or `-ESHUTDOWN`, chosen consistently with the client contract.

Generation checks prevent stale control messages from mutating new state. They do **not** stop DMA. DMA quiescence and IPC identity are separate proofs.

## 7. Three non-obvious failure-first challenges

### A. DSP stopped, DMA still alive

A remote CPU reset may not reset an independent DMA controller or fabric master. If a descriptor ring remains reachable, hardware can fetch a descriptor after Linux frees it. Use documented reset-domain topology, bus-master disable/idle status, IOMMU containment and, if proof is unavailable, quarantine buffers. Do not invent a universal “reset means DMA stopped” guarantee.

### B. Lost completion during reset

Masking or resetting an interrupt source can discard the final period completion. ALSA's period pointer and hardware residue may disagree. Decide whether the stream becomes XRUN, is stopped and restarted, or can be reconstructed. Never synthesize period callbacks merely to make userspace progress.

### C. Late callback after object teardown

An IRQ thread, RPMsg callback, delayed work or timer may retain a pointer to a stream object. Use reference/lifetime rules, generation validation and synchronized teardown. Do not hold a spinlock while waiting for work that needs the same lock.

### D. Cache and IOMMU state survive on different timelines

A remote processor may retain stale IOVA or cache lines across reset. Rebuild mappings only after device quiescence; verify IOMMU detach/reattach ordering, IOTLB invalidation completion and architecture cache maintenance. Coherent memory is not a substitute for ownership.

### E. Firmware restarts but service contract changes

New firmware may expose different RPMsg names, capabilities, sample formats or ABI versions. Negotiate version/capability before reusing cached topology. Fail closed on incompatible protocol rather than interpreting old structures with new semantics.

## 8. Alternative recovery designs

**Design A — Full DSP/stream teardown and explicit userspace restart.** Simpler ownership boundary, fewer hidden state transitions and easier validation; increases audible outage and application complexity.

**Design B — Transparent stream reconstruction.** Better UX and potentially shorter downtime; requires a complete snapshot of formats, routes, clocks, DMA state and firmware state. It can silently lose samples or duplicate period notifications if state is incomplete.

A third option is a platform-level reset domain shared by DSP and DMA. It may provide a strong quiescence boundary but can disrupt unrelated clients, increase power/latency cost and be unacceptable when multiple processors share the domain. Upstreamable design should use generic lifecycle primitives and explicit platform guarantees rather than broad vendor register pokes.

## 9. Runnable lab — recovery policy model (userspace only)

Save as `recovery_model.c`:

```c
#include <stdbool.h>
#include <stdio.h>

enum state { RUNNING, DETECTED, QUIESCING, DMA_SAFE,
             RESETTING, BOOTING, REBINDING, RESTORED, QUARANTINED };

struct recovery {
    enum state state;
    unsigned generation;
    bool dma_quiesced;
    bool ipc_invalidated;
};

static bool advance(struct recovery *r, enum state next)
{
    if (next == DMA_SAFE && !r->dma_quiesced)
        return false;
    if (next == RESETTING && !r->ipc_invalidated)
        return false;
    r->state = next;
    return true;
}

int main(void)
{
    struct recovery r = { .state = RUNNING, .generation = 7 };

    r.state = DETECTED;
    ++r.generation; /* invalidate old control transactions */
    (void)advance(&r, QUIESCING);

    if (advance(&r, DMA_SAFE)) {
        puts("ERROR: accepted DMA_SAFE without quiescence");
        return 1;
    }
    puts("unquiesced DMA rejected");

    r.dma_quiesced = true;
    if (!advance(&r, DMA_SAFE))
        return 2;
    r.ipc_invalidated = true;

    if (!advance(&r, RESETTING) ||
        !advance(&r, BOOTING) ||
        !advance(&r, REBINDING) ||
        !advance(&r, RESTORED))
        return 3;

    printf("recovery complete generation=%u state=%d\n",
           r.generation, r.state);
    return 0;
}
```

Build/run:

```sh
cc -std=c11 -Wall -Wextra -Werror -O2 recovery_model.c -o recovery_model
./recovery_model
```

Expected output:

```text
unquiesced DMA rejected
recovery complete generation=8 state=7
```

This model checks two policy gates only. It has no threads, memory ordering, IRQs, DMA hardware, IOMMU, firmware or ALSA; passing it does not validate a driver.

## 10. Debugging playbook

**Symptom: audio never resumes after DSP reboot**
- Capture remoteproc state/crash reason and firmware generation.
- Verify RPMsg name-service reappearance and protocol negotiation.
- Check DAI startup/prepare/trigger ordering, clock/reset/regulator state and interconnect vote.
- Inspect DMA ring base, producer/consumer indices, residue and IRQ enable state.
- Compare ALSA XRUN and period tracepoints with firmware logs.

**Symptom: IOMMU faults after restart**
- Record requester ID, IOVA, access type, mapping lifetime and reset epoch.
- Check old descriptor fetches, stale firmware addresses, IOTLB invalidation and domain attachment.
- Do not “fix” by disabling the IOMMU.

**Symptom: rare use-after-free on unplug**
- Trace IRQ disable + `synchronize_irq()`, callback unregister, work cancellation, endpoint destruction and final reference drop.
- Use KASAN for memory lifetime, KCSAN for races and lockdep for lock ordering.

## 11. Observability and validation

Record one correlation tuple per stream: firmware generation, stream ID, ALSA substream, DMA channel, descriptor index, transaction ID and monotonic timestamp. Include crash reason, IRQ counts, queue occupancy, DMA residue, IOMMU faults, clock rate, interconnect vote and PM state. Avoid high-rate printk in the audio path; use tracepoints or bounded trace buffers and report dropped events.

Test plan:
- KUnit: state transition gates, generation matching, exactly-once completion, malformed response and rollback.
- kselftest: userspace-visible XRUN/restart contract and repeated open/start/stop.
- KASAN: callback/object lifetime; KCSAN: concurrent crash/completion; lockdep: lock inversion.
- Fault injection: crash before/after descriptor publication, lost mailbox interrupt, late RPMsg reply, reset timeout, IOMMU map failure, clock enable failure and remove during recovery.
- Stress: multiple PCM streams, suspend/resume, repeated firmware restart and concurrent control traffic.
- Hardware acceptance: demonstrate DMA idle before buffer reuse, no stale IOVA access, no double period notification and bounded recovery latency. Publish raw traces and exact firmware/kernel/config identity.

## 12. Common mistakes

- Treating remoteproc `offline` as proof that every DMA master is idle.
- Freeing coherent memory immediately after a timeout.
- Reusing transaction IDs without generation identity.
- Calling sleepable PM/reset operations from hard IRQ.
- Holding a spinlock across `cancel_work_sync()` or a blocking RPMsg send.
- Restarting firmware without renegotiating service ABI.
- Reporting a successful audio recovery when only RPMsg control traffic works.
- Assuming a cache-coherent interconnect removes descriptor ordering requirements.

## 13. Exercises

**Beginner:** Draw ownership states for one cyclic PCM buffer and mark every CPU/device transition.

**Intermediate:** Extend the C model with duplicate completion rejection and a timeout path to QUARANTINED. Add tests for every illegal transition.

**Advanced:** Design a multi-stream recovery coordinator with per-stream generations, DMA quiescence proof, shared reset-domain impact and a policy for partial stream restoration. Explain what evidence would falsify your design.

## 14. References

- [remoteproc framework documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/staging/remoteproc.rst)
- [RPMsg framework documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/staging/rpmsg.rst)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [ALSA PCM documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/sound)
- [ASoC documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/sound/soc)
- [Kernel memory barriers, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/wrappers/memory-barriers.rst)

**Evidence labels:** API/source links are pinned references; state-machine and epoch recommendations are engineering design guidance; DMA stop/reset semantics are platform-specific and must be proven from SoC documentation and hardware tests.
