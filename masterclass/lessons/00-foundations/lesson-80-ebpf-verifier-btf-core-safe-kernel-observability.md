# Lesson 80 — eBPF Verifier, BTF, CO-RE and Safe Kernel Observability

**Level:** Advanced / staff engineering  
**Suggested time:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, kernel source commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Scope:** verifier reasoning, BTF type metadata, CO-RE relocation, attach mechanisms, map/ring-buffer lifetime, security, production deployment and hardware-driver observability.

> **Evidence labels used below:** *Documented* means stated by kernel documentation or a maintainer/commit message. *Source observation* means directly visible in the pinned source. *Engineering interpretation* is a consequence or recommendation, not a claim about every platform. *Hypothetical lab* describes an experiment, not a result already obtained.

## 1. Learning objectives

By the end, you should be able to:

1. Explain the BPF syscall/program-load path and the verifier's role.
2. Read verifier diagnostics as evidence about abstract register/stack state, not as arbitrary compiler errors.
3. Distinguish BTF type metadata, BTF.ext function/line/CO-RE records, and a program's machine instructions.
4. Explain how libbpf performs CO-RE relocations using target-kernel BTF before loading a program.
5. Select among tracepoints, raw tracepoints, fentry/fexit, kprobes and subsystem-specific hooks.
6. Design bounded maps and event transport with explicit loss, lifetime and reset-generation semantics.
7. Evaluate privilege, helper/kfunc availability, kernel configuration and architecture constraints before deployment.
8. Build a reproducible, non-invasive observability lab and state exactly what it did not validate.

## 2. Why these mechanisms exist

Classic kernel instrumentation often required a custom module or a kernel rebuild. That creates a deployment and maintenance burden: a module is tightly coupled to internal kernel interfaces, while a rebuilt kernel changes the tested artifact. BPF provides a constrained in-kernel execution environment whose program types, helper calls, memory access and control flow are checked before execution.

BTF supplies a compact type description of kernel and BPF types. CO-RE uses BTF relocation records so a compiled BPF object can adapt selected field/type references to the target kernel's BTF layout. It is not a promise that every kernel internal, helper, kfunc, tracepoint or semantic behavior is stable.

The verifier is a safety boundary, not a proof that a program's business logic is correct, low overhead, race-free at the application level, or suitable for production.

## 3. Architecture and load/data flow

```text
BPF C source
   | clang/LLVM BPF backend
   v
ELF object: instructions + maps + BTF + BTF.ext/CO-RE records
   | libbpf: inspect ELF, resolve target BTF, apply CO-RE relocations
   v
bpf() syscall: program-load attributes and instructions
   | kernel BPF syscall / program-type checks
   v
verifier: CFG, register/stack types, bounds, references, helper/kfunc contracts
   | accepted program
   v
JIT or interpreter -> attach/link -> events/maps -> userspace consumer
```

A useful separation:

- **BTF:** type graph and type IDs for structs, unions, enums, typedefs, functions, variables and data sections.
- **BTF.ext:** function info, line info and CO-RE relocation records associated with program sections.
- **CO-RE:** relocation of selected BPF instruction operands against target BTF. Usually libbpf does this before program load; do not confuse it with the kernel verifier's ordinary register-state analysis.
- **Verifier:** checks the submitted program and its allowed interactions. It does not make unsupported helper/kfunc semantics portable.

## 4. Pinned upstream source map

All links below are pinned to the v7.4-rc6 source commit. Use these exact files when comparing a vendor tree.

- [BPF verifier implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/verifier.c)
- [BPF syscall/program loading](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [BTF core implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/btf.c)
- [BTF public definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/btf.h)
- [BPF UAPI definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [BPF tracepoint selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [BTF documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/btf.rst)
- [BPF verifier documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/verifier.rst)
- [BPF CO-RE reference](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/)

Companion user-space implementation: [libbpf](https://github.com/libbpf/libbpf) and [libbpf-bootstrap examples](https://github.com/libbpf/libbpf-bootstrap). Pin the libbpf version in a real project; a moving default branch is not a reproducible dependency.

## 5. Program-load call path and verifier reasoning

At a high level, userspace prepares a `BPF_PROG_LOAD` request and invokes `bpf()`. The kernel dispatches through the BPF syscall path, validates attributes and program type, obtains the instruction stream and metadata, and invokes verification before the program becomes usable. Exact helper functions and ordering are version-specific; follow the pinned `kernel/bpf/syscall.c` and `kernel/bpf/verifier.c`, rather than relying on a remembered call graph from another release.

The verifier tracks abstract state including:

- Register types: scalar, context pointer, map value pointer, stack pointer, trusted/untrusted kernel pointer classes and nullable references where supported.
- Scalar ranges and known bits, which constrain pointer arithmetic and branch outcomes.
- Stack initialization and bounds.
- Pointer provenance, offset ranges and access sizes.
- Reference acquisition/release obligations for supported reference-tracking operations.
- Control-flow paths and state equivalence/pruning.
- Helper and kfunc argument/return contracts, program-type restrictions and sleepability constraints.

A successful verification means the program satisfies the verifier's model for the selected program type and kernel configuration. It does **not** prove that the chosen event is the right semantic boundary or that a map key represents a globally unique hardware request.

### Example: nullable pointer

Conceptually, after a helper returns a nullable object pointer, dereferencing it before a null check is invalid. A branch that proves non-null on one path refines the verifier's state on that path. If control-flow merges paths, the verifier must conservatively represent the possibilities.

### Example: packet/data bounds

A packet data pointer is not an ordinary C pointer. The program must establish that the complete access range is within the verifier-recognized packet bounds. A check for the first byte does not automatically prove a later variable-length access safe.

### Example: reference lifetime

Where a helper/kfunc returns a referenced object, the program must obey the acquire/release contract. A pointer stored in a map or carried across an unsupported boundary is not automatically a valid reference. Read the helper/kfunc documentation for the exact ownership rule.

## 6. BTF and CO-RE in practice

BTF describes types in a form usable by kernel tooling. A kernel may expose `/sys/kernel/btf/vmlinux`; module BTF may be available separately when configured and generated. Availability depends on build configuration, distribution packaging and module support.

CO-RE relocations are generated from BPF C field/type access expressions and resolved using target BTF. This can accommodate layout changes such as field offset/size changes when the required type information and relocation kind are available. It does not make a semantic change safe: a field can retain the same name/type while its meaning or locking contract changes.

A practical portability checklist:

1. Does the target expose usable vmlinux BTF?
2. Is module BTF available if observing a module-private type? Is that acceptable from a security/support standpoint?
3. Does the object contain the expected CO-RE relocation records?
4. Does the target kernel provide the required program type, attach type, helper and kfunc?
5. Are config, architecture, JIT and privilege requirements satisfied?
6. Does the target's event semantics match the assumption in the BPF program?
7. Are attach and detach operations safe across module unload, device removal and reset?

## 7. Choosing an attachment point

| Mechanism | Strength | Main risk / limitation |
|---|---|---|
| Static tracepoint | Named semantic event; trace format discoverable | Event fields/semantics can evolve; event may not exist in vendor kernel |
| Raw tracepoint | Lower-level tracepoint context | Less typed convenience; program must know raw argument contract |
| fentry/fexit | Function entry/return with BTF-backed attachment where supported | Internal function is not a stable driver ABI; BTF/config/toolchain dependency |
| kprobe/kretprobe | Broad function instrumentation where probeable | Symbol/inlining/optimization and return-instance limitations; fragile internal names |
| Subsystem API/debug interface | Often best semantic contract | May not expose the needed detail |

Prefer the narrowest stable semantic event that answers the question. Do not attach to a private function merely because it is easy to find today. A tracepoint can still be unsuitable if it fires before ownership is transferred or before completion is visible.

For a DMA driver, distinguish descriptor submission, doorbell write, IRQ arrival, completion acknowledgement, DMA unmap and userspace notification. A single function-entry probe rarely represents the entire operation.

## 8. Maps, event transport and lifetime

Choose data structures by the question:

- Per-CPU array/hash maps reduce cross-CPU update contention but require aggregation and careful interpretation when a task migrates.
- Shared hash maps simplify cross-CPU lookup but may contend under high event rates.
- Histograms bound output size and are useful for distributions, but bucket design loses exact sample detail.
- Ring buffers preserve selected event records and ordering within the transport model, but producers can fail to reserve space under pressure.
- Perf event buffers have their own per-CPU transport and loss behavior.

Every design needs explicit limits: max entries, key cardinality, event size, sample rate, map memory, userspace polling cadence and drop counters. Never treat an absent event as proof that the event did not happen.

### Lifetime rules

- A BPF link/attachment has a lifetime independent of the userspace process logic that created the program; define who owns the link FD and how it is pinned/closed.
- Map and program FDs are references. Pinning in bpffs changes lifetime and access surface; it is not merely persistence convenience.
- A userspace reader must handle link teardown, map replacement, CPU hotplug, partial records and producer shutdown.
- Driver remove/reset must not leave a consumer joining new events to an old device instance. Include a monotonically changing generation or another unambiguous instance identity.
- Do not dereference arbitrary kernel pointers just because BTF reveals their layout. Use verifier-approved access mechanisms and respect RCU/refcount/locking contracts.

## 9. Security and deployment model

BPF access is governed by kernel configuration, capabilities, LSM policy, lockdown and distribution policy. Unprivileged BPF may be disabled. The exact permission path is kernel-version and program-type dependent; inspect the target kernel rather than assuming one capability grants every operation.

Production controls:

- Load only reviewed, versioned objects from a trusted build pipeline.
- Record object hash, compiler, libbpf, BTF identity, kernel release/config and attach points.
- Apply least privilege; separate load authority from read-only telemetry consumers where feasible.
- Bound maps and event rates; avoid unbounded per-request keys.
- Avoid collecting payloads, secrets, raw addresses or user data unless strictly necessary and authorized.
- Treat BPF output as sensitive: kernel addresses and device identifiers may disclose system topology.
- Have a tested detach/rollback path and a safe mode that disables telemetry.

BPF verifier acceptance is not a substitute for security review, privacy review or operational controls.

## 10. Failure-first engineering scenarios

1. **Module unload while fentry is attached:** What owns the link, and can the target function disappear? Use supported attach/link lifecycle rules; validate unload/reattach and ensure the observability agent handles link failure.
2. **Device reset reuses a queue/tag:** A stale completion is joined to a new request. Add device instance/generation plus queue/tag identity; never key solely by a recycled tag.
3. **Ring buffer full during IRQ burst:** Events disappear preferentially during overload, biasing tail latency. Count reserve failures and compare with independent counters; consider per-CPU aggregation.
4. **CPU hotplug while per-CPU map is read:** Userspace sees missing or newly created CPU slots. Enumerate possible/online CPUs appropriately and tolerate topology changes.
5. **BTF layout matches but semantics changed:** CO-RE succeeds while the program reads a field under the wrong lock or at the wrong lifecycle phase. Treat CO-RE as layout adaptation only.
6. **Verifier accepts a high-cost program:** Large bounded loops, frequent map operations or excessive event emission still hurt latency. Measure overhead under representative interrupt rates.
7. **Firmware crashes and restarts:** A new request reuses a mailbox token. Include firmware generation/boot epoch in the correlation key and clear or age out stale state.
8. **Privilege changes after deployment:** A service restart can fail to load or attach. Separate load-time permissions from runtime FD ownership and report explicit health state.

## 11. Runnable labs

These are reproducible instructions. They have **not** been executed in this lesson publication.

### Lab A — inventory BTF and BPF capabilities

```bash
uname -a
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF readable" || echo "vmlinux BTF unavailable"
command -v bpftool || echo "install bpftool"
command -v clang || echo "install clang with BPF target"
bpftool feature probe kernel 2>&1 | head -80
```

Expected interpretation: the command reports the host kernel and available feature probes. Exact output varies with permissions, kernel config, architecture and installed tools. Do not infer that every listed feature is usable by every program type.

### Lab B — inspect a type without loading a program

```bash
bpftool btf dump file /sys/kernel/btf/vmlinux format raw | head -40
```

Expected interpretation: raw BTF type records appear if the file exists and bpftool can parse it. This validates BTF readability, not CO-RE relocation or verifier acceptance.

### Lab C — inspect tracepoint schemas

```bash
mountpoint -q /sys/kernel/tracing || sudo mount -t tracefs tracefs /sys/kernel/tracing
grep -E 'sched_(wakeup|switch)' /sys/kernel/tracing/available_events
cat /sys/kernel/tracing/events/sched/sched_wakeup/format
cat /sys/kernel/tracing/events/sched/sched_switch/format
```

Expected interpretation: event names and field layouts are printed if enabled in the kernel. Use the actual format file when defining a parser. This lab only reads trace metadata; it does not enable tracing.

### Lab D — inspect verifier logs from an existing test object

Build a pinned libbpf-bootstrap or kernel selftests BPF sample against the target toolchain, then load it only on a disposable test host with the required permissions. Capture the complete verifier log. Compare a deliberately invalid bounds access with a valid bounded access. Do not run an intentionally unsafe or high-rate program on a production host.

Suggested source: `tools/testing/selftests/bpf` in the pinned kernel tree. Build instructions depend on the selftest target and host dependencies; follow that tree's README and Makefile rather than copying a command from another kernel version.

## 12. Debugging workflow

1. Record `uname -r`, architecture, kernel config, BTF availability, bpftool/clang/libbpf versions and privilege context.
2. Confirm program type, expected attach point and required helper/kfunc.
3. Inspect target tracepoint format or BTF type; do not assume the development host matches production.
4. Build with debug information and preserve the ELF object.
5. Inspect sections, BTF and CO-RE relocation records before load.
6. Capture verifier log; reduce the program to the smallest failing access or state transition.
7. Validate map bounds, key uniqueness, reference rules and cleanup.
8. Measure event drops and overhead under representative load.
9. Exercise detach, process exit, module unload, device remove, reset, suspend/resume and CPU hotplug where applicable.
10. Correlate BPF data with independent subsystem counters/traces; report uncertainty and missing samples.

## 13. Validation strategy

- **KUnit:** test driver-side generation counters, queue state transitions and telemetry record construction independently of BPF.
- **BPF selftests:** use verifier positive/negative tests and CO-RE relocation tests; do not replace them with a single successful load.
- **kselftest:** exercise attach/detach and lifecycle behavior on supported test configurations.
- **Fault injection:** allocation failure, map full, ring-buffer reserve failure, attach failure, device reset and remove while telemetry is active.
- **Stress:** repeated load/unload, CPU hotplug, high IRQ rate, concurrent userspace readers and firmware restart.
- **Sanitizers:** KASAN/KCSAN/UBSAN where applicable to the kernel/driver side; they do not prove BPF semantic correctness.
- **Performance:** compare disabled, attached-but-aggregating and full event-output modes. Measure throughput and p50/p95/p99; include lost events and CPU cost.

Never report a successful test merely because a program loaded. Loading, attaching, observing the intended event, surviving teardown and meeting overhead goals are separate acceptance criteria.

## 14. Driver/SoC observability design exercise

For a SoundWire/DMIC or DSP pipeline, define a record with:

- device instance ID and reset generation;
- stream/queue ID and monotonically increasing request sequence;
- event kind (submit, IRQ, DMA completion, period callback, firmware response, userspace notification);
- monotonic timestamp and CPU ID;
- status/result and bounded payload-free metadata.

Do not use a DMA address or pointer as a durable identity. Addresses can be reused, translated by an IOMMU and sensitive. Ensure all event producers agree on generation transitions. A reset should advance the generation before new work is admitted; stale completions should be counted and rejected by the driver, not merely hidden by the telemetry consumer.

For PCIe/NVMe, correlate vector, queue, tag and request generation. For audio, distinguish DMA period completion from ALSA callback and userspace wakeup. For remoteproc/RPMsg, include firmware boot epoch and endpoint identity.

## 15. Exercises

### Beginner
1. Explain the difference between BTF and BTF.ext.
2. Why does CO-RE not make a kfunc or helper universally available?
3. Read a tracepoint format file and list the actual fields/types.

### Intermediate
4. Given a verifier log for an out-of-bounds access, identify the missing range proof.
5. Compare tracepoint and fentry attachment for a driver completion path.
6. Design a bounded per-CPU histogram and define how userspace aggregates it.
7. Explain how ring-buffer reserve failures bias a latency distribution.

### Advanced / staff
8. Design telemetry that remains correct across PCIe FLR and queue/tag reuse.
9. Review an fentry program attached to a function that can disappear during module unload. Specify ownership and rollback.
10. Propose a BPF overhead budget for 100k completions/s; define a measurement plan rather than inventing a target result.
11. A CO-RE program loads on two kernels but one reports wrong values. Investigate semantic changes, field meaning, locking, attach timing and target BTF identity.
12. Design a secure multi-tenant observability service with separate load authority, read-only consumers, bounded maps, auditability and privacy controls.

## 16. Source archaeology and evidence boundaries

- **Documented rationale:** verifier documentation explains the safety model and why pointer/range/state proofs are needed. BTF documentation describes type metadata and its encoding.
- **Source observation:** the pinned verifier and BTF implementation show the actual checks and metadata handling in v7.4-rc6. The exact call path can change; compare the pinned files with a target vendor kernel.
- **Engineering interpretation:** tracepoint-first, bounded aggregation and generation-aware correlation are recommendations for robust driver observability.
- **Hypothetical proposals:** the SoundWire/DMIC and PCIe record schemas above are design exercises, not claims about an existing upstream driver ABI.

A BPF program is not a stable kernel ABI simply because it uses CO-RE. Kernel internal function names, helper availability, kfunc contracts, attach targets and event semantics still require compatibility testing.

## 17. References

1. Linux v7.4-rc6 `Documentation/bpf/verifier.rst`.
2. Linux v7.4-rc6 `Documentation/bpf/btf.rst`.
3. Linux v7.4-rc6 `kernel/bpf/verifier.c`, `kernel/bpf/syscall.c`, `kernel/bpf/btf.c`.
4. Linux v7.4-rc6 `tools/testing/selftests/bpf`.
5. [BPF documentation index](https://docs.kernel.org/bpf/).
6. [libbpf documentation](https://libbpf.readthedocs.io/).
7. [BPF CO-RE reference](https://nakryiko.com/posts/bpf-core-reference-guide/).

**Validation record:** Content and source links authored; no kernel build, BPF object build/load, verifier experiment, attach/detach test, KUnit, kselftest, sanitizer, performance benchmark or physical hardware validation was run for this lesson.
