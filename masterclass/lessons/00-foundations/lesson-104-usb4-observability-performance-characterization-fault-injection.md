# Lesson 104 — USB4/Thunderbolt Observability, Performance Characterization and Fault-Injection Validation

**Level:** Advanced → Staff engineer  
**Source baseline:** Linux v7.4-rc6, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364` unless a link explicitly names a documentation tree.  
**Prerequisites:** Lessons 101–103.  
**Status:** Inspection labs and validation plans; no kernel build, trace capture, benchmark or hardware result is claimed.

## Learning objectives

By the end, you should be able to:

1. Build an evidence chain from Type-C attach and NHI events through router discovery, tunnel activation, PCI enumeration and application I/O.
2. Discover available tracepoints/functions on the running kernel instead of assuming a tracepoint exists.
3. Correlate ftrace, tracefs, dynamic debug, sysfs, debugfs, PCIe AER, IOMMU and subsystem metrics using a common clock and experiment identifier.
4. Separate throughput, service rate, queueing delay, tail latency, jitter, retries and recovery time.
5. Design low-perturbation experiments and quantify tracing overhead.
6. Plan safe fault injection for timeout, reset, hot-unplug, PM and resource-allocation failures.
7. Use KUnit, kselftest, KASAN, KCSAN, lockdep and fault-injection facilities at the right abstraction boundary.
8. Produce a reproducible bug report with source revision, configuration, topology, workload, trace and falsifiable hypotheses.

## 1. Why observability is a systems problem

A USB4 symptom rarely identifies its failing layer. A USB audio XRUN may originate in ALSA period scheduling, USB isochronous completion, host-controller service, PCIe/USB4 fabric contention, NHI event processing, CPU scheduling, memory pressure or a platform power transition. A slow NVMe benchmark may be caused by PCIe link state, endpoint queueing, IOMMU mapping cost, tunnel/path constraints, thermal throttling or storage firmware.

The key rule is **do not infer a lower-layer cause from an upper-layer symptom**. A single timestamp at application completion cannot identify where time was spent.

### Historical/documented context

Linux's Thunderbolt subsystem exposes a user-facing administration and security model, while kernel tracing is provided by generic tracefs/ftrace infrastructure. These are different interfaces with different stability expectations. The upstream Thunderbolt administration guide documents router/connection-manager behavior and security policy. The v7.4-rc6 source tree is the implementation baseline for code archaeology; the running kernel may be older, vendor-modified or configured differently.

Pinned references:
- [USB4 and Thunderbolt administration guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [Thunderbolt driver directory, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Thunderbolt Kconfig, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/Kconfig)
- [Thunderbolt message definitions, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tb_msgs.h)
- [Kernel trace events documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/events.rst)
- [ftrace documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/ftrace.rst)
- [Tracepoint documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/tracepoints.rst)

**Source fact:** Thunderbolt Kconfig includes optional debugfs write support for configuration spaces, receiver lane margining, KUnit tests and a DMA loopback test driver. The dangerous configuration-space write/margining options are explicitly not intended for production kernels. Do not turn on arbitrary register writes as a generic debugging shortcut.

## 2. Layered observability model

Use a layered timeline. Record only what each layer can actually prove.

| Layer | Evidence | What it does not prove |
|---|---|---|
| Connector / Type-C | TCPM/UCSI logs, partner and role state | USB4 router is trained or usable |
| NHI / host controller | driver logs, available function tracing, IRQ counters | tunnel path is operational |
| Router / CM | sysfs topology, CM messages/logs where exposed | application throughput |
| Tunnel / adapter | path/tunnel state and protocol-specific counters if available | endpoint service quality |
| PCIe | lspci, sysfs link attributes, AER counters | USB4 fabric has no contention |
| USB | usbmon, USB core/HCD counters, URB status | all upstream fabric delays are visible |
| ALSA | XRUN counters, PCM timestamps, trace events if enabled | exact hardware packet arrival time |
| DMA/IOMMU | IOMMU fault log, DMA API debug, driver counters | every lost completion is an IOMMU fault |
| Platform | clock/power/interconnect telemetry, thermal data | root cause without synchronized correlation |
| Application | throughput, p50/p99/p99.9 latency, errors | which kernel layer introduced delay |

### Evidence classes

- **Verified source behavior:** code at the pinned commit, or documentation that describes an interface.
- **Observed runtime behavior:** a measurement captured on the exact system, with command, timestamp and configuration.
- **Engineering interpretation:** a hypothesis that explains multiple observations.
- **Proposed experiment:** a way to falsify the hypothesis.
- **Unknown:** a gap that must remain explicit.

Never write “USB4 bandwidth contention caused the XRUN” merely because both occur under a combined workload. That is a hypothesis until isolated.

## 3. Trace discovery before tracing

Trace event availability depends on kernel config, architecture, modules and vendor patches. Start with discovery:

```sh
sudo mount -t tracefs nodev /sys/kernel/tracing 2>/dev/null || true
T=/sys/kernel/tracing
test -r "$T/available_events" && grep -Ei 'thunderbolt|usb|pci|iommu|dma|sched|irq|power' "$T/available_events"
```

Expected behavior: matching event names are printed if present; no match is a valid result and does not mean the subsystem is inactive. Check function tracing separately:

```sh
grep -Ei 'tb_|thunderbolt|usb_|xhci|pci_' "$T/available_filter_functions" | head -100
```

Only trace functions that are actually listed. Inlining, LTO, notrace annotations and config choices affect availability. Do not assume a dedicated Thunderbolt trace-event subsystem exists in every kernel.

### A bounded trace session

Use a dedicated trace instance where supported, avoid globally enabling every event, and save the prior state before changing it.

```sh
T=/sys/kernel/tracing
sudo mkdir -p "$T/instances/usb4-lab"
I="$T/instances/usb4-lab"
cat "$T/available_events" | grep -E '^(sched|irq|power|usb|pci|iommu):' | head
# Choose only events confirmed in available_events:
# echo 'sched:sched_switch' | sudo tee "$I/set_event"
# echo 1 | sudo tee "$I/tracing_on"
# run one bounded workload
# echo 0 | sudo tee "$I/tracing_on"
# sudo cat "$I/trace" > usb4-lab.trace
```

The commented event example is conditional: verify it exists first. A production experiment should record trace_clock, buffer size, CPU mask, event filters, workload start/end markers, dropped-event statistics and whether the trace buffer overwrote older records.

Useful generic event families include scheduler switches/wakeups, IRQ entry/exit, power transitions, USB core events and PCI events when compiled in. For USB transfers, usbmon may provide a complementary view; it is not a replacement for NHI/router instrumentation.

## 4. Dynamic debug, sysfs and debugfs

Dynamic debug can enable selected `pr_debug()` callsites without rebuilding, if the kernel has the relevant support and the callsite exists:

```sh
sudo mount -t debugfs none /sys/kernel/debug 2>/dev/null || true
grep -i thunderbolt /sys/kernel/debug/dynamic_debug/control | head
```

Use a narrow module/file/line query and revert it after the experiment. Avoid enabling verbose logging on every event in a high-rate path: printk can perturb timing, increase lock contention and hide the original race.

Read-only inspection examples:

```sh
find /sys/bus/thunderbolt/devices -maxdepth 2 -type f 2>/dev/null | sort
find /sys/bus/pci/devices -maxdepth 2 -name 'current_link_*' -o -name 'aer_*' 2>/dev/null
```

Paths vary by kernel and device. Do not assume every attribute exists. debugfs is a debugging interface, not a stable userspace ABI. Configuration-space write options are dangerous and must not be enabled on production systems.

## 5. Call-path correlation: from event to symptom

For each reproduction, build a timeline with these milestones:

1. Connector attach/orientation/role event.
2. NHI event or interrupt observed.
3. Router discovery / topology reconciliation.
4. Authorization decision (if applicable).
5. Tunnel/path configuration request.
6. Configuration completion and state verification.
7. PCIe enumeration or USB device availability.
8. First application I/O submission.
9. Device completion / URB completion / PCM period progress.
10. Application completion, timeout or XRUN.
11. Recovery action and time-to-service-restored.

The exact call path differs between firmware ICM and software CM. Use the v7.4-rc6 source map rather than assuming that Linux programs every router operation. Start with `drivers/thunderbolt/domain.c`, `tb.c`, `switch.c`, `tunnel.c`, `path.c`, NHI implementation files and `tb_msgs.h`; follow callers/callees in the target tree. For USB traffic, correlate with USB core and host-controller code. For PCIe, correlate with PCI core, AER/DPC and endpoint driver. For audio, correlate ALSA/ASoC period and PCM timestamps.

### Timestamp discipline

- Use one monotonic trace clock for kernel events where possible.
- Record userspace CLOCK_MONOTONIC timestamps and align them with trace markers.
- Avoid comparing wall-clock timestamps across devices unless clock synchronization error is measured.
- Record CPU, PID/TID, IRQ context and event source.
- Record dropped/overrun trace events; a trace with lost records cannot prove event ordering.
- Treat timestamp order as evidence only within the clock's guarantees.

## 6. Performance characterization: measure distributions

A mean throughput number hides stalls. Record at minimum:
- Throughput (bytes/s) and operation rate.
- p50, p95, p99 and p99.9 completion latency.
- Maximum observed latency and sample count.
- Error/retry/timeout/XRUN count.
- CPU utilization, IRQ rate and context switches.
- Link speed/width and negotiated state before and after.
- Temperature, frequency and power state.
- Workload queue depth, block size, direction and concurrency.

Use repeated, randomized A/B runs. Warm up first, isolate unrelated traffic, and keep the same device, cable, firmware, kernel, governor and thermal state. Report confidence intervals or run-to-run spread. Do not compare one cold run with one thermally saturated run.

### Example experiment matrix

| Workload | What it isolates | Measurements |
|---|---|---|
| Idle + attach/detach | topology and discovery | event-to-ready time, retries |
| PCIe/NVMe only | PCIe tunnel and endpoint | IOPS, p99 latency, AER |
| USB audio only | periodic traffic | XRUNs, period completion jitter |
| DP only | display path | mode, link state, frame stability |
| PCIe + audio | mixed traffic | NVMe p99 and audio XRUN/jitter |
| DP + PCIe + audio | combined contention | all distributions, thermal and power |
| Suspend/resume with I/O | PM/recovery | lost requests, time-to-ready |
| Repeated hotplug | lifecycle | leaks, stale events, recovery time |

No universal QoS guarantee is inferred from tunnel existence. If a platform exposes no per-tunnel service counters, state that observability gap and use controlled external measurements.

## 7. Failure-first engineering scenarios

### Scenario A — USB audio XRUN during NVMe load

Competing hypotheses:
- USB isochronous URB completion delayed.
- Host-controller interrupt moderation or CPU scheduling delay.
- USB4 fabric/path resource or link-state change.
- SoC interconnect/DRAM contention.
- DSP/codec clock or power transition.
- Application/ALSA period scheduling problem.

Experiment: capture ALSA XRUN/period timestamps, USB URB status and completion timing, scheduler/IRQ trace, PCIe request latency and platform frequency/thermal data. Repeat with NVMe-only, audio-only and combined workload. If USB URB completion remains on time but userspace wakes late, the fabric hypothesis weakens.

### Scenario B — tunnel setup times out, but device appears

A timeout does not prove the command failed. It may have completed in hardware while the response was lost or delayed. Do not blindly repeat a non-idempotent configuration operation. Query/reconcile current router state, correlate transaction IDs, retain references until callbacks are drained and verify whether a path was actually programmed.

### Scenario C — device disappears after resume

Separate:
- connector/partner state,
- host-controller runtime/system PM,
- router link training,
- NHI wake interrupt,
- firmware/ICM readiness,
- PCIe rescan and child-driver resume.

Measure each phase. A single long resume duration does not identify which phase stalled.

### Scenario D — trace says no IRQ, but device counters advance

Possible causes include a different interrupt vector/CPU, polling mode, event aggregation, trace filter mismatch, lost trace records or firmware-managed handling. Inspect /proc/interrupts, IRQ affinity, available trace events, controller mode and hardware/firmware counters before concluding the IRQ was lost.

## 8. Non-obvious correctness challenges

1. **Instrumentation changes the race:** high-volume dynamic debug can serialize paths and make a use-after-free disappear. Compare low-overhead tracepoints, sampled events and uninstrumented baseline.
2. **Trace buffer loss corrupts causal claims:** ring-buffer overruns can remove the event that explains a later completion. Always inspect per-CPU statistics and buffer configuration.
3. **Hot-unplug invalidates observability handles:** sysfs/debugfs files and device references can disappear while a collector is reading. Handle ENODEV/ENOENT, close descriptors, and do not retain raw pointers in custom probes beyond their documented lifetime.
4. **Reset can reuse identifiers:** PCI requester IDs, transaction IDs, queue IDs or ring indices may be reused after reset. Correlate with generation/reset epochs, not numeric ID alone.
5. **Power transitions change the clock context:** frequency, deep idle and always-on counter domains can affect timestamp interpretation. Validate trace clock source and suspend behavior.
6. **DMA completion is not CPU visibility:** a completion event does not remove the need for correct DMA API ownership/synchronization on non-coherent systems. Correlate IOMMU/DMA diagnostics with driver ownership transitions.
7. **Security boundaries matter:** do not expose raw configuration-space writes, sensitive device identifiers, DMA addresses, firmware secrets or customer topology in public logs.

## 9. Test strategy: unit, integration, stress and physical evidence

### KUnit

Test pure logic without hardware:
- bandwidth arithmetic and overflow;
- tunnel state transitions;
- timeout versus late completion;
- generation mismatch rejection;
- reservation rollback;
- error-unwind ordering;
- retry/backoff state machines.

### kselftest

Test observable userspace contracts:
- sysfs enumeration and disappearance;
- permissions and security policy;
- repeated bind/unbind where safe;
- suspend/resume integration;
- trace discovery and event filtering;
- hotplug behavior with controlled devices.

### Sanitizers and concurrency

- **KASAN:** use-after-free/out-of-bounds in router, request and callback lifetimes.
- **KCSAN:** data races in state/flags and asynchronous event paths.
- **lockdep:** lock-order inversions between CM, router, NHI and PM paths.
- **UBSAN:** integer overflow/undefined arithmetic in model/helper code.
- **DMA API debug / IOMMU fault reporting:** mapping lifecycle and illegal DMA.
- **Fault injection:** allocation failure, timeout, delayed completion and probe error-unwind. Use only supported hooks and a recoverable test environment.

Kernel references:
- [KASAN documentation](https://docs.kernel.org/dev-tools/kasan.html)
- [Fault injection framework](https://docs.kernel.org/fault-injection/fault-injection.html)
- [Driver debugging guide](https://docs.kernel.org/process/debugging/driver_development_debugging_guide.html)
- [Event tracing](https://docs.kernel.org/trace/events.html)

### Safe fault-injection boundary

Do not inject arbitrary writes into live router configuration space. Prefer:
1. userspace model tests for state and arithmetic;
2. KUnit seams around pure decisions;
3. controlled software fault-injection facilities;
4. emulated/test hardware where behavior is modeled;
5. sacrificial physical hardware with recovery procedure and vendor approval.

A hardware disconnect during DMA is not a harmless test if the driver cannot prove bus mastering has stopped.

## 10. Runnable lab A — discover the running kernel's trace surface

```sh
uname -a
T=/sys/kernel/tracing
if ! mountpoint -q "$T"; then
  sudo mount -t tracefs nodev "$T"
fi
printf 'Trace clock: '; cat "$T/trace_clock"
printf '\nUSB/PCI/IRQ/scheduler/power events available:\n'
grep -Ei '^(usb|pci|irq|sched|power|iommu):' "$T/available_events" | head -80
printf '\nThunderbolt-related traceable functions (if any):\n'
grep -Ei 'tb_|thunderbolt' "$T/available_filter_functions" | head -80
```

Expected output: kernel release, current trace clock, zero or more event names and zero or more matching functions. Empty Thunderbolt matches are not a failure. The lab has not been run in this automation session.

## 11. Runnable lab B — bounded generic trace (manual, root required)

First choose one or two events confirmed in `available_events`. Then:

```sh
sudo sh -c '
T=/sys/kernel/tracing
echo 0 > "$T/tracing_on"
echo nop > "$T/current_tracer"
: > "$T/trace"
echo 4096 > "$T/buffer_size_kb"
echo sched:sched_switch > "$T/set_event"
echo 1 > "$T/tracing_on"
'
# Run one short, reproducible workload or attach/detach experiment.
sudo sh -c 'echo 0 > /sys/kernel/tracing/tracing_on'
sudo cat /sys/kernel/tracing/trace > usb4-trace.txt
sudo cat /sys/kernel/tracing/per_cpu/cpu*/stats
```

Expected behavior: trace records for the selected event if it fires, plus per-CPU buffer statistics. This example uses the global trace instance for clarity; on a shared production system use a dedicated instance and preserve/restore previous settings. Do not execute while another tracing session owns the global configuration.

## 12. Runnable lab C — analyze latency samples in userspace

Save a CSV with header `operation,latency_us,bytes,status`. The following Python script reports percentiles and error count. It does not claim to parse kernel trace format; convert/annotate trace data into the CSV schema separately.

```python
#!/usr/bin/env python3
import csv, math, statistics, sys

rows = []
with open(sys.argv[1], newline="") as f:
    for r in csv.DictReader(f):
        rows.append((float(r["latency_us"]), int(r["bytes"]), r["status"]))

if not rows:
    raise SystemExit("no samples")

lat = sorted(x[0] for x in rows)
def pct(p):
    return lat[min(len(lat)-1, math.ceil(p * len(lat))-1)]

ok_bytes = sum(n for _, n, s in rows if s == "ok")
print(f"samples={len(rows)} errors={sum(s != 'ok' for _,_,s in rows)}")
print(f"latency_us p50={pct(.50):.2f} p95={pct(.95):.2f} "
      f"p99={pct(.99):.2f} p99.9={pct(.999):.2f} max={lat[-1]:.2f}")
print(f"successful_bytes={ok_bytes}")
```

Run: `python3 analyze.py samples.csv`. Output is derived entirely from the supplied CSV; no expected numerical result is asserted. For rigorous analysis, record sample count, warmup policy, dropped samples, clock source and workload metadata. This script has not been executed here.

## 13. API and call-path walkthrough checklist

For each target-kernel investigation, document:

1. Probe: device match → resource acquisition → NHI initialization → IRQ/event setup → domain registration.
2. Event: interrupt/status read → acknowledge/mask → event-ring processing → deferred work/CM callback.
3. Topology: router reference acquisition → discovery → state reconciliation → child device registration.
4. Tunnel: path construction → capability/resource check → configuration request → completion/error → publish.
5. Data: PCIe/USB/DP subsystem submission → host-controller/device completion → userspace/ALSA/block completion.
6. PM: runtime suspend/resume callbacks → wake IRQ policy → link/router state restoration → child recovery.
7. Remove: reject new work → invalidate generation → stop hardware DMA → synchronize IRQs → cancel/flush work → drain callbacks/references → release resources.

Do not assume all these steps execute in one thread or one module. Mark the actual callsites and locking context in the v7.4-rc6 source and in the tested target branch.

## 14. Alternative observability designs

| Design | Strength | Cost / risk | Appropriate use |
|---|---|---|---|
| Existing tracepoints | Structured, low overhead when disabled | May not expose required subsystem state | First choice |
| Dynamic ftrace | Function-level timing without source patch | Function availability/config dependent; can perturb hot paths | Call sequencing and latency |
| Dynamic debug | Easy contextual messages | High overhead/noisy logs; timing perturbation | Rare state transitions |
| Temporary tracepoint patch | Precise typed data | Requires build/review; maintenance burden | Reproducible missing observability |
| External analyzer | Independent physical/link evidence | Expensive, limited visibility into software | Electrical/protocol validation |

An apparently simpler permanent printk in a hot path is often rejected because it creates noise, overhead and an accidental debugging dependency. Prefer a narrowly scoped tracepoint with stable semantics only when a real observability gap is demonstrated. Do not add a new trace ABI just to duplicate existing events.

## 15. Common failure modes

- Enabling all events and overflowing the ring buffer.
- Forgetting to clear old filters or restore tracing state.
- Assuming debugfs/sysfs paths are stable across releases.
- Comparing wall clock with trace clock without calibration.
- Treating a function trace as proof that hardware completed an operation.
- Treating no log as proof no event occurred.
- Using printk in timing-sensitive IRQ/URB paths.
- Misreading an IOMMU fault caused by stale DMA as a bandwidth problem.
- Running fault injection on production hardware without a recovery plan.
- Reporting average throughput while ignoring p99/p99.9 latency.
- Failing to record firmware, cable, retimer, topology, kernel config and thermal state.

## 16. Exercises

### Beginner
1. Mount tracefs and list scheduler, IRQ, USB and PCI events available on your machine.
2. Explain why an absent event name does not prove the corresponding code path is inactive.
3. Record a 60-second baseline of CPU utilization, IRQ counts and application latency.

### Intermediate
1. Create an experiment matrix for NVMe-only, USB-audio-only and combined load.
2. Add a common userspace marker and correlate it with kernel trace time.
3. Compare dynamic debug with function tracing; estimate overhead using repeated A/B runs.
4. Produce a script that flags missing samples, non-monotonic timestamps and trace-buffer loss.

### Advanced / Staff
1. Design a KUnit state-machine test for timeout followed by late tunnel-activation completion.
2. Propose a tracepoint payload that captures router generation, request ID, operation, result and duration without exposing sensitive identifiers.
3. Prove that your trace collection cannot dereference a router after hot-unplug; describe the reference and cancellation strategy.
4. Design a KCSAN/KASAN/lockdep stress plan for reset, suspend/resume, disconnect and concurrent tunnel creation.
5. Determine whether a USB audio XRUN under PCIe load is fabric, host-controller, scheduler, DMA or DSP related. State a falsifiable experiment for each hypothesis.
6. Write a maintainer-quality bug report with exact source revision, config, topology, reproducer, trace, dropped-event stats, expected/actual behavior and regression window.

## 17. References

- [Linux v7.4-rc6 Thunderbolt administration guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [Linux v7.4-rc6 Thunderbolt driver source](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Linux v7.4-rc6 Thunderbolt Kconfig](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/Kconfig)
- [Linux v7.4-rc6 trace events](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/events.rst)
- [Linux v7.4-rc6 ftrace](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/ftrace.rst)
- [Linux v7.4-rc6 tracepoints](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/trace/tracepoints.rst)
- [Kernel tracing documentation](https://docs.kernel.org/trace/)
- [KASAN](https://docs.kernel.org/dev-tools/kasan.html)
- [Fault injection](https://docs.kernel.org/fault-injection/fault-injection.html)
- [Driver debugging guide](https://docs.kernel.org/process/debugging/driver_development_debugging_guide.html)

**Validation record:** Content and commands are authored. No build, script execution, trace capture, KUnit, kselftest, KASAN/KCSAN run, physical USB4/Thunderbolt/PCIe/USB audio experiment or benchmark was performed for this lesson.
