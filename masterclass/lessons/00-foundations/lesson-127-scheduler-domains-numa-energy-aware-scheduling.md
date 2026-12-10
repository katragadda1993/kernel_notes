# Lesson 127 — Scheduler Domains, NUMA and Energy-Aware Scheduling (EAS)

**Track:** Systems foundations → advanced scheduling / power integration  
**Baseline:** Linux v7.4-rc6 (all source links below are pinned to this tag)  
**Prerequisites:** Lessons 123–126 (thermal capacity, CPUFreq, schedutil/PELT, runqueues and migration)

## Learning objectives

By the end, you should be able to:
1. Distinguish CPU topology, scheduler domains/groups, root domains, NUMA nodes and Energy Model performance domains.
2. Explain how sched_domain hierarchy and balancing intervals influence placement and migration.
3. Trace the EAS wakeup path from `select_task_rq_fair()` through `find_energy_efficient_cpu()` and energy estimation.
4. Explain the Energy Model (EM), performance states, cost tables, CPU capacity and scale-invariant utilization requirements.
5. Diagnose why EAS is unavailable or makes an apparently surprising placement decision.
6. Design measurements for latency, energy and throughput without mistaking a model prediction for measured system power.

## Why this matters

A heterogeneous SoC may have little and big CPU clusters, shared caches, NUMA-like memory locality, a DSP, GPU, PCIe/NVMe queues and a shared interconnect. A placement decision that minimizes CPU energy can still increase remote-memory traffic, interrupt latency, DMA completion time or audio deadline misses. Scheduler topology is therefore a hardware/software contract, not just a CPU-number map.

The scheduler has evolved from simpler periodic load balancing toward topology-aware placement, capacity awareness and energy-aware wakeup decisions. EAS deliberately reuses the independent Energy Model framework: platform power characterization is not embedded in generic scheduler policy. This separation lets the platform describe performance-domain costs while scheduler code consumes a model through generic interfaces.

## Vocabulary: do not collapse these objects

| Object | Meaning | Typical lifetime/owner |
|---|---|---|
| `sched_domain` | Hierarchical balancing domain with flags and intervals | Scheduler topology rebuild |
| `sched_group` | Group of CPUs considered by a domain | Scheduler topology |
| `root_domain` | Scheduling/partition boundary, including span and overload state | Scheduler/cpuset topology |
| NUMA node | Memory locality and distance grouping | Architecture/firmware topology |
| EM performance domain | CPUs sharing a performance-state/power model | Energy Model provider |
| CPUFreq policy | CPUs sharing a frequency-control interface | CPUFreq core/driver |

These boundaries may overlap but are not interchangeable. An EM performance domain may intersect more than one root domain after exclusive cpuset partitioning. NUMA locality is not equivalent to a CPUFreq policy.

## Architecture and data flow

```text
Firmware / DT / ACPI + architecture topology
       |                         |
       v                         v
CPU capacity callbacks      NUMA distances / CPU masks
       |                         |
       +----------+--------------+
                  v
        scheduler topology build
        sched_domain / groups / root_domain
                  |
Energy Model ---> performance-domain cost tables
                  |
                  v
       EAS availability checks
       (asymmetric capacity, EM, invariance,
        supported governor/configuration)
                  |
task wakeup -> select_task_rq_fair()
                  |
          find_energy_efficient_cpu()
                  |
          compute_energy() candidates
                  |
          selected CPU (if beneficial)
                  |
       enqueue / migration / context switch
                  |
       schedutil -> CPUFreq / hardware DVFS
```

EAS is a placement heuristic, not a power controller. It estimates relative energy for candidate placements using utilization and model data. CPUFreq/firmware then attempts an operating point; hardware may clamp or autonomously change it. The model's prediction is not a wattmeter.

## Source map (exact v7.4-rc6 tag)

- [Energy Aware Scheduling documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/scheduler/sched-energy.rst)
- [Capacity-aware scheduling documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/scheduler/sched-capacity.rst)
- [Energy Model documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/energy-model.rst)
- [Scheduler topology implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/topology.c)
- [Fair scheduler and EAS placement](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/fair.c)
- [Scheduler energy calculations](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/energy.c)
- [Energy Model core](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/power/energy_model.c)
- [Energy Model public API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/energy_model.h)
- [CPU capacity interfaces](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/sched/topology.h)
- [CPUFreq schedutil governor](https://github.com/torvalds/linux/blob/v7.4-rc6/kernel/sched/cpufreq_schedutil.c)
- [CPU topology and NUMA documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/numa_memory_policy.rst)

## Call-path walkthrough

### 1. Topology construction

Architecture and firmware describe possible CPUs, package/cluster/cache relationships, capacity and NUMA information. Scheduler topology code builds domains and groups from topology masks and balancing flags. Cpuset partition changes and CPU hotplug can trigger rebuilds. Root-domain state is therefore dynamic; a driver must not cache a CPU placement as if it were permanent.

Inspect `kernel/sched/topology.c`: follow sched-domain construction, root-domain attachment and rebuild paths. Use `git blame` on the target tag to understand why a flag or topology level exists; do not infer proprietary topology from CPU numbering.

### 2. Energy Model registration

The EM provider registers performance-domain state/cost information using the EM APIs. A performance state has frequency/power information and may carry flags describing the model's interpretation. The model is associated with a CPU mask/performance domain, not an arbitrary single CPU. Registration and unregister must respect provider lifetime and references held by scheduler topology.

The model's accuracy depends on characterization: leakage, voltage, process corner, temperature, shared rail effects, idle-state assumptions and firmware arbitration may not be represented exactly by a simple table. Document which values are measured, derived or estimated.

### 3. EAS eligibility

EAS is conditional. The documented v7.4-rc6 requirements include asymmetric CPU capacity topology, a usable EM, scale-invariant utilization signals and schedutil-compatible frequency behavior. Do not conclude that CONFIG_SCHED_MC or a DT energy table alone proves EAS is active. Inspect runtime topology, static-key/eligibility state and kernel configuration.

### 4. Wakeup placement

For fair-class wakeups, `select_task_rq_fair()` evaluates placement. When EAS is enabled, the energy-efficient path can call `find_energy_efficient_cpu()`. It considers allowed/active CPUs, capacity headroom and performance domains, then compares estimated energy for a candidate placement with the previous CPU. The estimator models utilization changes and asks the EM for domain energy. If the estimate does not justify migration, locality and previous placement can win.

Important: this is not a global optimizer. It is bounded by allowed masks, topology and the scheduler's latency/complexity budget. Wakeup placement is different from periodic load balancing and NUMA memory placement.

### 5. DVFS feedback

The chosen CPU changes utilization distribution. schedutil may request a frequency based on utilization; CPUFreq policy limits, thermal cooling, QoS and firmware may constrain the result. A stale or inaccurate EM can cause systematic misprediction. Validate predicted operating point against observed frequency and workload completion—not merely the governor's requested target.

## NUMA versus EAS: related but different

NUMA placement tries to preserve or improve memory locality using node distances, task memory policy, page placement and migration. EAS predicts CPU energy for CPU placement. A task can be energy-efficient on a little CPU but suffer remote-memory latency; conversely, a big CPU near local memory can finish sooner and enter idle sooner.

Compare at least:
- CPU wakeup placement and cache warmth.
- Page locality and memory bandwidth.
- Shared LLC and interconnect contention.
- Task migration cost and memory migration cost.
- CPU energy versus total platform energy.

For a PCIe/NVMe workload, the IRQ/NAPI/completion CPU, queue memory and DMA locality matter. For audio, the CPU control thread, DSP shared memory, DMA buffers and NoC route may have different locality domains.

## Worked example: heterogeneous audio SoC

Hypothetical topology (illustrative only): CPUs 0–3 are little, CPUs 4–5 are big; DSP has a separate firmware-managed performance state; all blocks share an interconnect and voltage/power budget.

An audio period thread wakes every 2.67 ms. A pure energy model may prefer a little CPU. If the thread's measured worst-case execution time plus wakeup jitter approaches the period deadline, the low-energy placement is unsafe. A robust system should:
1. Measure end-to-end period completion and tail latency.
2. Check affinity/cpuset constraints and IRQ placement.
3. Correlate CPU capacity/frequency with DSP service and DMA completion.
4. Observe ICC/NoC votes and memory contention.
5. Use appropriate RT scheduling or application policy only after analyzing starvation and admission constraints.
6. Keep hardware/firmware thermal and power limits authoritative.

Do not invent a kernel EAS guarantee for DSP deadlines: EAS models CPU performance domains, not arbitrary DSP or NoC service.

## Design alternatives and trade-offs

| Approach | Benefits | Costs / risks |
|---|---|---|
| EAS wakeup placement | Generic, model-driven, low overhead relative to exhaustive search | Model quality and eligibility constraints; not a deadline guarantee |
| Capacity/load-based placement without EM | Simpler; useful for throughput/capacity balancing | Does not compare energy cost explicitly |
| Userspace pinning/cpusets | Explicit isolation and reproducibility | Static masks age badly under hotplug; can overload a CPU and fragment domains |
| Vendor firmware placement | Can account for proprietary shared-resource knowledge | Opaque, less portable/debuggable; hard to upstream as generic policy |
| Application RT priority + affinity | Can bound scheduler competition under a designed system | Requires admission analysis; risks starving housekeeping and recovery |

Why not put every hardware detail into the scheduler? Generic scheduler code must remain portable and bounded. Platform characterization belongs in firmware/DT/ACPI/provider frameworks with a defined interface; arbitrary vendor heuristics in the core would be difficult to validate and maintain.

## Concurrency, lifetime and failure-first analysis

1. **CPU hotplug during topology rebuild:** domain and root-domain membership changes. RCU protects relevant read-side topology objects; never retain raw topology pointers beyond documented lifetime. Test online/offline churn while tasks wake and cpusets change.
2. **EM unregister while root domains reference a performance domain:** provider teardown must follow the EM and scheduler reference/lifetime contract. A dangling EM pointer can turn a rare hotplug/cpuset rebuild into use-after-free. Audit registration/unregister ordering and synchronize readers.
3. **Exclusive cpuset boundary crosses an EM domain:** the same EM domain may intersect multiple root domains. Do not assume one root domain owns one complete performance domain. Check duplicated list nodes and reference handling.
4. **Thermal cap changes after placement estimate:** EAS can predict an OPP that the thermal/QoS layer will not permit. Correlate thermal pressure, policy limits and observed frequency; the model is not an actuator acknowledgement.
5. **NUMA page migration lags task migration:** CPU placement may improve while memory locality worsens. Inspect NUMA balancing counters, page placement and remote memory traffic.
6. **Bad EM table or stale firmware data:** energy ranking can be wrong while all API calls succeed. Treat model provenance, calibration and validity range as first-class platform data.
7. **Hotplug/partition teardown with delayed work:** ensure producers are stopped, callbacks detached and references drained before freeing platform model data.

### Common failure modes

- Missing/incorrect CPU capacity scale or frequency invariance.
- EM performance-domain CPU mask does not match real shared DVFS domain.
- Power numbers mix units or operating-point ordering.
- Assuming EAS supports symmetric topology or SMT without checking the target release's documented requirements.
- Using a governor incompatible with the model assumptions.
- Treating `scaling_cur_freq` as a precise hardware counter on every driver.
- Pinning IRQ and worker to one CPU and unintentionally defeating balancing.
- Reading a root-domain/EM pointer after its lifetime ends.
- Assuming CPU energy minimization minimizes whole-SoC energy.

## Runnable lab A — inspect topology and NUMA (read-only)

```bash
uname -a
lscpu -e=CPU,NODE,SOCKET,CORE,ONLINE,MAXMHZ,MINMHZ
numactl --hardware 2>/dev/null || true
for f in /sys/devices/system/cpu/cpu*/topology/cluster_cpus_list; do
    [ -r "$f" ] && printf '%s: %s\n' "$f" "$(cat "$f")"
done
```

Expected: CPU rows and online state; NUMA nodes/distances if exposed; cluster masks where the architecture exports them. Output is platform-dependent. Missing cluster files do not prove no cluster topology exists.

## Runnable lab B — inspect EAS/EM and trace availability

```bash
grep -E 'CONFIG_(ENERGY_MODEL|CPU_FREQ|CPU_FREQ_GOV_SCHEDUTIL|NUMA|SCHED_MC|SCHED_CLUSTER)=' /boot/config-$(uname -r) 2>/dev/null || true
mountpoint -q /sys/kernel/tracing || sudo mount -t tracefs tracefs /sys/kernel/tracing
grep -E 'sched_(wakeup|wakeup_new|switch|migrate_task|cpu_capacity)' /sys/kernel/tracing/available_events
find /sys/kernel/debug/energy_model -maxdepth 4 -type f -print 2>/dev/null | head
```

Expected: config symbols present only when enabled; tracepoint names vary by kernel/config; debugfs EM exposure is not guaranteed. This lab is observational; do not write debugfs or change affinity on a production system.

## Debugging playbook

**Symptom A — EAS appears inactive:** verify kernel config, asymmetric capacity flags, EM registration, scale invariance, governor/policy mode, root-domain rebuild and runtime scheduler debug output. Do not infer from a single config symbol.

**Symptom B — task always wakes on big CPU:** inspect task utilization, spare capacity, allowed mask, previous CPU, EM state costs, thermal/QoS caps, uclamp and trace timeline. The big CPU may be the only feasible candidate or the model may correctly predict lower energy for faster completion.

**Symptom C — low average power but audio XRUNs:** compare p99/max wake-to-run and period completion latency, CPU migration, DSP/firmware state, DMA completion, ICC bandwidth, memory locality and IRQ placement. Average power does not demonstrate deadline compliance.

**Symptom D — crash during CPU offline or cpuset update:** collect lockdep/KASAN/KCSAN and scheduler debug data; inspect EM unregister and topology rebuild ordering; reproduce with repeated hotplug and cpuset partition changes.

## Observability and validation strategy

- Scheduler tracepoints: wakeup, wakeup_new, switch, migration and available capacity-related events. Use trace-cmd/perf only after checking event availability and overhead.
- Energy: external rail measurement or platform telemetry with calibrated sampling; separate CPU rail, shared rail and whole-board energy.
- Model: compare EM predictions against measured power across OPPs, utilization patterns and temperature; quantify error and ranking reversals.
- Stress: CPU hotplug, cpuset exclusive partitions, NUMA memory pressure, task churn, thermal caps and governor changes.
- Correctness: KUnit for model/translation helpers where test seams exist; kselftest for cpuset/NUMA interfaces; KASAN/KCSAN/lockdep for lifetime and races; fault injection for provider registration failures.
- Performance: report p50/p95/p99/max wake-to-run, migration count, throughput, energy per completed job and deadline misses. Record kernel config, firmware, governor, thermal state and topology.

Do not claim tests ran merely because commands are listed.

## Exercises

### Beginner
1. Draw the distinction among sched_domain, root_domain, NUMA node, EM performance domain and CPUFreq policy for a 2-cluster system.
2. Explain why CPU capacity is normalized and why raw MHz cannot compare heterogeneous microarchitectures.
3. Run Lab A and explain which topology facts are visible and which remain unknown.

### Intermediate
1. Trace the v7.4-rc6 fair wakeup path into EAS and identify the conditions that prevent candidate selection.
2. Given two candidate CPUs with different spare capacity and EM cost tables, calculate a simplified energy ranking. State all assumptions.
3. Design a trace experiment to distinguish poor CPU placement from remote-memory latency.

### Advanced / Staff
1. Review a platform EM table whose power values were measured at room temperature while thermal firmware clamps frequency. Propose validation and safe fallback behavior.
2. Design hotplug/cpuset/EM unregister stress that can expose RCU/reference lifetime bugs.
3. For an audio SoC, compare EAS, explicit cpuset partitioning and RT affinity. Define a deadline and power validation plan across CPU, DSP, DMA and NoC.
4. Propose how to model a shared CPU/DSP rail without falsely claiming EAS directly schedules DSP work.

## Source archaeology notes

- **Documented fact:** v7.4-rc6 `sched-energy.rst` describes EAS as an EM-backed wakeup placement mechanism and documents asymmetric capacity, EM, schedutil and scale-invariance prerequisites.
- **Observed source behavior to verify:** `fair.c` contains the fair wakeup placement integration; `energy.c` performs candidate energy estimation; `topology.c` manages scheduler topology and EM performance-domain associations.
- **Engineering interpretation:** EAS correctness depends as much on accurate platform model and lifetime as on placement algorithm. This is not a claim about any proprietary SoC.
- **Historical caution:** use `git log -- Documentation/scheduler/sched-energy.rst kernel/sched/energy.c`, `git blame v7.4-rc6 -- ...` and lore threads before attributing a design decision to a particular maintainer. This lesson does not claim a complete local clone/blame or exhaustive mailing-list archaeology.

## References

All kernel implementation links above are pinned to [Linux v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6). Also read the in-tree EAS, capacity and Energy Model documents together; none alone describes the complete platform contract.

---
**Validation declaration:** labs are documented with expected output characteristics but were not executed in this authoring run. No kernel build, KUnit, kselftest, trace capture, power measurement, CPU hotplug stress, NUMA migration experiment, firmware/DSP test or physical SoC validation is claimed.
