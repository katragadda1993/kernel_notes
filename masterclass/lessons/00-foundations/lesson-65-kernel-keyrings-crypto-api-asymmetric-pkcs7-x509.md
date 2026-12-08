# Lesson 65 — Linux Kernel Keyrings and Cryptographic API Internals

**Track:** Linux Kernel Programming Basics-to-Advanced  
**Level:** Intermediate → advanced → staff  
**Estimated study time:** 120–150 minutes  
**Source baseline:** Linux v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`  
**Previous lesson:** [Lesson 64 — Secure Boot and SoC trust](lesson-64-secure-boot-uefi-tpm-keyrings-soc-secure-boot.md)

> This lesson studies kernel interfaces and their composition. It does not recommend implementing a new cryptographic protocol in a driver. Prefer existing kernel verification and key-retention interfaces; new algorithms and hardware drivers belong in the crypto subsystem with review by its maintainers.

## 1. Learning objectives

By the end, you should be able to:

1. Distinguish the kernel Crypto API (algorithm transforms), the key retention service (keys/keyrings), and format-specific parsers/verifiers (X.509, PKCS#7).
2. Trace a signed artifact from bytes and digest through PKCS#7 parsing, signer selection, asymmetric verification, certificate-chain checks and trust-anchor policy.
3. Explain `crypto_alloc_shash()`, `crypto_alloc_sig()`, `crypto_alloc_akcipher()`, `verify_signature()`, `public_key_verify_signature()`, `keyctl()` and keyring restriction semantics without conflating their contracts.
4. Reason about algorithm selection, module autoloading, FIPS/config policy, hardware acceleration and fallback.
5. Design safe key rotation, revocation, reference lifetime and firmware verification around immutable input bytes.
6. Debug `-ENOPKG`, `-ENOKEY`, `-EKEYREJECTED`, `-EBADMSG`, `-ENOPKG` and allocation failures at the correct layer.

## 2. Why these layers exist: history and motivation

Linux has multiple consumers of cryptographic operations: filesystem integrity, module signing, kexec image verification, encrypted filesystems, networking, device firmware and userspace key management. Duplicating ASN.1 parsing, certificate policy and public-key math in each consumer would create inconsistent trust decisions and a large review surface.

The design separates concerns:

- **Crypto API:** algorithm implementations and transform interfaces (hash, cipher, AEAD, signature, public-key cipher, KPP, RNG).
- **Key retention service:** named kernel objects, permissions, links, keyrings, revocation and reference lifetime.
- **Asymmetric key type:** public-key material and signature-verification operations.
- **Format parsers:** X.509 certificate, PKCS#7/CMS, PKCS#8 and related encodings.
- **Consumer policy:** which keyring, usage, signer, digest, algorithm and revocation state are acceptable.

Documented rationale: the asymmetric-key documentation explicitly notes that key identifiers are format-specific; an X.509 identifier is not interchangeable with a PGP fingerprint. A parser proving an internally consistent PKCS#7 signature is not, by itself, proof that the signer is trusted by a particular consumer.

## 3. Architecture and data flow

```text
Artifact bytes (module / firmware / kexec / IMA record)
        |
        +--> immutable snapshot or protected staging buffer
        |
Signed container (PKCS#7/CMS or consumer-specific format)
        |
ASN.1 / PKCS#7 parser ---- X.509 parser
        |                       |
signed attributes/data digest   certificate public key + metadata
        |                       |
hash transform (shash)          asymmetric key subtype
        |                       |
digest --------------------> signature verification
                                |
                        signer / issuer chain
                                |
                    consumer-selected trust keyring
                                |
                 usage restrictions + blacklist/revocation
                                |
                       consumer policy decision
```

The stages answer different questions:

1. **Parsing:** Is the encoded object structurally valid?
2. **Digest:** Do the signed attributes/content produce the expected digest?
3. **Signature:** Does the signature verify under the selected public key?
4. **Chain:** Can the signer be related to an acceptable issuer under the verifier's rules?
5. **Trust:** Is the resulting signer anchored in the keyring selected by this consumer, and is it not rejected/revoked/blacklisted?
6. **Authorization:** Is this key allowed for this usage (module, firmware, kexec, key linking, etc.)?
7. **Freshness/compatibility:** Is the version current and does the artifact match this SoC/ABI? These are not supplied by signature verification alone.

## 4. Three interfaces that must not be confused

### 4.1 Crypto API transforms

The Crypto API provides algorithm implementations behind typed transform APIs. Common families:

- `crypto_shash`: synchronous hash transform, often appropriate for short bounded data and contexts that cannot sleep only when the chosen implementation and caller contract permit it.
- `crypto_ahash`: asynchronous hash interface; completion may be callback-driven.
- `crypto_sig`: signature algorithms with explicit public/private key setup and sign/verify operations.
- `crypto_akcipher`: asymmetric cipher operations such as encrypt/decrypt (and legacy public-key verification patterns in some paths).
- `crypto_aead`: authenticated encryption with associated data.
- `crypto_rng`: random-number generation.

Do not select an API merely because the algorithm name sounds similar. The transform type, request lifetime, context and completion contract are part of correctness.

### 4.2 Key retention service

The key service stores references to typed key objects and keyrings. Key serials are handles, not cryptographic identities. A keyring link grants reachability subject to permissions and restrictions; it does not copy a private key into the caller.

A key can be:
- instantiated and usable;
- revoked (future use rejected according to type/consumer behavior);
- invalidated/expired;
- linked into one or more keyrings;
- referenced by active users after a userspace process exits.

Do not infer object destruction from a process closing an FD or exiting. Kernel references and keyring links can extend lifetime.

### 4.3 Format-specific verification

X.509 parses certificate fields and public keys. PKCS#7/CMS parses signed content, attributes, signer identifiers and certificates. The caller still selects the trust policy and usage. A valid mathematical signature can be rejected because the key is untrusted, blacklisted, expired under the applicable policy, wrong for the requested usage or unsupported by the configured algorithm set.

## 5. Important call paths and APIs

### 5.1 Hashing

Typical synchronous hash lifecycle:

```c
struct crypto_shash *tfm;
struct shash_desc *desc;
size_t desc_sz;
u8 digest[SHA256_DIGEST_SIZE];

tfm = crypto_alloc_shash("sha256", 0, 0);
if (IS_ERR(tfm))
        return PTR_ERR(tfm);

desc_sz = sizeof(*desc) + crypto_shash_descsize(tfm);
desc = kzalloc(desc_sz, GFP_KERNEL);
if (!desc) {
        crypto_free_shash(tfm);
        return -ENOMEM;
}
desc->tfm = tfm;

ret = crypto_shash_digest(desc, data, data_len, digest);

kfree_sensitive(desc);
crypto_free_shash(tfm);
```

This is illustrative kernel-style pseudocode: production code must include the proper headers, check length conversions, use the right allocation context, and follow the exact target kernel API. Do not allocate with `GFP_KERNEL` in atomic/IRQ context. If the operation may sleep, make that explicit in the call path.

### 5.2 Signature transforms

For a generic signature transform, the relevant API family includes `crypto_alloc_sig()`, `crypto_sig_set_pubkey()`, `crypto_sig_verify()` and `crypto_free_sig()`. The exact signature input/digest contract is algorithm-specific and documented by the transform API. Never hash twice or omit a required domain/encoding transformation.

The asymmetric-key service also exposes higher-level verification:
- `verify_signature(const struct key *, const struct public_key_signature *)`
- `public_key_verify_signature(const struct public_key *, const struct public_key_signature *)`

These are not interchangeable with a raw Crypto API transform call. The key object/type and parsed signature structure carry policy and algorithm metadata.

### 5.3 PKCS#7 verification path

At a high level, a consumer:
1. obtains the signed object bytes;
2. parses the PKCS#7 container;
3. verifies digest/authenticated attributes;
4. identifies a signer certificate;
5. verifies the signature;
6. validates internal chain relationships;
7. matches the signer to a consumer-approved trust anchor and usage.

Pinned implementation sources:
- [PKCS#7 verification, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/pkcs7_verify.c)
- [Public-key verification, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/public_key.c)
- [X.509 parser, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/x509_parser.c)
- [Key type and asymmetric key code, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys)

The PKCS#7 verifier's own documentation says internal consistency is distinct from matching the message to an external trusted key. Treat this as a critical trust-boundary rule.

### 5.4 Keyring operations

Userspace uses the keyctl/add_key interface to create, search, link, restrict, revoke and inspect keys subject to permissions and policy. In-kernel callers use key service APIs and references. Keyring restriction options such as builtin-trusted and builtin-plus-secondary-trusted constrain what may be linked; do not assume every keyring has identical restriction or search semantics.

Inspect:
- [Key retention service documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/keys)
- [Key service implementation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/keys)
- [Asymmetric key documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/asymmetric-keys.rst)
- [Crypto API documentation, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto)

## 6. Hardware acceleration and driver integration

A crypto algorithm can be implemented by generic software, architecture-specific code, a dedicated accelerator or a hardware-backed key service. The Crypto API chooses implementations using algorithm names, priorities, masks, configuration and available drivers.

**Option A — software fallback**
- Portable and simple deployment; often good for small metadata and boot-time verification.
- CPU cycles and cache/memory bandwidth compete with audio, networking and DSP control workloads.
- Timing and throughput vary by CPU and algorithm.

**Option B — hardware crypto engine**
- Can reduce CPU load and keep secret keys inside a hardware boundary.
- Adds queueing, DMA, interrupt, reset, power-management and key-provisioning complexity.
- A hardware driver must not report completion before output/status is coherent and must quiesce the engine before freeing request buffers.

A driver should register the appropriate Crypto API algorithm rather than inventing a private signature interface when the operation fits an existing transform. A hardware key that never leaves a secure datastore may require a separate management UAPI if the generic transform's raw-key setup contract cannot represent a handle to an opaque key. That is an architectural boundary, not a reason to duplicate the entire crypto API.

### SoC/DSP firmware example

1. Firmware loader obtains immutable bytes and a signed manifest.
2. Parser validates lengths, algorithms, signer and signature.
3. Consumer trust policy selects an approved keyring and usage.
4. Verify digest/signature over the exact manifest-defined bytes.
5. Validate chip stepping, firmware ABI, segment ranges, entry point and rollback floor.
6. Keep DSP reset asserted; stage verified bytes in a protected buffer.
7. Establish IOMMU mappings and DMA permissions before releasing reset.
8. Start clocks/regulators, release reset, poll bounded boot status and complete mailbox/RPMsg handshake.
9. Expose audio/compute services only after readiness.

On failure, stop submissions, stop remote execution, mask/synchronize IRQs, drain callbacks/work, stop DMA, revoke IOMMU mappings after quiescence and only then release buffers. Signature success does not authorize skipping any of these steps.

## 7. Concurrency, lifetime and error handling

- **Transform lifetime:** a transform must outlive every request using it. Async requests need callback-owned state until completion/cancellation.
- **Key lifetime:** acquire/release references according to the key service contract. A key serial or pointer cached without a reference is not safe.
- **Revocation race:** revoking a key prevents future use according to the consumer path; it does not retroactively erase data already copied into a request or stop a hardware operation already submitted.
- **DMA lifetime:** accelerator reset/removal must quiesce descriptors and IRQ/work before freeing request memory.
- **Algorithm availability:** `-ENOPKG` can mean required algorithm/provider unavailable; `-ENOENT` may arise from allocation lookup depending on API. Preserve meaningful errors.
- **Bad encoding:** `-EBADMSG`/parse errors differ from a mathematically invalid signature (`-EKEYREJECTED`).
- **Trust failure:** missing key (`-ENOKEY`) differs from untrusted/blacklisted/revoked signer.
- **Resource failure:** `-ENOMEM` is not a signature failure. Do not turn all failures into a generic “bad signature” log.

## 8. Failure-first debugging scenarios

1. **Module rejected despite a mathematically valid signature:** inspect signer certificate, trusted keyring, blacklist, usage restriction, digest algorithm, module-signature format, kernel config and lockdown. Do not stop at OpenSSL verification.
2. **Firmware verification returns -ENOPKG:** inspect CONFIG_CRYPTO, hash/signature algorithm providers, module autoload policy and built-in requirements for early boot.
3. **Accelerator reset while a signature request is pending:** prove request completion/cancellation, DMA stop, IRQ synchronization and transform/request lifetime.
4. **Key rotation intermittently rejects a valid new signer:** inspect keyring links, restriction policy, update ordering, reference lifetime, concurrent verification and rollback.
5. **DSP image verifies but boot fails:** inspect manifest-to-payload binding, chip revision, ABI, segment bounds, cache maintenance, IOMMU, clocks/reset and IPC.
6. **CPU usage spikes after enabling hardware crypto:** profile queue depth, batching, fallback selection, DMA map/unmap cost, interrupt rate and runtime-PM transitions.

## 9. Runnable labs

All labs below are designed for a disposable VM or test host. They are instructions, not executed results.

### Lab A — inspect crypto/key configuration

```bash
uname -r
grep -E 'CONFIG_(CRYPTO|ASYMMETRIC|X509|PKCS7|SYSTEM_TRUSTED_KEYRING|SECONDARY_TRUSTED_KEYRING)' /boot/config-$(uname -r) 2>/dev/null
cat /proc/crypto | head -80
keyctl show 2>/dev/null || true
```

Expected: kernel release, enabled configuration entries where the distro exposes its config, registered crypto algorithms and keyring tree if keyutils/permissions are available. Missing `/proc/config.gz` or `keyctl` is an environment limitation, not proof that the feature is absent.

### Lab B — verify a test signature in userspace

```bash
mkdir -p /tmp/kernel-crypto-lab && cd /tmp/kernel-crypto-lab
printf 'kernel integrity lab\n' > payload.bin
openssl req -x509 -newkey rsa:3072 -keyout test.key -out test.crt \
  -nodes -days 1 -subj '/CN=Disposable Lab/' >/dev/null 2>&1
openssl dgst -sha256 -sign test.key -out payload.sig payload.bin
openssl x509 -in test.crt -pubkey -noout > test.pub
openssl dgst -sha256 -verify test.pub -signature payload.sig payload.bin
printf 'tampered\n' >> payload.bin
openssl dgst -sha256 -verify test.pub -signature payload.sig payload.bin || true
```

Expected: first verification succeeds; after mutation, verification fails. This demonstrates integrity/authenticity mechanics only; it does not exercise kernel keyrings, PKCS#7 or module-signature policy.

### Lab C — inspect a PKCS#7/CMS object

```bash
cd /tmp/kernel-crypto-lab
openssl cms -sign -binary -in payload.bin -signer test.crt -inkey test.key \
  -outform DER -out payload.p7 -nodetach
openssl cms -verify -binary -inform DER -in payload.p7 \
  -CAfile test.crt -out verified.bin
cmp payload.bin verified.bin
```

Expected: OpenSSL reports successful verification for the test certificate and `cmp` is silent on equality. This is userspace format validation, not proof of the kernel's consumer-specific trust policy.

### Lab D — trace the kernel implementation

```bash
git clone --depth 1 --branch v7.4-rc6 https://github.com/torvalds/linux.git linux-v7.4-rc6
cd linux-v7.4-rc6
grep -R "pkcs7_verify\|public_key_verify_signature" -n crypto/asymmetric_keys
grep -R "crypto_alloc_shash\|crypto_alloc_sig" -n crypto/asymmetric_keys
grep -R "request_key\|keyring_search" -n security/keys
```

Expected: call sites in parser/verification and key service code. Use `git log --follow` and `git blame` on the identified functions to investigate rationale; no local archaeology is claimed until these commands are actually run.

## 10. Validation and fault injection

- KUnit: test manifest parsing, length/overflow handling, key-identifier matching, version-floor logic and state-machine unwind.
- kselftest: keyctl restrictions, keyring permission/revocation and module-signature acceptance/rejection on a disposable kernel.
- Fuzz: ASN.1/X.509/PKCS#7 parsers, malformed length nesting, duplicate attributes, chain loops and unsupported algorithms.
- Crypto test vectors: known-answer tests and negative signature/digest cases; do not invent expected output for a provider not installed.
- Concurrency: revoke/replace key during verification, unload crypto provider under active references, reset accelerator with in-flight requests.
- Sanitizers: KASAN/KCSAN/UBSAN/lockdep for lifetime, races and bounds; crypto self-tests for algorithm implementation.
- Performance: compare software/hardware with identical payload, CPU affinity, queue depth, cold/warm cache and power state; record CPU, latency percentiles, throughput and energy if measurable.

## 11. Exercises

**Beginner**
1. Explain the difference between a hash transform, signature transform and asymmetric key object.
2. Why does a valid PKCS#7 signature not automatically imply a trusted signer?
3. Distinguish `-ENOKEY`, `-EKEYREJECTED`, `-EBADMSG` and `-ENOPKG`.

**Intermediate**
4. Draw the PKCS#7 → X.509 → public-key verification → trust-anchor call path.
5. Inspect a kernel config and explain which parsers/algorithms must be built in for early boot verification.
6. Design key rotation that accepts old and new signer during a bounded transition without allowing an unbounded trust window.

**Advanced/staff**
7. Review an accelerator driver's async request teardown under PCIe AER/reset and runtime PM.
8. Prove the bytes verified are exactly the bytes later made DMA-visible to a DSP.
9. Design opaque hardware key support without exposing private material or creating a driver-specific duplicate crypto API.
10. Define a validation matrix for algorithm fallback, key revocation, firmware rollback, parser fuzzing and multi-tenant key access.

## 12. Upstream references (pinned)

- [Crypto API overview, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/architecture.rst)
- [Crypto API user guide, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto)
- [Asymmetric key documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/asymmetric-keys.rst)
- [Signature API documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api-sig.rst)
- [Hash API documentation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/api-digest.rst)
- [PKCS#7 verifier, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/pkcs7_verify.c)
- [Public-key implementation, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/public_key.c)
- [X.509 parser, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/x509_parser.c)
- [Key service docs, v7.4-rc6](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/security/keys)
- [Module signing docs, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/module-signing.rst)
- [Crypto mailing-list KEYCTL_PKEY proposal, 2026-11-25](https://lists.openwall.net/linux-kernel/2026/11/25/2791)

## 13. Knowledge check

You are ready to proceed when you can explain why cryptographic parsing, digest calculation, signature mathematics, certificate-chain validation, trust-anchor lookup, usage authorization and anti-rollback are separate operations—and can trace the exact bytes and references through a hardware-backed firmware verification path.

**Validation status:** Research and lab instructions only. No kernel build, crypto selftest, keyctl experiment, module verification, QEMU, hardware accelerator, firmware load, KUnit, kselftest, fuzzing or physical hardware test was executed in this authoring run.
