# Lesson 57 — BPF Verifier, Maps, BTF, CO-RE and Production XDP Engineering

**Level:** Intermediate → Staff  
**Estimated study:** 100–130 minutes  
**Pinned source baseline:** Linux v7.4-rc6, `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Status:** source-guided lesson; labs are reproducible instructions, not claimed executions.

## Learning objectives

By the end, you should be able to:

1. Explain how the verifier tracks register types, scalar ranges, stack initialization, pointer provenance, references and control-flow states.
2. Read a verifier rejection log and reduce it to the failed proof obligation rather than guessing at syntax.
3. Distinguish BPF program types, attach types, helpers, kfuncs, maps, BTF and CO-RE.
4. Design map schemas with explicit concurrency, lifetime, capacity and consistency semantics.
5. Build a libbpf CO-RE object, generate a skeleton and deploy it with capability-aware policy.
6. Operate XDP telemetry safely: bounded work, per-CPU counters, map pinning/versioning, rollback and observability.
7. Diagnose verifier, JIT, BTF relocation, map pressure, program replacement and teardown failures.

## Why these mechanisms exist

Classic BPF began as a compact packet-filtering virtual machine. eBPF expanded the instruction set and execution contexts, but unrestricted kernel execution would turn a packet filter into a kernel-corruption interface. The verifier is therefore a static safety gate: it proves permitted memory access and control-flow properties for a particular program type and kernel-provided context before execution.

The design deliberately combines static analysis with runtime contracts. A verifier cannot prove arbitrary application intent or the correctness of a policy. It proves a constrained set of safety properties under the helper, kfunc, map and attach-point contracts exposed by the kernel.

**Historical/source distinction:** classic socket filtering, eBPF instruction evolution, verifier state exploration, BTF and CO-RE are separate stages of the design. The pinned source is the v7.4-rc6 implementation, not a claim that all current BPF-next proposals are in that release.

## Architecture and load path

```text
C source + vmlinux.h + libbpf headers
             |
          clang/LLVM
             |
      ELF BPF object (.BTF/.BTF.ext)
             |
        libbpf open
             |
   map creation + CO-RE relocation
             |
       BPF_PROG_LOAD
             |
     verifier / fixups / JIT
             |
       attach (netlink/link)
             |
       XDP driver RX / NAPI
             |
    maps, helpers, ring buffer
             |
       userspace consumer
```

### Load-time walkthrough

1. **Compile:** clang targets BPF and emits instructions, relocation records and BTF metadata. The object is not yet a kernel program.
2. **Open:** libbpf parses ELF sections, maps, BTF and program metadata. Object open is distinct from kernel load.
3. **CO-RE relocation:** libbpf compares object type information with target-kernel BTF and patches field/type relocations. CO-RE does not magically make unavailable semantics or helpers portable.
4. **Create maps:** map type, key/value sizes, max entries, flags and BTF key/value metadata establish a kernel object contract.
5. **Load program:** `BPF_PROG_LOAD` supplies program type, expected attach type, instructions, license and verifier log options. The verifier explores reachable paths and checks context-specific access.
6. **Fixups/JIT:** verifier and architecture backends perform permitted transformations; JIT availability is not a correctness guarantee. Interpreter/JIT behavior must preserve BPF semantics.
7. **Attach:** XDP attachment is a separate lifecycle step. Generic/SKB, native driver and hardware-offload modes have different execution and capability constraints.
8. **Operate:** userspace reads maps/ring buffers, observes link state and handles detach/replace. Pinning a map or link changes lifetime; it does not make the object immortal or compatible with every future schema.

## Verifier mental model

The verifier symbolically tracks abstract state rather than executing every concrete packet. Important state includes:

- **Registers:** scalar, context pointer, map value pointer, stack pointer, packet pointer, nullable pointer, reference-tracked object and other verifier-specific types.
- **Scalar bounds:** signed/unsigned min/max, known bits and tnum-style bit information constrain arithmetic.
- **Pointer provenance:** a pointer is not merely an integer address. The verifier tracks its base object and allowed offset range.
- **Stack initialization:** reading uninitialized stack bytes is rejected; initialize every byte that can be observed.
- **Packet bounds:** after changing packet pointers, prove the complete access remains within the permitted packet range. A check for one byte does not prove a later 8-byte load safe.
- **References and locks:** acquired references/locks must be released on every reachable exit, respecting helper/kfunc contracts.
- **Control flow:** loops, branches, subprogram calls and state pruning must remain within verifier limits and program-type rules.

A successful load proves verifier-accepted safety properties for that program and kernel configuration. It does **not** prove policy correctness, absence of packet loss, bounded application latency, map capacity adequacy or correct device DMA behavior.

### Typical verifier rejection workflow

1. Preserve the complete verifier log and exact object build ID.
2. Identify instruction number, register state and rejected access.
3. Map instruction number back to source/ELF disassembly (`llvm-objdump -S`).
4. Ask which invariant is missing: null check, bounds proof, initialized stack, valid context field, reference release, lock discipline, allowed helper or bounded loop.
5. Make the smallest proof-oriented change; do not weaken checks blindly.
6. Re-run verifier tests and compare generated instructions and relocations.

## Maps: choose semantics, not just a container

| Map | Useful semantics | Engineering caution |
|---|---|---|
| HASH | dynamic keyed state | allocation, contention, capacity and eviction |
| ARRAY | fixed indexed storage | key bounds and schema stability |
| PERCPU_ARRAY/HASH | per-CPU updates | userspace aggregation and CPU hotplug semantics |
| LRU_HASH | bounded approximate recency | eviction changes policy/state continuity |
| LPM_TRIE | prefix lookup | key layout and prefix-length correctness |
| DEVMAP/CPUMAP | redirect/CPU steering | topology, queue availability and teardown |
| RINGBUF | variable-length event stream | reservation failure, consumer backpressure |
| PROG_ARRAY | tail-call dispatch | program compatibility and bounded chain |

Map concurrency must be designed explicitly. Atomic operations protect individual operations, not arbitrary multi-field invariants. A spin lock in a map value has strict verifier and helper restrictions. Per-CPU maps reduce write contention but complicate cross-CPU snapshots and memory usage. LRU eviction is not a durable database transaction.

### Example: per-CPU XDP counters

A production counter path should normally avoid a shared global increment on every packet. Per-CPU values reduce cacheline bouncing; userspace sums them while accounting for possible non-atomic snapshot skew. If exact cross-field consistency is required, choose a deliberate synchronization or versioning scheme and measure its cost.

## BTF and CO-RE

**BTF** describes types and related metadata in a compact format. Kernel BTF (often exposed as `/sys/kernel/btf/vmlinux`) lets tools discover target type layouts. Object BTF describes the program's compiled view. CO-RE relocation records in `.BTF.ext` let libbpf adapt selected field/type references against target BTF.

CO-RE helps with layout drift; it does not guarantee:

- a field still has the same meaning;
- a helper/kfunc or attach point exists;
- a feature is enabled in the running kernel;
- a driver implements native XDP;
- a hardware-offload backend supports the instruction set;
- a map schema or userspace ABI remains compatible.

Prefer stable BPF context fields, helpers and documented kfunc contracts. Treat direct kernel-structure reads as compatibility-sensitive even when relocatable.

## Production XDP deployment pattern

1. Discover kernel BTF, BPF features, driver identity, XDP mode and queue capabilities.
2. Open object; validate expected map/program metadata and pin a versioned map namespace.
3. Load and verify before replacing the active link.
4. Attach through a link/replace mechanism with an explicit rollback plan.
5. Export counters and sampled events; never emit an unbounded event per packet by default.
6. Monitor attach errors, map update failures, ring-buffer loss, CPU cost, drops and fallback mode.
7. On upgrade, detach/replace in a defined order; migrate map state only when key/value semantics are compatible.
8. On device removal, stop new attach/update work, detach, synchronize userspace consumers and release references in the documented order.

### Policy versus mechanism

Keep policy in userspace where practical: configuration, tenant policy, thresholds and rollout decisions. Keep the packet fast path small and bounded. An all-in-kernel policy can reduce per-packet communication but makes updates, auditability and recovery harder. A userspace control plane adds IPC and consistency work but improves operability.

## Source archaeology — pinned v7.4-rc6

All paths below are pinned to `292ac9b693fa0ccb541abb54c60a8507507ce364`:

- [BPF syscall/load path](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [Verifier core](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/verifier.c)
- [BPF type definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/bpf.h)
- [BTF implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/btf.c)
- [BPF UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [XDP UAPI definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/if_xdp.h)
- [BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [BPF documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)

Source-reading exercise: trace `BPF_PROG_LOAD` from syscall dispatch to verifier invocation; then follow a map create/update operation and identify where permissions, object references and map-specific semantics are enforced. Confirm exact helper names/signatures in the pinned tree before copying examples.

## Runnable labs

### Lab 1 — Inspect the running kernel's BPF environment

```bash
uname -r
test -r /sys/kernel/btf/vmlinux && echo "kernel BTF available" || echo "kernel BTF unavailable"
bpftool feature probe kernel
bpftool btf show
mount | grep -E 'bpf|tracefs'
```

Expected observations: kernel release; BTF availability may be absent on some configs; bpftool reports supported program/map/helper features according to permissions and build. Do not interpret permission-denied as proof that the feature is unsupported.

### Lab 2 — Build a minimal CO-RE object

On a disposable Linux development VM with clang/LLVM, bpftool, libbpf development headers and kernel UAPI headers installed:

```bash
git clone https://github.com/libbpf/libbpf-bootstrap.git
cd libbpf-bootstrap
git rev-parse HEAD
```

Record the checked-out commit, then follow that repository's minimal-bootstrap build instructions for the installed toolchain. Inspect output:

```bash
file *.bpf.o 2>/dev/null
llvm-objdump -h -S path/to/program.bpf.o
bpftool btf dump file path/to/program.bpf.o format raw
```

Expected: an ELF BPF object with BTF sections when built with BTF enabled. Exact filenames/targets depend on the selected example and repository revision; do not assume a generated skeleton exists until the build target creates it.

### Lab 3 — Deliberately trigger and diagnose verifier rejection

In a disposable test object, create an intentionally uninitialized stack read or an unchecked nullable map-value dereference. Load with a sufficiently large verifier log buffer using the sample's libbpf loader or bpftool. Record the exact rejected instruction, then fix the missing initialization/null check and reload.

Expected: the unsafe variant is rejected with a verifier diagnostic; the corrected variant may load if all other program-type and privilege requirements are satisfied. This is an experiment to run, not a reported result.

### Lab 4 — BPF selftests

From a kernel source tree matching the target revision/configuration:

```bash
make -C tools/testing/selftests/bpf
sudo make -C tools/testing/selftests/bpf run_tests
```

Run targeted verifier/CO-RE/XDP tests first where the selftest harness supports filtering. Record kernel config, clang/LLVM, bpftool/libbpf versions, capabilities, skipped tests and full logs. Never treat skipped tests as passes.

## Debugging scenarios

1. **CO-RE load fails on one distribution:** inspect target BTF, relocation kind, field existence/semantic change, object BTF and libbpf version. Do not patch offsets manually without proving the ABI.
2. **Verifier rejects packet access:** prove data/data_end bounds after every pointer adjustment; account for VLAN/tunnel parsing and variable header lengths.
3. **Map updates fail under load:** distinguish permission, key/value mismatch, capacity, allocation pressure, lock contention and LRU eviction. Check return codes and counters.
4. **Ring buffer loses events:** userspace consumer is slower than producer or reservation fails. Sample, aggregate, increase capacity only after measuring memory, and expose loss counters.
5. **Program replacement leaks old behavior:** inspect link references, pinned objects, attachment mode, netdevice lifecycle and userspace process exit handling.
6. **XDP telemetry changes after kernel upgrade:** validate CO-RE relocations and helper/attach availability; run a canary and compare packet/byte counters against independent NIC counters.

## Non-obvious staff-level challenges

- **Verifier complexity is a resource limit:** path explosion or imprecise state can reject safe intent. Simplify control flow and improve proofs; do not blindly raise limits in production.
- **Map schema migration is an ABI problem:** pinning preserves an object, not semantic compatibility. Version maps and support explicit migration/rollback.
- **BPF program lifetime crosses control-plane boundaries:** links, maps, pins, file descriptors and netdevice attachment references have distinct lifetimes. Process death does not necessarily detach a pinned/externally referenced object.
- **Hardware-offload is not native XDP:** verifier acceptance does not imply a NIC firmware/JIT backend can execute every instruction/helper.
- **Observability itself can perturb latency:** per-packet ring-buffer events, global atomics and high-cardinality maps can dominate the workload being measured.

## Failure handling, security and reliability

- Treat verifier logs as potentially sensitive operational artifacts; restrict access.
- Minimize capabilities and use BPF tokens/LSM policy where supported; do not assume CAP_BPF alone grants every operation.
- Bound map sizes and event rates; handle ENOMEM/E2BIG/unsupported attach mode explicitly.
- Validate all userspace configuration before map updates; kernel verifier safety does not validate business policy.
- Keep a known-good program/link for rollback; use staged attach and health gates.
- Test with KASAN/KCSAN/lockdep where relevant, BPF selftests, fault injection, fuzzing of parsers and repeated attach/detach under traffic.
- For silicon diagnostics, correlate BPF timestamps with NIC IRQ/NAPI, DMA/IOMMU, CPU scheduling, DRAM/interconnect counters and audio/DSP period deadlines. BPF cannot infer hidden hardware queue state unless exposed by a documented driver interface.

## Design trade-offs

| Choice | Benefits | Costs/risks |
|---|---|---|
| Global HASH counter | simple shared state | cacheline contention |
| PERCPU map | scalable packet updates | aggregation and memory overhead |
| Ring buffer per event | rich diagnostics | backpressure and event loss |
| sampled counters | low overhead | less forensic detail |
| CO-RE direct field access | adapts layouts | semantic compatibility still needs review |
| stable context/helper API | stronger contract | may expose less detail |
| native XDP | early processing | driver capability/lifecycle dependency |
| generic XDP | broader compatibility | skb path overhead and different performance |

## Exercises

**Beginner**
1. Explain why a verifier treats a map-value pointer differently from a scalar.
2. Identify BTF and BTF.ext sections in an object.
3. Explain why a null check must dominate a nullable pointer dereference.

**Intermediate**
1. Write an XDP program that counts packets per CPU and handles map update failure.
2. Compare HASH and PERCPU_HASH for a high-rate RX counter; calculate memory at 128 CPUs and 64-byte values.
3. Inspect a CO-RE relocation and explain what target BTF information is needed.

**Advanced/staff**
1. Design versioned map migration while old and new XDP links overlap during rollout.
2. Debug verifier path explosion in a VLAN + IPv6 extension-header parser without weakening bounds checks.
3. Design a tenant telemetry system that bounds cardinality, memory, event loss and privilege.
4. Explain why a verified native-XDP program may still fail hardware offload.
5. Propose KUnit/selftest and fault-injection coverage for attach failure, map exhaustion, userspace crash and device removal.

## References

- Linux v7.4-rc6 verifier: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/verifier.c
- Linux v7.4-rc6 syscall path: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c
- Kernel BPF documentation: https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf
- BPF selftests: https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf
- libbpf-bootstrap (record the exact checked-out commit): https://github.com/libbpf/libbpf-bootstrap
- BPF Design Q&A: https://docs.kernel.org/bpf/bpf_design_QA.html
- BTF documentation: https://docs.kernel.org/bpf/btf.html

**Validation statement:** source links and commands are provided. No compile, verifier load, BPF selftest, XDP attach, benchmark or hardware test was executed while authoring this lesson.
