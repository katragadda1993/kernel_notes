# Lesson 68 — Linux Crypto Templates and Composed Cryptographic Constructions

**Level:** Advanced / staff engineering · **Duration:** 120–150 minutes  
**Sequence:** Continues Lesson 67. Focus: templates, instances, child algorithms, composition, registration unwind and lifetime—not provider priority or basic accelerator DMA.  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364).

> Source facts are pinned to the stated tree. A code path is not a universal ABI promise. Check the target branch before backporting.

## 1. Learning objectives

- Distinguish template, instance, spawned child algorithm, transform and operation request.
- Trace allocation, dependency acquisition, registration, lookup, use, unregister and destruction.
- Preserve authentication, IV, tag, scatterlist and error semantics in composed AEAD constructions.
- Design parameter validation and unwind paths without leaking child references or publishing half-initialized instances.
- Build a userspace model of dependency and teardown races; inspect kernel testmgr vectors.
- Review composition for latency, memory, power, security and upstream maintainability.

## 2. Motivation and documented design

The Crypto API supports primitive implementations and constructions assembled from child algorithms. Templates enable reuse: a construction can depend on child providers without duplicating their primitive implementation.

This creates a second lifecycle graph. The consumer owns a tfm/request; a template creates an instance; the instance may own spawns/references to child algorithms; each selected child transform has runtime state. Every edge must be acquired and released in the correct order.

Pinned references:
- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API interface](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api.rst)
- [Crypto API headers](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/crypto.h)
- [AEAD interface](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto/aead.h)
- [Template and instance definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto/algapi.h)
- [algapi infrastructure](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/algapi.c)
- [Crypto core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/api.c)
- [authenc example](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/authenc.c)
- [GCM example](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/gcm.c)
- [test manager](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c)

## 3. Vocabulary and ownership

| Object | Role | Lifetime boundary |
|---|---|---|
| Template | Factory/registration logic for a family of instances | Module/template register to unregister |
| Instance | Registered composed algorithm | Successful construction to free |
| Spawn | Dependency/reference mechanism for a child algorithm | Instance init to instance free |
| Child tfm | Configured runtime child transform | Parent tfm init to exit |
| Parent tfm | Consumer's configured composed transform | Allocation to free |
| Request | One operation and callback state | Submit to terminal completion |

An instance is not a tfm. Instance construction describes an algorithm; tfm initialization creates per-consumer runtime state. A request cannot be reused while an asynchronous callback may still reference it.

## 4. Architecture and conceptual call path

1. Consumer requests a composed algorithm name and type/mask.
2. Crypto core resolves a registered algorithm or asks the manager to instantiate a matching template where supported.
3. Template parses and validates parameters.
4. Template acquires child dependencies through the appropriate spawn mechanism.
5. Instance metadata is populated and registered only after construction succeeds.
6. Parent tfm initialization obtains/configures child tfms.
7. Parent setkey validates and propagates key material and parameters according to the construction contract.
8. Request is validated, forwarded to child operation(s), and completed exactly once.
9. Parent tfm exit releases child tfms; instance free drops spawns/references; template unregister prevents new construction and dependencies drain.

This is a conceptual lifecycle, not a promise every template uses identical helpers. Trace the concrete implementation.

## 5. Source/API walkthrough

Inspect:
- [crypto/algapi.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/algapi.c): algorithm/template infrastructure and spawn helpers.
- [crypto/api.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/api.c): allocation and lookup-facing core.
- [crypto/cryptd.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/cryptd.c): asynchronous wrapper example.
- [crypto/authenc.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/authenc.c): composed authentication/encryption.
- [crypto/gcm.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/gcm.c): GCM construction.
- [crypto/testmgr.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c): known-answer tests.

For a concrete template ask:
- Which parser validates arguments and child names?
- When is the child spawn acquired and dropped?
- Which fields are initialized before registration publishes the instance?
- Which callback creates child tfms and what can fail there?
- Does setkey propagate authsize, key, IV and child flags in the correct order?
- How are request size, alignment and async completion composed?
- Can a callback arrive after parent exit begins, and what drains it?

## 6. AEAD composition: semantics before plumbing

- Associated data is authenticated but not encrypted.
- IV/nonce construction and uniqueness are part of the protocol contract.
- Authentication tag length and placement must be exact.
- Decryption must not expose unauthenticated plaintext as trusted output.
- SG boundaries, offsets, lengths and alignment must not overrun buffers.
- Authentication failure must not be reported as successful partial plaintext.

A composed construction must not silently change nonce format, tag length or AAD treatment. Validate hardware-child capabilities rather than inferring support from an algorithm name.

### Two viable designs

**Compose child algorithms:** reuses tested providers and can enable software/hardware selection. Costs include child-transform overhead, nested context sizing, async completion complexity and dependency lifetime.

**Dedicated integrated implementation:** can reduce copies/dispatch and exploit fused hardware. Costs include duplicated algorithm logic, larger validation burden, provider-specific constraints and reduced portability.

Choose from measured workload and semantic requirements. A fused accelerator is not automatically safer or faster.

## 7. Failure-first engineering

1. **Registration unwind:** child spawn succeeds, later allocation/registration fails. Drop every acquired reference exactly once; never leave a partially initialized instance visible.
2. **Unregister versus allocation:** stop new construction, use framework synchronization, and keep existing instances/children valid until references drain.
3. **Async callback versus parent teardown:** define a terminal state, drain outstanding requests, synchronize callbacks/work and only then release child tfms.
4. **Child provider reset/removal:** dependencies and active requests must keep required objects alive; reset must quiesce DMA before request buffers are released.
5. **Malformed parameters/resource exhaustion:** reject invalid names, lengths, auth sizes and unsupported nesting before large allocations or registration.

Also test key rotation, queue saturation, runtime suspend, PCIe FLR, DSP restart and IOMMU fault. Never blindly retry a stateful/nonce-bearing operation after partial hardware execution.

## 8. Error handling and concurrency

- Validate parameters before expensive resource acquisition.
- Document ownership transfer at each helper; make unwind paths auditable.
- Publish the instance last, after dependencies and fields are valid.
- Do not free a spawn/child while a parent tfm or request can reach it.
- Distinguish synchronous completion from async/backlog return values.
- Ensure exactly one completion and one release per request.
- Preserve meaningful errors; do not collapse every failure into EINVAL.
- Interpret ENOMEM, ENOENT, EOPNOTSUPP, EINVAL, EBUSY and EINPROGRESS according to the specific API contract.
- Do not hold a spinlock across sleeping child operations or callbacks.
- Use lockdep, KASAN, KCSAN and fault injection where available.

## 9. Runnable labs

These are instructions for a disposable VM/test kernel, not claims of execution.

### Lab A — inspect registered algorithms

    cat /proc/crypto | less
    grep -E '^(name|driver|module|priority|type|async) *:' /proc/crypto

Expected: records for algorithms registered in the running kernel. Availability varies. Listing does not prove a request selected a given provider.

### Lab B — AF_ALG AEAD socket probe

    python3 - <<'PY'
    import socket
    s = socket.socket(socket.AF_ALG, socket.SOCK_SEQPACKET, 0)
    s.bind(("aead", "gcm(aes)"))
    op, _ = s.accept()
    print("AF_ALG AEAD socket accepted")
    op.close()
    s.close()
    PY

Expected on a kernel exposing this AF_ALG algorithm: the acceptance message. If bind fails, record errno and inspect CONFIG_CRYPTO_USER_API_AEAD, template/provider config and kernel logs. This is not a known-answer test.

### Lab C — inspect testmgr

    grep -nE 'authenc|gcm|test_aead|alg_test' crypto/testmgr.c
    # On a disposable test kernel with crypto test manager enabled:
    dmesg | grep -iE 'crypto|testmgr|alg:'

Expected: source locations; if tests are enabled and run, pass/fail diagnostics. Coverage depends on config and registered providers.

### Lab D — model lifetime failures

Create a C11 model with parent, child refcount, outstanding request count and dying flag. Race submit, completion and unregister threads. Invariants: no submit after dying; child ref cannot reach zero with active requests; each request completes once; free only after refs and requests drain.

    cc -std=c11 -O2 -Wall -Wextra -pthread template_lifetime_model.c -o template_lifetime_model
    ./template_lifetime_model

Expected: invariant checks and success when correct. Remove synchronization deliberately to test whether stress catches a violation. A userspace model does not prove kernel locking correctness.

## 10. Debugging playbook

| Symptom | First evidence |
|---|---|
| Template allocation returns ENOENT | Name, manager/larval request, module alias, config, dmesg |
| Child allocation fails | Child name/type/mask, provider registration, dependency refs |
| Software works, hardware child fails | SG shape, alignment, flags, async semantics, key/IV/tag limits |
| AEAD decrypt inconsistent | AAD length, IV/nonce, tag size, SG offsets, auth-failure handling |
| Unload hangs or UAF | Outstanding tfms/requests, spawn refs, callback/work synchronization |
| Suspend/reset timeout | Child PM refs, DMA quiescence, IRQ synchronization, queue drain |

Instrument instance creation/destruction, selected child driver, request sequence/generation, queue depth, terminal result and latency. Never log secret key material or plaintext.

## 11. Exercises

**Beginner**
1. Explain template versus instance versus tfm versus request.
2. Inspect /proc/crypto and identify algorithm and driver.
3. Explain why AEAD authenticates AAD without encrypting it.

**Intermediate**
4. Trace one template's allocation, spawn acquisition, tfm init and free.
5. Draw every unwind edge for child acquisition followed by registration failure.
6. Design vectors for empty AAD, fragmented SG, non-default tag and authentication failure.

**Advanced/staff**
7. Review unregister racing with async completion; state required refs and synchronization.
8. Compare composed GCM and integrated hardware for short/large messages, energy and p99 latency.
9. Design fault injection for allocation failure at every stage; prove no leaked child refs/instances.
10. Propose KUnit state/ownership tests and kselftest/userspace integration tests; explain their limits.

## 12. Validation strategy

- Crypto testmgr known-answer vectors for every supported key/IV/tag/length combination.
- Negative tests for malformed parameters, invalid tag, unsupported child and allocation failure.
- KUnit for parsing, ownership/unwind helpers and state transitions where isolatable.
- kselftest/AF_ALG for userspace-visible behavior.
- KASAN for UAF, KCSAN for races, lockdep for lock order, fault injection for unwind.
- Stress repeated alloc/free, module load/unload, concurrent requests, suspend/resume and reset.
- Measure CPU cycles/byte, p50/p99 latency, throughput, allocations, queue depth and energy; distinguish software from hardware.

No test is claimed to have run in this publication.

## 13. References

All code links pin commit 292ac9b693fa0ccb541abb54c60a8507507ce364:
- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API interface](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api.rst)
- [algapi infrastructure](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/algapi.c)
- [Crypto API core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/api.c)
- [authenc](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/authenc.c)
- [GCM](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/gcm.c)
- [test manager](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c)
- [Crypto mailing list](https://lore.kernel.org/linux-crypto/)

**Next:** Lesson 69 — Crypto API test infrastructure, fuzzing, compliance, performance and provider regression engineering.
