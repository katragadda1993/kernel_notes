# Lesson 103 — USB4 Bandwidth Allocation, Tunnel Resource Arbitration and QoS

**Level:** Advanced → Staff engineer  
**Source baseline:** Linux v7.4-rc6 (use the exact target-tree links below; re-check before applying APIs to another branch)  
**Prerequisite:** Lessons 101–102  
**Status:** Instructional labs; no USB4 hardware experiment is claimed.

## Learning objectives

By the end, you should be able to:

1. Distinguish raw link rate, encoded capacity, usable payload bandwidth and a tunnel's reservation.
2. Explain why USB4/Thunderbolt bandwidth is a shared, directional, topology-constrained resource rather than one scalar speed.
3. Trace DisplayPort, PCIe and USB3 tunnel setup at the Linux abstraction boundary without assuming Linux owns every router register.
4. Build a resource-admission model with explicit units, direction, headroom, rollback and fairness.
5. Diagnose a tunnel that is valid but under-performing, or one rejected despite apparently free aggregate bandwidth.
6. Design tests for concurrent allocation, hot-unplug, link retraining, reset and PM transitions.

## 1. Why this problem exists

USB4 transports several protocols over a shared fabric. A display stream may need a bounded service rate; PCIe traffic is bursty and latency-sensitive; USB3 traffic has its own link and scheduling constraints. A single cable's headline rate does not guarantee that every protocol can consume that rate simultaneously.

The engineering question is admission control: can a new path be configured without violating existing path constraints? The answer depends on the direction and each link/adapter along the path, not just the host router's nominal link speed.

**Historical/documented context:** USB4 inherits concepts from Thunderbolt fabric routing and adds protocol tunneling. Linux's Thunderbolt subsystem models routers, ports, paths and tunnels. Firmware-managed Connection Manager (ICM) versus software Connection Manager ownership remains a key boundary. The kernel driver must respect whichever entity owns configuration; it must not independently reprogram firmware-owned resources.

## 2. Vocabulary and units — do not conflate them

- **Link rate:** signaling rate of a physical lane/link.
- **Encoded capacity:** rate remaining after line coding and protocol overhead.
- **Payload capacity:** capacity available after framing, flow-control and implementation overhead.
- **Tunnel demand:** the bandwidth a protocol path needs in a particular direction.
- **Reservation:** capacity committed by admission/configuration policy.
- **Observed throughput:** measured application payload rate; not equal to reservation.
- **Latency/jitter:** time behavior; a bandwidth reservation alone is not an end-to-end latency guarantee.

USB4 link and tunnel accounting is direction-aware. A bidirectional link may have distinct transmit and receive budgets. Never add upstream and downstream figures and report the sum as one-way capacity. Also do not apply a generic percentage for encoding overhead unless the exact USB4 generation, lane mode and protocol accounting source justify it.

Use integer units in code (for example, bits/s or bytes/s) and convert once at the API boundary. Avoid floating-point comparisons in admission logic.

## 3. Architecture and data flow

```text
DisplayPort source ─ DP adapter ─┐
PCIe root/endpoint ─ PCIe adapter ├─ Router path(s) ─ USB4 links ─ Host router/NHI
USB3 host/device ─ USB3 adapter ──┘
                         |
                 CM / firmware ICM
                         |
       topology + capabilities + resource constraints
                         |
       validate -> reserve -> program -> verify -> publish
```

The diagram is conceptual, not a claim that all platforms expose identical hardware blocks. A path may traverse multiple routers and links. A bottleneck on any hop can constrain the end-to-end tunnel. Shared adapter resources can also constrain otherwise independent paths.

### Admission-control invariants

For each resource edge (e) and direction (d):

`used[e][d] + requested[e][d] <= capacity[e][d] - guard[e][d]`

The guard is a policy margin only where the implementation/specification requires one; do not invent a universal guard percentage. Check integer overflow before addition. Validate every hop and shared adapter, not only the first link.

A request must be transactional:

1. Snapshot/hold the topology generation and references.
2. Resolve the complete path and direction mapping.
3. Compute demand and resource constraints.
4. Reserve all required resources or none.
5. Program router/adapter state through the owning CM.
6. Confirm completion/state.
7. Publish the tunnel to consumers.
8. On any failure, undo only resources actually acquired, in reverse order.

A software reservation table is not itself proof that hardware accepted programming. Keep desired, reserved, programmed and operational state distinguishable.

## 4. Linux source map and call-path study

Use pinned v7.4-rc6 sources. The source tree is authoritative for the target version; internal functions are not stable driver ABI.

- [Thunderbolt subsystem directory](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Tunnel implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tunnel.c)
- [Path implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/path.c)
- [Switch/router implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [Connection Manager core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tb.c)
- [DisplayPort tunnel implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tunnel.c)
- [PCIe tunnel implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/tunnel.c)
- [Thunderbolt documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/admin-guide/thunderbolt)

Study the concrete call sites in the pinned tree rather than relying on names alone. In particular, follow the CM-specific path creation and teardown for the protocol you are studying. ICM and software CM may perform different operations and use different command/response paths.

### Source archaeology exercise

Run:

```sh
git checkout v7.4-rc6
git log --oneline -- drivers/thunderbolt/tunnel.c drivers/thunderbolt/path.c
git blame -L 1,220 drivers/thunderbolt/tunnel.c
git log --oneline --grep='bandwidth\|tunnel\|DisplayPort' -- drivers/thunderbolt
```

For each relevant change, record: commit, previous behavior, new behavior, stated rationale, affected call path and whether the rationale is in the commit message/review or is your own interpretation. Do not infer proprietary controller behavior from generic code.

## 5. Protocol-specific demand

### DisplayPort

Display demand is derived from the display mode and transport parameters. Pixel clock, bits per pixel, blanking/transport rules, compression and link configuration all matter. A naive `width × height × refresh × bpp` estimate is useful as a first-order sanity check but is not a complete DP tunnel reservation algorithm.

The source of truth is the DisplayPort/USB4 specification and the actual kernel DP tunnel implementation. Validate the negotiated mode, link configuration and tunnel state. Do not treat EDID maximum mode as proof that the fabric can admit that mode.

### PCIe

PCIe traffic is bursty. Peak payload bandwidth, sustained throughput, read completion behavior, credits, MRRS/MPS, endpoint DMA patterns and latency interact. A fixed reservation can protect a minimum service objective but may strand capacity; purely opportunistic sharing can create tail-latency regressions.

The tunnel does not replace PCIe enumeration, BAR assignment, DMA API mappings, IOMMU isolation or AER recovery. A successful tunnel is only one layer of readiness.

### USB3

USB3 tunnel capacity and the USB3 link's own scheduling/endpoint constraints are separate. Isochronous audio/video has deadlines and bounded service needs; bulk traffic can use residual service. Do not infer USB audio jitter from average bulk throughput.

## 6. API and lifecycle walkthrough

At the Linux boundary, the high-level flow is:

1. A protocol consumer requests a tunnel through the Thunderbolt subsystem's protocol-specific helper.
2. The CM identifies routers/ports and constructs a path description.
3. The implementation validates port capabilities and resource constraints.
4. CM-specific operations configure path/adapter state.
5. Successful configuration is represented by a tunnel object and exposed to the consumer.
6. Teardown disables the path and releases resources before references disappear.

Inspect actual prototypes and call sites in the pinned source; helper names and implementation details can change between releases. Do not invent a generic public bandwidth API if the target tree does not provide one.

### Error handling rules

- Propagate `-ENOSPC`/resource rejection distinctly from link-down, authorization failure and transport timeout.
- A timeout is ambiguous: hardware may have accepted the command but the completion was lost. Query/reconcile state before blindly retrying non-idempotent programming.
- Partial path programming must unwind in reverse order.
- If the topology generation changes, abandon stale calculations and restart against a fresh referenced topology.
- Preserve the first causal error while recording cleanup failures separately.
- Never free path/router state while command completion, IRQ, work or firmware callback can still reference it.

## 7. Design alternatives

| Design | Benefits | Costs / failure modes |
|---|---|---|
| Strict reservation per hop/direction | Predictable admission; easier to reason about guarantees | Capacity can be stranded; conservative rejection |
| Best-effort statistical sharing | Higher average utilization | Tail latency and contention; harder guarantees |
| Central serialized allocator | Simple global invariant and rollback | Head-of-line blocking; CM lock contention |
| Per-router concurrent allocators | Parallel independent operations | Shared-hop races; lock ordering and distributed rollback |
| Firmware/ICM-owned allocation | Matches autonomous platform policy | Less observability; command/notification synchronization |
| OS software CM | Policy visibility and testability | Must correctly own router sequencing, reset and recovery |

A simple global bandwidth counter is attractive but wrong when paths share only some links, use opposite directions, or contend for adapter-specific resources. A per-tunnel average-rate field cannot express every-hop capacity.

## 8. Failure-first engineering scenarios

### Scenario A — two allocators race

Two DisplayPort requests each observe enough free capacity and both reserve it. If check and update are not atomic across all shared edges, aggregate reservation exceeds capacity.

**Required design:** serialize the shared resource transaction or use a lock/transaction scheme that reserves all edges atomically. Lock ordering must be deterministic. A failed later-hop reservation must release earlier reservations.

### Scenario B — link retrains after reservation

A link's negotiated capacity changes during reset/resume or retraining. Existing reservations may no longer fit.

**Required design:** tie allocations to a topology/link generation. Quiesce or reconcile affected tunnels, re-evaluate capacity and notify consumers. Do not silently keep stale accounting.

### Scenario C — completion lost after hardware programming

The command times out, software rolls back, but hardware had actually accepted the path. A retry can create duplicate state or conflict.

**Required design:** distinguish command transport completion from operation state. Reconcile router state, use transaction identity where available, and make cleanup idempotent.

### Scenario D — disconnect during rollback

A downstream router disappears while software is disabling a partially programmed path. Some register/CM operations are no longer legal.

**Required design:** state-specific access rules; retain references; tolerate expected absence; stop retries; drain asynchronous work; release software resources only after hardware/firmware can no longer DMA or callback.

### Scenario E — display mode change starves PCIe

A new high-demand DP mode is admitted based on aggregate free bandwidth but overloads a shared hop or causes PCIe tail latency to rise.

**Required design:** account per-hop and per-direction; define explicit priority/fairness policy; measure tail latency and error/retry behavior, not only average throughput.

## 9. SoC integration implications

For a platform NHI, bandwidth policy is only one layer. Audit:

- NHI requester identity and DMA mask.
- IOMMU domain and any firmware-owned DMA.
- MMIO/IRQ and always-on wake path.
- PHY, retimer, clocks, reset and power-domain sequencing.
- Interconnect bandwidth votes where the SoC has a fabric/NoC.
- Runtime PM references while CM commands or tunnel traffic are active.
- Reset domains shared with other IP.
- Firmware/SCMI/mailbox dependencies and error notification.

A SoC interconnect vote is not equivalent to a USB4 tunnel reservation. One constrains internal SoC fabric resources; the other configures external USB4 fabric paths. Both may be necessary.

For audio over USB3, test isochronous service and period deadlines while PCIe and DP tunnels are active. Correlate ALSA XRUNs with USB transfer completion and link/CM events. Do not assume a single observed XRUN proves tunnel starvation.

## 10. Runnable userspace admission-control lab

This deterministic C program models per-edge, per-direction reservations, atomic admission under a mutex, overflow-safe capacity checks and rollback. It is **not** the Linux USB4 implementation and does not model router registers, protocol encoding or real link capacity.

Save as `usb4_admission.c`:

```c
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define EDGES 3
#define DIRS 2
struct allocator {
    pthread_mutex_t lock;
    uint64_t capacity[EDGES][DIRS];
    uint64_t used[EDGES][DIRS];
};
struct request {
    uint64_t demand[EDGES][DIRS];
};
static bool fits(uint64_t used, uint64_t demand, uint64_t cap)
{
    return demand <= cap && used <= cap - demand;
}
static bool reserve(struct allocator *a, const struct request *r)
{
    bool ok = true;
    pthread_mutex_lock(&a->lock);
    for (int e = 0; e < EDGES && ok; e++)
        for (int d = 0; d < DIRS; d++)
            if (!fits(a->used[e][d], r->demand[e][d],
                      a->capacity[e][d])) {
                ok = false;
                break;
            }
    if (ok)
        for (int e = 0; e < EDGES; e++)
            for (int d = 0; d < DIRS; d++)
                a->used[e][d] += r->demand[e][d];
    pthread_mutex_unlock(&a->lock);
    return ok;
}
static void release(struct allocator *a, const struct request *r)
{
    pthread_mutex_lock(&a->lock);
    for (int e = 0; e < EDGES; e++)
        for (int d = 0; d < DIRS; d++) {
            if (r->demand[e][d] > a->used[e][d]) {
                fprintf(stderr, "accounting underflow\n");
                a->used[e][d] = 0;
            } else {
                a->used[e][d] -= r->demand[e][d];
            }
        }
    pthread_mutex_unlock(&a->lock);
}
int main(void)
{
    struct allocator a = { .lock = PTHREAD_MUTEX_INITIALIZER };
    for (int e = 0; e < EDGES; e++)
        for (int d = 0; d < DIRS; d++)
            a.capacity[e][d] = 1000;
    struct request dp = { .demand = {
        { 700, 0 }, { 700, 0 }, { 700, 0 } } };
    struct request pcie = { .demand = {
        { 400, 0 }, { 100, 0 }, { 100, 0 } } };
    bool first = reserve(&a, &dp);
    bool second = reserve(&a, &pcie);
    printf("DP reservation: %s\n", first ? "accepted" : "rejected");
    printf("PCIe reservation: %s\n", second ? "accepted" : "rejected");
    release(&a, &dp);
    bool retry = reserve(&a, &pcie);
    printf("PCIe after DP release: %s\n", retry ? "accepted" : "rejected");
    return !(first && !second && retry);
}
```

Build/run:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pthread usb4_admission.c -o usb4_admission
./usb4_admission
```

Expected deterministic output:

```text
DP reservation: accepted
PCIe reservation: rejected
PCIe after DP release: accepted
```

This output is derived from the model's stated capacities and demands; it is not a hardware test. Extend it with two concurrent request threads and a shared-hop graph. Add assertions that no edge ever exceeds capacity.

## 11. Debugging and observability playbook

1. Record negotiated link generation/width and link state before calculating expected throughput.
2. Capture topology: router IDs, ports, adapter types and path hops.
3. Identify CM ownership (software or ICM) and collect its command/notification trace.
4. Distinguish admission rejection from command timeout, authorization failure and link-down.
5. Compare per-hop/directional demand with available capacity.
6. Correlate DP mode changes, PCIe AER, USB3 transfer errors, runtime PM and retraining.
7. Use dynamic debug and available Thunderbolt tracepoints in the target tree; inspect `/sys/bus/thunderbolt/devices/` and debugfs only where enabled.
8. Measure payload throughput and tail latency under concurrent protocol load. Record test topology, firmware, kernel commit and cable/retimer identity.

**Common mistakes:** treating advertised link rate as payload; summing both directions; ignoring intermediate hops; assuming all protocol demand is constant; confusing tunnel creation with endpoint enumeration; retrying ambiguous timeouts blindly; using a global counter for a graph; and freeing tunnel state before asynchronous teardown completes.

## 12. Validation strategy

- **KUnit:** pure capacity arithmetic, overflow, direction mapping, graph bottleneck, all-or-nothing reservation, rollback and stale-generation rejection.
- **Concurrency:** KCSAN/lockdep plus repeated simultaneous allocation/release; assert capacity invariants after every operation.
- **Fault injection:** fail each path-programming step, timeout after command submission, fail cleanup, disconnect each hop and reset during allocation.
- **Integration:** concurrent DP modes, PCIe storage traffic and USB3 isochronous/bulk traffic; record throughput, p99/p99.9 latency, display stability and audio XRUNs.
- **PM:** autosuspend/resume and system suspend while tunnels are active; verify re-admission/reconciliation after link retraining.
- **Security:** verify authorization and IOMMU policy independently of bandwidth admission.

No results are claimed until these tests are actually run on a named kernel and platform.

## 13. Exercises

### Beginner
1. Explain why 40 Gb/s headline rate is not a guarantee of 40 Gb/s application payload.
2. Draw a three-hop route and identify the bottleneck independently for each direction.
3. Modify the C lab to reject zero/overflowing requests and report the first failing edge.

### Intermediate
1. Add a transaction object that records exactly which edges were reserved and supports idempotent rollback.
2. Add a topology generation; reject a reservation if generation changes between path calculation and commit.
3. Add a priority policy and demonstrate how strict priority can starve bulk PCIe traffic.

### Advanced / Staff
1. Design lock ordering for concurrent tunnels sharing a subset of router hops. Prove no deadlock and no overcommit.
2. Design reconciliation after a lost completion where hardware may have accepted the tunnel. Explain why blind retry is unsafe.
3. Define an experiment that distinguishes fabric congestion from SoC NoC throttling and PCIe endpoint limitations.
4. Propose an admission policy that protects USB audio deadlines without permanently starving NVMe throughput. Specify measurable acceptance criteria.

## 14. References

- [Linux v7.4-rc6 Thunderbolt driver](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [Linux v7.4-rc6 Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [USB4 specification overview — USB-IF](https://www.usb.org/usb4)
- [Thunderbolt technology](https://www.intel.com/content/www/us/en/architecture-and-technology/thunderbolt/thunderbolt-technology-general.html)
- Lessons [101](lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md) and [102](lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md).

**Source facts vs interpretation:** Linux source establishes the object model and implemented call paths. Protocol specifications define transport constraints. The admission equations and fairness policies above are engineering models for reasoning/testing, not claims that Linux v7.4-rc6 implements this exact generic allocator.
