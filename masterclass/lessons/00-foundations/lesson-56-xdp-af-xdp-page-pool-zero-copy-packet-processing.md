# Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing

**Level:** intermediate → advanced/staff  
**Estimated study time:** 90–120 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`, unless a section explicitly labels a later patch series as proposed/review.  
**Prerequisite:** Lesson 55 (netdevice TX/RX ownership and teardown).

## Learning objectives

By the end, you should be able to:

1. Distinguish XDP generic, native-driver and hardware-offload execution.
2. Trace XDP actions through the driver RX/NAPI path and explain redirect flushing.
3. Describe AF_XDP's FILL, RX, TX and COMPLETION rings, UMEM chunk ownership and need-wakeup protocol.
4. Compare copy mode, driver zero-copy and shared page-pool memory-provider designs.
5. Audit DMA mapping/synchronization, IOMMU constraints, alignment, headroom and multi-buffer support.
6. Design safe bind, unbind, queue reconfiguration, reset and hot-unplug lifetimes.
7. Validate correctness and performance without treating a high Mpps result as proof of safe ownership.

## 1. Why XDP exists — motivation and history

The conventional receive path constructs an skb and traverses much of the network stack before a packet filter or redirect decision. For workloads such as load balancers, DDoS filtering, telemetry and packet steering, that can impose avoidable allocation, cache and protocol-stack costs.

XDP introduced an early packet-processing hook associated with the receive buffer, commonly executed in the NIC driver's NAPI poll before skb allocation. AF_XDP then provides a userspace-facing socket interface with shared UMEM and ring-based ownership transfer. These mechanisms are related but not interchangeable: XDP is a BPF execution point and action model; AF_XDP is a socket and buffer-sharing interface.

**Documented history:** XDP grew from the need for programmable high-rate packet processing in the driver RX path. AF_XDP added a defined userspace queue/ring interface. The kernel documentation describes copy and zero-copy modes and the requirements drivers must satisfy. Do not infer proprietary NIC design history from generic interfaces.

Pinned documentation:
- [XDP documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/xdp-rx-metadata.rst)
- [AF_XDP documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/af_xdp.rst)
- [BPF documentation tree, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/bpf)
- [XDP core, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/net/core)
- [AF_XDP implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/net/xdp)
- [page_pool implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/net/core/page_pool.c)
- [XDP driver sample, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/samples/bpf)

## 2. Architecture and data flow

### Driver RX → XDP

1. Driver owns an RX descriptor and a buffer mapped for device DMA.
2. NIC writes packet bytes and completion metadata.
3. Driver observes completion with device-appropriate ordering and performs required DMA sync for CPU access.
4. Driver constructs/initializes an `xdp_buff` view over the received data.
5. Attached BPF program returns an action.
6. Driver/core handles PASS, DROP, TX or REDIRECT according to the supported path.
7. Redirects are batched; the poll path must perform the required redirect flush before leaving the NAPI cycle.
8. Buffer ownership is returned, transferred or retained according to the action and reference model.

XDP does not magically remove DMA ownership transitions. On a non-coherent platform, the driver still needs correct DMA API synchronization. A CPU pointer and a DMA address are different address domains.

### AF_XDP ring model

AF_XDP uses four single-producer/single-consumer rings:

- **FILL:** userspace gives free UMEM frame addresses to the kernel/driver RX side.
- **RX:** kernel publishes received frame descriptors for userspace.
- **TX:** userspace submits frame descriptors for transmission.
- **COMPLETION:** kernel returns TX frame addresses after the frame is no longer needed by the transmit path.

Conceptual RX cycle:

`userspace free frame → FILL → RX descriptor → NIC DMA → XDP/XSK delivery → RX ring → userspace consume`

Conceptual TX cycle:

`userspace prepare frame → TX ring → kernel/driver → NIC DMA/read → completion → COMPLETION ring → userspace reuse`

The ring entries contain offsets/addresses within UMEM, not arbitrary kernel virtual pointers. Validate address, length, chunk boundaries and headroom before trusting descriptors. The exact ring memory-ordering contract is documented in AF_XDP; producers and consumers must use the provided libbpf helpers or equivalent acquire/release ordering rather than ad-hoc volatile loads.

### Copy mode versus zero-copy

**Copy mode:** packet bytes are copied between driver-owned RX storage and UMEM. It has a copy cost but can work with drivers that do not implement the AF_XDP zero-copy queue contract.

**Driver zero-copy:** the driver maps/uses UMEM frames directly for RX/TX and must implement queue setup, DMA mapping and buffer lifecycle. It can reduce copies, but couples UMEM constraints to hardware descriptor geometry, alignment, headroom and DMA capabilities.

**Shared page-pool memory provider:** a proposed design explored in the November 2026 netdev series aims to let AF_XDP UMEM act as a page-pool provider, reusing the driver's page-pool refill, recycling and DMA synchronization logic. This is a proposal/review item in this checkpoint, not part of the v7.4-rc6 baseline. See the upstream-watch section below.

Trade-off: copy mode is portable and simpler but consumes memory bandwidth/CPU; driver zero-copy can reduce copies but adds driver-specific lifecycle complexity; provider reuse may reduce duplicated allocators but increases generic core contracts and compatibility surface.

## 3. Call-path and API walkthrough

Exact names and call paths must be checked against the pinned source because helper signatures and driver support evolve.

### XDP attach and execution

- Userspace loads/verifies a BPF program and attaches it through the supported netlink/libbpf path.
- Net core stores the program reference for the device/queue configuration.
- Driver RX poll obtains packet data and invokes the XDP program using the driver's XDP receive path (often through helpers such as `bpf_prog_run_xdp()` or driver wrappers).
- The returned `enum xdp_action` determines PASS/DROP/TX/REDIRECT behavior.
- Redirect work is completed/flushed at the appropriate NAPI boundary.

Inspect:
- `include/net/xdp.h`
- `net/core/dev.c`
- `net/core/filter.c`
- `net/xdp/xsk.c`
- a concrete driver's `*_xsk.c` / RX implementation.

### AF_XDP setup

The userspace side creates an XSK socket, configures UMEM, obtains ring offsets/sizes, maps the rings and registers the socket against an interface/queue. Driver zero-copy capability is negotiated; unsupported constraints may result in failure or copy fallback depending on requested bind flags and kernel/driver behavior.

Key concepts:
- `XDP_ZEROCOPY` and `XDP_COPY` bind flags express requested mode.
- `XDP_USE_NEED_WAKEUP` lets the kernel/userspace coordinate when explicit wakeup syscalls are needed.
- `XDP_OPTIONS_ZEROCOPY` can be queried to verify the selected mode; never infer zero-copy solely from successful bind.
- `XDP_OPTIONS_* ` and exact option availability are version-sensitive; inspect v7.4-rc6 UAPI headers and AF_XDP documentation.

### page_pool and DMA

page_pool amortizes RX buffer allocation/recycling and supports driver-defined DMA mapping/synchronization behavior. It is not a generic permission to recycle a buffer while skb/XDP/AF_XDP still references it.

Inspect:
- `include/net/page_pool/`
- `net/core/page_pool.c`
- `Documentation/networking/page_pool.rst`
- `Documentation/core-api/dma-api-howto.rst`

## 4. Ownership, memory ordering and concurrency

Create an explicit state ledger per UMEM frame:

| State | Owner | Reuse permitted? |
|---|---|---|
| Free in userspace | application | Yes |
| Published on FILL | kernel RX allocator | No |
| Posted to RX descriptor | NIC/driver | No |
| Completed and on RX ring | userspace consumer | After consume |
| Submitted on TX ring | kernel/driver/NIC | No |
| Returned on COMPLETION | userspace | Yes, after consume |

Do not infer ownership solely from a ring index. The producer/consumer indices, descriptor state and DMA completion all matter.

Important rules:
- Descriptor contents must be visible before ownership/doorbell publication; use the device-specific DMA barriers and MMIO ordering required by the driver.
- Streaming DMA mappings require correct direction, length and sync/unmap lifecycle.
- Coherent descriptor memory does not imply packet payload is coherent.
- A buffer must not be returned to userspace while the NIC can still read/write it.
- Redirected frames can outlive the NAPI invocation. Teardown must account for outstanding references and completion paths.
- Multi-producer or multi-consumer access is not implied by SPSC ring semantics. Serialize or use separate rings/queues.

### NEED_WAKEUP

The need-wakeup protocol prevents busy polling when the kernel/driver needs userspace to kick TX or provide more RX buffers, and avoids needless syscalls when progress can occur autonomously. Incorrect flag transitions can deadlock progress or create syscall storms. Follow libbpf's ring helpers and the AF_XDP documentation; do not hand-roll memory barriers based on an assumed CPU architecture.

## 5. Failure-first scenarios

1. **NIC reset while UMEM frames are posted:** freeze new submissions, stop device DMA using hardware-defined semantics, synchronize IRQ/NAPI/work, retire descriptors, unmap mappings and only then release UMEM references. A software epoch is not enough if stale DMA/completions can still arrive.
2. **XDP redirect during interface removal:** detach/replace program and queue state with correct reference handling; flush or drain redirects and ensure page_pool/XDP RXQ unregister ordering is valid.
3. **IOMMU fault on a zero-copy frame:** correlate IOVA, mapping direction/size, descriptor address, unmap timing and device bus-master state. Do not "fix" by disabling the IOMMU without proving the mapping bug.
4. **FILL starvation under burst traffic:** userspace scheduling/processing may not replenish frames quickly enough. Bound outstanding frames, measure ring occupancy and drops, and avoid treating larger UMEM as a substitute for backpressure design.
5. **MTU or XDP program change while socket is bound:** validate chunk size, headroom, multi-buffer support and queue restart constraints; reject incompatible transitions rather than silently corrupting packet layout.
6. **Runtime suspend or PCIe hot-unplug:** quiesce queue users and device DMA before unmapping/freeing UMEM; make resume re-establish mappings and queue state in a defined order.

## 6. Debugging and observability

Start with capability and queue inventory:

```bash
ip -details link show dev eth0
ethtool -i eth0
ethtool -l eth0
ethtool -S eth0
bpftool net
bpftool prog show
```

Inspect AF_XDP support and selected mode with a small test application that queries socket options. Use the kernel selftests as the reference for ring setup and bind behavior:

```cd tools/testing/selftests/bpf
make
sudo ./test_progs -t xsk
```

The command builds/runs a large BPF selftest suite; exact filters and privileges depend on the checked-out kernel tree and configuration. Do not interpret a passing software test as proof of a particular NIC's zero-copy support.

Useful tools:
- tracefs/ftrace and available `xdp`, `napi`, `net`, DMA and driver tracepoints (enumerate what exists on the running kernel).
- `bpftool prog/profile`, `bpftool map`, `bpftool net`.
- `perf` for cycles, cache misses and CPU placement.
- KASAN for lifetime errors, KCSAN for races, lockdep for lock ordering.
- DMA API debugging and IOMMU fault logs.
- Driver-specific counters for RX no-buffer, refill failure, redirect failure, TX completion and reset.

Observability gap: packet counters alone do not reveal which actor owns each UMEM frame. Add temporary trace events/counters in a lab driver or test harness to record frame state transitions; remove debug instrumentation before upstream submission.

## 7. Runnable labs

### Lab A — inspect kernel and NIC XDP capability

```bash
uname -a
ip -details link show dev eth0
ethtool -i eth0
ethtool -l eth0
bpftool feature probe kernel
```

Expected: kernel release, interface/driver identity, queue counts and BPF feature inventory. Output varies by kernel, privileges and driver. A feature probe does not guarantee that a given NIC supports native XDP or AF_XDP zero-copy.

### Lab B — build AF_XDP sample and inspect mode

From a matching Linux source tree:

```bash
make -C tools/lib/bpf
make -C samples/bpf
```

Locate the AF_XDP sample for that tree (commonly `xdpsock`), inspect its `--help`, then run first in copy mode on a disposable interface. Request zero-copy only after verifying driver support. Query the socket's zero-copy option and report the actual mode. Do not run on a production interface.

Expected: build artifacts if the tree's dependencies/configuration are installed; runtime success depends on BPF support, privileges, interface and driver. This lesson's author did not execute these commands.

### Lab C — kernel selftest

```bash
make -C tools/testing/selftests/bpf
sudo tools/testing/selftests/bpf/test_progs -t xsk
```

Expected: test harness reports individual XSK tests as pass/skip/fail depending on kernel config, privileges and available features. A skipped hardware-dependent test is not a pass. Preserve the full log and kernel config when reporting.

### Lab D — controlled performance matrix

On two isolated test hosts or a disposable lab NIC, compare:
- AF_XDP copy mode
- driver zero-copy
- conventional XDP redirect/stack path

Hold packet size, flow count, CPU affinity, IRQ affinity, MTU and offered load constant. Measure Mpps, cycles/packet, drops, RX refill failures, p50/p99/p99.9 application latency, CPU and power. Repeat with IOMMU enabled and under controlled CPU/memory pressure. Never benchmark by flooding a production network.

## 8. Common failure modes

- Assuming AF_XDP zero-copy is available because the socket bind succeeded.
- Treating UMEM addresses as kernel virtual addresses.
- Reusing a frame before TX completion or RX consumption.
- Missing DMA sync on a non-coherent platform.
- Misaligned chunk size/headroom or unsupported multi-buffer frame layout.
- Incorrect FILL/COMPLETION ring producer-consumer ordering.
- Setting NEED_WAKEUP incorrectly and stalling progress.
- Destroying page_pool/XDP RXQ before outstanding frames/redirects are retired.
- Changing MTU/program while a bound queue has incompatible buffer geometry.
- Assuming generic XDP, native XDP and hardware offload have identical helper/action support.

## 9. Design alternatives and trade-offs

| Design | Latency/throughput | Memory/power | Complexity/portability |
|---|---|---|---|
| skb + conventional stack | More per-packet stack work | skb allocation/cache cost | Broadest compatibility |
| XDP + redirect | Early decision, efficient steering | Reuses RX buffers where possible | Driver/action support varies |
| AF_XDP copy | Extra copy cost | Additional memory bandwidth | More portable |
| AF_XDP driver zero-copy | Can reduce copies | Long-lived pinned/mapped frames | Driver and hardware constraints |
| Shared page-pool provider (proposal) | Potentially avoids duplicate allocator path | May improve reuse | More core contracts and lifetime complexity |

A simpler "one allocator for everything" design can be rejected if it obscures who owns DMA mapping, buffer recycling, readable memory, or retained references. The kernel must support providers with different memory capabilities; generic code cannot assume every netmem is CPU-readable or page-backed.

## 10. Exercises

**Beginner**
1. Draw the four AF_XDP rings and explain which actor produces/consumes each.
2. Explain XDP_PASS, DROP, TX and REDIRECT.
3. Explain why zero-copy still requires DMA ownership/synchronization.

**Intermediate**
4. Write a UMEM frame ownership state machine and list every legal transition.
5. Explain copy versus zero-copy fallback and how userspace verifies the selected mode.
6. Identify where an XDP redirect batch is flushed in a chosen v7.4-rc6 driver.

**Advanced**
7. Diagnose an IOMMU fault that occurs only after TX completion under load.
8. Design a queue reconfiguration protocol when MTU changes while an XSK is bound.
9. Audit multi-buffer and headroom constraints for a NIC with split header/payload RX descriptors.

**Staff / architecture**
10. Propose a safe page-pool/UMEM integration for a non-coherent SoC NIC. Specify DMA mapping owner, refill handshake, generation/lifetime model, reset ordering, memory budget and compatibility fallback. Include DMIC/DSP contention measurements and explain what software cannot guarantee about interconnect arbitration.

## 11. Upstream change watch — AF_XDP page-pool memory providers

**Status at 2026-12-08: proposed/review series; not part of the v7.4-rc6 source baseline.**

Björn Töpel's [net-next v1 series, posted 2026-11-10](https://lore.kernel.org/netdev/20261115131314.2d3ab96f@kernel.org/) proposes using UMEM as a page-pool memory provider rather than requiring every driver to maintain a second RX allocator for AF_XDP zero-copy.

The cover letter describes:
- page_pool driver retains refill, recycling and DMA synchronization;
- core installs the provider at bind;
- refill completion is reported with `page_pool_refill_done()`;
- queue generation distinguishes old/new pools on restart;
- memory-provider capabilities describe whether buffers may be retained/read;
- alignment, headroom and multi-buffer constraints are checked;
- the series initially uses fbnic.

The author reports fbnic/QEMU measurements in the cover letter; these are author-reported results, not independently reproduced here. It also explicitly leaves open how userspace should learn chunk constraints before bind.

**Old design:** AF_XDP zero-copy support commonly requires a driver-specific allocator/refill integration in addition to its ordinary page_pool RX path.

**Proposed design:** reuse the page_pool provider contract and move more setup/refill coordination into generic networking core.

**Why it matters:** potential reduction in duplicated allocator paths and NAPI wakeup coordination. The cost is additional generic API/lifetime complexity, capability negotiation and stricter buffer geometry contracts.

**Risks to review:** UMEM unbind while DMA is active; old queue generation returning frames into a new pool; retained versus unreadable netmem; userspace chunk alignment; MTU/program changes while bound; multi-buffer redirects; IOMMU mapping teardown.

**Backport:** do not backport code based only on the series cover letter. It changes core networking/page_pool/XSK contracts and has dependencies; any backport needs the exact accepted commit series and target-tree API review.

## 12. Evidence discipline and source archaeology

For the baseline, use git history/blame on:
- `net/xdp/xsk.c`, `net/xdp/xsk_buff_pool.c`, `net/core/page_pool.c`
- `include/net/xdp.h`, `include/net/page_pool/`
- `drivers/net/ethernet/intel/ixgbe/` and one driver with AF_XDP zero-copy support in the pinned tree.

Separate documented API behavior from the selected driver's implementation and from a proposed architecture. The November 2026 memory-provider series is review evidence only. Do not describe its new helper names as available v7.4-rc6 APIs.

## 13. References

- [AF_XDP documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/af_xdp.rst)
- [XDP program documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/bpf)
- [page_pool documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/page_pool.rst)
- [DMA API HOWTO, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [BPF selftests, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/tools/testing/selftests/bpf)
- [AF_XDP memory-provider review series, 2026-11-10](https://lore.kernel.org/netdev/20261115131314.2d3ab96f@kernel.org/)

## Validation status

Lesson content, links and lab commands are published as instructional material. No kernel build, XDP attach, AF_XDP bind, selftest, NIC benchmark, IOMMU/DMA experiment, reset/hot-unplug test or physical hardware validation was executed for this lesson.
