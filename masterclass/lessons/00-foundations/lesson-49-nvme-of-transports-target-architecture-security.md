# Lesson 49 — NVMe over Fabrics: TCP, RDMA, Fibre Channel and Target Architecture

**Source baseline:** Linux v7.4-rc6, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Level:** Advanced / staff engineering · **Suggested duration:** 90 minutes  
**Prerequisites:** Lessons 19 (PCIe), 27 (firmware IPC), 46 (page cache/writeback), 47 (blk-mq/NVMe), 48 (multipath/ANA).

## Learning objectives

By the end, you should be able to:
1. Explain NVMe-oF host, target, subsystem, controller, queue and namespace roles.
2. Compare TCP, RDMA and Fibre Channel transports without assuming one is universally faster.
3. Trace Fabrics Connect, queue creation, command/data transfer and completion.
4. Configure a disposable Linux NVMe target through configfs and connect a host.
5. Explain DH-HMAC-CHAP, NQN/host ACLs, transport trust boundaries and key lifetime.
6. Diagnose request timeout, reconnect, R2T/data-transfer, target authentication and teardown races.
7. Separate transport recovery from namespace durability and application transaction semantics.

## Why NVMe-oF exists: documented history and motivation

Local NVMe maps the host block stack to a PCIe controller. NVMe over Fabrics carries the NVMe command model across a fabric so compute and storage can be separated while retaining NVMe queue/command semantics. The protocol architecture deliberately separates command set, transport binding and discovery/connection management.

**Documented protocol fact:** NVMe-oF defines transport-specific mechanisms for capsule delivery and data transfer. TCP, RDMA and Fibre Channel have different framing, resource and completion behavior. A transport is not simply a different socket under one identical DMA model.

**Observed Linux implementation:** the host side uses the NVMe fabrics core plus transport modules; the target side uses nvmet core plus transport modules. Target configuration is exposed through configfs. See the v7.4-rc6 source links below.

**Engineering interpretation:** optimize the whole path—CPU copies, memory registration, NUMA placement, NIC queues, interrupts, target backend and storage—not only link bandwidth. A zero-copy claim at one layer does not prove end-to-end zero-copy.

## Architecture and roles

- **Host:** initiates discovery/connect and submits I/O; exposes a block namespace.
- **Target:** accepts connections, authenticates hosts, maps subsystem namespaces and executes commands against a backend.
- **Subsystem:** logical storage service identified by an NQN.
- **Controller:** host-visible protocol controller instance with admin and I/O queues.
- **Queue pair:** submission/completion relationship; transport realizes it with transport-specific resources.
- **Namespace:** logical LBA space exported by the target.
- **Discovery controller:** advertises available subsystems/ports; discovery does not itself authorize access.
- **Port:** target transport address and service identifier, configured independently of namespace identity.

Conceptual path:

`application → VFS/block → NVMe host core → fabrics transport → network/fabric → nvmet transport → nvmet core → backend namespace`

For reads, data flows target-to-host; for writes, host-to-target. Exact data path differs: TCP socket/page-fragment/skb processing, RDMA memory registration/work requests, or FC exchange/LLDD operations.

## Transport comparison

| Dimension | NVMe/TCP | NVMe/RDMA | NVMe/FC |
|---|---|---|---|
| Fabric | IP network over TCP | RDMA-capable fabric (e.g. RoCE/iWARP/InfiniBand as supported) | Fibre Channel fabric |
| Deployment | Standard Ethernet/IP tooling | Requires compatible RNIC/fabric and RDMA stack | Requires FC HBA, fabric and LLDD |
| CPU cost | Socket/TCP processing, copies/segmentation depending path | Can reduce host CPU/data movement, but registration and completion work remain | FC stack/LLDD and exchange management |
| Latency | Network/TCP scheduling and congestion matter | Often low latency, but fabric/registration/NUMA matter | Fabric and HBA behavior dominate |
| Failure model | TCP connection loss, retransmit, congestion, reconnect | QP/CQ/device/fabric failure and memory-registration lifetime | Link/port/remote-port loss and exchange recovery |
| Main risk | socket/request lifetime, PDU/R2T parsing, backpressure | DMA mapping, MR lifetime, CQ draining and device removal | LLDD callbacks, remote-port and exchange lifetime |

Do not infer performance from transport names. Measure p50/p99/p99.9, CPU per I/O, memory pinning, queue depth, reconnect time, power and loss behavior using the same backend and workload.

## Pinned Linux source map (v7.4-rc6)

- [NVMe fabrics host core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/fabrics.c)
- [NVMe/TCP host](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [NVMe/RDMA host](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/rdma.c)
- [NVMe/FC host](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/host)
- [nvmet core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/core.c)
- [nvmet configfs](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/configfs.c)
- [nvmet/TCP target](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/tcp.c)
- [nvmet/RDMA target](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/rdma.c)
- [nvmet authentication](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/target)
- [NVMe fabrics documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/nvme)
- [NVMe target documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/nvmet)
- [NVMe stable ABI: target configfs/auth attributes](https://docs.kernel.org/admin-guide/abi-stable.html)

### Host connection path

1. A transport-specific host module registers with the fabrics core.
2. Connect parameters describe transport, address family, target address/service, subsystem NQN, host NQN and queue configuration.
3. The admin queue connects first; Identify and discovery/controller operations establish capabilities and namespace information.
4. I/O queues are created according to negotiated/controller limits and host policy.
5. blk-mq dispatch reaches NVMe host queue code; the transport builds capsules/PDUs or RDMA/FC work and manages data buffers.
6. Completion returns through transport receive/CQ/FC callbacks, validates command identity/status, then completes the block request.
7. Disconnect/reconnect tears down queues and transport resources. A command timeout can race with socket/CQ callbacks and reconnect work.

### Target configuration and request path

1. `nvmet` creates a subsystem with an NQN.
2. A namespace is configured with a backend (commonly a file or block device), enabled and linked into the subsystem.
3. A port is configured with transport/address/service attributes.
4. The port is linked to the subsystem; host access can be restricted with host NQN ACLs.
5. The transport accepts a Fabrics Connect, creates controller/queue state and passes protocol requests to nvmet core.
6. nvmet validates command/namespace/ACL state, builds a request and executes it against the backend; completion is returned by the transport.
7. Disconnect/port removal/controller teardown must stop new requests, drain in-flight work and release backend/transport references only after no callback can use them.

Use `git grep -n 'nvmet_' drivers/nvme/target`, `git log -- drivers/nvme/target/tcp.c` and `git blame` on a local v7.4-rc6 tree for symbol-level archaeology. A connector file view is not a substitute for local git blame; no local clone is claimed here.

## Authentication and isolation

DH-HMAC-CHAP authenticates host/controller peers using configured keys, hash algorithms and optional Diffie-Hellman groups. It is not encryption of all I/O data. Use transport/network security controls appropriate to the deployment; do not assume authentication alone provides confidentiality.

- Host NQN ACLs decide which hosts may connect to a subsystem.
- Discovery visibility and namespace authorization are separate controls.
- Keys are secrets: avoid command-line arguments, shell history, world-readable configfs workflows or logs containing key material.
- Bidirectional authentication uses separate controller-side credentials where configured.
- Validate supported algorithms/groups and crypto dependencies; a configured value is not proof the algorithm is available.
- Protect authentication state across admin and I/O queues: per-queue serialization does not automatically protect controller-wide keys shared by several queues.

## Concurrency, lifetime and failure-first analysis

1. **Timeout while CONNECTING:** a TCP request can be completed while send-list references or receive context still point at its request/bio. Queue not yet LIVE does not mean queue resources are absent. Prove command-ID retirement, send/receive context detachment, lock order and worker requeue.
2. **Authentication on multiple queues:** admin-queue renegotiation can replace controller-wide keys while another I/O queue processes AUTH. A queue-local lock cannot serialize shared controller state. Define controller-wide lock order and ensure every early-return path unlocks.
3. **RDMA device removal:** outstanding work requests may still reference registered memory. Stop submissions, drain/flush CQs, invalidate/unregister memory only after device completion/cancellation guarantees, then free pages and queue state.
4. **Target configfs removal during I/O:** configfs object references, namespace backend references and transport queue callbacks have distinct lifetimes. Unlinking a namespace does not prove requests have drained.
5. **TCP backpressure and R2T:** partial socket sends, PDU boundaries, digest/padding, receive state and R2T length arithmetic must remain consistent under short I/O and reconnect.
6. **Firmware/SoC storage gateway reset:** a network target process/host driver may restart while backend DMA or firmware still owns buffers. Define epochs and explicit hardware quiescence; a new connection does not invalidate stale DMA by itself.

### Source archaeology: current NVMe review signals

**Merged mainline (not a new post-checkpoint merge):** [NVMe fixes merge 9125f5e11f5f22500bda18311a09df4a6b13665d, 2026-12-03](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d). Maintainer summary includes NVMe/TCP socket lifetime and R2T length checks, target connect header digest handling, PCIe resume/doorbell issues, DMA-buf scatterlist validation and multipath/FC teardown fixes. This is merged in mainline development; do not infer stable backport coverage.

**Proposed/review, 2026-12-05:** [NVMe/TCP timed-out request lifetime patch v7](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/). The report describes a timeout during CONNECTING where the bio is completed/freed while send references/receive context still refer to the request; KASAN observed use-after-free in `nvme_tcp_try_send_data()`. The proposal retires the command ID and drops queue/send/receive references under the relevant locks. It is a proposal in this checkpoint, not a claimed merge/release.

**Proposed/review, 2026-12-05:** [nvmet authentication state serialization](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/). The report explains that controller-wide DH-HMAC-CHAP keys are shared across queues while queue-local auth locks do not serialize cross-queue use; admin renegotiation can free a key while an I/O queue uses it. The proposed controller mutex protects shared auth state. The author reports KASAN reproduction and notes AI assistance in drafting; maintainer review and normal evidence still determine acceptance. Do not describe AI-assisted drafting as a kernel-wide trend from one patch.

**Proposed/review, 2026-12-07:** [NVMe/TCP NIC-topology-aware I/O queue scaling](https://lore.kernel.org/linux-nvme/). The lore topic index lists v6 on Dec 7. Treat queue-topology scaling and queue-info export as proposed until an exact accepted commit is identified.

**Proposed/review, 2026-12-07:** [nvme-fabrics sysfs mutex deadlock proposal](https://lore.kernel.org/linux-nvme/20261206-fix-krn-2026-0010-v1-1-2b3188ac1d78@windriver.com/). Inspect lock nesting and sysfs callback context; do not assume dropping a mutex is safe without an alternative lifetime/serialization proof.

Why the apparently simple fix “complete the request and free it” is unsafe: transport workers can still hold request references or point their parser at the request's command ID/data. Completion, command-ID reuse, socket/CQ callback lifetime and queue reconnect are separate events.

## Design alternatives

| Design | Advantages | Costs / risks |
|---|---|---|
| TCP | Broad Ethernet compatibility and simpler infrastructure | CPU/socket overhead, congestion and socket lifetime complexity |
| RDMA | Efficient data movement and low-latency potential | MR/page pin lifetime, CQ/device recovery, fabric/RNIC complexity |
| FC | Established storage fabric integration | HBA/LLDD dependency, fabric administration and remote-port lifecycle |
| Kernel nvmet target | Integrated block/protocol implementation, configfs control | Kernel attack surface and strict in-kernel lifetime/locking |
| Userspace target | Flexible policy, process isolation and easier deployment iteration | Extra copies/context switches unless specialized I/O path; backend/transport ownership complexity |

Do not choose userspace merely because it appears safer: kernel target can avoid copies and use established transport primitives. Do not choose kernel target merely for speed: a parser/lifetime bug runs in kernel privilege. Upstream acceptance favors subsystem-consistent abstractions, bounded resource use, explicit teardown and testable behavior over a superficially shorter implementation.

## Runnable labs

### Lab A — read-only capability inventory

```bash
uname -r
grep -E 'CONFIG_NVME_(FABRICS|TCP|RDMA|FC|TARGET|TARGET_TCP|TARGET_RDMA|TARGET_AUTH)' \
  /boot/config-$(uname -r) 2>/dev/null || true
lsmod | grep -E 'nvme|nvmet|ib_core'
nvme list-subsys
```

Expected: only features built/loaded on the running kernel. Missing config file, utility or modules is an environment limitation, not proof that upstream lacks the feature.

### Lab B — disposable loopback target (requires root and kernel config)

Use a disposable VM. Never export a production block device or a filesystem backing the VM's root disk. The loop transport is useful for host/target protocol-path testing but does not validate TCP/RDMA/FC wire behavior.

```bash
sudo modprobe configfs
sudo mount -t configfs none /sys/kernel/config 2>/dev/null || true
sudo modprobe nvmet
sudo modprobe nvme-loop
sudo mkdir -p /sys/kernel/config/nvmet/subsystems/nqn.2026-12.example:lab
sudo mkdir -p /sys/kernel/config/nvmet/ports/1
```

Create a disposable backing file on a scratch filesystem, then configure a namespace using the nvmet configfs ABI documented for the target kernel. Set `device_path`, enable the namespace, set the port transport to `loop`, link the subsystem under the port's `subsystems` directory, and connect with `nvme connect -t loop -n nqn.2026-12.example:lab`. Exact attribute availability is kernel/config dependent; inspect `Documentation/ABI/testing/configfs-nvmet` and the matching v7.4-rc6 `configfs.c` before writing attributes. Disconnect with `nvme disconnect -n nqn.2026-12.example:lab`, unlink the subsystem, disable namespace, remove configfs objects, then unload modules only after all references are gone.

**Expected:** a host namespace appears only after a valid subsystem/port/namespace link and connect. No claim is made that this procedure was executed here.

### Lab C — NVMe/TCP in two disposable VMs

On target VM, configure nvmet subsystem, host ACL, namespace and TCP port bound to a lab-only interface. On host VM, use `nvme discover -t tcp -a <target-ip> -s <port>` then `nvme connect -t tcp -a <target-ip> -s <port> -n <subsys-nqn>`. Confirm with `nvme list-subsys`, test only a scratch namespace, then disconnect and remove target config.

Use an isolated virtual network, firewall rules and non-production credentials. Do not expose unauthenticated storage ports to an untrusted network.

### Lab D — trace and failure matrix

```bash
sudo trace-cmd list -e | grep -Ei 'nvme|tcp|block'
grep -iE 'nvme|virtio|mlx|ib' /proc/interrupts
nstat -az 2>/dev/null | head
ss -tin
```

Correlate host request submit, transport queue, target receive/execute, backend completion, response send and host completion. For fault tests, use VM network loss/reconnect or target service shutdown; record errors and checksum scratch data after recovery. Do not infer exactly-once writes from a successful reconnect.

## Observability and validation plan

- Use block tracepoints for request latency, transport trace/debug facilities for queue state, TCP statistics for retransmit/congestion, RDMA counters/CQ error state, and FC LLDD/fabric counters.
- Correlate clocks carefully across host and target; use synchronized clocks or explicit clock-offset estimation before subtracting timestamps.
- KUnit: parser bounds, command state transitions, request ID retirement, auth state serialization helpers.
- kselftest/blktests: configfs lifecycle, host connect/disconnect, reconnect, namespace removal and error propagation.
- Fault injection: partial TCP send/receive, timeout during CONNECTING, target restart, RDMA device removal, CQ error, auth renegotiation on parallel queues, backend I/O failure.
- Sanitizers: KASAN for UAF, KCSAN for races, lockdep for lock order, UBSAN for length arithmetic; none proves remote device quiescence.
- Fuzz protocol parsing and configfs input; bound queue counts, transfer lengths, memory pinning and per-host resources.
- Performance: compare transports at equal queue depth/backend/NUMA placement and report p50/p99/p99.9, CPU, memory, retransmits, reconnect time and tail latency.

## Exercises

**Beginner:** Draw host/target roles and trace one 4 KiB write through TCP. Identify which side owns the data buffer at every stage.

**Intermediate:** Compare TCP and RDMA for a multi-queue target. Include NUMA, queue-to-CPU mapping, memory registration, CQ affinity, network congestion and target backend latency.

**Advanced:** Design timeout/reconnect handling when a command times out while CONNECTING. Specify request references, command-ID generation, send/receive parser state, queue locks, worker cancellation and proof against double completion/UAF.

**Staff debugging:** KASAN reports a use-after-free in a TCP send worker after timeout; a separate target report shows auth key UAF across admin and I/O queues. Build two distinct lifetime/locking proofs; do not apply one global mutex or refcount without understanding lock order and callback semantics.

**Architecture trade-off:** Choose kernel nvmet versus userspace target for a multi-tenant DSP capture service. Address isolation, attack surface, latency, zero-copy claims, firmware/backend ownership, authentication, resource quotas and upstream maintenance.

## References

- [NVMe specifications](https://nvmexpress.org/specifications/)
- [Linux NVMe documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/nvme)
- [nvmet configfs ABI, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/ABI/testing/configfs-nvmet)
- [NVMe target Kconfig, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/Kconfig)
- [NVMe fixes merge 9125f5e1](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d)
- [TCP timed-out request UAF proposal, v7](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/)
- [nvmet cross-queue auth serialization proposal](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/)
- [Kernel release lifecycle](https://www.kernel.org/releases.html)

**Validation record:** This is a source-driven lesson with read-only inventory and disposable VM labs. No kernel build, nvmet loopback setup, TCP target/host, RDMA, FC, authentication exchange, network fault injection, KUnit, blktests or physical hardware test was executed in this authoring run.
