# Lesson 92 — Lockdep, Lock Classes, Lock Ordering, ww_mutex and Driver Deadlock Diagnosis

**Level:** Advanced → Staff engineer | **Study time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364  
**Predecessor:** [Lesson 91 — PREEMPT_RT lock semantics](lesson-91-preempt-rt-locking-irq-threading-driver-migration.md)

> A lockdep-clean run covers only the executed paths and enabled configuration. It is evidence, not a proof of deadlock freedom.

## 1. Learning objectives

You will learn to read lockdep circular-dependency reports as graphs; distinguish lock classes, instances and subclasses; diagnose ABBA and IRQ-context inversions; use lockdep assertions without hiding bugs; understand wound/wait mutex acquisition and retry; and design lock/lifetime protocols for DMA, PCIe, audio, firmware IPC, runtime PM and teardown.

## 2. Why lockdep exists

Driver deadlocks are usually path-composition failures. Two functions can each look correct while acquiring shared locks in opposite order. Rare paths—runtime resume, error unwind, CPU hotplug, reset, remove or callback re-entry—often expose the cycle.

**Documented design:** lockdep dynamically tracks observed lock-class dependencies and validates ordering and interrupt-context usage.  
**Observed implementation:** the pinned tree has lockdep maps, class keys, dependency-chain tracking, subclass handling and IRQ-context checks.  
**Engineering interpretation:** a report is a counterexample to the assumed lock-order contract. Reconstruct both acquisition paths before changing code.

Lockdep does not model every firmware wait, device protocol, lockless algorithm or DMA ownership rule. A driver can hang without a lockdep warning.

## 3. Dependency graph: class, instance and edge

A lock instance is one concrete mutex/spinlock object. A lock class groups instances that share an ordering contract. If code acquires A and then B, lockdep observes A → B. Another path acquiring B then A adds B → A and closes a cycle.

    Path 1: acquire A -> acquire B
    Path 2: acquire B -> acquire A
    Graph:  A -> B -> A

A report usually includes the earlier dependency and the acquisition that closes the cycle. Read both stacks. Record class name, subclass, task context, IRQ context and caller.

### Subclasses

If a parent lock must nest before a child lock of the same class, a subclass can express the hierarchy. It does not serialize anything and does not make a real cycle safe. Before adding a subclass, prove an invariant such as: parent is always acquired before child, and no callback, error path or teardown path acquires child before parent.

## 4. APIs and call path

- mutex_init(), mutex_lock(), mutex_unlock(): mutex lifecycle and ownership.
- spin_lock(), spin_unlock(), spin_lock_irqsave(): spinlock operations; semantics differ on PREEMPT_RT.
- lockdep_set_class() / lockdep_set_subclass(): describe a real class/hierarchy distinction.
- mutex_lock_nested() and nested spinlock variants: declare a known nesting level.
- lockdep_assert_held(): check/document a caller-held-lock precondition.
- lockdep_assert_not_held(): assert a helper is called without a particular lock.
- lockdep_is_held(): diagnostic predicate, not synchronization.
- lockdep_off()/lockdep_on(): specialized suppression, not a routine warning fix.

Conceptual report path:
1. Lock operation reaches lockdep instrumentation.
2. Lock class key and subclass are resolved.
3. Current task's held-lock chain is examined.
4. Dependency from held classes to the new class is checked.
5. A cycle triggers a report with dependency and acquisition stacks.
6. IRQ-context usage checks can identify task/IRQ unsafe combinations.

Annotations must describe a proven contract. Never use them to silence an unexplained report.

## 5. ABBA diagnosis and redesign

Build a table before editing:

| Path | First lock | Second lock | Context |
|---|---|---|---|
| Runtime resume | pm_lock | state_lock | task |
| Remove/reset | state_lock | pm_lock | task |

Viable redesigns:
- Establish one global order and enforce it in every callback and unwind path.
- Split a long operation into locked state update, unlock, slow operation, relock and revalidate.
- Use a state machine and references so teardown waits without holding a lock required by completion.
- Serialize through one worker if the throughput/latency cost is acceptable.

Unlocking around a slow call creates a revalidation obligation: device may have been removed, reset generation may have changed, or runtime PM may have suspended it.

## 6. ww_mutex and multi-object reservation

Graphics and memory-management transactions sometimes reserve multiple objects in an order not known in advance. Ordinary nested mutexes can deadlock if two transactions acquire objects in opposite orders.

The wound/wait protocol uses a shared ww_class and transaction context. A contending context can wound a younger holder; the wounded transaction backs out and retries. Callers must handle -EDEADLK, release already-held reservations, use the prescribed slow-lock/backoff path and retry without stale assumptions.

Conceptual flow (not drop-in code):

    ww_acquire_init(&ctx, &reservation_ww_class);
retry:
    for_each_object(obj) {
        ret = ww_mutex_lock(&obj->resv_lock, &ctx);
        if (ret == -EDEADLK) {
            ww_mutex_backoff(&obj->resv_lock, &ctx);
            goto retry;
        }
        if (ret)
            goto unwind;
    }
    /* operate with all reservations held */
    unlock_all_in_reverse_order();
    ww_acquire_fini(&ctx);

This is deliberately schematic. Follow the exact v7.4-rc6 API and subsystem wrapper. Do not invent a private wound/wait protocol for ordinary driver locks.

**Design comparison:** globally sort object addresses and lock in order (simple when the complete set is known and stable) versus ww_mutex (supports dynamic acquisition/retry but adds protocol complexity and retry cost). A single serialized worker simplifies ownership but may bottleneck throughput and tail latency.

## 7. Driver call graphs

### DMA completion versus teardown
Possible cycle: completion worker takes queue_lock then state_lock; reset takes state_lock then queue_lock. Establish one order or mark STOPPING under state_lock, drop it, quiesce IRQ/work/DMA, then retire descriptors. A lock release does not mean the device stopped DMA.

### PCIe runtime PM and recovery
Queue path holds queue_lock while requesting runtime resume; PM callback needs queue_lock to reinitialize the queue. Acquire PM reference before queue serialization, or split the operation and revalidate device generation after reacquiring. Drain/abort requests before freeing rings.

### Audio/ASoC/DSP IPC
Control ioctl holds component_lock while waiting for DSP response; mailbox callback needs component_lock. Never wait for firmware while holding a lock required by completion. Use request ID, firmware generation, timeout/cancel and late-response rejection.

### Multi-object memory/graphics
Use the subsystem ww_mutex protocol for dynamic reservation sets. Every retry must unwind all reservations and retain valid object references.

## 8. Failure-first challenges

1. **IRQ inversion:** task context holds a lock; hard IRQ interrupts it and attempts the same lock. Inspect IRQ safe/unsafe report, not only ABBA.
2. **Callback re-entry:** PM, bus, ASoC or mailbox callback re-enters while caller holds a lock. Map callback boundaries and assert preconditions.
3. **Reset generation race:** worker drops a lock for slow work; reset advances generation; worker resumes against stale hardware state. Revalidate generation and hold a reference.
4. **Teardown deadlock:** remove calls cancel_work_sync() while holding a lock needed by the worker. Release it before synchronous cancellation.
5. **CPU hotplug:** lock ordering interacts with CPU-hotplug callbacks and per-CPU state. Stress CPU offline with queue and IRQ reconfiguration.
6. **Firmware crash/backpressure:** timeout is not cancellation; late response must be rejected by request and firmware generation.
7. **PREEMPT_RT:** lock semantics change; audit contexts and raw-lock boundaries rather than converting every spinlock to raw.
8. **Lockless false confidence:** lockdep does not prove DMA barriers, cache maintenance, descriptor ownership or device quiescence.

## 9. Labs (instructions only; not executed)

### A. Configure a disposable debug kernel

Where supported, enable:
    CONFIG_LOCKDEP=y
    CONFIG_PROVE_LOCKING=y
    CONFIG_DEBUG_LOCK_ALLOC=y
    CONFIG_DEBUG_MUTEXES=y
    CONFIG_DEBUG_SPINLOCK=y
    CONFIG_LOCK_STAT=y

Then:
    make olddefconfig
    make -j"$(nproc)"

Expected: Kconfig resolves dependencies; options vary by architecture/config. No build or boot is claimed.

### B. Inspect reports and configuration

    zcat /proc/config.gz 2>/dev/null | grep -E 'LOCKDEP|PROVE_LOCKING|LOCK_STAT' || true
    sudo dmesg -T | grep -A35 -B8 -E 'possible circular locking|inconsistent lock state|possible recursive locking'

Expected: config lines and any report present. No output is not proof of safety.

### C. Lock statistics

    sudo mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
    sudo cat /proc/lock_stat | head -80

Expected: statistics only when enabled and collected. Lockstat overhead can perturb timing.

### D. Source archaeology

    git clone --depth 1 --branch v7.4-rc6 https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git linux-v7.4-rc6
    cd linux-v7.4-rc6
    grep -R "lockdep_assert_held\|lockdep_set_class\|mutex_lock_nested" -n drivers include/linux
    grep -R "ww_acquire_init\|ww_mutex_backoff" -n drivers/gpu

Expected: candidate call sites for manual audit; grep is not proof.

### E. Graph a report
Copy both acquisition stacks from a disposable test report. Label lock class, context and caller; draw edges; identify cycle; propose one invariant or redesign. Never inject a kernel deadlock on production hardware.

## 10. Debugging playbooks

**A → B and B → A:** preserve full splat; identify classes/subclasses and both stacks; map callbacks/error paths; choose one order or split the operation; rerun fault-injected paths.

**Hang, no lockdep warning:** collect task stacks (on a test system, SysRq-w), wait channels, lock owners if available, workqueue/IRQ state and firmware request IDs. The wait may not be represented as a lock dependency.

**Only on PREEMPT_RT:** compare lock types and contexts; inspect hard IRQ, threaded IRQ, softirq, local_lock and raw lock paths.

**Reservation retry loop:** verify -EDEADLK unwind releases every acquired reservation and follows slow-lock/backoff contract; ensure retry holds valid references.

## 11. Validation strategy

- Lockdep/PROVE_LOCKING: exercised dependency and IRQ-context checks.
- LOCK_STAT: contention evidence; account for overhead.
- KUnit: test state-machine transitions and retry/unwind bookkeeping.
- KCSAN: data races; KASAN: lifetime errors; neither proves lock ordering.
- kselftest/integration: concurrent open/close, reset, remove, PM, CPU hotplug and injected errors.
- Fault injection: probe failure, delayed firmware response, timeout, DMA error and interrupt storm.
- Trace lock contention, workqueue, IRQ, PM and request-generation events.
- Validate PCIe reset, DMA quiescence, audio deadlines and firmware restart on actual hardware.

Acceptance evidence must state kernel commit/config, workload, duration, report artifacts and untested paths. “No lockdep splat” is not a universal correctness certificate.

## 12. Exercises

- **Beginner:** draw ABBA graph and explain why a single-thread test may not hang.
- **Intermediate:** inspect cancel_work_sync() while a state mutex is held; determine whether worker needs it and redesign teardown.
- **Advanced:** design lock order for PCIe reset, runtime PM and IRQ completion, including generation checks and DMA stop.
- **Staff:** compare sorted locking, ww_mutex and serialized worker for dynamic multi-object reservation.
- **RT staff:** analyze a warning only when threaded IRQ and task context share a lock; distinguish real inversion from annotation misuse.

## 13. Pinned upstream references

All code links use v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364:

- [Lockdep design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/lockdep-design.rst)
- [Lockdep implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/locking/lockdep.c)
- [Lockdep API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/lockdep.h)
- [Lock types and PREEMPT_RT](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/locktypes.rst)
- [Mutex design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/mutex-design.rst)
- [Wound/wait mutex design](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/ww-mutex-design.rst)
- [ww_mutex implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/locking/ww_mutex.h)
- [DRM reservation users](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/gpu/drm)

**Evidence discipline:** documentation is the documented contract; pinned source is observed implementation; driver call graphs are engineering examples, not claims about proprietary hardware.
