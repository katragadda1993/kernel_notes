# Lesson 70 — Crypto Accelerator Performance, Side-Channel Analysis, Hardware Fault Handling and Production Qualification

**Level:** Advanced / senior-staff engineering · **Duration:** 120–150 minutes  
**Baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364).

## Learning objectives

1. Model end-to-end hardware/software break-even rather than quoting peak engine throughput.
2. Threat-model timing, cache, queue, power and observability side channels.
3. Define DMA, IRQ, timeout, reset, firmware-crash and hot-unplug fault behavior.
4. Design exactly-once completion and prove DMA quiescence before freeing memory.
5. Build a reproducible production qualification matrix and state what evidence cannot prove.

## 1. Motivation and architecture

A crypto accelerator is a transaction spanning consumer, Crypto API, provider queue, DMA mapping, interconnect, hardware, IRQ, runtime PM and sometimes secure firmware. Algorithm correctness alone does not prove the complete path safe.

Linux separates algorithm interfaces from providers so consumers can remain provider-independent. The crypto_engine helper centralizes asynchronous request queue/dispatch mechanics; it does not own DMA mapping, hardware reset, PM references or device quiescence.

Pinned source archaeology:
- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [crypto_engine.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c)
- [crypto_engine documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/crypto_engine.rst)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)
- [Runtime PM](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)
- [PCI error recovery](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/PCI/pci-error-recovery.rst)

## 2. Whole-transaction performance model

For request size N, use a measurement model:

    T_hw(N) = submit + PM + DMA-map + queue + engine(N) + IRQ + unmap + completion
    T_sw(N) = dispatch + CPU(N) + completion

These are not API guarantees. Measure the crossover size on the actual platform and workload. Record p50/p95/p99 latency, throughput, CPU cycles/byte, queue depth, PM transitions, energy/operation and contention. Separate cold-start from steady-state.

| Design | Benefits | Costs |
|---|---|---|
| Always hardware | Simple selection, large-buffer throughput | Small-buffer setup overhead; device failure affects all requests |
| Always software | Portable, simple recovery | CPU and energy cost |
| Size-aware dispatch | Can exploit crossover | Tuning, policy complexity, provider observability |
| Fused hardware path | Fewer copies/round trips | Device-specific code and qualification burden |

Priority is not a performance benchmark. Hardware may lose for tiny requests due to DMA mapping, queueing and wakeup overhead. Polling may reduce latency but burns CPU/power; IRQ completion usually improves CPU efficiency but may increase tail latency.

Do not blindly replay a partially executed nonce-bearing or stateful request in software. Fallback requires proof that no externally visible operation occurred and that key, IV, nonce and authentication semantics are preserved.

## 3. Side-channel threat model

Constant-time source is necessary for many primitives but is not a complete system-level proof. Assess:
- secret-dependent branches, memory accesses and arithmetic;
- shared cache, memory-controller and interconnect contention;
- queue occupancy and completion timing visible to other tenants;
- power/EM channels requiring platform-specific measurement;
- error/retry timing differences;
- perf, tracepoints, debugfs and logs exposing sensitive metadata;
- speculative/microarchitectural behavior and provider-specific effects.

For each threat record attacker capability, observation channel, secret, co-residency assumptions, mitigation and residual risk. Do not claim a generic benchmark proves absence of side channels. Use reviewed primitives, isolate tenants, restrict debug interfaces and never log keys or plaintext. Hardware key isolation requires hardware documentation and independent evaluation; a non-exportable-key API alone is not proof.

## 4. Fault model and completion state machine

Consider DMA-map failure, IOMMU fault, descriptor corruption, queue full, lost/duplicate IRQ, timeout, PCIe AER/FLR, firmware crash, clock/reset failure, runtime suspend and hot-unplug.

Conceptual state machine:

    IDLE -> PREPARED -> DEVICE_OWNED -> COMPLETING -> DONE
    PREPARED/DEVICE_OWNED -> ABORTING -> QUIESCED -> FAILED

Use a generation/cookie to reject stale completions after reset. IRQ, timeout and remove must serialize a single terminal transition. This is a design pattern, not a universal implementation prescription.

Safe teardown ordering:
1. Stop accepting new requests and mark the generation stopping.
2. Mask/disable new device interrupts as appropriate.
3. Stop/reset the engine using documented hardware semantics.
4. Prove bus mastering/DMA quiescent using the platform/device contract.
5. Synchronize IRQ handlers, workqueues and callbacks.
6. Complete outstanding requests exactly once.
7. Unmap/synchronize DMA and release PM/interconnect references.
8. Free descriptors, request state and device memory.

A timeout is not proof DMA stopped. An FLR request is not proof every outstanding transaction has drained on every platform.

### Failure-first scenarios

**Late IRQ after timeout:** timeout frees request state; delayed IRQ dereferences it. Test deterministic interleavings, generation tags, KASAN and refcount assertions.

**IOMMU fault mid-SG:** error status arrives while descriptors remain queued. Capture fault address/domain, halt engine, prove quiescence, then unmap.

**Runtime suspend during async work:** submit returns while DMA continues. PM and interconnect references must span hardware ownership through completion or proven abort.

**Firmware crash:** secure firmware owns key slots/queues. Treat restart as a new generation, invalidate stale handles and reject old completions.

**PCIe hot reset/removal:** coordinate AER/reset callbacks, stop submissions, quiesce bus mastering and drain work before freeing BAR-backed state.

**Queue exhaustion:** define bounded backpressure and fairness; never replace queue limits with unbounded work allocation.

## 5. Call path and ownership

1. Consumer allocates transform/request and configures key, IV and authsize.
2. Crypto API dispatches to selected provider.
3. Driver validates flags, lengths, alignment and key representation.
4. Driver acquires PM/interconnect resources.
5. Driver maps SG entries and builds descriptors.
6. Hardware owns mapped buffers until completion.
7. IRQ acknowledges status and schedules completion processing.
8. Driver checks generation/status, synchronizes/unmaps buffers, releases PM and finalizes exactly once.

Exact APIs vary by algorithm/provider. crypto_engine does not automatically solve DMA, PM, IRQ or recovery lifetime.

## 6. Runnable lab A — software baseline

This measures OpenSSL software behavior only; it does not claim to benchmark a kernel hardware provider.

    openssl version
    openssl speed -evp aes-128-gcm -bytes 64
    openssl speed -evp aes-128-gcm -bytes 1024
    openssl speed -evp aes-128-gcm -bytes 16384

Expected: per-size statistics if this OpenSSL build offers AES-GCM. If unavailable, record the error and inspect openssl list -cipher-algorithms. Results depend on CPU, build, provider and frequency.

## 7. Runnable lab B — inspect providers/config

    grep -E '^(name|driver|module|priority|type|async)' /proc/crypto
    grep -E 'CONFIG_CRYPTO_(SELFTESTS|SELFTESTS_FULL|ENGINE)' /boot/config-$(uname -r) 2>/dev/null || true
    dmesg | grep -iE 'crypto|qce|caam|ccp|safexcel'

Expected: registered algorithm records may expose driver and priority. Fields depend on kernel/config. Absence from dmesg alone does not prove no provider exists. Verify provider selection with device-specific evidence.

## 8. Runnable lab C — exactly-once C11 model

Save as completion.c:

    #include <stdatomic.h>
    #include <stdbool.h>
    #include <stdio.h>
    enum state { ACTIVE, DONE, FAILED };
    static atomic_int state = ACTIVE;
    static bool finish(enum state terminal)
    {
        int expected = ACTIVE;
        return atomic_compare_exchange_strong(&state, &expected, terminal);
    }
    int main(void)
    {
        bool irq = finish(DONE);
        bool timeout = finish(FAILED);
        printf("irq=%d timeout=%d state=%d\\n", irq, timeout, atomic_load(&state));
        return !(irq && !timeout && atomic_load(&state) == DONE);
    }

Build/run:

    cc -std=c11 -O2 -Wall -Wextra completion.c -o completion
    ./completion

Expected: irq=1 timeout=0 state=1. Reverse calls to model timeout winning; add threads and randomized scheduling. This model does not prove DMA quiescence, callback lifetime or IRQ synchronization.

## 9. Observability and qualification

Record provider identity, size bucket, direction, queue depth, enqueue/completion timestamps, status, PM balance, DMA map/unmap counts, mapped nents, IOMMU faults, reset generation and completion assertions. Record p50/p95/p99, throughput, CPU cycles/byte and energy where measurable. Never log key material or plaintext.

Validation plan:
- KUnit: state machine, descriptor builder and error-unwind helpers.
- kselftest/AF_ALG: user-visible API behavior.
- testmgr: KAT, negative, boundary and SG layouts.
- KASAN/KCSAN/lockdep: memory, races and lock ordering.
- Fault injection: map failure, queue full, lost IRQ, timeout, PM error.
- Stress: concurrent clients, reset, suspend/resume, remove.
- Hardware: IOMMU faults, PCIe recovery, clock/reset and firmware restart.
- Benchmark: size/concurrency regimes with thermal/frequency controls.

A KAT does not prove side-channel resistance, fault containment, DMA safety or certification.

## 10. Qualification matrix

| Dimension | Cases |
|---|---|
| Sizes | minimum, block/page boundary, large/max |
| SG | single, fragmented, unaligned, chained, in/out-of-place |
| Concurrency | single, multi-CPU, queue full, mixed clients |
| Lifecycle | probe, remove, suspend/resume, reset, hot-unplug |
| Faults | map failure, IOMMU, lost/duplicate IRQ, timeout |
| Security | invalid key/tag, revoked key, tenant isolation, log review |
| Performance | cold/warm, p50/p99, throughput, CPU, energy |
| Recovery | firmware crash, FLR, failed reset, repeated restart |

Set product-specific acceptance thresholds; do not invent universal targets.

## 11. Exercises

**Beginner:** Explain why OpenSSL throughput does not prove kernel hardware-provider selection. Inspect /proc/crypto and distinguish algorithm, driver and priority.

**Intermediate:** Design a size-bucket benchmark. Extend the C11 model with generation tags. Write KUnit cases for descriptor-build unwind.

**Advanced:** Design PCIe reset/remove with outstanding DMA/MSI-X. Threat-model queue timing across tenants. Propose safe size-aware dispatch. Define evidence for constant-time and key-isolation claims. Produce a qualification report separating executed, planned and unsupported tests.

## References

- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [crypto_engine.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)
- [Runtime PM](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)
- [PCI error recovery](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/PCI/pci-error-recovery.rst)

## Evidence and validation record

Instructional content only. No kernel build, accelerator benchmark, side-channel experiment, DMA/IRQ/PM fault injection, KUnit, kselftest, sanitizer, energy measurement or physical hardware qualification is claimed as executed.
