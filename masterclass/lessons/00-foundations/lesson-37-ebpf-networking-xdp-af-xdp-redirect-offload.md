# Lesson 37 — eBPF Networking and XDP: Native Packet Paths, Redirect, AF_XDP and Driver Ownership

**Baseline:** Linux v7.4-rc5. **Level:** Intermediate–Staff. **Duration:** 60 minutes. **Previous:** Lesson 36. **Next:** Lesson 38 — sched_ext.

## Objectives
Trace NIC RX DMA → driver/NAPI → XDP → skb; distinguish generic/native/offload; explain XDP action ownership, devmap/cpumap/XSKMAP, AF_XDP UMEM/rings, copy/zero-copy, queue affinity, multi-buffer and reset. Compare XDP, tc-BPF, AF_PACKET, AF_XDP and DPDK.

## 1. Motivation and design history
Traditional ingress often creates an skb before programmable decisions. XDP adds an earlier hook in supported RX paths for early drop/pass/TX/redirect. Generic XDP runs later in the skb path; native XDP runs in the driver; hardware offload executes a supported subset in NIC hardware. The bargain: less skb/data-path work in exchange for stricter driver buffer ownership and device capability constraints. “XDP enabled” does not mean zero-copy or identical semantics across modes.

## 2. Packet path

```mermaid
flowchart TD
 A[NIC RX descriptor and DMA] --> B[Driver NAPI poll]
 B --> C[xdp_buff]
 C --> D[XDP program]
 D -->|PASS| E[skb and normal stack]
 D -->|DROP| F[Recycle/free]
 D -->|TX| G[Same-device XDP TX]
 D -->|REDIRECT| H[devmap / cpumap / XSKMAP]
 H --> I[Bulk redirect queue]
 I --> J[xdp_do_flush before NAPI completion]
 J --> K[Remote NIC / CPU / AF_XDP]
```

| Mode | Hook | Trade-off |
|---|---|---|
| XDP_SKB | after skb exists | broad compatibility, later/more overhead |
| XDP_DRV | driver RX before skb | early path, driver-specific support/lifecycle |
| XDP_HW | NIC pipeline | hardware-specific subset and semantics |

Benchmark only with packet size, driver, mode, queue count, CPU/NUMA placement, offloads, action and user processing clearly stated.

## 3. Actions are ownership transfers
- XDP_ABORTED: exceptional outcome, observable exception/drop.
- XDP_DROP: discard and recycle/free according to driver model.
- XDP_PASS: driver transfers buffer into skb/network stack.
- XDP_TX: same-device XDP transmit.
- XDP_REDIRECT: hand frame to another device, CPU or AF_XDP socket.

A frame cannot simultaneously belong to RX refill and TX/redirect. Return code is an ownership contract.

## 4. Redirect maps and flush
DEVMAP/DEVMAP_HASH redirect to netdevices; devmap entries may run a devmap XDP program. CPUMAP redirects to remote CPU, where supported second XDP program can run before skb delivery. XSKMAP redirects to AF_XDP socket, subject to matching ingress netdevice and queue binding.

Redirect is staged: helper stores target metadata in per-CPU redirect state; driver calls xdp_do_redirect() to enqueue; driver calls xdp_do_flush() before napi_complete_done(). This completes batched redirects in the required NAPI/RCU context. Audit actual driver code.

## 5. AF_XDP and UMEM
AF_XDP is a socket API optimized for packet I/O. A socket binds to netdevice and queue and uses UMEM. Four SPSC rings transfer ownership:
- FILL: userspace gives free UMEM frames to kernel for RX.
- RX: kernel publishes received descriptors.
- TX: userspace posts frames for transmit.
- COMPLETION: kernel returns transmitted frames.

Descriptors use UMEM offsets/lengths, not arbitrary physical addresses. Validate offset, length, chunk, headroom and UMEM bounds. SPSC requires external serialization for multiple producers/consumers.

Copy mode is more broadly available but copies. Zero-copy needs driver/device/memory support. XDP_ZEROCOPY requests zero-copy or fails; XDP_COPY forces copy mode. Successful bind alone does not prove zero-copy.

Shared UMEM is not shared ownership. Never publish one frame to FILL and TX simultaneously or multiple FILL rings while another path can access it; RX may overwrite data while TX reads it.

## 6. Driver call-path review
Pinned v7.4-rc5 sources:
- [XDP core header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/net/xdp.h)
- [redirect implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/net/core/filter.c)
- [AF_XDP UAPI](https://github.com/torvalds/linux/blob/v7.4-rc5/include/uapi/linux/if_xdp.h)
- [AF_XDP core](https://github.com/torvalds/linux/tree/v7.4-rc5/net/xdp)
- [AF_XDP documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/af_xdp.rst)
- [redirect documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/redirect.rst)
- [XDP selftests](https://github.com/torvalds/linux/tree/v7.4-rc5/tools/testing/selftests/bpf)

Review: RX completion and DMA sync-for-CPU; construct xdp_buff; run program; handle action exactly once; PASS builds skb with supported checksum/VLAN/hash/timestamp metadata; TX maps/syncs and submits; redirect enqueues and flushes; recycle only after ownership returns. On reset/remove stop submissions, synchronize IRQ/NAPI, stop DMA, drain descriptors/TX/redirect and only then release pools/UMEM. DMA address is not CPU pointer; use correct direction/cache synchronization on non-coherent SoCs.

## 7. RSS, metadata and multi-buffer
RSS distributes flows to hardware queues; XDP may redirect to CPU or user queue. Avoid conflicting steering policies. Measure per-queue packets/drops/no-buffer, NAPI budget, IRQ/NAPI CPU, NUMA locality, redirect errors, FILL starvation, ring occupancy, p50/p99 and cycles/packet.

VLAN/timestamp/hash/checksum metadata is not automatically preserved across every redirect. Define custom metadata ABI (size/alignment/version). Multi-buffer support differs by driver/action; query netdev feature reporting. Hardware offload is a separate execution target with different instruction/helper/map constraints.

## 8. Failure-first engineering challenges
1. **Redirect drops under load:** check XSKMAP compatibility/empty entries, FILL starvation, devmap target state, unsupported fragments, redirect errno and missing flush. Instrument XDP tracepoints and per-queue counters; do not blindly enlarge rings.
2. **AF_XDP corruption with shared UMEM:** suspect duplicate frame publication or SPSC violation. Model FREE→FILL→RX_USER→TX_USER→COMPLETION→FREE and reject illegal transitions.
3. **Packets vanish during reset:** old completion may hit rebuilt rings. Tag software state with generation, quiesce NAPI/DMA and drain descriptors. Generation tags complement, never replace, hardware quiescence.
4. **Throughput rises but p99 worsens:** compare cpumap/devmap/AF_XDP, NUMA-remote UMEM, CPU overload, NAPI budget and batch size.
5. **veth checksum failure after redirect-neigh:** [e52523bdef238da29c42b6eff1dce00b09685fe3](https://github.com/torvalds/linux/commit/e52523bdef238da29c42b6eff1dce00b09685fe3) fixes stale skb->csum after L2 header replacement. Packet bytes may be correct while skb metadata is wrong; veth receive validation exposed the bug.

## 9. Alternatives

| Approach | Strength | Limitation |
|---|---|---|
| Native XDP | early efficient drop/redirect | driver lifecycle/support |
| tc-BPF | rich skb context | later path, skb overhead |
| AF_PACKET | familiar socket | generally higher overhead |
| AF_XDP | userspace packet processing | UMEM/ring ownership complexity |
| DPDK | mature poll-mode dataplane | device ownership/deployment cost |
| HW offload | CPU savings | device-specific subset |

Choose by latency, throughput, portability, memory, operations, stack integration and observability.

## 10. Practical lab
See [lesson-37-xdp-lab/README.md](lesson-37-xdp-lab/README.md). Use disposable VM/veth; never test on management NIC without console fallback. Discover `ip -details link`, `ethtool -i/-l/-k`, `bpftool feature probe`, `bpftool net`; inspect XDP tracepoints. Generic XDP PASS/DROP and AF_XDP experiments are optional and device-dependent.

Build model:
```sh
cc -std=c11 -Wall -Wextra -Werror -O2 xdp_ownership_model.c -o xdp_ownership_model
./xdp_ownership_model
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer xdp_ownership_model.c -o xdp_ownership_model_san
ASAN_OPTIONS=detect_leaks=1 ./xdp_ownership_model_san
```
Expected: `PASS: 7 XDP ownership/generation assertions`.

## 11. Debug checklist
Confirm XDP mode/features; queue count/RSS/IRQ affinity; ethtool and driver XDP counters; xdp_exception/redirect errors/devmap events; AF_XDP ifindex/queue/XSKMAP/UMEM/FILL/completion; copy versus zero-copy; multi-buffer capability; reset epoch and DMA quiescence. Missing trace event is not proof no DMA occurred. Compare baseline, native PASS, DROP, redirect and AF_XDP under same workload.

## 12. Exercises
- **Beginner:** Explain generic/native difference and owner after every action.
- **Intermediate:** veth namespace PASS/DROP and devmap redirect; explain flush point.
- **Advanced:** design multi-queue zero-copy AF_XDP with queue mapping, UMEM states, SPSC synchronization, NUMA and reset.
- **Staff review:** NIC lacks zero-copy/fragments; capture target 100G and p99 bound. Compare copy mode, cpumap, RSS/hardware steering and DPDK; quantify CPU, drops, NUMA, operational cost and rollback.

## 13. Knowledge check
1. Why flush before NAPI completion? **Redirect batch/context must complete inside NAPI poll.**
2. Does AF_XDP imply zero-copy? **No; explicit copy/zero-copy modes.**
3. Why can XSKMAP drop despite entry? **Device/queue mismatch.**
4. What proves DMA stopped? **Hardware/driver stop and synchronization, not trace absence or generation alone.**
5. Why can veth reveal checksum metadata bug? **Peer validates skb checksum on receive.**

## 14. Source archaeology
Redirect docs define helper→driver enqueue→flush. AF_XDP docs specify SPSC ownership and queue binding. The redirect-neigh fix demonstrates packet bytes and skb metadata are separate correctness dimensions. Do not infer undocumented vendor behavior.

## References
- [v7.4-rc5 AF_XDP docs](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/networking/af_xdp.rst)
- [v7.4-rc5 redirect docs](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/bpf/redirect.rst)
- [XDP core](https://github.com/torvalds/linux/blob/v7.4-rc5/include/net/xdp.h)
- [AF_XDP UAPI](https://github.com/torvalds/linux/blob/v7.4-rc5/include/uapi/linux/if_xdp.h)
- [XDP tutorials](https://github.com/xdp-project/xdp-tutorial)
- [redirect-neigh fix](https://github.com/torvalds/linux/commit/e52523bdef238da29c42b6eff1dce00b09685fe3)

**Validation boundary:** C11 model is not XDP/NAPI/RCU/page_pool/DMA/AF_XDP/NIC emulation. No BPF object, kernel module, veth XDP, physical NIC, zero-copy, multi-buffer or offload test is claimed.
