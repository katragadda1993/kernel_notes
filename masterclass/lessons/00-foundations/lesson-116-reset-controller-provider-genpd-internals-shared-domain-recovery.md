# Lesson 116 — Reset-controller Providers and genpd Internals: Shared Domains, Dependency Ordering and Recovery

**Level:** Advanced / Senior / Staff  
**Source baseline:** Linux v7.4-rc6 (all implementation links below are release-pinned).  
**Prerequisite:** Lesson 115 (CCF provider internals), Lesson 114 (interconnect votes), and the driver lifecycle track. This lesson studies provider-side reset and generic power-domain behavior, not consumer API basics.

## Learning objectives

1. Implement and register a reset-controller provider using `reset_controller_dev` and `reset_control_ops`.
2. Explain reset IDs, firmware translation, shared versus exclusive reset semantics, and provider lifetime.
3. Trace genpd initialization, device attachment, subdomain dependencies and power-on/off callbacks.
4. Separate reset, power-domain, clock, regulator, interconnect and DMA ownership transitions.
5. Design safe recovery when firmware crashes or a shared domain collapses during active I/O.
6. Build a validation plan using KUnit, fault injection, PM tests, tracing, lockdep and hardware evidence.

## 1. Why these frameworks exist

A reset line and a power domain are different hardware resources. Reset establishes a device-internal state; a power domain controls whether a region can retain or lose power. A reset pulse cannot prove that a bus master has stopped issuing transactions. Powering off a domain cannot by itself prove that external DMA writes have drained.

**Documented history:** the reset-controller framework was introduced to give reset providers a common registration/consumer contract rather than requiring each consumer to manipulate provider registers. The framework source carries the 2013 Philipp Zabel/Pengutronix copyright. Generic PM domains were developed to model power islands and device dependencies across platforms; the public API is maintained in the PM-domain framework.

**Observed source behavior:** reset core tracks controller registrations and reset-control handles, translates firmware specifiers to controller IDs, and dispatches operations through provider callbacks. It uses SRCU to protect a consumer handle's controller pointer while a controller is unregistered. genpd tracks attached devices and subdomain relationships and calls provider power callbacks through runtime-PM/domain transitions.

**Engineering interpretation:** frameworks encode shared ownership and ordering. They do not magically supply missing silicon guarantees. A provider must document whether reset is self-clearing, whether status is readable, whether a domain can lose context, and what hardware acknowledgement proves safe power-off.

## 2. Architecture and data flow

```text
Consumer device / DSP / PCIe function
   | reset_control_get / runtime PM / device link
   v
Reset core                         PM core / genpd
   | reset_control_ops                 | genpd power_on/off
   v                                   v
Reset-controller provider          Power-domain provider
   | assert/deassert/status/reset      | isolation / retention / power switch
   +-------------------+---------------+
                       |
            clocks / regulators / ICC / firmware
                       |
              SoC power island / NoC
```

The dependency graph is not necessarily a single tree. A DSP may depend on a parent power island, an SRAM retention island, a reset controller, an interconnect path, clocks, regulators and a firmware service. Express supplier relationships using framework topology/device links where applicable; do not hide dependencies in arbitrary probe ordering.

## 3. Reset-controller provider implementation

Pinned source:
- [Reset core, drivers/reset/core.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/reset/core.c)
- [Provider API, include/linux/reset-controller.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/reset-controller.h)
- [Consumer API, include/linux/reset.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/reset.h)
- [Reset controller binding index](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/reset)

A provider embeds `struct reset_controller_dev`, supplies a `reset_control_ops` table and registers it after MMIO/resources are valid. The controller describes its owning device, number of reset lines, firmware node/cell count and optional translation callback. Default translation is a simple one-cell line index; sparse or encoded hardware IDs need an explicit translator with strict bounds checks.

Typical operations:
- `.assert(rcdev, id)`: drive the line into reset.
- `.deassert(rcdev, id)`: release reset.
- `.reset(rcdev, id)`: issue a pulse where hardware supports it.
- `.status(rcdev, id)`: report state only when the hardware can truthfully provide it.

Do not implement a fake `.status` by returning the last requested software state if firmware, another reset agent or hardware can change the line independently.

Registration path:
1. Map registers and acquire clocks/regulators required to access the reset block.
2. Initialize the provider lock and operation table.
3. Set `dev`, `owner`, `nr_resets` and firmware translation fields.
4. Call `devm_reset_controller_register()` or explicit register/unregister.
5. Consumers resolve firmware references; absent providers can produce deferred probe.
6. Unregister prevents new lookups and detaches outstanding handles safely; provider private state must remain valid until callbacks are excluded and unregister returns.

The reset core's SRCU-protected handle pointer is important: provider removal cannot simply free private state while a consumer is executing an operation. Device-managed registration simplifies normal detach, but it does not replace stopping asynchronous provider work or ensuring hardware access is valid during callbacks.

## 4. Shared and exclusive reset semantics

The consumer API distinguishes shared and exclusive handles. Shared reset controls coordinate users; they do not grant every consumer permission to force the physical line into reset while another user needs it deasserted. In the pinned core, shared deassert accounting and reset-trigger accounting are separate. A shared `reset_control_reset()` is not equivalent to asserting/deasserting an exclusive line, and the API documentation warns against mixing these protocols on one shared handle.

A particularly non-obvious rule: when a shared reset is asserted by one user, the physical line may remain deasserted because another user still holds it deasserted. The consumer must tolerate that its local state was not reset. Therefore, never use a shared reset as a substitute for exclusive recovery of a device whose state must be known.

Provider policy choices:
- **One reset ID per independently controllable line:** simple translation and independent ownership, but does not represent coupled hardware.
- **Grouped/compound reset semantics:** useful where hardware requires coordinated assertion; more complex ordering and rollback.
- **Firmware-mediated reset:** required when secure firmware owns the block; adds IPC failure, timeout and trust boundaries.

Bulk reset helpers provide ordering and rollback attempts for arrays, but rollback itself can fail. Inspect return paths; do not assume an all-or-nothing physical transaction.

## 5. genpd provider and domain graph

Pinned source:
- [genpd core, drivers/base/power/domain.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/base/power/domain.c)
- [genpd public API, include/linux/pm_domain.h](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pm_domain.h)
- [Runtime PM documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/runtime_pm.rst)
- [Device links documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/device_link.rst)
- [Power-domain DT binding index](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/power)

A provider initializes a `struct generic_pm_domain`, assigns power callbacks and policy/flags before `pm_genpd_init()`. Devices are attached using genpd provider mechanisms; subdomains model parent/child power dependencies. The genpd core coordinates device runtime PM, domain usage and dependency relationships. Provider callbacks implement the actual platform sequence: isolation, retention, power switch, status polling and restoration.

Important distinctions:
- `pm_genpd_init()` initializes a domain; it does not describe every device's clocks or reset sequence.
- `pm_genpd_add_device()` attaches a device; device-link behavior and attach flags affect supplier ordering.
- `pm_genpd_add_subdomain()` expresses a domain dependency; cycles and incorrect hierarchy are design errors.
- `GENPD_FLAG_IRQ_SAFE` is a strong promise: callbacks must not sleep. Never set it merely to make runtime PM appear faster.
- `GENPD_FLAG_ALWAYS_ON`, wakeup and attach/detach flags materially alter power policy; select only when hardware and system semantics justify them.

Power-off must be conditional on all relevant consumers being idle and the provider's hardware contract being met. A provider may need to save context before collapse and restore it before consumers resume. Context-loss state must be explicit; a successful power-on does not mean firmware, DMA rings or register programming survived.

## 6. Cross-framework sequencing: DSP + DMA + SRAM

A safe recovery state machine is:

```text
RUNNING
  -> QUIESCE_CLIENTS (stop new PCM/IPC submissions)
  -> STOP_DMA (terminate + synchronize; prove bus master idle)
  -> DRAIN_IRQ_WORK (mask/synchronize IRQ, cancel/flush deferred work)
  -> SAVE_OR_INVALIDATE_CONTEXT
  -> ASSERT_DEVICE_RESET (only with correct ownership)
  -> POWER_OFF / ISOLATE (only after outstanding accesses are impossible)
  -> POWER_ON / RESTORE_CLOCKS_AND_INTERCONNECT
  -> DEASSERT_RESET
  -> BOOT_FIRMWARE_AND_REBUILD_RINGS
  -> REVALIDATE_IPC_EPOCH
  -> RESTART_STREAMS or report XRUN
```

This is a design template, not a universal register sequence. Hardware may require reset before isolation, isolation before power removal, SRAM retention, or secure-firmware coordination. Follow the SoC specification and prove each transition.

**Failure-first cases**
1. **Reset while DMA is active:** the controller reset may not stop an independent bus master. If descriptors/payload are freed before DMA idle/IOMMU detach, stale writes can corrupt reused memory.
2. **Shared reset asserted by another consumer:** physical reset may not occur. Local recovery must not assume registers were reset; use exclusive ownership or a coordinated domain protocol.
3. **Domain power-off races runtime resume:** a consumer may begin register access while provider removes power. Supplier links, PM references and domain locks must serialize transitions.
4. **Firmware crashes during power transition:** a mailbox completion may never arrive. Bound waits, invalidate IPC epoch, avoid waiting forever while holding locks needed by recovery.
5. **Provider unbind with outstanding reset handles:** controller pointer and private state lifetime matter. Unregister synchronization must complete before freeing provider data.
6. **Parent domain collapses before child:** enforce subdomain dependencies and verify parent power reference accounting; do not assume Device Tree ordering alone serializes runtime transitions.

## 7. Concurrency, lifetime and error handling

- Do not hold a spinlock across regulator, clock, firmware RPC or sleeping status-poll operations.
- Provider callbacks may be called from PM paths with framework locks held. Avoid re-entering runtime PM or acquiring locks in reverse order.
- A reset register may be shared with unrelated lines; use a provider lock and masked read-modify-write only when register semantics permit it. Write-one-to-set/clear registers should not be treated as ordinary RMW.
- A timeout after issuing a power/reset command leaves hardware state uncertain. Read status if reliable; otherwise enter a conservative fault state and prevent consumers from accessing the block.
- Handle `-EPROBE_DEFER` distinctly from permanent errors. Do not convert it to success or silently omit a mandatory reset/domain.
- Unwind in reverse dependency order. Stop clients and DMA before releasing clocks, interconnect votes, regulators or provider MMIO.
- Device-managed resources handle ownership release, not asynchronous quiescence.

## 8. Lab A — Model a reset/domain state machine (userspace)

Create `reset_domain_model.c`:

```c
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

enum state { RUNNING, QUIESCED, DMA_IDLE, RESET_ASSERTED, DOMAIN_OFF, RESTORED };
struct model { enum state s; bool dma_active; bool irq_live; };

static int transition(struct model *m, enum state next)
{
    if (next == RESET_ASSERTED && (m->dma_active || m->irq_live))
        return -1;
    if (next == DOMAIN_OFF && m->s != RESET_ASSERTED)
        return -2;
    m->s = next;
    return 0;
}

int main(void)
{
    struct model m = { RUNNING, true, true };
    assert(transition(&m, RESET_ASSERTED) == -1);
    m.s = QUIESCED;
    m.dma_active = false;
    m.irq_live = false;
    assert(transition(&m, RESET_ASSERTED) == 0);
    assert(transition(&m, DOMAIN_OFF) == 0);
    puts("PASS: reset/domain ordering invariants");
    return 0;
}
```

Build/run:
```sh
cc -std=c11 -Wall -Wextra -Werror reset_domain_model.c -o reset_domain_model
./reset_domain_model
```
Expected output: `PASS: reset/domain ordering invariants`. This model checks only the stated software ordering rules; it does not model real DMA hardware, posted writes, reset pulse timing or PM-core locking.

## 9. Lab B — Inspect a real provider contract

From a Linux v7.4-rc6 source tree:
```sh
git checkout v7.4-rc6
git grep -n "reset_controller_register\|devm_reset_controller_register" -- drivers/reset
git grep -n "pm_genpd_init\|pm_genpd_add_subdomain" -- drivers
git grep -n "GENPD_FLAG_IRQ_SAFE" -- drivers
```
For a chosen provider, record: reset ID mapping, register semantics, callback sleepability, status source, timeout handling, power-on/off order, context-loss behavior and unregister path. Compare its DT binding with its implementation. Do not infer a hardware guarantee from a driver name.

## 10. Observability and validation

- Use `/sys/kernel/debug/pm_genpd/` where enabled, clock/reset debugfs where available, runtime-PM sysfs counters and provider-specific status registers.
- Trace runtime-PM and device power events; correlate reset assertion, DMA terminate/synchronize, IRQ synchronization and firmware epoch changes on one timeline.
- KUnit: test ID translation bounds, invalid reset IDs, provider callback error propagation, state transitions and unwind decisions. Keep framework-private static functions testable through a narrow internal seam rather than exporting production symbols solely for tests.
- Fault injection: allocation failure, provider registration failure, reset timeout, power-on timeout, firmware RPC timeout, failed rollback and deferred-probe loops.
- Stress: repeated runtime suspend/resume, system suspend, concurrent consumers, remove/unbind, DSP crash/restart and reset requests under I/O.
- Sanitizers: KASAN for stale provider state, KCSAN for shared register/state races, lockdep for lock ordering, DEBUG_OBJECTS/workqueue diagnostics for deferred work lifetime.
- Hardware proof: scope/measure reset pins and clocks where accessible; verify power-good/isolation acknowledgement and bus-master idle using documented status/counters. Software logs alone do not prove electrical sequencing.

## 11. Design trade-offs

| Design | Advantages | Costs / rejection reason |
|---|---|---|
| Linux directly owns reset and power switch | Low IPC latency, clear local observability | Invalid when secure firmware or another processor owns the resource |
| Firmware-mediated reset/power | Enforces secure ownership and cross-processor policy | IPC timeout, epoch, deadlock and recovery complexity |
| One genpd per physical island | Accurate collapse and dependency model | More topology and validation effort |
| Coarse domain for several islands | Simpler provider and fewer transitions | Wastes power, prevents independent runtime idle and can hide dependencies |
| Shared reset control | Supports coordinated consumers | Does not guarantee any one consumer can force reset |
| Exclusive reset control | Deterministic control | Requires explicit ownership and coordination with all affected clients |

An upstream design may reject a simpler private ioctl or ad-hoc register write because it bypasses established consumer accounting, device links, shared ownership, PM ordering and stable subsystem interfaces.

## 12. Exercises

**Beginner**
1. Explain why reset assertion and power-off are different operations.
2. Identify the reset ID translation path from a DT specifier to provider callback.
3. Explain why `-EPROBE_DEFER` is not a permanent probe failure.

**Intermediate**
4. Implement a bounds-checked reset translator for sparse hardware IDs.
5. Draw a parent/child genpd graph for DSP, SRAM and peripheral islands.
6. Specify reverse-order unwind when reset deassert succeeds but domain attachment fails.

**Advanced / Staff**
7. Design recovery for a DSP crash while cyclic DMA and RPMsg traffic are active. Define the exact proof required before freeing buffers.
8. Analyze a lock inversion between genpd power-off, firmware mailbox completion and a reset provider.
9. Propose KUnit plus fault-injection tests for a power-on timeout after partial isolation programming.
10. Compare direct reset ownership with secure-firmware mediation and state the evidence needed to choose.

## References

- [Reset core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/reset/core.c)
- [Reset controller API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/reset-controller.h)
- [Reset consumer API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/reset.h)
- [Generic PM domain core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/base/power/domain.c)
- [PM domain API, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pm_domain.h)
- [Runtime PM, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/runtime_pm.rst)
- [Device links, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/device_link.rst)

**Validation record:** The userspace model and source-inspection commands are instructional. They were not executed in this session. No kernel build, KUnit, PM test, reset waveform, firmware recovery, DMA/IOMMU or physical SoC validation is claimed. Local git blame and complete lore/subsystem review remain outstanding.
