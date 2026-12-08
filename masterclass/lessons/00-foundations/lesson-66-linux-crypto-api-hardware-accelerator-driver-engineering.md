# Lesson 66 — Linux Crypto API Implementation and Hardware Accelerator Driver Engineering

**Track:** Linux Kernel Programming Basics-to-Advanced  
**Level:** Intermediate → advanced → staff  
**Study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364  
**Previous:** [Lesson 65 — Kernel keyrings and Crypto API internals](lesson-65-kernel-keyrings-crypto-api-asymmetric-pkcs7-x509.md)

> Reuse reviewed kernel algorithms and subsystem interfaces. Do not implement cryptographic primitives in a device driver or invent a private crypto ABI.

## 1. Learning objectives

1. Select the right Crypto API family: shash/ahash, skcipher, AEAD, akcipher, sig, KPP or RNG.
2. Trace synchronous and asynchronous requests through transform selection, algorithm registration, queues and completion.
3. Explain crypto_engine and what it deliberately does not manage.
4. Design DMA-backed requests with explicit buffer, descriptor, transform and device ownership.
5. Retain runtime-PM and interconnect votes until asynchronous hardware completion.
6. Handle queue-full, timeout, cancellation, reset, suspend and teardown without double completion or use-after-free.
7. Compare driver-owned queues, crypto_engine and software fallback with measurable criteria.
8. Validate using crypto selftests, KUnit, fault injection, tracing and hardware-specific tests.

## 2. Why the architecture exists

The Crypto API separates the requested operation from its implementation. Consumers such as dm-crypt, IPsec, filesystem integrity, module verification and firmware verification should not need to know whether an algorithm uses generic CPU code, SIMD, a PCIe accelerator or an SoC crypto block.

The algorithm registry selects an implementation by name, type, flags, priority and capability contract. A driver registers an implementation; it does not make arbitrary hardware usable merely by exposing registers.

The asynchronous API exists because hardware completion may occur after submit returns. The request and callback contract must survive that interval. crypto_engine is a queue manager and request pump. It is not a DMA mapper, reset manager, power manager or proof that hardware stopped touching memory.

**Documented design:** [Crypto Engine documentation](https://docs.kernel.org/crypto/crypto_engine.html) describes the queue-manager model. [Crypto API architecture](https://docs.kernel.org/crypto/architecture.html) describes algorithm/transform separation.  
**Source observation:** see pinned source links in §4.  
**Engineering interpretation:** shared queue plumbing reduces duplication, but the driver still owns DMA, IRQ, PM and hardware lifetime.

## 3. Algorithm families and choosing a contract

| Family | Typical use | Key distinction |
|---|---|---|
| shash | synchronous hash | executes in caller context |
| ahash | asynchronous hash | scatterlist/request may complete later |
| skcipher | confidentiality without authentication | IV plus source/destination SG |
| AEAD | authenticated encryption | associated data, payload, IV and tag |
| akcipher | public-key cipher operations | encrypt/decrypt contract; not synonymous with signature |
| sig | signature sign/verify | explicit signature operation contract |
| KPP | key agreement | public values and shared secret |
| RNG | random bytes | provider-specific quality/seed contract |

Do not select an API solely because hardware has a similarly named opcode. An AEAD implementation must preserve associated-data and tag semantics, including in-place operation and authentication failure. A modular-exponentiation block is not automatically a complete sig implementation.

A synchronous software implementation may beat an accelerator for small messages after queueing, DMA mapping, PM and interrupt costs are counted. Async hardware can improve throughput for large requests or concurrent clients, but increases state and recovery complexity.

Do not promise that every caller observes an asynchronous return. Crypto API flags and implementation selection matter. Consumers must follow the API return/callback contract, including backlog notification where applicable.

## 4. Pinned source archaeology

All links point to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto Engine documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/crypto_engine.rst)
- [Crypto Engine implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c)
- [QCE core driver](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/core.c)
- [QCE common request handling](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/common.c)
- [QCE register definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/regs-v5.h)
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)
- [Runtime PM documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)

### Representative asynchronous call path

1. Consumer allocates/configures a transform and request, supplies source/destination scatterlists, IV/associated data and callback.
2. Crypto API resolves the transform to a registered implementation.
3. Driver validates request shape and limits before transferring ownership to its queue.
4. crypto_transfer_*_request_to_engine() enqueues the generic async request. The engine pump invokes the driver's operation in worker context.
5. Driver prepares hardware: acquire/retain runtime PM, configure clocks/interconnect, map or sync SG buffers, build descriptors and program registers.
6. Driver publishes descriptors with required DMA ordering and rings the device doorbell.
7. Hardware completes; IRQ captures/acknowledges status and schedules the completion path.
8. Completion reads result, synchronizes/unmaps DMA, releases PM/votes and calls the matching crypto_finalize_*_request() exactly once.
9. Crypto Engine invokes request completion and pumps further work.

The callbacks and request types differ by algorithm family. Never copy a skcipher example into ahash/AEAD without checking its request and finalization API.

### What crypto_engine does not do

- Map scatterlists or choose DMA direction.
- Hold runtime-PM references until hardware completes.
- Stop bus mastering or synchronize IRQ during remove.
- Define hardware timeout/reset semantics.
- Guarantee callback code can free driver-private memory.
- Make a hardware queue unlimited.

## 5. Request state machine and ownership

A teaching state model:

    NEW -> VALIDATED -> QUEUED -> PREPARING -> SUBMITTED
                                      |          |
                                      v          v
                                    FAILED   COMPLETING -> DONE
                                                 ^
                                                 |
                                           TIMEOUT/RESET

Production code needs a single terminal transition guarded by a lock or atomic state protocol. Completion, timeout and reset race to claim completion; only the winner may unmap buffers, release PM and notify Crypto API.

For each request record:
- request pointer and transform/device reference;
- reset generation/epoch;
- DMA mappings and directions;
- descriptor/cookie ownership;
- PM usage reference and interconnect vote;
- deadline/timer/work item;
- terminal state and completion status.

Do not use a request pointer after invoking completion unless the API explicitly guarantees its lifetime. A consumer may free or reuse the request from its callback.

## 6. DMA and hardware submission

1. Validate lengths and overflow-safe arithmetic before mapping.
2. Map SG with the DMA API using the correct device/direction; retain mapped-entry count separately from original entries.
3. Check mapping errors and hardware alignment/segment limits.
4. Build descriptors from DMA addresses returned by the DMA API, never casts of CPU pointers or physical addresses.
5. For non-coherent systems, obey map/sync ownership transitions.
6. Publish descriptor contents before the MMIO doorbell using the appropriate DMA ordering and MMIO accessor contract.
7. On completion, establish device completion before reading result memory; sync/unmap before CPU consumption.
8. Unmap exactly once on success, error, timeout or reset.

A coherent descriptor ring does not make streaming payloads coherent. A 64-bit DMA mask does not mean every request maps to one segment or meets hardware boundary restrictions.

## 7. Power, clocks and interconnects: asynchronous lifetime

A subtle error is to call pm_runtime_resume_and_get(), submit DMA, then pm_runtime_put_autosuspend() as soon as the submit function returns. The device may autosuspend while DMA is active.

The PM reference must cover the entire hardware-use interval:
- acquire before touching powered registers/engine;
- retain while submitted work is in flight;
- release on dispatch failure, completion, timeout/reset only after hardware is quiescent, and every cancellation path;
- pair every successful get with exactly one put.

Interconnect votes and clocks have the same lifetime issue. Queued-but-not-submitted work may not need the full vote; in-flight DMA does.

### QCE review case — December 7, 2026

A [QCE v15 patch posted 2026-12-07](https://lkml.rescloud.iu.edu/2612.0/17768.html) reports that the driver held a runtime-PM reference only until its queue handler returned, while DMA completed later. Autosuspend could gate clocks and drop the interconnect vote before completion.

**Classification:** proposed/review as observed in the posting; do not assume it is merged or present in v7.4-rc6.  
**Old behavior:** PM put at queue-handler return.  
**Proposed behavior:** release from async completion or dispatch-failure path.  
**Call path:** QCE queue dispatch -> hardware request -> DMA callback -> async done work.  
**Risk:** leaked PM refs on rare errors versus premature suspend if released too early.  
**Validation:** runtime-PM tracepoints, interconnect vote observation, delayed DMA, injected errors and autosuspend stress.

## 8. Queue architecture trade-offs

| Design | Strength | Cost / risk |
|---|---|---|
| Driver-owned queue | batching, multi-channel control | more custom concurrency and completion code |
| crypto_engine | shared queue/pump pattern | may not fit multi-channel/retry semantics; driver owns DMA/PM |
| Synchronous polling | simple for tiny bounded operations | CPU occupation, poor concurrency, latency spikes |
| Per-CPU/per-channel queues | throughput, less contention | more rings, affinity, memory and reset complexity |
| Software fallback | works without accelerator; useful for small inputs | CPU cost and provider-selection considerations |

Choose using request-size distribution, queueing latency, throughput, CPU cycles/byte, energy/operation, tail latency, memory, concurrency and reset recovery. Peak throughput alone is insufficient.

## 9. Failure-first investigations

1. **Completion after timeout:** timeout worker and IRQ race. A single terminal-state transition prevents double unmap, PM put and callback. Reset only after preventing new submissions and establishing which descriptors remain device-accessible.
2. **PCIe fatal error/FLR during request:** stop submissions, prevent bus mastering as required, recover the device, synchronize IRQ/work, then complete outstanding requests. Do not free DMA buffers merely because FLR was requested; prove transactions are quiesced.
3. **Runtime suspend during DMA:** trace PM usage and completion. Retain the reference through in-flight work; do not release until DMA has stopped.
4. **Queue full:** propagate bounded backpressure according to Crypto API contract. Do not spin in submit context or silently drop requests.
5. **Malformed hardware result:** validate status, output length and authentication tag before exposing output. AEAD authentication failure is not successful plaintext.
6. **Probe/remove race:** block new requests, stop/drain queue, quiesce hardware, synchronize IRQ/callbacks, unregister algorithms after no request can reach device state, then release DMA/MMIO/PM resources.

## 10. Error handling map

| Error | Likely layer | Investigation |
|---|---|---|
| -ENODEV | absent/removed device | bus and probe state |
| -EINVAL | request shape | lengths, IV, flags, alignment |
| -ENOMEM | allocation/queue resources | bounded allocation and unwind |
| -ENOSPC | hardware queue full | retry/backlog semantics |
| -ESHUTDOWN | engine stopped | lifecycle/submission gate |
| -ETIMEDOUT | hardware completion | IRQ, clocks, reset, DMA |
| -EIO | hardware failure | status registers and recovery |
| -EBADMSG | authentication/integrity | tag and input corruption |
| -ENOPKG | provider unavailable | config, module and registration |

Preserve the original cause; do not translate every failure to -EIO.

## 11. Runnable/documented labs

These are instructions, not claims of execution in this run.

### Lab 1 — Inspect registered algorithms

    uname -r
    grep -E '^(name|driver|module|priority|type|async|blocksize|ivsize)' /proc/crypto | less
    zgrep -E 'CONFIG_CRYPTO_(DEV|ENGINE|QCE|AES|SHA)' /proc/config.gz 2>/dev/null || true

Expected: registered algorithms/providers for the running kernel. Absence of QCE in /proc/crypto does not prove physical hardware absence; config, driver, firmware description and probe state matter.

### Lab 2 — Crypto test manager, disposable kernel only

    grep -E 'CONFIG_CRYPTO_MANAGER|CONFIG_CRYPTO_TEST' /boot/config-$(uname -r) 2>/dev/null
    sudo modprobe tcrypt mode=0
    dmesg | tail -n 80

Expected: test-manager output if the module and selected mode are configured; otherwise a clear absence/error. Consult the target kernel's tcrypt documentation before choosing modes. Do not run disruptive tests on production systems.

### Lab 3 — Inspect QCE source and PM ownership

    git checkout v7.4-rc6
    git grep -nE 'crypto_engine|pm_runtime_|dma_map_sg|dma_unmap_sg|async_request_done' -- drivers/crypto/qce crypto/crypto_engine.c
    git log --oneline -- drivers/crypto/qce/core.c | head -n 20

Expected: locations for engine dispatch, PM acquire/release, DMA mapping and completion. Compare the target checkout with the QCE v15 review; do not assume the proposal is in the tag.

### Lab 4 — Model terminal arbitration in userspace

Build a C11 model with three threads representing IRQ completion, timeout and reset. Protect request state with a mutex or atomic compare-exchange. Exactly one path increments callback_count, unmap_count and pm_put_count. Repeat randomized interleavings under ThreadSanitizer. This validates only the model, not kernel DMA/IRQ/PM behavior.

### Lab 5 — Hardware validation plan

On a supported board, record request size, queue depth, PM usage, interconnect vote, DMA mapping count, IRQ latency and completion status. Stress small/large requests, in-place/out-of-place operations, queue saturation, autosuspend while queued/in-flight, system sleep, timeout, DMA error and reset. Capture runtime-PM, IRQ, workqueue and DMA trace events where available.

Never claim a test passed without board, kernel commit, config, firmware, workload and output.

## 12. Observability and validation

- /proc/crypto: registered algorithms and driver names.
- dynamic debug and device logs: driver state.
- ftrace: IRQ, workqueue, runtime-PM and function ordering.
- lockdep: lock inversion.
- KASAN/KFENCE: lifetime errors.
- KCSAN: data races.
- KUnit: request-state and error-unwind helpers.
- crypto test manager/kselftest: algorithm behavior.
- fault injection: allocation, mapping, queue, timeout and reset paths.
- perf: CPU cost and queueing overhead.

A known-answer test validates algorithm output, not DMA coherency, PM lifetime, reset safety or device removal.

## 13. Exercises

**Beginner**
1. Explain why shash and ahash have different completion semantics.
2. Inspect /proc/crypto and identify name, driver, priority and async property.
3. Draw a request from consumer API to callback.
4. Explain why crypto_engine is not a DMA engine.

**Intermediate**
5. Add a bounded queue model with explicit -ENOSPC and backlog behavior.
6. Create a resource ledger for one AEAD request: SG map, descriptor, PM ref, vote, timer and callback.
7. Compare one global queue with per-channel queues for a multi-ring accelerator.
8. Design a test proving PM remains active until DMA completion.

**Advanced/staff**
9. Design timeout/IRQ/reset arbitration for exactly-once completion.
10. Determine whether concurrent requests on one transform are safe or require serialization.
11. Define proof required before freeing buffers after FLR or firmware crash.
12. Propose metrics for throughput, tail latency, energy/op, CPU cycles/op and recovery time.

## 14. Upstream contribution checklist

- Search existing drivers and subsystem abstractions first.
- Identify algorithm family and Crypto API contract.
- Validate against upstream test vectors.
- Document hardware limits, DMA width/alignment, SG support and key storage model.
- Use standard DMA, PM, reset, interconnect and IRQ frameworks.
- Include queue saturation, timeout, suspend, reset and remove tests.
- Separate generic algorithm logic from register/descriptor code.
- Run crypto tests, sparse/smatch, KASAN/KCSAN and build matrix.
- Explain fallback/priority behavior; do not claim acceleration is always faster.
- Send focused patches to crypto maintainers with exact evidence.

## 15. References

1. [Crypto API architecture — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
2. [Crypto Engine — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/crypto_engine.rst)
3. [crypto_engine.c — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c)
4. [QCE core — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/core.c)
5. [DMA API HOWTO — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/dma-api-howto.rst)
6. [Runtime PM — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/power/runtime_pm.rst)
7. [QCE PM lifetime review, 2026-12-07](https://lkml.rescloud.iu.edu/2612.0/17768.html)

---
**Validation status:** lesson and lab instructions authored; no kernel build, crypto selftest, QCE device test, DMA/IRQ/PM experiment, KUnit, kselftest, sanitizer, benchmark or physical hardware validation was executed in this run.
