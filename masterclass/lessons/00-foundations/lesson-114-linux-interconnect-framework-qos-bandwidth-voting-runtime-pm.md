# Lesson 114 — Linux Interconnect Framework: QoS Paths, Bandwidth Voting and Runtime-PM Coupling

**Baseline:** Linux v7.4-rc6 (all kernel links below are release-pinned).  
**Level:** Intermediate → advanced → staff.  
**Prerequisite:** Lessons 109–113 (DMA API, DMAengine, provider lifecycle, reliability and bandwidth characterization).

## Learning objectives

By the end, you should be able to:
1. Explain why a device driver asks for a fabric path rather than programming a global NoC register.
2. Trace consumer `icc_get()/of_icc_get()`, `icc_set_bw()`, aggregation and provider `set()` operations.
3. Distinguish average and peak bandwidth requests, path aggregation, tags and provider-specific QoS policy.
4. Describe DT topology, provider nodes, links and consumer path names without inventing a universal node-ID scheme.
5. Integrate bandwidth votes with stream start/stop, runtime PM, clocks and error unwind.
6. Debug a missing vote, failed provider update, suspend/resume regression and multi-client contention.
7. Design KUnit, trace and hardware experiments that separate framework behavior from actual fabric guarantees.

## Why this subsystem exists

Modern SoCs connect CPU clusters, DRAM controllers, multimedia engines, PCIe, display, DSP and peripheral controllers through multi-hop interconnect fabrics. A client may have adequate local DMA throughput but still stall at a shared NoC link or memory controller. Historically, many platforms encoded fabric-specific register programming in individual drivers or vendor power-management code. That couples consumers to topology and provider details and makes shared-resource arbitration difficult.

The Generic System Interconnect Framework provides a common consumer/provider contract. The consumer describes a source-to-destination path and a bandwidth request; the provider translates aggregated requests into platform-specific hardware policy. The framework does **not** define a universal QoS register layout, scheduler, hard real-time guarantee or exact frequency response.

**Documented contract:** the interconnect API expresses average and peak bandwidth in kB/s. Requests are aggregated along nodes on the path and provider callbacks apply constraints. See the release-pinned API documentation and implementation below.

## Architecture and data flow

```text
Consumer driver (camera / audio / PCIe / storage)
    | of_icc_get(dev, "name") or icc_get(src_id, dst_id)
    v
struct icc_path: ordered nodes + per-node consumer requests
    | icc_set_bw(path, avg_kBps, peak_kBps)
    v
Interconnect core: update request -> aggregate node requests
    | provider callbacks (implementation-defined aggregation/set)
    v
Provider driver: translate to fabric-specific QoS / clock / vote
    v
NoC / crossbar / memory-controller hardware
```

A path is not necessarily one physical wire. It is a logical route through provider-defined nodes. Several consumers may traverse common nodes; aggregation ensures a node sees combined requests. The provider decides how the aggregate maps to hardware. A path vote is intent, not proof that every transfer will receive a bounded service latency.

## API and call-path walkthrough

### Acquiring a path

Typical DT consumer:
```c
struct icc_path *mem_path;

mem_path = devm_of_icc_get(dev, "dma-mem");
if (IS_ERR(mem_path))
    return dev_err_probe(dev, PTR_ERR(mem_path),
                         "failed to get DMA memory path\n");
```

The binding names the consumer-side path in its `interconnect-names` property. A missing provider may produce `-EPROBE_DEFER`; do not convert every error into success. Optionality is a platform/design decision. A NULL path can represent a disabled framework or absent optional path in APIs whose documented contract says so; error pointers still require `IS_ERR()` handling.

For non-managed lifetime, use `of_icc_get()`/appropriate getter and pair with `icc_put()`. Managed helpers simplify release but do not automatically choose correct runtime bandwidth or PM policy.

### Updating bandwidth

```c
/* Units: kB/s, not bytes/s and not bits/s. */
ret = icc_set_bw(path, avg_kBps, peak_kBps);
if (ret)
    return ret;
```

Pinned core implementation: [drivers/interconnect/core.c at v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/interconnect/core.c). The core updates each request along the path, aggregates node requests, emits trace events and applies constraints. On failure, it restores the prior request values and attempts to reapply the old aggregate. The original error is returned. That rollback attempt is not proof that physical hardware is in a known state if a provider partially programmed hardware before failing; inspect provider semantics and hardware readback/rollback capability.

`avg_bw` represents sustained average demand; `peak_bw` expresses peak demand. The exact provider interpretation and conversion to frequency/QoS levels are provider-specific. Do not simply set peak equal to average without considering burstiness and platform policy.

### Enable, disable and release

`icc_enable()` makes the retained request participate again; `icc_disable()` removes it from aggregation while preserving the last requested values for re-enable. `icc_put()` releases the path and its constraints. These are distinct from runtime PM and clock enable. A disabled interconnect path does not mean a DMA engine is stopped, and a runtime-suspended device does not automatically prove all fabric requests were removed.

## Consumer lifecycle pattern

The exact ordering depends on the device and platform. A defensible pattern is:

1. Acquire path during probe; handle defer and optional-path semantics explicitly.
2. At stream start, acquire/activate runtime-PM resources and clocks in the order required by the provider/platform.
3. Establish bandwidth vote before enabling traffic that needs it.
4. Start DMA/peripheral only after all required resources are ready.
5. On failure, stop any partially started engine, drop vote, clocks and PM references in reverse acquisition order.
6. On stream stop, quiesce device traffic first, then lower/clear the vote, then release clocks/PM as policy requires.
7. On system suspend, ensure clients have quiesced or retained required wake traffic; resume restores clocks/provider state and votes before restarting traffic.

Do not blindly call `icc_set_bw()` from hard IRQ or while holding a spinlock: framework operations can take mutexes and invoke provider operations that may sleep. Move policy changes to a suitable process/work context.

### Example: ALSA cyclic PCM + DSP

A PCM stream may read/write DRAM through a DMA controller while DSP firmware also accesses shared memory. The audio driver can request a memory path based on channels, rate, sample width, buffering and expected bus traffic. A separate DSP consumer may hold another vote. The core aggregates both requests at shared nodes. The provider may translate the aggregate to interconnect clock levels or QoS registers.

Important: PCM payload rate is only a starting estimate. Read/write amplification, interleaving, cache policy, DSP accesses, burst shape and competing masters affect actual fabric demand. Period callbacks are not evidence that a bandwidth vote was sufficient; correlate XRUNs with fabric counters and latency.

### Example: PCIe or NVMe

PCIe DMA can generate bursty traffic to/from DRAM. A peak vote can communicate burst demand, while average vote captures sustained throughput. The provider may choose a fabric operating point. It cannot guarantee PCIe completion latency if arbitration, DRAM refresh, another master or link-level flow control dominates.

## Device Tree and provider topology

Inspect the exact binding for the SoC provider and consumer. The framework uses provider-defined node IDs and links; those IDs are not globally portable. A consumer commonly has:
```dts
interconnects = <&fabric MASTER_PORT &fabric SLAVE_PORT>;
interconnect-names = "dma-mem";
```

This is schematic only: real phandles, cell counts, IDs, path names and required properties must come from the target SoC binding/schema. Validate with `make dtbs_check` using the correct DT schema tree. Never copy IDs from a different SoC family.

## Provider responsibilities

Provider drivers register a topology of nodes/links and implement provider operations that apply aggregated requests. A provider may program QoS priorities, bandwidth limits, clock levels, regulator/frequency dependencies or firmware-mediated votes. Some providers use a remote power manager. The framework cannot infer undocumented firmware behavior.

Compare two designs:

- **Provider-specific policy:** map aggregate average/peak demand to a small number of hardware levels. Easier to validate and often aligns with hardware capability, but can overprovision or quantize performance.
- **Fine-grained dynamic policy:** calculate operating points from workload and fabric counters. Potentially better energy efficiency, but adds control-loop stability, oscillation, sampling latency and reproducibility concerns.

The framework deliberately keeps consumer drivers from hardcoding provider registers. A seemingly simpler direct register write bypasses shared aggregation and can overwrite another client's requirement.

## Runtime PM, clocks and failure handling

The interconnect vote, clock state, runtime-PM usage count and DMA ownership are separate resources. Maintain an explicit unwind ledger. If vote programming fails, do not start traffic that depends on the vote unless the platform explicitly documents a safe fallback. If clearing a vote fails during stop, report/record the failure and consider whether keeping a conservative high vote is safer than dropping it; policy is platform-specific.

Do not lower bandwidth before hardware is quiescent. Conversely, retaining a high vote after a failed stream can waste power and prevent low-power states. Use runtime-PM callbacks and provider semantics to decide whether votes are retained, disabled or restored across suspend. Verify resume ordering: provider clocks/register context may be lost while consumer state still remembers a vote.

## Concurrency, lifetime and non-obvious failure-first analysis

1. **Concurrent clients:** two devices update paths sharing nodes. Framework locking serializes relevant updates, but provider hardware programming and firmware acknowledgements may fail or be delayed. Never assume the caller's request equals the final node aggregate.
2. **Suspend racing with stream start:** PM transitions and bandwidth updates can cross. Serialize lifecycle at the consumer and ensure the provider is operational before applying a vote.
3. **Partial provider failure:** provider writes one QoS register and fails on the next. Core request rollback cannot necessarily reverse side effects. Provider should implement safe ordering/readback/rollback where hardware permits.
4. **Reset while traffic is active:** a DMA reset does not automatically reset NoC vote state. Quiesce traffic, coordinate provider reset and restore votes after fabric context is valid.
5. **Firmware/remote vote timeout:** if provider delegates to firmware, distinguish timeout, rejected vote and lost response. Do not invent acknowledgement semantics; inspect protocol and recovery behavior.
6. **Path lifetime:** devm cleanup releases a path, but it does not stop device DMA. Quiesce device and callbacks before path teardown.
7. **Unit/overflow bugs:** API units are kB/s. Convert with checked arithmetic; integer truncation, overflow or bits/bytes confusion can under-vote by large factors.

## Observability and debugging

Useful source:
- [Interconnect core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/interconnect/core.c)
- [Interconnect public header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/interconnect.h)
- [Framework documentation](https://www.kernel.org/doc/html/v7.4-rc6/driver-api/interconnect.html)
- [Interconnect trace event definitions](https://github.com/torvalds/linux/tree/v7.4-rc6/include/trace/events)

Start with:
```sh
grep -R "icc_set_bw\|of_icc_get\|devm_of_icc_get" drivers/
grep -R "interconnects:" Documentation/devicetree/bindings/
grep -E 'CONFIG_INTERCONNECT|CONFIG_INTERCONNECT_QCOM|CONFIG_INTERCONNECT_IMX' .config
mount -t tracefs nodev /sys/kernel/tracing 2>/dev/null || true
grep -i icc /sys/kernel/tracing/available_events
```

Trace event names/configuration vary with the build. Read `available_events`; do not assume an event exists. Correlate vote changes with runtime-PM, clock, DMA completion, PCM XRUN, PCIe and provider-specific counters. If the provider has no readback or trace visibility, document that observability gap.

## Runnable lab A — unit conversion and vote aggregation model

Save as `icc_model.py`:
```python
#!/usr/bin/env python3
clients = {
    "audio": (1536, 6144),   # average, peak kB/s
    "dsp":   (2048, 8192),
    "pcie":  (4096, 16384),
}
avg = sum(v[0] for v in clients.values())
peak_sum = sum(v[1] for v in clients.values())
peak_max = max(v[1] for v in clients.values())
print(f"aggregate_avg_kBps={avg}")
print(f"illustrative_peak_sum_kBps={peak_sum}")
print(f"illustrative_peak_max_kBps={peak_max}")
print(f"aggregate_avg_MBps={avg / 1000:.3f}")
```

Run:
```sh
python3 icc_model.py
```
Expected output:
```text
aggregate_avg_kBps=7680
illustrative_peak_sum_kBps=30720
illustrative_peak_max_kBps=16384
aggregate_avg_MBps=7.680
```
The peak sum/max are alternative **illustrative policies**, not assertions about the generic framework's universal aggregation algorithm. Actual aggregation is provider/core implementation-specific.

## Runnable lab B — inspect a real target kernel

```sh
git checkout v7.4-rc6
git grep -n "icc_set_bw" -- drivers/
git grep -n "of_icc_get\|devm_of_icc_get" -- drivers/
git grep -n "icc-avg\|interconnects" -- Documentation/devicetree/bindings/
```
Expected: source locations for consumers, provider operations and binding schemas. Exact output depends on the checked-out tree. Then follow one real consumer from probe to stream start/stop and document its failure unwind.

## Debugging scenarios

- **Audio XRUN after enabling camera:** verify both paths converge on a shared node; compare requested/aggregated values and provider operating point. Check if camera vote is missing, rejected or applied too late.
- **Throughput drops after resume:** inspect provider register context, clock state, PM references and whether the consumer reapplies its vote after provider resume.
- **System stuck at high fabric frequency after stream stop:** find unbalanced vote updates, path not released, failed zero vote or another legitimate consumer retaining demand.
- **Probe defers forever:** validate DT phandles/node IDs, provider registration order and actual -EPROBE_DEFER source; do not hide it with optional fallback.
- **Vote API returns success but latency remains high:** success means provider accepted/applied its contract, not that hardware guarantees a latency bound. Inspect downstream arbitration and memory controller behavior.

## Validation strategy

- KUnit: test consumer state machine, vote selection arithmetic, error unwind and PM transitions using mocks/fakes where appropriate.
- DT validation: `make dtbs_check` with target schemas.
- Integration: concurrent camera/audio/storage/PCIe workloads; log requested votes and provider operating points.
- Fault injection: provider set failure, firmware timeout, runtime resume failure, probe defer and stop-time vote failure.
- Stress: repeated stream start/stop, suspend/resume, reset and hot-unplug where supported.
- Performance: p50/p99/p99.9/max DMA latency, audio period jitter/XRUNs, throughput, fabric frequency and power. Use synchronized clocks and document missing observability.
- Hardware: prove actual fabric behavior with vendor-supported counters/register readback or documented instrumentation. Do not infer hardware QoS from framework return codes.

## Exercises

**Beginner**
1. Convert 48 kHz, 2-channel, 32-bit PCM payload to kB/s and bytes per 10 ms.
2. Explain average versus peak bandwidth.
3. Find the interconnect path used by one upstream peripheral driver.

**Intermediate**
4. Draw the path and shared nodes for two consumers.
5. Write a start/stop vote state machine with complete error unwind.
6. Explain why NULL, ERR_PTR(-EPROBE_DEFER) and other error pointers must be distinguished.

**Advanced**
7. Inspect a provider's aggregation and hardware set callback. Explain its actual policy and rollback limitations.
8. Reproduce a suspend/resume vote-loss hypothesis with trace events and provider readback.
9. Design a test that distinguishes controller arbitration from NoC/DRAM bottleneck.

**Staff**
10. Specify a platform-level policy for audio deadlines plus bursty PCIe and camera traffic. State which guarantees are enforced in hardware, which are merely votes, and how the design degrades when provider firmware is unavailable.

## Source archaeology and references

Pinned baseline:
- [Documentation/driver-api/interconnect.rst, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/interconnect.rst)
- [include/linux/interconnect.h, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/interconnect.h)
- [drivers/interconnect/core.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/interconnect/core.c)
- [drivers/interconnect/Makefile and provider implementations](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/interconnect)
- [Device Tree binding schemas](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/devicetree/bindings/interconnect)
- [Interconnect trace events](https://github.com/torvalds/linux/tree/v7.4-rc6/include/trace/events)

**Observed source behavior:** the core keeps per-path requests, aggregates node demand, serializes updates and calls provider operations; inspect the exact pinned source for the release being integrated.

**Documented contract:** API units and NULL/error behavior are described in the interconnect documentation.

**Engineering interpretation:** bandwidth votes improve coordinated performance policy but are not hard latency guarantees. The correct policy depends on provider capabilities, topology, workload and power architecture.

**Not verified in this lesson:** no kernel build, Python execution, DT schema validation, KUnit, target-board trace, firmware vote or physical NoC/QoS experiment was performed. No proprietary hardware behavior is claimed.
