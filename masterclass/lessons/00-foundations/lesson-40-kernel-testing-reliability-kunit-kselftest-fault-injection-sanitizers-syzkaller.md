# Lesson 40 — Linux Kernel Testing and Reliability Engineering

> Advanced masterclass · 60 minutes · Reference baseline: Linux v7.4-rc5 · 2026-12-07

## Outcomes

Choose the correct test layer, write KUnit tests for internal invariants, use kselftest for observable interfaces, force rare failures with fault injection, interpret KASAN/KCSAN/UBSAN/lockdep evidence, understand syzkaller, and produce reproducible regression reports.

## 60-minute plan

| Minutes | Topic |
|---|---|
| 0–5 | Testing pyramid and kernel-specific failure model |
| 5–15 | KUnit architecture and assertions |
| 15–25 | kselftest and userspace ABI |
| 25–37 | Fault injection, sanitizers and lockdep |
| 37–47 | syzkaller, coverage and reproducer minimization |
| 47–55 | Regression bisect and driver reliability matrix |
| 55–60 | Failure-first design exercise |

## 1. Why kernel testing is different

Kernel defects can corrupt shared state, deadlock unrelated tasks, leak DMA mappings, expose privileged memory or hang the machine. Every test must state execution context, hardware assumptions, cleanup guarantees and what its result does not prove.

Use complementary evidence layers:

1. Pure logic tests for deterministic algorithms.
2. KUnit for internal C code and kernel invariants.
3. kselftest for syscalls, ioctl, filesystem, networking and driver-visible contracts.
4. Fault injection and stress for error paths and lifecycle races.
5. Sanitizers and debug configs for specific classes of memory, race, UB and locking defects.
6. Fuzzing to explore unanticipated input/state combinations.
7. Real hardware validation for DMA, reset, power, timing and integration semantics.

A KUnit test cannot prove a PCIe endpoint stopped bus mastering. A hardware test rarely explores every malformed ioctl sequence.

## 2. Architecture and evidence flow

    requirement / invariant
              |
       choose observable contract
              |
    KUnit --- kselftest --- fault injection --- fuzzing
       |          |              |                |
    internal   ABI/syscall    rare errors       state-space
    logic      behavior       lifecycle         exploration
       \          |              |               /
        sanitizers / lockdep / coverage / logs
                         |
                minimized reproducer
                         |
              fix + regression test + bisect
                         |
          target configs + hardware validation

Design tests around invariants, not implementation details:

- A DMA buffer is never freed while device access is possible.
- A completion is consumed at most once.
- A stale completion from reset generation N cannot complete a request from generation N+1.
- Every successful acquisition has exactly one release.
- An ioctl rejects invalid sizes, flags, pointers and versions without corrupting state.
- Failed probe leaves no active IRQ, work item, PM reference or registered interface.

## 3. KUnit: testing internal kernel logic

KUnit is an in-kernel unit testing framework. Tests use kernel types and facilities, making it suitable for state machines, helpers, parsers and error-unwind logic. It does not replace real device testing.

Example test shape:

    #include <kunit/test.h>

    static void ring_wrap_test(struct kunit *test)
    {
        unsigned int size = 8;
        unsigned int head = 7;

        head = (head + 1) % size;
        KUNIT_EXPECT_EQ(test, head, 0U);
    }

    static struct kunit_case ring_cases[] = {
        KUNIT_CASE(ring_wrap_test),
        {}
    };

    static struct kunit_suite ring_suite = {
        .name = "example-ring",
        .test_cases = ring_cases,
    };

    kunit_test_suite(ring_suite);

This tiny example illustrates assertion structure. A production test should call the actual helper rather than copy its algorithm, or the test may validate a second implementation instead of shipped code.

### Build/run

From a kernel source tree with KUnit enabled:

    ./tools/testing/kunit/kunit.py config
    ./tools/testing/kunit/kunit.py run --timeout=120

Options vary by version and architecture. Inspect the script help and target-tree documentation. It may use UML or another configured architecture. Expected output is TAP-like case output and a pass/fail summary; actual output depends on selected suites and config.

Use KUnit-managed allocations where suitable. Ensure failed assertions cannot leave timers, work items, kthreads or callbacks alive. Tests should be independent and repeatable; avoid order-dependent global state.

## 4. kselftest: protect the userspace contract

kselftest lives under tools/testing/selftests. It tests observable behavior such as syscalls, ioctl, sysfs, netlink and driver ABI.

Typical route, if the target tree exposes this target:

    make -C tools/testing/selftests TARGETS=drivers
    make -C tools/testing/selftests TARGETS=drivers run_tests

Not every kernel tree has the same targets or prerequisites. Check its selftests Makefile and docs. Tests may require root, kernel config, devices or special hardware. Record SKIP separately from PASS; skipped means the condition was not exercised.

A useful ioctl selftest covers valid requests, unknown commands, unsupported versions, undersized/oversized structures, invalid flags, reserved fields, inaccessible pointers where safe, concurrent close/ioctl, device removal, compat ABI and permission boundaries.

A userspace test can validate mapping ABI behavior, but cannot independently prove cache maintenance or device-side DMA quiescence.

## 5. Fault injection: force rare paths

Many defects occur after the third allocation fails, IRQ registration partially succeeds, or firmware times out during suspend. Happy-path tests rarely reach these states.

Relevant facilities include generic fault injection, failslab, fail_page_alloc, function error injection where supported, driver-specific mock operations and controlled timeout/reset hooks.

Discover configuration and mounts:

    grep -E 'CONFIG_(FAULT_INJECTION|FAILSLAB|FAIL_PAGE_ALLOC|FUNCTION_ERROR_INJECTION)' /boot/config-$(uname -r) 2>/dev/null
    mount | grep debugfs
    ls /sys/kernel/debug/fail* 2>/dev/null

Never enable global fault injection on a production system. Use a disposable VM or test board and scope injection where supported.

### Probe unwind example

Suppose probe performs: allocate private state; map registers; request IRQ; allocate DMA ring; register userspace interface.

Inject failure after every step. Verify reverse-order unwind. If failure follows IRQ registration, synchronize/free IRQ and mask the device. DMA memory must only be released after device access is stopped and quiescence established. Unmap registers and free private state last. Failure before IRQ registration is a different state.

## 6. Sanitizers and debug configurations

| Tool | Detects | Does not prove |
|---|---|---|
| KASAN | Many CPU out-of-bounds and use-after-free accesses | Device DMA bounds or all lifetime correctness |
| KCSAN | Sampled data races | Absence of every race |
| UBSAN | Selected undefined behavior | Protocol or logic correctness |
| KFENCE | Sampled heap memory errors | Exhaustive memory safety |
| lockdep | Lock ordering and context misuse | Every deadlock or lockless algorithm |
| DEBUG_OBJECTS | Selected timer/work lifecycle misuse | All async lifetime defects |
| kmemleak | Potential unreachable allocations | Every resource or device ownership leak |

Availability depends on architecture and configuration. Sanitizers change timing and memory layout. A race disappearing under KASAN is not a fix.

**Failure challenge A — KASAN clean, DMA corrupts memory:** KASAN instruments CPU accesses. A device DMA write is not a CPU load/store, so a clean run does not prove DMA bounds or ownership. Use IOMMU isolation, DMA API debugging, descriptor validation, guard regions where supported and hardware stress.

**Failure challenge B — KCSAN reports a lockless ring race:** establish whether it is a true race or a documented synchronization protocol. Show the release/acquire or READ_ONCE/WRITE_ONCE contract and ordering on supported architectures. Do not silence the report before proving the algorithm.

## 7. syzkaller and coverage-guided fuzzing

syzkaller generates syscall programs, mutates them, executes them in disposable VMs and uses coverage/crash signals to explore kernel paths.

    syscall descriptions + corpus
                |
       generation / mutation
                |
       isolated VM execution
                |
       KCOV coverage + crash/hang
                |
       corpus minimization
                |
       fix + regression test

Use a disposable VM. Configure coverage and debug options according to syzkaller's kernel setup docs. Add syscall descriptions for custom ioctl interfaces where necessary. Preserve exact kernel commit, config, image and reproducer.

Coverage is a search signal, not correctness. Fuzzers may not model firmware state, physical link training, analog timing or a real DMA engine.

## 8. Regression diagnosis with git bisect

    git bisect start
    git bisect bad <known-bad-commit>
    git bisect good <known-good-commit>
    # Build and run the same deterministic test
    git bisect good   # or git bisect bad
    git bisect reset

For flaky failures, repeat trials and define classification thresholds. Keep environment, compiler, config, firmware and hardware constant. A bisect finds a transition correlated with the tested conditions; it does not automatically prove root cause. A commit may expose a latent defect or change timing.

## 9. Five failure-first engineering challenges

1. **Probe unwind race:** allocation failure after IRQ request while an interrupt is pending. Verify device masking, IRQ synchronization, DMA stop and reverse cleanup.
2. **Remove versus open file:** userspace holds an fd while hot-unplug starts. Separate software-object lifetime from hardware lifetime; later operations must fail safely.
3. **Reset generation confusion:** a late completion from the old DMA ring matches a reused descriptor index. Track generation/epoch, but still prove hardware quiescence before memory reuse.
4. **Runtime PM and workqueue:** delayed work obtains a PM reference while remove cancels it. Define lock/reference/cancel ordering that avoids deadlock and premature final put.
5. **Sanitizer blind spot:** CPU sanitizers pass while non-coherent DMA corrupts a buffer. Validate DMA API contract, IOMMU/device behavior independently.

## 10. Driver reliability matrix

Test probe success and each failure point; open/close/ioctl concurrency; stream start/stop and reconfiguration; suspend/resume; firmware crash/timeout/recovery; reset during active DMA; hot-unplug; low memory; mapping failures; interrupt storms; lost/duplicate completion simulation; compat ABI; malformed input; stress/soak and thermal/power corners.

Audio-specific cases: period accounting, XRUN recovery, channel/slot mapping, DMA wrap, full duplex contention, rate changes and long capture.

PCIe-specific cases: link retrain, FLR/reset, AER recovery, MSI/MSI-X reallocation and IOMMU faults.

Firmware IPC cases: stale response, sequence wrap, timeout, crash/restart and version mismatch.

Compare mocked tests and real hardware tests. Mocks are fast and deterministic but may omit hardware semantics. Hardware tests validate integration but are costly and less exhaustive. Use both. A fake DMA engine tests descriptor transitions; it cannot prove a physical endpoint obeys reset semantics.

## 11. Upstream contribution workflow

A credible fix includes a concise impact statement, exact reproduction, kernel/config, root cause tied to code, minimal fix, regression test, honest test evidence, and stable backport rationale. Use a Fixes tag only when the introducing commit is identified. Checkpatch is not a correctness oracle. Follow subsystem maintainer guidance and run relevant builds, sparse, KUnit, kselftest and subsystem tests when available.

## 12. Pinned source archaeology

Reference baseline Linux v7.4-rc5; verify API/config differences against target tree.

- [KUnit documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kunit/index.rst)
- [KUnit run wrapper](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kunit/run_wrapper.rst)
- [kselftest documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kselftest.rst)
- [Fault injection](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/fault-injection/fault-injection.rst)
- [KASAN](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kasan.rst)
- [KCSAN](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kcsan.rst)
- [Lockdep design](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/locking/lockdep-design.rst)
- [syzkaller kernel setup](https://github.com/google/syzkaller/blob/master/docs/linux/kernel_configs.md)
- [Kernel debug Kconfig](https://github.com/torvalds/linux/blob/v7.4-rc5/lib/Kconfig.debug)

KUnit brings tests closer to internal code; kselftest protects observable interfaces; sanitizers detect different bug classes; syzkaller searches combinations humans rarely enumerate. They complement rather than replace platform validation.

No local checkout was available for git log/blame. This source archaeology uses pinned upstream documentation and public tool docs; no local blame result is claimed.

## 13. Exercises

**Beginner:** Write a KUnit test for a descriptor-ring wrap helper. Call the production helper and cover zero, one, last index and wrap.

**Intermediate:** Design a kselftest for a versioned ioctl: invalid flags, undersized buffer, concurrent close and permission checks. Define PASS/FAIL/SKIP distinctly.

**Advanced:** Design a failure-injection campaign for a PCIe audio DMA driver. Enumerate acquisition steps, active IRQ/DMA state, reset generation, runtime-PM reference and teardown action. State which invariants are testable by KUnit, kselftest, sanitizers, IOMMU and hardware.

## Knowledge check

1. KUnit or kselftest for ioctl ABI? **kselftest for the userspace contract; KUnit can test internal parsing helpers.**
2. Does KASAN validate device DMA writes? **No.**
3. Does syzkaller coverage prove correctness? **No; it guides exploration.**
4. Is SKIP a PASS? **No; the target condition was not exercised.**
5. Does bisect prove root cause? **No; it identifies a transition under controlled conditions, then analysis is required.**

## Takeaways

Reliability requires layered evidence: test invariants internally, validate ABI externally, force failures, instrument memory/races/locks, fuzz state spaces, bisect regressions and finally validate real hardware semantics. Reports must say what ran, what did not run and what remains unproven.

**Next:** Lesson 41 — Advanced kernel memory debugging and VM reliability: page allocator, SLUB, reclaim, compaction, page poisoning, page owner, vmalloc leaks and DMA/IOMMU diagnostics.
