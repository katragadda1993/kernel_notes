# Lesson 82 — BPF Production Deployment, CO-RE Compatibility and Service Reliability

**Level:** Advanced / staff engineering · **Duration:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). This is a pinned teaching baseline, not a claim about every deployed kernel.

## 1. Learning objectives

You will learn to:
1. Build a compatibility decision from kernel identity, architecture, configuration, BTF, program type, helper/kfunc availability, attach target, security policy and libbpf/toolchain versions.
2. Explain what CO-RE relocates and what it cannot guarantee about semantics or internal APIs.
3. Split artifact production, privileged loading, attachment, collection and export into explicit trust boundaries.
4. Design a least-privilege loader/collector architecture.
5. Implement staged upgrade, health-check, switch, drain, rollback and garbage collection.
6. Measure observer freshness, event loss, resource pressure and overhead.
7. Validate across kernel/BTF matrices without making telemetry a dependency of driver correctness.

## 2. Motivation and documented design history

Lessons 80–81 established verifier safety, BTF/CO-RE, maps, links and pinning. Production adds a different question: a program can be verifier-safe and still be operationally incompatible, over-privileged, stale or impossible to roll back.

BTF provides type metadata. CO-RE uses relocation records to adapt supported type/field accesses to target BTF. libbpf automates object loading and relocation. BPF links provide explicit attachment lifetime for supported attach types. None of these turns arbitrary kernel internals into a stable ABI.

**Documented contract:** CO-RE resolves supported relocations against target BTF. Helpers, kfuncs, program types, attach targets, configuration and security policy remain separate constraints. A successful relocation does not prove a field has the same meaning or that an attach target exists.

**Engineering interpretation:** deploy an observer as a versioned, optional subsystem with explicit capability negotiation—not as a binary that assumes “BPF enabled” means every required feature exists.

## 3. Architecture and trust boundaries

    CI/build pipeline
      source + toolchain + immutable provenance
                 |
                 v
      signed artifact + compatibility manifest
                 |
                 v
      privileged supervisor / loader
      verify -> inspect BTF -> feature preflight
                 |
                 v
      BPF programs / maps / links
                 |
        bpffs pins (optional, versioned)
                 |
                 v
      narrow collector -> bounded parser -> exporter

| Component | Responsibility | Main risk |
|---|---|---|
| Build pipeline | compile, test, record provenance | compromised toolchain/artifact |
| Supervisor | verify, load, attach, upgrade, rollback | broad kernel privileges |
| BPF program | bounded in-kernel observation | verifier-safe but expensive logic |
| Collector | consume and validate records | malformed/stale data |
| Exporter | publish aggregates | credential/network exposure |
| bpffs | retain selected references | stale pins and ownership confusion |

Do not keep a single long-running root process merely because it is simpler. The loader needs authority to create/attach objects; a collector often needs only narrowly scoped read access. Export credentials should not be available to the BPF loader.

A signature authenticates an artifact under a trust policy; it does not prove correctness or suitability for a host. A compatibility manifest is a preflight hint, not a substitute for kernel-side verifier and attach checks.

## 4. CO-RE compatibility is a capability graph

Check each dimension independently:

1. **Kernel identity:** release, architecture, endianness and relevant configuration. Release equality is insufficient.
2. **BTF:** presence, readability and identity of /sys/kernel/btf/vmlinux; module BTF is separate.
3. **Relocations:** required types, fields, enum values and type-size relocations resolve.
4. **Program/attach contract:** tracepoint, raw tracepoint, fentry/fexit, kprobe, LSM and networking hooks have different contracts.
5. **Helpers/kfuncs:** availability and permitted program-type/context combinations.
6. **Policy:** capabilities, LSM, lockdown, unprivileged-BPF policy, namespaces and mount restrictions.
7. **Userspace ABI:** libbpf, bpftool, clang/LLVM, skeleton and collector schema versions.
8. **Resource budget:** map memory, verifier complexity, event rate, ring-buffer size and CPU cost.

CO-RE does not guarantee that a field exists everywhere, an internal function remains available, a kfunc is permitted, a tracepoint keeps identical semantics, module BTF is present, or security policy allows loading. It also cannot prove the observer is cheap enough.

Prefer tracepoints or documented subsystem interfaces when they expose the needed semantics. fentry/kfunc can be efficient and typed but can bind deployment to internal implementation details and BTF availability. Kprobes are flexible but more fragile and less semantically stable.

## 5. Load and attach call path

A typical libbpf deployment follows this conceptual sequence; exact internal ordering varies with libbpf version and object configuration.

1. Parse ELF, BTF/BTF.ext, maps, programs and relocation records.
2. Discover target BTF and resolve CO-RE relocations.
3. Configure map sizes, pinning and autoload policy.
4. Create/load BPF objects through the BPF syscall.
5. Kernel validates attributes, program type, instructions, references, helper/kfunc permissions and verifier state.
6. Create a link using the selected attach mechanism; retain the returned FD as an ownership handle.
7. Optionally pin maps/links under a versioned bpffs directory.
8. Start the collector and validate schema, freshness and loss.
9. Declare the generation active only after health criteria pass.

Relevant implementation areas:
- kernel/bpf/syscall.c — command dispatch and object operations.
- kernel/bpf/verifier.c — verifier state and helper/kfunc constraints.
- kernel/bpf/btf.c — BTF metadata.
- kernel/bpf/ringbuf.c — producer/consumer mechanics.
- kernel/trace/bpf_trace.c — tracing attachment paths.
- tools/lib/bpf/ — userspace loading and relocation.

Pinned sources:
- [BPF syscall, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/bpf/syscall.c)
- [Verifier, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/bpf/verifier.c)
- [BTF implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/bpf/btf.c)
- [Ring buffer, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/bpf/ringbuf.c)
- [libbpf source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/lib/bpf)
- [BPF documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/bpf)
- [BPF selftests, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/testing/selftests/bpf)

## 6. Compatibility manifest

Keep a machine-readable manifest beside each signed artifact. Example:

    artifact_id: io-observer-2026.12.09.2
    source_revision: <immutable-git-commit>
    build_image_digest: <immutable-image-digest>
    clang_llvm: <exact-version>
    libbpf: <exact-version>
    architecture: <target-arch>
    endianness: <little-or-big>
    minimum_kernel: <tested-minimum>
    tested_kernel_tags: [<exact-tags>]
    required_btf: true
    required_program_types: [tracepoint]
    required_attach_targets: [<event-names>]
    required_helpers: [<helper-names>]
    required_kfuncs: []
    map_schema_version: 3
    event_schema_version: 2
    signature_key_id: <key-id>

This is a policy input. At runtime inspect the actual host and attempt the required operation. Do not trust a release-string allowlist alone. Record the failing stage and errno; use a reduced mode only if that mode has been deliberately tested.

### Two viable deployment designs

| Design | Advantages | Costs |
|---|---|---|
| One artifact with runtime feature probing | fewer packages; graceful degradation | feature combinations and test matrix grow rapidly |
| Per-kernel-family artifacts | smaller runtime decision tree; reproducible validation | packaging burden; vendor backports defeat simple version grouping |

A practical compromise is one source/build pipeline, a small number of capability profiles and runtime verification of each required operation.

## 7. Transactional rollout state machine

    PREPARE -> PREFLIGHT -> LOAD -> ATTACH -> OBSERVE
       |          |         |       |        |
       +----------+---------+-------+--------+--> ABORT/CLEAN NEW
                                          |
                                      SWITCH ACTIVE
                                          |
                                        DRAIN OLD
                                          |
                                      RETIRE OLD

Rules:
- Keep the known-good generation attached until the candidate is loaded, attached and healthy.
- Never reuse a pinned map path for an incompatible schema.
- Map-in-map switching is not a transaction over all userspace readers.
- Retain old objects until readers drain.
- Rollback must be idempotent after partial failure.
- Collector restart must verify generation and schema before reading.
- Reconstruct desired state after reboot; bpffs persistence is not deployment reconciliation.

## 8. Security and least privilege

- Constrain the loader service; grant only the capabilities/access required by the target kernel policy.
- Separate artifact verification from exporter credentials.
- Give the collector read-only access to selected pinned objects where possible.
- Restrict bpffs visibility and writable paths. A path name is not proof of ownership.
- Apply LSM policy and audit BPF operations where supported.
- Do not export kernel pointers, raw DMA/physical addresses, secrets or unredacted identifiers.
- Bound map cardinality, ring allocation, record size, parsing work and exporter queues.
- Treat manifest and event data as untrusted input at every process boundary.

## 9. Health model: running is not healthy

Track active generation and artifact digest; last successful load/attach; collector heartbeat; event age and sequence progress; ring reserve failures; map update/capacity pressure; parse/schema failures; per-CPU imbalance; CPU hotplug changes; exporter queue depth/retries/drops; and observer CPU/memory cost.

A quiet device may legitimately produce no events. Measure control-plane heartbeat separately from event volume. Zero events is neither proof of a broken hook nor proof that hardware is idle.

## 10. Runnable labs (instructions only; no results claimed)

### Lab A — inspect host capabilities

    uname -a
    test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF readable" || echo "vmlinux BTF unavailable"
    bpftool version
    sudo bpftool feature probe kernel
    sudo bpftool btf show

Expected interpretation: uname identifies the running kernel but not feature compatibility. BTF may be absent/restricted; bpftool may be incompatible. Probe output is host-specific.

### Lab B — inspect BTF and generate a local header

    sudo bpftool btf dump file /sys/kernel/btf/vmlinux format raw | head -n 40
    sudo bpftool btf dump file /sys/kernel/btf/vmlinux format c > vmlinux-local.h

This tests file access and parsing, not whether a specific object's relocations resolve.

### Lab C — compile and inspect a CO-RE object

Requires clang/LLVM, libbpf headers and bpftool. Use the correct target architecture macro and generated vmlinux header.

    clang --version
    pkg-config --modversion libbpf
    clang -g -O2 -target bpf -D__TARGET_ARCH_x86 -I./vmlinux -I/usr/include -c observer.bpf.c -o observer.bpf.o
    llvm-objdump -h observer.bpf.o
    bpftool btf dump file observer.bpf.o format raw | head

Compilation proves neither verifier acceptance nor attach permission.

### Lab D — skeleton and controlled load test

    bpftool gen skeleton observer.bpf.o > observer.skel.h
    # Build the userspace loader against installed libbpf.
    # Use a disposable test host with required privileges.
    sudo ./observer-loader --preflight --manifest observer.manifest
    sudo ./observer-loader --load-test --no-export

The exercise loader should print host/BTF identity, required capability results, relocation/load/attach stage and machine-readable failure reason. This lesson does not provide a prebuilt loader.

### Lab E — capture a compatibility row

    uname -r
    sha256sum /sys/kernel/btf/vmlinux 2>/dev/null || true
    bpftool version
    sudo bpftool feature probe kernel

Add artifact digest, compiler/libbpf versions, config, architecture, attach result and verifier log. Never compare only release strings.

## 11. Failure-first debugging scenarios

**Relocation succeeds, attach fails.** Possible causes include program type mismatch, absent tracepoint, unsupported attach, LSM/lockdown or insufficient privilege. Preserve the exact stage and errno; do not label every failure “CO-RE.”

**New generation attaches, collector cannot decode records.** This is an event-schema mismatch. Version records, include length/version, reject unknown mandatory fields safely and keep the old generation until candidate collector compatibility is proven.

**Collector dies under high-rate DMA telemetry.** Ring buffer fills and events are lost. Count losses, keep IRQ/DMA/ALSA completion independent, restart the collector and report the gap. Never block device progress on userspace.

**Upgrade races reset or CPU hotplug.** Correlate with device-instance and reset-generation IDs; handle per-CPU state changes; serialize attach/cleanup. Never join pre-reset and post-reset events.

**Stale bpffs path has a different schema.** Do not reuse or unlink blindly. Inspect object identity, owner, schema and active generation. Cleanup only objects proven to belong to the retiring deployment.

## 12. Non-obvious engineering challenges

1. **Compatibility is a graph, not a version comparison.** Distros backport BTF/helper features; a newer kernel may still lack a required config or attach target. Runtime operations are authoritative.
2. **Atomic attach is not atomic rollout.** Link creation, map schema, collector readiness, exporter state and reader drain span different processes and objects. Define a service-level commit point.
3. **Observability has a failure budget.** BPF execution, map contention, ring pressure and exporter queues consume resources. Measure disabled, attached-idle and full-rate modes.
4. **Provenance and authorization differ.** A signed program may still be wrong or over-privileged on a host.
5. **Service restart is not kernel-object reset.** FDs, links and pins can outlive a process. Reconciliation must discover real references and avoid deleting another supervisor's objects.

## 13. Debugging matrix

| Symptom | First evidence | Likely class |
|---|---|---|
| BTF not found | sysfs path, config, permissions | host capability |
| CO-RE relocation error | libbpf log, target BTF | type/layout mismatch |
| verifier rejection | full verifier log, program type | unsafe state/helper/context |
| attach denied | errno, LSM/lockdown/capabilities | policy/attach contract |
| no events | link state, heartbeat, workload | attach or semantic mismatch |
| event loss rises | reserve failures, consumer lag | backpressure |
| duplicate records | active links/generations | rollout reconciliation |
| stale pins | object metadata/generation | lifecycle ownership |
| CPU spike | event frequency, map contention | observer overhead |

Use detailed libbpf logs on test hosts. Use tracefs/perf as independent corroboration, not as unquestioned truth.

## 14. Validation strategy

- **KUnit:** manifest parsing, capability policy, state transitions, schema compatibility and rollback helpers.
- **Integration/selftests:** load/attach/detach, pin/unpin, collector restart, duplicate supervisor and stale-object behavior on disposable VMs.
- **Fault injection:** load/attach failure, collector crash, exporter outage, partial pin, disk-full manifest write and interruption at every rollout stage.
- **Concurrency:** reset/remove and CPU hotplug during generation switch; lockdep/KASAN/KCSAN where appropriate.
- **Security:** denied capability, LSM denial, restricted bpffs, malformed records and oversized map settings.
- **Performance:** observer disabled, attached idle and full rate; report CPU, memory, loss, p50/p99 and throughput.
- **Compatibility:** at least one older supported LTS, one current LTS and intended mainline baseline per supported architecture.

No test is claimed to have run while preparing this lesson.

## 15. Exercises

**Beginner**
1. Distinguish BTF, BTF.ext and CO-RE relocation.
2. Run Lab A and create a capability report; mark unavailable fields unknown, not false.
3. Explain why uname alone cannot establish fentry compatibility.

**Intermediate**
1. Extend the manifest with map/event schema and attach requirements.
2. Specify loader/collector object permissions.
3. Model prepare, attach, health-check, switch, drain and rollback; inject failure after each transition.

**Advanced/staff**
1. Design CI that distinguishes compile, relocation, verifier, attach, runtime and performance compatibility.
2. Design a two-generation rollout while DSP reset and CPU hotplug can occur.
3. Threat-model signed artifacts, bpffs ownership, collector parser and exporter credentials.
4. Compare tracepoint, fentry and kprobe for PCIe/NVMe completion observation.
5. Define observer freshness/loss SLOs without making it a driver dependency.

## 16. SoC integration capstone

Choose one pipeline:
- **Audio:** SoundWire/DMIC DMA period -> controller IRQ -> ALSA period callback -> DSP mailbox/RPMsg -> userspace capture.
- **PCIe/NVMe:** MSI-X -> hardware queue completion -> blk-mq -> task wake -> userspace I/O.
- **Firmware IPC:** request sequence -> mailbox doorbell -> firmware response -> timeout/reset -> recovery.

Each record carries device-instance ID, request sequence and reset generation. Never export raw DMA/physical addresses or kernel pointers. Define a tested fallback when BPF is unavailable. The hardware driver remains correct when the observer is absent, denied, overloaded or crashed.

## 17. Source archaeology and references

- [BPF documentation at v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/bpf)
- [BPF selftests at v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/testing/selftests/bpf)
- [libbpf at v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/lib/bpf)
- [BPF syscall UAPI](https://github.com/torvalds/linux/blob/v7.4-rc6/include/uapi/linux/bpf.h)
- [BTF UAPI](https://github.com/torvalds/linux/blob/v7.4-rc6/include/uapi/linux/btf.h)
- [Verifier source](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/bpf/verifier.c)
- [libbpf API documentation](https://libbpf.readthedocs.io/)
- [CO-RE reference guide](https://nakryiko.com/posts/bpf-core-reference-guide/)

Source links describe pinned upstream implementation. The manifest and rollout state machine are engineering recommendations. Failure cases are hypothetical validation scenarios. No proprietary hardware behavior is inferred.

## 18. Completion checklist

- [ ] Capability manifest records kernel/BTF/toolchain/attach requirements.
- [ ] Loader and collector have separate privilege policies.
- [ ] Candidate generation is healthy before switch.
- [ ] Old generation remains available through drain.
- [ ] Rollback is idempotent after partial failure.
- [ ] Event schema and generation are validated.
- [ ] Loss, freshness, capacity and backpressure are visible.
- [ ] Reset, hotplug, crash and stale-pin tests are specified.
- [ ] Observer can be disabled without affecting driver correctness.
- [ ] Actual validation results are recorded without extrapolation.

**Next:** Lesson 83 — BPF tracing and programmable scheduling at subsystem boundaries: sched_ext contracts, BPF trampolines, iterator semantics, verifier/JIT portability and production-safe scheduler experiments.
