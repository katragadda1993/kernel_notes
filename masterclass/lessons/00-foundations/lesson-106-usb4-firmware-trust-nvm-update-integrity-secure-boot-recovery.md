# Lesson 106 — USB4/Thunderbolt Firmware Trust, NVM Update Integrity, Secure Boot and Recovery

**Level:** Advanced → Staff / subsystem engineer  
**Date:** 2026-12-10  
**Source baseline:** Linux v7.4-rc6, tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`, unless otherwise stated.  
**Prerequisites:** Lessons 101–105; NVM, PCIe, DMA, IOMMU, runtime PM, device lifecycle and firmware update concepts.  
**Status:** Source walkthrough and userspace labs. No physical update, firmware authenticity test or power-cut experiment is claimed.

## 1. Learning objectives

By the end, you should be able to:

1. Separate firmware distribution trust, image authenticity, device compatibility, transport integrity and activation success.
2. Trace the Thunderbolt NVM path from fwupd/LVFS through sysfs/NVMEM into the kernel and controller.
3. Explain active/non-active NVM banks, image validation, authentication, power-cycle activation and safe-mode recovery.
4. Identify which checks are performed by Linux and which are performed by controller ROM/firmware or vendor-specific mechanisms.
5. Design a failure-safe update state machine and a recovery plan without assuming that every device implements dual-bank rollback.
6. Diagnose update failures involving runtime PM, topology, retimers, stale version reporting, reset and host-controller disappearance.
7. Build a validation matrix covering image parsing, authorization, interrupted writes, activation and post-update health.

## 2. Why this problem exists

USB4/Thunderbolt routers, host controllers and retimers contain firmware that implements substantial parts of link management, tunneling and protocol behavior. A host driver can expose update mechanisms, but the silicon's boot ROM, flash layout and authentication logic remain device-specific. A successful write is not equivalent to a successful authenticated boot.

The Linux Thunderbolt admin guide recommends fwupd and LVFS for supported updates and explicitly warns that an unsuitable image can leave hardware unusable without special recovery tools. It documents a common sequence: write the non-active NVM area, request authentication, observe the device disappear/reappear, and verify the resulting version and update status. These are documented platform flows, not a universal guarantee of atomic rollback.

**Engineering motivation:** an update is a distributed transaction across userspace, kernel, controller firmware, flash storage, power management and sometimes multiple devices (host router, dock router and retimer). Failure can leave a controller in safe mode or make downstream devices temporarily unavailable.

## 3. Trust model: do not collapse the checks

A robust update needs several independent decisions:

| Layer | Question | Typical owner |
|---|---|---|
| Repository metadata | Is this release metadata authentic and fresh? | fwupd/LVFS trust chain |
| Payload integrity | Does downloaded content match signed metadata? | fwupd / archive verifier |
| Device match | Is this image intended for this model/revision? | fwupd metadata and kernel/vendor checks |
| Image structure | Are offsets, sizes, sections and IDs valid? | Kernel/vendor parser |
| Image authenticity | Does controller accept the image signature? | Controller ROM/bootloader |
| Flash programming | Were bytes transferred to the intended bank? | Kernel transport + controller |
| Activation | Did the controller boot the intended image? | Controller reset/boot path |
| Health | Does the device enumerate and function correctly? | Kernel, firmware, userspace and hardware validation |

A cryptographic hash detects a mismatch; it does not authenticate an image unless the expected hash itself is trusted. A signed LVFS metadata chain authenticates distribution metadata under the configured trust roots, while the device-side authentication mechanism protects the controller's own firmware trust boundary. These are complementary.

**Do not assume:** Linux can independently verify every vendor signature, that every controller has A/B banks, or that a successful sysfs write means the new image is running.

## 4. Architecture and update data flow

```text
OEM release engineering
        |
        v
LVFS metadata + signed firmware cabinet
        |
        v
fwupd: verify metadata, match device, validate payload policy
        |
        v
Thunderbolt plugin / device update state machine
        |
        v
sysfs NVMEM or kernel-mediated NVM operations
        |
        v
Thunderbolt domain lock + runtime-PM reference
        |
        v
NHI / DMA port or USB4 router NVM transport
        |
        v
non-active flash region
        |
        v
controller authentication request
        |
        v
controller reset / power cycle / re-enumeration
        |
        v
read active version + health and functionality checks
```

The transport and activation sequence differs by generation and vendor. Host NVM, downstream router NVM and retimer NVM are separate targets with distinct power and topology constraints.

## 5. Source archaeology: what the pinned source actually does

Pinned Linux v7.4-rc6 sources:

- [Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [NVM implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/nvm.c)
- [Switch implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [Thunderbolt subsystem](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt)
- [NVMEM framework documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/nvmem.rst)
- [Firmware API documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/firmware/firmware-usage-guidelines.rst)
- [Runtime PM documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/power/runtime_pm.rst)

### 5.1 Vendor operations are explicit

In `drivers/thunderbolt/nvm.c`, `struct tb_nvm_vendor_ops` provides vendor-specific callbacks such as `read_version`, optional `validate`, and optional `write_headers`. The vendor table maps supported IDs to operations. A missing mapping disables firmware upgrade for that device.

**Observed code behavior:** the Intel switch validation path reads the FARB/header offset, checks that the digital section lies within the image, requires 4 KiB alignment, checks the section size and (outside safe mode) compares the image device ID with the switch device ID. It then advances the data start past headers. The retimer path performs analogous checks against the retimer device ID.

**Engineering interpretation:** generic transport cannot replace format-aware validation. Vendor-specific layouts and generation differences are why an apparently simpler "write arbitrary blob" interface is unsafe.

### 5.2 Write and authenticate are distinct phases

In `switch.c`, `nvm_validate_and_write()` validates first, writes any required headers, then selects USB4 NVM write or the legacy DMA-port flash write. The `flushed` state is set only after the write call succeeds.

The authentication path is separate. For a root switch, existing paths may need to be disconnected before host NVM authentication; a host controller can disappear quickly, so a timeout can be an expected consequence of successful activation. For a downstream switch, the code polls authentication status and power-cycles after the device reports completion. The exact path is generation-dependent.

**Important:** do not interpret every timeout as failure, or every timeout as success. Interpret it in the context of the specific operation and state machine.

### 5.3 Runtime PM and topology locking

The NVM read callback obtains a runtime-PM reference before touching the switch and uses the Thunderbolt domain lock to serialize topology operations. If it cannot acquire the lock immediately, the code returns a restartable condition rather than blocking in a potentially problematic context. It marks the device busy and releases the PM reference through autosuspend.

This demonstrates that NVM access is not just flash I/O: the device must be powered and the shared topology state must remain coherent.

## 6. Call path and API reasoning

A typical high-level path is:

1. User invokes `fwupdmgr update`.
2. fwupd refreshes trusted metadata, selects a compatible release and asks the plugin to prepare/install.
3. The Thunderbolt plugin stages data using the kernel-exposed NVM interface supported by the device.
4. Kernel NVM code allocates state, selects vendor operations, validates the image and performs transport writes.
5. Authentication is requested through the appropriate switch/NHI operation.
6. Hardware may disappear or reset; userspace waits for re-enumeration and checks status/version.
7. The update framework records success/failure only after its completion criteria.

Relevant Linux mechanisms include:
- NVMEM provider registration and `nvmem_device_write()`-style access patterns where exposed.
- Runtime PM references (`pm_runtime_get_sync()`, `pm_runtime_mark_last_busy()`, `pm_runtime_put_autosuspend()`).
- Mutex serialization around shared Thunderbolt domain operations.
- Vendor validation callbacks and transport-specific write routines.
- Device reset/re-enumeration rather than assuming a live in-place firmware swap.

Do not transplant internal helper names into out-of-tree drivers without checking the target release. The lesson's exact source baseline is v7.4-rc6.

## 7. Firmware update state machine

A production update controller should make the state explicit:

```text
DISCOVERED
   |
METADATA_TRUSTED
   |
DEVICE_MATCHED
   |
IMAGE_PARSED_AND_VALIDATED
   |
TARGET_POWERED_AND_QUIESCED
   |
INACTIVE_BANK_WRITTEN
   |
WRITE_VERIFIED (if hardware supports readback)
   |
AUTHENTICATION_REQUESTED
   |
RESET_OR_REENUMERATION
   |
ACTIVE_VERSION_VERIFIED
   |
FUNCTIONAL_HEALTH_CHECKED
   |
COMMITTED
```

Every transition needs a failure edge. Preserve enough state to distinguish "write did not start", "partial write", "authentication rejected", "activation pending", "device vanished as expected", and "device failed to return".

### Two implementation strategies

**A. Staged inactive-bank update**
- Write the non-active bank, authenticate, then activate.
- Can preserve a previous image if the controller's boot ROM genuinely supports fallback.
- Costs flash capacity and depends on vendor boot policy.
- A/B labels alone do not prove rollback works after arbitrary power loss.

**B. In-place or vendor-specific recovery update**
- May be necessary on devices without a usable inactive bank.
- Can have lower storage requirements but higher bricking risk.
- Requires platform-specific recovery tooling, power guarantees and exact OEM procedure.
- Usually unsuitable as a generic upstream abstraction.

A maintainer should reject a generic "always write bank B then switch" abstraction if hardware generations differ in bank layout, authentication protocol, activation semantics or recovery guarantees.

## 8. Failure-first engineering: difficult cases

### Case 1 — Power loss halfway through write

Questions:
- Is the active bank untouched?
- Is the boot ROM guaranteed to select the old valid bank?
- Can the device enter safe mode and accept recovery?
- Is the flash write page/sector atomic? Do not assume so.
- Is there a hardware brownout/hold-up guarantee?

Validation proposal: on an approved engineering platform, use a vendor-supported fault-injection fixture to interrupt power at controlled write offsets. Never perform arbitrary power-cut testing on a user's production host or dock.

### Case 2 — Authentication request returns timeout

For a host controller, the controller may disappear because the NVM activation causes a reset. A timeout can therefore be part of expected behavior in a particular path. For a downstream router, the driver may poll for authentication status and power-cycle after a response.

Debug by recording the operation, route, generation, return code, authentication status, device disappearance/reappearance and active version. Never globally convert `-ETIMEDOUT` into success.

### Case 3 — Runtime PM races with update

A controller may autosuspend while an update or status poll is in progress if PM references are unbalanced or the update framework's inhibit/hold policy is incorrect. Audit every get/put path, error unwind and asynchronous completion. Check whether the host needs a force-power mechanism.

### Case 4 — Retimer update with no cable

Some platforms expose port `offline` and `rescan` controls to power/enumerate on-board retimers without a connected cable. This is a platform capability, not a universal USB4 API. The documented flow requires waiting after authentication before rescanning.

### Case 5 — Version mismatch after successful update

Do not immediately rewrite firmware. Compare raw kernel NVM version, fwupd's parsed version, version-format metadata, active bank, authentication status and release target. A real fwupd issue documents a version-format parsing mismatch for a Thunderbolt controller; it illustrates why display/version disagreement is not proof of a failed flash.

## 9. Concurrency, lifetime and teardown

- Serialize flash operations per physical NVM target; two writers must never interleave.
- Keep the device/runtime-PM reference until the transport operation has completed or been safely cancelled.
- Do not free the image buffer while asynchronous hardware commands can still consume it.
- A host NVM activation can remove the NHI itself; code after the reset request must tolerate device disappearance.
- Retimer and router objects can be removed/recreated during rescan; never retain stale device pointers across asynchronous boundaries without a lifetime reference.
- Authentication status may need to survive a power cycle; the switch code caches status separately keyed by router identity.
- A failed update must not leave the topology lock held or the port permanently offline.

## 10. SoC integration considerations

For an ARM64 SoC with an integrated USB4/Thunderbolt NHI, the firmware-update contract crosses several ownership boundaries:

- Boot ROM verifies the controller image according to silicon policy.
- Platform firmware configures clocks, reset sequencing, power domains and IOMMU mappings.
- Linux NHI driver manages MMIO, DMA rings, interrupts and runtime PM.
- Thunderbolt core serializes router topology and NVM operations.
- fwupd supplies trusted metadata, compatible payload and user-visible progress.
- Retimer firmware may have an independent update/reset path.

During host NVM update, the NHI DMA engine, IRQs, wake source and interconnect vote may need a carefully ordered transition. A power-domain collapse before the final flash command is complete can corrupt the operation; retaining power indefinitely wastes energy. The correct policy is hardware-specific and must be documented by the platform integration.

For audio/DSP devices behind a dock, a router reset can remove PCIe/USB endpoints and disrupt ALSA streams. User-space must handle device disappearance and re-enumeration; a kernel driver must not assume a firmware update is transparent to clients.

## 11. Observability and validation

Capture, with timestamps:
- fwupd device ID, release ID, payload checksum and metadata signature status (never log private signing keys);
- kernel version, NHI generation, router UUID/route, retimer identity and active NVM version;
- update state transition, write offset/length, return code and authentication status;
- runtime-PM state, power-domain state and reset events;
- hotplug, PCIe enumeration, IOMMU faults and NHI IRQ/error logs;
- post-update link/tunnel enumeration and endpoint health.

### Test strategy

1. **Parser unit tests:** malformed FARB offset, unaligned section, truncated image, oversized section, wrong device ID, integer overflow and unsupported vendor.
2. **State-machine tests:** repeated update request, cancel before write, cancel during write, authentication rejection, expected disappearance, no reappearance, duplicate completion.
3. **Concurrency tests:** simultaneous requests to same router; retimer rescan during update; suspend request during update.
4. **Fault injection:** fail each transport operation, authentication poll, power-cycle request and re-enumeration step.
5. **Hardware validation:** only on vendor-approved fixtures, test each supported hardware revision and recovery path.
6. **Security validation:** tampered payload, wrong model, stale metadata, downgrade attempt, unsigned local blob, and compromised userspace assumptions.

KUnit can exercise kernel parsing/state helpers where practical. fwupd has its own plugin/device tests; kselftest can validate exposed sysfs behavior. KASAN/KCSAN/lockdep help with memory, race and lock defects but cannot prove flash atomicity or boot-ROM rollback.

## 12. Runnable lab A — read-only inventory

This lab does not write firmware:

```bash
uname -r
command -v fwupdmgr && fwupdmgr get-devices
command -v fwupdmgr && fwupdmgr get-updates
sudo find /sys/bus/thunderbolt/devices -maxdepth 3 \
  \( -name nvm_version -o -name nvm_authenticate -o -name security \
     -o -name nvmem \) -print 2>/dev/null
```

Read-only inspection (where attributes exist):

```bash
for d in /sys/bus/thunderbolt/devices/*; do
  [ -d "$d" ] || continue
  echo "== $d =="
  for a in device_name unique_id nvm_version nvm_authenticate authorized; do
    [ -r "$d/$a" ] && printf '%s: ' "$a" && cat "$d/$a"
  done
done
```

Expected behavior: commands list only the devices and attributes exposed by the current kernel/platform. On a machine without Thunderbolt, the directory may be absent or empty. This is not an update test.

## 13. Runnable lab B — userspace update-state model

Create `update_model.c`:

```c
#include <stdio.h>
#include <stdbool.h>

enum state {
    DISCOVERED, VALIDATED, WRITTEN, AUTH_REQUESTED,
    REENUMERATED, VERIFIED, FAILED
};

static const char *names[] = {
    "DISCOVERED", "VALIDATED", "WRITTEN", "AUTH_REQUESTED",
    "REENUMERATED", "VERIFIED", "FAILED"
};

static bool allowed(enum state from, enum state to)
{
    if (to == FAILED)
        return from != VERIFIED && from != FAILED;
    return (from == DISCOVERED && to == VALIDATED) ||
           (from == VALIDATED && to == WRITTEN) ||
           (from == WRITTEN && to == AUTH_REQUESTED) ||
           (from == AUTH_REQUESTED && to == REENUMERATED) ||
           (from == REENUMERATED && to == VERIFIED);
}

int main(void)
{
    enum state s = DISCOVERED;
    const enum state path[] = {
        VALIDATED, WRITTEN, AUTH_REQUESTED, REENUMERATED, VERIFIED
    };

    for (unsigned int i = 0; i < sizeof(path) / sizeof(path[0]); i++) {
        if (!allowed(s, path[i])) {
            puts("invalid transition");
            return 1;
        }
        s = path[i];
        printf("%s\n", names[s]);
    }
    return 0;
}
```

Build and run:

```bash
cc -std=c11 -Wall -Wextra -Werror -O2 update_model.c -o update_model
./update_model
```

Expected output:

```text
VALIDATED
WRITTEN
AUTH_REQUESTED
REENUMERATED
VERIFIED
```

The model is intentionally small. Extend it with partial-write, auth-rejected, timeout-expected-for-host-reset, timeout-unexpected, cancel and recovery states. It does not model flash, cryptography, device reset or real kernel behavior.

## 14. Exercises

### Beginner
1. Explain why a successful firmware download does not prove that the device is running the new image.
2. Identify the difference between payload hash validation and device-side image authentication.
3. Run Lab A and record which attributes are available; do not infer absent hardware capabilities.

### Intermediate
4. Walk through `intel_switch_nvm_validate()` and explain every bounds/alignment/device-ID check.
5. Extend Lab B to reject a transition directly from DISCOVERED to WRITTEN.
6. Create a fault matrix for write failure, authentication rejection and device-not-returned.

### Advanced / Staff
7. Design an update protocol for a host controller whose NHI disappears during activation. Specify what state must be persisted in userspace and what kernel resources must be released.
8. Compare dual-bank rollback with safe-mode recovery. Define evidence needed before claiming either is power-fail safe.
9. Design a test that detects a stale retimer object used after offline/rescan.
10. Review whether a proposed generic firmware-update API can represent vendor-specific validation, activation and recovery without weakening safety.

## 15. Common mistakes

- Treating LVFS metadata signature, payload hash and device-side signature as the same check.
- Assuming every controller has two independently bootable banks.
- Assuming write success means authentication and activation succeeded.
- Treating all timeouts as failures—or all timeouts as expected disappearance.
- Updating a host NHI while its power/PM requirements are not held.
- Using raw `dd` or `write-blob` without the normal device matching and verification path.
- Trusting a version string without confirming version format and active-bank semantics.
- Assuming an external dock update cannot disrupt PCIe storage, USB audio or display tunnels.

## 16. Source archaeology assignment

Use the pinned v7.4-rc6 sources and record:
1. Where vendor operations are selected and why unknown vendors are not updateable.
2. Which exact validation checks happen before flash writes.
3. How root-switch and downstream-switch authentication paths differ.
4. Where runtime PM and the Thunderbolt domain mutex protect reads.
5. Which status survives a router power cycle and why.

Separate (a) observed code, (b) documented rationale and (c) your engineering proposal. For history, use `git log --follow`, `git blame` and the corresponding lore.kernel.org review thread on a local upstream clone. This run inspected the pinned source contents but did not run local git history/blame.

## 17. Upstream trend checkpoint — 2026-12-10 02:16 IST

Compared with the previous checkpoint (2026-12-10 01:16 IST):

1. **Released/stable:** kernel.org lists stable 7.3.8 and LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
2. **Mainline RC:** 7.4-rc6 dated 2026-12-06; no newer RC was listed.
3. **linux-next:** official archive now lists `next-20261209` (2026-12-09), newer than previous `next-20261208`.
4. **Merged mainline:** the latest Linus commit-search result still begins with previously inspected merges `b83b037f...` (nospec), `a881f0a8...` (EROFS), `13de73ab...`, `aa4de596...`, `a81a4d78...`, `41503c80...`, `87ea563a...`, `b744b50f...`, and `cdbff996...`. The GitHub search response did not provide commit subjects or full diffs for all of these; no speculative summaries are made.
5. **Thunderbolt implementation evidence:** the v7.4-rc6 NVM and switch sources described above confirm vendor-specific validation, separate write/authentication phases, host/downstream differences and runtime-PM/topology locking.
6. **Userspace firmware ecosystem:** fwupd documents metadata refresh, device matching, update staging and reboot/live activation. Its current documentation also supports approved-firmware policy in enterprise deployments.
7. **No verified new USB4 NVM merge:** no USB4-specific mainline firmware-update change was verified in this checkpoint. No relevant newly merged subsystem PR or lore review was sufficiently verified to claim one.

### Evidence-backed observations (not feature claims)

- **Trend interpretation 1:** Firmware update is increasingly a system transaction rather than a raw flash write: metadata policy, device matching, kernel transport, activation and post-update health are distinct phases. Evidence: kernel Thunderbolt admin guide and fwupd workflow documentation.
- **Trend interpretation 2:** Enterprise firmware governance is an operational layer above kernel transport; fwupd supports approved-firmware policy. This is userspace policy, not a new kernel ABI.
- **Trend interpretation 3:** NVM implementation remains vendor/generation-aware in the kernel source; the optional validation/header callbacks and separate USB4/legacy transport paths are evidence of hardware variation, not proof of any proprietary design history.

No new USB4 feature or multi-release trend is inferred from a single source observation. The official kernel.org release page and linux-next index are authoritative for the release/snapshot status recorded here.

## 18. References

- [Linux v7.4-rc6 Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst)
- [Linux v7.4-rc6 Thunderbolt NVM implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/nvm.c)
- [Linux v7.4-rc6 Thunderbolt switch implementation](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/switch.c)
- [fwupd project and usage](https://github.com/fwupd/fwupd)
- [fwupd configuration / approved firmware](https://github.com/fwupd/fwupd/blob/main/docs/fwupd.conf.md)
- [LVFS](https://fwupd.org/)
- [Kernel release index](https://www.kernel.org/)
- [Linux mailing lists](https://lore.kernel.org/)

---

**Validation record:** Lab commands and expected output are documented, not executed. No kernel build, C compilation/run, real firmware update, signature attack, interrupted flash, power-cut, safe-mode recovery, KUnit, kselftest or physical hardware validation was performed in this run. The upstream source files were fetched at v7.4-rc6; local git log/blame and complete lore review archaeology remain unverified.
