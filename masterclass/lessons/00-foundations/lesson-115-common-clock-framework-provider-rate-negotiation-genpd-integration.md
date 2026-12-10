# Lesson 115 — Common Clock Framework Provider Internals, Rate Negotiation and genpd Integration

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux v7.4-rc6.  
**Prerequisite:** Lesson 18 (consumer-side clocks, resets, regulators and PM sequencing) and Lesson 114 (interconnect voting). This lesson deliberately extends provider internals rather than repeating consumer API basics.

## Learning objectives

1. Trace a consumer rate request through CCF core to provider clk_ops.
2. Explain prepare/enable accounting, parent topology, orphan clocks and rate propagation.
3. Design determine_rate, round_rate, set_rate and set_parent behavior against real hardware constraints.
4. Reason about shared PLLs, fractional dividers, glitchless muxes and firmware-owned resources.
5. Keep CCF, genpd, runtime PM, regulators, resets and interconnect votes as distinct lifetimes.
6. Build a provider validation plan using debugfs, tracepoints, KUnit, fault injection and hardware measurements.

## 1. Why provider internals matter

A consumer can request a rate successfully yet fail to produce the expected pin frequency. The provider may round the request, select another parent, share a PLL with other consumers, or report a logical rate that differs from a measured output. The consumer API is portable; the provider owns hardware topology and constraints.

CCF separates framework policy/accounting from provider register programming. That is useful only if provider callbacks describe actual hardware constraints and rollback behavior.

**Documented behavior:** CCF maintains clock prepare/enable accounting and coordinates topology/rate changes.  
**Observed source behavior:** provider callbacks are invoked through struct clk_ops after framework rate/parent calculations.  
**Engineering interpretation:** a provider is a hardware-contract boundary; inaccurate rate tables or incomplete rollback can break unrelated audio, USB, PCIe or storage consumers.

## 2. Data flow

    consumer clk_set_rate()
             |
             v
    CCF core: validate / determine best rate
             |
             +--> parent propagation / constraints
             |
             v
    provider clk_ops:
      determine_rate / round_rate
      set_parent / set_rate
             |
             v
    PLL / mux / divider / gate registers
             |
             v
    lock / stabilization / readback
             |
             v
    resulting clock-tree rates

Requested rate, rounded rate, programmed rate, framework-reported rate and measured output frequency are different observables.

## 3. Provider callback contracts

Pinned sources:
- [include/linux/clk-provider.h, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/clk-provider.h)
- [CCF core, drivers/clk/clk.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/clk/clk.c)
- [CCF documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/clk.rst)

### 3.1 round_rate versus determine_rate

round_rate is a simpler provider response to a requested rate and parent rate. determine_rate can evaluate parent choices and communicate a selected parent/rate through struct clk_rate_request. A mux with multiple parent PLLs often needs the richer decision because the best divider depends on the selected parent.

A rate calculator must not return a mathematically attractive value the hardware cannot generate. Include legal parent rates, divider encodings, fractional numerator/denominator constraints, VCO limits, output limits, duty-cycle constraints, shared-PLL consumers and firmware reservations. Jitter/tolerance constraints must come from documented hardware requirements.

### 3.2 set_rate and set_parent

The provider programs the chosen configuration in a hardware-safe sequence. A PLL may require factor programming, bounded lock wait, and a mux switch only after the new source is valid. The exact order must come from the SoC documentation; do not invent delays or lock bits.

If programming partially succeeds and a later step fails, decide whether the previous configuration can be restored. If rollback is impossible, report failure accurately and leave hardware in a documented safe state. Register writes completing is not proof that the clock is usable.

### 3.3 Callback context

Prepare operations may sleep; enable operations are designed for atomic context and must not sleep. Do not put a mutex, regulator operation, firmware RPC or long PLL-lock poll in an enable callback. Follow the callback context contract in the pinned provider header.

## 4. Topology and shared resources

A clock topology is not always a simple hardware tree. Multiple logical outputs may share one PLL; a mux may have several parents; firmware may own a source used by Linux devices.

| Design | Benefit | Cost / risk |
|---|---|---|
| Model shared PLL explicitly | CCF can reason about common parent and rate propagation | Accurate topology and constraints are harder; one request can affect siblings |
| Hide PLL behind independent fixed-rate outputs | Simple consumer view | Misrepresents coupling, blocks valid optimization or permits impossible simultaneous rates |

Prefer truthful topology over deceptive simplicity. A shared PLL should not be modeled as independent if changing it changes every output.

Parent-switch hazards include glitches, unavailable parents during suspend/reset, unbalanced references, descendant rate changes and firmware changing a shared source outside Linux. Define ownership and coordination rather than assuming external changes are visible.

## 5. SoC integration: audio DSP + PCIe + interconnect

Imagine an audio PLL feeding I2S MCLK and DSP clocks, while PCIe/storage use a separate fabric clock. A 48-kHz stream may require a codec-specific MCLK multiple. DSP firmware transitions may request a different core OPP. PCIe link operation may require a stable reference clock through low power.

Design rules:
1. Model shared PLLs and muxes truthfully.
2. Keep audio sample-rate constraints separate from DSP compute-frequency policy.
3. Coordinate OPP/voltage changes through the owning OPP/devfreq/clock integration; do not manipulate regulator voltage from a clock gate callback.
4. Keep interconnect votes separate from clock rates. A faster core cannot fix a saturated NoC.
5. Preserve clocks needed for reset/status access and completion observation.
6. Before gating a DMA clock, stop submissions, drain/terminate DMA, synchronize IRQ/work and establish hardware idle.

## 6. CCF and genpd are separate state machines

CCF owns clock prepare/enable references and rate/parent topology. genpd owns power-domain transitions and device/domain relationships. Regulators own supply constraints; reset controllers own reset operations; runtime PM tracks device usage and callbacks.

A runtime-resume callback may need to acquire supplies/clocks, power or attach the domain, deassert reset after prerequisites, restore registers/firmware, restore interconnect/OPP policy, then expose the device. Exact ordering varies by provider and hardware. Inspect the actual genpd provider and device-link graph.

Pinned sources:
- [PM domains API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pm_domain.h)
- [genpd core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/pmdomain/core.c)
- [Runtime PM core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/base/power/runtime.c)
- [Regulator core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/regulator/core.c)
- [Reset core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/reset/core.c)

## 7. Failure-first engineering

### A. Shared PLL retune while another client streams
An audio consumer requests a new rate while another peripheral depends on the same PLL. Determine whether CCF can propagate the change, whether topology exposes coupling, and whether hardware switches glitchlessly. Successful clk_set_rate is not proof that an external codec accepted the clock.

### B. PLL lock timeout after partial programming
The provider writes new factors but lock never arrives. Can it restore old factors? Is the old source still running? Is the mux still on the old parent? Define bounded timeout, readback, rollback and error propagation. Never claim rollback if hardware cannot guarantee it.

### C. Runtime suspend races with rate change
Identify which layer serializes the operation, whether the provider is powered and whether the consumer holds a PM reference. CCF's internal lock is not a device runtime-PM reference.

### D. Provider remove while consumers remain
Provider unbind can invalidate handles or leave consumers deferred. Device links, provider registration lifetime and consumer references must prevent use-after-free. Managed resources alone do not prove callbacks have drained.

### E. Firmware changes a clock behind Linux
If firmware owns a PLL/mux, Linux's cached rate may be stale. Define supported ownership and synchronization. Do not read undocumented registers or assume firmware changes are detectable.

### F. Reset during active DMA
A clock provider cannot gate a bus clock merely because a consumer dropped a logical enable reference while DMA remains active. DMA quiescence, IRQ synchronization and reset ordering belong to the device lifecycle.

## 8. Error handling and common mistakes

- Returning a rate that is close mathematically but not encodable.
- Omitting a shared PLL from the parent graph.
- Sleeping in enable/disable callbacks.
- Unbounded PLL lock polling.
- Switching mux before the new parent is stable.
- Ignoring set_parent failure after rate calculation.
- Treating framework rate as physical pin measurement.
- Retuning a shared PLL without evaluating sibling consumers.
- Gating clocks before DMA/IRQ/firmware producers are quiesced.
- Treating genpd, regulator and CCF references as one counter.

## 9. Observability and experiments

Read-only inspection (availability depends on configuration):

    cat /sys/kernel/debug/clk/clk_summary
    find /sys/kernel/tracing/events/clk -maxdepth 2 -name enable -print 2>/dev/null

For each transition record requested rate, selected parent, rounded rate, resulting framework rate, lock duration, error code and safely measured output frequency. Correlate with audio XRUNs, PCIe link events, DSP logs, PM tracepoints and interconnect votes. Use a frequency counter/oscilloscope only at a documented accessible test point.

KUnit ideas:
- Exhaustively test divider selection across supported parent/rate tables.
- Test overflow and boundary conditions in fractional arithmetic.
- Test impossible requests and deterministic tie-breaking.
- Inject provider callback failures and verify state restoration.
- Test shared-PLL constraints with multiple synthetic consumers.

Hardware validation:
- Repeated rate changes during stream start/stop.
- Suspend/resume at each supported parent.
- Lock-timeout/reset injection where safe.
- Simultaneous audio plus PCIe/storage workload.
- Provider unbind only on a disposable test platform after consumers are safely removed.

## 10. Runnable userspace lab: integer divider planner

Save as clock_plan.py:

    parents = [800_000_000, 600_000_000]
    dividers = range(1, 257)
    targets = [12_288_000, 24_576_000, 49_152_000]

    for target in targets:
        choices = []
        for parent in parents:
            for div in dividers:
                actual = parent // div
                choices.append((abs(actual - target), parent, div, actual))
        error, parent, div, actual = min(choices)
        ppm = error * 1_000_000 // target
        print(f"target={target} parent={parent} div={div} "
              f"actual={actual} error_ppm={ppm}")

Run: python3 clock_plan.py

Expected output: three deterministic lines reporting target, selected parent, divider, integer actual rate and integer ppm error. This is not a CCF emulator and does not model VCO limits, fractional dividers, jitter, shared consumers or glitchless switching. The lab was not executed.

## 11. Exercises

### Beginner
1. Explain why prepare may sleep but enable may not.
2. Distinguish requested, rounded, framework-reported and measured rates.
3. Explain why a shared PLL must appear in topology.
4. Find provider callback definitions in the pinned header.

### Intermediate
1. Implement divider selection with overflow-safe arithmetic and explicit tie-breaking.
2. Add parent selection and compare round_rate-style with determine_rate-style planning.
3. Specify safe PLL programming/mux ordering from a hypothetical documented register specification.
4. Draw dependencies for I2S, codec MCLK, DSP core, reset, PM domain and interconnect.

### Advanced / Staff
1. Design shared-PLL policy for two audio interfaces with incompatible rate families. Compare exclusive rate constraints, separate PLLs and firmware arbitration.
2. A PLL update times out after factor programming. Define rollback, error propagation and how consumers learn effective state.
3. Provider removal races a consumer runtime-resume rate request. Design device-link, lifetime and locking rules.
4. Propose KUnit and hardware experiments distinguishing CCF accounting bugs from mux glitch or PLL lock failure.
5. Explain why a clock provider must not terminate consumer DMA to make its gate operation succeed.

## 12. Source archaeology checklist

Inspect the pinned CCF core/header for clk_ops invocation, rate request and parent selection, prepare/enable counts, orphan handling and descendant propagation. Lesson 18 established consumer-side sequencing; this lesson adds provider callback semantics and shared topology. Specific SoC rationale requires provider history, binding, datasheet and maintainer review. No proprietary hardware history is inferred.

## 13. References

- [CCF docs, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/clk.rst)
- [Clock provider API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/clk-provider.h)
- [CCF core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/clk/clk.c)
- [Clock API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/clk.h)
- [genpd core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/pmdomain/core.c)
- [Runtime PM](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/base/power/runtime.c)
- [Lesson 18 — consumer power sequencing](lesson-18-clocks-resets-regulators-runtime-pm-system-sleep-power-sequencing.md)
- [Lesson 114 — interconnect voting](lesson-114-linux-interconnect-framework-qos-bandwidth-voting-runtime-pm.md)

**Validation status:** Python lab is instructional and not executed. No kernel build, provider implementation, KUnit, lockdep, clock trace, PLL measurement, audio stream, PCIe test or physical SoC validation is claimed.
