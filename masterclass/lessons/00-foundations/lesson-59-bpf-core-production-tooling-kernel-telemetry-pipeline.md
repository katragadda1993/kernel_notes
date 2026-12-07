# Lesson 59 — BPF CO-RE Production Tooling and Kernel Telemetry Pipeline

**Level:** Advanced / staff engineering  
**Duration:** 100–130 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 57–58 (verifier, BTF/CO-RE, tracing, maps, links and observer effect).

## 1. Learning objectives

By the end, you should be able to:

1. Build a reproducible libbpf application from a BPF ELF object and generated skeleton.
2. Separate compile-time CO-RE relocation from runtime helper, attach and semantic compatibility.
3. Design versioned event records and a userspace decoder that rejects unknown schemas safely.
4. Account for ring-buffer reservation failures, consumer lag, event ordering and shutdown.
5. Choose between a shared ring buffer, sharded/per-CPU buffers and aggregate maps using measured constraints.
6. Deploy with capability-aware privilege separation, staged attach, health checks, rollback and pinned-object policy.
7. Correlate IRQ/NAPI, scheduler, block, NVMe and ALSA/DSP events without inventing causality from timestamps alone.

## 2. Why production telemetry is a system, not a BPF program

A BPF object that loads once is not a production telemetry system. The deployable unit includes the BPF object, kernel ABI assumptions, libbpf/loader, map schema, event decoder, permissions, lifecycle controller, retention policy, health checks and rollback behavior.

A typical pipeline is:

`kernel hook → BPF filter/aggregate → map or event transport → userspace decoder → bounded queue → storage/export`

Every arrow can fail independently. A full ring buffer must not block a networking or audio hot path. A decoder upgrade must not reinterpret old records as a new structure. A loader crash must not leave an unintended attachment or pinned object behind.

**Documented motivation:** BPF ringbuf was designed to share memory across CPUs and preserve reservation order across CPUs, addressing limitations of per-CPU perf buffers for some workloads. The kernel documentation also explains why it is implemented as a map: reuse of map infrastructure, introspection and tooling, with map-in-map enabling alternative topologies. See the pinned [v7.4-rc6 ringbuf documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst).

## 3. Architecture and lifecycle

### 3.1 Build and load pipeline

`BPF C → clang/LLVM BPF ELF → bpftool gen skeleton → userspace loader → libbpf open → configure globals/maps → load/verifier → attach/link → consume → detach/destroy`

The generated skeleton provides object-specific `__open()`, `__load()`, `__attach()` and `__destroy()` operations. Open is the configuration phase: set read-only globals, map sizes and options before load. Load creates/loads maps and verifies programs. Attach creates kernel attachment links where supported. Destroy tears down links and object resources owned by the skeleton.

Pinned source:
- [libbpf overview, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/libbpf/libbpf_overview.rst)
- [bpftool skeleton generator, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/bpf/bpftool/Documentation/bpftool-gen.rst)
- [libbpf ring buffer implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/lib/bpf/ringbuf.c)

### 3.2 Explicit lifecycle state machine

Use an application state machine, not a pile of booleans:

`NEW → OPEN → CONFIGURED → LOADED → ATTACHED → HEALTHY → STOPPING → DETACHED → DESTROYED`

Every transition has an inverse/rollback path. If attach succeeds for two programs and the third fails, detach the first two before reporting failure. If a health gate fails, restore the previous known-good attachment and schema.

Kernel object references are not interchangeable:
- BPF program FD/reference;
- BPF link FD/reference;
- map FD/reference;
- bpffs pin;
- userspace ring/perf consumer;
- network-device attachment and device lifetime.

Closing one FD does not necessarily destroy an object if another FD, link or pin retains it. Pinning extends reachability; it does not guarantee schema compatibility or ownership by one daemon.

### 3.3 Event schema

Do not export native pointers, compiler bitfields or unversioned private structs. Define fixed-width fields, explicit units and a version:

```c
struct telemetry_event_v1 {
    __u16 version;
    __u16 type;
    __u32 size;
    __u64 timestamp_ns; /* documented clock domain */
    __u32 cpu;
    __u32 pid;
    __u64 object_id;     /* opaque stable correlation ID */
    __u64 value;
};
_Static_assert(sizeof(struct telemetry_event_v1) == 40,
               "event ABI changed");
```

The exact size assertion is part of the lab and should be compiled with the chosen BPF/userspace toolchain. The timestamp clock domain must be specified; do not compare timestamps from unrelated clocks without conversion. Avoid kernel addresses and sensitive payloads. If a schema changes, add a version or a new event type; do not silently reinterpret v1.

Decoder rules:
1. Check minimum header length before reading any field.
2. Validate version, type and declared size against actual record length.
3. Reject unknown mandatory versions; safely skip unknown optional event types.
4. Never cast arbitrary bytes and assume alignment/layout without validation.
5. Bound allocations and queues; malformed events must not trigger unbounded memory growth.

## 4. Transport and topology choices

| Design | Strength | Cost / risk | Good fit |
|---|---|---|---|
| Shared BPF ringbuf | Cross-CPU reservation ordering; one consumer topology | Shared reservation contention; head-of-line delay if an earlier reservation is slow | Correlated low/medium-rate events |
| Perf-event array | Per-CPU locality and independent consumers | Cross-CPU global ordering is not naturally preserved; per-CPU capacity/handling | CPU-local samples |
| Sharded ringbufs | Reduce contention while preserving ordering within a shard | Routing, merge semantics and more FDs/maps | High-rate partitioned workloads |
| Per-CPU counters/histograms | Bounded event volume and low hot-path cost | No per-event timeline; userspace snapshots are not globally atomic | Always-on production health |

A single shared ringbuf is not automatically the highest-throughput choice. Sharding can reduce producer contention but weakens global ordering. Per-CPU aggregates reduce event traffic but cannot reconstruct a precise cross-CPU causal timeline.

Ringbuf reservation is non-blocking: if capacity is unavailable, reservation fails. Increment an explicit loss counter on failure. A slow userspace consumer must never be allowed to stall the kernel producer.

### 4.1 Loss accounting

Track at least:
- attempted records;
- successfully reserved/submitted records;
- reservation failures;
- userspace decoded records;
- userspace queue drops;
- export/storage drops;
- decoder/schema rejects.

These counters are not interchangeable. If the producer attempted 1,000 events, submitted 980, userspace decoded 970 and exporter persisted 950, report each stage. Do not label the difference as a single “kernel lost” metric.

Avoid a globally contended atomic increment on every packet. Prefer per-CPU counters and periodically aggregate, or sample high-rate events. State that snapshots may be time-skewed.

## 5. Source/API walkthrough

### 5.1 Skeleton setup (illustrative libbpf pattern)

```c
struct monitor_bpf *skel = NULL;
int err = 0;

skel = monitor_bpf__open();
if (!skel)
    return -errno;

/* Configure read-only globals and map sizing before load. */
skel->rodata->target_tgid = target_tgid;

err = monitor_bpf__load(skel);
if (err)
    goto out;

/* Prefer explicit attach when staged activation is required. */
skel->links.observe = bpf_program__attach(
    skel->progs.observe);
if (!skel->links.observe) {
    err = -errno;
    goto out;
}

/* Health gate and event consumer run here. */
out:
monitor_bpf__destroy(skel);
return err;
```

This is a lifecycle sketch, not a complete production daemon. Generated skeleton member names depend on the input object. In production, distinguish libbpf error pointers from NULL where the API returns ERR_PTR-style values; use the exact API contract and `libbpf_get_error()` for link-returning APIs. Ensure cleanup handles partial initialization.

### 5.2 Ring-buffer producer

```c
struct telemetry_event_v1 *e;

e = bpf_ringbuf_reserve(&events, sizeof(*e), 0);
if (!e) {
    __sync_fetch_and_add(&lost_reserve, 1);
    return 0;
}

e->version = 1;
e->type = EVENT_IRQ;
e->size = sizeof(*e);
e->timestamp_ns = bpf_ktime_get_ns();
e->cpu = bpf_get_smp_processor_id();
e->pid = bpf_get_current_pid_tgid() >> 32;
e->object_id = request_id;
e->value = latency_ns;
bpf_ringbuf_submit(e, 0);
```

The example assumes the chosen program type permits these helpers and that all values are valid in its context. A real program must initialize every exported field and must not expose untrusted pointers. A reserve failure is a normal pressure path, not an excuse to spin or retry indefinitely.

### 5.3 Userspace consumer

Use libbpf's ring-buffer manager rather than reimplementing mmap/index memory ordering unless there is a compelling, reviewed reason. The callback validates the record header and size before decoding. Callback work should be bounded: copy a compact record into a bounded userspace queue, update counters, and return. Do not perform slow disk/network I/O in the callback.

Pinned implementation: [tools/lib/bpf/ringbuf.c at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/lib/bpf/ringbuf.c).

## 6. Security and deployment

- Run the loader with only the capabilities and BPF token/LSM permissions required by the target kernel and deployment policy. Do not assume CAP_BPF alone is sufficient for every attach type or kernel configuration.
- Separate privileged load/attach from an unprivileged event consumer where the object and FD handoff model permits it.
- Restrict bpffs mount/pin paths and ownership; pin names are not authentication.
- Apply verifier, program-type, helper, attach-type and map limits. Bound ring sizes, map cardinality and userspace queues.
- Avoid collecting payloads, credentials, kernel pointers or personal data unless strictly required and authorized.
- Treat BPF object, kernel BTF, libbpf, clang/LLVM and event schema versions as a compatibility tuple.
- Stage updates: load new object → validate → attach/canary → health gate → switch traffic/consumers → detach old link → retire old maps only after all users release them.
- Rollback must restore the old program and compatible map schema. A new daemon must not blindly reuse a pinned map created by a different schema version.

## 7. Failure-first engineering scenarios

### Scenario A — consumer stalls during a network burst
**Observed symptom:** reservation failures rise and events disappear.

Investigate producer rate, event size, ring capacity, consumer scheduling/CPU affinity, callback duration, downstream queue depth and exporter stalls. Increase capacity only after measuring retained memory and worst-case burst duration. Sampling or per-CPU aggregates may be better than a larger shared ring.

### Scenario B — daemon crashes after attach but before writing its state file
**Risk:** an attachment or pin survives, and a restart creates duplicate programs.

Use kernel link/object discovery and stable ownership metadata; reconcile actual kernel state at startup. Never rely solely on a PID file. Define whether pins are intentionally persistent and who owns cleanup.

### Scenario C — upgrade changes event layout
**Risk:** old consumer decodes new producer records incorrectly.

Use versioned headers, compatibility tests and staged dual-reader/dual-writer migration if needed. Reject unknown mandatory versions. Do not silently cast.

### Scenario D — tracing causes DMIC/DSP XRUN
Measure no instrumentation, tracepoint-only, fentry and kprobe configurations. Compare IRQ-to-thread wake latency, period deadline misses, event rate, CPU/cache pressure and ring loss. If instrumentation changes the result, reduce event detail or use sampled/per-CPU aggregation. Never infer a silicon interconnect bottleneck solely from correlated timestamps.

### Scenario E — device removal races with telemetry link teardown
A BPF link does not quiesce NIC DMA. Coordinate netdevice detach, NAPI/IRQ and page_pool lifetime with the driver; separately drain userspace consumers and close maps/links. Do not free DMA memory because a telemetry program was detached.

## 8. Observability and validation plan

Capture:
- kernel release, config, BTF identity, architecture;
- clang/LLVM, bpftool and libbpf versions;
- object build ID/hash and schema version;
- attach type, target hook and link identity;
- event attempted/submitted/decoded/exported/drop counters;
- ring occupancy/consumer lag where observable;
- CPU, event rate, record size, p50/p99 callback delay and exporter backlog.

Validation matrix:
1. BPF selftests and verifier logs for the exact target kernel.
2. Ringbuf exhaustion and deliberately stalled consumer.
3. Malformed/unknown event versions and fuzzed decoder input.
4. Loader failure at every lifecycle transition; confirm cleanup/rollback.
5. Daemon crash/restart, duplicate attach and pin reconciliation.
6. Attach/detach stress under networking and device reset.
7. KASAN/KCSAN/lockdep and memory/resource leak checks where applicable.
8. No-probe vs tracepoint vs fentry vs kprobe A/B for observer effect.
9. Audio capture and DSP/NVMe/network concurrency on controlled hardware.

No tests are claimed as run in this lesson authoring.

## 9. Runnable lab — inspect and build a CO-RE skeleton

This lab requires a development host with clang/LLVM BPF target, bpftool, libbpf development headers, pkg-config and kernel BTF. It builds an upstream sample; it does not attach a program or change host networking.

```bash
git clone --depth 1 --branch v7.4-rc6 \
  https://github.com/torvalds/linux.git linux-v7.4-rc6
cd linux-v7.4-rc6

test -r /sys/kernel/btf/vmlinux
clang --version
bpftool version
pkg-config --modversion libbpf

make -C tools/bpf/bpftool
make -C samples/bpf
```

Expected observations (environment-dependent):
- The BTF test succeeds only when the running kernel exposes `/sys/kernel/btf/vmlinux`.
- Tool versions print their installed versions.
- Build output ends successfully only if all required dependencies and configuration are present; otherwise record the exact missing dependency/configuration.
- No program is attached by these commands.

Inspect the ringbuf and skeleton APIs:

```bash
less Documentation/bpf/ringbuf.rst
less Documentation/bpf/libbpf/libbpf_overview.rst
less tools/bpf/bpftool/Documentation/bpftool-gen.rst
```

Generate a skeleton for a previously built BPF ELF object:

```bash
bpftool gen skeleton path/to/program.bpf.o \
  name monitor > monitor.skel.h
```

Expected: a C header with object-specific open/load/attach/destroy helpers and map/program fields. The object must contain valid BPF ELF/BTF metadata.

## 10. Exercises

**Beginner**
1. Explain open versus load versus attach and identify which stage invokes verification.
2. Add a version/size header to a userspace event parser and reject truncated records.
3. Explain why ringbuf reserve failure must be counted rather than retried in a loop.

**Intermediate**
1. Implement per-CPU attempted/submitted/lost counters and userspace aggregation.
2. Add an event schema v2 with a decoder that continues to accept v1.
3. Implement loader cleanup for failures after open, load, first attach and second attach.

**Advanced / staff**
1. Design a canary rollout with two program links and versioned maps; prove rollback under daemon crash.
2. Compare shared ringbuf, sharded ringbuf and per-CPU perf buffers under a cross-CPU correlated workload. Define ordering semantics and metrics before benchmarking.
3. Design a telemetry budget for DMIC period deadlines while NVMe/TCP traffic saturates the NIC. Include event sampling, ring capacity, CPU affinity and observer-effect controls.
4. Review a reset/remove race and demonstrate why link detach is not a DMA-quiescence primitive.

## 11. Documented facts, source behavior and interpretation

- **Documented fact:** kernel ringbuf documentation motivates shared memory efficiency and cross-CPU event ordering, while acknowledging non-blocking reservation failure.
- **Observed source behavior:** libbpf's ring-buffer manager maps producer/consumer regions, validates map type and dispatches samples through callbacks; see the pinned implementation above.
- **Engineering interpretation:** use event transport for bounded, high-value records and maps for always-on aggregates; choose topology from workload measurements.
- **Hypothetical design:** the staged canary/rollback controller described here is an application architecture, not a new kernel API.

## 12. References

- [Linux v7.4-rc6 BPF ring buffer documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst)
- [Linux v7.4-rc6 libbpf overview](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/libbpf/libbpf_overview.rst)
- [Linux v7.4-rc6 bpftool skeleton documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/bpf/bpftool/Documentation/bpftool-gen.rst)
- [Linux v7.4-rc6 libbpf ringbuf implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/lib/bpf/ringbuf.c)
- [BPF selftests at v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [BPF documentation at v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf)

**Validation status:** documentation and commands authored; no build, BPF load, attach, selftest, benchmark or hardware validation executed.
