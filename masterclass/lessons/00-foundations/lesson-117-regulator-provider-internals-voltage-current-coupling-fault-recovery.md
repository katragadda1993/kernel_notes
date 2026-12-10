# Lesson 117 — Regulator Provider Internals: Voltage/Current Constraints, Coupling, Notifications and Fault Recovery

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux v7.4-rc6; all kernel links are pinned to this tag.  
**Prerequisites:** Lessons 18 (consumer-side power resources), 114 (interconnect requests), 115 (CCF provider internals), 116 (reset/genpd provider lifecycle). This lesson focuses on regulator-provider implementation and the regulator core's constraint aggregation—not introductory consumer API usage.

## Learning objectives

1. Implement a regulator provider around `struct regulator_desc`, `struct regulator_ops` and `regulator_register()`.
2. Trace a consumer voltage/load request through regulator core constraints to provider callbacks.
3. Distinguish selector tables, linear ranges, list/map operations and hardware readback.
4. Explain shared supplies, coupled regulators, voltage balancing and safe transition ordering.
5. Handle enable counts, boot-on/always-on constraints, ramp delays, settling time and notifier events.
6. Design error handling for partial programming, I2C/regmap faults, brownout and provider removal.
7. Validate provider behavior with KUnit, fault injection, tracepoints and physical measurement.

## 1. Why provider correctness matters

A consumer asking for 0.9 V is expressing a constraint, not directly commanding a register. The regulator core must reconcile all active consumers, machine constraints, coupling requirements and provider capabilities. A provider translates the resulting legal operating point into hardware operations.

For a SoC audio/DSP island, an incorrect voltage transition can manifest as a DSP boot timeout, codec noise, DMA corruption or a reset that appears unrelated to power. The driver must not claim a voltage was applied merely because an I2C write returned success: the PMIC may reject, clamp, delay or asynchronously fault the transition.

**Documented framework contract:** the regulator API separates consumer handles from provider operations and machine constraints.  
**Source-observed behavior:** inspect the v7.4-rc6 regulator core and provider drivers linked below for exact call ordering and error propagation.  
**Engineering interpretation:** voltage, clock, interconnect, reset and DMA state must be treated as related but separately owned resources.  
**Hypothetical proposal:** a provider may add readback/recovery state if the target PMIC exposes trustworthy status; do not invent such status on hardware that lacks it.

## 2. Architecture and data flow

```text
Consumer A (DSP)      Consumer B (codec)       Consumer C (PCIe)
      |                      |                       |
      +---- regulator handle +-----------------------+
                             |
                    regulator core
             constraints / enable accounting /
              voltage requests / coupling /
                  notifier dispatch
                             |
                    regulator_ops
                             |
              PMIC driver / regmap / I2C-SPI
                             |
             buck / LDO / switch / GPIO enable
                             |
                   rail + board load
```

A regulator provider describes one output rail or controllable supply. A board may describe upstream supplies and coupling between rails. The provider owns register encoding, hardware-specific sequencing, ramp/settling characteristics and fault reporting. The core owns consumer-facing aggregation and common policy, subject to constraints and provider capabilities.

A regulator is not a clock: voltage transitions may require sleeping bus transactions and measurable settling time. Nor is a successful regulator request proof that a downstream block is out of reset or that its DMA engine is idle.

## 3. Source archaeology: APIs and call paths

Pinned implementation references:

- [Regulator core — drivers/regulator/core.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/regulator/core.c)
- [Provider API — include/linux/regulator/driver.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/driver.h)
- [Consumer API — include/linux/regulator/consumer.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/consumer.h)
- [Machine constraints — include/linux/regulator/machine.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/machine.h)
- [Regulator bindings](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/regulator)
- [Regulator driver documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/regulator.rst)
- [Regmap API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regmap.h)

Provider registration commonly builds a `regulator_desc` with name, supply name, voltage type, operations, owner and selector metadata; it then supplies a `regulator_config` containing device, init data, firmware node and regmap/private data. Registration returns a provider descriptor/handle that must be unregistered only after consumers and asynchronous provider work are quiesced.

A voltage request typically travels through the consumer API (for example `regulator_set_voltage()`) into regulator-core request bookkeeping and constraint resolution, then invokes provider operations such as `set_voltage`, `set_voltage_sel`, `list_voltage` or `map_voltage` according to the descriptor. Exact helper selection depends on which callbacks the provider implements. Inspect the v7.4-rc6 call sites rather than assuming every provider uses a selector table.

Enable/disable requests are reference-counted at the framework/provider boundary. A provider's `enable` callback should change hardware state only when the core's policy says a transition is needed. A consumer must balance its own enable/disable lifecycle; a provider must not treat an enable count as proof that the physical rail is healthy.

### Provider API design

- `struct regulator_desc`: stable identity and capability description; choose `n_voltages`, voltage type, operations and selector metadata consistently.
- `struct regulator_ops`: hardware implementation. Do not expose an operation the hardware cannot truthfully implement.
- `list_voltage` / `map_voltage`: translate between selector and microvolts. Validate selector bounds and avoid integer overflow.
- `set_voltage` / `set_voltage_sel`: program a legal target. A selector write is not equivalent to a physical voltage measurement.
- `get_voltage` / `get_voltage_sel`: report hardware state when the PMIC supports meaningful readback; do not return a cached requested value as measured reality.
- `enable`, `disable`, `is_enabled`: reflect actual control semantics, including GPIO or register polarity and always-on rails.
- `set_ramp_delay`, `set_voltage_time` or descriptor timing: communicate transition latency so consumers/core do not assume instantaneous stabilization.
- `set_load`: where supported, translate consumer load estimates into mode/efficiency policy. A load hint is not an exact current measurement.
- `regulator_register()` / managed registration helpers: register only after private state, regmap and parent resources are ready; unregister after work and consumers are detached.

## 4. Voltage selection, constraints and coupled rails

Voltage tables may be discrete, linear or range-based. A provider must ensure that every accepted selector maps to a legal voltage and that rounding never silently crosses a hardware limit. Board constraints can narrow the electrical range further. A consumer's min/max interval is not permission to choose any voltage if another consumer or coupled rail imposes a stricter constraint.

**Coupling example:** two rails share a PMIC constraint: rail B must not exceed rail A by more than a documented delta. A request to raise B may require raising A first; lowering A may require lowering B first. The regulator core's balancing/coupling machinery exists to coordinate such relationships. Do not duplicate this policy with ad-hoc consumer writes.

Two designs:

| Design | Benefits | Costs / why simpler may be rejected |
|---|---|---|
| Independent regulator requests | Straightforward per-rail driver; local reasoning | Incorrect if rails are electrically coupled; transient violations can occur during sequencing |
| Core-visible coupling/constraints | Shared requests can be balanced centrally | More topology/configuration and validation; provider/board data must accurately describe hardware |
| Consumer manually writes PMIC registers | Can prototype quickly | Bypasses aggregation, ownership, notifiers and other consumers; usually unsuitable for upstream |
| Firmware/PMIC sequencer owns rail policy | Can coordinate protected/shared power resources | IPC failure, observability and rollback complexity; use when ownership really belongs to firmware |

Never infer coupling from rail names. Use PMIC data sheet and board schematic. Record documented minimum/maximum voltage, allowed delta, ramp rate, startup delay, load and fault behavior.

## 5. Failure-first engineering scenarios

1. **I2C write succeeds but rail does not settle:** distinguish bus transaction completion from power-good/voltage stability. If no reliable readback exists, state that limitation and follow the PMIC's documented timing.
2. **Two consumers race voltage requests:** regulator-core serialization/aggregation is essential; test simultaneous min/max updates and release. A provider must not keep private stale target state that contradicts the core's chosen point.
3. **Partial multi-register update:** if voltage selector is changed but mode/current-limit programming fails, the rail may be in a mixed state. Define a bounded recovery/readback policy; do not blindly restore old bits if another consumer changed them.
4. **Brownout while DSP DMA is active:** voltage fault notification is not itself DMA termination. Quiesce submissions, stop/synchronize DMA and IRQs, invalidate firmware epoch and only then reset/reuse buffers according to hardware guarantees.
5. **Provider unbind with notifier/work pending:** unregister and drain asynchronous work before freeing private state. devres does not automatically synchronize arbitrary work or callbacks.
6. **Suspend/resume with boot-on rail:** boot-on, always-on, system-sleep and runtime-PM semantics differ. Verify who owns the rail and whether the PMIC retains state; do not disable a shared supply just because one consumer suspends.
7. **Enable GPIO changes while regulator register access is in flight:** serialize provider operations and define lock ordering; never hold a spinlock across I2C/regmap operations that can sleep.

## 6. Error handling, concurrency and lifetime

- Propagate `-EPROBE_DEFER` for missing upstream supplies/provider dependencies; do not silently substitute a fake voltage.
- Validate selector and microvolt arithmetic with checked bounds. Reject impossible ranges instead of returning a nearby value outside constraints.
- Bound PMIC status polling. A timeout after programming leaves state uncertain; mark the rail faulted or use documented readback/recovery.
- Do not call sleeping regulator operations from hard IRQ or CCF enable callbacks. Defer work to a suitable context.
- Establish lock order among regulator provider mutex, regmap/I2C adapter, PM callbacks, reset and firmware IPC. Avoid calling back into runtime PM while holding a lock required by resume.
- Notifier callbacks must not assume they can perform arbitrary regulator changes recursively. Keep callback work minimal and defer complex recovery.
- On remove: prevent new consumer operations through correct device dependencies, cancel/flush provider work, unregister notifier sources, unregister regulator, then release regmap/private memory in the framework-prescribed order.
- Never equate regulator disable with safe memory reclamation: a rail may power off a device while DMA or posted transactions remain outstanding unless the bus master was quiesced first.

## 7. Lab A — Voltage table and constraint checker

Save as `rail_check.py`:

```python
#!/usr/bin/env python3
VOLTAGES_UV = [800_000, 850_000, 900_000, 950_000, 1_000_000]

def choose(min_uv, max_uv):
    legal = [v for v in VOLTAGES_UV if min_uv <= v <= max_uv]
    if not legal:
        raise ValueError("no supported selector in requested interval")
    return legal[0]

cases = [(825_000, 925_000), (960_000, 1_020_000)]
for lo, hi in cases:
    try:
        print(f"{lo}..{hi} -> {choose(lo, hi)} uV")
    except ValueError as e:
        print(f"{lo}..{hi} -> REJECT: {e}")
```

Run: `python3 rail_check.py`

Expected output:
```text
825000..925000 -> 850000 uV
960000..1020000 -> 1000000 uV
```

This model demonstrates discrete selector selection only. It does not model regulator-core aggregation, coupled rails, PMIC registers, ramp time, electrical tolerance or measured voltage. It was not executed in this session.

## 8. Lab B — inspect real provider implementations

From a Linux v7.4-rc6 source checkout:

```sh
git checkout v7.4-rc6
git grep -n "regulator_register\|devm_regulator_register" -- drivers/regulator
git grep -n "set_voltage_sel\|list_voltage\|map_voltage" -- drivers/regulator
git grep -n "regulator_set_voltage\|regulator_enable" -- drivers
```

Choose one PMIC driver and write down: voltage encoding, selector bounds, register access width, regmap error propagation, enable polarity, ramp/settling behavior, fault flags, notifier path and remove ordering. Compare its DT binding and the PMIC datasheet. These commands are a lab recipe, not a claimed execution.

## 9. Observability and validation strategy

- Use regulator summary/debugfs where configured, regulator trace events available in the target kernel, PMIC status registers and board-level voltage measurement. Debugfs is diagnostic, not a stable ABI.
- Correlate regulator request, provider register write, power-good, clock rate, reset, genpd transition, DMA queue/IRQ and audio period timestamps.
- KUnit: selector bounds, range intersection, rounding, invalid IDs, callback error propagation and state-machine rollback. Test helpers without exporting private production symbols solely for tests.
- Fault injection: regmap read/write failure, I2C NACK, timeout, allocation failure, registration failure, notifier storm and failed rollback.
- Concurrency: simultaneous consumers, enable/disable against suspend, provider remove with pending work, coupled-rail requests and notifier re-entry.
- Sanitizers: KASAN for stale private data; KCSAN for shared state; lockdep for provider/PM/I2C lock ordering.
- Hardware: measure ramp and settle times over voltage/load/temperature; verify power-good and brownout behavior with the documented PMIC test method. Do not infer electrical safety from software return codes.

## 10. Exercises

**Beginner**
1. Explain the difference between requested voltage, selected voltage and measured rail voltage.
2. Describe why `list_voltage()` and `map_voltage()` must agree.
3. Explain why regulator enable counts are not a hardware-health indicator.

**Intermediate**
4. Implement a selector mapper that rejects overflow, invalid ranges and unsupported voltage gaps.
5. Draw the call path from two consumers' requests to provider programming; identify where the common target is selected.
6. Design an error unwind when voltage programming succeeds but enable fails.

**Advanced / Staff**
7. A DSP rail browns out during cyclic DMA. Specify the ordering needed to stop memory corruption and restore firmware/IPC safely.
8. Two coupled rails receive opposite voltage requests concurrently. Explain how you would validate core balancing and prove no transient violates the PMIC constraint.
9. A provider reports the requested voltage from a cache even when regmap readback fails. Review the semantic error and propose an honest ABI/diagnostic behavior.
10. Compare direct PMIC register access from a consumer with a regulator-core provider. Discuss multi-client correctness, latency, power, maintainability and upstream acceptance.

## References

- [Regulator core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/regulator/core.c)
- [Regulator provider API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/driver.h)
- [Regulator consumer API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/consumer.h)
- [Regulator machine constraints, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/machine.h)
- [Regulator documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/regulator.rst)
- [Regulator DT bindings, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/regulator)
- [Regmap API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regmap.h)

**Validation record:** The Python model and source commands are instructional and were not executed. No kernel build, PMIC driver test, KUnit, lockdep, voltage measurement, brownout injection, audio/DSP test or physical SoC validation is claimed. Full local git blame and complete regulator-subsystem lore archaeology remain outstanding.
