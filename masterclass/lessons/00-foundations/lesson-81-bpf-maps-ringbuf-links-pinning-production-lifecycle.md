# Lesson 81 — BPF Maps, Ring Buffers, Links, Pinning and Production Lifecycle

**Level:** Advanced / staff engineering  
**Suggested duration:** 150–180 minutes  
**Source baseline:** Linux v7.4-rc6, commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). Treat all implementation details as version-pinned; verify against the deployed kernel and libbpf version.

## 1. Learning objectives

By the end, you should be able to:

1. Choose a BPF map from its concurrency, lifetime, lookup and memory requirements rather than familiarity.
2. Explain map FD references, bpffs pinning, map-in-map replacement and object ownership.
3. Compare shared ring buffer, per-CPU perf buffer and map aggregation under load.
4. Explain BPF link ownership and why a pinned link is a deployment decision, not merely a convenience.
5. Design upgrade, rollback, crash recovery and cleanup without orphaning programs or breaking a running driver.
6. Build a bounded observer for DMA/IRQ/ALSA/DSP or PCIe completion paths, with generation-aware correlation and explicit loss accounting.
7. Validate lifecycle behavior independently from verifier acceptance and functional correctness.

## 2. Why this matters: from a verified program to an operable service

Lesson 80 established that verifier acceptance is a safety proof within a modeled execution contract. Production reliability adds another dimension: **who owns the map, program and attachment after the loader exits?**

A useful separation is:

- **Kernel object lifetime:** reference-counted kernel objects such as maps, programs and links.
- **Userspace process lifetime:** file descriptors and libbpf object handles.
- **bpffs lifetime:** persistent references created by pinning filesystem objects.
- **Service lifecycle:** deploy, health-check, upgrade, rollback, restart and garbage collection.
- **Device lifecycle:** reset, hot-unplug, module unload, runtime suspend and firmware restart.

These lifetimes overlap but are not identical. Exiting a loader does not necessarily remove a pinned map or link. Conversely, a process retaining an FD does not make an internal kernel function or event schema a stable ABI.

### Documented history and motivation

BPF maps began as typed kernel objects shared between BPF programs and userspace. Different map types encode different synchronization, keying and access patterns. The perf event array provided per-CPU event delivery; the BPF ring buffer later offered a shared multi-producer transport with a common ordering domain and more efficient memory use for many workloads. BPF links moved attachment lifetime toward an explicit kernel object represented by an FD, rather than relying only on legacy attach/detach handles.

These are distinct design steps, not interchangeable APIs. The relevant documentation and source links below are pinned to v7.4-rc6.

## 3. Architecture and ownership model

```text
                  privileged supervisor
             deploy / health / upgrade / rollback
                         |
                 libbpf object loader
                   |            |
              program FDs    map FDs
                   |            |
              BPF link FD    bpffs pin
                   |            |
              attach point   shared map state
                   |
        tracepoint / fentry / other hook
                   |
              BPF program
             /           \
       map aggregation   event output
          |                |
     map lookup       ring/perf consumer
          |                |
       userspace collector / exporter
```

Ownership should be written down explicitly:

| Object | Temporary reference | Persistent reference | Typical cleanup |
|---|---|---|---|
| Program | program FD / libbpf object | pin or live link reference | close/unpin after detach policy |
| Map | map FD | pin, program reference, other kernel refs | close/unpin when no longer needed |
| Link | link FD | pinned link | close/unpin; target lifecycle may also affect validity |
| bpffs pin | path in bpffs | filesystem reference | explicit unlink after checking consumers |
| Collector | process/service | service manager | graceful stop, drain, then release FDs |

A map may remain alive after the creating process exits if another reference remains. A pin is a reference, not a serialized backup. bpffs contents normally do not survive reboot unless the filesystem is mounted and managed persistently; do not confuse object persistence across process exit with persistence across reboot.

## 4. Map selection: data structure is an architecture decision

| Map family | Useful properties | Costs / hazards | Typical use |
|---|---|---|---|
| HASH | flexible keys, shared lookup/update | contention, memory growth, eviction policy must be explicit | bounded request state |
| PERCPU_HASH / PERCPU_ARRAY | reduce cross-CPU write contention | memory scales with possible CPUs; userspace merges values | hot counters/histograms |
| ARRAY | fixed index, predictable lookup | fixed cardinality; initialization and bounds discipline | counters/config slots |
| LRU_HASH | automatic pressure relief | eviction can destroy correlation state unexpectedly | best-effort caches, not correctness state |
| RINGBUF | shared event stream, variable records | consumer lag and reservation failures | selected forensic events |
| PERF_EVENT_ARRAY | per-CPU perf transport | per-CPU buffers and merge/ordering work | legacy/per-CPU sampling/event paths |
| PROG_ARRAY | tail-call dispatch | program-type/slot limits and update semantics | modular BPF dispatch |
| ARRAY_OF_MAPS / HASH_OF_MAPS | replace inner maps through outer map | schema/compatibility and reference complexity | staged map generation swap |

**Do not choose LRU maps for state required to prove exactly-once completion.** An eviction is not a completion, cancellation or timeout. If losing an entry can cause a stale request to be accepted, the map is not the authority for correctness.

### Shared versus per-CPU aggregation

A shared hash can be straightforward and compact, but hot keys create cacheline contention. Per-CPU maps move the cost to memory and aggregation. For a histogram with (N) buckets and (C) possible CPUs, a per-CPU 64-bit array requires approximately (8NC) bytes before allocator and map overhead.

Example: 64 buckets × 256 possible CPUs × 8 bytes = 128 KiB raw counter payload. A hash with many dynamic keys may consume substantially more. Measure actual memory accounting; do not infer it from payload size alone.

Use per-CPU aggregation when updates are frequent and merge latency is acceptable. Use shared state when cross-CPU coordination or immediate global visibility matters and measured contention is acceptable.

## 5. Ring buffer versus perf buffer

### BPF ring buffer

A typical producer sequence is:

1. Reserve a record with `bpf_ringbuf_reserve()`.
2. If reservation returns NULL, increment a bounded loss counter or another independently observable failure counter.
3. Fill the record completely.
4. Publish with `bpf_ringbuf_submit()`, or abandon it with `bpf_ringbuf_discard()`.

Do not retain a reserved record pointer beyond its valid reservation lifetime. Every control-flow path must submit or discard a successful reservation.

The userspace consumer created with libbpf's ring-buffer API polls the map and invokes a callback for each record. Callback work should be bounded: copy/validate the record, enqueue it to a controlled worker if needed, and return. Slow export, synchronous disk I/O or blocking network operations in the callback can stall consumption and amplify producer loss.

### Perf event buffer

Perf buffers are per-CPU. This can simplify producer locality and isolate bursts, but userspace must consume multiple streams and reconstruct cross-CPU timelines. Timestamps are useful, but clock domains, clock adjustments and scheduling mean sorting timestamps alone does not prove causal order.

### Decision matrix

| Requirement | Likely starting point |
|---|---|
| High-rate aggregate, no need for every record | per-CPU map histogram |
| Selected variable-length forensic records | BPF ring buffer |
| Per-CPU sampling/event model already integrated with perf | perf buffer |
| Strict request state needed for driver correctness | driver-owned kernel state, not an evictable telemetry map |

A shared ring buffer has a global reservation order, which is useful for multi-CPU event streams. It does not create a hardware happens-before relation between unrelated producers, and a discarded/reservation-failed event can leave gaps in the observer's view.

## 6. Detailed API and call-path walkthrough

### 6.1 Map creation and lookup

Userspace libbpf offers map creation/loading through `bpf_object__open_file()` and `bpf_object__load()`, with explicit configuration possible before load. The underlying syscall interface is `bpf(BPF_MAP_CREATE)`, `BPF_MAP_LOOKUP_ELEM`, `BPF_MAP_UPDATE_ELEM`, `BPF_MAP_DELETE_ELEM` and related commands.

A disciplined load sequence:

1. Open the ELF object.
2. Set map sizes/types/flags and program autoload/attach policy before load.
3. Load maps and programs.
4. Inspect each error; do not treat a non-NULL object as proof that every desired program attached.
5. Attach explicitly and retain the resulting link.
6. Pin only objects whose cross-process lifetime is intentional.

For an update, define concurrent writer semantics. A map syscall update is not automatically a transaction across multiple keys or maps. If an event contains fields that must be consistent, publish a complete value under a deliberate synchronization/versioning scheme.

### 6.2 Pin and get

The kernel BPF syscall supports object pinning and retrieval (for example, `BPF_OBJ_PIN` and `BPF_OBJ_GET`). bpffs provides the filesystem namespace. libbpf wrappers such as `bpf_object__pin_maps()`, `bpf_object__pin_programs()`, `bpf_program__pin()`, `bpf_map__pin()` and corresponding get/open helpers make common workflows easier; check the exact libbpf version.

Pinning introduces an operational contract:
- path naming and ownership;
- map schema/version compatibility;
- permission and mount policy;
- cleanup after failed upgrade;
- stale pins after service crash;
- preventing two service instances from mutating the same map unexpectedly.

Do not blindly reuse a pinned map based only on its pathname. Inspect map type, key/value sizes, flags, BTF metadata where applicable and an explicit application schema version.

### 6.3 BPF links

A link FD gives attachment a first-class object lifetime. libbpf helpers such as `bpf_program__attach_tracepoint()`, `bpf_program__attach_fentry()` or generic attach helpers return a link object on success. A link can be pinned where supported and intended.

Lifecycle policy must answer:
- Does the service own the link, or is it intentionally handed to a supervisor?
- Is it pinned so a collector restart does not detach it?
- Who unpins it during upgrade or uninstall?
- What happens if the target module disappears?
- Can a second instance attach concurrently?
- How does the service distinguish an old link from the new generation?

A link FD closing normally releases that FD's reference; a pinned link has another reference. Target-specific invalidation rules still matter. Never assume a link to a module target survives module unload/reload as the same attachment.

### 6.4 Map-in-map for generation swaps

For a read-mostly configuration or aggregation layout, an outer map can reference inner maps. A supervisor can prepare a new compatible inner map, populate it, then update the outer map's slot. This can reduce a long pause while rebuilding state.

But this is not a general multi-object atomic transaction. Producers can observe either generation around the swap; old map references may remain alive while in-flight users still hold them. Include a generation in records and define when old state is drained and reclaimed. Validate inner-map compatibility constraints before update.

## 7. Production upgrade and rollback protocol

A robust upgrade is a state machine, not a shell script that overwrites pins.

**Prepare**
1. Acquire a single-instance deployment lock.
2. Inspect existing pinned objects and schema versions.
3. Open/load the new object into separate names/paths.
4. Validate program/map metadata and required attach targets.
5. Create new maps and links without deleting the old generation.

**Activate**
6. Attach the new program or switch an indirection point using a supported mechanism.
7. Verify that expected events arrive and loss counters remain within the configured budget.
8. Mark the new generation active.

**Drain**
9. Stop new use of the old generation.
10. Allow in-flight callbacks/readers to finish according to the design.
11. Snapshot/merge old aggregate state if required.

**Commit**
12. Remove old links and pins only after the new generation passes health checks.
13. Persist a deployment manifest containing kernel release/build ID, BTF identity, program object hash, map schema version, attach target and generation.

**Rollback**
- If activation fails, detach the new link and restore the old attachment/configuration.
- Do not delete the old maps before the rollback window closes.
- Make cleanup idempotent: a repeated cleanup after partial failure must not remove the active generation.

A program replacement through a supported link-update operation can reduce an attachment gap for compatible link types, but it does not automatically migrate map schemas or guarantee semantic compatibility. Explicitly test the supported link type and kernel version.

## 8. Failure-first engineering scenarios

### Scenario A — collector crashes while producers continue

**Failure:** the userspace consumer exits; ring-buffer space is exhausted; reserve calls fail.

**Correct response:** BPF producers remain non-blocking and count losses through a bounded independent mechanism. Driver progress must not depend on collector health. Restart the consumer, report the gap and avoid inventing missing samples.

### Scenario B — loader exits but attachment remains

**Failure:** a pinned link retains the program attachment after the loader process exits. An operator assumes the observer is gone.

**Correct response:** deployment inventory must include pinned links, maps and programs. Cleanup enumerates known owned paths, checks generation and removes only owned stale objects. Document that closing one FD does not remove other references.

### Scenario C — map schema changes during upgrade

**Failure:** new userspace interprets old map values using a new struct layout.

**Correct response:** version the schema and reject incompatible reuse. Create a new map generation or implement an explicit migration. Never reinterpret bytes because the pathname matches.

### Scenario D — CPU hotplug during per-CPU aggregation

**Failure:** userspace assumes online CPUs are the complete set of map slots or reads only currently online CPUs.

**Correct response:** per-CPU map storage is related to possible CPUs; use libbpf/per-CPU lookup APIs correctly and account for topology changes. Validate on the target architecture and libbpf release.

### Scenario E — device reset and identifier reuse

**Failure:** queue/tag/request ID is reused after PCIe FLR or DSP firmware reboot; delayed old event is joined to a new request.

**Correct response:** include device instance and reset/firmware boot generation plus sequence number. Driver correctness must reject stale completions; BPF correlation should expose, not conceal, stale events.

### Scenario F — privileged loader confused with unprivileged reader

**Failure:** a collector with broad BPF capabilities can replace programs or alter maps.

**Correct response:** split load/attach authority from read-only consumption where the kernel and map permissions allow. Minimize capabilities, protect bpffs paths, audit updates and treat map values as untrusted input.

## 9. Non-obvious concurrency and lifetime challenges

1. **Reference graph versus service graph:** kernel references can outlive the process that created them. A supervisor needs reconciliation, not assumptions based on PID liveness.
2. **Schema migration versus in-flight readers:** a map swap does not prove that all readers have switched. Generation tags and a drain protocol are needed.
3. **Telemetry backpressure versus driver progress:** the observer must never wait for userspace in a hard IRQ or completion path. A full buffer means lost telemetry, not a reason to stall DMA completion.
4. **Module/device removal:** attachment validity and target lifetime are separate from map lifetime. Test target unload while the service is active.
5. **CPU hotplug:** per-CPU aggregation and userspace merge logic must handle online-mask changes without dropping or double-counting slots.
6. **Service restart races:** two supervisors can attach or replace pins concurrently unless deployment is serialized and ownership is explicit.
7. **Security and stale pins:** a writable bpffs path can become a control plane. Path permissions, mount namespace and capability boundaries are part of the attack surface.

## 10. Runnable labs

These labs require a Linux host with BPF support, bpffs, clang/LLVM as appropriate, libbpf/bpftool and sufficient privileges. Commands are illustrative; exact package names and permissions vary by distribution. Run on a disposable development system. No lab was executed for this lesson.

### Lab 1 — Inspect kernel and bpffs capabilities

```sh
uname -r
mount | grep -w bpf || true
test -r /sys/kernel/btf/vmlinux && echo "vmlinux BTF present"
sudo bpftool feature probe kernel
sudo bpftool map show
sudo bpftool link show
```

Expected interpretation:
- `vmlinux BTF present` appears only when that file is available.
- `bpftool map show` and `link show` list objects visible to the caller; permission restrictions can limit visibility.
- A successful feature probe describes this running kernel/configuration, not another deployment target.

### Lab 2 — Inspect object references and pins

```sh
sudo mount -t bpf bpf /sys/fs/bpf 2>/dev/null || true
sudo find /sys/fs/bpf -maxdepth 3 -type f -printf '%p\n'
sudo bpftool prog show
sudo bpftool map show
sudo bpftool link show
```

Expected interpretation: correlate object IDs with pinned paths and service ownership. Do not unpin unknown objects on a shared host.

### Lab 3 — Observe ring-buffer/map counters in an existing program

Use a known test BPF object from the target kernel's selftests or a locally built sample. Record program/map IDs, attach target, map sizes, ring-buffer capacity, event count and loss counters before and after a controlled workload. Stop the workload and detach using the documented owner.

Expected output is workload-specific. A valid report includes total records, reserve failures/drops, consumer restarts, map memory and elapsed time. Do not invent expected latency values.

### Lab 4 — Lifecycle fault injection plan

On a disposable test kernel, repeat:
- kill the collector while the producer remains attached;
- restart the collector;
- terminate the loader after pinning;
- remove only the test link/pin;
- attempt a second supervisor start;
- test schema mismatch rejection;
- unload/reload a test module target if the attach type supports it.

Expected result: service reports each transition, does not delete objects owned by another generation, and driver behavior remains unchanged. This is a test plan, not a claim that it passed.

## 11. Debugging checklist

- Is the bpffs mount present in the service's mount namespace?
- Does the service have the exact permissions required for load, attach, pin, get and read?
- Is a pinned object from an older schema being reused?
- Are map IDs and link IDs reconciled against the deployment manifest?
- Is the target BTF/build identity what the object was tested against?
- Are ring-buffer reserve failures counted independently?
- Is the consumer callback doing blocking work?
- Are per-CPU values merged across possible CPUs correctly?
- Did module unload, device reset or CPU hotplug invalidate an assumption?
- Are two service instances racing to own the same pin/link?
- Is cleanup idempotent after partial activation?
- Are maps bounded, and are eviction semantics compatible with the data's meaning?

## 12. Observability and validation strategy

Use the narrowest experiment that can falsify the design:

- **KUnit:** test pure key-generation, generation-wrap policy, schema validation and histogram merge helpers.
- **BPF selftests:** validate map/program/link behavior against the target kernel and libbpf.
- **kselftest:** exercise system-level load/attach/pin/close/unpin lifecycle.
- **Fault injection:** force consumer death, allocation failure where supported, attach failure and partial upgrade.
- **Stress:** high-rate producers, slow consumers, CPU hotplug, module unload/reload, device reset and concurrent supervisor starts.
- **KASAN/KCSAN/lockdep:** investigate kernel-side lifetime and race bugs in relevant test configurations.
- **Performance:** compare observer disabled, attached/aggregate-only and event-stream modes. Measure CPU cost, memory, throughput, event loss and p50/p95/p99; use repeated controlled runs.
- **Security:** test unprivileged read attempts, bpffs path permissions, namespace boundaries and stale-object ownership.

Acceptance gates:
1. No driver path blocks on userspace telemetry.
2. All object references and pins have an owner and cleanup policy.
3. Map schema mismatch fails closed.
4. Loss is visible and included in reports.
5. Reset/ID reuse cannot merge events across generations.
6. Upgrade failure restores the previous working attachment.
7. Resource use and event rate are bounded.
8. Teardown works with the observer attached.

## 13. SoC integration capstone

### Audio / SoundWire / DMIC / DSP

Capture selected records for stream start, DMA descriptor submit, controller IRQ, period completion, ALSA callback, DSP mailbox request/response and userspace wake. Include device instance, stream ID, stream generation, request sequence, event kind, timestamp, CPU and status. Do not emit audio samples, physical addresses or raw kernel pointers.

A ring buffer is appropriate for selected forensic records; a per-CPU histogram is usually better for high-rate period latency. A dropped event must not become an ALSA XRUN or delay period acknowledgement.

### PCIe / NVMe

Correlate MSI-X vector, hardware queue, blk-mq tag/request identity, request generation, completion and task wake. On FLR or controller reset, advance generation before admitting new I/O. The driver remains authoritative for DMA quiescence and request completion.

### Firmware IPC / remoteproc

Record firmware boot epoch, endpoint/channel identity, request sequence, mailbox IRQ and response status. A firmware restart invalidates pending correlations. Do not infer that an RPMsg endpoint or remoteproc instance is stable across reboot.

## 14. Exercises

### Beginner
1. Explain why closing the loader process may not detach a pinned link.
2. Compare HASH, PERCPU_HASH and LRU_HASH for request correlation.
3. Explain why a ring-buffer reserve failure must be counted.
4. Distinguish persistence across process exit from persistence across reboot.

### Intermediate
5. Design a versioned map schema and mismatch rejection rule.
6. Calculate raw storage for a 128-bucket per-CPU histogram on a 192-possible-CPU system.
7. Design an idempotent cleanup algorithm for two program generations.
8. Compare a shared ring buffer and perf buffer for cross-CPU event analysis.

### Advanced / staff
9. A service crashes after pinning maps but before pinning its link. Design restart reconciliation without deleting another instance's objects.
10. A new program uses a changed value struct. Design a zero-downtime map migration and rollback protocol.
11. A PCIe reset reuses tags while the BPF consumer is stalled. Prove that your event schema cannot join pre-reset and post-reset requests.
12. Design a least-privilege architecture with a privileged loader/supervisor and an unprivileged read-only collector.
13. Define measurable acceptance gates for 200k events/s without assuming the target hardware's capacity.

## 15. Source archaeology and pinned references

**Pinned implementation baseline:** Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.

- [BPF syscall implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c)
- [BPF ring-buffer implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/ringbuf.c)
- [BPF map implementation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/hashtab.c)
- [BPF map UAPI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [BPF syscall UAPI definitions](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/uapi/linux/bpf.h)
- [BPF ring-buffer documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst)
- [BPF maps documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/maps.rst)
- [BPF filesystem documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/filesystems/bpf.rst)
- [BPF selftests](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf)
- [libbpf API documentation](https://libbpf.readthedocs.io/)

**Evidence labels**
- **Documented behavior:** map/link/pinning/ring-buffer contracts in kernel and libbpf documentation.
- **Source observation:** exact reference and syscall handling in the pinned commit.
- **Engineering interpretation:** ownership manifests, generation-aware event schemas, idempotent deployment and two-phase upgrade are recommended design patterns.
- **Hypothetical capstone:** audio, DSP and PCIe event schemas are examples, not claims about existing upstream driver ABI.

**Validation record:** lesson content and commands are authored; no kernel build, BPF object build/load, attach/detach, pin/unpin, stress, KUnit, kselftest, sanitizer, benchmark or physical hardware test was executed.
