# Lesson 85 — BPF Iterators, seq_file, RCU and Safe Kernel Object Export

**Level:** Advanced / Staff · **Study:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

## Learning objectives
- Explain seq_file start/show/next/stop and partial-read/seek behavior.
- Distinguish iterator traversal, object lifetime and snapshot consistency.
- Choose RCU, references, locks or copied snapshots with explicit invariants.
- Design namespace-aware, bounded and privacy-safe kernel introspection.
- Validate hot-unplug, reset, partial reads, concurrent mutation and teardown.
- Decide when an iterator is inferior to tracepoints, counters or a snapshot.

## Motivation and history
seq_file provides a reusable kernel interface for exposing potentially large textual state without forcing one giant allocation. It supports partial reads and seeking through an iterator protocol. BPF iterators let verifier-checked BPF programs format elements from supported kernel iterator targets. They do not grant arbitrary safe access to all kernel objects.

**Documented contract:** seq_file owns the userspace read/seek protocol; the target iterator owns traversal and must define object lifetime.  
**Observed source:** the pinned tree has generic BPF iterator infrastructure and target-specific implementations/selftests.  
**Engineering interpretation:** once scripts consume diagnostic text, field names, privacy, consistency and versioning become operational contracts. Do not claim proprietary design history.

## Architecture and data flow

    userspace open/read/llseek/close
          -> seq_file file operations
          -> target start / next / stop
          -> current element and target-defined lifetime
          -> BPF iterator program formats element
          -> seq buffer / overflow handling
          -> copy_to_user / partial read

A userspace read is not necessarily one element or one snapshot. Reads may be split; seeks may restart traversal; the underlying object set can change between calls. Depending on target implementation, duplicates, omissions or mixed-time values may be possible.

### seq_file lifecycle
- start: establish traversal state and return first item or end sentinel.
- show: format current item.
- next: advance and update position.
- stop: release traversal resources on normal and exceptional paths.

Do not assume stop only follows a complete successful read. EOF, overflow, seek and errors matter.

### BPF iterator lifecycle
The target defines the sequence, BPF context and element pointer type. The BPF program does not acquire ownership merely because BTF exposes a pointer. Inspect the exact target implementation for locking, RCU and reference rules. Iterator availability is kernel/config dependent, not a universal CO-RE guarantee.

## Lifetime and consistency are separate

| Mechanism | What it provides | What it does not provide |
|---|---|---|
| RCU | Safe read-side traversal and deferred reclamation under its contract | Atomic multi-field snapshot |
| Refcount | Keeps an object allocated after a valid reference is acquired | Guarantees device is online or hardware accessible |
| Mutex/rwsem | Coherent critical section if writers use same lock | Safe long hold across slow/faulting userspace reads |
| Copy-under-lock | Stable bounded record after short critical section | Free snapshot; sampled fields may represent different instants |
| Generation/seqlock retry | Detects concurrent writer updates under a correct protocol | Guaranteed progress under continuous writes |

RCU protects lifetime only for accesses obeying the object's RCU contract. A refcount keeps memory allocated but does not mean MMIO is mapped or device operations remain valid. For diagnostics, often acquire a valid object reference, copy bounded scalar state under the subsystem's proper lock/sequence protocol, release the reference, then format the copy. Never invent a generic lock for a subsystem.

## Namespace and security boundaries
Before exporting an object, define its owning namespace, reader namespace semantics, capability checks, mount visibility, bpffs permissions and tenant policy. Loader privilege is not reader authorization. Do not expose kernel pointers, physical/DMA addresses, firmware buffers, secrets or raw command payloads. A globally pinned object can unintentionally widen visibility.

## Driver export contract
An illustrative bounded record (not a kernel ABI proposal):

    struct diag_record {
        __u64 monotonic_ns;
        __u64 device_instance;
        __u64 reset_generation;
        __u64 request_sequence;
        __u32 event;
        __u32 state;
        __u32 cpu;
        __u32 flags;
    };

Specify version, alignment, endianness, reserved fields and loss accounting. Use opaque instance IDs, reset generation and request sequence; never use a pointer or DMA address as durable identity.

For audio/DSP/PCIe correlate request accepted, descriptor prepared, DMA ownership handoff, IRQ/completion, ownership return, ALSA/block/RPMsg completion and userspace consumption. An iterator is suitable for low-rate inventory/diagnostic state, not every DMA descriptor or audio sample. Use tracepoints/ring buffers/per-CPU counters for event streams and report loss explicitly.

## Source and call-path walkthrough
All links pin v7.4-rc6:
- [seq_file documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/filesystems/seq_file.rst)
- [seq_file implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/seq_file.c)
- [BPF iterator core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/bpf_iter.c)
- [BPF UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [BPF iterator selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [BPF verifier](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/verifier.c)

Source review checklist:
1. Which target ops create the sequence and what is the element type?
2. What pins the element during BPF execution?
3. What happens on buffer overflow, seek, EOF and interruption?
4. Which helpers/context restrictions apply?
5. Where are target registration, attach validation and program lifetime handled?
6. Which selftest covers concurrent mutation and partial reads? If none, propose one.

## Runnable labs (instructions only; not executed in this run)

### A. Inspect host prerequisites
    uname -a
    test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF present" || echo "vmlinux BTF unavailable"
    mount | grep -E 'bpf|debugfs' || true
    bpftool feature probe kernel

Expected interpretation: readable vmlinux BTF does not prove every iterator target exists. Feature probe output depends on permissions, kernel config and bpftool version. Mount state is distinct from kernel capability.

### B. Inspect seq_file implementation
    grep -n "seq_file" Documentation/filesystems/seq_file.rst
    grep -nE "seq_read_iter|seq_lseek|seq_release" fs/seq_file.c

Expected: documentation and implementation locations; line numbers vary by source revision.

### C. Inspect pinned iterator tests
    git checkout 292ac9b693fa0ccb541abb54c60a8507507ce364
    find tools/testing/selftests/bpf -iname '*iter*' -o -iname '*seq*'

Run from a Linux source checkout. An empty result must be investigated rather than silently substituting tests from another version.

### D. BPF selftests (configured build tree required)
    make -C tools/testing/selftests/bpf
    sudo make -C tools/testing/selftests/bpf run_tests

Expected: TAP-style output, with skips/failures depending on config, BTF, clang/LLVM, privileges and kernel support. Preserve logs and config; skipped tests are not passes.

### E. Partial-read experiment
Use an existing iterator test and read output in small chunks (e.g. 7 bytes), compare with a large read, then repeat while objects are added/removed. Determine whether target promises snapshot consistency or merely safe traversal.

## Failure-first engineering scenarios
1. **PCIe hot-unplug during traversal:** distinguish object allocation lifetime from device-operational lifetime. Never touch MMIO after remove/reset starts merely because a struct reference remains.
2. **List changes between reads:** determine whether duplicates/omissions are allowed, whether seek restarts and whether a copied snapshot is required.
3. **DSP reset reuses queue index:** correlate with device instance + reset generation + request sequence, not queue number alone.
4. **Namespace leak:** test separate user/mount/network namespaces and ensure loader privilege does not imply reader authorization.
5. **Slow reader:** avoid holding hot-path locks across output/copy; bound formatting and allocation, or create a copied snapshot.

Non-obvious risks include RCU protecting lifetime but not field coherence; a referenced device being offline; seq_file callbacks running on error/seek paths; and a diagnostic read holding a lock while userspace faults or stalls.

## Alternative designs
**Live iterator:** low snapshot memory and fresh-ish traversal, but weaker consistency under mutation.  
**Copied snapshot:** repeatable pagination and simpler readers, but allocation/copy cost and immediate staleness.  
**Trace stream:** temporal causality and high-rate events, but bounded buffers, backpressure and loss accounting.

An upstream subsystem may reject one global lock around the entire read because a slow/faulting userspace reader can stall writers or hardware-critical paths. Prefer short protection and copied records where coherent output is required.

## Validation plan
- KUnit: reference acquisition/release and error unwind in target helper.
- BPF selftests: partial read, seek/reopen, empty sequence, verifier rejection and attach capability.
- Stress concurrent create/remove/reset; assert no UAF, lockdep splat or stale-generation join.
- KASAN for lifetime, KCSAN for races, lockdep for ordering, kmemleak for allocation leaks.
- Fault-inject allocation and registration/attach failures.
- Measure CPU time, allocation volume, lock hold time and output bytes under slow readers.
- Test namespace isolation and unprivileged readers.

Acceptance invariants: no UAF; no MMIO after teardown; no cross-namespace disclosure; bounded memory; no lock held across userspace fault; no silent cross-generation join.

## Exercises
**Beginner**
1. Why is a read call not necessarily one iterator element?
2. Distinguish RCU lifetime from field consistency.
3. Why does BTF visibility not imply safe dereference?

**Intermediate**
1. Design a PCIe queue snapshot and specify atomic fields.
2. Test seek, short reads, concurrent hot-unplug and reopen.
3. Compare iterator and ring-buffer stream for ALSA period diagnostics.

**Advanced / Staff**
1. Prove all target start/next/stop reference and lock unwind paths.
2. Design namespace-safe device inventory export.
3. Diagnose a KCSAN race on a mutable queue counter.
4. Prevent stale DSP completion joins after queue reuse.
5. Choose between tracepoint, iterator and copied debug snapshot for upstream acceptance.

## References
- [seq_file docs](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/filesystems/seq_file.rst)
- [fs/seq_file.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/seq_file.c)
- [kernel/bpf/bpf_iter.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/bpf_iter.c)
- [BPF UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [Kernel release channels](https://www.kernel.org/releases.html)

**Next:** Lesson 86 — tracing architecture: tracepoints, ftrace, perf, tracefs, filters, triggers, histograms and low-overhead driver latency analysis.
