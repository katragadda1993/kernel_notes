# Lesson 93 — RCU, Refcounting and Object Lifetime Engineering

**Level:** Advanced → Staff engineer | **Study time:** 160–190 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Predecessor:** [Lesson 92 — lockdep and deadlock diagnosis](lesson-92-lockdep-lock-classes-lock-ordering-ww-mutex-deadlock-diagnosis.md)

> A pointer being non-NULL does not mean its object is alive. A grace period is not a reference, and a reference is not device quiescence.

## 1. Learning objectives

By the end, you should be able to:
- distinguish reachability, memory lifetime, logical validity and hardware ownership;
- choose between mutexes, refcount_t/kref, RCU and SRCU based on access patterns;
- explain acquire/release publication, RCU read-side sections and grace periods;
- implement safe lookup-to-reference acquisition without resurrecting freed objects;
- design remove/reset/module-unload paths around IRQs, work, DMA and open file descriptors;
- diagnose leaks, use-after-free, stale callbacks and unbounded callback backlogs;
- validate lifecycle state machines with KUnit, KASAN, KCSAN, refcount diagnostics and stress tests.

## 2. Why these mechanisms exist

A driver object can be reachable through several independent roots: bus/device model, file descriptors, sysfs, IRQ handlers, timers, workqueues, firmware callbacks and DMA completion paths. Removing the device from one registry only removes one root. Freeing memory while another root can still dereference it is a use-after-free.

**Documented design:** RCU separates removal from reclamation. Readers in an RCU read-side critical section may finish using an object; after a grace period, callbacks can reclaim objects no pre-existing reader can still hold through that RCU-protected pointer. Reference counting represents independently owned references. These solve different parts of lifetime.

**Observed source contract:** RCU APIs include `rcu_read_lock()`, `rcu_dereference()`, `rcu_assign_pointer()`, `synchronize_rcu()`, `call_rcu()` and `kfree_rcu()`. `refcount_t` provides hardened reference operations; `kref` packages a common get/put/final-release pattern.

**Engineering interpretation:** first enumerate every reference root and its release event. Then specify when new users are blocked, when existing users drain, when device activity stops, and only then when memory can be reclaimed.

## 3. Four independent questions

1. **Reachability:** Can a new caller discover this object?
2. **Lifetime:** Can any existing caller still dereference it?
3. **Validity:** Is the device/session still operational, or has reset/removal invalidated it?
4. **Hardware ownership:** Can the device still DMA to/from memory or emit an interrupt?

A safe teardown must answer all four. RCU addresses a particular reachability-to-reclamation race. Refcounts keep an object alive for explicit owners. A stopping flag/generation controls logical validity. DMA termination and IRQ synchronization establish hardware quiescence.

## 4. RCU mechanics and API call path

Typical read-mostly lookup:

```c
rcu_read_lock();
obj = rcu_dereference(registry[index]);
if (obj)
        consume_immutable_fields(obj);
rcu_read_unlock();
```

Updater:
```c
old = rcu_dereference_protected(registry[index],
                                lockdep_is_held(&registry_lock));
rcu_assign_pointer(registry[index], replacement);
call_rcu(&old->rcu, reclaim_callback);
```

- `rcu_assign_pointer()` publishes initialized fields with required ordering.
- `rcu_dereference()` performs the matching protected load and documents the access.
- `synchronize_rcu()` blocks until pre-existing normal RCU readers have passed through a quiescent state.
- `call_rcu()` schedules a callback after a grace period; callback context cannot sleep.
- `kfree_rcu()` is appropriate for simple reclamation.
- SRCU is for read-side sections that may sleep; its unlock must match the SRCU domain.

A grace period does **not** wait for readers that begin after the updater starts waiting. Nor does it protect a pointer copied out of the read-side section and used later.

### Lookup then acquire a durable reference

If the caller needs to retain the object after `rcu_read_unlock()`, the object needs a reference protocol. A typical pattern is:
```c
rcu_read_lock();
obj = rcu_dereference(table[key]);
if (obj && !refcount_inc_not_zero(&obj->refs))
        obj = NULL;
rcu_read_unlock();
if (obj) {
        /* durable reference held */
        use_object(obj);
        object_put(obj);
}
```
The updater must first remove the object from lookup, then wait for a grace period before dropping the registry's owning reference. This ordering prevents a reader from loading a pointer while the final owner frees it before the reader can increment the count. Exact implementation must match the object's publication and ownership rules; this is a pattern, not a universal drop-in helper.

## 5. Reference-count design

Use `refcount_t` for hardened counters and `kref` when the standard get/put/final-release structure fits. Define:
- who creates the initial reference;
- each owner that acquires one;
- the exact matching put path, including error unwind;
- which reference owns the registry membership;
- whether the final release may sleep.

Never use a raw atomic counter as an informal lifetime protocol without overflow, underflow and resurrection analysis. Never increment a reference through an unprotected dangling pointer.

## 6. Device lifecycle state machine

```text
LIVE -> QUIESCING -> QUIESCED -> DETACHED -> RECLAIMABLE
  |         |            |          |
  |         |            |          +-- remove discovery roots
  |         |            +------------- IRQ/work/DMA/firmware stopped
  |         +-------------------------- reject new submissions
  +------------------------------------ normal operation
```

Suggested ordering (adapt to bus and hardware contract):
1. Under a short state lock, transition to QUIESCING and advance a generation.
2. Reject new file/ioctl/queue submissions; wake blocked callers with a defined error.
3. Remove the object from lookup registries so no new discovery succeeds.
4. Mask device interrupt sources; synchronize/free IRQs and threaded handlers.
5. Cancel/flush work, timers and tasklets using APIs appropriate to their context; avoid waiting while holding locks needed by callbacks.
6. Stop the engine and prove DMA is quiescent using documented device reset/idle semantics; unmap/free DMA memory only afterwards.
7. Stop firmware endpoints and reject late messages by request ID plus generation.
8. Drop registry and device references. Existing file descriptors may keep a software object alive, but operations must return `-ENODEV` or the ABI-defined terminal error.
9. Reclaim after all independent references and RCU readers are gone.

Do not assume this order can be copied verbatim: some hardware requires source masking before bus-level IRQ synchronization; some reset flows need a completion interrupt. Document the hardware-specific proof.

## 7. Source/API walkthrough

Pinned source references:
- [RCU concepts, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/RCU/rcu.rst)
- [RCU list API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/rculist.h)
- [refcount API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/refcount.h)
- [kref API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/kref.h)
- [RCU implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/rcu)
- [device core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/base)

For archaeology, compare the RCU list helpers with the RCU documentation review checklist and inspect call sites before assuming a list primitive provides object references. The API protects traversal/reclamation only under its stated read-side rules.

## 8. Three designs compared

| Design | Reader cost | Writer/removal cost | Best fit | Main hazard |
|---|---|---|---|---|
| Mutex around lookup/use | Lock/unlock and contention | Wait for users | Low-rate control path | Cannot span IRQ/atomic contexts; serializes readers |
| Refcounted object | Atomic ref traffic | Wait for owners | Open handles, async requests | Lookup-to-get race; forgotten puts |
| RCU + refcount | Very low read-side lookup | Grace period plus ref drain | Read-mostly registries with durable handles | More complex publication/reclamation protocol |

RCU is not automatically faster overall: grace-period latency, callback backlog and memory retained under long readers matter. A mutex may be simpler and safer for low-rate configuration. SRCU is appropriate when read-side access must sleep, at additional accounting cost.

## 9. Failure-first engineering scenarios

### A. Open file descriptor survives hot-unplug
The device disappears while userspace holds an fd. The file-private object must remain allocated until release, but its hardware pointer must be invalidated and operations must reject access. Do not free the object in remove while file ops can still reach it.

### B. DMA completion after reset
A stale completion arrives after queue memory is reused. A queue index alone is insufficient identity. Pair request ID/tag with reset generation; drain/abort outstanding requests and establish DMA quiescence before freeing rings. RCU cannot stop a bus master.

### C. Firmware crash and late response
A response from generation N arrives after restart N+1. Drop it without touching a retired request. Keep request lifetime until timeout/cancel/response ownership resolves; avoid callback use-after-free.

### D. RCU callback backlog
A long reader or stalled grace period retains many retired objects. Track callback backlog and memory growth; bound admission or use a different ownership strategy. Never call `synchronize_rcu()` from atomic context.

### E. Module unload with delayed work
A work item references module text/data after unload begins. Prevent requeue, cancel/flush synchronously from a context that can wait, drain callbacks and ensure no callback can execute module code after exit returns.

## 10. Runnable labs

### Lab 1 — Inspect refcount and RCU contracts in source
```bash
git clone --depth 1 --branch v7.4-rc6 https://github.com/torvalds/linux.git linux-v7.4-rc6
cd linux-v7.4-rc6
git grep -n "refcount_inc_not_zero" include/linux kernel drivers
git grep -n "kfree_rcu" include/linux kernel drivers
git grep -n "synchronize_rcu" drivers
```
Expected: source locations and call sites, not a fixed count (the tree may evolve only when the tag changes). Inspect at least one lookup/remove pair and write down the ownership proof.

### Lab 2 — Build a userspace lifetime model
This is a conceptual model, not a kernel RCU implementation:
```c
// lifetime_model.c
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

struct object { atomic_uint refs; unsigned generation; };
static _Atomic(struct object *) obj;

static void put(struct object *p)
{
    if (atomic_fetch_sub_explicit(&p->refs, 1, memory_order_acq_rel) == 1) {
        printf("reclaim generation=%u\n", p->generation);
        free(p);
    }
}
static void *reader(void *unused)
{
    (void)unused;
    struct object *p = atomic_load_explicit(&obj,
                                            memory_order_acquire);
    if (p) {
        unsigned old = atomic_load_explicit(&p->refs, memory_order_relaxed);
        while (old && !atomic_compare_exchange_weak(&p->refs, &old, old + 1)) {}
        if (old) { printf("reader generation=%u\n", p->generation); put(p); }
    }
    return NULL;
}
int main(void)
{
    struct object *p = calloc(1, sizeof(*p));
    if (!p) return 1;
    atomic_init(&p->refs, 1); p->generation = 7; atomic_store_explicit(&obj, p, memory_order_release);
    pthread_t t; pthread_create(&t, NULL, reader, NULL);
    pthread_join(t, NULL);
    atomic_store_explicit(&obj, NULL, memory_order_release); put(p);
    puts("registry detached");
    return 0;
}
```
Build/run:
```bash
cc -std=c11 -O2 -Wall -Wextra -pthread lifetime_model.c -o lifetime_model
./lifetime_model
```
Expected ordering: one `reader generation=7` line may appear, then `registry detached` and exactly one `reclaim generation=7` line. This simple program's registry load is **not** a safe concurrent RCU lookup: it joins before detach and is only a reference-count ownership demonstration. Extend it only after adding a real safe publication/reclamation protocol; do not mistake atomics for RCU.

### Lab 3 — Kernel diagnostics
On a disposable debug kernel, enable KASAN, KCSAN, refcount diagnostics and RCU debugging where supported. Run targeted driver remove/open/close/reset stress. Record kernel config, exact commit, workload, warning splats and whether the failure reproduces. No test result is claimed here.

## 11. Observability and validation

- KASAN: use-after-free/out-of-bounds evidence.
- KCSAN: sampled data races; absence of a report is not proof.
- refcount diagnostics: underflow/overflow misuse.
- lockdep: lock ordering, not general lifetime proof.
- RCU stall warnings and callback backlog: grace-period progress.
- tracepoints/ftrace: request, reset generation, get/put and teardown transitions.
- KUnit: state machine, get/put balance, generation rejection, failure unwind.
- kselftest/integration: concurrent open/close, remove, reset, suspend and firmware restart.
- Fault injection: allocation failure, timeout, delayed callback, reset at each transition, partial probe and remove during active I/O.

Preserve raw logs and exact config. A clean sanitizer run covers only exercised paths.

## 12. Common mistakes

- Freeing immediately after deleting from a list.
- Treating `synchronize_rcu()` as a wait for all future readers.
- Carrying an RCU pointer beyond unlock without a durable reference.
- Incrementing refcount through a pointer that can already be freed.
- Dropping the last reference before stopping DMA or callbacks.
- Reusing a queue tag without generation/sequence validation.
- Calling a sleeping finalizer from an RCU callback.
- Forgetting an fd, sysfs callback, work item or firmware endpoint as an ownership root.

## 13. Exercises

**Beginner:** Draw ownership roots for a platform driver with one miscdevice fd, IRQ and work item. Identify each get/put or synchronization boundary.

**Intermediate:** Implement an RCU-protected registry with a refcounted object. Explain why removal must unlink, wait for pre-existing lookup readers, then drop the registry reference.

**Advanced:** Design PCIe hot-reset with outstanding DMA, MSI-X handlers, userspace fds and runtime PM. Specify state transitions, request generations, quiescence evidence and all failure unwind paths.

**Staff design review:** Compare RCU+refcount, mutex+refcount and per-device serialized worker for a read-mostly DSP endpoint registry. Quantify reader rate, update rate, callback memory bound, latency budget, teardown complexity and upstream maintainability.

## 14. References

- [RCU concepts](https://docs.kernel.org/RCU/rcu.html)
- [What is RCU?](https://docs.kernel.org/RCU/whatisRCU.html)
- [RCU checklist](https://docs.kernel.org/RCU/checklist.html)
- [refcount_t API](https://docs.kernel.org/core-api/refcount-vs-atomic.html)
- [kref documentation](https://docs.kernel.org/core-api/kref.html)
- [Linux v7.4-rc6 RCU source](https://github.com/torvalds/linux/tree/v7.4-rc6/kernel/rcu)

**Completion criterion:** submit a lifecycle diagram, lock/refcount table, teardown sequence, runnable lab output from your own environment, and a validation matrix. Do not claim correctness from a single clean run.
