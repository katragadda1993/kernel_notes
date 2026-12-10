# Lesson 124 — CPUFreq Driver Internals: Policy Lifecycle, Transitions and Recovery

**Track:** CPU performance, SoC power, driver lifecycle  
**Source baseline:** Linux v7.4-rc6 (links are tag-pinned)  
**Level:** Advanced → Senior/Staff  
**Validation:** Labs are reproducible instructions and expected outputs only; they have not been executed in this run.

## Learning objectives

By the end, you should be able to:
1. Separate governor decisions, CPUFreq core policy arbitration and hardware-driver actuation.
2. Implement and review a per-policy CPUFreq driver lifecycle without confusing per-CPU and per-policy callbacks.
3. Choose correctly between `.target_index()`, `.fast_switch()`, `.adjust_perf()` and autonomous `.setpolicy()` designs.
4. Explain transition latency, intermediate operating points, notifications, readback and error recovery.
5. Handle suspend/resume, firmware clamps, shared policies, CPU hotplug and asynchronous completion.
6. Design tests that distinguish a successful software request from a verified physical operating-point transition.

## 1. Why CPUFreq has a driver/core boundary

A governor estimates a desired performance level. The CPUFreq core validates and arbitrates policy limits. The driver translates the selected request into a platform-specific control operation: register writes, firmware IPC, an SCMI performance request, an ACPI interface, or a hardware-autonomous policy.

That separation allows the same governor and policy interface to work across very different processors. It also prevents a governor from having to know voltage rails, clock muxes, firmware ownership or register sequencing.

**Documented contract:** the CPUFreq driver documentation distinguishes discrete target-based drivers from processors that autonomously choose frequencies inside limits. The fast-switch callback is explicitly non-sleeping and intended for a scheduler-sensitive path.  
**Engineering interpretation:** choosing fast switch is not simply an optimization flag; it is a promise about context, serialization, bounded execution time and hardware programming semantics.

Historical context: CPUFreq grew around operating-point selection and policy management, while later scheduler-driven performance control introduced tighter latency constraints. Firmware-managed platforms further separated requested performance from the frequency physically realized. Do not infer any proprietary SoC history from these generic interfaces.

## 2. Three layers and their contracts

| Layer | Owns | Must not assume |
|---|---|---|
| Governor | Demand estimate and desired performance | Hardware accepted the request |
| CPUFreq core | Policy bounds, shared-policy coordination, governor/driver sequencing, accounting | Driver can sleep or complete synchronously |
| Driver/firmware/hardware | Translate request, sequence resources, report/observe result | Requested frequency equals actual frequency |

A policy describes CPUs sharing a performance-control domain. `policy->cpus` and `policy->related_cpus` have different meanings; inspect the v7.4-rc6 implementation and documentation before caching either mask. CPU hotplug can change online membership while the policy object has its own lifetime.

## 3. Architecture and transition paths

### A. Discrete, sleepable transition

```text
Governor / policy update
  -> CPUFreq core resolves request against policy min/max and table
  -> target_index(policy, index)
  -> driver validates policy state and hardware availability
  -> clock/firmware/regulator sequencing
  -> optional status/readback or completion polling
  -> return status; core updates accounting/notifications as defined
```

Use this when the operation may sleep, uses mailbox/SCMI transactions, requires regulator sequencing, or has non-trivial completion. The driver must respect the callback's documented context and restore a safe/previous operating point if a multi-step transition fails.

### B. Fast switch

```text
Scheduler-sensitive governor path
  -> cpufreq_driver_fast_switch()
  -> clamp target to policy limits
  -> driver .fast_switch()
  -> return selected frequency (0 means failure)
  -> core updates policy->cur, frequency scale and trace/statistics
```

The callback must not sleep. The core documentation requires the governor to prevent parallel calls for the same policy and prevent overlap with target/target_index. A driver cannot perform a blocking firmware RPC or regulator operation here. A memory-mapped doorbell is not automatically safe: ordering, bounded latency, ownership and completion semantics still need proof.

### C. Autonomous hardware policy

Some processors choose their own operating point inside a programmed range. A `.setpolicy()` design programs lower/upper bounds and preference rather than issuing every discrete frequency. This can reduce software latency and firmware traffic, but makes observability and deterministic performance more difficult. A reported policy target is not a measured frequency.

### D. Performance-level adjustment

Where supported, `.adjust_perf()` accepts minimum/target performance values expressed in capacity units. This can be more natural for scheduler utilization than translating every request into a fixed kHz table. It is not interchangeable with a discrete frequency table; the driver must honor the callback contract and platform capability.

## 4. Per-policy lifecycle and API walkthrough

Pinned source:
- [CPUFreq driver interface, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/cpu-freq/cpu-drivers.rst)
- [CPUFreq core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/cpufreq)
- [CPUFreq public structures, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/cpufreq.h)
- [CPUFreq core documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/pm/cpufreq.rst)
- [OPP framework, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/opp)
- [SCMI performance protocol, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)

Typical lifecycle to investigate:
1. Driver registration advertises supported operations and flags.
2. CPU online/device registration causes the core to establish a policy if one does not already exist.
3. Per-policy `.init()` discovers resources, supported operating points, transition latency and initial state; it is not a per-CPU probe callback.
4. Core builds policy limits/table and attaches a governor.
5. Governor requests pass through core resolution and constraints before driver actuation.
6. Policy teardown stops governor activity, coordinates CPU hotplug and calls per-policy cleanup at the documented phase.
7. Driver unregister/remove must ensure no callback, notifier, work item or firmware completion can access freed policy-private data.

Never retain a raw policy pointer beyond the lifetime contract. Use the documented CPUFreq policy get/put APIs for external users and verify the exact API semantics in the pinned header.

## 5. Operating-point sequencing: clock is not the whole transition

A platform may require coordinated voltage, clock, interconnect and firmware operations. For a frequency increase, voltage may need to rise before the clock; for a decrease, clock may need to fall before voltage. Actual order depends on the platform contract and regulator/clock provider guarantees.

Two valid design families:
- **OPP/regulator/clock framework composition:** uses common frameworks and explicit dependencies; more portable and visible to PM/debug tools, but may involve several operations and provider constraints.
- **Firmware-owned performance request:** one protocol request lets firmware arbitrate shared rails and multiple agents; can preserve platform-specific safety policy, but adds IPC latency, asynchronous completion, reset/recovery and weaker observability.

A simpler direct clock write may be rejected because it bypasses voltage safety, shared-rail arbitration, interconnect votes, firmware ownership or required intermediate frequencies. Never invent the required order: derive it from binding, OPP data, provider implementation and hardware specification.

## 6. Transition correctness and failure-first reasoning

A driver should explicitly answer:
- What if the firmware accepts a request but applies a lower level due to a thermal/power cap?
- What if a clock change succeeds but a regulator operation fails?
- What if a timeout occurs after firmware has already applied the request?
- What if suspend happens between request submission and completion?
- What if a CPU leaves the shared policy while a transition is in progress?
- What if the observed frequency is stale or unavailable?

For multi-step transitions, preserve a known-safe state and propagate errors. Do not update software's cached operating point merely because a command was sent. If the hardware cannot report actual frequency, document the estimate and its uncertainty.

### Concurrency and lifetime hazards

1. **Fast path versus slow path:** never allow concurrent .fast_switch and .target operations for one policy unless the core contract explicitly serializes them. Avoid sleeping locks, allocations with sleeping GFP flags, mailbox waits and regulator calls in fast context.
2. **Hotplug and shared masks:** a policy can span CPUs. Do not use a CPU number captured during init as a permanent representative; follow CPUFreq hotplug and policy locking rules.
3. **Remove versus async completion:** cancel/flush work, disable notification sources, synchronize callbacks and release firmware/clock resources only after no callback can dereference driver data.
4. **Suspend/resume stale cache:** software's cached current frequency can diverge from hardware or firmware during sleep. Resume must re-establish the target or verify state, not blindly skip a request because cached values compare equal.
5. **Partial failure:** clock, voltage, interconnect and firmware state can diverge. Recovery needs an explicit state machine, not a best-effort log message.

## 7. Source archaeology: a real resume bug

[Upstream commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7](https://github.com/torvalds/linux/commit/342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7), titled “cpufreq: Force passing target frequency to driver during resume”, explains that `policy->cur` preserved across suspend/resume can become stale. When the requested target equals the cached value, the core's equality fast path could skip the driver's .target() callback even though the hardware needed reprogramming. The fix introduces a force-target mechanism for the relevant target-based drivers without .get() readback.

- **Observed diff:** the core forces the next target callback in the specified resume case and changes policy-limit update bookkeeping.
- **Documented motivation:** stale cached state plus equality short-circuit prevented scaling logic from being updated.
- **Engineering interpretation:** a software cache is not authoritative hardware state across power-loss or firmware reinitialization.
- **Review evidence:** commit references the report/review thread at https://lore.kernel.org/linux-pm/20261027143725.3763827-1-zakbrightonknight@gmail.com/.
- **Backport caution:** inspect target branch structure and dependencies; do not cherry-pick the field rename without the surrounding core logic.

## 8. Debugging playbook

| Symptom | Evidence to collect | Likely fault domains |
|---|---|---|
| sysfs max changes but clock does not | policy limits, target trace, driver return, clock/firmware status | callback not invoked, firmware clamp, provider failure |
| frequency reads old value after resume | resume ordering, .get(), target callback, firmware state | stale policy cache or missing reprogram |
| fast switch reports 0 | callback trace, constraints, MMIO/firmware error | unsupported state, transient hardware fault |
| transition hangs | stack trace, completion, mailbox, clock/regulator lockdep | lost completion, deadlock, firmware timeout |
| only hotplug stress fails | policy masks, CPUHP trace, references, work cancellation | stale CPU/policy lifetime |
| audio XRUN coincides with DVFS | ALSA period trace, DSP clock, ICC vote, DMA latency | shared resource contention, not necessarily CPUFreq |

Use tracefs CPU frequency/limit events, dynamic debug, ftrace function graph around the driver's callback, regulator/clock debug summaries and firmware transport traces. Correlate all clocks on one timeline. A trace event saying a request was made is not proof the PLL locked or the DSP received bandwidth.

## 9. Runnable labs

### Lab A — Inspect a pinned source tree

```bash
git clone --depth 1 --branch v7.4-rc6 https://github.com/torvalds/linux.git linux-v7.4-rc6
cd linux-v7.4-rc6
git grep -n 'fast_switch\|target_index\|adjust_perf' -- drivers/cpufreq include/linux/cpufreq.h
git grep -n 'cpufreq_resume_policy\|force_target' -- drivers/cpufreq
sed -n '1,240p' Documentation/cpu-freq/cpu-drivers.rst
```

Expected: source locations for the callback contracts and resume target logic. Network access and a clone are required; no build is performed.

### Lab B — Userspace transition state-machine model

Save as `cpufreq_model.c`:

```c
#include <assert.h>
#include <stdio.h>

enum state { STABLE, REQUESTED, APPLIED, FAILED, RESUMING };
struct model { enum state state; unsigned int cached, actual, target; };

static int request(struct model *m, unsigned int target, int hw_ok)
{
    m->target = target;
    m->state = REQUESTED;
    if (!hw_ok) { m->state = FAILED; return -1; }
    m->actual = target;
    m->cached = target;
    m->state = APPLIED;
    return 0;
}

int main(void)
{
    struct model m = { STABLE, 1000, 1000, 1000 };
    assert(request(&m, 1500, 1) == 0);
    assert(m.actual == 1500 && m.cached == 1500);
    /* Simulate firmware/hardware changing while Linux is suspended. */
    m.actual = 800;
    m.state = RESUMING;
    /* Equal cached target must still be re-issued on resume. */
    assert(request(&m, 1500, 1) == 0);
    assert(m.actual == 1500);
    assert(request(&m, 1800, 0) == -1);
    assert(m.actual == 1500);
    puts("PASS: resume reissue and failed-request invariants");
    return 0;
}
```

Build/run:

```bash
cc -std=c11 -Wall -Wextra -Werror -O2 cpufreq_model.c -o cpufreq_model
./cpufreq_model
```

Expected output: `PASS: resume reissue and failed-request invariants`. This is a pedagogical model, not a model of every CPUFreq driver or a kernel test. It has not been executed in this run.

## 10. Validation strategy

- KUnit: test frequency-table selection, min/max clamping, state transitions, rollback and resume reissue logic in a factored helper where appropriate.
- KCSAN/lockdep: stress policy update against hotplug, governor stop and driver teardown.
- KASAN: exercise delayed completion and remove/unregister lifetime.
- Fault injection: fail each clock/regulator/firmware step independently; delay or drop completion; force firmware clamp; reset management firmware.
- kselftest: exercise policy sysfs and suspend/resume on supported hardware, checking requested bounds against independently available hardware readback.
- Tracing: correlate policy limits, target callback, transition completion, observed clock, scheduler capacity and audio period deadlines.
- HIL: repeat across voltage/temperature corners and shared-rail contention; do not substitute a synthetic model for electrical characterization.

## 11. Exercises

**Beginner**
1. Explain why .init() is per-policy rather than per-CPU.
2. Draw the governor → core → driver path for target_index.
3. Explain why fast_switch cannot wait for an SCMI response.

**Intermediate**
4. Add an error-injection point to the model for “clock succeeded, voltage failed”; define a safe rollback.
5. Compare frequency-table mapping with OPP-derived performance levels.
6. Design a suspend/resume test for a driver without reliable .get() readback.

**Advanced / Staff**
7. A firmware request times out but is applied later. Design token/state reconciliation so an older completion cannot overwrite a newer target.
8. CPU hotplug races with a shared-policy transition and deferred worker. Specify lock order, references and teardown sequence.
9. A DSP audio stream misses deadlines after CPUFreq succeeds. Design an experiment separating CPU capacity, DSP OPP, NoC bandwidth and DMA completion latency.
10. Compare direct MMIO, OPP/clock/regulator composition and firmware-owned arbitration for a multi-agent SoC. State which hardware facts are prerequisites for choosing.

## References

- [CPUFreq driver implementation guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/cpu-freq/cpu-drivers.rst)
- [CPUFreq core documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/pm/cpufreq.rst)
- [CPUFreq core source, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/cpufreq)
- [CPUFreq header, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/cpufreq.h)
- [OPP framework, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/opp)
- [SCMI performance protocol, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi)
- [Resume force-target fix](https://github.com/torvalds/linux/commit/342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7)
- [CPUFreq driver documentation, kernel.org v7.4-rc5 rendered copy](https://kernel.org/doc/html/v7.4-rc5/cpu-freq/cpu-drivers.html)

**Validation boundary:** source review and commit-diff inspection were performed for this lesson. No kernel build, module load, KUnit, kselftest, suspend/resume hardware run, CPU hotplug stress, firmware request or audio/DSP HIL experiment is claimed.
