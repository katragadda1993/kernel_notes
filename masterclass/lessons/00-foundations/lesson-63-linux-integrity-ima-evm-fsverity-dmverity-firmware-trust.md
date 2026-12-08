# Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity and Firmware Trust

**Level:** Advanced / staff engineer  
**Duration:** 110–140 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lesson 62 (LSM architecture), Lesson 35 (security foundations), filesystem/VFS, kernel keyrings, firmware loading and boot chain.

> Labs below are instructions, not claimed results. Do not enable appraisal, alter Secure Boot keys, enroll certificates, or change boot arguments on a production machine. Use a disposable VM/snapshot and a test key hierarchy.

## 1. Learning objectives

By the end, you should be able to:
1. Distinguish measurement, appraisal, metadata protection, per-file Merkle verification, block-device verification and boot-chain verification.
2. Trace IMA hooks through file access/exec/module/firmware paths and explain measurement-list/TPM PCR semantics.
3. Explain EVM's protection of security metadata and why EVM is not a substitute for IMA appraisal.
4. Compare fs-verity and dm-verity, including their trust-anchor problem.
5. Trace module and firmware signature verification to keyrings and explain the difference between artifact authenticity and hardware compatibility.
6. Design a trust chain for a DSP firmware image without confusing signature validity with ABI, silicon revision, DMA isolation or safe boot sequencing.
7. Plan safe policy rollout, recovery, observability and validation.

## 2. Why these mechanisms exist

A cryptographic digest detects content change only when the expected digest is itself trusted. A signature binds a digest to a key, but the verifier must trust the key and policy. A Merkle tree makes partial reads verifiable without hashing an entire large file before first use. A measured-boot log records what was observed; a TPM PCR extends measurements so a remote verifier can assess boot state. These mechanisms solve different problems.

Documented historical motivations:
- IMA provides runtime file measurement and appraisal, with optional TPM-backed measurement extension.
- EVM protects security-relevant filesystem metadata, including attributes used by integrity and MAC policy.
- dm-verity provides block-level integrity for read-only verified partitions.
- fs-verity provides per-file Merkle-tree integrity for immutable files stored on otherwise writable filesystems.
- Kernel module and firmware signature mechanisms establish trust in loadable code/artifacts under configured key policy.

Do not infer a proprietary SoC boot design from these generic mechanisms.

## 3. Trust architecture and data flow

```text
ROM / immutable boot root
        |
        v
Bootloader verification + measured boot (platform dependent)
        |
        v
Kernel image / initramfs trust and keyrings
        |
        +---- dm-verity: authenticated block reads for root partition
        |
        +---- IMA: runtime measurement / appraisal policy
        |       |
        |       +---- EVM: security xattr / metadata integrity
        |       +---- fs-verity digest/signature as a file trust input
        |
        +---- module signature verification
        |
        +---- firmware loader -> firmware signature policy (where configured)
                        |
                        v
              DSP / remote processor boot
                        |
             ABI + chip revision + memory map checks
                        |
             IOMMU / DMA setup + IPC handshake
```

The trust chain is only as strong as its earliest mutable trust anchor, key enrollment path, rollback protection and policy activation. A verified root filesystem does not automatically authenticate a writable firmware staging directory; an IMA measurement does not itself reject content; a signed firmware blob can still be incompatible with the target DSP.

## 4. Mechanism comparison

| Mechanism | Unit / purpose | Typical guarantee | Does not guarantee |
|---|---|---|---|
| IMA measurement | File access events | Records digest/event; can extend TPM PCR | Rejection by itself |
| IMA appraisal | File content/signature policy | Denies selected operations when appraisal fails | Hardware ABI compatibility |
| EVM | Security metadata/xattrs | Detects/blocks tampering of protected metadata | General content verification by itself |
| fs-verity | Individual read-only file | Merkle verification on reads | Trusted root hash/signature policy by itself |
| dm-verity | Block device / read-only image | Verified block reads against root hash | Authentic root hash unless anchored |
| Module signature | Kernel module | Signature/key-policy check at load | Runtime safety or driver correctness |
| Firmware signature | Firmware artifact | Provenance/integrity under configured verifier | Correct target, rollback safety or DMA isolation |
| TPM measured boot | Boot measurements | PCR-bound evidence for attestation | Automatically enforcing a good policy |

### IMA measurement versus appraisal

Measurement records a digest and event in the IMA measurement list; with a TPM, the digest is extended into a PCR. Appraisal evaluates a policy and can enforce a signature/hash decision. A measurement-only rule is not an access-control denial. Remote attestation needs a verifier to validate quote, nonce, PCR selection, event log and expected policy.

### EVM

EVM protects security metadata such as security.ima and security.selinux using a local HMAC or a signature, depending on configuration and deployment. EVM metadata coverage does not include pathname; rename semantics and filesystem support matter. EVM and IMA are complementary: metadata integrity and content appraisal are separate checks.

## 5. fs-verity versus dm-verity

**fs-verity:** userspace enables verity on a supported regular file; filesystem builds/persists a Merkle tree and the file becomes read-only. Reads, including mmap-backed page reads, are verified against the tree. The root digest must be authenticated separately (trusted userspace, IMA appraisal, IPE or built-in signature support).

**dm-verity:** device-mapper verifies blocks against a Merkle tree rooted in a trusted root hash. Commonly used for read-only system partitions. Root hash must be authenticated by an earlier trusted boot stage or another policy.

Why not use one for everything?
- dm-verity protects a whole block image and is natural for immutable root partitions.
- fs-verity protects independently updated files on writable filesystems, avoiding full-image rebuilds.
- A plain digest stored beside the file is not a trust anchor if an attacker can replace both.
- Built-in fs-verity PKCS#7 support has operational and attack-surface trade-offs; the documentation cautions that userspace signature verification or IMA appraisal may be preferable for some deployments.

## 6. Detailed call paths and APIs

### IMA

Relevant source:
- [security/integrity/ima/](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/integrity/ima)
- [IMA policy documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/ABI/testing/ima_policy)
- [IMA admin guide](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/IMA.rst)

Conceptual path:
1. VFS/security hook identifies an operation and file.
2. IMA hook selects relevant measurement/appraisal policy rules.
3. IMA obtains or calculates a digest (cache/integrity state may affect repeated work).
4. Measurement path records template data and extends TPM PCR if configured.
5. Appraisal validates signature/hash and returns an enforcement result where policy requires it.
6. EVM can validate security metadata involved in appraisal.

Exact hook selection depends on policy and operation; do not claim every read hashes every file. Examine the v7.4-rc6 hook call sites and policy rules.

### EVM

Source: [security/integrity/evm/](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/integrity/evm)

EVM verifies integrity of protected security xattrs and selected inode metadata. HMAC keys and trusted public keys have different deployment assumptions. Offline metadata modification can invalidate the protected value; recovery requires a controlled remeasurement/re-signing process, not casually disabling EVM.

### fs-verity

Source:
- [Documentation/filesystems/fsverity.rst](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/filesystems/fsverity.rst)
- [fs/verity/enable.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/verity/enable.c)
- [fs/verity/open.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/verity/open.c)

Userspace uses `FS_IOC_ENABLE_VERITY` to enable protection and `FS_IOC_MEASURE_VERITY` to retrieve the enforced digest. Once enabled, the file is immutable through ordinary writes. The filesystem verifies pages as they are read. The digest is useful only when a trusted policy authenticates it.

### dm-verity

Source/documentation:
- [dm-verity target documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/device-mapper/verity.rst)
- [drivers/md/dm-verity.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/md/dm-verity.c)

Read path: filesystem block request -> device-mapper target -> data block and corresponding hash-tree nodes -> digest verification -> completion or I/O error. Error policy (restart, panic, I/O failure) is a deployment decision with availability consequences.

### Module and firmware trust

- [Module signing documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/module-signing.rst)
- [Firmware API documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/firmware/firmware-usage.rst)
- [Firmware loader source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/base/firmware_loader)
- [Key retention service](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/keys)

Firmware request success is not a universal signature guarantee. The platform/driver must select an authenticated firmware path and validate its own manifest/target compatibility. After verification: validate version and chip revision; allocate/map memory; configure IOMMU permissions; load/boot; establish mailbox/RPMsg/SCMI or device-specific handshake; only then expose services. On failure, stop processor, revoke DMA, synchronize IRQ/work, invalidate mappings and release buffers in a defined order.

## 7. Source archaeology: a real fs-verity/IPE ordering bug

A concrete stable fix is [upstream commit 28d74059fddbd8ae83c7715056b303c402071f6f](https://github.com/torvalds/linux/commit/28d74059fddbd8ae83c7715056b303c402071f6f), backported as [stable commit 5f0436428b871b2cc800228837ea49a44d5169ec](https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux/%2B/5f0436428b871b2cc800228837ea49a44d5169ec).

Observed bug: `FS_IOC_ENABLE_VERITY` informed LSM integrity state before verity enablement had irreversibly completed. Enablement could still fail (for example, insufficient xattr space). Subsequent writes could leave an inode considered by an LSM to have a verified signature even though verity was not successfully enabled.

Fix: move the integrity notification to the appropriate successful enablement path. This is a lifecycle/commit-point bug: policy state must not publish a security property before the underlying filesystem operation commits.

Engineering interpretation: integrity state transitions need transactional semantics. Any hook that publishes “verified” must run only after the object state it describes is committed and must have defined rollback behavior.

Stable backport is evidence this is not merely theoretical. Validate failure injection around enablement, xattr exhaustion, concurrent open/read, IPE evaluation and retry with/without signature.

## 8. Failure-first engineering scenarios

### A. TPM not ready when IMA initializes
If IMA starts before TPM initialization, it may enter a TPM-bypass mode or miss early measurements depending on configuration. The v7.3 integrity pull describes `CONFIG_IMA_INIT_LATE_SYNC` as a trade-off: delay IMA to avoid TPM-bypass mode, accepting possible loss of early measurements. See [maintainer pull discussion](https://lists.openwall.net/linux-kernel/2026/08/19/). Do not treat late init as free: boot measurement coverage changes.

### B. fs-verity enablement fails after an LSM notification
This is the real ordering issue above. Treat the successful filesystem state transition as the commit point. Fault-inject xattr allocation/metadata failures and verify LSM-visible state remains false.

### C. dm-verity root hash changes during resume
IPE's dm-verity root-hash state has had an RCU lifetime fix: [commit 2776e9c](https://kernel.googlesource.com/pub/scm/linux/kernel/git/jack/linux-fs/%2B/2776e9c28513a1c855a94792b292cbcc533418c8). Old root hash could be freed while policy evaluation still dereferenced it. The fix uses RCU because evaluation already runs in an RCU read-side critical section. Verify target-tree inclusion before relying on it.

### D. Signed DSP firmware is authentic but incompatible
Signature validates the artifact against a trust key, not the DSP ISA, ABI, memory window, clock/reset sequence, mailbox protocol or silicon stepping. Require signed manifest fields and driver-side compatibility validation. A rollback to an older but correctly signed vulnerable image must be prevented by monotonic version/rollback policy outside signature verification alone.

### E. IMA appraisal blocks module or firmware loading
Collect exact policy rule, hook, digest/signature result, keyring contents, xattr state, EVM status and audit record. Do not “fix” by disabling appraisal globally. A missing key, malformed signature, unsupported hash algorithm and content mismatch are distinct failures.

### F. Storage corruption under verified root
Distinguish a dm-verity integrity error from transport I/O failure, media error and root-hash trust failure. Determine configured error behavior and ensure recovery partition/bootloader path is independently trusted.

## 9. Concurrency, lifetime and error handling

- IMA digest cache/inode state must remain coherent with file writes, rename, mmap and metadata changes.
- EVM HMAC/signature covers selected metadata; xattr update ordering and filesystem atomicity matter.
- fs-verity enablement has a commit point; do not expose integrity state before successful completion.
- dm-verity hash-tree/root-hash objects need safe lifetime across suspend/resume and target reconfiguration; RCU readers require deferred reclamation.
- TPM commands and key lookup can fail or be unavailable; define whether boot continues, enters degraded mode or fails closed.
- Firmware load/verification failure must not leave a remote processor executing partially loaded memory.
- IMA measurement volume can affect memory, boot time and TPM command throughput. Do not measure every high-rate transient object without a policy reason.
- Integrity denial does not revoke existing FDs, stop an already-running DSP or quiesce DMA. Driver lifecycle remains independent.

## 10. Practical labs

### Lab 1 — Read-only inventory (safe on host)

```bash
uname -a
grep -E 'CONFIG_(IMA|EVM|INTEGRITY|FS_VERITY|DM_VERITY|MODULE_SIG|SYSTEM_TRUSTED_KEYS)' /boot/config-$(uname -r) 2>/dev/null || true
mount | grep -E 'securityfs|debugfs'
ls -la /sys/kernel/security/integrity/ 2>/dev/null
cat /proc/cmdline
```

Expected: configuration lines where the distro exposes its config; securityfs integrity directories only if the relevant subsystem is enabled and mounted. Absence does not prove a feature is unsupported; check the exact kernel config and vendor patches.

### Lab 2 — Inspect IMA state (read-only)

```bash
mountpoint -q /sys/kernel/security || echo "securityfs not mounted"
ls -la /sys/kernel/security/integrity/ima 2>/dev/null
head -n 20 /sys/kernel/security/integrity/ima/policy 2>/dev/null
head -n 5 /sys/kernel/security/integrity/ima/ascii_runtime_measurements 2>/dev/null
```

Expected: policy/measurement files only when IMA and securityfs are enabled. Runtime measurement lines contain PCR index, template digest, template name and fields. Do not interpret an empty list as proof that no integrity checks occurred; policy and boot phase matter.

### Lab 3 — fs-verity in disposable VM

Prerequisites: snapshot-backed VM, supported ext4/f2fs/btrfs filesystem, fsverity-utils and CONFIG_FS_VERITY. Use a throwaway file.

```bash
mkdir -p /tmp/fsverity-lab
printf 'integrity lab payload\n' > /tmp/fsverity-lab/payload
fsverity enable /tmp/fsverity-lab/payload
fsverity measure /tmp/fsverity-lab/payload
```

Expected: enable reports success and measure prints a digest if filesystem/kernel/tool support is present. After enablement, ordinary writes should fail. This demonstrates integrity, not authenticity, unless a trusted signature/policy authenticates the digest. Do not test tampering on production data.

### Lab 4 — dm-verity design exercise (no root-device changes)

Generate a small read-only image and hash tree in a disposable file/VM using `veritysetup format`; record data device, hash device, root hash, salt, hash algorithm and block sizes. Do not attach it as a real root device on your host. Verify with `veritysetup verify` and deliberately corrupt a copy to observe verification failure. Tool syntax varies; consult installed `veritysetup --help`.

### Lab 5 — module signature inventory

```bash
grep -E 'CONFIG_MODULE_SIG|CONFIG_MODULE_SIG_FORCE|CONFIG_SYSTEM_TRUSTED_KEYS' /boot/config-$(uname -r) 2>/dev/null
modinfo -F signer <known_module>
mokutil --sb-state 2>/dev/null || true
keyctl list %:.platform 2>/dev/null || true
```

Expected: signer may be empty for unsigned modules or unavailable metadata; Secure Boot tooling/keyrings are platform-dependent. Do not load unsigned modules or change enrolled keys as part of this lab.

## 11. Debugging and observability checklist

For an integrity denial, capture:
- operation (exec, mmap, module, firmware, file read/write) and exact errno;
- IMA policy rule and audit message;
- measured digest/template and PCR selection;
- signature format, key identifier, keyring and revocation state;
- EVM xattr status and filesystem support;
- fs-verity enabled state and measured digest;
- dm-verity root hash source and boot-chain authentication;
- Secure Boot state, kernel config, distribution backports and init ordering.

For firmware, additionally record requested firmware name, resolved path, digest/signature result, manifest version, target chip/stepping, memory layout, IOMMU mappings, boot status and IPC handshake. Never log private key material or sensitive firmware contents.

## 12. Exercises

**Beginner**
1. Explain why a measurement list is not an enforcement policy.
2. Compare IMA and EVM responsibilities.
3. Explain why fs-verity does not authenticate its root digest on its own.

**Intermediate**
4. Write an IMA policy for a narrowly scoped module/firmware appraisal use case in a disposable VM; state expected hook and audit evidence.
5. Compare fs-verity and dm-verity for an independently updated DSP model versus immutable root filesystem.
6. Trace the successful fs-verity enablement commit point and identify where IPE is informed.

**Advanced / staff**
7. Design measured/verified boot from ROM through bootloader, kernel, initramfs, rootfs and DSP firmware; enumerate every trust anchor and rollback boundary.
8. Review suspend/resume where dm-verity target state and IPE root hash are updated while readers evaluate policy. Propose lock/RCU lifetime and fault-injection tests.
9. Design an atomic firmware update: verify signature, enforce monotonic version, validate chip/ABI, stage memory, boot new image, handshake, switch service generation and recover safely.
10. Compare IMA appraisal, fs-verity signatures and userspace verification for a multi-tenant model store. Include attack surface, policy flexibility, read latency and key rotation.

## 13. Validation plan (not executed)

- Run IMA/EVM, fs-verity, dm-verity, module-signing and IPE selftests on disposable kernels.
- Use xfstests for supported filesystem fs-verity paths.
- Fault-inject xattr allocation and fs-verity enablement failures; verify LSM state only publishes after commit.
- Stress concurrent reads/mmap, policy evaluation, dm-verity resume/root-hash update and RCU reclamation under KASAN/KCSAN/lockdep.
- Test TPM absent/late/failing, key revoked/missing, signature malformed, digest mismatch and policy parser errors.
- Test firmware wrong revision, rollback image, truncated image, signature failure, IOMMU mapping failure, remoteproc crash and IPC timeout.
- Measure boot latency, IMA digest CPU cost, TPM command rate, page-in verification overhead and dm-verity read amplification.
- Verify recovery path independently; never assume integrity failure automatically provides a usable fallback.

## 14. Upstream checkpoint — 2026-12-08 07:18 IST

### Release status
Kernel.org currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06), and linux-next **next-20261207**. 5.15.227 and 5.10.276 are marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Linus HEAD remains v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364; no new integrity-specific Linus merge after the 06:18 checkpoint was independently verified.

### Selected briefing

1. **Released/stable — fs-verity notification ordering fix.** Upstream commit [28d74059](https://github.com/torvalds/linux/commit/28d74059fddbd8ae83c7715056b303c402071f6f), backported as [5f043642](https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux/%2B/5f0436428b871b2cc800228837ea49a44d5169ec). Old path notified LSM integrity state before fs-verity enablement had irrevocably succeeded; enablement could still fail (e.g. xattr space), leaving stale “verified” state. New path publishes integrity notification only from successful completion paths. Impact: fs/verity enable -> security_inode_setintegrity -> IPE evaluation. Backport relevance: stable fix; check vendor kernels. Risk: failure/retry ordering. Validate xattr failure injection, retry, IPE checks and concurrent reads.
2. **Released/stable — IPE dm-verity root-hash RCU fix.** [Commit 2776e9c](https://kernel.googlesource.com/pub/scm/linux/kernel/git/jack/linux-fs/%2B/2776e9c28513a1c855a94792b292cbcc533418c8). Old root hash could be freed during dm-verity ->preresume while policy evaluation still dereferenced it; new code uses RCU because evaluation already runs in an RCU read-side section. Verify exact stable/mainline inclusion before depending on it. Risk: resume/reconfigure races; validate concurrent policy evaluation and target resume under KASAN/KCSAN/lockdep.
3. **Merged mainline historical context — IMA/EVM ML-DSA signatures.** Mimi Zohar's [v7.2 integrity pull](https://lists.openwall.net/linux-kernel/2026/06/18/1150) documents ML-DSA support limited to sigv3 signatures for IMA/EVM. This is already historical merged functionality, not a new v7.4-rc6 delta. Check exact config, signature version, keyring and distribution support before deployment.
4. **Merged mainline historical context — TPM init ordering and IMA policy measurement.** [v7.3 integrity pull](https://www.mail-archive.com/linux-kernel%40vger.kernel.org/msg2650983.html) describes CONFIG_IMA_INIT_LATE_SYNC to avoid TPM-bypass mode when TPM initialization is delayed, at the cost of potentially missing early measurements; it also describes measuring raw policy rules as well as the complete policy.
5. **Documentation baseline — fs-verity trust-anchor choices.** Current docs distinguish integrity from authenticity and describe IMA appraisal, IPE, trusted userspace and built-in signature options. Built-in PKCS#7 support has limitations and expands kernel parsing attack surface; this is a design warning, not a new patch. https://www.kernel.org/doc/html/next/filesystems/fsverity.html

### Evidence-backed trend observations
- Integrity properties must be published only after the underlying filesystem/device state commits (fs-verity/IPE ordering fix).
- Root-hash and integrity-object lifetime across resume/reconfiguration needs RCU/refcount discipline (IPE dm-verity fix).
- IMA/EVM signature formats and TPM ordering are evolving to support stronger crypto and reliable early measurement, but configuration and boot-time trade-offs remain explicit.

No single commit is presented as a broad trend. No new AI-assisted kernel engineering trend was evidenced in this checkpoint.

### Source archaeology and validation limits
- The fs-verity fix explicitly documents the failed-enable/xattr-space scenario and moves the LSM notification out of signature verification into successful enablement paths.
- The IPE RCU fix states policy evaluation already runs under rcu_read_lock(), making RCU deferred reclamation a natural fit.
- The v7.3/v7.2 integrity pull messages provide maintainer rationale for TPM init ordering, raw policy measurement and ML-DSA sigv3.
- No local upstream clone/git blame, kernel build, IMA/EVM appraisal, fs-verity/dm-verity experiment, TPM attestation, module/firmware load, KUnit, kselftest, fuzzing or physical hardware validation ran.

## 15. References

- [IMA admin guide, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/IMA.rst)
- [EVM admin guide](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/EVM.rst)
- [fs-verity documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/filesystems/fsverity.rst)
- [dm-verity documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/device-mapper/verity.rst)
- [Module signing](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/module-signing.rst)
- [Firmware API](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/firmware/firmware-usage.rst)
- [IMA/EVM ML-DSA pull](https://lists.openwall.net/linux-kernel/2026/06/18/1150)
- [IMA TPM ordering/policy measurement pull](https://www.mail-archive.com/linux-kernel%40vger.kernel.org/msg2650983.html)
- [fs-verity/IPE ordering fix](https://github.com/torvalds/linux/commit/28d74059fddbd8ae83c7715056b303c402071f6f)
- [IPE dm-verity RCU fix](https://kernel.googlesource.com/pub/scm/linux/kernel/git/jack/linux-fs/%2B/2776e9c28513a1c855a94792b292cbcc533418c8)

## 16. Knowledge check

1. Why is a measurement not equivalent to appraisal?
2. What metadata does EVM protect, and what does it not protect?
3. Why does fs-verity need an authenticated root digest?
4. When is dm-verity preferable to fs-verity?
5. Why did the fs-verity/IPE ordering bug permit stale integrity state?
6. Why is RCU suitable for the IPE dm-verity root hash reader path?
7. What does a TPM PCR extend, and why is the event log needed?
8. Why does a valid firmware signature not establish DSP compatibility?
9. Which exact steps must happen after firmware verification but before exposing DSP services?
10. What are the risks of delaying IMA initialization to wait for TPM?

**Completion criteria:** draw a boot-to-DSP trust chain; distinguish all integrity mechanisms; trace the fs-verity success commit point; explain the IPE RCU fix; run read-only inventory and disposable-VM labs; produce an integrity-failure recovery matrix.

**Next:** Lesson 64 — Secure Boot, UEFI trust, shim/MOK, kernel keyrings, module signing, kexec verification, measured boot, TPM attestation and end-to-end SoC secure boot.
