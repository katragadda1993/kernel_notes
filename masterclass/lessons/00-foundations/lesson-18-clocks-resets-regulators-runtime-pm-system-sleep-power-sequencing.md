# Lesson 18 — Clocks, Resets, Regulators, Runtime PM, System Sleep and Device Power Sequencing

**Track:** driver engineering, SoC integration, power/performance engineering  
**Duration:** 60–75 minutes  
**Pinned source baseline:** Linux **v7.4-rc5**  
**Previous lesson:** [Lesson 17 — IRQ domains, threaded IRQs, MSI/MSI-X and safe teardown](lesson-17-interrupt-subsystem-irq-domains-threaded-msi-affinity-teardown.md)

> The lesson explains v7.4-rc5 source/API behavior. The external module in the lab was compiled against Debian 6.12.107 headers on a Linux 6.18.64 host. This is a compile/API check against those headers, not a v7.4-rc5 build or hardware validation.

## Learning objectives

By the end, you should be able to:

1. Separate the responsibilities of CCF, regulator, reset-controller, genpd, runtime PM and system sleep.
2. Explain clock prepare versus enable and select the correct clock API.
3. Acquire supplies/clocks, request rates/voltage constraints and balance enable references.
4. Choose shared versus exclusive reset semantics and follow hardware-specific timing.
5. Implement runtime suspend/resume with balanced usage references, autosuspend and error unwind.
6. Decide when DEFINE_RUNTIME_DEV_PM_OPS() and pm_runtime_force_suspend()/pm_runtime_force_resume() are appropriate.
7. Model supplier/consumer ordering with firmware dependencies, device links and power domains.
8. Preserve wakeup, DMA, firmware IPC, audio and PCIe state across power transitions.
9. Debug probe deferral, clock leaks, regulator imbalance, domain collapse, resume failures and PM races.

**Learning-path coverage:** Path 2 (driver engineering), Path 3 (hardware/SoC integration), Path 4 (debugging/performance) and Path 6 (architecture/upstream archaeology). This is a required power-lifecycle checkpoint in the driver capstone.

## 60–75 minute plan

| Time | Topic |
|---|---|
| 00–08 | Rails, clocks, resets, domains and interconnect votes |
| 08–18 | CCF: clock tree, prepare/enable, rate and parent changes |
| 18–27 | Regulators and reset controllers |
| 27–40 | Runtime PM: usage count, callbacks and autosuspend |
| 40–49 | System sleep, wake IRQs, genpd and device links |
| 49–60 | Audio/DSP and PCIe case studies; debugging |
| 60–75 | Lab, fault injection and exercises |

## 1. Why power management is a driver-correctness problem

A peripheral is not simply “on” or “off”. Its ability to accept MMIO, DMA or interrupts can depend on several independently managed resources:

- **Regulator/rail:** supplies voltage/current to a block or PHY.
- **Clock:** provides a functional, bus, reference, interface or audio sample clock.
- **Reset:** holds a block in a known state while power/clock topology changes.
- **Power domain:** switches or retains a group of blocks, often including isolation and save/restore sequencing.
- **Interconnect path:** may require a bandwidth/latency vote before a block can sustain traffic.
- **Firmware/remote processor:** may own or coordinate a DSP, modem, security engine or controller power state.
- **Wake source:** may need an always-on interrupt or retained supply while the datapath is off.

The driver must coordinate resources without bypassing their frameworks. Writing a clock-gate register from a peripheral driver, toggling a regulator shared with another consumer, or collapsing a domain that boot firmware still uses can break unrelated devices.

~~~text
                   device / consumer driver
                            |
          +-----------------+-------------------+
          |                 |                   |
       CCF clock         regulator           reset control
          |                 |                   |
     clock provider     PMIC/provider       reset provider
          |                 |                   |
          +-----------------+-------------------+
                            |
                    generic power domain
                            |
                  interconnect / OPP vote
                            |
                 SoC fabric and power hardware

        runtime PM coordinates when the consumer may suspend
        system PM coordinates suspend-to-RAM/hibernate ordering
        device links and firmware dependencies coordinate suppliers
~~~

### Documented design history

- The regulator framework is designed for SoC systems and separates consumer, regulator-driver, machine-constraint and userspace interfaces. Its documentation explicitly accounts for shared supplies and the safety consequences of incorrect voltage/current programming.
- CCF centralizes clock topology, rate propagation, parent selection and enable reference counts instead of requiring each SoC peripheral driver to manipulate clock-controller registers.
- Runtime-PM documentation, maintained by Rafael J. Wysocki and Alan Stern, describes per-device active/suspended state, usage accounting, callbacks and synchronization with system-wide sleep.
- Generic PM domains provide a common model for groups of devices that share power switches and sequencing. Device links and firmware-derived dependencies extend ordering beyond the simple parent/child tree.

**Engineering interpretation:** frameworks make resource ownership explicit. They do not know every peripheral's private “DMA is idle”, “DSP firmware stopped touching SRAM”, “codec PLL is locked” or “wake detector is armed” condition. The device driver/subsystem must establish those conditions before power is removed.

## 2. Framework responsibilities

| Framework/object | What it controls | Typical consumer API |
|---|---|---|
| CCF clock | Frequency source, mux, divider, gate, parent tree | devm_clk_get(), clk_prepare_enable(), clk_set_rate() |
| Regulator | Voltage/current supply and enable state | devm_regulator_get(), regulator_enable(), regulator_set_voltage() |
| Reset controller | Reset line or pulse | devm_reset_control_get_optional_exclusive(), reset_control_deassert() |
| genpd | Shared power island and domain sequencing | Firmware-described power-domains; PM domain core attaches it |
| Runtime PM | Whether one device is currently needed | pm_runtime_resume_and_get(), pm_runtime_put_autosuspend() |
| System PM | System suspend/hibernate transition | dev_pm_ops system callbacks |
| Device link | Supplier/consumer dependency and PM ordering | device_link_add() where firmware links are insufficient |
| Interconnect | Fabric bandwidth/latency request | icc_set_bw(), icc_put() |
| OPP | Supported operating points and voltage/frequency combinations | OPP helpers and subsystem integration |

A clock is not a power domain. A regulator is not a reset. A runtime-PM usage reference is not a clock-enable reference. Each has a distinct owner and balancing rule.

## 3. Common Clock Framework

### 3.1 Clock tree model

A clock provider registers clock hardware (struct clk_hw) and operations. A consumer obtains a struct clk using its device and connection ID. The framework resolves the connection from firmware/board description and maintains shared topology and reference counts.

~~~text
xo_19m2
  |
  +-- pll_audio
  |     |
  |     +-- mclk_div ---- codec MCLK
  |     +-- i2s_bclk ---- I2S controller BCLK
  |
  +-- pll_sys
        |
        +-- axi_div ----- audio/DSP register bus
        +-- dma_clk ----- DMA controller
~~~

A consumer asks for a functional clock by name and does not manipulate provider registers directly. A device can have multiple inputs: bus, core, ref, mclk, pclk, bclk or pll_ref. Those names are part of the firmware/driver contract.

### 3.2 Prepare versus enable

The CCF separates two phases because some clock operations may sleep:

- clk_prepare()/clk_unprepare() are sleepable and may perform provider-specific preparation.
- clk_enable()/clk_disable() are designed for atomic-safe enable/disable operations and must not sleep.
- clk_prepare_enable() performs prepare then enable; clk_disable_unprepare() reverses it.

A normal platform-driver runtime callback is sleepable unless the device was explicitly marked IRQ-safe. That makes clk_prepare_enable() appropriate in a normal runtime-resume callback. Do not call it from a hard IRQ handler or while holding a spinlock.

~~~c
priv->clk = devm_clk_get(dev, "core");
if (IS_ERR(priv->clk))
        return dev_err_probe(dev, PTR_ERR(priv->clk), "core clock\n");

ret = clk_prepare_enable(priv->clk);
if (ret)
        return dev_err_probe(dev, ret, "enable core clock\n");

/* Device is powered and clocked. */

clk_disable_unprepare(priv->clk);
~~~

devm_clk_get() releases the handle on detach; it does not automatically balance an enable reference acquired manually. The driver must disable/unprepare before detach.

### 3.3 Rate and parent changes

- clk_get_rate() — current framework-reported rate.
- clk_round_rate() — ask for a realizable rate.
- clk_set_rate() — request a rate; the framework may propagate changes to parents according to flags/provider capabilities.
- clk_set_parent() — request a different parent where supported.
- clk_rate_exclusive_get()/clk_rate_exclusive_put() — prevent incompatible rate changes while a consumer requires an exclusive rate contract.

For audio, do not assume a requested 12.288 MHz MCLK is exactly available. Check the achieved rate and derive supported sample-rate families from the actual clock tree. A provider may round a request, reject it or change a parent. Do not program codec/DSP dividers using the requested value if the framework reports a different rate.

### 3.4 Managed enabled-clock helpers: an important trap

devm_clk_get_enabled() combines managed acquisition with clk_prepare_enable() and automatically disables/unprepares on driver detach. It is useful when the clock should remain enabled for the entire bind lifetime.

It is usually **not** the right abstraction for a clock that runtime-PM callbacks turn off and on. If runtime suspend calls clk_disable_unprepare() and devres later performs another disable/unprepare, the enable count can become unbalanced. For runtime-gated clocks, obtain a managed handle with devm_clk_get() and explicitly balance prepare/enable in PM callbacks.

The same principle applies to regulators: devm_regulator_get_enable() is a managed enable for a probe/bind-lifetime requirement; if the supply must be toggled by runtime PM, use a regulator handle and explicitly balance regulator_enable()/regulator_disable() in callbacks.

Pinned source: [include/linux/clk.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/clk.h), [drivers/clk/clk.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/clk/clk.c), [clock framework documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/clk.rst).

## 4. Regulator framework

A regulator consumer obtains a named supply, for example vdd, vdda, vddio, vdd-phy or vcore. The regulator core tracks shared consumers and machine constraints; a driver should not directly write PMIC registers.

~~~c
priv->vdd = devm_regulator_get(dev, "vdd");
if (IS_ERR(priv->vdd))
        return dev_err_probe(dev, PTR_ERR(priv->vdd), "get vdd\n");

ret = regulator_set_voltage(priv->vdd, 900000, 950000); /* microvolts */
if (ret)
        return dev_err_probe(dev, ret, "set vdd voltage\n");

ret = regulator_enable(priv->vdd);
if (ret)
        return dev_err_probe(dev, ret, "enable vdd\n");

/* ... */
ret = regulator_disable(priv->vdd);
~~~

The actual voltage request must come from the device specification and board constraints. Do not copy a nominal voltage from another board or assume the same silicon SKU uses the same rail. Shared rails may remain on while one consumer suspends because another consumer still needs them.

regulator_set_load() can communicate expected load where supported. Bulk APIs help when a device has multiple supplies and hardware ordering/rollback semantics match. regulator_enable()/disable() are reference-counted framework operations, not raw GPIO toggles.

Optional supplies must be treated deliberately. devm_regulator_get_optional() may return -ENODEV for a genuinely absent optional supply; propagate -EPROBE_DEFER and other errors. Never treat every error as “optional means absent”.

Pinned source: [regulator consumer documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/power/regulator/consumer.rst), [consumer header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/regulator/consumer.h), [regulator core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/regulator/core.c).

## 5. Reset-controller framework

Reset controllers represent reset lines or reset pulses. A consumer normally obtains a reset control by connection ID:

~~~c
priv->rst = devm_reset_control_get_optional_exclusive(dev, "core");
if (IS_ERR(priv->rst))
        return dev_err_probe(dev, PTR_ERR(priv->rst), "get core reset\n");

ret = reset_control_deassert(priv->rst);
if (ret)
        return dev_err_probe(dev, ret, "deassert core reset\n");

/* During a hardware-safe shutdown sequence: */
ret = reset_control_assert(priv->rst);
~~~

- **Exclusive reset:** one consumer owns the reset control and may assert/deassert according to the provider/hardware contract.
- **Shared reset:** multiple consumers share a reset line. A consumer must not unilaterally assert a line that another consumer still needs; shared APIs have different semantics and are not interchangeable with exclusive control.
- **Optional reset:** absence may be represented by NULL; still propagate deferred-probe and real provider errors.

The reset framework does not know whether a particular block requires its clock to be running while reset is asserted, whether the rail must be stable for a minimum interval, or whether a PHY needs a reference clock before deassert. Those are hardware specification requirements.

Pinned source: [reset-controller documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/reset.rst), [reset API header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/reset.h), [reset core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/reset/core.c).

## 6. Hardware power sequence and error unwind

A common sequence for a block whose firmware contract says “powered off and held in reset at probe” is:

### Resume

1. Ensure the parent power domain/supplier is active.
2. Enable required regulator rails and wait for provider/hardware settling as specified.
3. Prepare and enable clocks; set/verify rates if needed.
4. Deassert reset after required clocks and supplies are stable.
5. Wait for ready/PLL-lock/status indication using a bounded timeout.
6. Restore register context, firmware state, mailbox routing and DMA configuration as required.
7. Enable interrupt sources and publish the device as operational.

### Suspend

1. Stop new subsystem requests (ALSA stream start, network queue, block request, user command).
2. Stop peripheral request generation and DMA descriptor fetch; wait for hardware idle.
3. Stop or park DSP/firmware workers and synchronize mailbox/remoteproc callbacks.
4. Mask and acknowledge device interrupt sources; synchronize IRQ/thread/work callbacks.
5. Save context that will be lost.
6. Assert reset if required by the hardware design.
7. Disable/unprepare clocks in reverse dependency order.
8. Disable regulators only when this consumer no longer needs them; shared consumers may keep the rail on.
9. Allow genpd/supplier framework to collapse the shared domain when all dependent consumers have released it.

**Do not copy this order blindly.** Some reset controllers require a clock to assert reset; some PHYs require reset asserted before a rail is removed; some devices require a retention voltage or always-on reference clock. The datasheet, binding and provider implementation determine the correct sequence.

A failed resume must reverse every successfully acquired stage. If regulator enable succeeds but clock enable fails, disable the regulator. If clock enable succeeds but reset deassert fails, disable the clock and then the rail. Do not mark the runtime-PM device active until hardware is usable.

A failed suspend is more subtle. If regulator-disable fails after reset was asserted and the clock was disabled, the PM core regards the callback as failed and the device as still active. The driver must restore a usable active state or otherwise keep software/hardware state consistent; it must not report success while resources are half-powered.

## 7. Runtime PM state machine

Runtime PM is per device. The core tracks whether runtime PM is enabled/allowed, runtime status, a usage counter, active children and pending transitions. The driver uses helpers rather than editing those fields directly.

~~~text
             pm_runtime_resume_and_get()
       +--------------------------------------+
       |                                      v
  SUSPENDED ------------------------------> ACTIVE
       ^                                      |
       |                                      | usage count reaches 0
       |              autosuspend delay       v
       +------------------------------- SUSPENDING
                                             |
                                      callback success
                                             v
                                         SUSPENDED
~~~

The PM core serializes a device's runtime suspend/resume callbacks. The driver must still protect its own state against IRQ, DMA, firmware and subsystem producers.

### 7.1 Correct usage-reference pattern

~~~c
ret = pm_runtime_resume_and_get(dev);
if (ret < 0)
        return ret;

/* Device is runtime-active: MMIO and device-specific operations are safe. */
ret = program_device(priv);

pm_runtime_mark_last_busy(dev);
pm_runtime_put_autosuspend(dev);
return ret;
~~~

pm_runtime_resume_and_get() increments the usage count only if resume succeeds. This avoids a common error with pm_runtime_get_sync(): get_sync() leaves the usage count incremented even when the resume callback fails, so callers must balance the reference with pm_runtime_put_noidle() on that error path. Prefer pm_runtime_resume_and_get() for ordinary checked acquisition.

The put side is not a clock operation. It releases a runtime-PM usage reference and may schedule an idle/autosuspend transition. Do not use it as a substitute for clk_disable_unprepare() or regulator_disable().

### 7.2 Autosuspend

~~~c
pm_runtime_set_autosuspend_delay(dev, 250); /* milliseconds */
pm_runtime_use_autosuspend(dev);
pm_runtime_enable(dev);
~~~

After a completed operation:

~~~c
pm_runtime_mark_last_busy(dev);
pm_runtime_put_autosuspend(dev);
~~~

The delay trades power against resume latency and wakeup frequency. A short delay can cause repeated PLL/firmware reloads; a long delay can waste power. Autosuspend is not a guarantee that a callback runs at the exact deadline.

### 7.3 Initial state is a hardware contract

Runtime PM starts disabled and the default status is generally suspended, but that status does not prove the physical block is actually powered off. Before enabling runtime PM, set the status to match hardware:

- If firmware leaves the device active, set active before enabling runtime PM and ensure the driver owns/balances resource references it will later disable.
- If firmware leaves it powered off and reset, set suspended, enable runtime PM, then call pm_runtime_resume_and_get() to execute the resume callback.

Do not call pm_runtime_set_active() merely to silence an error. A wrong initial state can make the PM core skip the first resume callback or allow suspend while hardware is still active.

### 7.4 Runtime callbacks and context

~~~c
static int demo_runtime_resume(struct device *dev)
{
        /* May sleep for an ordinary, non-IRQ-safe device. */
        return power_on_sequence(dev_get_drvdata(dev));
}

static int demo_runtime_suspend(struct device *dev)
{
        /* DMA/firmware/subsystem users must already be quiesced. */
        return power_off_sequence(dev_get_drvdata(dev));
}

static DEFINE_RUNTIME_DEV_PM_OPS(demo_pm_ops,
                                 demo_runtime_suspend,
                                 demo_runtime_resume,
                                 NULL);
~~~

DEFINE_RUNTIME_DEV_PM_OPS() supplies runtime callbacks and uses pm_runtime_force_suspend()/pm_runtime_force_resume() for system sleep. It is appropriate when the same low-power sequence is valid for runtime PM and system sleep. If system sleep requires different wake, retention, firmware or reset behavior, provide explicit system-sleep callbacks instead.

Do not mark a device IRQ-safe with pm_runtime_irq_safe() if callbacks need sleepable regulator calls, clock prepare/unprepare, mutexes or slow reset-controller transactions. IRQ-safe runtime PM changes callback context constraints; it is not a performance switch.

### 7.5 API call-path walkthrough

For a checked runtime reference:

1. The driver calls pm_runtime_resume_and_get(dev).
2. The inline helper calls __pm_runtime_resume(dev, RPM_GET_PUT) and undoes the usage increment with pm_runtime_put_noidle() if resume fails.
3. The runtime-PM core serializes the transition in drivers/base/power/runtime.c; it checks device state, parent/supplier dependencies and pending transitions before invoking the selected subsystem/driver runtime-resume callback.
4. The callback enables resources in device-specific order. Only after successful callback completion does the PM core regard the device as runtime-active and the helper return success.

For autosuspend:

1. pm_runtime_mark_last_busy() records the last activity time.
2. pm_runtime_put_autosuspend() decrements the usage reference and requests an idle/autosuspend decision with the delay.
3. The PM core checks usage count, active children, policy and timing; rpm_suspend() eventually invokes the selected runtime-suspend callback.
4. If the callback fails, the device remains runtime-active from the PM core's perspective. The driver must have restored or preserved a usable hardware state.

Subsystem callback selection matters: PM domain, device type, class, bus, then driver callback. A genpd callback may wrap or supersede a driver callback depending on subsystem integration; inspect the actual device's PM callback chain rather than assuming the driver's callback is the only code executed.

For clocks, clk_prepare_enable() composes prepare and enable. The clock core resolves the consumer handle to the provider's clk_core/clk_hw, serializes topology/rate operations and calls provider operations such as .prepare, .enable, .disable, .unprepare, .determine_rate or .set_rate as appropriate. Regulator and reset consumer APIs similarly enter their framework cores and call registered provider operations.

Pinned source: [runtime PM documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/power/runtime_pm.rst), [runtime PM helpers](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pm_runtime.h), [PM core implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/power/runtime.c).

## 8. System sleep, wakeup and device ordering

System suspend/hibernate is not simply “call every runtime_suspend callback”. The PM core coordinates a multi-phase transition. Suspend-side callbacks generally run from children toward suppliers/parents; resume-side callbacks restore parents/suppliers before children. Phases include .prepare(), .suspend(), .suspend_late(), .suspend_noirq(), .resume_noirq(), .resume_early(), .resume() and .complete(). The callback selected depends on the device's PM domain, bus, class/type and driver.

Noirq phases have stricter context/interrupt constraints. Do not call a sleepable regulator or clock-prepare API there unless the framework/provider contract explicitly permits it.

For a simple device whose runtime callbacks are valid for system sleep, DEFINE_RUNTIME_DEV_PM_OPS() is often the right starting point. A wake-capable controller may need to configure wake detection, arm a wake IRQ, keep an always-on rail/clock, preserve retention context, disable remote wake when policy disallows it and restore state before children/users can access the device.

Typical wake helpers include device_init_wakeup(), dev_pm_set_wake_irq() and corresponding cleanup. A wake IRQ may be routed through an always-on controller/domain; it must not depend on a clock/power island that the driver turns off.

### Supplier/consumer ordering

An audio controller can consume a clock from a separate clock-controller device, a regulator from a PMIC, a reset from another controller, a power domain from a genpd provider and an interconnect path from a NoC provider.

Device links model supplier/consumer dependencies. DL_FLAG_PM_RUNTIME can make runtime-PM supplier/consumer relationships explicit; autoremove flags control link lifetime. fw_devlink may create links from firmware references, but drivers must still verify the supplier graph and avoid duplicate/incorrect links.

A consumer must not access supplier registers before the supplier is ready. Probe deferral and device-link PM ordering are related but distinct:

- -EPROBE_DEFER says the supplier/provider is not ready for probe yet.
- A device link/PM dependency orders runtime and system transitions after devices are bound.

Avoid duplicating domain control inside the consumer if genpd already owns the domain switch. A driver may still manage its private clock, reset and rail within the domain.

pm_runtime_barrier() is useful when pending runtime-PM work must complete before teardown/state transition. pm_runtime_disable() prevents further runtime-PM callbacks after producers have stopped. Neither helper stops DMA or firmware by itself.

Pinned source: [device PM basics](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/pm/devices.rst), [device links](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/device_link.rst), [PM domain API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pm_domain.h), [genpd core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pmdomain/core.c).

## 9. SoC integration case studies

### 9.1 Audio controller + codec + DSP

Consider a SoC audio pipeline with an I2S/TDM controller, DMA engine, codec, DSP and shared interconnect:

- The controller's bus clock allows register access; its bit clock/sample clock drives the serial link.
- The codec may require analog, digital and I/O rails plus an MCLK/PLL sequence.
- The DSP may sit in a separate power domain and use SRAM/mailbox/remoteproc services.
- The DMA controller may share a bus clock and interconnect path with other masters.
- The codec's jack/wake detector may require an always-on rail and wake IRQ while the audio datapath is suspended.

Before runtime suspend, ALSA/ASoC must stop new stream operations, DMA must stop at a safe boundary, DSP/firmware must acknowledge idle, and mailbox callbacks must be drained. Only then may the controller assert reset or gate clocks. A DSP crash/reset path must not race a power transition that makes its mailbox inaccessible.

On resume, the device may need: domain active → rails stable → reference/bus clocks enabled → reset deasserted → PLL lock → firmware boot/handshake → DMA state restored → interrupt source enabled → PCM path ready. The exact order is hardware-specific.

**Do not call pm_runtime_put_autosuspend() while DMA or firmware can still touch buffers/registers.** A PM usage reference prevents autosuspend while an operation is active; DMA ownership and firmware completion still need their own protocols.

A power/clock issue can look like an ALSA XRUN, but an XRUN does not by itself prove a PM failure. Check register accessibility, actual MCLK/BCLK, codec rail, DSP handshake, DMA pointer/IRQ and userspace wake latency separately.

### 9.2 PCIe and USB shared domains

The merged [clock/power-domain fixes for v7.4](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d) provide a concrete example:

- Qualcomm Glymur PCIe and PCIe PHY domains use collapse voting because they are shared with other masters, including domains enabled by boot firmware.
- USB and USB PHY domains use retention-on power states to preserve configuration and fix host-controller resume.
- Samsung Exynos AudioSubsystem clock-provider probe propagates -EPROBE_DEFER from required input clocks.
- Exynos5 sub-CMU clock-controller probe resumes the device before resource access and defers until required power domains are available.

The diff adds per-domain collapse_ctrl/collapse_mask values for PCIe GDSCs and changes USB GDSC capability from OFF/ON to RET/ON. Exynos changes correct provider readiness and resource-access ordering.

**Engineering impact:** a consumer must not assume it is the only owner of a power domain. A PCIe controller may be shared with PHY/tunnel logic or firmware-managed masters. A USB controller may need retention rather than full collapse. A consumer should express dependencies through frameworks rather than writing GDSCR/collapse-vote registers itself.

### 9.3 Interconnect and OPP votes

A device can be powered and clocked but still fail at high throughput because the fabric bandwidth vote is too low. Interconnect requests (icc_set_bw()) and OPP frequency/voltage coordination are performance constraints, not substitutes for runtime-PM references.

For a DSP/audio workload, a low interconnect vote can cause FIFO starvation even if the I2S bit clock is correct. For PCIe/NVMe, insufficient fabric bandwidth may appear as throughput regression. Increase votes only around the workload and release them when idle, following subsystem integration.

## 10. Concurrency, lifetime and error handling

- The PM core serializes runtime callbacks for a device, but it does not automatically stop an IRQ, DMA engine, remote processor or user request.
- Hold a runtime-PM usage reference while performing MMIO or an operation that requires the block powered.
- Do not call pm_runtime_resume_and_get() while holding a lock needed by the runtime-resume callback; that creates a self-deadlock.
- Do not call a sleeping clock/regulator/reset API under a spinlock or from hard IRQ context.
- Runtime PM and system sleep coordinate through PM-core barriers and device callbacks; driver-owned work must be synchronized with the transition.

### Teardown order

1. Stop new ALSA/net/block/userspace requests and unregister/mark the interface unavailable.
2. Prevent new runtime-PM gets from driver-owned producers.
3. Stop DMA requests and descriptor fetch; wait for hardware idle.
4. Stop firmware/remoteproc producers and drain mailbox/callback paths.
5. Mask/ack device IRQ sources and synchronize hard/threaded IRQs and deferred work.
6. Bring the device to a safe reset/power state while required clocks/rails remain available.
7. Disable runtime PM and balance usage references/autosuspend policy established in probe.
8. Allow devres to release handles/mappings only after no callback can use them.

pm_runtime_disable() does not stop DMA or firmware. synchronize_irq() does not stop a peripheral from asserting a new interrupt. devm_* releases resource handles, but does not prove hardware is quiescent.

| Symptom | Likely cause | First checks |
|---|---|---|
| Probe sees -EPROBE_DEFER forever | Supplier/provider never binds or wrong firmware reference | Deferred-probe reason, provider error, phandle/cell names, device links |
| Clock WARN “already disabled” | Enable reference balanced twice or managed-enabled clock mixed with runtime PM | devm_clk_get_enabled(), devres order, PM callbacks |
| MMIO reads 0xffffffff after resume | Domain/clock/reset sequence incomplete or bus access blocked | genpd state, clock summary, reset state, mapping, interconnect/firewall |
| Device resumes but audio is silent | PLL/codec rail/DSP firmware not restored or BCLK/MCLK wrong | Actual rate, regulator state, firmware handshake, DMA pointer/IRQ |
| Suspend fails intermittently | Active DMA/firmware/child usage or regulator/reset error | Runtime usage, child devices, PM tracepoints, callback return |
| USB/PCIe fails after system resume | Domain collapsed instead of retained/shared-voted | Power-domain state, link training, controller context, wake routing |
| pm_runtime_get_sync() error leaks usage count | Caller forgot pm_runtime_put_noidle() | Prefer pm_runtime_resume_and_get() or balance explicitly |

## 11. Debugging workflow

~~~sh
DEV=/sys/bus/platform/devices/DEVICE
cat "$DEV/power/control"
cat "$DEV/power/runtime_status"
cat "$DEV/power/runtime_active_time"
cat "$DEV/power/runtime_suspended_time"
cat "$DEV/power/autosuspend_delay_ms" 2>/dev/null || true
cat "$DEV/power/wakeup" 2>/dev/null || true
~~~

Useful debugfs views when enabled:

~~~sh
cat /sys/kernel/debug/clk/clk_summary
cat /sys/kernel/debug/regulator/regulator_summary 2>/dev/null || true
find /sys/kernel/debug -maxdepth 3 -iname '*genpd*' -o -iname '*power*domain*'
~~~

Tracepoint names/configuration vary by kernel configuration. Discover what the running kernel exposes before enabling events:

~~~sh
find /sys/kernel/tracing/events/power -maxdepth 2 -type f -name enable -print 2>/dev/null
find /sys/kernel/debug/tracing/events/power -maxdepth 2 -type f -name enable -print 2>/dev/null
~~~

Correlate device-PM callback start/end and runtime idle/suspend/resume events with driver logs, IRQ events, DMA completion and firmware mailbox traces. A clock summary or runtime_status alone does not prove physical rail voltage or PLL lock.

## 12. Lab: power-sequence model and compile-only platform driver

[Lab directory](lesson-18-power-management-lab/README.md)

The lab contains:
- power_sequence_model.c: deterministic userspace model for supplier references, regulator/clock/reset order, autosuspend, DMA activity, system wake and injected resume failures.
- lesson18_pm_demo.c: illustrative platform driver using optional clock/regulator/reset handles, runtime-PM callbacks and DEFINE_RUNTIME_DEV_PM_OPS(). Its compatible string is fictional; it is for compilation/source study only.
- runtime_pm_observer.sh: read-only runtime-PM sysfs observer.
- Makefile and validation.log.

~~~sh
cd lesson-18-power-management-lab
make KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 all
./power_sequence_model
./runtime_pm_observer.sh /sys/bus/platform/devices/DEVICE
~~~

The module is built, not loaded. Do not add the fictional compatible string to a real board's Device Tree. The model does not emulate the PM core, real clocks, regulators, reset hardware or genpd.

Expected model output ends with:

~~~text
PASS: system suspend powers device off but retains independent wake IRQ
PASS: system resume restores supplier and device before disarming wake IRQ
SUMMARY: 0 failure(s)
~~~

## 13. Debugging scenarios

### A — Audio controller registers read 0xffffffff after idle

1. Check runtime_status and PM trace events.
2. Confirm the consumer acquired a runtime-PM reference before MMIO.
3. Check genpd supplier readiness and device links.
4. Check bus/core clock enable counts and actual rates.
5. Check regulator/reset sequencing; verify reset deassert only after required rails/clocks stabilize.
6. Check interconnect/firewall state and whether the device may access the register window.
7. Add a bounded read of a documented side-effect-free ID/status register after resume; do not probe unknown offsets.

### B — Clock framework warns during driver unbind

1. Search for both devm_clk_get_enabled() and explicit clk_disable_unprepare().
2. Draw acquisition/release order, including devres LIFO actions.
3. Identify whether runtime suspend already dropped the enable reference.
4. Replace bind-lifetime managed enable with a plain managed handle if runtime PM owns enable/disable.
5. Stress autosuspend against repeated bind/unbind with lockdep and PM debug enabled.

### C — DSP firmware crashes during runtime suspend

1. Prove the command queue is stopped and no new mailbox request can arrive.
2. Wait for firmware idle/ack with a bounded timeout.
3. Drain RPMsg/mailbox callbacks and synchronize remoteproc stop/reset.
4. Stop DMA and verify no outstanding device writes.
5. Only then gate DSP clocks or power domain.
6. On resume, restore shared memory/vring state and re-establish IPC before exposing audio.

### D — USB host controller or PCIe link fails after suspend

1. Determine whether the domain is shared with PHY/tunnel/firmware masters.
2. Check retention versus collapse configuration and collapse-vote state.
3. Verify clocks/reset are restored before controller register access.
4. For PCIe, check PHY reference clock, PERST#, LTSSM/link training and config-space accessibility.
5. For USB, check PHY retention, controller context and wakeup routing.
6. Compare against exact upstream provider fix and board firmware contract.

## 14. Exercises

### Beginner

1. Explain the difference between clk_prepare_enable() and clk_enable().
2. Why is regulator_enable() not interchangeable with pm_runtime_resume_and_get()?
3. Draw a three-step resume and reverse suspend sequence for a simple I2C controller.
4. Explain why pm_runtime_set_active() must reflect the real hardware state.

### Intermediate

1. Implement a runtime-PM usage-reference wrapper for register access and prove every error path balances the reference.
2. Add a second optional regulator and use a bulk API only if board sequencing requirements permit it.
3. Add a wake IRQ and explain which rail/domain must remain powered while the functional block is off.
4. Build a supplier/consumer device-link graph for an audio controller, clock provider, PMIC, reset controller and DSP power domain.

### Advanced / senior-staff

1. Design runtime PM for a cyclic DMA audio engine whose DSP firmware can issue asynchronous mailbox requests. Specify locks, usage references, completion, timeout, IRQ and remove ordering.
2. A regulator disable fails after reset assertion and clock disable. Design a rollback policy that leaves PM-core state and physical state consistent.
3. Two PCIe controllers share a PHY/power domain and boot firmware leaves one master active. Explain why independent consumer power_off() calls are unsafe and how provider collapse voting should model shared ownership.
4. An IRQ-safe device uses a clock provider whose prepare operation sleeps. Explain why marking the device IRQ-safe is invalid and how to restructure the callback path.
5. Propose KUnit/fault-injection tests for every power-on stage, autosuspend race, system-sleep wake and repeated bind/unbind.

## 15. Knowledge check

1. Which clock phase may sleep: prepare or enable?
2. What does pm_runtime_resume_and_get() do on failed resume?
3. Why is a managed enabled clock often unsuitable for a runtime-gated clock?
4. What must happen before asserting reset and disabling the bus clock while DMA is active?
5. What system-sleep callbacks does DEFINE_RUNTIME_DEV_PM_OPS() use?
6. How are -EPROBE_DEFER and device-link PM ordering different?
7. Why can a regulator remain enabled after one consumer runtime-suspends?
8. Which framework should own a shared power-domain collapse decision?

## References (pinned to v7.4-rc5)

- [CCF documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/clk.rst)
- [Clock API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/clk.h)
- [Clock core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/clk/clk.c)
- [Regulator consumer documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/power/regulator/consumer.rst)
- [Regulator core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/regulator/core.c)
- [Reset documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/reset.rst)
- [Reset API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/reset.h)
- [Reset core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/reset/core.c)
- [Runtime PM documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/power/runtime_pm.rst)
- [Runtime PM header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pm_runtime.h)
- [Runtime PM core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/base/power/runtime.c)
- [Device PM basics](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/pm/devices.rst)
- [Device links](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/device_link.rst)
- [PM domain API](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/pm_domain.h)
- [genpd core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pmdomain/core.c)
- [Interconnect framework](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/interconnect.rst)
