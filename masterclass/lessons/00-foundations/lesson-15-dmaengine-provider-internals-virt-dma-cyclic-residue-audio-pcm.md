# Lesson 15 — DMAengine Provider Internals, virt-dma, Cyclic DMA, Descriptor Rings, Residue and Audio PCM

**Stage:** DMA and driver-framework internals  
**Duration:** 60 minutes  
**Source baseline:** Linux **v7.4-rc5**  
**Prerequisites:** Lessons 08 (execution contexts and synchronization), 12–14 (allocators, NUMA/DMA constraints, DMA API/IOMMU)  
**Lab:** `lesson-15-dmaengine-provider-lab/`

> This lesson moves from the DMAengine client side (Lesson 14) to the controller-provider side. It explains how a DMA controller driver advertises capabilities, owns hardware descriptors, reports progress, dispatches callbacks and survives termination/removal races.

## 60-minute plan

| Time | Work |
|---|---|
| 00–05 | Recap DMA address/ownership rules and learning objectives |
| 05–15 | DMAengine architecture, provider registration and channel contract |
| 15–27 | Descriptor lifecycle, cookies, queue states and virt-dma |
| 27–37 | IRQ completion, callbacks, residue and error handling |
| 37–47 | Cyclic DMA and ALSA PCM period/pointer integration |
| 47–55 | Termination, synchronization, remove/PM races and lab |
| 55–60 | Knowledge check and next steps |

## 1. Learning objectives and engineering motivation

By the end, you should be able to:

1. Explain the responsibilities of a DMAengine provider versus a client.
2. Initialize a `dma_device`, advertise only real hardware capabilities and register it safely.
3. Trace a descriptor through preparation, submission, issue, hardware execution, completion and retirement.
4. Explain how `virt-dma` centralizes cookies, descriptor queues and deferred callbacks.
5. Implement a correct `device_tx_status()` for active and queued descriptors.
6. Distinguish one-shot scatter-gather transfers from cyclic period transfers.
7. Explain how ALSA's generic DMAengine PCM helper uses cyclic DMA and residue.
8. Prove that termination and channel removal cannot free memory still reachable by DMA hardware, an IRQ or a callback.

### Why this framework exists

The DMAengine provider documentation records the historical progression: DMA controllers first served asynchronous memory-to-memory operations (copy, XOR, RAID parity and similar work); the framework was extended as memory-to-device and device-to-memory clients became important. The async-TX API now sits on top of DMAengine for the operations it still supports.

`virt-dma` is a shared helper for providers that want common descriptor ownership, cookie accounting, submitted/issued/completed lists and tasklet-based callback delivery. It is not mandatory: some providers retain hardware-specific queues. The current v7.4-rc5 TI EDMA provider uses `virt-dma`; the current Synopsys DesignWare provider still has its own queue/lock implementation. Compare the exact source before assuming every provider has the same internal structure.

**Documented fact:** the provider guide explains the framework contract and the source shows the current implementation.  
**Engineering interpretation:** using a shared queue helper can reduce duplicated lifecycle code, but it does not remove hardware-specific locking, residue calculation, IRQ acknowledgement or reset sequencing.

## 2. Architecture and ownership boundaries

~~~mermaid
flowchart LR
  Client[Peripheral client<br/>audio, SPI, UART, storage] --> Core[DMAengine core]
  Core --> Provider[DMA controller provider]
  Provider --> Chan[DMA channel state]
  Chan --> Ring[Hardware descriptor ring / LLP]
  Ring --> Engine[DMA controller]
  Engine --> RAM[System memory]
  Engine --> FIFO[Peripheral FIFO]
  Provider --> IRQ[IRQ / controller event]
  IRQ --> BH[Tasklet / bottom half]
  BH --> Callback[Client callback]
  Callback --> PCM[ALSA period elapsed / client state]
~~~

Keep these objects separate:

| Object | Owner | Purpose |
|---|---|---|
| `struct dma_device` | Provider | Controller capabilities and callback table |
| `struct dma_chan` | DMAengine core/provider | Framework channel identity and client association |
| `struct dma_async_tx_descriptor` | DMAengine framework/provider | One submitted transaction and callback/cookie |
| Provider descriptor | Provider | Hardware-specific linked-list entries, ring slots, residue and error details |
| Payload buffer | Client or subsystem allocator | Data being transferred |
| Hardware descriptor memory | Provider | Address/length/control fields fetched by the controller |

A hardware descriptor is not automatically the same thing as a DMAengine transaction. One DMAengine transaction can contain several hardware LLIs/segments. A provider can keep those child LLIs in a private list and wrap the complete transaction in one `virt_dma_desc`.

### The contract in one sentence

The client asks for a channel and submits abstract work; the provider translates that work into hardware descriptors, starts the engine, reports progress and guarantees that callbacks and memory access are finished before teardown releases state.

## 3. Provider registration and capabilities

Pinned implementation: [include/linux/dmaengine.h at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dmaengine.h), [provider documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/provider.rst), [DMAengine core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/dmaengine.c).

A provider typically initializes:

- `dev` and `owner`
- `channels` list and channel count
- capability mask (`DMA_SLAVE`, `DMA_CYCLIC`, `DMA_MEMCPY`, etc.)
- supported transfer directions
- source/destination bus-width masks
- burst/segment limits and alignment requirements
- residue granularity
- channel resource allocation/free callbacks
- preparation, configuration, issue, status, pause/resume and termination callbacks

Illustrative provider setup (not a complete driver):

~~~c
static int foo_dma_register(struct foo_dma *f)
{
        struct dma_device *d = &f->ddev;

        INIT_LIST_HEAD(&d->channels);
        dma_cap_zero(d->cap_mask);
        dma_cap_set(DMA_SLAVE, d->cap_mask);
        dma_cap_set(DMA_CYCLIC, d->cap_mask);

        d->dev = f->dev;
        d->owner = THIS_MODULE;
        d->directions = BIT(DMA_MEM_TO_DEV) | BIT(DMA_DEV_TO_MEM);
        d->src_addr_widths = BIT(DMA_SLAVE_BUSWIDTH_1_BYTE) |
                             BIT(DMA_SLAVE_BUSWIDTH_2_BYTES) |
                             BIT(DMA_SLAVE_BUSWIDTH_4_BYTES);
        d->dst_addr_widths = d->src_addr_widths;
        d->residue_granularity = DMA_RESIDUE_GRANULARITY_BURST;

        d->device_alloc_chan_resources = foo_alloc_chan_resources;
        d->device_free_chan_resources = foo_free_chan_resources;
        d->device_prep_slave_sg = foo_prep_slave_sg;
        d->device_prep_dma_cyclic = foo_prep_dma_cyclic;
        d->device_config = foo_slave_config;
        d->device_issue_pending = foo_issue_pending;
        d->device_tx_status = foo_tx_status;
        d->device_terminate_all = foo_terminate_all;
        d->device_synchronize = foo_synchronize;

        return dma_async_device_register(d);
}
~~~

Do not advertise a capability simply because a generic callback can be written. It must match the controller's actual request routing, address increment behavior, bus widths, burst limits, scatter-gather support, cyclic wrap behavior and completion semantics.

### Provider callbacks and context

| Provider callback | Responsibility | Important context/contract |
|---|---|---|
| `device_alloc_chan_resources` | Allocate per-channel state/rings | Channel allocation path; unwind partial allocation |
| `device_free_chan_resources` | Release channel descriptors/resources | Only after channel work is quiesced |
| `device_prep_slave_sg` | Build a transaction from SG segments | Must validate direction, width, burst, length and descriptor limits |
| `device_prep_dma_cyclic` | Build a repeating ring | Validate buffer/period geometry and hardware period support |
| `device_config` | Save peripheral FIFO address, width and burst | Applies to subsequent work, not already queued work |
| `device_issue_pending` | Move queued work to hardware | May be called from interrupt context; do not sleep |
| `device_tx_status` | Report status/residue for the requested cookie | May be called from interrupt context; `tx_state` may be NULL |
| `device_terminate_all` | Abort active and pending work | Must not sleep; aborted work must not call completion callbacks |
| `device_synchronize` | Wait until hardware/callback activity is gone | May sleep |

`dma_async_device_unregister()` removes a provider from new discovery. It is not a substitute for stopping a bus master, draining an IRQ or synchronizing callbacks. Provider object lifetime and any `device_release` callback must follow the exact DMAengine core reference model.

## 4. Descriptor lifecycle: prepared is not submitted

~~~mermaid
stateDiagram-v2
  [*] --> Allocated
  Allocated --> Prepared
  Prepared --> Submitted: tx_submit / cookie
  Submitted --> Issued: issue_pending
  Issued --> Active: provider programs hardware
  Active --> Completed: hardware completion
  Completed --> Callback: deferred callback
  Callback --> Freed
  Active --> Terminated: terminate_all
  Submitted --> Terminated: terminate_all
  Issued --> Terminated: terminate_all
  Terminated --> Freed: synchronize / cleanup
~~~

The important distinctions:

- **Prepared:** the provider has built a descriptor, but it is not yet owned by the hardware queue.
- **Submitted:** the client called `dmaengine_submit()`; a cookie identifies the transaction.
- **Issued:** `dma_async_issue_pending()` makes the queued transaction eligible to start.
- **Active:** hardware has been programmed and may access payload/descriptor memory.
- **Completed:** hardware reports completion and provider bookkeeping has retired the transaction.
- **Callback:** client notification runs in deferred context for providers using virt-dma.
- **Terminated:** the transaction was aborted; normal completion callback must not be emitted.

The DMAengine descriptor pointer becomes provider-owned after submit. Clients must not reuse it as if it were still theirs. Cookie values are signed transaction identifiers, not physical descriptor indices and not permanent IDs.

### 4.1 What virt-dma contributes

Pinned source: [drivers/dma/virt-dma.h](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.h) and [drivers/dma/virt-dma.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.c).

`struct virt_dma_desc` wraps a `dma_async_tx_descriptor`, result state and list node. `struct virt_dma_chan` embeds a normal `dma_chan`, a lock, descriptor lists and callback bottom-half state.

| Helper | Effect |
|---|---|
| `vchan_init()` | Initializes cookie/lock/lists and attaches the channel to the provider |
| `vchan_tx_prep()` | Initializes framework descriptor fields and places it on allocated list |
| `vchan_tx_submit()` | Assigns cookie and moves descriptor to submitted list |
| `vchan_issue_pending()` | Moves submitted descriptors to issued list |
| `vchan_next_desc()` | Returns next issued descriptor; caller holds channel lock |
| `vchan_cookie_complete()` | Marks cookie complete, queues callback work; caller holds channel lock |
| `vchan_cyclic_callback()` | Schedules a cyclic period callback without retiring the cyclic descriptor |
| `vchan_get_all_descriptors()` | Detaches allocated/submitted/issued/completed/terminated lists |
| `vchan_free_chan_resources()` | Clears reuse state and frees queued descriptors |
| `vchan_synchronize()` | Kills the virtual-channel tasklet and frees terminated cyclic descriptors |

Typical submit/issue shape:

~~~c
static void foo_issue_pending(struct dma_chan *chan)
{
        struct foo_chan *fc = to_foo_chan(chan);
        unsigned long flags;

        spin_lock_irqsave(&fc->vc.lock, flags);
        if (vchan_issue_pending(&fc->vc) && !fc->active)
                foo_start_next_locked(fc);
        spin_unlock_irqrestore(&fc->vc.lock, flags);
}
~~~

The provider still owns hardware-specific work: allocate/program LLIs, update the current hardware position, acknowledge status, detect bus errors, decide whether the hardware is idle and restart the next transaction. `virt-dma` does not implement those operations.

## 5. IRQ completion, callback delivery and residue

### 5.1 Completion path

A typical provider completion path is:

1. Read and acknowledge the controller's interrupt/status register.
2. Identify the channel and hardware descriptor(s) completed.
3. Under the channel lock, update hardware/software queue state and residue.
4. Ensure device-written payload/status is visible to the CPU according to the DMA mapping contract (Lesson 14).
5. Call `vchan_cookie_complete()` for a completed one-shot transaction, or `vchan_cyclic_callback()` for a completed cyclic period.
6. Release the lock.
7. The virt-dma tasklet invokes the client callback and frees/recycles non-cyclic descriptors.

**Never invoke a client callback while holding the provider's channel spinlock.** A slave/cyclic callback may submit more work or request `dmaengine_terminate_async()`. Calling it under the same lock can deadlock or corrupt queue state.

The callback runs in the provider's deferred bottom-half context (tasklet for the v7.4-rc5 virt-dma implementation), not in a sleepable process context. Keep it short; do not sleep or wait for firmware/codec responses there.

### 5.2 Residue is part of the ABI between provider and client

`device_tx_status(chan, cookie, txstate)` must describe the cookie supplied by the caller, not merely report the current channel's active transfer. The v7.4-rc5 provider guide says to use `dma_set_residue()` and permits `txstate == NULL`.

Advertise the actual `residue_granularity`:

- **Descriptor:** only know whether the whole transaction completed.
- **Segment:** know completed scatter-gather segments.
- **Burst:** know progress at burst granularity.

For queued but not active work, residue is normally the full transaction length. For active work, it is the untransferred portion supported by the hardware counters/LLP state. For a cyclic transfer, the residue represents the remaining bytes in the **whole cyclic buffer**, wrapping from zero position back to the full buffer size.

A common bug is searching only the active descriptor. A status query for a submitted/issued descriptor then incorrectly returns zero residue even though no bytes have moved. Search active, submitted and issued queues under the same lock used by the provider's state transitions.

If the hardware completes out of order and the provider advertises `DMA_COMPLETION_NO_ORDER`, cookie completion assumptions change; follow the provider guide and do not pretend ordinary ordered-cookie semantics still apply.

## 6. Cyclic DMA and ALSA PCM integration

### 6.1 Ring geometry

A cyclic buffer contains an integer number of periods:

\[
N_\text{periods} = \frac{\text{buffer bytes}}{\text{period bytes}}
\]

For a 16 KiB buffer and 4 KiB period:

- Period count = 4
- At 48 kHz stereo with 32-bit containers: \(48000 \times 2 \times 4 = 384000\) bytes/s
- Period time = \(4096 / 384000 \approx 10.67\) ms
- Full ring time = \(16384 / 384000 \approx 42.67\) ms

At each period boundary, the provider notifies the client. The DMA engine continues to wrap until stopped. The client must process/consume the period before the hardware reuses it.

### 6.2 ALSA generic DMAengine PCM path

Pinned sources: [sound/core/pcm_dmaengine.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/core/pcm_dmaengine.c), [include/sound/dmaengine_pcm.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/dmaengine_pcm.h), [generic ASoC DMAengine PCM](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/soc-generic-dmaengine-pcm.c).

The v7.4-rc5 helper path is:

1. PCM `hw_params` configures the DMA slave endpoint, width and burst.
2. On `SNDRV_PCM_TRIGGER_START`, the helper prepares a cyclic descriptor with the runtime DMA buffer address, full buffer size and period size.
3. It sets the completion callback, submits the descriptor and calls `dma_async_issue_pending()`.
4. The provider raises a period event; the callback updates the software position and calls `snd_pcm_period_elapsed()`.
5. ALSA wakes the PCM application and evaluates period/deadline state.
6. The PCM pointer callback uses `dmaengine_tx_status()` residue and in-flight bytes when the provider reports useful progress.

Simplified provider-facing client sequence:

~~~c
desc = dmaengine_prep_dma_cyclic(chan, runtime->dma_addr,
                                 buffer_bytes, period_bytes,
                                 direction, DMA_CTRL_ACK | DMA_PREP_INTERRUPT);
if (!desc)
        return -ENOMEM;

desc->callback = pcm_period_done;
desc->callback_param = substream;
cookie = dmaengine_submit(desc);
if (dma_submit_error(cookie))
        return cookie;

dma_async_issue_pending(chan);
~~~

The generic ALSA helper in the pinned source performs this pattern. Its period callback updates the software position and calls `snd_pcm_period_elapsed()`. The normal pointer callback derives the current offset from total-buffer residue; the older no-residue pointer helper is documented as deprecated/unreliable.

### 6.3 Stop is a lifetime protocol

The generic helper uses asynchronous termination for STOP/SUSPEND paths. Its sync-stop/close path calls `dmaengine_synchronize()` before releasing runtime callback state/channel resources.

Provider requirements:

- Stop or mask the peripheral request source so it cannot keep generating DMA requests.
- Stop the channel and prevent descriptor fetch.
- Clear/ack pending interrupt status.
- Ensure no new callback can be queued.
- Synchronize the controller IRQ/tasklet/callback path.
- Only then free the cyclic descriptor, ring and PCM callback state.

A period callback must never dereference a freed `snd_pcm_substream`, runtime object or buffer. A callback that can race with `hw_free`, close, runtime suspend or controller remove is a real use-after-free risk.

## 7. Termination, synchronization, PM and remove

The provider documentation makes an important distinction:

- `device_terminate_all()` aborts active and pending transfers, must not sleep, may be called from atomic context or from a completion callback, and must not invoke normal completion callbacks for aborted work.
- `device_synchronize()` may sleep and must ensure the DMA controller no longer accesses prior descriptor memory and all prior callbacks have finished and are not scheduled.

Client APIs mirror this distinction:

- `dmaengine_terminate_async()` requests termination but does not prove the engine/callbacks are fully quiesced.
- `dmaengine_synchronize()` waits in a suitable sleepable context.
- `dmaengine_terminate_sync()` combines termination and synchronization and must not be called from the callback/atomic context.

For a virt-dma provider, `vchan_synchronize()` kills the channel tasklet and frees terminated cyclic descriptors. The provider must first stop hardware/IRQ sources and ensure no new callbacks can be scheduled; killing the tasklet alone does not stop a bus master.

### Remove/PM checklist

~~~text
RUNNING
  -> block new client submissions
  -> stop peripheral DRQ/request source
  -> mask/ack controller interrupt
  -> stop DMA channel / descriptor fetch
  -> terminate active + queued transactions
  -> synchronize IRQ and provider bottom half
  -> synchronize DMAengine callbacks
  -> unmap/free payload and descriptor memory
  -> release channel resources
  -> unregister/release provider object
QUIESCED
~~~

The exact order between provider unregister, channel release and bus-specific remove depends on the provider's device/reference model. Preserve the invariant: **no new submission can arrive, no hardware can fetch a descriptor, no IRQ/tasklet/callback can reach freed state, and no DMA can occur after unmap/free.**

## 8. Source walkthrough: TI EDMA and DesignWare DMA

### TI EDMA (merged mainline example using virt-dma)

[drivers/dma/ti/edma.c at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/ti/edma.c)

Useful functions to inspect:

- `edma_issue_pending()` takes `vchan.lock`, calls `vchan_issue_pending()` and starts work if the channel is idle.
- `edma_tx_status()` reports cookie status and residue for the active or queued virtual descriptor.
- `edma_terminate_all()` stops the hardware channel, detaches outstanding descriptors and frees aborted work.
- `edma_synchronize()` delegates callback synchronization to `vchan_synchronize()`.
- `edma_prep_dma_cyclic()` validates direction, width and period geometry and builds the hardware PaRAM/slot sequence.

### Synopsys DesignWare DMA (current mainline implementation)

[drivers/dma/dw/core.c at v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/dw/core.c)

The current provider has its own descriptor queues and lock. It is a useful contrast: hardware-specific LLP scanning, software-LLP progress and channel restart must be serialized with completion and termination. Do not copy TI EDMA's helper usage into DW code without preserving its controller-specific semantics.

## 9. Lab: descriptor queue, cyclic wrap, residue and termination

Lab directory: [lesson-15-dmaengine-provider-lab](lesson-15-dmaengine-provider-lab/)

Build/run:

~~~sh
cd lesson-15-dmaengine-provider-lab
make clean all check
~~~

The C program is a deterministic userspace model. It does not include kernel headers, register hardware, create a DMA channel or call the real DMAengine API.

The six checks cover:

1. Active and queued cookies report correct residue.
2. Completion retires a descriptor and starts the next queued transfer.
3. Cyclic period callbacks and total-buffer residue wrap correctly.
4. Invalid cyclic buffer/period geometry is rejected.
5. Termination aborts active/queued work without completion callbacks.
6. A full descriptor ring rejects new submissions.

Recorded environment: GCC 14.2.0, `-O2 -g -Wall -Wextra -Werror -std=c11`, Linux 6.18.57 x86-64. `make clean all check` passed and the executable passed six consecutive runs.

Expected output:

~~~text
[PASS] active and queued cookies report correct residue
[PASS] completion retires descriptor and starts next queued transfer
[PASS] cyclic period callbacks and whole-buffer residue wrap correctly
[PASS] invalid cyclic buffer/period geometry is rejected
[PASS] terminate aborts active and queued work without completion callbacks
[PASS] descriptor ring rejects submission when all slots are owned
All 6 provider-model tests passed.
~~~

### Lab interpretation

- The queued-cookie test models the provider bug where `tx_status()` only checks the active descriptor and reports zero for a queued cookie.
- The cyclic test verifies residue over the whole 16 KiB ring: 12 KiB, 8 KiB, 4 KiB, then 16 KiB at wrap.
- The termination test verifies the framework rule that aborted transactions do not receive normal completion callbacks.

**Not tested:** kernel provider module, DMA hardware, real IRQ/tasklet execution, `virt-dma`, DMA API debug, lockdep, KASAN/KCSAN, runtime PM, ALSA hardware, IOMMU, arm64 or full v7.4-rc5 kernel build.

## 10. Debugging scenarios and failure signatures

| Symptom | Likely provider defect | Evidence to capture |
|---|---|---|
| PCM pointer jumps backward at every period | Cyclic residue reported relative to one period instead of the whole ring | cookie, total buffer, residue, hardware current address and period counter |
| XRUN immediately after first period | Cyclic descriptor not re-armed, period IRQ missing/duplicated or request line gated | channel control, period IRQ count, callback count and FIFO status |
| Queued transfer reports zero residue | `tx_status()` searches active descriptor only | submitted/issued/active queues and cookie |
| Deadlock when client stops from callback | Callback invoked while provider lock is held | lockdep stack, callback context and lock ownership |
| UAF after `hw_free()` or remove | Async terminate returned but callback/IRQ still references client state | callback trace, synchronize call, IRQ disable and free ordering |
| DMA continues after terminate | Request source or descriptor fetch not stopped; stale IRQ reprograms channel | peripheral DRQ, channel enable, LLP, IRQ status and bus trace |
| Data corruption only on non-coherent ARM | Completion callback precedes correct DMA ownership/sync handling | mapping direction, sync/unmap order, descriptor barriers and cache-line sharing |

## 11. Validation matrix

| Test | Pass condition |
|---|---|
| Capability advertisement | Every advertised direction/width/cyclic mode is supported by hardware |
| Descriptor preparation | Invalid alignment, size, period or burst is rejected before hardware programming |
| Submission/issue | Cookies unique while outstanding; submitted work starts only after issue |
| Queue residue | Active and queued cookies report correct remaining bytes |
| Cyclic residue | Residue is bounded by full buffer size and wraps to full size at ring boundary |
| Completion | Status is acknowledged once; cookie and callback are completed once |
| Error path | Bus error and untransferred bytes are reported; next work is not started on unsafe state |
| Termination | Aborted descriptors do not call normal completion callbacks |
| Synchronization | No descriptor, payload or client state is touched after synchronize returns |
| PM/remove | No request, DMA, IRQ or callback survives the teardown boundary |
| Audio | Period cadence, pointer monotonicity (modulo ring), latency and XRUN count meet platform requirements |

## 12. Exercises

### Beginner
1. Draw the provider/client/core boundary and label which component owns each descriptor.
2. Explain why `dmaengine_submit()` and `dma_async_issue_pending()` are separate calls.
3. What is the difference between a DMAengine transaction descriptor and a hardware LLI?
4. Why must a provider not call a client callback while holding its channel spinlock?

### Intermediate
1. Add a status query for every descriptor state in the lab and explain which states should report full, partial or zero residue.
2. Change the cyclic ring to 8 periods and calculate period duration at 48 kHz, stereo, 32-bit containers.
3. Design a `device_tx_status()` implementation that searches active, issued and submitted work under one lock.
4. Explain how descriptor/segment/burst residue granularity affects ALSA pointer accuracy.

### Advanced
1. Read `virt-dma.h` and `virt-dma.c`; map every helper to the descriptor state diagram.
2. Build a provider for a mock DMA controller in a disposable kernel or QEMU platform and implement `DMA_SLAVE` plus `DMA_CYCLIC`.
3. Add a termination race test that repeatedly completes IRQs while a client calls `dmaengine_terminate_async()` followed by `dmaengine_synchronize()`.
4. Instrument `device_tx_status()` and prove that a queued cookie never appears complete before its hardware work has run.

### Staff-level design review

Design a multi-channel SoC DMA controller feeding I2S/TDM audio, SPI and UART:

- Which lock protects channel queues, controller-wide IRQ state and reset?
- How does a shared IRQ identify and acknowledge each channel?
- How are hardware LLIs grouped under one framework transaction?
- What is the reported residue granularity and what happens when hardware only exposes a current LLP?
- Can cyclic periods be missed or coalesced? How does the client detect overruns?
- What is the precise stop/reset/runtime-PM/remove order?
- How do you prove that an IRQ, tasklet, callback or bus master cannot access freed descriptors?
- Which KUnit tests, fault injection, DMA API debug and hardware loopback tests establish the invariants?

## 13. Knowledge check

1. **Why does DMAengine have separate prepare, submit and issue phases?**  
   Preparation builds work; submit assigns ownership/cookie and queues it; issue makes pending work eligible for hardware execution.

2. **What does `virt-dma` own?**  
   Common descriptor lists, cookie bookkeeping and deferred callback lifecycle. It does not program hardware or calculate controller-specific residue.

3. **When may a provider call `vchan_cookie_complete()`?**  
   After hardware completion is established and device-written data/status is visible according to the DMA mapping contract; with the virtual-channel lock held.

4. **Why must callback invocation happen outside the channel spinlock?**  
   Client callbacks may submit work or terminate the channel and would otherwise re-enter provider paths under the same lock.

5. **What should a queued transaction report as residue?**  
   Normally its full transfer length, not zero merely because it is not the active descriptor.

6. **How is cyclic residue interpreted?**  
   As remaining bytes in the entire cyclic buffer, wrapping to the full buffer length at the ring boundary.

7. **Does `dmaengine_terminate_async()` prove callback state can be freed?**  
   No. Call `dmaengine_synchronize()` in a suitable sleepable context after preventing new callbacks and hardware access.

8. **What is the most important audio-specific provider metric?**  
   Correct period event cadence plus an accurate whole-ring residue/pointer, within the stream's FIFO and scheduling deadline.

## 14. Upstream status and source archaeology

### Release state checked 2026-12-01 00:17 IST

- Mainline: **v7.4-rc5** (2026-11-29)
- Stable: **7.3.7** (2026-11-30)
- LTS: **6.18.66** and **6.12.120** (2026-11-30); 6.6.163, 6.1.193, 5.15.226 and 5.10.275 remain listed
- Latest listed linux-next: **next-20261127** (2026-11-27)

### Mainline merge delta

The latest visible Linus mainline mirror head remains the v7.4-rc5 release commit [fe6ff8d5d675](https://github.com/torvalds/linux/commit/fe6ff8d5d675c01793b9f051d16055dd4aa75244), already present in the prior checkpoint. No newer mainline merge or DMAengine commit was found after the 2026-11-30 23:15 IST checkpoint. No new linux-next snapshot was listed.

### Proposed/review: DesignWare provider completion/termination serialization

The [DMAengine DW v12 seven-patch series](https://lists.openwall.net/linux-kernel/2026/11/21/1223) remains **proposed/review**, not merged functionality in v7.4-rc5. A [Nov-25 review of the virt-dma channel conversion](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/06148.html) is available.

The series aims to:
- serialize completion/error recovery with termination under a channel lock;
- embed a `virt_dma_chan` and use common descriptor/cookie/callback handling;
- preserve the controller tasklet for hardware event processing;
- calculate residue from hardware LLP progress in `tx_status()`;
- report full residue for queued submitted/issued descriptors;
- keep bus-error result and unconfirmed-byte count consistent between polling and callbacks.

The [queued-residue patch](https://lists.openwall.net/linux-kernel/2026/11/21/1227) explains the concrete defect: searching only the active descriptor can make a queued cookie appear to have zero residue. The v12 cover letter records multiple revisions and review-driven changes; it is still a patch series, not a release feature.

**Current-source comparison:** v7.4-rc5 `drivers/dma/dw/core.c` still uses its private channel lock/descriptor queues. `drivers/dma/ti/edma.c` is an existing merged-mainline example using `virt-dma`. Do not claim the DW conversion has landed.

### Trend observations

1. **Completion/termination races are a provider-lifecycle concern.** The DW series has evolved through multiple revisions and reviews, repeatedly refining lock scope, error recovery, callback draining and channel release. This is evidence about this controller series, not proof that all DMAengine providers share the same bug.
2. **Residue quality affects real clients.** A wrong queued-cookie or cyclic residue can mislead ALSA's PCM pointer and trigger false underrun/overrun behavior even when payload DMA is progressing.
3. **Framework helpers do not remove hardware obligations.** `virt-dma` can centralize software queue/callback state, but provider code must still prove controller idle, acknowledge IRQs, preserve hardware LLP state and stop request sources.
4. **Callback context must be part of the API design.** Deferred tasklet callbacks permit clients to react without running under the hardware IRQ lock, but they are atomic-context callbacks and must be synchronized before client state is freed.

### Gaps

- Direct git.kernel.org object access was unavailable; mainline history was checked through the GitHub mirror and release index.
- No new mainline DMAengine merge was identified in this checkpoint.
- The DW v12 patch series remains review evidence; it was not applied or built in this lab.
- No full kernel build, arm64 build, Sparse, lockdep, DMA API debug, KUnit provider test or physical DMA/audio test was performed.

## 15. References

1. [DMAengine provider guide, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/provider.rst)
2. [DMAengine API header, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dmaengine.h)
3. [virt-dma implementation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.c)
4. [virt-dma helpers, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/virt-dma.h)
5. [TI EDMA provider, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/ti/edma.c)
6. [DesignWare DMA provider, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma/dw/core.c)
7. [ALSA DMAengine PCM helper, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/core/pcm_dmaengine.c)
8. [ALSA DMAengine PCM interface, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/dmaengine_pcm.h)
9. [DMAengine DW v12 review series, 2026-11-21](https://lists.openwall.net/linux-kernel/2026/11/21/1223)
10. [DMAengine DW virt-dma review, 2026-11-25](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/06148.html)
11. [Kernel release index](https://www.kernel.org/)
12. [DMA API HOWTO](https://docs.kernel.org/core-api/dma-api-howto.html)

**Next lesson:** Lesson 16 — Platform Driver Model, Device Tree/ACPI Resources, MMIO, Probe Deferral and Device/Driver Binding.
