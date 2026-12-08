# Lesson 69 — Crypto API Testing, Fuzzing, Compliance, Performance and Provider Regression Engineering

**Level:** Advanced / staff engineering · **Duration:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Status:** Labs and commands are instructions; no test/build/benchmark is claimed to have run.

## Learning objectives

By the end, you should be able to:
1. Trace Crypto API testmgr discovery, vector selection and algorithm test execution.
2. Separate known-answer, negative, differential, fuzz, concurrency and compliance testing.
3. Validate the provider actually selected rather than infer it from an algorithm name.
4. Build a repeatable software/hardware provider regression matrix.
5. Design fault injection for async completion, DMA, timeout, reset, PM and teardown.
6. Interpret performance measurements without confusing throughput with latency or energy.
7. State what kernel tests do not prove: certification, key custody, side-channel resistance or silicon correctness.

## 1. Why this testing discipline exists

Cryptographic implementations fail in ways ordinary functional tests miss: a single counter carry error appears only at a boundary; a bad SG offset corrupts fragmented input; an AEAD implementation may return success with incorrect tag handling; an asynchronous provider may pass vectors but use freed request state during timeout. Hardware accelerators add DMA coherency, descriptor ownership, power and reset failure modes.

Historically, Linux's Crypto API grew from a common algorithm interface plus pluggable implementations. A generic API makes implementations interchangeable only if their semantics, error behavior and corner cases agree. The test manager provides algorithm-oriented vectors and exercises registered implementations; it is not a certification authority and cannot prove every device/driver lifecycle property.

**Engineering interpretation:** treat every provider as an independently testable implementation of a semantic contract. Treat the selected driver, config, hardware revision and test conditions as part of the test result.

## 2. Test taxonomy

| Test class | Question answered | Does not prove |
|---|---|---|
| Known-answer (KAT) | Does a fixed input produce the specified output? | Broad input correctness or side-channel safety |
| Negative | Are invalid keys, lengths, tags and parameters rejected correctly? | All malformed-input combinations |
| Differential | Do independent implementations agree? | Both are not identically wrong |
| Property/invariant | Are round-trip and structural properties preserved? | Cryptographic standard conformance by itself |
| Fuzzing | Do unusual inputs expose crashes, hangs or parser bugs? | Exhaustive coverage |
| Concurrency/stress | Do races/lifetime errors emerge under interleaving? | Absence of all races |
| Performance | What are latency, throughput, CPU and energy costs? | Correctness or security |
| Compliance/certification | Does a defined product/process meet a formal scheme? | Implied by running kernel selftests |

Never replace KATs with encrypt/decrypt round trips: an encrypt and decrypt implementation sharing the same defect can round-trip successfully.

## 3. Testmgr architecture and call-path investigation

Pinned source:
- [crypto/testmgr.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c)
- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API interface](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api.rst)
- [Crypto algorithm infrastructure](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/algapi.c)

Read the exact target tree before asserting a call path: registration hooks and test scheduling can change between releases/configurations. At a high level, algorithm registration/test integration identifies an algorithm and its test description; testmgr selects the relevant vector family, allocates transforms/requests, prepares buffers and flags, executes operations, then compares output and expected error behavior. Async algorithms require completion handling rather than assuming the operation finishes inline.

Useful source archaeology:
```sh
git checkout 292ac9b693fa0ccb541abb54c60a8507507ce364
git log --oneline -- crypto/testmgr.c
git blame crypto/testmgr.c
grep -nE 'alg_test|test_aead|test_skcipher|test_ahash' crypto/testmgr.c
```
Documented source behavior must be separated from interpretation. A testmgr pass means the vectors and paths exercised passed under that configuration; it does not certify the accelerator.

## 4. Build a meaningful vector matrix

For each algorithm/provider record:
- semantic algorithm name and selected driver name;
- kernel commit, config, architecture, compiler and module/built-in status;
- key sizes and rejected key sizes;
- IV/nonce sizes, authsize/tag sizes and rejected sizes;
- empty, one-byte, block-boundary, multi-block and maximum supported lengths;
- aligned and deliberately unaligned buffers;
- contiguous and fragmented scatterlists;
- in-place and out-of-place operation where supported;
- AAD length zero/nonzero and tag success/failure for AEAD;
- synchronous and asynchronous request flags;
- backlog/queue-full and provider-unavailable behavior.

Do not invent a universal maximum. Derive limits from the algorithm contract and concrete driver, then test boundary-1, boundary and boundary+1.

### AEAD failure rule

Authentication failure must not be reported as successful plaintext. Inspect the implementation's documented output semantics and test buffers after failure; do not assume the destination is automatically scrubbed unless the implementation contract/source guarantees it. Never log keys, plaintext or nonce material in production diagnostics.

## 5. Provider identity and fallback validation

```sh
cat /proc/crypto
grep -A18 -B2 -E 'name[[:space:]]*: (gcm\(aes\)|sha256)|driver[[:space:]]*:' /proc/crypto
```

The output can show registered implementations and priorities, but registration alone does not prove a particular workload selected a provider. Instrument or inspect the allocated transform's driver identity using an appropriate test harness; record the exact request shape and flags.

Compare:
1. generic software provider;
2. optimized architecture-specific software provider;
3. hardware provider;
4. explicit driver selection where the API/test harness supports it.

Fallback is not permission to replay arbitrary operations. For nonce-bearing AEAD, stateful modes, opaque keys or a request partially consumed by hardware, replay may be unsafe. Define fallback before submission, or prove the operation is restartable and no externally visible state/output has been committed.

## 6. Fuzzing and malformed-input strategy

Fuzz parsers and parameter boundaries separately from cryptographic primitive correctness. Good targets include:
- template parameter strings and algorithm names;
- key/IV/authsize validation;
- PKCS#7/X.509 parsing only when testing the relevant asymmetric subsystem;
- SG lengths/offsets and integer-overflow boundaries;
- request state machines and async completion ownership.

A userspace harness can fuzz UAPI-visible paths; kernel-focused fuzzing can use syzkaller descriptions and targeted syscall coverage. Constrain the test VM, preserve reproducible seeds, and retain crash reproducers. Fuzzing a parser does not automatically exercise DMA, IRQ or device reset.

## 7. Async, DMA and teardown fault matrix

Model a request as states such as NEW → QUEUED → SUBMITTED → COMPLETING → DONE, with a separate device-generation/reset state. The exact implementation may differ; the invariant is one terminal completion and one release per acquired resource.

| Injected event | Required invariant |
|---|---|
| Allocation failure at each stage | Reverse-order unwind; no leaked refs |
| Queue full/backlog | Contract-compliant return/callback; bounded memory |
| DMA mapping failure | No descriptor doorbell; unmap only what mapped |
| IRQ before timeout | One completion wins |
| Timeout before late IRQ | Late IRQ cannot complete freed/reused request |
| PCIe FLR / SoC reset | Stop submissions; prove DMA quiescence before freeing |
| Runtime suspend | PM/clocks/interconnect held while hardware can access state |
| Remove/unregister | Drain requests, synchronize IRQ/work/callbacks |
| Firmware crash | Fail outstanding requests once; reinitialize generation safely |

**Non-obvious challenge 1 — late completion after reuse:** a descriptor slot or request pointer may be reused before a delayed interrupt arrives. Use hardware cookies/generation checks where supported; do not rely solely on a pointer that can be recycled.

**Non-obvious challenge 2 — DMA quiescence is stronger than software timeout:** timeout does not prove the device stopped bus mastering. Reset/disable and device-specific idle evidence must precede unmap/free.

**Non-obvious challenge 3 — PM lifetime spans actual hardware activity:** dispatch returning is not completion. Runtime-PM, clocks and interconnect bandwidth must remain valid until completion or proven abort.

**Non-obvious challenge 4 — observability can leak secrets:** trace request IDs, sizes, queue depth, provider and errno; never trace key bytes or plaintext.

## 8. Runnable labs

### Lab A — inspect test infrastructure
```sh
grep -nE 'alg_test|test_aead|test_skcipher|test_ahash' crypto/testmgr.c
grep -n 'CONFIG_CRYPTO_MANAGER_EXTRA_TESTS\|CONFIG_CRYPTO_TEST' .config
```
Expected: matching source locations and config lines when enabled. Absence of a config symbol means the exact test path may not be built; check the target release's Kconfig rather than assuming names are stable.

### Lab B — inventory providers
```sh
cat /proc/crypto > crypto-inventory.txt
awk '/^name[[:space:]]*:/{n=$0} /^driver[[:space:]]*:/{print n " | " $0}' /proc/crypto
```
Expected: pairs of semantic algorithm and driver names for registered implementations. This is inventory, not proof that an operation used a given provider.

### Lab C — AF_ALG smoke test (where configured)
```sh
grep -E 'CONFIG_CRYPTO_USER_API|CONFIG_CRYPTO_GCM' .config
python3 - <<'PY'
import socket
s = socket.socket(socket.AF_ALG, socket.SOCK_SEQPACKET, 0)
s.bind(("aead", "gcm(aes)"))
op, _ = s.accept()
print("AF_ALG GCM transform accepted")
op.close()
s.close()
PY
```
Expected on a kernel exposing that AF_ALG algorithm: the acceptance message. This is allocation/smoke coverage, not a known-answer or hardware-provider test. Record errno if unavailable.

### Lab D — model exactly-once completion
Create `request_race.c` using C11 atomics: completion, timeout and reset threads all attempt a compare-exchange from ACTIVE to one terminal state. Increment a callback counter only for the winner; assert it is exactly one. Build:
```sh
cc -std=c11 -O2 -Wall -Wextra -pthread request_race.c -o request_race
./request_race
```
Expected for a correct model: every iteration reports one terminal winner and one callback. This userspace model teaches arbitration; it does not prove kernel locking, IRQ safety or DMA quiescence.

### Lab E — inspect test results on a disposable test kernel
```sh
dmesg | grep -iE 'crypto|testmgr|alg:'
```
Expected: only diagnostics actually emitted by that kernel/config. Do not infer a test ran if there is no evidence it was enabled and invoked.

## 9. Performance engineering

Benchmark across message sizes and concurrency levels. Report:
- p50/p95/p99 latency and throughput;
- CPU cycles/byte and CPU utilization;
- allocations/copies and SG segments;
- queue depth, backlog and timeout rate;
- runtime-PM transitions and wake latency;
- energy/op where measurement is credible;
- selected provider and exact device/kernel revision.

Use warm-up, repeated runs, pinned methodology and confidence intervals. Compare short-message and large-message regimes: DMA setup and wake latency can dominate small requests; throughput may dominate large ones. Avoid declaring hardware faster from peak bandwidth alone.

## 10. Compliance and security boundaries

Kernel selftests and testmgr are engineering validation, not FIPS certification. A certification claim requires the exact validated module/version, operational environment, approved configuration, key management and process specified by the relevant scheme. Do not describe a kernel config or passing KAT as certification.

Side-channel testing, fault attacks, key custody, entropy quality, secure boot, rollback protection and hardware tamper resistance are separate workstreams. A provider passing vectors does not prove constant-time behavior or secure key erasure.

## 11. Beginner, intermediate and advanced exercises

**Beginner**
1. Explain KAT versus round-trip testing.
2. Identify algorithm name and driver name in /proc/crypto.
3. Explain why testmgr success is not certification.

**Intermediate**
4. Design boundary vectors for a block cipher and AEAD.
5. Build a provider matrix with generic/software/hardware identities.
6. Design negative tests for invalid key, IV, authsize and tag.

**Advanced/staff**
7. Design a late-IRQ-after-timeout test that detects descriptor/request reuse.
8. Propose fault injection across DMA map, PM get, submit, IRQ and reset; state what each test proves.
9. Benchmark software versus hardware and define a defensible break-even policy.
10. Review whether fallback after partial hardware execution is safe for the chosen mode and key model.

## 12. Upstream contribution checklist

- Add/extend testmgr vectors for the actual algorithm contract.
- Include negative cases and boundary conditions.
- Test generic and accelerated providers without assuming identical internal limits.
- Make async tests wait for completion and validate callback/error semantics.
- Keep test data public and non-secret.
- Explain config dependencies and how maintainers reproduce the test.
- Separate correctness patches from performance claims.
- Run relevant crypto selftests, KUnit/kselftest and architecture builds when available; report exactly what ran.

## References (pinned)
- [Crypto test manager](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c)
- [Crypto algorithm API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/algapi.c)
- [Crypto API architecture](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api.rst)
- [KUnit documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/dev-tools/kunit/index.rst)
- [Kernel testing overview](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/dev-tools/testing-overview.rst)
- [Crypto mailing list](https://lore.kernel.org/linux-crypto/)

**Next:** Lesson 70 — Linux Crypto Accelerator Performance, Side-Channel Analysis, Hardware Fault Handling and Production Qualification.

## Source-verified implementation notes (v7.4-rc6)

A closer inspection of the pinned `crypto/testmgr.c` adds several concrete details to the labs above:
- `CONFIG_CRYPTO_SELFTESTS` controls whether `alg_test()` dispatches into the test implementation; when it is absent, the source provides a no-op `alg_test()`. A registered algorithm therefore does not imply that testmgr actually ran.
- `CONFIG_CRYPTO_SELFTESTS_FULL` controls slow/full coverage. The source exposes `notests`, `noslowtests` and `fuzz_iterations` module parameters in the relevant configurations; the full-test default shown in this pinned source is 100 fuzz iterations.
- Test configurations deliberately vary in-place one-SG, in-place two-SG, out-of-place, unaligned key/IV/data, split scatterlists, page-crossing layouts and SIMD-disabled execution where allowed by request flags.
- Test buffers are poisoned; output verification checks expected bytes and can detect writes beyond the expected region. The code saves SG metadata and checks whether the implementation modified SG structure unexpectedly.
- The built-in fuzz path uses a non-cryptographic PRNG because test data generation does not need secrecy; this is not the production RNG and must not be substituted for cryptographic randomness.

Inspect exact config and code before relying on these behaviors in another kernel release. These are observed v7.4-rc6 source facts, not claims that this repository's labs ran.

Pinned source: [crypto/testmgr.c at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/testmgr.c).
