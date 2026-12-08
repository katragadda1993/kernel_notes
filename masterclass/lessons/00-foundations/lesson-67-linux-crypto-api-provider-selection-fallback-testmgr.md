# Lesson 67 — Linux Crypto API Algorithm Implementation, Provider Selection and Fallback

**Level:** Advanced / staff engineering · **Duration:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Sequence:** Continues Lesson 66. This lesson is about algorithm/provider registration, selection and validation—not another walkthrough of DMA descriptor submission.

## Learning objectives

By the end, explain the distinction between an algorithm name, driver name, transform and request; trace allocation through the Crypto API and crypto manager; describe priority and provider selection; distinguish a template from a hardware implementation; reason about fallback without silently weakening semantics; inspect testmgr coverage; and design a provider whose registration, teardown and test behavior are reviewable.

## 1. Why provider selection matters

A system can expose several implementations of the same primitive: generic software, architecture-optimized software (for example SIMD-assisted), and a hardware accelerator. They may have different throughput, latency, alignment, key-size, scatterlist and execution-context constraints. “Hardware” is not synonymous with “best”: for a short message, mapping and wake-up cost can exceed the computation.

The Crypto API deliberately separates the consumer-facing algorithm name from the implementation's driver name. Consumers generally request a semantic algorithm; providers advertise capabilities and priority. The selection framework must preserve the algorithm contract while choosing an eligible implementation. A driver must not register an implementation under a misleading name or priority merely to win selection.

Historical motivation: Linux crypto evolved from direct algorithm interfaces toward a common transform/request model, templates and dynamically registered providers. That lets filesystem, networking, integrity and userspace-facing consumers use common interfaces while implementations change underneath. Verify exact historical rationale from source history and commit messages; do not infer proprietary accelerator design.

## 2. Names and objects: avoid category errors

- **Algorithm name**: semantic service requested by a consumer, e.g. a digest or cipher name.
- **Driver name**: provider-specific implementation identity, often visible in `/proc/crypto`.
- **Crypto algorithm object**: registration metadata, flags, priority, callbacks and context sizing.
- **Transform (tfm)**: per-consumer configured instance; key, auth size or other configuration belongs here where API semantics require it.
- **Request**: one operation with buffers, lengths, IV/AAD and callback state.
- **Template**: composes or parameterizes algorithms (for example a composed construction); it is not itself necessarily a hardware engine.
- **Instance**: a template-created algorithm object with its own lifecycle.

Do not conflate `crypto_alloc_*()` with registration. Allocation selects an already registered implementation (or triggers module/template lookup through the manager); registration publishes a provider. A transform does not imply a dedicated hardware channel.

## 3. Pinned source archaeology

All implementation links below are pinned to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.

- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API interface documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto)
- [Crypto manager](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto)
- [Algorithm registration headers](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/crypto.h)
- [Skcipher API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto/skcipher.h)
- [Hash API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto/hash.h)
- [AEAD API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto/aead.h)
- [Crypto test manager](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto)
- [QCE provider example](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce)

Source archaeology exercise: use `git log --follow` on a provider's source, then `git blame` around its registration and priority fields. Read the introducing commit and review thread. Separate (a) documented rationale, (b) current code behavior, and (c) your performance hypothesis. A high priority value is not evidence of superior performance.

## 4. Allocation and selection path

A representative consumer flow is:

1. Consumer calls the relevant allocator, such as `crypto_alloc_skcipher(name, type, mask)` or the hash/AEAD equivalent.
2. The API resolves the requested type and mask constraints.
3. The crypto core looks for a compatible registered algorithm; if necessary the crypto manager requests suitable modules/templates and retries lookup.
4. Among eligible candidates, the core's matching and priority rules determine the implementation. Exact behavior depends on API, flags, larval/template state and registration; inspect the pinned source rather than assuming a universal “highest priority always wins” rule.
5. The API allocates a transform using the selected algorithm's context sizing/init path.
6. Consumer configures the transform (for example setkey/authsize), allocates a request and submits operations.
7. Provider's callbacks execute; teardown frees requests and transform, then provider unregister/remove must prevent new selections and drain active work.

Useful source search commands in a full v7.4-rc6 checkout:

```bash
git grep -n 'crypto_alloc_skcipher' crypto include
git grep -n 'crypto_register_skcipher\|crypto_unregister_skcipher' crypto drivers/crypto
git grep -n 'cra_priority\|priority' crypto drivers/crypto
git grep -n 'crypto_larval\|crypto_alg_mod_lookup' crypto
```

Do not rely on an abbreviated call graph copied from another kernel release: registration helpers, wrappers and manager behavior can evolve.

## 5. Priority, eligibility and provider policy

Priority is a selection hint among implementations that satisfy the request's constraints. It is not a benchmark, security ranking or guarantee that every request can run on that provider. A provider may reject a key size, request length, flag combination or scatterlist shape at configuration/submission time. Registration must advertise only the capability it truly supports.

A common design is generic software at lower priority and an optimized/hardware provider at higher priority. Compare:

| Strategy | Benefit | Risk |
|---|---|---|
| High-priority accelerator | selected by ordinary consumers | slow for small messages; PM/queue failures |
| Explicit driver-name request | deterministic provider selection for diagnosis | consumer becomes provider-coupled; portability loss |
| Software-only policy | predictable CPU execution and no device dependency | CPU/energy cost |
| Size-aware dispatch inside one provider | can choose software/hardware by workload | more complex correctness and observability; must preserve API semantics |

Do not register a second provider with a fake name just to force selection. Do not raise priority without measurements and test evidence. If a hardware provider cannot support an operation, do not claim support and fail unpredictably after selection.

## 6. Templates and composed algorithms

Templates construct algorithms from child algorithms and parameters. They add another lifetime and selection layer: template instance creation may allocate child transforms; instance teardown must release them; child providers can disappear or fail to instantiate. A composed AEAD construction must preserve authentication order, IV formatting, tag placement, error behavior and key handling. “Two primitives work separately” does not prove the composition is correct.

Inspect template implementations in the pinned `crypto/` tree. Identify instance allocation/free, child algorithm references, validation of names/parameters and registration error unwind. Compare template composition with a dedicated hardware implementation: template reuse improves genericity; dedicated hardware can reduce copies/latency but duplicates semantic and error-handling complexity.

## 7. Fallback: define what is actually guaranteed

Fallback is not a magical retry that can occur after arbitrary provider failure. Distinguish:
- **Selection-time fallback:** a provider is not eligible/available, so another registered implementation is selected.
- **Configuration-time failure:** e.g. unsupported key length; caller may need another transform/policy.
- **Submission-time failure:** request constraints, queue saturation or device failure; API-specific retry/backlog semantics apply.
- **In-flight hardware failure:** provider must complete the request correctly; it cannot blindly replay an operation if output, nonce/counter state or side effects make replay unsafe.
- **Explicit software fallback:** provider or consumer deliberately routes a request to a software implementation under a defined contract.

For AEAD, never expose unauthenticated plaintext as successful output. For stateful modes, replay must not reuse a nonce/counter incorrectly. For key operations, a hardware-backed opaque key may not be exportable to software. For FIPS or platform policy, fallback can change the validated implementation boundary; policy must decide whether it is allowed.

## 8. Execution-context and SIMD constraints

Some optimized software implementations use SIMD/FPU state and are restricted by architecture and context. They may use kernel_fpu_begin/end or architecture-specific alternatives; these are not universally safe in hard IRQ, NMI or arbitrary atomic contexts. Hardware drivers have their own constraints: sleeping PM/resume, allocation and DMA mapping cannot simply be moved into a hard-IRQ handler. Keep algorithm contract, execution context and completion semantics aligned.

Compare synchronous software, SIMD software and asynchronous hardware using:
- latency distribution (especially small requests);
- throughput at realistic concurrency;
- CPU cycles/byte and energy/operation;
- PM wakeup and interconnect cost;
- memory copies and SG segment count;
- queue depth, tail latency and fairness;
- failure and recovery behavior.

## 9. Testing and testmgr

Known-answer tests are necessary but insufficient. A provider test plan should include:
- standard known-answer vectors and boundary lengths;
- zero-length and one-block cases where API permits;
- in-place and out-of-place operation;
- fragmented scatterlists and alignment boundaries;
- key sizes, IV sizes, auth sizes and invalid parameters;
- async backlog, queue saturation and callback ordering;
- reset, timeout, suspend and remove during activity;
- AEAD bad-tag behavior and no plaintext release on failure;
- concurrent transforms and key rotation;
- fallback/provider-selection policy.

The kernel crypto test manager/testmgr contains algorithm test descriptions and execution paths. Inspect the exact target release's testmgr before extending it. Never add a vector copied from an unverified source. Independent known-answer vectors and cross-provider differential tests are valuable, but two providers sharing the same bug are not independent evidence.

## 10. Failure-first engineering investigations

1. **Provider unexpectedly not selected:** inspect `/proc/crypto` name/driver/priority, config, module aliases, type/mask constraints, manager requests and registration errors. Confirm actual selected driver rather than inferring from algorithm name.
2. **Accelerator selected but rejects only large SG requests:** check advertised limits, mapped versus original SG count, alignment, boundary splitting and overflow. Do not silently claim arbitrary SG support.
3. **Fallback changes output or security:** test nonce/IV, tag, key semantics and error propagation; prohibit fallback for opaque keys or policy-restricted algorithms unless explicitly supported.
4. **Unregister races with active transforms/requests:** prevent new allocations, unregister using correct API lifecycle, retain references and drain callbacks before freeing device-private state.
5. **SIMD implementation faults under networking/softirq load:** verify execution context and architecture FPU rules; move work to an allowed context or use a safe implementation.
6. **Test manager passes but hardware fails after reset:** known-answer tests did not validate DMA ordering, PM lifetime, interrupt delivery or reset quiescence. Add hardware fault-injection and lifecycle tests.

## 11. Common implementation errors

- Confusing algorithm name with driver name.
- Assuming priority proves performance.
- Advertising unsupported key/IV/auth/SG limits.
- Treating template instance as a physical provider.
- Replaying a failed AEAD request without nonce/state analysis.
- Performing sleeping work in hard IRQ.
- Unregistering while callbacks can still dereference driver state.
- Treating testmgr success as proof of DMA/PM correctness.
- Falling back to software when keys are intentionally non-exportable.
- Failing to test module autoload and built-in configurations separately.

## 12. Runnable/documented labs

These are reproducible instructions; they were not executed in this authoring run.

### Lab A — inventory providers

```bash
uname -r
grep -E '^(name|driver|module|priority|type|async|blocksize|ivsize)' /proc/crypto
```

Expected: records for algorithms registered by the running kernel. Multiple records may share an algorithm name but have different driver names/priorities. Absence does not prove hardware is physically absent.

### Lab B — compare algorithm and driver selection

In a disposable test kernel, use a small in-kernel test consumer or existing crypto test facility to allocate by semantic algorithm name, then explicitly by a provider driver name where the API supports it. Log the selected transform's algorithm/driver metadata. Do not use undocumented assumptions about selection flags; inspect the exact allocator signature in the target tree.

### Lab C — source trace

```bash
git checkout v7.4-rc6
git grep -n 'crypto_register_skcipher\|crypto_alloc_skcipher' crypto include drivers/crypto
git grep -n 'cra_priority' crypto drivers/crypto
git grep -n 'crypto_larval\|crypto_alg_mod_lookup' crypto
```

Expected: registration, allocation and lookup implementation locations. Trace one software provider and QCE provider from registration to transform setup.

### Lab D — test manager

On a disposable kernel with crypto manager/test support configured, inspect the target kernel's tcrypt/testmgr options before running a selected test mode. Record exact config, module, mode and dmesg. Do not run disruptive tests on production.

### Lab E — selection benchmark

Benchmark software and hardware provider separately across short, medium and large buffers, single and concurrent requests. Record selected driver, p50/p99 latency, throughput, CPU cycles/byte, energy if measurable, PM transitions and failures. No benchmark values are supplied here because none were measured.

## 13. Exercises

**Beginner**
1. Explain algorithm name versus driver name with two providers.
2. Explain why a transform differs from a request.
3. Inspect `/proc/crypto` and interpret priority and async fields.
4. Explain what a template contributes.

**Intermediate**
5. Trace allocator -> manager lookup -> selected algorithm -> tfm init.
6. Add a provider capability matrix for key, IV, auth, alignment and SG limits.
7. Design a differential test across generic and hardware providers.
8. Explain why in-flight hardware failure is not always safe to replay in software.

**Advanced/staff**
9. Design a size-aware dispatch policy and measurement plan without changing algorithm semantics.
10. Review unregister/remove for active transforms and async callbacks.
11. Design an opaque-key policy that forbids unsafe software fallback.
12. Define testmgr, KUnit, fault-injection and hardware validation evidence required for upstream acceptance.

## 14. Upstream contribution checklist

- Confirm no existing provider/template already implements the algorithm.
- Choose the correct API family and exact semantic name.
- Advertise only verified capabilities and limits.
- Use standard registration, transform and request lifecycle.
- Define priority based on measured evidence and eligibility.
- Preserve nonce, IV, tag, key and error semantics across providers.
- Test built-in/module and autoload paths.
- Add/extend testmgr vectors from trusted references.
- Validate concurrency, async completion, reset, PM and unregister.
- Include results and exact kernel/config/hardware details in the submission.
- Keep generic algorithm semantics separate from provider-specific registers.

## References

- [Crypto API architecture — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API source — v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto)
- [Crypto headers — v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/include/crypto)
- [QCE provider — v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce)
- [Crypto Engine docs — v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/crypto_engine.rst)
- [QCE runtime-PM review (proposed, 2026-12-07)](https://lkml.rescloud.iu.edu/2612.0/17768.html)
- [Kernel.org release status](https://www.kernel.org/)

**Validation status:** authored lesson and lab instructions only. No build, provider registration test, crypto testmgr run, benchmark, KUnit, kselftest, sanitizer or hardware accelerator experiment was executed.
