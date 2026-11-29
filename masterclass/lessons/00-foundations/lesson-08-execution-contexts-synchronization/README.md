# Lesson 08 lab — execution contexts and synchronization

This external module uses a bounded producer kthread to demonstrate a mutex, short spinlock update, atomic progress counter, predicate-based wait queue, one-shot completion and synchronous kthread shutdown. It does not register a real IRQ and does not prove hard-IRQ, PREEMPT_RT or hardware behavior.

## Build

~~~sh
make KDIR=/path/to/exact/kernel/build W=1
modinfo ./lesson08_sync.ko
readelf -h ./lesson08_sync.ko
~~~

Authoring build:

~~~sh
make -C /tmp/lesson08 KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 W=1
~~~

## Optional disposable-VM test

Only in a disposable VM booted into the exact kernel used for compilation:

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

## Ownership and teardown

The module-init path starts the kthread and waits. Every error path calls `kthread_stop()` before returning because module_exit() is not called after failed initialization. On successful initialization, the producer has signalled completion and the task is synchronously stopped before the module is considered loaded.

The state is static for this one-shot demonstration. A production driver needs a per-device lifetime model, stopping state, IRQ/work/firmware producer shutdown and DMA quiescence.

## Validation record

- Built and linked against Debian 6.12.107+deb13-amd64 headers.
- Repeated build with W=1; no compiler warning was emitted in captured output.
- modinfo and readelf inspection passed.
- Running host kernel was 6.18.57, so the module was not loaded due to header/kernel mismatch.
- Runtime behavior, Sparse, lockdep, KASAN/KCSAN, PREEMPT_RT, arm64 and hardware are unverified.
