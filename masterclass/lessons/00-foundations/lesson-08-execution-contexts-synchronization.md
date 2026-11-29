# Lesson 08 — Execution Contexts and Synchronization

**Stage:** 3 — Core kernel internals  
**Source baseline:** Linux v7.4-rc4; later development fixes are labelled separately  
**Duration:** 60 minutes  
**Lab:** producer kthread, mutex, spinlock, wait queue, atomic counter and completion

> **Core rule:** identify every context that can touch shared state before choosing a lock. A lock is not correct merely because it excludes two tasks.

## 1. Learning objectives and agenda

You will learn to:
- distinguish process, threaded-IRQ, hard-IRQ, softirq, timer and workqueue contexts;
- decide whether a call path may sleep, be preempted or be interrupted;
- select mutexes, spinlocks, raw spinlocks, atomics, wait queues and completions;
- reason about IRQ-safe locking, PREEMPT_RT and memory ordering;
- diagnose lock inversion, lost wakeups and IRQ/clock races;
- apply the rules to audio DMA and SoundWire runtime PM.

| Minutes | Work |
|---|---|
| 00–05 | Recap object lifetime and why shared state needs a context contract |
| 05–15 | Execution contexts and preemption |
| 15–27 | Mutex, spinlock, raw spinlock, IRQ/BH suffixes |
| 27–35 | Wait queues and completions |
| 35–43 | Acquire/release and DMA descriptor ordering |
| 43–53 | Upstream SoundWire/DMAengine source archaeology |
| 53–58 | Build and audit the lab |
| 58–60 | Knowledge check |

## 2. Why synchronization exists

A modern SoC has multiple CPUs, interrupt controllers, DMA engines, DSPs and firmware agents observing shared state. One driver object may be touched by a syscall/PCM path, an IRQ thread, a hard IRQ, a timer, a workqueue and a firmware callback. These can overlap or execute on different CPUs.

Every shared-state design needs four proofs:

1. **Exclusion:** which agents may update the same invariant concurrently?
2. **Context:** may the caller sleep, or is it atomic?
3. **Visibility/order:** how is data published before another agent consumes it?
4. **Lifetime:** can the lock, wait object or data be freed while an agent still uses it?

A lock does not stop a DMA engine, drain firmware IPC, keep module text resident or make a register accessible after its clock is gated.

### Design history

- Early SMP Linux used the Big Kernel Lock (BKL) as broad serialization. The final BKL infrastructure was removed in Linux 2.6.39, with finer-grained locks and RCU becoming normal tools. Historical overview: [Linux Kernel Newbies — Big Kernel Lock](https://kernelnewbies.org/BigKernelLock).
- PREEMPT_RT work began around 2004 and progressively upstreamed threaded interrupts and priority-inheritance locking. Linux 6.12 made the mainline PREEMPT_RT configuration available on supported architectures. Linus called this out in the [6.12-rc1 announcement](https://lkml.iu.edu/hypermail/linux/kernel/2409.3/06699.html). This does not make every distro kernel RT by default.
- PREEMPT_RT changes the semantics of `spinlock_t`. See the pinned [v7.4-rc4 lock-type rules](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/locktypes.rst).

## 3. Execution contexts

~~~mermaid
flowchart TD
    U[Userspace or subsystem request] --> P[Process context]
    P --> M[Mutex / wait queue / completion]
    HW[Hardware IRQ] --> H[Hard-IRQ primary handler]
    H --> T[Threaded IRQ]
    H --> S[Softirq / NAPI]
    S --> W[Workqueue]
    T --> M
    W --> M
    P --> L[Short lock-protected state]
    H --> R[Raw spinlock or lockless handoff if truly required]
~~~

| Context | Can sleep? | Typical work | Common error |
|---|---|---|---|
| Process/task | Usually, unless atomic/IRQ-disabled/holding a non-sleepable lock | Probe, ioctl, PCM setup, kthread | Assuming it can sleep while holding a spinlock |
| Threaded IRQ | Usually, subject to flags and held locks | Longer service, bus access, PM-aware work | Treating it like the primary hard-IRQ handler |
| Hard IRQ | No | Read/ack status, capture minimal state, defer work | Mutex, wait, msleep, GFP_KERNEL allocation |
| Softirq/NAPI | No | Network polling, atomic deferred processing | Sleeping or taking a mutex |
| Tasklet | No | Legacy atomic deferred work | Choosing new tasklets instead of a thread/workqueue |
| Workqueue | Usually | Firmware commands, recovery, long processing | Freeing callback data before cancel/flush and producer shutdown |
| Timer callback | No | Minimal state update and queue work | Blocking for a mutex |

Important qualifications:

- A threaded IRQ runs in task context but remains part of IRQ lifecycle management. Check flags such as `IRQF_ONESHOT` and `IRQF_NO_THREAD`.
- PREEMPT_RT force-threads most interrupts; selected handlers remain hard IRQ, including `IRQF_NO_THREAD` and certain per-CPU cases.
- Softirqs may run on IRQ exit or in `ksoftirqd`, but remain non-sleeping softirq context.
- Workqueue callbacks run in worker-task context and may sleep unless they enter an atomic section or hold a non-sleepable lock.

### Preemption and local exclusion are not inter-CPU locks

- `preempt_disable()` prevents this task from being preempted on this CPU. It does not exclude another CPU or mask interrupts.
- `local_irq_save()` masks interrupts on this CPU only. It does not serialize another CPU.
- `local_bh_disable()` prevents local bottom-half/softirq execution; it does not exclude a remote CPU's softirq.
- `migrate_disable()` prevents migration while allowing preemption; it is for specific per-CPU access patterns, not general mutual exclusion.
- `in_interrupt()` is not a substitute for designing a valid context contract.

## 4. Choosing a synchronization primitive

### Mutex

Use a mutex for sleepable task-context operations such as I2C/SPI transactions, firmware IPC, allocations that may reclaim, waits, reset/recovery or PCM configuration.

Rules:
- The task that locks it must unlock it.
- Never acquire it from hard IRQ, softirq or timer context.
- Do not sleep while holding a spinlock.
- Define one global lock order for multiple locks.
- A mutex protects software state; it does not stop hardware changing a register or DMA descriptor.

### `spinlock_t`

Use for short, non-sleeping critical sections protecting shared state.

~~~c
spinlock_t lock;
unsigned long flags;

spin_lock_init(&lock);
spin_lock_irqsave(&lock, flags);
state->producer_index++;
spin_unlock_irqrestore(&lock, flags);
~~~

Keep the section short: no waits, bus transactions, sleepable allocation or blocking calls. Use `_irqsave` when local hard-IRQ reentrancy is relevant on a non-RT kernel. Use `_bh` when task context shares the lock with a local softirq. A plain `spin_lock()` can deadlock if a same-CPU IRQ interrupts the holder and tries to take the same lock.

### PREEMPT_RT and `raw_spinlock_t`

On non-RT kernels, `spinlock_t` has traditional spinning semantics. On PREEMPT_RT it uses an RT-mutex-based implementation: preemption remains enabled, and the hard-IRQ suffixes do not themselves mask hard interrupts. The lock still serializes supported task/thread users, but assumptions differ.

`raw_spinlock_t` remains a strict spinning lock on RT and non-RT. Reserve it for low-level code that must remain non-preemptible or protect state touched by a true hard-IRQ path. It is not a faster general-purpose spinlock.

**Practical rule:** prefer a threaded IRQ plus `spinlock_t`/mutex when hardware permits. Keep a true hard-IRQ primary handler minimal. If it must share state with another context, use a mechanism valid in that hard-IRQ context; do not casually convert all locks to raw locks.

### Other primitives

- `rwlock_t`: short reader/writer spinlock; PREEMPT_RT semantics differ.
- `rw_semaphore`: sleepable reader/writer lock for task context.
- `atomic_t` / `atomic64_t`: simple counters/state transitions, not protection for multi-field invariants.
- RCU: read-mostly publication/reclamation with a separate lifetime protocol where needed.
- `local_lock`: useful for specific CPU-local data patterns; not a substitute for inter-CPU exclusion.

| Requirement | Typical choice |
|---|---|
| Process-context configuration | mutex |
| Short task-context shared state | spinlock |
| Task plus local softirq | `spin_lock_bh()` |
| Task plus hard IRQ on non-RT | `spin_lock_irqsave()` in task path and matching IRQ-side protocol |
| True hard-IRQ state on RT | minimal raw spinlock or lockless/atomic handoff |
| Wait until a predicate becomes true | wait queue |
| Wait for one operation to finish | completion |
| Simple independent counter | atomic operation |

## 5. IRQ-safe locking and disable semantics

For non-RT code sharing a lock with a hard IRQ, task context commonly disables local IRQs while acquiring the lock. The IRQ handler must use a matching valid protocol. For PREEMPT_RT, first determine whether the handler is forced-threaded; a true hard-IRQ primary handler must not take a sleepable RT-mapped lock.

`disable_irq(irq)` disables the IRQ and waits for active handlers to finish. `disable_irq_nosync(irq)` does not wait for an in-flight handler. `synchronize_irq(irq)` waits for active handlers without permanently disabling the line. Do not call synchronous `disable_irq()` from that same handler; it can wait for itself.

Because `disable_irq()` and `synchronize_irq()` wait for in-flight handlers, call them only from a context that may sleep (for example, a runtime-PM callback), never from hard IRQ/softirq or while holding a lock needed by the handler.

### 5.4 Threaded IRQ call path

A typical device-managed request is:

~~~c
ret = devm_request_threaded_irq(dev, irq,
                                device_irq_primary,
                                device_irq_thread,
                                IRQF_ONESHOT,
                                dev_name(dev), data);
~~~

- The **primary handler** runs in hard-IRQ context when it is not force-threaded: identify the interrupt, acknowledge/mask the device source as required, capture minimal state and return `IRQ_WAKE_THREAD` when deferred service is needed. It must not sleep.
- The **thread function** runs in task context and can take a mutex or perform a sleepable bus/firmware operation, subject to its lock and IRQ constraints.
- `IRQF_ONESHOT` keeps the interrupt line masked while the thread is active so the same interrupt is not re-entered before the threaded service completes. Device-level status/ack rules still come from the hardware specification.
- On PREEMPT_RT, many IRQ handlers are forced-threaded; explicitly non-threaded handlers remain subject to hard-IRQ restrictions.

For a DMA audio controller, the primary handler might capture/ack a period-complete status and wake the thread; the thread can inspect stream state, handle an error or notify the subsystem. If the fast path is sufficiently simple and the subsystem contract permits it, a threaded IRQ may not need a separate lengthy worker.

`spin_lock_bh()` both provides lock exclusion and disables local softirq execution for the critical section. `local_bh_disable()` alone is not cross-CPU mutual exclusion.

## 6. Wait queues and completions

### Wait queue: wait for a predicate

~~~c
wait_queue_head_t wq;
atomic_t ready;

init_waitqueue_head(&wq);
atomic_set(&ready, 0);

/* Producer: publish condition, then wake. */
atomic_set(&ready, 1);
wake_up_interruptible(&wq);

/* Sleepable consumer: condition is rechecked after wakeup. */
ret = wait_event_interruptible_timeout(
        wq, atomic_read(&ready), msecs_to_jiffies(500));
~~~

A wait queue is about a **condition**, not merely a wakeup. The waiter checks before sleeping and after waking. Publish the condition before wakeup. If it spans multiple fields, use a lock or release/acquire protocol; wakeup does not repair a data race.

### Completion: one operation finishes

~~~c
DECLARE_COMPLETION(done);

/* May be signalled from IRQ or another context. */
complete(&done);

/* Waiter must be sleepable. */
if (!wait_for_completion_timeout(&done, msecs_to_jiffies(1000)))
        return -ETIMEDOUT;
~~~

Completions suit firmware boot, command completion, reset-done and enumeration. The completion object must outlive all waiters/completers. `complete()` can be called in atomic context; waiting may sleep. `reinit_completion()` is safe only after the previous generation has been drained and the next generation is unambiguous. A completion does not protect unrelated fields.

| Situation | Better fit |
|---|---|
| Wait until DMA is done or a queue has entries | wait queue |
| Wait for one firmware boot/command | completion |
| Repeated event stream | wait queue or subsystem event mechanism |
| Protect associated data | lock/atomic protocol in addition |

## 7. Memory ordering: visibility is not exclusion

Two CPUs may observe operations in different orders because of compiler and CPU reordering. Locks provide acquire/release ordering for protected sections. An unlocked producer/consumer protocol needs its own documented ordering.

### Release/acquire publication

~~~c
struct message { u32 payload; u32 ready; };

/* Producer */
msg->payload = value;
smp_store_release(&msg->ready, 1);

/* Consumer */
if (smp_load_acquire(&msg->ready))
        consume(msg->payload);
~~~

Release publishes earlier writes before the ready flag; acquire ensures subsequent reads observe the data published before that flag.

What these primitives do **not** mean:

- `READ_ONCE()` / `WRITE_ONCE()` constrain compiler access transformations for a single object; they are not a complete ordering protocol.
- `volatile` is not a lock, atomic operation or memory barrier.
- `smp_wmb()` / `smp_rmb()` must match a documented protocol; do not add barriers randomly.
- An acquire followed by a release is not automatically a full barrier for unrelated accesses.
- CPU barriers, DMA barriers and MMIO accessor ordering are related but distinct.

### DMA descriptor publication

For a coherent descriptor ring, a typical ownership sequence may look like this (the format and ownership bit are device-specific):

~~~c
desc->addr = cpu_to_le64(dma_addr);
desc->len = cpu_to_le32(len);
desc->status = 0;

dma_wmb(); /* descriptor fields before ownership transfer */
WRITE_ONCE(desc->flags, cpu_to_le32(DESC_OWN));
writel(queue_tail, regs + DOORBELL);
~~~

The driver must also handle completion, descriptor reuse, streaming-mapping cache maintenance and the device's doorbell rules. A CPU lock around the ring index does not make a partially written descriptor safe for DMA.

Pinned references: [memory barriers](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/wrappers/memory-barriers.rst) and [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api-howto.rst).

## 8. Kernel source walkthrough — v7.4-rc4

1. [include/linux/preempt.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/preempt.h) — preemption state and preempt-count helpers.
2. [include/linux/interrupt.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/interrupt.h) — IRQ, softirq and bottom-half interfaces.
3. [kernel/softirq.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/softirq.c) — softirq dispatch and processing.
4. [kernel/irq/handle.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/irq/handle.c) — generic IRQ action dispatch.
5. [include/linux/spinlock.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/spinlock.h) — spinlock wrappers and type distinctions.
6. [kernel/locking/mutex.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/locking/mutex.c) — mutex fast/slow paths and wait/wakeup.
7. [kernel/sched/wait.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/wait.c) — wait-queue implementation.
8. [kernel/sched/completion.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/completion.c) — completion wait and signal paths.
9. [kernel/sched/core.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c) — scheduling and task state transitions.
10. [locktypes.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/locktypes.rst) and [preempt-locking.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/preempt-locking.rst) — context and locking contracts.

A contended `mutex_lock()` queues the task, changes task state and enters the scheduler. A wait-queue macro evaluates the predicate, prepares a waiter, sleeps if still false and rechecks after wakeup. The producer must update the condition before wakeup. Lockdep can detect lock-order cycles and atomic-context misuse, but cannot prove that hardware stopped DMA.

## 9. Source archaeology — recent driver lessons

### 9.1 Qualcomm SoundWire: IRQ completion before clock gating

**Merged mainline development:** [81403a0a7d70893ca5073aad48ae0c8508ac6c1a](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a), 2026-11-28.

The Qualcomm SoundWire runtime-suspend path gated HCLK after ClockStopNow while the interrupt thread could still clear status registers. On affected platforms HCLK was the SoundWire controller clock. The result could be intermittent bus-clash/parity/AUTO_ENUM_FAILED errors and a codec side remaining detached.

The merged change calls `disable_irq()` before `clk_disable_unprepare()` and re-enables the IRQ after the clock is prepared on resume. The [maintainer discussion](https://lkml.iu.edu/2610.1/02715.html) explains why `synchronize_irq()` alone was insufficient: an IRQ could re-enter in the remaining window.

**Follow-up, proposed/review—not merged mainline at this checkpoint:** a [2026-11-28 patch](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13057.html) reports that keeping the controller IRQ masked for the entire clock-stop interval can break peripheral-initiated wake, such as an SDCA jack insertion/removal. It proposes re-arming after the clock is gated because the handler itself enables the clock before touching registers. Do not treat this proposal as released functionality.

Validation matrix:

| Test | Expected evidence |
|---|---|
| Repeated runtime suspend/resume | No ISR register access after HCLK is gated |
| Peripheral alert while bus clock is stopped | Alert is delivered and invokes expected PM/wake path |
| Alert races with ClockStopNow completion | No lost event, stale status or stuck enumeration |
| Cold boot, warm reboot and long soak | No intermittent detached codec or parity/bus-clash error |
| Controller IRQ versus wake IRQ | Correctly distinguish both interrupt paths |

The lesson: first drain in-flight register users, then gate the clock, but preserve the intended wake path.

### 9.2 DMAengine: descriptor ownership and PM reference balance

**Merged mainline development:** [bb13fcd7f4385fdf64340e5561a26bd951bc3d78](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), 2026-11-28.

The pull unmaps Renesas DMAC descriptors before recycling/freeing them, uses `pm_runtime_resume_and_get()` for balanced failure semantics, and fixes an STM32 MDMA runtime-PM reference leak on an early `-EBUSY` path.

**Driver lesson:** descriptor mapping lifetime, descriptor object lifetime and runtime-PM usage count are separate ledgers. On every completion, cancellation and failure edge, record who owns each mapping and PM reference.

### 9.3 Qualcomm GENI SPI: sub-byte transfer packing

**Merged mainline development:** [946d9ed1aa021d572467a1cdcdc2991f89b788a1](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1), 2026-11-28.

The maintainer pull reports hardware-reproduced corruption with unusual bits-per-word configurations. The fix calculates FIFO packing and transfer length using the number of bytes occupied by a stored SPI word; sub-byte words occupy a separate byte in memory. It also drains RX FIFO data safely when no receive buffer exists.

**Validation lesson:** protocol bit width, host memory storage width, FIFO packing width and DMA length are not interchangeable. Test 1–7-bit, byte-aligned and non-byte-aligned cases in both PIO and DMA paths.

### 9.4 PHY and firmware sequencing regression

The [PHY fixes merge](https://github.com/torvalds/linux/commit/fa65df6bc62e6380fd76031fe15677c9c70c1484) reverts a Qualcomm PCIe PHY reset-skipping optimization after a platform regression and includes delayed-work teardown and clock/resource fixes. The [regression discussion](https://lkml.iu.edu/hypermail/linux/kernel/2610.3/17243.html) explains why bootloader-reported PHY-up state did not prove that the later host reset/link sequence left a usable PCIe link.

The rule: “already initialized” status is not a substitute for validating the complete host/PHY/endpoint state machine.

## 10. Hands-on lab — bounded producer and sleepable consumer

The lab module has a producer kthread that:
- reads immutable configuration under a mutex;
- publishes sample progress under a short spinlock;
- increments an atomic counter;
- wakes a wait-queue consumer;
- signals a one-shot completion.

Module-init waits in task context. This demonstrates process-context synchronization; it does **not** emulate a hard IRQ.

Files:
- [lesson08_sync.c](lesson-08-execution-contexts-synchronization/lesson08_sync.c)
- [Makefile](lesson-08-execution-contexts-synchronization/Makefile)
- [Lab README](lesson-08-execution-contexts-synchronization/README.md)

### Build

~~~sh
make KDIR=/path/to/exact/kernel/build W=1
modinfo ./lesson08_sync.ko
readelf -h ./lesson08_sync.ko
~~~

The authoring environment used:

~~~sh
make -C /tmp/lesson08 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 W=1
~~~

### Optional runtime exercise — disposable VM only

Only after booting the exact kernel build used for compilation:

~~~sh
sudo insmod ./lesson08_sync.ko target_samples=8 delay_ms=5
sudo dmesg | tail -n 20
sudo rmmod lesson08_sync
sudo dmesg | tail -n 20
~~~

Expected success log:

~~~text
lesson08_sync: produced=8 last_sample=8 target=8
lesson08_sync: unloaded
~~~

Negative parameter test:

~~~sh
sudo insmod ./lesson08_sync.ko target_samples=33
~~~

Expected: insertion fails with `-EINVAL` before the worker starts.

### Validation record

- Kbuild compiled `lesson08_sync.o`, completed MODPOST and linked `lesson08_sync.ko` against Debian `6.12.107+deb13-amd64` headers.
- The build was repeated with `W=1`; no compiler warning appeared in the captured build output.
- `modinfo` confirmed module name, description, GPL license, parameters and `6.12.107+deb13-amd64` vermagic.
- `readelf -h` identified an ELF64 little-endian x86-64 relocatable module.
- Running host: `6.18.57`. The module was **not loaded** because build headers do not match the running kernel.
- Runtime wakeup/cancellation, lockdep, KASAN/KCSAN, Sparse, PREEMPT_RT, arm64 and hardware behavior remain **unverified**.

A successful compile validates the exercised compile/link path only; it does not prove runtime scheduling, race freedom or IRQ correctness.

## 11. Debugging playbook

| Symptom | Likely cause | Evidence and next step |
|---|---|---|
| “sleeping function called from invalid context” | Mutex, sleepable allocation or wait used in atomic context | Capture full stack; identify hardirq/softirq/timer/spinlock/IRQ-disabled ancestry |
| Hard/soft lockup around a lock | Self-deadlock, IRQ reentrancy or lock held too long | Lockdep, IRQ trace, owner, CPU stack and hold-time instrumentation |
| Deadlock only under load | Lock-order inversion or callback waits on a lock held by its waiter | Build lock-order graph; inspect blocked task stacks and workqueue dependencies |
| Waiter times out despite event log | Predicate not published, wrong wait condition, wake before state update or event lost | Inspect condition update, lock/atomic protocol and wake ordering |
| Completion wait hangs | Completer never runs, wrong completion generation or broken IRQ/lifetime path | Trace submit/complete/error/timeout/reset paths; verify `reinit_completion()` protocol |
| Audio XRUN only after suspend/resume | IRQ/clock/PM ordering, lost wake or stale DMA state | Correlate PM trace, IRQ entry/exit, clock state, DMA pointer and SoundWire status |
| Descriptor corruption on ARM64 but not x86 | Missing DMA barrier/cache sync, ownership race or alignment assumption | Check DMA API, descriptor endian/alignment, `dma_wmb()`/sync protocol and IOMMU faults |

Useful facilities: `CONFIG_PROVE_LOCKING`, `CONFIG_LOCKDEP`, `CONFIG_DEBUG_ATOMIC_SLEEP`, `CONFIG_DEBUG_SPINLOCK`, lockstat, ftrace IRQ/workqueue events, trace-cmd and device PM/DMA counters. Instrumentation changes timing; do not use a heavily instrumented run as a latency benchmark.

## 12. Exercises

- **Beginner:** classify `mutex_lock()`, `spin_lock()`, `msleep()`, `complete()`, `wait_for_completion()`, `wake_up()` and `kmalloc(GFP_KERNEL)` as sleepable or atomic.
- **Beginner:** explain why `local_irq_disable()` cannot protect a counter shared with another CPU.
- **Intermediate:** design a lock order for device-state mutex, stream mutex and descriptor spinlock. Explain why the IRQ path never takes a mutex.
- **Intermediate:** modify the lab so the consumer waits for each sequence number, not only the final count. Explain how it avoids lost wakeups.
- **Advanced:** design a threaded-IRQ audio DMA completion path. Separate primary-handler work, threaded work, DMA ownership and ALSA period notification.
- **Advanced:** audit SoundWire runtime suspend. Explain why `disable_irq()` closes the in-flight-handler window; then analyze the proposed peripheral-wake follow-up without treating it as merged.
- **Advanced:** write a two-CPU release/acquire producer-consumer example and state exactly which data the flag publishes.
- **Review:** inspect the DMAengine merge and identify every descriptor-map and runtime-PM get/put edge that must balance.

## 13. Knowledge check

1. Why can a process-context function still be unable to sleep?
2. What does `preempt_disable()` protect, and what does it not protect?
3. When is `spin_lock_irqsave()` needed on a non-RT kernel?
4. Why is `raw_spinlock_t` not a general replacement for `spinlock_t`?
5. What is the difference between a wait queue and a completion?
6. Why does a wakeup not by itself publish arbitrary multi-field state safely?
7. What does `smp_store_release()` paired with `smp_load_acquire()` guarantee?
8. Why must DMA descriptor fields be ordered before ownership is handed to hardware?
9. Why is `disable_irq()` different from `synchronize_irq()` and `disable_irq_nosync()`?
10. Why can a SoundWire IRQ/clock race cause intermittent codec enumeration or wake failures?

Answer checkpoints: [interview question bank](../../INTERVIEW-QUESTION-BANK.md), questions 197–206.

## 14. References

Implementation links are pinned to **v7.4-rc4** unless a later commit is named.

- [Lock types and rules](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/locktypes.rst)
- [Preemption and locking](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/preempt-locking.rst)
- [Mutex design](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/locking/mutex-design.rst)
- [Memory barriers](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/wrappers/memory-barriers.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api-howto.rst)
- [include/linux/preempt.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/preempt.h)
- [include/linux/interrupt.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/interrupt.h)
- [include/linux/spinlock.h](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/spinlock.h)
- [kernel/locking/mutex.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/locking/mutex.c)
- [kernel/softirq.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/softirq.c)
- [kernel/irq/handle.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/irq/handle.c)
- [kernel/sched/wait.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/wait.c)
- [kernel/sched/completion.c](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/completion.c)
- [Linux 6.12-rc1 PREEMPT_RT announcement](https://lkml.iu.edu/hypermail/linux/kernel/2409.3/06699.html)
- [SoundWire IRQ/clock race review](https://lkml.iu.edu/2610.1/02715.html)
- [SoundWire proposed peripheral-wake follow-up](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13057.html)
- [DMAengine fixes merge](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78)
- [Qualcomm GENI SPI packing fix](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1)

## 15. Completion criteria

Draw the context graph for a driver, identify every sleepable and atomic path, document lock order, state the memory-ordering contract and prove that waiters/callbacks are drained before their objects are freed. For DMA-capable hardware, also prove that the device has relinquished descriptor and buffer ownership before reuse or release.

**Next lesson:** Lesson 09 — Task State, Process Creation and Scheduler Fundamentals.
