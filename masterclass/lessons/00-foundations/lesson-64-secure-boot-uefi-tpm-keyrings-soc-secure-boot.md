# Lesson 64 — Secure Boot, UEFI Trust, Kernel Keyrings, TPM Attestation and SoC Secure Boot

**Level:** Advanced / staff engineer  
**Duration:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, Linus commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364)  
**Prerequisites:** Lessons 02, 35, 61–63; firmware loading, keyrings, IMA/EVM and device lifecycle.

> Safety: all key-enrolment, Secure Boot variable, bootloader and TPM-clear operations are potentially boot-breaking or destructive. Labs in this lesson are read-only unless explicitly marked disposable-VM-only. Never enroll keys, change PK/KEK/db/dbx, clear a TPM, or replace a bootloader on a production system as an exercise.

## 1. Learning objectives

You will be able to:
1. Explain UEFI Secure Boot variables PK, KEK, db and dbx, signature verification and authenticated updates.
2. Distinguish firmware Secure Boot, shim/MOK trust, kernel trusted keyrings, module-signature enforcement, kexec verification and measured boot.
3. Trace how a key/certificate becomes trusted by a particular verifier; avoid assuming trust automatically propagates between firmware, shim, kernel and userspace.
4. Explain TPM PCR extension, event logs, quotes, nonce freshness and remote-attestation policy.
5. Compare verified boot with measured boot and identify their different failure modes.
6. Design a SoC trust chain including ROM, bootloader, kernel, rootfs, modules, DSP/remoteproc firmware, rollback protection and recovery.
7. Specify what must happen before untrusted firmware can DMA or access shared memory.
8. Build a validation matrix for key rotation, revocation, recovery, rollback, late TPM availability and compromised userspace.

## 2. Why the chain exists: threat model and history

UEFI Secure Boot standardizes firmware-mediated authorization of EFI images using authenticated variables and signature databases. Linux subsequently added integration paths for bootloaders such as shim, kernel keyrings and module-signature enforcement. TPM measured boot complements verification: components are measured into PCRs and recorded in an event log so a relying party can assess the observed boot state.

These mechanisms solve different threats:
- Secure Boot: reject an EFI image not authorized by firmware policy.
- Shim/MOK: provide a distribution/user key-enrolment path under the platform's shim trust model; it is not a universal bypass of firmware policy.
- Kernel keyrings: hold certificates/keys trusted by particular in-kernel verifiers.
- Module signing: authenticate a module before the kernel accepts it under the configured policy.
- kexec verification: constrain a later kernel image transition; behavior depends on architecture, config and kexec path.
- TPM measured boot: provide evidence of what was measured; a measurement alone does not prevent execution.
- Anti-rollback: reject an authentic but vulnerable older image using a protected version floor or equivalent policy.

**Documented fact:** UEFI variables and signature databases are firmware policy objects. Linux's keyrings are separate kernel objects populated through explicit platform/configuration paths.

**Observed source behavior:** the kernel has distinct EFI, certificate/keyring, module-signature, kexec and TPM/IMA code paths. There is no single generic "secure boot enabled" boolean that proves every later artifact is authenticated.

**Engineering interpretation:** treat every transition as an explicit trust edge with a named verifier, key source, policy, rollback rule and failure action.

## 3. Trust-chain architecture

```text
Immutable SoC ROM / hardware root
       |
       v
Authenticated first-stage bootloader
       |
       +---- UEFI platform: PK / KEK / db / dbx
       |                 |
       |                 v
       |          EFI image authorization
       v
Second stage / shim (where used)
       |
       +---- vendor certificates / MOK policy
       v
Linux kernel + initramfs
       |
       +---- built-in/platform/secondary keyrings
       +---- module signature verification
       +---- kexec image verification (path/config dependent)
       +---- IMA measurement / appraisal
       +---- TPM PCR extension and event log
       v
Root filesystem (dm-verity or other authenticated root digest)
       |
       v
Driver requests firmware
       |
       +---- verify signature + signed manifest
       +---- validate target SoC stepping / ABI / anti-rollback
       +---- reserve and map memory with least privilege
       +---- configure clocks/reset and load while processor held
       +---- release reset / start remote processor
       +---- authenticate/validate boot status and IPC handshake
       v
DSP / accelerator / remote processor services
```

A platform may implement a different chain. Do not infer proprietary ROM behavior from a generic diagram. Obtain the SoC's public boot specification, device-tree bindings, firmware ABI and board documentation.

## 4. UEFI Secure Boot variables and update authority

| Variable | Role (simplified) |
|---|---|
| PK | Platform owner authority; governs transition from setup to user mode and KEK authority |
| KEK | Key Exchange Keys authorized to update signature databases |
| db | Allowed signatures/hashes for EFI images |
| dbx | Forbidden/revoked signatures/hashes |

The exact authenticated-variable formats and update rules are defined by the UEFI specification, not by Linux. Secure Boot policy is not simply "any certificate in db signs every object forever": image type, signature format, revocation, firmware implementation and update authentication matter.

**Threat cases**
- A validly signed but vulnerable bootloader remains in db: authenticity is not freshness.
- A revoked image is still accepted by buggy/old firmware: revocation enforcement is a platform validation issue.
- An attacker obtains authority to update KEK/db: trust policy itself is compromised.
- NVRAM update fails midway: firmware must preserve defined authenticated-variable semantics; recovery must be tested.

Never edit PK/KEK/db/dbx on a production machine for a lab.

## 5. Shim, MOK and kernel keyrings: trust is not transitive by magic

On many distributions, firmware accepts a shim EFI image. Shim validates the next-stage bootloader according to its trust policy and may support Machine Owner Key (MOK) enrollment. The kernel can receive certificates through documented EFI/shim mechanisms and place them into specific keyrings, subject to build options and policy.

Kernel keyring concepts:
- `.builtin_trusted_keys`: built-in trusted certificates.
- `.secondary_trusted_keys`: additional trusted certificates under kernel policy.
- `.platform`: platform-provided certificates on supported configurations.
- `.machine`: machine-owner/platform trust paths on supported configurations.
- `.blacklist`: revoked/forbidden keys or hashes.

Names and relationships are configuration/version dependent. Inspect the target kernel's keyring implementation and `/proc/keys` (permission-limited); do not assume every distro exposes identical contents.

A certificate being present in one keyring does not prove that every verifier searches that keyring. Module signing, kexec, IMA appraisal and firmware verification can use different trust sources and policy.

## 6. Module signing and enforcement

The module-signing pipeline signs the final module artifact after all transformations that would invalidate the signature. The kernel verifies the appended signature during module loading against keys it trusts. Enforcement depends on configuration and Secure Boot integration; distinguish:
- signature absent;
- signature malformed;
- signature valid but key untrusted;
- key revoked/blacklisted;
- signature algorithm unavailable;
- policy permits unsigned modules (taint) versus rejects them.

Inspect the exact target's `CONFIG_MODULE_SIG`, `CONFIG_MODULE_SIG_FORCE`, `CONFIG_SYSTEM_TRUSTED_KEYS`, architecture and distribution policy. Do not infer enforcement from a desktop UI indicator.

Call-path study (v7.4-rc6):
1. Userspace calls `init_module()` or `finit_module()`.
2. Module loader parses ELF and signature trailer.
3. Signature verification consults configured trusted keyrings and blacklist.
4. Only after validation does normal module initialization proceed.

Source: [kernel/module/main.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/module/main.c), [module signing documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/module-signing.rst).

A signature does not establish module ABI compatibility, absence of bugs, or safe interaction with a device.

## 7. kexec and kernel-to-kernel transitions

A running kernel can load another kernel for a subsequent transition. The security question is whether the next image is authenticated under the platform's policy and whether the chosen kexec path preserves the intended trust boundary.

Study `kexec_file_load()`, architecture image loaders and signature checks separately from legacy `kexec_load()`. Availability and restrictions depend on architecture, configuration, lockdown and distribution patches. Do not state that every kexec path is signed merely because Secure Boot is enabled.

Failure-first cases:
- A signed kernel is older and vulnerable: signature alone does not stop rollback.
- The initramfs is not covered by the same verification policy as the kernel.
- A crash-kernel path has different key/configuration requirements.
- A vendor patch changes lockdown or kexec policy: mainline assumptions may not apply.

Source: [kernel/kexec_file.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/kexec_file.c), [lockdown documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/lockdown.rst).

## 8. TPM measured boot and remote attestation

A PCR extension is conceptually:
[
PCR_{new} = H(PCR_{old} parallel digest)
]
This operation is append-like: the prior PCR value is an input, so ordinary software cannot set a PCR to an arbitrary chosen digest. The event log records what was extended and why; a verifier replays the log and checks that it reproduces quoted PCR values.

A remote-attestation verifier should validate:
1. Quote signature against an enrolled/attestation key.
2. Fresh nonce to prevent replay.
3. Selected PCRs and bank/hash algorithm.
4. Event-log replay and consistency with quoted PCRs.
5. Expected boot policy/version and revocation state.
6. Device identity and provisioning context.
7. Policy for unknown events, missing log entries and firmware updates.

IMA can extend measurements at runtime. TPM PCR selection and boot-time event coverage vary by platform. A PCR quote is evidence, not a complete semantic proof that the system is uncompromised.

Sources: [TPM event log documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/ABI/testing/securityfs-tpm), [IMA documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/IMA-templates.rst), [TPM subsystem](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/char/tpm).

## 9. Verified boot versus measured boot

| Property | Verified boot | Measured boot |
|---|---|---|
| Primary action | Accept/reject before execution | Record measurement |
| Enforcement | Yes, when correctly configured | Not by itself |
| Evidence | Verification result/policy | PCRs + event log + quote |
| Failure mode | Boot blocked or recovery path | Boot may continue with unexpected measurement |
| Remote use | Can establish chain policy | Attestation evidence for remote verifier |

A robust platform commonly combines both. The recovery image and recovery boot path must be protected too; otherwise an attacker may bypass the primary chain through recovery.

## 10. SoC / DSP firmware trust: connect cryptography to hardware lifecycle

A signed manifest should bind at least:
- firmware digest and signature algorithm;
- product/SoC family and stepping range;
- firmware ABI and compatible host-driver range;
- load address/segment bounds and entry point;
- required memory regions and alignment;
- version/security epoch for anti-rollback;
- permitted features and dependencies.

Recommended sequence (generic engineering proposal; adapt to documented hardware):
1. Obtain firmware through firmware loader; retain immutable buffer ownership.
2. Verify signature against a narrowly scoped trust source and verify signed manifest fields.
3. Check chip ID/stepping, ABI, version floor, segment bounds and reserved-memory layout.
4. Keep remote processor in reset; configure clocks/regulators and power domain.
5. Configure IOMMU domain and least-privilege mappings before enabling bus mastering.
6. Copy/load segments; synchronize caches where architecture/DMA API requires.
7. Program boot vectors/doorbells according to hardware documentation.
8. Release reset and wait with bounded timeout for boot status.
9. Validate mailbox/RPMsg/SCMI protocol version and service readiness.
10. Publish functionality only after successful handshake.

On failure/reset/remove: block new submissions, request remote stop, mask/synchronize IRQs, stop DMA/bus mastering, revoke IOMMU mappings only after device quiescence, drain callbacks/work, then release firmware memory. A valid signature does not make a rogue or wedged remote processor safe.

### Non-obvious engineering challenges
- **TOCTOU:** do not verify one mutable buffer then load modified bytes. Hold immutable/refcounted data or verify the exact bytes consumed by hardware.
- **DMA visibility:** CPU cache synchronization and IOMMU permissions are separate from signature verification.
- **Rollback state:** version floor must be protected against attacker-controlled storage and power loss during update.
- **Recovery trust:** recovery kernel, initramfs, firmware and update agent must not be weaker than the primary chain.
- **Multi-image consistency:** kernel driver and DSP firmware may be individually signed yet ABI-incompatible. Use a signed compatibility manifest and staged A/B update.
- **Reset during verification/load:** serialize state transitions; cancel workers and prevent stale completion from publishing a previous boot generation.

## 11. Runnable / inspect-only labs

All labs are read-only on the host. Use a disposable VM for any boot-policy experiments.

### Lab A — Inventory Secure Boot and firmware mode

```bash
uname -a
test -d /sys/firmware/efi && echo "UEFI runtime interface present" || echo "No EFI runtime interface"
command -v mokutil >/dev/null && mokutil --sb-state || true
command -v bootctl >/dev/null && bootctl status || true
```

Expected: system/kernel identity; either UEFI interface present or absent; Secure Boot state if mokutil/firmware expose it. A missing utility or permission error is not proof Secure Boot is disabled.

### Lab B — Inspect keyring visibility

```bash
cat /proc/sys/kernel/tainted
keyctl show %:.builtin_trusted_keys 2>&1 || true
keyctl show %:.secondary_trusted_keys 2>&1 || true
keyctl show %:.platform 2>&1 || true
```

Expected: keyring listing, permission denial, or missing keyring depending on config and privileges. Do not dump private material; kernel keyrings contain public trust material but metadata can still be sensitive.

### Lab C — Inspect module signature metadata

```bash
modinfo -F signer <module-name>
modinfo -F sig_key <module-name>
modinfo -F sig_hashalgo <module-name>
```

Expected: signer/key/hash fields when a signed module is available; empty fields do not establish whether the running kernel would accept it.

### Lab D — TPM and measured-boot evidence

```bash
ls -l /dev/tpm* 2>/dev/null || true
find /sys/kernel/security -maxdepth 3 -type f 2>/dev/null | grep -E 'ima|tpm' | head
```

Expected: TPM nodes/securityfs interfaces if enabled and exposed. Absence may mean no device, disabled config, missing mount or permissions.

### Lab E — Disposable VM design exercise

Use OVMF + QEMU + a throwaway variable store and test certificates. Snapshot the VM first. Draw a matrix for accepted/rejected EFI image, signed/unsigned module, revoked key, signed kexec image and altered initramfs. Do not copy host NVRAM or production keys into the VM. This is a plan; no QEMU run is claimed.

## 12. Debugging playbook

| Symptom | Evidence to collect | Likely boundary |
|---|---|---|
| EFI image rejected | firmware status, db/dbx, image signer/hash, revocation | firmware policy |
| Module rejected | kernel log, signer, keyring, blacklist, config | module verifier |
| MOK enrolled but module rejected | shim state, kernel keyring, distro policy, signature algorithm | trust propagation |
| TPM quote does not replay | event log, PCR bank, missing events, firmware version | measurement chain |
| kexec rejected | syscall path, lockdown, image format, config | kernel transition policy |
| DSP signature passes but boot fails | signed manifest, chip ID, ABI, segment map, clocks/reset, IOMMU, boot status | compatibility/hardware lifecycle |
| Old image accepted | version floor, protected counter, recovery/update path | anti-rollback |

Use dynamic debug/audit/kernel logs where available. Avoid logging secrets, private keys or raw proprietary firmware.

## 13. Design trade-offs

**A. One vendor certificate for all artifacts vs scoped trust roots**
- One root simplifies provisioning and rotation but increases blast radius.
- Separate bootloader, module, firmware and update-signing roots improve compartmentalization but complicate key lifecycle and recovery.

**B. Verify entire firmware into a staging buffer vs streaming verification**
- Full staging simplifies TOCTOU control and allows verify-before-execute, at RAM cost.
- Streaming can reduce peak memory but must prevent execution of unverified segments and handle late signature failure safely.
- Hardware that autonomously fetches segments requires a documented staging/hold-reset strategy.

**C. TPM measurement only vs verified + measured boot**
- Measurement provides remote evidence but may allow unexpected code to execute.
- Verification blocks unauthorized images but does not by itself provide a remotely replayable record.
- Combined design gives enforcement and evidence at added provisioning and recovery complexity.

Upstream acceptance favors generic keyring/firmware/security interfaces over embedding board-specific trust policy in a common driver. Hardware-specific manifests and ROM protocols belong in documented firmware/platform contracts.

## 14. Validation strategy

- KUnit: test manifest parsing, version-floor comparisons, segment bounds, state-machine transitions and failure unwinding in isolated helpers.
- kselftest: module-signature rejection/acceptance and keyring policy on a disposable test kernel.
- QEMU/OVMF: test EFI trust database, revocation, bootloader/kernel combinations with throwaway keys.
- Fault injection: signature failure, malformed manifest, TPM unavailable, late TPM init, allocation failure, timeout, firmware crash and power loss during A/B update.
- Concurrency: reset during verification/load, stale boot-generation completion, remove while worker waits for firmware, duplicate boot requests.
- Sanitizers: KASAN/KCSAN/UBSAN/lockdep for driver state/lifetime; cryptographic parser fuzzing for manifest/signature metadata.
- Hardware: verify bus-master disable, IOMMU faults, reset/clock sequencing, mailbox timeout and recovery on each SoC stepping. Never infer these from QEMU.

## 15. Exercises

**Beginner**
1. Draw PK/KEK/db/dbx and explain which authority updates each.
2. Explain why a TPM PCR value cannot be interpreted without its event log.
3. Compare Secure Boot, module signing and IMA appraisal.

**Intermediate**
4. Trace a module from finit_module() to signature verification and keyring lookup.
5. Build a read-only inventory report for EFI state, keyring availability, module signer and TPM interfaces.
6. Design a signed DSP manifest with chip stepping and ABI constraints.

**Advanced / staff**
7. Design anti-rollback across power failure during A/B firmware update.
8. Prove no mutable-buffer TOCTOU between signature verification and DMA-visible firmware loading.
9. Specify trust-root rotation and recovery when an old signing key is compromised.
10. Review a remoteproc reset/remove path for stale IRQ/work/DMA after firmware authentication succeeds but boot handshake times out.

## 16. References (pinned)

- [UEFI specification resources](https://uefi.org/specifications) (platform normative specification; use the deployed firmware's supported revision).
- [Linux v7.4-rc6 module-signing documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/module-signing.rst)
- [EFI stub documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/efi-stub.rst)
- [Kernel key retention service](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/keys)
- [Module loader](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/module/main.c)
- [Kexec file loader](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/kexec_file.c)
- [Lockdown LSM](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/lockdown.rst)
- [TPM subsystem](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/char/tpm)
- [IMA documentation](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security)
- [Remoteproc framework](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/remoteproc)
- [Firmware loader documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/driver-api/firmware/request_firmware.rst)

## 17. Knowledge check

You are ready to proceed when you can explain:
- why Secure Boot, measured boot and module signing are not interchangeable;
- how a certificate becomes trusted by a specific verifier;
- why a valid DSP signature does not imply safe execution;
- how anti-rollback differs from signature verification;
- how to stop remote DMA and stale callbacks after a firmware boot failure;
- what evidence a remote attestation verifier actually needs.

**Validation status:** This lesson is source/documentation research plus reproducible lab instructions. No kernel build, key enrollment, Secure Boot variable change, TPM quote, module load, QEMU/OVMF boot, kexec, firmware load, KUnit, kselftest, fuzzing or physical hardware test was run.
