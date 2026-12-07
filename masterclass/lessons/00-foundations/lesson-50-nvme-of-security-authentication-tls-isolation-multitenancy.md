# Lesson 50 — NVMe-oF Security, Authentication, TLS and Multi-Tenant Isolation

**Source baseline:** Linux v7.4-rc6, tag `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Level:** Advanced/staff · **Duration:** 90 minutes · **Prerequisites:** Lessons 47–49, credentials, keyrings and networking.

## Learning objectives
1. Separate peer authentication, host authorization, transport confidentiality and storage authorization.
2. Explain DH-HMAC-CHAP and why it does not encrypt subsequent I/O.
3. Trace host NQN, subsystem NQN, host ACL, discovery and Connect trust decisions.
4. Compare TCP/TLS, RDMA and FC security boundaries.
5. Design namespace, queue, memory, CPU, bandwidth and backend quotas.
6. Audit secret lifetime, cross-queue locking, configfs teardown and reconnect.
7. Plan KASAN/KCSAN/lockdep, fuzzing and negative authorization tests.

## 1. Threat model before configuration

Distinguish transport endpoint, host identity, subsystem identity, controller/session, tenant and backend. A host NQN is an identity label; network reachability is not authorization. Authentication proves possession/knowledge under a protocol exchange; authorization decides which subsystem/namespace the identity may access.

**Protocol fact:** DH-HMAC-CHAP authenticates peers and can establish key material. It does **not** encrypt subsequent NVMe commands or data. Confidentiality requires a supported transport/network protection mechanism, such as a correctly deployed TLS layer. Verify exact kernel, transport, userspace and target support; never claim “NVMe-oF is encrypted” solely because CHAP is enabled.

Security chain: transport admission → peer authentication → host/NQN authorization → namespace permission → resource quota → backend access. Success at one stage must not imply later authorization.

## 2. Architecture and data flow

```text
Untrusted network/fabric
  -> TCP/RDMA/FC listener
  -> Discovery / Fabrics Connect
  -> peer authentication (if configured)
  -> host identity + subsystem ACL
  -> controller and queue creation
  -> namespace / reservation checks
  -> per-tenant queue, memory, CPU and bandwidth budgets
  -> nvmet backend -> block/filesystem/device
```

The host validates expected subsystem identity and endpoint policy; the target enforces ACLs even when the initiator can reach the listener. Firewalling is defense in depth, not storage authorization.

| Mechanism | Provides | Does not automatically provide |
|---|---|---|
| Host NQN / ACL | Identity label and access policy | Cryptographic proof/confidentiality |
| DH-HMAC-CHAP | Peer authentication/key establishment | Encryption of later I/O |
| TLS, when supported/configured | Channel confidentiality/integrity | Namespace authorization/quotas |
| Firewall | Reachability restriction | Storage identity or command authorization |
| NVMe reservations | Coordinated access semantics | General tenant isolation |

## 3. Linux source map — pinned to v7.4-rc6

- [NVMe host](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/host)
- [NVMe target](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/target)
- [nvmet configfs](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/configfs.c)
- [NVMe target documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/nvme/nvmet.rst)
- [Kernel key retention service](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/security/keys/core.rst)
- [NVMe documentation](https://github.com/torvalds/linux/tree/v7.4-rc6/Documentation/nvme)

Inspect exact callers/callees in the pinned tree; internal NVMe APIs are not stable ABI. Trace configfs subsystem/namespace/port/host creation, link/unlink, Connect admission and controller teardown. For every object ask: who owns its reference, what publishes it, what prevents removal during use, and which errors unwind partial setup?

### DH-HMAC-CHAP state and lifetime
Treat secrets as owned resources:
- Parse into temporary state; validate lengths, algorithms and protocol state before publication.
- Serialize **all** readers/writers of controller-wide key state. A queue-local lock cannot serialize another queue.
- Never log keys, derived secrets or challenge responses.
- On replacement/disconnect, block new readers, synchronize in-flight AUTH processing, then erase/free old state.
- Audit partial negotiation, retries, duplicate AUTH, queue teardown and timeout.

A mutex may be invalid if any caller cannot sleep. An immutable refcounted snapshot or RCU publication may suit read-mostly state, but secret erasure and grace-period lifetime must be proven. Do not add RCU just to avoid a lock.

## 4. Multi-tenant isolation is more than namespace ACLs

| Resource | Isolation question |
|---|---|
| Namespace/LBA | Can tenant A address tenant B data? |
| Controller/queues | Can one tenant exhaust slots/admin resources? |
| CPU/NAPI/IRQ | Can one tenant monopolize target CPU time? |
| Memory | Are request buffers, pinned pages and cache bounded/accounted? |
| Network | Are bandwidth, connections and reconnect storms controlled? |
| Backend | Can one tenant consume all IOPS or create noisy-neighbor latency? |
| Secrets | Are credentials scoped, rotated and erased per identity? |
| Lifecycle | Can disconnect leave DMA/backend references alive? |

### Design alternatives
**Shared target + ACLs/quotas:** low overhead and shared backend; requires precise per-controller accounting, fairness and noisy-neighbor validation.

**Separate target instances/resource domains:** stronger operational separation and blast-radius control; higher memory/CPU/connection cost. It does not replace IOMMU isolation for shared DMA hardware.

**Hybrid:** shared hardware with per-tenant controllers, bounded queues, explicit I/O/memory budgets, separate credentials and network policy. Enforce quotas at actual allocation/dispatch points, not only in a management daemon.

## 5. Failure-first investigations

1. **Cross-queue key rotation race:** admin queue replaces controller-wide key while I/O queue AUTH reads it. Enumerate every reader/writer, lock order, publication and error path. Validate concurrent AUTH/reconnect/removal under KASAN, KCSAN and lockdep.
2. **Authenticated host accesses wrong namespace:** audit host NQN match, subsystem ACL, discovery visibility, namespace enablement, configfs links and reconnect. Test allowed and denied identities; verify denied Connect has no I/O path.
3. **TLS ends at proxy, backend segment is cleartext:** map every hop. TLS on one segment does not protect the next. Define end-to-end or hop-by-hop policy and validate with authorized lab capture.
4. **Disconnect while RDMA work references pages:** stop submissions, drain/cancel work requests per transport guarantees, synchronize completions, invalidate registrations, then unpin. Socket/controller close alone does not prove DMA quiescence.
5. **Reconnect bypasses queue quota:** account by durable tenant/controller ownership, not transient socket. Make reserve/release idempotent across partial setup and crash recovery.
6. **Failed AUTH leaves secret:** audit every error label/early return; use version-appropriate secret cleanup and verify compiler-resistant zeroization semantics.

## 6. Observability and validation

Read-only inventory in a disposable lab:

```bash
uname -r
nvme list-subsys
nvme list -v
ls /sys/kernel/config/nvmet 2>/dev/null
grep -E 'nvme|tcp|rdma' /proc/interrupts
```

Validation matrix:
- Correct host + subsystem: success.
- Unknown host NQN or wrong secret: reject.
- Key rotation during concurrent I/O: no UAF/race/stale key.
- Namespace unlink while connected: defined drain/error behavior.
- Reconnect storm: bounded memory, queues and CPU.
- Tenant A attempts tenant B namespace: denied at target.
- Transport loss during write: ambiguous completion handled honestly; no exactly-once promise.
- Failed negotiation/rotation: old and temporary secrets released.

Use KASAN, KCSAN, lockdep, kmemleak, tracepoints, dynamic debug, blktests, syzkaller parser/control-interface coverage, and packet capture only in an authorized isolated network. No sanitizer proves confidentiality or hardware DMA quiescence.

## 7. Runnable lab plan — disposable VMs only

Use two Linux VMs on an isolated virtual network and a disposable file-backed target namespace. Never configure a production block device. Follow [v7.4-rc6 nvmet documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/nvme/nvmet.rst).

1. Configure nvmet TCP subsystem, backend namespace and port.
2. Add a host ACL for the intended host NQN; attempt connection from an unlisted host.
3. Configure authentication only if the installed kernel/target/nvme-cli versions expose compatible support. Never print secrets.
4. Capture lab traffic to verify encryption on **each** segment; CHAP alone is not encryption.
5. Run bounded checksum I/O, disconnect/reconnect and target-side namespace removal.
6. Record resource use, connection count, errors and recovery time.

Example (replace address and NQN with lab values):

```bash
nvme discover -t tcp -a 192.0.2.20 -s 4420
nvme connect -t tcp -a 192.0.2.20 -s 4420 -n nqn.2026-12.example:tenant-a
nvme list-subsys
nvme disconnect -n nqn.2026-12.example:tenant-a
```

Expected: discovery lists advertised subsystems; authorized host connects; unlisted host is denied by target policy; disconnect removes the host controller while target namespace remains configured unless explicitly removed. CLI options and auth support vary by version. These are instructions, not test results.

## 8. Common mistakes
- Calling DH-HMAC-CHAP encryption.
- Treating IP allowlists as host authorization.
- Assuming discovery visibility grants namespace access.
- Using queue-local locks for controller-wide auth state.
- Logging secrets.
- Freeing registered memory on timeout while device work remains outstanding.
- Accounting resources only at Connect, not queue recreation/partial failure.
- Assuming a TLS gateway protects a cleartext backend segment.
- Assuming separate NQNs alone isolate CPU, memory, bandwidth or DMA.

## 9. Exercises

**Beginner:** Draw authentication/authorization/encryption as separate gates; explain CHAP limits; identify host NQN, subsystem NQN, controller and namespace.

**Intermediate:** Build a two-host/two-subsystem allow/deny matrix; trace configfs unlink through request lifetime; identify quota enforcement points.

**Advanced/staff:**
1. Design controller-wide secret rotation with concurrent admin/I/O AUTH, reconnect and teardown. Supply lock graph and unwind table.
2. Threat-model a TLS-terminating proxy with a cleartext target segment.
3. Design noisy-neighbor fairness with queue depth, IOPS, bandwidth, CPU and memory limits; measure p99/p99.9.
4. Prove RDMA pages cannot be unpinned before device work and callbacks are quiescent.
5. Write KUnit state-machine tests and kselftest negative authorization matrix; inject allocation and transport failures.

## 10. Source archaeology and evidence classification

- **Observed source:** inspect v7.4-rc6 configfs, authentication and transport paths; record exact symbols and locks before proposing a patch.
- **Proposed/review:** [Dec 5 cross-queue authentication serialization report](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/) reports a race involving controller-wide DH-HMAC-CHAP key state. It is not assumed merged/released. The report's AI-assisted drafting disclosure applies to that submission only.
- **Engineering interpretation:** shared controller secret state requires cross-queue synchronization and lifetime analysis. Mutex versus immutable refcounted snapshot depends on actual call contexts and lock order.
- **Not claimed:** no proprietary hardware history, independent reproduction of the mailing-list KASAN report, complete local git blame, security certification or hardware test.

## References
- [Linux v7.4-rc6 nvmet](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/target)
- [Linux v7.4-rc6 NVMe host](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/nvme/host)
- [v7.4-rc6 configfs](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/target/configfs.c)
- [v7.4-rc6 nvmet docs](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/nvme/nvmet.rst)
- [Kernel key service docs](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/security/keys/core.rst)
- [Dec 5 auth race proposal](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/)
- [Dec 5 NVMe/TCP timeout lifetime proposal](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/)

**Validation status:** source-pinned lesson and lab plan authored. No kernel build, nvmet setup, nvme-cli connection, CHAP exchange, TLS capture, tenant negative test, KUnit, blktests, fuzzing, RDMA/FC or physical hardware test ran.
