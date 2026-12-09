# Lesson 91 — PREEMPT_RT Internals: Lock Semantics, IRQ Threading and Driver Migration

**Level:** Advanced → Staff engineer  
**Estimated study time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Predecessor:** [Lesson 90 — scheduling, IRQ affinity and real-time budgets](lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md)

> Scope discipline: this lesson explains the PREEMPT_RT design and an audit/migration method. It does not claim the target board, kernel configuration or any driver is RT-safe.

## 1. Learning objectives

By the end, you should be able to:

1. Explain why PREEMPT_RT changes execution context and lock implementation rather than merely increasing scheduler priority.
2. Distinguish `spinlock_t`, `raw_spinlock_t`, `local_lock_t`, mutexes and RT mutex priority inheritance.
3. Trace forced-threaded IRQ handling from registration through primary handler, IRQ thread, masking and teardown.
4. Identify atomic-context assumptions hidden in legacy drivers: sleeping allocation, synchronous waits, lock nesting, per-CPU access and IRQ disable sections.
5. Design a safe migration and validation matrix across RT and non-RT builds.
6. Analyze DMA/audio/PCIe/firmware completion pipelines under priority inversion, reset, hot-unplug and runtime PM.

## 2. Why PREEMPT_RT exists

The engineering problem is bounded response time, not simply average throughput. Conventional kernels contain regions in which preemption is disabled or interrupt work executes in hard interrupt context. Long non-preemptible regions and unbounded interrupt work contribute to worst-case latency.

PREEMPT_RT incrementally makes more kernel execution preemptible and moves much interrupt handling into schedulable threads. The historical RT patch set was developed over many years and its mechanisms have been integrated into mainline in stages. Treat the exact target release/configuration as authoritative: do not assume every out-of-tree RT patch or older vendor kernel has identical semantics.

**Documented design:** most `spinlock_t` instances become RT-mutex-based sleeping locks under PREEMPT_RT; `raw_spinlock_t` retains strict spinning/atomic semantics for low-level regions. IRQ handling is threaded where supported, with explicit exceptions for low-level and timing-critical paths.

**Observed source:** the pinned tree's lock type documentation and RT theory describe these contracts.  
**Engineering interpretation:** the migration task is to find assumptions about *where* a lock is taken, not to mechanically rename lock types.

## 3. Execution model and data flow

Typical threaded interrupt path:

```text
device asserts interrupt
  -> low-level IRQ controller dispatch
  -> primary handler (minimal, atomic)
       identify source / acknowledge or mask as required
       return IRQ_WAKE_THREAD
  -> IRQ thread becomes runnable
       scheduler chooses CPU/priority
       thread_fn performs sleepable work
       complete device protocol / re-enable source
  -> framework callback or completion
  -> consumer task wakes and runs
```

The exact masking and unmasking protocol depends on IRQ chip, `IRQF_ONESHOT`, device status semantics and handler return path. A threaded handler does not magically acknowledge a level-triggered device source. The driver must follow the hardware's documented clear/mask sequence.

### Threaded IRQ registration walkthrough

- `request_threaded_irq(irq, handler, thread_fn, flags, name, dev_id)` installs the primary and optional thread function.
- Primary handler runs in interrupt context. It must not sleep. It determines whether the interrupt belongs to the device, performs the minimum safe acknowledge/mask operations and returns `IRQ_WAKE_THREAD` when deferred work is required.
- `thread_fn(irq, dev_id)` runs in a schedulable thread context and may use sleepable operations, subject to lifecycle and lock rules.
- `IRQF_ONESHOT` keeps the interrupt line masked while the thread is active on supported flow paths; it is not a replacement for device-specific status handling.
- `free_irq()` waits for active handling to quiesce according to IRQ core semantics. The driver must first prevent new device work and ensure its own worker/DMA state is safe.

### Lock semantics audit

| Primitive | RT concern / intended use |
|---|---|
| `spinlock_t` | RT implementation can block/preempt; code must not assume it always disables preemption or is safe in every hard-IRQ context |
| `raw_spinlock_t` | Strict spinning lock; only tiny, bounded low-level critical sections |
| `mutex` | Sleepable ownership; never acquire from hard IRQ/atomic context |
| `local_lock_t` | Expresses per-CPU protection; RT semantics differ from relying on implicit preemption disable |
| `rt_mutex` | Supports priority inheritance for blocking lock ownership |
| `raw_spin_lock_irqsave()` | Low-level atomic section; audit duration and all nested calls |

Do not convert every `spinlock_t` to `raw_spinlock_t`. That often suppresses the immediate context problem while restoring long non-preemptible sections and defeating the latency objective. First determine whether the protected data needs hard-IRQ exclusion, per-CPU serialization, task mutual exclusion or an atomic hardware protocol.

## 4. Priority inheritance and inversion

Classic inversion: low-priority task L owns lock M; high-priority task H blocks on M; medium-priority task X preempts L. H cannot proceed until L runs and releases M. Priority inheritance temporarily boosts L to an appropriate waiter priority so it can make progress.

Limits:
- PI applies to supported blocking lock ownership, not arbitrary device waits or unbounded firmware latency.
- A lock chain can propagate priority, but it cannot make a deadlocked owner run.
- A threaded IRQ can still be starved by an incorrectly configured priority hierarchy.
- A high-priority IRQ thread that monopolizes a CPU can starve the task it is meant to wake.
- Never assume a completion wait automatically inherits priority from its producer.

**Design comparison:** a mutex/RT-mutex around shared process-context state gives clear ownership and PI but may serialize the fast path. A lockless ring with sequence/ownership protocol can reduce blocking but increases memory-ordering, wraparound and teardown complexity. Choose from measured contention and correctness requirements, not ideology.

## 5. Driver migration audit

Search for:
- `spin_lock_irqsave()` called from hard IRQ and task contexts;
- `spin_lock()` used as an implicit preemption-disable/per-CPU primitive;
- `get_cpu()/put_cpu()`, `preempt_disable()`, `local_bh_disable()` assumptions;
- allocations with `GFP_KERNEL` under locks or atomic paths;
- synchronous firmware/mailbox waits under locks;
- `synchronize_irq()`, `free_irq()`, work cancellation or runtime-PM calls while holding locks needed by the handler;
- callbacks that re-enter the driver while locks are held;
- raw locks held across register polling, loops or slow MMIO transactions.

For each critical section document: caller contexts, lock owner, data protected, maximum work, whether it can sleep, interrupt interaction, lock ordering, and teardown owner.

### Example: DMA completion

A hard primary handler should normally capture/acknowledge the interrupt cause and schedule appropriate work. The threaded part may inspect completion records and notify a framework. But DMA ownership must be correct independently of scheduling: use DMA API sync/ownership rules and required barriers before reading descriptors or payload. PREEMPT_RT does not repair a missing DMA barrier or cache maintenance.

### Example: audio/DMIC

A period interrupt may need a very short primary action. A threaded stage can process sleepable control work, but adding a scheduling hop to a hard period deadline may worsen jitter. Keep the actual data movement and period accounting bounded; separate control-plane firmware transactions from real-time data-plane completion.

### Example: PCIe/NVMe

MSI-X queue completions are latency-sensitive. Threading every vector may increase scheduling overhead; a non-threaded hard IRQ path may remain appropriate if it is strictly bounded and compatible with the target RT design. Compare queue polling, threaded completion, and hybrid approaches using end-to-end tail latency.

## 6. Failure-first engineering challenges

1. **Lock semantic change:** a lock formerly taken with interrupts disabled now blocks. A callback re-enters while the owner sleeps. Find the lock cycle; do not blindly replace with raw lock.
2. **IRQ thread starvation:** device status is acknowledged but thread_fn runs too late. Inspect IRQ-thread priority, CPU affinity, competing RT tasks and scheduler traces; priority elevation alone may create starvation elsewhere.
3. **Reset during threaded completion:** reset/remove starts while thread_fn holds a device reference or is about to re-enable interrupts. Introduce a stopping state, mask device source, synchronize IRQ, cancel deferred work, stop DMA, then release mappings and references in an order justified by the device protocol.
4. **Firmware wait under lock:** a control path waits for RPMsg/mailbox while holding a lock required by completion. Firmware timeout becomes a driver deadlock. Drop/restructure the lock around waits and use request generation/cancellation.
5. **CPU hotplug:** IRQ thread and queue workers migrate while a vector or queue is being reconfigured. Respect managed IRQ ownership, hotplug callbacks and online CPU masks; validate concurrent affinity mutation.
6. **Runtime PM:** IRQ thread tries to access registers while runtime suspend gates clocks. Define a PM reference/IRQ wake protocol; do not acquire a sleeping PM reference in hard IRQ context.
7. **Raw-lock creep:** repeated conversions to raw locks make latency unbounded. Track critical-section duration and prove every call site requires atomic exclusion.

## 7. Runnable labs

These labs are instructions, not executed results.

### Lab A — inspect RT configuration and lock contracts

```bash
zcat /proc/config.gz 2>/dev/null | grep -E 'CONFIG_PREEMPT_RT|CONFIG_PREEMPT=' || true
grep -E 'CONFIG_PREEMPT_RT|CONFIG_PREEMPT=' /boot/config-$(uname -r) 2>/dev/null || true
uname -a
```

Expected: one or both configuration sources may report `CONFIG_PREEMPT_RT`; distributions may not expose either config. Absence of output is not proof that RT is disabled.

### Lab B — trace IRQ thread and scheduler handoff

With tracefs available and appropriate privileges:

```bash
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
cd /sys/kernel/tracing
sudo sh -c 'echo 0 > tracing_on; echo > trace'
sudo sh -c 'echo 1 > events/irq/irq_handler_entry/enable'
sudo sh -c 'echo 1 > events/irq/irq_handler_exit/enable'
sudo sh -c 'echo 1 > events/sched/sched_wakeup/enable'
sudo sh -c 'echo 1 > events/sched/sched_switch/enable'
sudo sh -c 'echo 1 > tracing_on'
sleep 2
sudo sh -c 'echo 0 > tracing_on'
sudo cat trace | head -80
```

Expected: available events show IRQ and scheduler activity. Event names and permissions vary by config; inspect `available_events`. Do not infer a specific driver IRQ thread from unrelated system activity.

### Lab C — inspect lock and IRQ implementation

```bash
git clone --depth 1 --branch v7.4-rc6 https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git linux-v7.4-rc6
cd linux-v7.4-rc6
grep -R "PREEMPT_RT" -n Documentation/locking Documentation/core-api/real-time
grep -n "request_threaded_irq" include/linux/interrupt.h
```

Expected: documentation and declarations are located; this does not compile or validate a driver.

### Lab D — static audit candidate driver

```bash
git grep -nE 'spin_lock_irqsave|spin_lock\(|raw_spin_lock|preempt_disable|get_cpu\(|GFP_ATOMIC|synchronize_irq|free_irq' -- drivers/
```

Expected: candidate call sites for manual context/lifetime audit. Grep is not a correctness proof.

## 8. Debugging playbooks

**Audio XRUN only on RT:** capture IRQ entry/exit, IRQ thread wake/run, DMA period sequence, ALSA callback and consumer scheduling. Check trace loss and clock domains. Verify whether the threaded path introduced a deadline miss or exposed an existing unbounded section.

**Lockup after enabling RT:** collect lockdep splat, full stack traces and lock owner/waiter context. Inspect lock ordering and calls to sleepable APIs under raw locks. Reproduce with the smallest driver path.

**PCIe completion stalls after reset:** record controller generation, vector, queue and request sequence. Confirm source mask, IRQ-thread synchronization, outstanding DMA termination and stale completion rejection. Never free descriptor memory while hardware or a thread can still reference it.

## 9. Observability and validation

- Build both RT and non-RT configurations with relevant lock debugging.
- Use lockdep to validate lock ordering; KCSAN for data races; KASAN for lifetime errors; KUnit for pure state/ordering policy.
- Use kselftest or a hardware integration harness for CPU hotplug, IRQ affinity and device recovery.
- Stress reset/remove with IRQ thread active, runtime suspend/resume, firmware crash, delayed completion and queue exhaustion.
- Measure IRQ-to-thread and thread-to-consumer distributions, not only average latency.
- Compare tracing disabled/idle/active to quantify observer overhead.
- For hardware, validate interrupt-controller, DMA/IOMMU and firmware behavior on the actual SoC; emulation does not prove electrical or timing behavior.

## 10. Beginner / intermediate / advanced exercises

- **Beginner:** explain why `spinlock_t` and `raw_spinlock_t` are not interchangeable on RT.
- **Intermediate:** audit a driver function that takes `spin_lock_irqsave()` and calls a mailbox API. Identify the context violation and redesign lock boundaries.
- **Advanced:** design a DMA completion path for RT audio. State which work is hard IRQ, threaded, task context; define priority, buffer ownership, period deadline and reset teardown.
- **Staff:** propose an RT migration plan for a PCIe multi-queue driver. Include lock graph, IRQ priorities, managed affinity, CPU hotplug, runtime PM, firmware recovery, fault injection and acceptance thresholds.

## 11. Source archaeology and pinned references

All code links are pinned to commit `292ac9b693fa0ccb541abb54c60a8507507ce364` (v7.4-rc6), not a moving branch.

- [PREEMPT_RT theory](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/real-time/theory.rst)
- [Lock types and RT semantics](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/locktypes.rst)
- [RT mutex design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/rt-mutex.rst)
- [Locking documentation index](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking)
- [IRQ management implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/irq/manage.c)
- [IRQ API declarations](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/interrupt.h)
- [Scheduler core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/sched/core.c)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)

**Documented fact:** the RT design changes lock and interrupt execution semantics to increase preemptibility.  
**Observed code contract:** consult the pinned locktypes, RT theory and IRQ core sources for the target tree.  
**Engineering interpretation:** choose raw locking only where hardware/IRQ atomicity proves it necessary.  
**Hypothetical proposal:** a particular driver's queue/IRQ/worker architecture must be validated against its actual device and firmware protocol.

## 12. Completion criteria

A driver is not declared PREEMPT_RT-ready because it compiles. Require:
- no sleeping-in-atomic warnings;
- reviewed lock graph and raw-lock justification;
- tested IRQ thread priority/affinity and CPU hotplug;
- safe reset/remove/runtime-PM sequencing;
- DMA ownership and memory lifetime correctness;
- RT and non-RT build/test evidence;
- measured end-to-end latency under contention and fault injection.

**Validation status:** this lesson and commands are authored documentation. No kernel clone/build, RT boot, trace capture, driver audit execution, lockdep, KCSAN, KASAN, KUnit, kselftest or physical hardware experiment was run in this session.
