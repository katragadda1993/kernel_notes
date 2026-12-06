# Lesson 36 — eBPF Architecture: Verifier, BTF, CO-RE, Maps, Tracing and Safe Observability

**Teaching baseline:** Linux v7.4-rc5 for source reading; verify feature availability against the target kernel/configuration.  
**Level:** Intermediate → Advanced → Staff engineering  
**Suggested duration:** 60 minutes  
**Previous:** Lesson 35 — Linux security architecture  
**Next:** Lesson 37 — eBPF networking/XDP and sched_ext engineering

## 1. Learning objectives

By the end, you should be able to:
- Explain the eBPF execution model and distinguish BPF program types, attach types and helpers.
- Describe verifier state tracking, pointer types, bounds, lifetime and control-flow constraints.
- Explain maps, map-in-map, per-CPU maps, ring buffers and their concurrency semantics.
- Understand BTF, BTF.ext, CO-RE relocations, vmlinux BTF and generated skeletons.
- Trace a libbpf CO-RE application from ELF object through load, verification, attach and event consumption.
- Choose tracepoints, fentry/fexit, kprobes, perf events or static instrumentation for a task.
- Design safe observability for DMA, IRQ, audio, PCIe, firmware IPC and runtime-PM paths without changing correctness.
- Diagnose verifier rejection, missing BTF, attach failure, event loss and probe lifetime races.
- Compare eBPF with kernel modules, tracepoints and static counters using measurable trade-offs.

## 2. Why eBPF exists

Classic packet filtering provided a constrained programmable filter. Linux extended the BPF virtual machine into a general in-kernel execution environment with multiple program types, helpers, maps and attachment mechanisms. The goal is programmable behavior and observability without requiring a bespoke kernel module for every use case.

The key architectural bargain is **constrained execution in exchange for safer dynamic extensibility**. The verifier reasons about possible program paths and memory accesses before a program is admitted. It does not prove that the program expresses the operator's intended policy, that a helper is semantically appropriate, or that the observed event stream is complete.

Use eBPF for bounded observation, aggregation, policy hooks and supported extension points. Do not assume it can replace every kernel subsystem API or that every program type is available on every distribution kernel.

Historical/source reading:
- Classic BPF and socket filtering evolved into eBPF; inspect the commit history of the BPF subsystem rather than attributing the transition to one event.
- The verifier and helper model evolved incrementally to support new program types and safe access patterns.
- CO-RE addresses kernel type-layout variation by relocating BTF-described accesses at load time; it does not make arbitrary kernel internals a stable ABI.
- Distinguish documented design goals from interpretation: portability and low-overhead instrumentation are goals, while actual overhead and compatibility must be measured on the target kernel.

## 3. Execution architecture

```mermaid
flowchart TD
  S[User source C / Rust tooling] --> C[Clang BPF target + ELF]
  C --> O[.o: BPF instructions, maps, BTF, relocations]
  O --> L[libbpf loader]
  L --> R[CO-RE relocation using target BTF]
  R --> V[ bpf() load: verifier + JIT/interpreter ]
  V --> A[Attach: tracepoint / fentry / kprobe / XDP / LSM]
  A --> K[Kernel event or packet path]
  K --> M[Maps / ring buffer / perf buffer]
  M --> U[Userspace consumer and analysis]
```

These are logical stages; details differ by loader, program type and attach mechanism. The BPF syscall is the userspace control plane for creating/loading objects and maps. Once attached, execution occurs at the selected kernel hook.

Program type constrains context and allowed helpers. A tracepoint program receives a tracepoint-specific context; XDP receives an xdp_buff-like packet context; a BPF LSM program runs at an LSM hook. Never cast one context as another.

## 4. Verifier: what it proves and what it does not

The verifier performs control-flow and abstract-state analysis. Among other things, it tracks:
- register types and pointer provenance;
- scalar ranges and known bits;
- stack initialization and access bounds;
- packet/data bounds for networking contexts;
- reference-acquired objects and release obligations for supported kfuncs;
- helper/kfunc argument constraints;
- control-flow termination and complexity limits.

A pointer is not merely an integer. A map-value pointer, context pointer, packet pointer, stack pointer and nullable reference have different permitted operations. A successful null check may refine a nullable pointer; arithmetic can lose or narrow provenance.

**Verifier acceptance is not a proof of business correctness.** It cannot establish that a driver counter increments exactly once per DMA completion, that an event stream is lossless, or that a policy is appropriate for the deployment.

Common rejection causes:
1. unbounded or verifier-unprovable loop;
2. out-of-bounds stack or packet access;
3. uninitialized stack bytes passed to helper;
4. invalid pointer arithmetic or wrong context access;
5. reference leak or double release;
6. helper unavailable for the selected program type;
7. incompatible attach target or kfunc availability.

Read verifier logs. Reduce the program to a minimal reproducer, preserve the rejected instruction/state details, and check target kernel, config, BTF and libbpf versions before changing code.

## 5. Maps and data transport

Common map choices:
- **HASH/ARRAY:** keyed state or fixed-index counters; concurrency requires deliberate update semantics.
- **PERCPU_HASH/PERCPU_ARRAY:** reduce cross-CPU contention for per-CPU state, but userspace must aggregate values and account for CPU hotplug/possible-CPU sizing.
- **LRU variants:** bounded approximate caches; eviction is part of semantics, not an exceptional surprise.
- **RINGBUF:** shared event transport with reservation/submit/discard protocol; consumers must handle backpressure and lost/overwritten operational assumptions.
- **PERF_EVENT_ARRAY:** per-CPU perf event transport; useful where perf-buffer tooling and per-CPU delivery fit.
- **PROG_ARRAY:** tail-call dispatch; obey tail-call limits and design a fallback path.
- **MAP_IN_MAP:** select map instances dynamically; lifetime and replacement semantics matter.

Atomic increments, spin locks in maps and per-CPU maps solve different problems. Per-CPU state is often cheaper but is not a globally atomic total. A ring buffer transports records; it is not a durable queue. If userspace stalls, producers may fail to reserve space. Count dropped events and expose loss explicitly.

For a driver trace event, emit a compact record containing a stable device identifier, operation, queue/channel, timestamp, sequence/generation and result. Avoid raw pointers, sensitive payloads and unbounded strings.

## 6. BTF and CO-RE

BTF describes types and selected metadata. The running kernel may expose `/sys/kernel/btf/vmlinux`; modules may expose their own BTF when built with support. BTF is used by tools for type-aware introspection and by CO-RE relocation.

CO-RE workflow:
1. Compile against a BTF-described type universe (often generated `vmlinux.h`).
2. Compiler emits BTF and relocation metadata in the ELF object.
3. Loader reads target kernel BTF.
4. libbpf resolves field/type relocations against target BTF.
5. Loader submits relocated program for verifier validation.

CO-RE does **not** promise:
- internal kernel fields never change;
- a field always exists on every target;
- semantics are stable because layout is discoverable;
- helper, kfunc, program type or attach target exists;
- a program can ignore verifier differences.

Use feature probing and graceful fallback. For a missing optional field, use CO-RE existence checks where appropriate. Prefer stable tracepoints or subsystem APIs over deep internal field dependencies when they answer the question.

## 7. Attach mechanisms and observability choices

| Mechanism | Strength | Main caution |
|---|---|---|
| Tracepoint | Named event contract and structured fields | Event schema/config availability varies; event frequency can be high |
| fentry/fexit | Low-overhead function entry/exit when BTF/trampoline support exists | Internal function and signature can change |
| kprobe/kretprobe | Flexible dynamic instrumentation | Symbol availability, blacklist, recursion and overhead |
| perf event | Hardware/software counters and sampling | PMU support, multiplexing and sampling bias |
| XDP | Early packet processing | Driver mode, offload and packet-context semantics differ |
| BPF LSM | Programmable security hook | Policy composition, privilege and audit complexity |
| Raw tracepoint | Less wrapper overhead | More direct coupling to internal tracepoint context |

Selection rule: choose the most stable hook that gives enough evidence. A tracepoint may be preferable to fentry even if fentry is faster, because a named event is a more intentional observation interface. A kprobe is a last-mile diagnostic tool, not automatically a maintainable production contract.

## 8. Call path: libbpf CO-RE application

A typical libbpf application:
1. Opens the ELF object (`bpf_object__open_file` or generated skeleton open).
2. Configures object/map parameters before load.
3. Loads programs and maps (`bpf_object__load` / skeleton load), invoking the BPF syscall and verifier.
4. Attaches selected programs (`bpf_program__attach` or typed attach helpers).
5. Polls/consumes ring buffer or perf buffer.
6. Detaches links and destroys the object during orderly shutdown.

Generated skeletons simplify object lifetime but do not eliminate it. The application must handle partial open/load/attach failures and destroy links before releasing state they reference.

Pinned source map (Linux v7.4-rc5):
- [kernel/bpf/syscall.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/bpf/syscall.c)
- [kernel/bpf/verifier.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/bpf/verifier.c)
- [kernel/bpf/core.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/bpf/core.c)
- [kernel/bpf/btf.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/bpf/btf.c)
- [kernel/trace/bpf_trace.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/trace/bpf_trace.c)
- [tools/lib/bpf](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/lib/bpf)
- [BPF verifier documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/verifier.rst)
- [BTF documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/btf.rst)
- [libbpf overview](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/libbpf/libbpf_overview.rst)

## 9. Driver/SoC examples

### DMA completion latency

Trace submit and completion events with a monotonically increasing request ID and generation. Do not correlate by a recycled descriptor pointer alone. Record timestamps at stable tracepoints or carefully selected fentry hooks; account for clock source and CPU migration. A timeout/reset can invalidate a generation while late completion arrives.

### Audio pipeline

Instrument ALSA period elapsed, DMA completion, DSP IPC request/response and XRUN events. Compare period cadence and end-to-end latency. Avoid emitting PCM payloads. A high-rate trace can itself perturb timing; aggregate histograms in per-CPU maps and sample detailed records only on anomalies.

### PCIe recovery

Correlate AER, reset, driver state transition, queue stop/start and DMA map lifetime. BPF observes events; it must not become the authority that decides DMA is idle. Use the driver's actual synchronization and hardware status for teardown.

### Firmware IPC

Track command IDs, sequence numbers, firmware epoch and completion status. A firmware restart changes epoch; stale responses must not be attributed to a new request. Redact command payloads if they contain keys or user data.

## 10. Out-of-the-box engineering challenges

1. **Observability changes the bug:** a ring-buffer event on every IRQ increases cache traffic and delays the path. Compare always-on counters, sampled events and anomaly-triggered detail; measure overhead with and without instrumentation.
2. **Late completion after reset:** a reused queue ID causes old and new events to look identical. Add generation/epoch correlation and prove the event source reports the right lifecycle boundary.
3. **CO-RE loads but semantics drift:** a field still exists but its meaning changed. Prefer tracepoint contracts or explicit kernel-version/feature checks; add semantic tests, not just relocation success.
4. **Userspace consumer stalls:** ring-buffer reservation fails and the most interesting failure is lost. Maintain per-CPU lost-event counters and a low-volume aggregate fallback.
5. **Probe removal races with application shutdown:** detach links, stop consumers, drain callbacks and release map/object references in a defined order. Do not free userspace state while callbacks can still reference it.

These are design exercises, not claims about a particular upstream bug.

## 11. Runnable lab: environment and a safe tracepoint probe

First inspect prerequisites:
```sh
uname -r
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF available" || echo "no vmlinux BTF"
clang --version
bpftool version
pkg-config --modversion libbpf
mount | grep -E 'tracefs|/sys/kernel/tracing'
```

A minimal CO-RE lab can use libbpf-bootstrap or the kernel selftests samples. Pin the source tree/tool versions and do not assume the distro ships matching headers.

Example exploration:
```sh
sudo bpftool feature probe
sudo bpftool btf dump file /sys/kernel/btf/vmlinux format c | head
sudo bpftool prog show
sudo bpftool link show
```

For a tracepoint experiment, select an existing event from:
```sh
sudo cat /sys/kernel/tracing/available_events | head
```
Then use a libbpf CO-RE skeleton targeting that event. Record verifier log, attach result, event count, lost-event count and detach result. Do not attach an arbitrary sample to production systems without understanding privilege and impact.

Expected outcome is environment-dependent: the BTF file, tracefs mount, clang BPF backend, libbpf and kernel config may be absent. No universal successful output is promised.

## 12. Debugging matrix

| Symptom | Likely area | Next action |
|---|---|---|
| `BTF is not supported` | Kernel config/build lacks required BTF | Inspect config and `/sys/kernel/btf` |
| CO-RE relocation failure | Target type/field differs or missing BTF | Inspect object relocations and target BTF |
| Verifier rejects program | Pointer/range/lifetime/helper state | Read full verifier log and minimize |
| Attach returns EINVAL/ENOENT | Hook, BTF ID, program type or kernel feature | Feature probe and inspect target |
| No events | Wrong attach, event disabled, permissions or path not exercised | Verify link, tracepoint enablement and workload |
| Events disappear under load | Ring/perf buffer pressure | Count reserve failures/loss and reduce event size/rate |
| High latency only with BPF | Instrumentation overhead | A/B measure; reduce frequency and payload |
| Program remains attached | Link/object lifecycle leak or pinned link | Enumerate links/pins and clean up deliberately |

## 13. Concurrency, lifetime and security

- Map lookup pointers have specific lifetime rules; do not retain a value pointer beyond the permitted critical section.
- Per-CPU maps avoid some cross-CPU contention but userspace aggregation and CPU topology still matter.
- BPF spin locks have strict helper/context restrictions; never assume arbitrary sleeping is possible.
- Ring-buffer reservation must be paired with submit or discard.
- Link pinning extends attachment lifetime; it also creates an administrative cleanup and ownership obligation.
- BPF object/map/program FDs and pinned objects have distinct references.
- Verifier acceptance does not prevent information leaks through emitted data.
- Restrict BPF loading/attachment privileges and protect bpffs pins and map FDs.
- Treat kernel pointers, credentials, firmware payloads and audio samples as sensitive.

## 14. Source archaeology and design trade-offs

Compare:
- tracepoint vs fentry: stability/contract vs flexibility/overhead;
- per-CPU map vs shared map + atomic: contention vs memory/aggregation complexity;
- ring buffer vs perf buffer: transport model and consumer tooling;
- eBPF vs module: verifier-constrained dynamic code vs full kernel API/power with larger safety burden;
- CO-RE vs version-specific builds: relocatable type access vs explicit target build matrix.

Inspect the pinned source and commit history for the exact behavior. A GitHub file view is not a substitute for git blame; this lesson does not claim local git blame was run. Separate source-observed behavior from inferred rationale.

## 15. Exercises

**Beginner**
1. Explain the difference between BPF program type and attach type.
2. Explain why verifier acceptance is not semantic correctness.
3. Compare HASH, PERCPU_ARRAY and RINGBUF.

**Intermediate**
4. Draw the ELF → libbpf → CO-RE → verifier → attach path.
5. Design a low-overhead DMA completion latency histogram.
6. Explain why a CO-RE relocation can succeed while application semantics are wrong.

**Advanced / Staff**
7. Design reset-safe correlation for queue completions using generation IDs.
8. Propose a strategy to detect and quantify dropped ring-buffer events without creating a feedback storm.
9. Compare tracepoint, fentry and kprobe for a high-rate ALSA period event.
10. Define security/lifetime rules for a pinned BPF link used by a privileged observability daemon.

## 16. Knowledge check — answer checkpoints

1. **Does eBPF run without overhead?** No; execution, map access and event transport cost CPU/cache resources. Measure.
2. **Does CO-RE make kernel internals stable ABI?** No; it relocates type accesses and still requires semantic compatibility.
3. **Does a ring buffer guarantee delivery?** No; reservation can fail and userspace can lag. Track loss.
4. **Can BPF decide that DMA is quiesced?** It can observe evidence, but hardware/driver synchronization must establish the guarantee.
5. **Is a kprobe always the best hook?** No; prefer stable tracepoints or supported typed hooks where they meet the need.
6. **Does verifier acceptance prove policy is secure?** No; it proves constrained execution properties, not policy intent or emitted-data confidentiality.

## References

- [Linux v7.4-rc5 BPF documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/bpf)
- [Linux v7.4-rc5 BPF selftests](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/testing/selftests/bpf)
- [Linux v7.4-rc5 libbpf](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/lib/bpf)
- [BPF Design Q&A](https://docs.kernel.org/bpf/bpf_design_QA.html)
- [BPF verifier](https://docs.kernel.org/bpf/verifier.html)
- [BTF](https://docs.kernel.org/bpf/btf.html)
- [libbpf overview](https://docs.kernel.org/bpf/libbpf/libbpf_overview.html)
