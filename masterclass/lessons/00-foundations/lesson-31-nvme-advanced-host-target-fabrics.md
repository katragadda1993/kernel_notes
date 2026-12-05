# Lesson 31 — NVMe Advanced Host, Target and Fabrics

**Level:** intermediate → advanced → staff  
**Estimated study time:** 2–3 hours  
**Source baseline:** Linux **v7.4-rc5** (all source links below are pinned to this tag)  
**Scope:** NVMe PCI host, namespace lifecycle, multipath/ANA, NVMe-oF transports, target, authentication, recovery and performance.

## Learning objectives

By the end, you should be able to:

1. Trace an NVMe command from a block request to an SQ entry, doorbell, CQE and block completion.
2. Distinguish the NVMe command set from a transport (PCIe, TCP, RDMA, Fibre Channel).
3. Explain host-controller versus target-subsystem responsibilities.
4. Interpret ANA states and understand why path selection is not the same as controller health.
5. Describe PRP/SGL, queue depth, MSI-X and polling trade-offs without confusing DMA addresses with CPU virtual addresses.
6. Design reconnect, reset and teardown so stale completions cannot complete a new command generation.
7. Validate TLS/DH-HMAC-CHAP policy and identify what it does—and does not—protect.
8. Build a repeatable performance and failure-injection plan.

## 1. Why NVMe evolved beyond local PCIe

NVMe defines a command set and queue model originally designed for low-latency non-volatile memory attached over PCIe. NVMe over Fabrics carries the same storage command model across a fabric. The transport changes how commands, data and completions are delivered; it does not make TCP, RDMA and PCIe equivalent.

**Documented history:** NVMe-oF was designed to extend NVMe's queue-oriented model to networked storage while retaining the command semantics. The Linux implementation reflects that split: common host logic in `drivers/nvme/host/`, transport-specific code in PCI/TCP/RDMA/FC modules, and target logic in `drivers/nvme/target/`.

**Engineering interpretation:** debug by plane. First establish controller/session state, then queue progress, then data transfer, then namespace/path policy. A reachable TCP socket does not prove an NVMe controller is live; a live controller does not prove a namespace is ANA-usable.

## 2. Architecture and roles

```text
HOST (initiator)                         TARGET (responder)
----------------                         -----------------
filesystem / application                 backing store
       |                                      |
VFS -> bio -> blk-mq                     nvmet namespace
       |                                      |
NVMe host core <---- command semantics ----> nvmet core
       |                                      |
transport ops                              target port
  | PCIe                                    | TCP / RDMA / FC
  | TCP                                     |
  | RDMA                                    |
  | FC                                      |
  +---------- fabric / PCIe link -----------+
```

- **Host driver:** discovers controllers, creates admin/I/O queues, submits commands, maps data, handles completions, exposes namespaces as block devices.
- **Target subsystem:** exports namespaces/backing devices, creates subsystem/ports/hosts, validates commands and returns completions.
- **Transport:** carries capsules/commands and data. PCIe uses controller registers and DMA queues; TCP/RDMA/FC use network/fabric resources.
- **Multipath:** may expose one namespace through multiple controllers/paths. ANA reports accessibility/optimization state; it is not a replacement for transport liveness.

## 3. Source map — v7.4-rc5

Use these exact tag-pinned files while following the lesson:

- [NVMe host core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/core.c)
- [PCI host transport](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/pci.c)
- [Fabrics common host code](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/fabrics.c)
- [Fabrics host definitions](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/fabrics.h)
- [NVMe/TCP host](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/tcp.c)
- [NVMe/RDMA host](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/rdma.c)
- [NVMe/FC host](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/host/fc.c)
- [Multipath and ANA](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/nvme/host)
- [Target core](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/target/core.c)
- [Target configfs](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/target/configfs.c)
- [Target TCP](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/nvme/target/tcp.c)
- [NVMe documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/nvme)
- [NVMe host Kconfig/Makefile](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/nvme/host)

When reading source, start at probe/connect and follow the ops table into queue setup, then follow request submission to completion. Do not infer that a similarly named helper has identical semantics across transports.

## 4. Host command lifecycle

A simplified PCIe host path:

1. PCI probe enables the device, maps BARs, sets DMA masks and allocates controller state.
2. Controller reset/enable and admin queue setup establish the admin command path.
3. Identify and feature commands discover controller capabilities.
4. I/O queues are created and mapped to CPUs/interrupt vectors or polling queues.
5. Namespace scan discovers NSIDs and capacity/format; block devices are published.
6. blk-mq dispatch maps request payload and constructs command data pointers.
7. The host writes the SQ entry, applies the required DMA ordering and rings the doorbell.
8. Controller DMA reads the command and transfers payload.
9. Controller writes CQE; IRQ or polling consumes it, validates command ID/status and completes the request.
10. Timeout/reset/removal must prevent late completion from touching freed queue/request state.

For fabrics, the common host layer creates a controller over a transport. The transport handles connection establishment, queue creation, capsule framing and data movement. A TCP connection is only the transport substrate; NVMe Fabrics Connect establishes the NVMe controller association and queue semantics.

## 5. Queue model and data pointers

- **SQ:** host-produced command entries; controller consumes them.
- **CQ:** controller-produced completion entries; host consumes them.
- **CID:** command identifier used to match completion to outstanding command state.
- **Doorbell:** MMIO notification of queue progress; not the payload itself.
- **PRP:** physical-region page pointers for data buffers, subject to controller page-size and alignment constraints.
- **SGL:** scatter-gather descriptor representation when supported/selected.
- **DMA address:** device-visible address, potentially an IOVA; never assume it equals CPU VA or physical address.

For PRP reasoning, calculate:
- bytes available in PRP1 after the initial page offset;
- remaining data pages;
- list-page data slots;
- chain-pointer slots;
- maximum transfer and segment limits.

A PRP list page with 512 8-byte entries does **not** always carry 512 data-page addresses: a chaining entry consumes a slot. The actual construction code and hardware limits govern the maximum.

## 6. Fabrics transport comparison

| Transport | Data movement | Main integration costs | Debug focus |
|---|---|---|---|
| PCIe | Controller DMA to host memory | BAR, DMA/IOMMU, MSI-X, reset | AER, queue reset, DMA quiescence |
| TCP | Capsules and data over TCP sockets | Network stack, CPU, copies/zero-copy policy | reconnect, PDU sequence, socket errors |
| RDMA | RDMA queue pairs and registered memory | HCA, MR registration, completion queues | QP state, MR lifetime, CQ errors |
| Fibre Channel | FC exchange/association | FC transport, remote-port lifecycle | association recovery, link events |

Do not assume all transports use identical queue allocation, memory registration, interrupt or error recovery paths. Compare their ops and teardown implementations.

## 7. ANA and multipath

ANA (Asymmetric Namespace Access) reports path accessibility/optimization. Common states include:
- **Optimized:** path is accessible and preferred for optimized I/O.
- **Non-optimized:** accessible but not preferred.
- **Inaccessible:** path must not carry normal I/O.
- **Persistent loss:** path is not expected to recover without reconfiguration.
- **Change:** transitional state; re-evaluate rather than assuming a stable preference.

The multipath layer evaluates path state and configured policy. A path can be transport-live but ANA-inaccessible. Conversely, ANA state can be stale until an asynchronous update is processed.

Debug in this order: controller state → namespace identity/NSID → ANA group/state → path policy → request routing → completion/error status. Avoid treating path count as usable redundancy.

## 8. Target subsystem

The Linux NVMe target separates:
- subsystem and namespace configuration;
- port/listener and transport configuration;
- host access control;
- command parsing/validation;
- backend I/O;
- response completion.

A target backend may be a block device or another supported storage backend. Exporting a backing device does not transfer ownership of its lifetime to a remote initiator. The target must retain references and stop new commands before unexporting/freeing backend state.

Operational lab guidance: use isolated VMs or network namespaces and disposable loop/block devices. Never expose a host's real root/data device or an unauthenticated target to an untrusted network.

## 9. Security: TLS and DH-HMAC-CHAP

- **TLS** protects the transport channel where supported/configured; validate certificates, trust roots, identity and policy.
- **DH-HMAC-CHAP** authenticates the NVMe host/controller relationship using configured secrets and protocol negotiation.
- Authentication is not authorization: target host NQN/ACL and subsystem access policy still matter.
- Protect secret material in configfs and automation; avoid putting secrets in shell history or logs.
- On reconnect, re-establish security state according to policy; do not silently downgrade to plaintext or unauthenticated access.
- Validate parse failures and secret replacement/teardown for zeroization and lifetime correctness.

Security review must distinguish wire confidentiality, peer authentication, host authorization and backing-store access controls.

## 10. Recovery and teardown state machine

A useful driver-level model is:

`DISCONNECTED → CONNECTING → LIVE → RESETTING → CONNECTING/LIVE`

Removal transitions to `DELETING`; it must not be confused with recoverable reset.

Safe recovery outline:
1. Stop new submissions and mark the controller/path unavailable.
2. Freeze/quiesce queues using the correct host/transport synchronization.
3. Stop or reset hardware/transport and establish that DMA/remote completions can no longer arrive.
4. Synchronize IRQs, pollers, workqueues, timers and callbacks.
5. Complete/fail each outstanding command exactly once.
6. Unmap DMA/MR resources and release queue memory only after completion/quiescence.
7. Recreate queues and security association, re-identify controller/namespaces and refresh ANA.
8. Resume submissions only after the controller is fully live.

**Concurrency warning:** queue state, controller state and namespace/path state are separate lifetimes. A reference to the controller does not automatically retain every queue, request, work item or transport resource.

## 11. Performance characterization

Measure, do not guess:
- IOPS and bandwidth by read/write mix and block size;
- p50/p95/p99/p99.9 latency;
- queue depth and number of I/O queues;
- CPU utilization, softirq/workqueue load and IRQ distribution;
- NUMA placement of queues and memory;
- PCIe link width/speed or fabric link characteristics;
- TCP retransmits/socket memory, RDMA CQ pressure or FC link events;
- multipath failover interruption and recovery time.

Change one dimension at a time. A higher queue depth can improve throughput but increase tail latency and resource pressure. Compare direct I/O and buffered I/O carefully; page cache can obscure the device's actual behavior.

Useful tools include `nvme list`, `nvme id-ctrl`, `nvme list-subsys`, `nvme ana-log`, `nvme connect`, `nvme disconnect`, `iostat -x`, `blktrace`/tracepoints, `bpftrace` where permitted, `ethtool`, `ss`, `rdma resource` and kernel trace events. Exact command availability depends on userspace versions and transport.

## 12. Debugging scenarios

### A. Controller connects but no namespace appears
Check Identify Controller/Namespace status, NSID, namespace attachment, ANA state, subsystem ACL and scan logs. A successful Fabrics Connect does not prove namespace discovery succeeded.

### B. I/O works until controller reset, then stale completion appears
Inspect CID/tag reuse, queue generation, IRQ/poller synchronization, transport callback lifetime and exactly-once completion. Ensure old queue completions cannot be interpreted in a newly allocated queue generation.

### C. TCP reconnect succeeds but I/O fails
Separate socket establishment from Fabrics Connect, queue creation, authentication, namespace discovery and ANA refresh. Inspect PDU sequence/data digest, socket errors and controller state.

### D. RDMA works at low queue depth but fails under load
Inspect MR registration limits, CQ sizing, QP state, completion draining, SG mapping, memory lifetime and resource exhaustion. Do not increase queue depth before proving completion capacity and memory registration budgets.

### E. Multipath fails over but latency spikes
Capture ANA transitions, path policy, controller reset events, queue freeze time, outstanding request count and retry policy. Distinguish inaccessible path from transport failure and persistent loss.

### F. Target removal hangs
Find outstanding backend requests, fabrics queues, authentication timeout work, configfs references and transport callbacks. Stop new commands, drain outstanding work, then release namespace/backend objects.

## 13. Runnable lab — controller/command lifecycle model

The companion C11 lab models state transitions, outstanding-command ownership, generation/epoch rejection, duplicate completion, namespace range bounds, ANA eligibility and TLS/authentication reconnect gates. It does **not** emulate NVMe hardware, fabrics PDUs, a real multipath implementation or cryptography.

From the lab directory:

```sh
make clean all
./nvme_model
make sanitize
```

Expected final line:

```text
SUMMARY: 7 checks passed
```

Read [lab README](lesson-31-nvme-fabrics-lab/README.md) and [validation log](lesson-31-nvme-fabrics-lab/validation.log). Results apply only to the host-side model. No kernel module, QEMU NVMe, physical NVMe, TCP/RDMA/FC target, TLS handshake or throughput benchmark is claimed.

## 14. Exercises

**Beginner**
1. Draw the host and target roles for PCIe and TCP.
2. Explain SQ, CQ, CID and doorbell.
3. Compare PRP and SGL.
4. List ANA states and allowed path behavior.

**Intermediate**
5. Trace a request from blk-mq dispatch through PCIe completion.
6. Compare TCP and RDMA queue/resource lifetimes.
7. Configure an isolated NVMe/TCP target with disposable storage and authentication; document every command and cleanup step.

**Advanced**
8. Calculate PRP list capacity for an unaligned first page and chained list pages.
9. Design a reset algorithm that prevents stale completion after CID reuse.
10. Capture ANA failover and correlate path state, block requests and latency.

**Staff**
11. Review an NVMe transport teardown for callbacks that can outlive queue/controller memory.
12. Design target isolation, authentication, authorization and secret rotation.
13. Build a failover/performance test matrix across transport, queue depth, NUMA and workload.
14. Explain what must be backported together when fixing a transport recovery race.

## 15. References

- [NVMe specifications — NVM Express](https://nvmexpress.org/specifications/)
- [Linux NVMe documentation, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/nvme)
- [NVMe host source, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/nvme/host)
- [NVMe target source, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/nvme/target)
- [Block layer documentation, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/block)
- [DMA API HOWTO, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst)
- [PCI error recovery, v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/PCI)

**Next:** Lesson 32 — DRM/KMS graphics architecture: GEM/TTM, PRIME/dma-buf, atomic modesetting, display pipelines, fences, IRQs and GPU recovery.
