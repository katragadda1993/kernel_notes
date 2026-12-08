# Lesson 84 — BPF Trampolines, fentry/fexit, Iterators and Typed Kernel Instrumentation

**Level:** Advanced / Staff engineer  
**Checkpoint:** 2026-12-09 04:14 IST  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Learning paths:** Kernel internals; observability and performance; driver lifecycle/capstone (all six program paths remain in force).

> Evidence discipline: “Source behavior” below means behavior visible in the pinned source. “Documented rationale” is only attributed where the code/docs state it. “Engineering interpretation” is design analysis. Labs are instructions; no execution is claimed.

## 1. Why this lesson matters

A driver bug often exists between stable tracepoints: a request is accepted, a descriptor is published, an IRQ arrives, a completion is retired, and a waiter wakes. Tracepoints are excellent stable semantic boundaries, but they do not exist at every useful function boundary. kprobes can observe many functions but are sensitive to instruction locations, symbol availability and optimization. BPF trampoline-based fentry/fexit instrumentation offers typed function entry/exit observation where the target and kernel configuration support it.

The engineering challenge is not merely attaching a program. It is safely modifying executable call paths while arbitrary CPUs may be executing old trampoline images, while target modules can unload, and while BPF links and programs are being detached.

## 2. Learning objectives

By the end, you should be able to:
1. Distinguish tracepoints, kprobes, fentry/fexit and BPF iterators by semantic stability, typing, overhead and lifecycle.
2. Explain BTF function prototypes and why CO-RE does not guarantee that an attach target exists.
3. Trace the conceptual attach path from userspace/libbpf through BPF link creation and trampoline update.
4. Explain why detach is a synchronization/lifetime operation, not just deleting a list node.
5. Design safe iterators over kernel objects without retaining stale pointers.
6. Build a validation plan for module unload, concurrent attach/detach, recursion, sleepable programs and high-rate driver events.

## 3. Architecture and data flow

### 3.1 fentry/fexit

```text
userspace loader
  -> BPF_PROG_LOAD (BTF target + attach type)
  -> verifier: context/prototype/access/helper rules
  -> BPF_LINK_CREATE / tracing attach
  -> BTF target resolution
  -> bpf_trampoline link/update
  -> ftrace/direct-call or architecture-supported patching
  -> target function entry / original body / exit
  -> BPF program(s)
  -> link close/detach
  -> patch-out + grace periods/reference drain
  -> reclaim trampoline image and program references
```

This is a conceptual sequence, not a promise that every architecture/configuration uses one identical machine-code path.

- **fentry:** observe arguments at function entry. It does not need to decode arbitrary instruction state like a kprobe.
- **fexit:** observe arguments and the function's return value after the target body. Exact context layout is determined by the tracing ABI and BTF prototype.
- **fmod_ret:** can influence return behavior where the target and attach contract permit it; this is not a generic replacement for a normal fexit observer.
- **BPF iterator:** exposes a controlled traversal through a seq_file-style interface. It is not a promise of a globally atomic snapshot of a changing subsystem.

### 3.2 Comparison of instrumentation choices

| Mechanism | Strength | Cost / risk |
|---|---|---|
| Static tracepoint | Named semantic event; often best long-lived observability contract | Only where maintainers provide the event; payload can be intentionally limited |
| fentry/fexit | Typed function boundary, low-overhead trampoline path on supported systems | Target/prototype/config/architecture dependent; internal function semantics can change |
| kprobe/kretprobe | Broad function/instruction probing | More fragile to compiler/layout changes; missed probes and probe constraints |
| BPF iterator | Structured read-side enumeration | Traversal consistency and object lifetime are subsystem-specific |

Prefer a tracepoint when the question is semantic (“DMA mapping completed”). Prefer fentry/fexit when the question is a function contract not exposed by a tracepoint and the target is verified on the deployed kernel. Prefer kprobes only when the target cannot be instrumented through a better contract and the fragility is accepted.

## 4. BTF and attach contract

BTF supplies type and function information. A tracing program's target must be discoverable and attachable in the running kernel's BTF/attach environment. CO-RE relocations can adapt supported type/field accesses; they do **not** manufacture a missing function, stabilize an internal function's meaning, or guarantee that the function is not inlined/optimized away.

Preflight:
- `/sys/kernel/btf/vmlinux` exists and is readable by the loader.
- Required BPF and tracing configuration is enabled.
- The target function is present in the actual target BTF (and module BTF where relevant).
- The function prototype matches the program's expected context.
- The chosen attach type and program flags are supported.
- Security policy, capabilities, lockdown and LSM permit loading/attachment.

Do not hard-code a function merely because it appears in one source release. Resolve and test capabilities on the target image.

## 5. Call-path and source walkthrough

Pinned source baseline is commit `292ac9b693fa0ccb541abb54c60a8507507ce364` (v7.4-rc6).

1. **BPF syscall/object lifecycle:** [kernel/bpf/syscall.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c) handles BPF object operations and link-related file lifetime. Inspect the relevant `BPF_LINK_CREATE` and tracing-link dispatch in this exact revision.
2. **Trampoline implementation:** [kernel/bpf/trampoline.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/trampoline.c) owns trampoline lookup/update, program-node lists, image creation and retirement.
3. **Tracing attach implementations:** [kernel/trace/bpf_trace.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/bpf_trace.c) contains tracing/probe integration and module-related tracing bookkeeping.
4. **BPF core types/contracts:** [include/linux/bpf.h](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/bpf.h).
5. **Tracing documentation directory:** [Documentation/bpf at pinned revision](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf).
6. **Selftests:** [BPF selftests at pinned revision](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf).

### 5.1 What the trampoline source reveals

Observed in `kernel/bpf/trampoline.c` at the pinned revision:
- Trampoline table access is serialized; per-trampoline locks protect update state.
- Trampoline updates construct/replace images as programs are attached or removed.
- Detach cannot simply free a BPF program while any executable image may still reference it.
- The implementation patches detached program call sites to skip the program in existing images, then uses multiple lifetime mechanisms before reclaiming images.

The source comments describe the reason for the layered retirement: tasks can be preempted in an image, and the executable image has instruction regions before/after the reference acquisition/release sequence. The implementation uses RCU variants and percpu references to cover different execution windows. This is a concrete example of why “remove from list, kfree” is incorrect.

**Engineering interpretation:** treat executable trampoline images like concurrently published code objects. Publication, redirection, quiescence and reclamation are separate phases.

## 6. Iterator semantics and consistency

BPF iterators integrate with seq_file-style readout. A userspace reader may call read repeatedly, may stop early, and may reopen the iterator. The iterator's start/next/stop/show progression is not equivalent to locking an entire subsystem for the duration of a potentially slow userspace read.

When iterating device or driver state:
- Use the subsystem's prescribed references/RCU rules.
- Do not store raw object pointers in userspace-visible iterator state across calls unless the API explicitly provides lifetime protection.
- Expect objects to appear/disappear during traversal.
- Report stable identifiers plus generation where possible.
- Make output robust to partial reads and userspace interruption.
- Avoid holding spinlocks or device-critical locks while formatting output.

For a PCIe or audio diagnostic iterator, expose state snapshots and counters, not live DMA addresses, kernel pointers, keys or unredacted firmware memory.

## 7. Driver/SoC applications

### 7.1 DMA and PCIe

Useful observation points may include driver submission/completion functions, but never assume one function name exists across kernel families. Correlate:
- request ID and reset generation;
- queue/tag and descriptor index;
- mapping direction/size and IOMMU fault counters;
- IRQ vector and completion CPU;
- completion status and upper-layer wakeup.

Do not emit one ring-buffer record per descriptor on a high-rate path without measuring overhead. Aggregate counters/histograms per CPU and sample exceptional paths.

### 7.2 ALSA, SoundWire and DSP

Correlate period elapsed, DMA completion, threaded IRQ, firmware mailbox response and userspace scheduling as separate events. An fexit on a function returning success only proves that function returned success; it does not prove samples reached the codec or that the DSP consumed the buffer.

### 7.3 Runtime PM and firmware IPC

Instrumentation must not keep a device awake merely to observe it. Avoid helper/callback choices that sleep in atomic context. Do not dereference a device-private pointer after remove/reset has invalidated it. Prefer counters copied under the driver's own safe synchronization contract.

## 8. Concurrency, lifetime and failure-first review

At least four non-obvious hazards deserve explicit tests:

1. **Detach while callback is executing:** close the link while many CPUs execute the trampoline. Verify program and image reclamation waits for the correct quiescent states.
2. **Module unload:** attach to a module function, initiate unload, and verify the tracing link/module reference rules prevent executing unmapped text. Test failed module load/unwind too.
3. **Recursion/reentrancy:** instrumentation of allocator, tracing, BPF or lock paths can recursively trigger itself or deadlock. Keep callbacks bounded; use recursion guards only where the contract supports them.
4. **Reset and device teardown:** a BPF program that follows a stale driver pointer can outlive device state. Use safe trace context, references or copied scalar fields; never treat BTF visibility as object lifetime.
5. **Sleepable versus non-sleepable context:** a program type's sleepability contract controls legal helpers and locking. Do not infer sleepability from the target function alone.
6. **Iterator under churn:** device removal between iterator steps can cause skipped/duplicated entries or invalid dereference if the subsystem lifetime contract is ignored.

Failure-first questions:
- What if the target function is inlined in the production compiler build?
- What if module BTF disappears during attach?
- What if link creation succeeds but a later collector schema check fails?
- What if a slow fexit program adds measurable latency to a DMA completion path?
- What if a tracing callback runs while the driver is in reset/remove?
- What if the iterator is read concurrently with hot-unplug?

## 9. Debugging workflow

1. Record kernel release, build ID, architecture, config, BTF availability and module build identity.
2. Resolve the exact target symbol and prototype on the running kernel.
3. Check BPF load error separately from attach error; preserve errno and verifier log.
4. Verify link ownership and attachment state; inspect pinning only if the service intentionally pins links.
5. Measure observer-disabled, attached-idle and full-rate cases.
6. Correlate BPF events with tracepoints/perf and driver-native counters.
7. Repeat under module load/unload, device reset/remove, CPU hotplug and collector restart.
8. Validate cleanup after partial failure; no stale pin or link should be mistaken for a live attachment.

Common failure classes:
- `ENOENT`: target or BTF function unavailable.
- `EINVAL`: attach type/prototype/flags incompatible.
- `EPERM`: capability, LSM, lockdown or policy denial.
- verifier rejection: invalid context access, helper, reference or sleepability assumption.
- runtime missing events: target not reached, filter mismatch, buffer loss or link lifetime ended.
- iterator anomalies: traversal semantics or object lifetime misunderstood.

Exact errno depends on the failing stage and kernel revision; always inspect verifier/loader logs rather than assigning a single cause.

## 10. Runnable labs (instructions only)

### Lab A — discover BTF and function candidates

```sh
uname -a
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF present"
bpftool feature probe kernel
bpftool btf dump file /sys/kernel/btf/vmlinux format raw | head -n 30
```

Expected interpretation: kernel identity is printed; BTF presence is reported only if readable; feature probe reports capabilities available to the current privilege context. Exact output varies by kernel/config/permissions.

### Lab B — inspect fentry/fexit selftests

```sh
git clone https://github.com/torvalds/linux.git
cd linux
git checkout 292ac9b693fa0ccb541abb54c60a8507507ce364
grep -R -n 'SEC("fentry\|SEC("fexit' tools/testing/selftests/bpf
```

Expected: matching selftest source locations, if present in that pinned tree. This is source inspection, not a runtime attach test.

### Lab C — inspect a tracing program with bpftool

```sh
bpftool prog show
bpftool link show
bpftool prog dump xlated id <PROGRAM_ID>
```

Expected: program/link inventory and translated instructions for a valid ID with sufficient permission. Empty output or permission denial is not proof that the kernel lacks tracing support.

### Lab D — controlled overhead experiment

Run a fixed-duration workload with observer disabled, attached-but-filtered, and active sampling. Record throughput, p50/p99, CPU cycles, lost events and power/frequency state. Use a disposable test host; do not attach experimental probes to a remote-only production target.

**No commands above were executed for this lesson.**

## 11. Validation and observability plan

- BPF selftests: run the relevant fentry/fexit, trampoline, iterator, module and link lifecycle tests from the pinned source tree.
- KUnit: use only where the subsystem exposes suitable unit seams; trampoline machine-code lifetime is not fully validated by a trivial unit test.
- kselftest: exercise attach/detach, module churn and iterator read interruption.
- Stress: parallel attach/detach, target call storms, module load/unload, CPU hotplug and collector restarts.
- Fault injection: force allocation/attach failures where existing hooks permit; test partial object creation cleanup.
- Sanitizers: KASAN for lifetime errors, KCSAN for races, lockdep for lock ordering; interpret instrumentation perturbation.
- Performance: compare no observer / idle observer / full observer, include event loss and tail latency.
- Security: least privilege, LSM/lockdown, namespace policy, pointer redaction and sensitive data review.

## 12. Design alternatives

**Tracepoint-first design:** best semantic stability and maintainer acceptance; requires subsystem maintainers to add/maintain events, may not expose every needed argument.

**fentry/fexit design:** typed and often efficient; depends on target BTF/prototype/config and internal function evolution. Keep the loader capability-driven and version-tested.

**kprobe fallback:** broad compatibility where symbols are probeable; fragile to instruction/compiler changes and may be unavailable for some functions.

A robust observability agent can support a hierarchy: stable tracepoint first, fentry/fexit where explicitly validated, kprobe only as an opt-in diagnostic fallback. Do not silently swap attachment type if the semantics differ.

## 13. Exercises

**Beginner**
1. Explain the difference between BTF type relocation and target function availability.
2. Compare fentry with kprobe for a driver completion function.
3. Explain why an iterator is not necessarily a point-in-time snapshot.

**Intermediate**
1. Design a BPF event schema that correlates DMA submission and completion across device reset generations.
2. Describe the distinct load, attach, runtime and detach failure stages.
3. Propose an iterator output format resilient to partial reads and device hot-unplug.

**Advanced / Staff**
1. Review trampoline retirement for a detach racing with a sleeping BPF program; identify each lifetime barrier.
2. Design a module-unload stress test for fentry links and state expected safety invariants.
3. Propose a low-overhead observation plan for SoundWire period latency and PCIe/NVMe completion without per-descriptor event floods.
4. Explain how you would distinguish instrumentation recursion from a real driver lockup.
5. Design a fallback hierarchy and compatibility matrix across mainline and LTS kernels without claiming CO-RE stabilizes internal APIs.

## 14. References

- [Pinned trampoline implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/trampoline.c)
- [Pinned BPF syscall implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [Pinned BPF tracing integration](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/trace/bpf_trace.c)
- [Pinned BPF core header](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/bpf.h)
- [Pinned BPF documentation tree](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)
- [Pinned BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [Kernel releases and channel definitions](https://www.kernel.org/releases.html)

**Next:** Lesson 85 — BPF iterators and kernel object introspection in depth: seq_file semantics, RCU, per-subsystem consistency, namespace filtering and safe export contracts.
