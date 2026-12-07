# Lesson 48 — NVMe Multipath, Namespaces, ANA, Reservations and Fault-Tolerant Storage

**Source baseline:** Linux v7.4-rc6 (commit `292ac9b693fa0ccb541abb54c60a8507507ce364`)  
**Level:** Advanced / staff engineering · **Suggested duration:** 75–90 minutes  
**Prerequisites:** Lessons 19 (PCIe), 14–15 (DMA/DMAengine), 46 (page cache/writeback), 47 (blk-mq/NVMe).

## Learning objectives

By the end, you should be able to:
1. Distinguish an NVMe subsystem, controller, namespace, path and namespace head.
2. Explain ANA states and how multipath selects/requeues I/O across paths.
3. Separate path loss, controller loss, namespace loss and media failure.
4. Reason about SRCU, workqueue, timer and reference lifetime during path activation/removal.
5. Design failover validation without assuming that retry means exactly-once execution.
6. Explain reservations and why multipath is not itself a distributed lock or data replication mechanism.

## Why this exists: engineering motivation and history

NVMe originally exposed high-performance local PCIe storage. NVMe-oF extended the command set across fabrics; enterprise systems can expose the same namespace through multiple controllers/paths for availability and load distribution. Multipath presents a single block namespace while selecting among paths to the same namespace identity. The ANA mechanism communicates path accessibility/preference; it does not copy data or guarantee that a path transition is lossless.

**Documented protocol fact:** ANA reports states such as optimized, non-optimized, inaccessible, persistent loss and change. Host policy determines path selection and retry behavior. Persistent reservations provide coordination semantics for supported shared-storage use cases; they are separate from ANA.

**Observed Linux implementation:** the NVMe host multipath code maintains namespace-head/path relationships, consults ANA state and requeues I/O when no usable path is available. See the pinned source links below.

**Engineering interpretation:** treat a path as a replaceable route to a namespace, not as the identity or lifetime of the data itself. A successful path switch says nothing by itself about application-level transaction atomicity or durability.

## Architecture and terminology

- **Subsystem:** logical NVMe storage system; may contain controllers and namespaces.
- **Controller:** host-visible controller instance, commonly reached through PCIe or an NVMe-oF transport.
- **Namespace:** logical block address space identified by namespace identity (including NGUID/EUI-64/UUID where available).
- **Path:** a controller/transport route to a namespace.
- **Namespace head:** Linux multipath representation that aggregates paths for a namespace.
- **ANA group:** set of namespaces sharing an accessibility state as reported by a controller.
- **Reservation:** protocol-level access coordination; not a path-selection mechanism.

Conceptual I/O flow:

`filesystem/bio → namespace head → path selection → controller queue → transport → namespace`

If the chosen path is unavailable, the host may requeue and later retry through another eligible path. Actual call paths and policy depend on configuration, kernel version, transport and failure type.

## ANA states and path policy

| ANA state | Meaning (high level) | Typical host treatment |
|---|---|---|
| Optimized | Preferred path | Prefer for normal I/O |
| Non-optimized | Accessible but not preferred | Usable according to policy |
| Inaccessible | Not currently usable | Do not dispatch ordinary I/O |
| Persistent loss | Path is permanently lost | Remove/avoid path |
| Change | State transition in progress | Refresh ANA information |

Do not hard-code a universal path-priority algorithm from this table. Inspect the target kernel's policy and controller/transport behavior. ANA is advisory protocol state with defined semantics, not proof that a path's PCIe link, fabric, controller firmware or namespace media is healthy at every instant.

## Linux implementation map (v7.4-rc6)

Pinned source:
- [NVMe multipath implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/multipath.c)
- [NVMe host core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/core.c)
- [NVMe internal interfaces](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/nvme.h)
- [PCI transport](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/pci.c)
- [Fabrics transport](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/host)
- [NVMe multipath documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/nvme-multipath.rst)
- [NVMe ioctl UAPI](https://github.com/torvalds/linux/blob/v7.4-rc6/include/uapi/linux/nvme_ioctl.h)
- [Block layer blk-mq documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/block/blk-mq.rst)

### Call-path study

1. Namespace discovery creates a controller-specific namespace object and determines whether it can join an existing multipath namespace head.
2. The namespace head exposes the aggregate block device. Path membership and namespace identity must be checked; matching capacity alone is insufficient.
3. Bio submission reaches the multipath path-selection logic. The chosen path must be live and suitable under the active policy/ANA state.
4. If no usable path exists, I/O may be requeued rather than immediately completed. Requeue is bounded by timeout and removal policy; it is not infinite availability.
5. ANA change work refreshes controller state and updates path eligibility. Path activation can trigger queued I/O to be reconsidered.
6. Controller/path removal must prevent new dispatch, synchronize asynchronous work/readers, detach the path and preserve namespace-head lifetime until references drain.

Use `git grep -n 'nvme_mpath_' drivers/nvme/host`, `git log -- drivers/nvme/host/multipath.c` and `git blame` on the target source to follow exact symbols. Do not assume internal helper names or locking remain stable across releases.

## Concurrency and lifetime: the difficult part

- **SRCU readers versus path teardown:** a reader may have selected a path while teardown begins. Removal must use the matching synchronization/refcount contract before freeing objects.
- **ANA timer/work teardown:** timer callbacks, ANA work and requeue work can race with controller removal. Canceling one work item does not automatically prove all readers and callbacks are gone.
- **Path activation versus requeue:** work kicked before all no-path bios have reached the requeue list can miss them. Ordering and grace-period strategy matter.
- **Namespace head lifetime:** one controller disappearing must not destroy an aggregate namespace still reachable through another path.
- **Transport completion after failure:** a command may have reached the target even if the host loses the response. Retrying writes can have semantic consequences unless the command/application protocol provides the required idempotency.
- **Reservations:** reservation state may change independently of ANA. A reachable path can still receive reservation-conflict status.

## Upstream source archaeology: a concrete example

A useful mainline change is the NVMe pull merged through [commit 9125f5e11f5f22500bda18311a09df4a6b13665d](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d). The merge message lists multipath fixes for ANA timer teardown, delayed removal and path activation latency, alongside other NVMe fixes.

A related review thread describes why `nvme_mpath_set_live()` waiting for a separate SRCU grace period per namespace serialized ANA activation. The proposed optimization starts grace periods asynchronously and lets requeue work wait only if needed; the author reported improved ANA update time with hundreds/thousands of namespaces. See [review discussion](https://lists.openwall.net/linux-kernel/2026/11/19/1363) and [patch rationale/measurements](https://lists.openwall.net/linux-kernel/2026/11/10/2791).

Classification: **merged mainline** for the December 3 NVMe pull; the mailing-list messages are historical review evidence, not separate released features. The reported benchmark is the patch author's workload result, not a result reproduced in this lesson.

Why the design is not simply “remove the wait”: readers that observed no path must be visible to requeue processing before activation work assumes they are queued. The optimization overlaps grace periods while retaining the ordering requirement. Engineering interpretation: this is a latency optimization constrained by a correctness barrier, not permission to omit synchronization.

## Failure-first investigations

### 1. ANA reports optimized, but I/O remains queued
Check whether ANA refresh completed, namespace-head path membership is correct, requeue work was kicked, and SRCU/read-side ordering is satisfied. Correlate ANA log timestamps, path state, requeue counters and block issue events.

### 2. One controller disappears and the namespace vanishes
Check namespace identity, controller detach path, head references and whether another controller still provides a valid path. Do not use capacity/serial text alone as proof two paths expose the same namespace.

### 3. Failover duplicates a write
A timeout can mean “completion unknown,” not “command never executed.” Inspect command semantics, host retry policy, target behavior and application transaction design. Multipath does not supply exactly-once application semantics.

### 4. ANA timer fires during controller removal
Prove timer shutdown, work cancellation, SRCU synchronization and object references. Avoid freeing the namespace/controller while callbacks can still dereference it.

### 5. Path is accessible but reservation conflict occurs
Separate ANA accessibility from persistent reservation registration/key/holder state. Diagnose reservation status and host identity; do not blindly fail over forever.

### 6. Audio/DSP capture stalls during storage path switch
Measure storage queueing, requeue duration, filesystem dirty throttling and application buffering separately. A shared NoC/DDR bottleneck may amplify recovery latency, but must be demonstrated with counters rather than inferred.

## Design alternatives and trade-offs

| Design | Benefits | Costs |
|---|---|---|
| Active/optimized path preference | Lower latency and clear preference | Failover transition may pause I/O |
| Round-robin among eligible paths | Distributes load | Can ignore path-specific latency/capacity |
| Queue-depth/load-aware selection | Adapts to congestion | More state, noisy feedback and oscillation risk |
| Fail fast when no path | Bounded application latency | Reduced transient-failure tolerance |
| Requeue during recovery | Preserves transient I/O | Unbounded stalls unless timeout/removal policy is explicit |

For latency-sensitive recording, failover policy must be evaluated against buffer capacity and deadline. For durable databases, path availability does not replace flush/FUA, reservation or application consistency requirements.

## Runnable labs (read-only first)

### Lab A — inventory NVMe controllers and namespaces

```bash
nvme list -v
nvme list-subsys
ls -l /sys/class/nvme/
ls -l /sys/class/nvme-subsystem/ 2>/dev/null || true
```

Expected: available controllers/subsystems/namespaces; commands may be absent or show no devices in a VM/container.

### Lab B — inspect multipath policy and ANA

```bash
cat /sys/module/nvme_core/parameters/multipath 2>/dev/null || true
for f in /sys/class/nvme-subsystem/*/iopolicy; do
    echo "== $f"; cat "$f"
done
nvme ana-log /dev/nvme0 2>/dev/null || true
```

Expected: policy values and ANA output only when supported and permitted. Device numbering is environment-specific; never assume nvme0 is a disposable device.

### Lab C — observe path and block events

```bash
sudo trace-cmd list -e | grep -Ei 'nvme|block'
grep -i nvme /proc/interrupts
find /sys/class/nvme-subsystem -maxdepth 3 -type f -name 'state' -o -name 'ana_state' 2>/dev/null
```

Expected: only tracepoints and sysfs attributes exported by the running kernel/driver. Absence is not proof multipath is broken.

### Lab D — controlled failover (disposable lab only)

Use two independent paths to the same test namespace in a dedicated NVMe-oF or multipath test environment. Record baseline I/O, change one path's availability using the supported target/fabric procedure, observe ANA and block errors, restore it, and verify data with checksums. Do not pull cables, reset production controllers or manually edit kernel sysfs state as a substitute for a supported fault procedure.

**Expected result:** depends on target ANA transitions, host policy, timeout and workload. No zero-downtime or throughput result is promised.

## Debugging and validation strategy

- Capture `nvme list-subsys`, ANA log, controller identify data, kernel logs, transport state and block trace events.
- Record path state transitions with monotonic timestamps.
- Correlate namespace-head bio submission, requeue, selected path, controller queue, completion and userspace latency.
- Test namespace removal with multiple controllers; verify surviving paths continue to serve I/O.
- Exercise ANA transitions while many namespaces exist; measure activation latency and verify no stranded bios.
- Inject transport/controller failure in a disposable environment; verify bounded retry and error propagation.
- Run KASAN/KCSAN/lockdep where feasible; test timer/work cancellation and reference lifetime.
- Validate data integrity with checksums and application-level transaction tests; successful block completion alone does not prove application consistency.

## Beginner, intermediate and advanced exercises

**Beginner:** Draw subsystem → controller → namespace → path → namespace head. Explain why ANA optimized/non-optimized are not equivalent to online/offline.

**Intermediate:** Given two paths with different ANA states, write a state table for eligible selection, requeue, activation and removal. Identify what is policy-dependent.

**Advanced:** Design a state machine for ANA transition concurrent with controller removal and delayed path deletion. Specify locks/refs/SRCU readers, timer/work cancellation order, retry bounds and the proof that no callback can access freed state.

**Staff design review:** A database issues a write, loses the path before receiving completion, then retries on another path. Explain why the host cannot infer whether the first write reached media; define required protocol/application durability and idempotency assumptions.

## References

- [Linux NVMe multipath admin guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/nvme-multipath.rst)
- [NVMe multipath source, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/multipath.c)
- [NVMe host core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/core.c)
- [NVMe specification library](https://nvmexpress.org/specifications/)
- [Merged NVMe pull, 2026-12-03](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d)
- [Multipath requeue review thread](https://lists.openwall.net/linux-kernel/2026/11/19/1363)

**Validation record:** This lesson is source/research documentation plus read-only labs. No kernel build, KUnit, blktests, nvme-cli run, NVMe-oF target, dual-path hardware, failover injection or physical storage test was executed in this authoring run.
