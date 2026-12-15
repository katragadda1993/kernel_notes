# Lesson 130 — Memory Cgroups, PSI, Reclaim and OOM Management

**Track:** Linux VM / resource control / reliability  
**Source baseline:** Linux v7.4-rc7 (release candidate; pin every source link below)  
**Status:** instructional lesson; commands are supplied, not claimed executed  
**Prerequisites:** Lessons 10, 128 and 129

## Learning objectives

By the end, you should be able to:
1. Explain memory-controller charging, hierarchical limits and protection.
2. Distinguish `memory.min`, `memory.low`, `memory.high`, `memory.max` and swap controls.
3. Interpret memory pressure through PSI rather than free-memory alone.
4. Trace direct reclaim, background reclaim, memcg reclaim and OOM selection.
5. Diagnose reclaim thrashing, charge migration, cgroup teardown and OOM races.
6. Design resource budgets for DMA, DSP firmware, audio, PCIe and user workloads.

## Why this exists: engineering motivation and history

Linux originally exposed global VM pressure controls. Containers and service managers needed resource accounting and enforcement boundaries without creating separate kernels. The memory controller evolved from accounting and hard limits toward hierarchical protection, reclaim throttling, swap accounting and pressure feedback. PSI added a time-based measure of tasks stalled on resources: a memory percentage is not the same as the time applications lose progress.

**Documented contract:** cgroup v2 memory-controller semantics are defined by the kernel documentation. **Observed implementation:** charging, reclaim and OOM decisions cross several MM paths; no single counter describes the whole outcome. **Engineering interpretation:** treat limits as policy inputs, PSI as a symptom of lost progress, and application/device latency as the acceptance metric.

## Architecture and data flow

```text
allocation / page fault / cache growth
             |
             v
      memcg charge attempt
       |             |
       | within      | over threshold
       v             v
   account usage   reclaim / throttle / fail
       |             |
       +------> memory.high / memory.max
                     |
           reclaimable folios?
              |             |
             yes            no / insufficient
              |             |
       reclaim + writeback  memcg OOM path
              |             |
        refault / I/O       victim selection
              |             |
              +------> PSI / events / userspace
```

A simplified control hierarchy:

- `memory.min`: hard protection boundary for effective usage, subject to ancestor constraints and reclaimable capacity elsewhere.
- `memory.low`: best-effort protection; under pressure, usage above effective low can be reclaimed.
- `memory.high`: throttling/reclaim boundary. Exceeding it does not itself invoke the OOM killer.
- `memory.max`: hard usage limit; reclaim is attempted and an unrecoverable charge can lead to cgroup OOM.
- `memory.swap.max`: limits swap usage separately; zero means no swap allowance for that cgroup.
- `memory.current`, `memory.stat`, `memory.events`, `memory.pressure`: usage composition, event counters and pressure signals.

Protection is hierarchical. A child cannot manufacture more protection than its ancestors permit. Limits do not guarantee that every byte is reclaimable: pinned pages, unevictable memory, kernel memory and active I/O complicate the picture. Consult the target kernel's documentation for exact semantics and configuration dependencies.

## Detailed call-path walkthrough

Use v7.4-rc7 as the source baseline; paths can change between releases:

- [Documentation/admin-guide/cgroup-v2.rst](https://github.com/torvalds/linux/blob/v7.4-rc7/Documentation/admin-guide/cgroup-v2.rst)
- [Documentation/accounting/psi.rst](https://github.com/torvalds/linux/blob/v7.4-rc7/Documentation/accounting/psi.rst)
- [mm/memcontrol.c](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/memcontrol.c)
- [mm/vmscan.c](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/vmscan.c)
- [mm/oom_kill.c](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/oom_kill.c)
- [kernel/cgroup/cgroup.c](https://github.com/torvalds/linux/blob/v7.4-rc7/kernel/cgroup/cgroup.c)
- [kernel/sched/psi.c](https://github.com/torvalds/linux/blob/v7.4-rc7/kernel/sched/psi.c)
- [tools/testing/selftests/cgroup](https://github.com/torvalds/linux/tree/v7.4-rc7/tools/testing/selftests/cgroup)

Conceptual path (verify exact helper names and branches in the pinned tree):

1. An allocation/page fault or cache growth reaches a charging operation in the memory-controller code. The charge is associated with the memory cgroup selected for the allocation context; shared pages and reparenting make attribution nontrivial.
2. If a charge crosses a control threshold, the memcg path may reclaim, throttle or retry. `memory.high` is a pressure/throttling mechanism, not a simple allocation rejection.
3. Reclaim enters VM scanning/isolation and must respect references, mapping state, dirty/writeback, swap availability, pins and unevictable state. Reclaim can make progress elsewhere and still fail to satisfy the charge.
4. A hard `memory.max` failure can invoke cgroup OOM handling. Victim selection and task exit are asynchronous relative to the allocator that triggered pressure.
5. PSI accounts stalled time for tasks; cgroup event counters report events, not root cause. Userspace policy (systemd/container manager) may react to pressure or OOM notifications.

Do not equate a memcg charge with a physical allocation owned exclusively by one task. Page cache, shared mappings, socket memory, slab and kernel allocations have distinct accounting/lifetime rules.

## PSI: measuring lost progress

Read `memory.pressure` at the cgroup and root. The file exposes cumulative `some` and `full` stall time and rolling averages (typically `avg10`, `avg60`, `avg300`). `some` means at least some tasks are stalled; `full` means all non-idle tasks in the measured scope are stalled simultaneously. PSI is not a free-memory metric and should be correlated with latency and workload phase.

Example:
```text
some avg10=2.31 avg60=1.02 avg300=0.44 total=...
full avg10=0.18 avg60=0.04 avg300=0.01 total=...
```
These numbers are illustrative only, not measured output.

A brief spike can be harmless for a batch workload but unacceptable for an audio period deadline. Use trigger thresholds with hysteresis and avoid reacting to every short sample.

## Reclaim and OOM: compare mechanisms

| Mechanism | Strength | Cost / failure mode |
|---|---|---|
| `memory.high` | Gradual pressure and throttling | Direct-reclaim latency and repeated stalls |
| `memory.max` | Hard containment boundary | Cgroup OOM; abrupt victim termination |
| `memory.low/min` | Protect latency-critical working sets | Starves siblings/ancestors if overcommitted |
| Userspace PSI controller | Workload-aware response | Delayed feedback, policy complexity |
| Global VM reclaim | System-wide recovery | Can harm unrelated latency-sensitive services |

Do not set every service's `memory.min` to its maximum observed footprint. Protection is a shared budget. Nor should a driver reserve arbitrary memory outside accounting: kernel/device allocations need documented accounting and bounded pools.

## Practical lab A — inspect a delegated cgroup v2 hierarchy

Run only on a disposable Linux host where you have permission to create a delegated cgroup. Never write limits to production cgroups.

```bash
mount | grep -w cgroup2
cat /sys/fs/cgroup/cgroup.controllers
cat /sys/fs/cgroup/memory.current 2>/dev/null
cat /sys/fs/cgroup/memory.pressure 2>/dev/null
cat /sys/fs/cgroup/memory.events 2>/dev/null
```

If operating in a delegated writable subtree (replace the path):
```bash
CG=/sys/fs/cgroup/<delegated-subtree>/memlab
mkdir "$CG"
cat "$CG/memory.current"
cat "$CG/memory.stat"
cat "$CG/memory.events"
cat "$CG/memory.pressure"
rmdir "$CG"
```

Expected result: files are readable when the memory controller is enabled and the hierarchy is correctly delegated. A read-only or missing controller is an environment limitation, not a kernel failure. Do not echo values into root cgroup files.

## Practical lab B — controlled userspace pressure experiment

Build a bounded allocator that touches each page and then sleeps; run it inside the delegated cgroup. Keep the size below the lab's explicit limit.

```bash
cc -O2 -Wall -Wextra -Werror memcg_touch.c -o memcg_touch
# Example only; source accepts a bounded MiB argument:
./memcg_touch 32
```

Record before/during/after: `memory.current`, `memory.stat`, `memory.events`, `memory.pressure`, process RSS and wall-clock latency. Repeat with a lower `memory.high` only in the disposable delegated cgroup. Expected observation: the exact counters and PSI depend on host configuration, allocator behavior, kernel version and competing workloads; no fixed numeric output is promised.

## Device-driver and SoC integration

**Audio/DSP:** reserve a bounded, explicitly accounted pool for period buffers and firmware shared memory. Keep control-plane memory separate from DMA payloads. A hard `memory.max` event must not be allowed to silently free memory still owned by a DMA engine or remote DSP. Define who stops the producer, synchronizes completion and releases pins.

**PCIe/NVMe:** page cache and user buffers can be charged to different cgroups from kernel queue/driver metadata. Registered/pinned buffers may be unreclaimable. Correlate cgroup PSI with block latency, queue depth, IOMMU faults and device reset state.

**Networking:** socket memory and page fragments have accounting paths distinct from ordinary anonymous RSS. Backpressure should propagate to userspace rather than accumulating unbounded queues.

## Failure-first engineering cases

1. **Pinned DMA memory prevents reclaim:** memory.high stalls a task, but registered pages cannot migrate or be reclaimed. Verify pin owner, unpin path, IOVA lifetime and queue quiescence. Never force-free pages to satisfy a limit.
2. **OOM victim teardown races callbacks:** a process exits while device completion or workqueue callbacks retain references. Device and buffer lifetime must be independent of task lifetime; synchronize hardware and callbacks before freeing.
3. **PSI controller oscillation:** a userspace manager alternates memory.high and CPU/DSP performance limits. Use hysteresis, minimum dwell time and bounded control steps; correlate application p99 and audio XRUNs.
4. **Hierarchy overprotection:** children request more low/min protection than the parent can provide. Inspect effective protection and sibling reclaim; do not interpret configured values as guaranteed physical reservation.
5. **Reclaim/writeback storm:** cold-page reclaim pushes dirty data to NVMe, causing queue saturation and audio/DSP shared-memory delays. Measure writeback, refaults and I/O tail latency.
6. **Cgroup deletion/reparent race:** tasks or charged objects outlive the cgroup directory. Understand CSS references, offline/release ordering and asynchronous work; directory removal is not proof all accounting objects vanished.

## Observability and validation

Collect a synchronized timeline:
- cgroup: `memory.current`, `memory.stat`, `memory.events`, `memory.pressure`, `memory.swap.current`;
- VM: reclaim scan/steal, refault, workingset, compaction and OOM tracepoints/counters available on the target;
- scheduler: wakeup-to-run latency and task state;
- storage: block request latency, queue depth, writeback;
- driver: DMA map/unmap, completion, reset and IOMMU fault events;
- audio: ALSA period elapsed, XRUN and DSP IPC latency.

Use tracefs/perf/bpftrace only after checking tracepoint availability. Test cgroup selftests under `tools/testing/selftests/cgroup`; add KUnit for isolated accounting helpers only where a suitable seam exists. Use KASAN/KCSAN/lockdep for lifetime/race investigations and fault injection for allocation/reclaim failures. A userspace stress test does not validate device DMA safety.

## Exercises

- **Beginner:** Explain why memory.high and memory.max produce different operational behavior. Inspect a cgroup's memory.stat and pressure files.
- **Intermediate:** Build a PSI-triggered controller with hysteresis. Compare it with a fixed memory.high policy and measure p99 latency, refaults and reclaim.
- **Advanced:** Design per-service budgets for audio, DSP firmware, networking, GPU and PCIe workloads. Account for pinned buffers, kernel memory, shared page cache, swap and ancestor protection.
- **Staff design review:** Propose a failure-safe policy for an OOM event while a PCIe DMA queue and remote DSP are active. Define stop order, references, reset behavior, telemetry and recovery.

## Common mistakes

- Treating memory.current as process RSS.
- Assuming memory.high kills tasks.
- Assuming memory.min is an unconditional reservation.
- Reading PSI without correlating application progress.
- Assuming OOM kill synchronously releases all device resources.
- Ignoring pinned/unevictable pages and writeback.
- Tuning cgroups without checking ancestor limits and sibling protections.
- Claiming a lab's illustrative output is a real measurement.

## References

- [cgroup v2 memory controller, v7.4-rc7](https://github.com/torvalds/linux/blob/v7.4-rc7/Documentation/admin-guide/cgroup-v2.rst)
- [PSI documentation, v7.4-rc7](https://github.com/torvalds/linux/blob/v7.4-rc7/Documentation/accounting/psi.rst)
- [Memory controller implementation](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/memcontrol.c)
- [Reclaim implementation](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/vmscan.c)
- [OOM implementation](https://github.com/torvalds/linux/blob/v7.4-rc7/mm/oom_kill.c)
- [Cgroup v2 selftests](https://github.com/torvalds/linux/tree/v7.4-rc7/tools/testing/selftests/cgroup)
- [PSI userspace interface](https://docs.kernel.org/accounting/psi.html)

**Validation record:** commands and experiments are instructional. They have not been executed in this run. No kernel build, cgroup stress, OOM injection, KUnit, selftest, DMA, DSP, audio, PCIe or physical hardware test is claimed.
