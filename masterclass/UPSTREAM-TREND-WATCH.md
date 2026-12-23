# Upstream Merge and Kernel Trend Watch

This is the living engineering intelligence stream for the masterclass. Its purpose is to teach how the kernel is changing and what those changes mean to driver and SoC engineers.

## Sources to inspect on every run
1. [kernel.org releases and mainline status](https://www.kernel.org/)
2. [Mainline Git history](https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/)
3. [linux-next integration tree](https://git.kernel.org/pub/scm/linux/kernel/git/next/linux-next.git/)
4. [Kernel development process](https://docs.kernel.org/process/2.Process.html)
5. [Kernel mailing-list archive](https://lore.kernel.org/)
6. Subsystem trees and pull requests for the topics relevant to the current lesson.
7. [Kernel Planet](https://planet.kernel.org/) and LWN for context, not as substitutes for source evidence.

## Classify every finding
- **Merged mainline:** accepted into Linus's tree; include commit/tag and diff.
- **linux-next:** integrated for testing but not yet merged into mainline.
- **Proposed/review:** posted to mailing lists or subsystem trees; may change or be rejected.
- **Released/stable:** identify the first released kernel containing it and any backport status.
- **Trend interpretation:** a pattern inferred from multiple changes or discussions; label it as analysis, not fact.

Never describe linux-next or a patch series as a released feature. Record the date checked and exact revision.

## Per-run workflow
1. Inspect repository progress and avoid repeating completed lessons.
2. Check current mainline release/RC, latest stable/LTS releases and linux-next snapshot.
3. Review new merge commits and subsystem pull requests since the previous recorded checkpoint.
4. Filter for high-value changes: new APIs, changed driver frameworks, architecture, memory, scheduler, DMA/IOMMU, PCI, audio, firmware/IPC, power, networking, storage, security, Rust, BPF and testing.
5. Select the most educational changes; do not produce a noisy commit dump.
6. For each selected change, explain the old behavior, new behavior, motivation with evidence, call path/source diff, hardware implications, compatibility/backport risks and validation.
7. Create a concise trend briefing and, when substantial, a full lesson with a runnable lab.
8. Add at least 10 non-duplicate interview questions to the bank for every full lesson.
9. Update a dated checkpoint so the next run can compare new activity against it.

## Trend dashboard categories
- Core architecture, scheduler and memory management
- Rust for Linux and safe driver abstractions
- eBPF, BTF, tracing and sched_ext
- DMA, IOMMU, PCIe and device assignment
- Firmware, remoteproc, RPMsg, mailbox and SCMI
- Audio, media, DSP and accelerator drivers
- Networking, XDP and high-throughput I/O
- Storage, filesystems and NVMe
- Power, thermal and energy-aware scheduling
- Security, hardening and vulnerability response
- Kernel testing, CI, regression and AI-assisted engineering workflows

## Initial trend baseline — checked 2026-11-28
The live kernel release index reported mainline 7.4-rc4, stable 7.3.6 and linux-next snapshot next-20261127. Treat this as a dated snapshot, not a permanent version statement.

Early signals worth following:
- **sched_ext/BPF scheduling:** continued work on composable BPF schedulers, CPU grants, nested scheduling and hardware/topology-aware placement.
- **Rust for Linux:** growth of driver-facing abstractions, including PCI-related and synchronization/DMA-adjacent support; track actual merged scope rather than assuming broad driver conversion.
- **Memory and virtualization:** working-set tracking, memory-attribute monitoring and huge-page handover work are examples of changes that affect VM and memory-management behavior.
- **Networking scalability:** ongoing work to reduce global lock dependencies, improve per-network-namespace behavior, batching and queue utilization.
- **AI-assisted kernel development:** recent discussion suggests generated fixes are entering review and merge workflows, but acceptance still depends on normal evidence, testing, review and maintainer standards.

This baseline is a starting hypothesis for future comparison. Each item must be revalidated against mainline commits and subsystem sources before being taught as current.

## How to decide what is a real trend
A single commit is a change, not necessarily a trend. Prefer evidence across multiple releases, subsystem pull requests, conference discussions or maintainer statements. Explain who benefits, which workloads/hardware are affected, and what an engineer should learn next.

## Required output
- Date and kernel revisions checked
- 3–8 meaningful upstream changes, with links
- 2–5 trend observations, each with evidence and confidence
- Driver/SoC engineering impact
- One recommended deep-dive lesson or lab
- Interview questions added (count and link)
- Gaps and unverified items


## Checkpoint 2026-11-28 — post-v7.4-rc4 mainline review

### Release and tree status

- The kernel.org release index lists mainline **7.4-rc4** (2026-11-22) and stable **7.3.6** (2026-11-23).
- The same index lists longterm **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275** (all shown with 2026-11-23 release dates).
- The latest linux-next snapshot is **next-20261127**, published 2026-11-27; Gitiles identifies checkpoint commit **e5aad2bdbbee783611d32599f89cea3f12f9593d**. This matches the previous checkpoint; no newer 2026-11-28 linux-next snapshot was observed.
- Linus's mainline **master** branch has accepted several pull requests labelled for 7.4-rc5. The release tag visible in the kernel.org index remains 7.4-rc4. Treat the merged master-branch commits below as mainline-merged but not yet part of a tagged 7.4-rc5 release.

### Selected mainline changes

1. **Core MM: folio locks, TLB ordering and device-memory migration**  
   Classification: merged mainline, post-v7.4-rc4.  
   Merge: [1f1b6ca3145a1179d88b0033a871e4e187da0d4e](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e), 2026-11-27.  
   The pull request describes folio-lock deadlocks during split/migration, stale TLB entries with delayed rmap handling, MADV_FREE data-loss/stale-swap cases and device-memory migration lifetime bugs including anon-rmap use-after-free. The maintainer says the fixes had several days in linux-next after review.  
   Engineering impact: accelerator/device-memory migration, page-table/TLB correctness and memory lifetime need to be considered together. A driver that pins or migrates device-backed pages must respect the MM contract; a DMA mapping is not a substitute for page lifetime or CPU TLB synchronization.

2. **arm64: page-table barriers and break-before-make**  
   Classification: merged mainline, post-v7.4-rc4.  
   Merge: [822ba3a89c7896b26e4beb70e2ebffb881924dfe](https://github.com/torvalds/linux/commit/822ba3a89c7896b26e4beb70e2ebffb881924dfe), 2026-11-27.  
   The pull includes missing barriers and break-before-make fixes for fixmap and early ID-map updates, ISBs after mapping the FDT and remapping a KPTI page-table slot, plus late module PLT/ADRP veneer writes routed through text-poke because the module PLT section is read-only at that point.  
   Engineering impact: page-table writes, TLB visibility and instruction-stream synchronization are distinct ordering requirements. Never assume a page-table store alone makes a new translation or executable patch immediately safe on every CPU.

3. **tg3: a coherent DMA mask becomes best-effort on affected hardware**  
   Classification: merged mainline, post-v7.4-rc4; not yet a tagged release.  
   Fix: [686b8dbcedf8773dc505f9f315a0551c0bca70a3](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/686b8dbcedf8773dc505f9f315a0551c0bca70a3), included by [net-7.4-rc5 merge 9437ee8b6cf607e883b36e44bd755968daaebd48](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/9437ee8b6cf607e883b36e44bd755968daaebd48).  
   A 31-bit coherent mask used as a BCM57766 workaround could be rejected on a direct-DMA system with memory above 2 GiB and no CONFIG_ZONE_DMA. Making that rejection fatal prevented the device from probing. The fix treats the narrow mask as best-effort, warns and falls back to the previous mask if unsupported, and warns when a status block lands at the documented problematic address pattern. The [patch discussion](https://lists.openwall.net/netdev/2026/11/08/62) explains the platform conditions.  
   Engineering impact: DMA mask negotiation is a platform capability contract, not merely a number copied from a datasheet. Test coherent and streaming masks, direct DMA and IOMMU modes, physical-memory ranges and the hardware erratum behavior separately. The fallback preserves probe availability but does not magically preserve the erratum workaround on platforms that reject the mask.

4. **dpaa2-eth: a cleanup warning exposed a real AF_XDP ownership bug**  
   Classification: merged mainline.  
   Commit: [25faec9ce61c01fb45abf812a222c5b43c3cd5c5](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/25faec9ce61c01fb45abf812a222c5b43c3cd5c5), 2026-11-25.  
   Linus explains that an objtool stack-state warning led to simplifying shared cleanup. That made a separate bug visible: a loop freeing buffers that had not been mapped incremented the same variable used to count successfully mapped buffers. The later path therefore treated freed/unmapped buffers as mapped and released them to hardware. The commit explicitly says objtool did not prove the bug; code cleanup exposed it.  
   Engineering impact: keep ownership counters separate from cleanup-loop indices. Model descriptor/buffer state transitions explicitly: allocated → mapped → device-owned → completed → unmapped/freed. Error unwind must release only resources actually acquired.

5. **USB/Thunderbolt: lifecycle, bounds and error-path fixes**  
   Classification: merged mainline, post-v7.4-rc4.  
   Merge: [7641bffc3721f0d1650e52935369ec7f7bf84126](https://github.com/torvalds/linux/commit/7641bffc3721f0d1650e52935369ec7f7bf84126), 2026-11-27; 91 commits.  
   The merge message lists gadget, DWC2/DWC3, Type-C, USBIP, USB storage and Thunderbolt fixes. Examples in the merge include a dangling xHCI pointer on initialization failure, use of a destroyed mutex during gadget exit, a free of static platform data on remove, and endpoint bounds checking. The maintainer notes that some fixes came from syzbot or LLM-found reports with reproducers and had spent a week in linux-next.  
   Engineering impact: probe/remove lifetime, endpoint bounds, timeout handling and reproducible fuzzing reports remain high-value driver work. The merge does not mean every LLM-generated patch is trusted; the reproducer, review and integration testing are the evidence.

6. **sched_ext: scheduler state transitions and BPF JIT capability checks**  
   Classification: merged mainline.  
   Merge: [f441d24349a3fb7f0b0f8f76f05686e448fd0b10](https://github.com/torvalds/linux/commit/f441d24349a3fb7f0b0f8f76f05686e448fd0b10), 2026-11-25.  
   The merge fixes races while enabling/disabling sched_ext, an RT starvation path during fallback to fair scheduling, BPF schedulers requiring private stacks on JITs that cannot provide them, and kfunc calls from callbacks where task movement is unsafe. It adds sched_ext selftests.  
   Engineering impact: BPF programmability does not remove scheduler concurrency invariants. Feature support must be checked against architecture/JIT capabilities, and enable/disable must be a carefully ordered state transition.

7. **Tracing and ext4 validation**  
   Classification: merged mainline.  
   Tracing merge: [2bad4ba5bd4ed7075c7e874cd30c52e07a74c8cc](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/2bad4ba5bd4ed7075c7e874cd30c52e07a74c8cc), 2026-11-25. It prevents KASAN from incorrectly checking certain stack reads and zeroes faulted probe dereference fields instead of leaving stale ring-buffer data.  
   The earlier ext4 pull [4dce97c6c265544342e716e62fd24bbb232590c5](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/4dce97c6c265544342e716e62fd24bbb232590c5), 2026-11-24, added KUnit tests; its maintainer explicitly said those tests make it safer to validate AI-generated patches. Ext4 post-merge fixes: [df99e82b36ff3c243ec3a06afc0ccaa4866a5a41](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux.git/+/df99e82b36ff3c243ec3a06afc0ccaa4866a5a41), 2026-11-26. The merge fixes KUnit registration/test failures and a fast-commit/inline-data test failure after a prior ext4 pull.  
   Engineering impact: observability tools must be safe around faults and instrumentation, and test suites themselves need regression coverage after subsystem merges.

### Trend observations and confidence

- **Driver lifecycle and resource ownership — high confidence as a recurring engineering theme.** tg3 DMA-mask negotiation, dpaa2 AF_XDP ownership and USB remove/init failure fixes all reinforce explicit resource state, platform capability checks and unwind correctness.
- **MM/TLB and device-memory lifetime — high confidence as a current correctness hotspot.** The rc5 MM pull contains multiple fixes in folio migration/splitting, stale TLB handling and device-memory migration. This is especially relevant to accelerators and IOMMU/DMA integration.
- **AI-assisted bug discovery and validation — medium confidence, emerging practice.** USB maintainers explicitly cite LLM-found reports with reproducers; ext4 adds KUnit coverage to validate AI-generated patches. This is evidence of AI entering the engineering workflow, not evidence that unreviewed generated patches are acceptable.
- **BPF/sched_ext portability and lifecycle — medium confidence, active feature-hardening.** Recent fixes show architecture-specific JIT capabilities and concurrent enable/disable state are practical constraints for programmable scheduling.
- **arm64 translation and instruction ordering — medium confidence, current fix cluster.** The recent pull groups several barrier, break-before-make and text-poke fixes. Track the exact architecture contracts rather than generalizing one pull into a permanent trend.

### What changed versus the prior checkpoint

- linux-next remains at next-20261127, so there is no new integration snapshot to compare yet.
- The previous checkpoint recorded v7.4-rc4 as the latest release tag. This checkpoint adds the mainline master-branch 7.4-rc5 subsystem pulls now visible on Nov25–27, while retaining the distinction that the published release tag is still v7.4-rc4.
- The next run should compare against commit e5aad2bdbbee783611d32599f89cea3f12f9593d for linux-next and the latest recorded mainline commit links above. Do not re-report these as new unless later commits change the status or implementation.


## Checkpoint 2026-11-28 04:14 IST — Lesson 02 run

### Release and tree status

- The current kernel.org search index still reports mainline **7.4-rc4** and stable **7.3.6**. It lists longterm releases including **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**. See [kernel.org](https://www.kernel.org/).
- The current [kernel.org release index](https://www.kernel.org/) lists **next-20261127**, dated 2026-11-27, agreeing with the previous checkpoint. The direct Gitiles browse endpoint returned a cached next-20261120 page and its next-20261127 browse link returned HTTP 403; use the kernel.org index as the authoritative tag/date for this checkpoint. The exact tag commit hash was not retrievable in this run.
- The current mainline repository index still lists [9437ee8b6cf607e883b36e44bd755968daaebd48](https://github.com/torvalds/linux/commit/9437ee8b6cf607e883b36e44bd755968daaebd48) as the master branch head, the net-7.4-rc5 pull from 2026-11-26. This was already recorded in the previous checkpoint. The published release index still says 7.4-rc4; merged mainline work is not automatically a released 7.4-rc5.

### Material delta

No new mainline merge after the previous checkpoint's latest confirmed mainline set was established in this run. The previously recorded core-MM, arm64, networking, USB, tracing, ext4, sched_ext and DMA/driver changes remain relevant. Do not relabel them as newly merged.

### Supplemental mainline change now highlighted

**Trusted keys and TEE session lifetime**  
Classification: merged mainline during the 7.4-rc5 development cycle; already in the history leading into the previous checkpoint, not a new delta for this run.  
Commit: [5888d706750d0e5dce374c01d2c656bbfe2045be](https://github.com/torvalds/linux/commit/5888d706750d0e5dce374c01d2c656bbfe2045be), 2026-11-27.  
The pull fixes trusted-key backend static-call initialization before backend init, synchronizes TEE session lifetime against device removal, disables sysfs bind/unbind for the affected TEE device path, propagates CAAM option parse errors, adds user-buffer bounds checks in public-key keyctl operations and uses kfree_sensitive() for temporary sensitive buffers.  
Driver/SoC impact: firmware-backed sessions are resources with a lifetime that must be serialized against device unbind/remove. This is directly relevant to TEE, secure key storage, mailbox-backed firmware services and any driver exposing a session through sysfs. It reinforces the already observed lifecycle trend alongside USB remove-path and DMA ownership fixes.

### Lesson connection: early boot ordering and arm64 translation

The previously recorded [arm64 fixes merge 822ba3a89c7896b26e4beb70e2ebffb881924dfe](https://github.com/torvalds/linux/commit/822ba3a89c7896b26e4beb70e2ebffb881924dfe) includes an ISB after mapping the FDT in the initial identity map, break-before-make handling for fixmap entries and barrier changes. This is a concrete example of why boot-time page-table visibility, TLB maintenance and instruction synchronization must be reasoned about separately. It is merged mainline work in the 7.4-rc5 development cycle, not a claim that a 7.4-rc5 release tag exists.

### Trend observations

- **Driver and firmware session lifetime — high confidence as a recurring correctness theme.** The TEE session/remove synchronization, USB teardown fixes and AF_XDP buffer-ownership fix are distinct subsystems but share a common engineering requirement: state and ownership must remain valid across asynchronous work and teardown.
- **Boot-time translation ordering — a specific recent fix cluster, not yet a broad trend claim.** The arm64 pull contains multiple page-table, TLB and ISB corrections. Use it to teach architecture-specific ordering; do not generalize beyond the evidence.
- **AI-assisted patch validation — emerging practice, medium confidence.** The ext4 pull's KUnit expansion and maintainer explanation remain a concrete example. No new evidence in this run changes the prior assessment.
- **linux-next integration snapshot — no new delta.** The kernel.org index still lists next-20261127, the same dated snapshot recorded previously. No newer linux-next tag was listed at the time checked; the tag's commit hash remains unverified because the browse endpoint returned 403.

### Next checkpoint requirements

- Recheck kernel.org, the mainline master ref and the linux-next tag/commit when the mirror is fresh.
- Compare against mainline merge 9437ee8 and the already-recorded arm64/MM merges; do not duplicate them.
- Follow the TEE trusted-session lifetime fix through the source diff and related driver tests if a relevant new pull appears.
- Continue the curriculum with Lesson 03; no upstream-derived lesson is justified solely by the lack of new merge activity.


## Checkpoint 2026-11-28 05:15 IST — mainline merge-list reconciliation

### Release and integration status

- [kernel.org](https://www.kernel.org/) still lists mainline **7.4-rc4** (2026-11-22) and stable **7.3.6** (2026-11-23). Longterm releases shown include **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**.
- The latest linux-next tag listed remains **next-20261127** (2026-11-27). No next-20261128 tag is listed on the kernel.org index. The exact linux-next commit was not independently retrieved in this run.
- The latest merge returned by the mainline commit search was [f4585067150b85e33f60876149a6e742928da75e](https://github.com/torvalds/linux/commit/f4585067150b85e33f60876149a6e742928da75e), the thermal-7.4-rc5 pull. **Timestamp reconciliation:** the selected merge commits below are dated 2026-11-27 17:42–20:41 UTC (23:12–02:11 IST). Those timestamps are earlier than the previous 04:14 IST checkpoint. Therefore this is a correction/completion of the previous checkpoint's incomplete merge list, not evidence that these commits landed after 04:14. The previous checkpoint had recorded 9437ee8 as the latest mainline merge but missed these already-present commits. Kernel.org still publishes 7.4-rc4; do not call these released 7.4-rc5 features.

### Selected mainline merges newly captured in this reconciliation

1. **ALSA/ASoC: PCM buffer lifetime, locking and stream-state fixes**  
   Classification: merged mainline; not yet in a new published release tag.  
   Merge: [16a4afe366a22507ccb7b3302f956e6404aeb4b6](https://github.com/torvalds/linux/commit/16a4afe366a22507ccb7b3302f956e6404aeb4b6), sound-7.4-rc5, 2026-11-27.  
   The pull summary lists a potential ABBA deadlock in snd_pcm_action_nonatomic(), prevention of hw_params/hw_refine changes while PCM buffer access is active, a buffer-access gate refactor using scope-based cleanup, timer-flag locking, and USB-audio URB list corruption after stop. ASoC fixes include FSL ASRC/EASRC memory safety, pair/context ownership on repeated hw_params, and FIFO drain bounds. It also includes Tegra268 ADMAIF driver and binding additions.  
   Engineering impact: audio buffer lifetime must be protected across userspace read/write/mmap and DMA synchronization. Repeated hw_params and stop/close transitions need explicit state and ownership rules. A PCM period buffer cannot be reallocated while a concurrent access/sync path still holds it.

2. **IOMMU: cache coherency, hard-IRQ runtime PM and failed domain deletion**  
   Classification: merged mainline; not yet in a new published release tag.  
   Merge: [8c8611425a367d250339cdb05aa898971d35abdb](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb), 2026-11-27.  
   AMD IOMMU v2 page tables are marked DMA-incoherent on affected Cezanne hardware so CPU cache lines are flushed. VeriSilicon IOMMU fixes include avoiding pm_runtime_resume_and_get() from a hard IRQ path, using pm_runtime_get_if_active(), balancing runtime-PM references, flushing the TLB on resume, correcting domain-switch locking and unwinding clocks when IRQ lookup fails. Hyper-V IOMMU retains a domain's page tables and ID if the hypervisor fails to delete the domain, because the hypervisor may still access them.  
   Engineering impact: the IOMMU page tables themselves have a coherency contract; this is distinct from the payload DMA mapping. Runtime PM callbacks must not sleep in hard IRQ context. If hardware/firmware refuses to relinquish a translation domain, freeing the backing page tables can become a use-after-free visible to the device.

3. **GPIO: chip removal, IRQ ownership and resume output ordering**  
   Classification: merged mainline; not yet in a new published release tag.  
   Merge: [3852adbb01116275eadf41c67af5ef68abe9755a](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a), gpio fixes for v7.4-rc5, 2026-11-27.  
   The pull fixes IRQ and label lifetime around gpiochip removal, avoids sleeping inside an SRCU read-side section in a GPIO read path, handles pending requests during chip removal, and fixes driver-specific use-after-free/resource issues. The PCA953x resume path now restores output levels before changing direction to outputs, avoiding a transient power-on output level.  
   Engineering impact: IRQ numbers and descriptors can be reused after device removal, so teardown must stop event sources while the old chip/request relationship is still serialized. Register restore order is electrically observable: direction-before-output can momentarily drive an unintended level.

4. **CPU frequency and system resume: lock ordering and hotplug refresh**  
   Classification: merged mainline; not yet in a new published release tag.  
   Merge: [2cf42c49089d09e6b2a1dc35186f15721fe18c9c](https://github.com/torvalds/linux/commit/2cf42c49089d09e6b2a1dc35186f15721fe18c9c), pm-7.4-rc5, 2026-11-27.  
   The intel_pstate changes introduce a dedicated lock for the power-control MSR update path to avoid lockdep complaints on system resume, serialize a no_turbo update against CPU online, and refresh cpuinfo.max_freq when a CPU comes online.  
   Engineering impact: runtime configuration, system resume and CPU hotplug can race. A lock chosen for one call path may be held in a different order on resume; policy values cached while a CPU is offline may be stale when it returns.

5. **Thermal sysfs: serialize access to thermal-zone parameters**  
   Classification: merged mainline; latest merge observed in this checkpoint.  
   Merge: [f4585067150b85e33f60876149a6e742928da75e](https://github.com/torvalds/linux/commit/f4585067150b85e33f60876149a6e742928da75e), thermal-7.4-rc5, 2026-11-27.  
   The change adds thermal-zone locking in sustainable_power show/store and related trip/hysteresis attribute handlers before accessing tzp. The pull description identifies a possible NULL dereference in the thermal sysfs interface.  
   Engineering impact: sysfs callbacks can race with device/zone reconfiguration or teardown. A pointer check without a lifetime/serialization guarantee is not sufficient.

6. **Staging: removal of an unused VME user driver**  
   Classification: merged mainline; not yet in a new published release tag.  
   Merge: [6cce17ffe54a9fdcadbadfd59c00de7ac2cba25d](https://github.com/torvalds/linux/commit/6cce17ffe54a9fdcadbadfd59c00de7ac2cba25d), staging-7.4-rc5, 2026-11-27.  
   The maintainer removed vme_user, stating there were no users and that AI-generated security-bug reports were creating review churn despite lack of real use. The pull says the removal had been in linux-next without reported issues.  
   Engineering impact: long-term maintenance cost, real hardware usage and verifiable reports matter. Static-analysis/LLM findings should be triaged and reproduced; they should not automatically force changes to unmaintained code.

### Trend observations

- **Resource lifetime and synchronization — high confidence, recurring across subsystems.** ALSA buffer access, GPIO IRQ/chip removal, IOMMU domain deletion and thermal sysfs locking are separate fixes with a common requirement: protect an object for the entire operation, not only at pointer lookup.
- **IOMMU and DMA coherency — high relevance, hardware-specific evidence.** The AMD Cezanne page-table flush fix shows that IOMMU translation structures can have their own cache-coherency requirements. This is not the same as synchronizing the payload buffer.
- **Runtime PM must respect execution context — high confidence.** The VeriSilicon hard-IRQ change and CPU-frequency resume fixes show that PM callbacks, locks and CPU hotplug have to be analyzed together.
- **Audio pipeline memory/state correctness — medium-high confidence.** ALSA PCM buffer gating, USB-audio URB lifecycle and ASoC ASRC ownership fixes reinforce that stream stop/reconfigure/close must serialize with active buffer users and asynchronous completions.
- **AI-assisted code triage and project sustainability — emerging practice.** A maintainer explicitly cited AI-generated false-positive churn in the VME removal discussion. Treat AI reports as hypotheses requiring a reproducer, code-path proof and maintainer review.

### Lesson connection

Lesson 03 explains why Kbuild, type annotations, object layout and link order are runtime concerns. The ALSA and IOMMU changes are good follow-up reading:
- For ALSA, trace buffer-access lifetime and hw_params/hw_free serialization in the sound merge diff.
- For IOMMU, compare CPU cache maintenance for translation tables with DMA API synchronization for payload buffers.
- For GPIO, trace IRQ/request lifetime from userspace line request through gpiochip removal.

### Next checkpoint

- Use mainline merge [f4585067150b85e33f60876149a6e742928da75e](https://github.com/torvalds/linux/commit/f4585067150b85e33f60876149a6e742928da75e) as the latest recorded merge baseline, along with the selected sound/IOMMU/GPIO/PM merges above. These commits were newly recorded here but predate the prior 04:14 IST checkpoint.
- Recheck kernel.org for a new mainline release tag and linux-next snapshot.
- Do not repeat these as new unless a later merge changes the implementation or status.


## Checkpoint 2026-11-28 06:18 IST — no material upstream delta

### Release and branch status

- [kernel.org](https://www.kernel.org/) continues to list mainline **7.4-rc4** and stable **7.3.6**. The indexed longterm releases include **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**.
- The latest linux-next snapshot visible in the index remains **next-20261127**. I could not independently retrieve the exact linux-next tag object/hash in this run; do not infer it from a mirror of a different integration branch.
- The latest mainline merge baseline already recorded in the previous checkpoint remains **6cce17ffe54a9fdcadbadfd59c00de7ac2cba25d** (staging-7.4-rc5 VME driver removal). The current retrievable mainline mirror also shows that commit as its master head. A separate mirror exposes 9437ee8 (net-7.4-rc5) and its ext4 post-merge parent, but those commits were already reachable/known before this checkpoint; mirror timestamps/indexing differ. No later post-checkpoint mainline merge was independently verified.
- Kernel.org's published release tag remains 7.4-rc4. The 7.4-rc5 subsystem pulls described below are merged development-branch work, not a published 7.4-rc5 release.

### Upstream briefing

No new material delta was verified since the 05:15 IST checkpoint. Preserve the already captured changes rather than duplicate them:

1. **Merged mainline — ALSA/ASoC:** [sound-7.4-rc5 merge](https://github.com/torvalds/linux/commit/16a4afe366a22507ccb7b3302f956e6404aeb4b6) covers PCM buffer access lifetime/locking, USB-audio URB stop cleanup and ASoC repeated-hw_params ownership. Relevant to audio DMA buffers, stream teardown and XRUN-safe lifecycle.
2. **Merged mainline — IOMMU:** [IOMMU pull](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb) includes AMD IOMMU page-table cache coherency, runtime-PM execution-context corrections and safe retention of page tables when a hypervisor refuses domain deletion. Relevant to device-visible translation lifetime and SoC coherency.
3. **Merged mainline — GPIO:** [GPIO pull](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a) fixes IRQ/request lifetime during chip removal and output restoration ordering during resume. Relevant to pin control and externally observable power sequencing.
4. **Merged mainline — PM/cpufreq:** [PM pull](https://github.com/torvalds/linux/commit/2cf42c49089d09e6b2a1dc35186f15721fe18c9c) addresses resume lock ordering and CPU-hotplug frequency refresh. Relevant to driver/firmware power-state coordination.
5. **Merged mainline — thermal:** [thermal pull](https://github.com/torvalds/linux/commit/f4585067150b85e33f60876149a6e742928da75e) adds serialization around thermal-zone parameter sysfs access to avoid a possible NULL dereference.
6. **Merged mainline — staging:** [VME driver removal](https://github.com/torvalds/linux/commit/6cce17ffe54a9fdcadbadfd59c00de7ac2cba25d) removes an unused driver after maintainer-reported maintenance/review churn.

The ext4 merge discussion is useful source archaeology, not a new merge in this checkpoint: [maintainer pull request and Linus review](https://lore.kernel.org/lkml/179557603037.190026.16193029745159421407.pr-tracker-bot@kernel.org/t/). The ext4 pull included a large KUnit regression-test addition for inode-migration fixes. Linus objected to adding a very large test/development batch during -rc stabilization and emphasized that new development/tests belong on a separate branch for the next merge window. The merge was nevertheless accepted after discussion. Teach this as release-management/review process, not as an endorsement of arbitrary AI-generated code.

### Trend observations

- **Object lifetime and teardown — recurring, high confidence:** sound PCM buffers, GPIO IRQ requests and IOMMU page tables all require ownership to persist until asynchronous users and hardware are quiesced.
- **IOMMU page-table coherency — hardware-specific but important:** page-table cache maintenance is separate from payload DMA synchronization. An IOMMU can itself be a non-coherent DMA client.
- **Runtime PM and execution context — recurring:** never call a sleeping resume path from hard IRQ context; reason about PM references, IRQ threading, lock order and CPU hotplug together.
- **Test growth and merge-window discipline — maintainer-backed process lesson:** KUnit regression coverage is valuable, but a large test/development series still needs appropriate timing, review and conflict management.
- **AI-assisted reports — emerging workflow, not a quality guarantee:** a generated finding must be reproduced, reduced, mapped to a real call path and reviewed. Duplicate/noisy reports can consume maintainer capacity.

### Next checkpoint

- Re-query kernel.org and mainline master; record exact tag/object hashes when accessible.
- Do not label any 7.4-rc5 pull as a released 7.4-rc5 feature until the release tag exists.
- Continue with Lesson 05; the current upstream delta does not justify replacing the sequential curriculum lesson with an unrelated trend lesson.


## Checkpoint 2026-11-28 07:15 IST — no post-checkpoint mainline delta

### Release and tree status

- The [kernel.org release index](https://www.kernel.org/) continues to list mainline **7.4-rc4** (2026-11-22) and stable **7.3.6** (2026-11-23). Indexed longterm releases include **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**.
- The latest linux-next snapshot visible in the available index/search remains **next-20261127**. No next-20261128 result was found. Direct git.kernel.org access returned HTTP 403 in this run, so the exact current linux-next tag object/hash was not independently verified.
- The [GitHub mainline commit history](https://github.com/torvalds/linux/commits/master) and GitHub commit search still show **f4585067150b85e33f60876149a6e742928da75e** (thermal-7.4-rc5 pull, 2026-11-27 20:41:24 UTC) as the latest visible Linus commit. That timestamp is 2026-11-28 02:11 IST, earlier than the previous 06:18 IST checkpoint. No newer mainline merge was found after that checkpoint.
- The release tag remains 7.4-rc4. The already recorded 7.4-rc5-labelled subsystem pulls are merged development-branch commits, not a published 7.4-rc5 release.

### Upstream briefing

No new material delta was verified since the 06:18 IST checkpoint. Retain the previously captured ALSA/ASoC, IOMMU, GPIO, PM/cpufreq, thermal, staging, MM, arm64, USB and sched_ext changes as the current evidence set; do not re-label them as new in this run.

The latest mainline merge search was re-run against torvalds/linux and the current GitHub commits page. The latest visible merge remains the thermal pull above. The kernel.org index still reports the same release versions. The linux-next tag search did not surface a newer daily tag.

### Trend observations

- **Resource lifetime and synchronization — high confidence, recurring:** the previously recorded ALSA buffer, GPIO IRQ, IOMMU domain and thermal sysfs fixes continue to show the same object-lifetime requirement.
- **IOMMU/page-table coherency — hardware-specific:** retain the distinction between IOMMU translation-table cache maintenance and payload DMA synchronization.
- **Runtime PM and execution context — recurring:** retain the hard-IRQ sleep restriction and lock-order analysis from the VeriSilicon IOMMU and cpufreq changes.
- **AI-assisted bug triage — emerging workflow:** prior maintainer statements show both useful reproducer-backed reports and review churn. This remains an evidence/triage lesson, not a claim that generated patches are intrinsically reliable.

### Next checkpoint

- Compare the next run against mainline merge f4585067150b85e33f60876149a6e742928da75e and linux-next next-20261127.
- Recheck kernel.org for a new release tag and the linux-next refs/log for a new daily snapshot.
- Continue the sequential curriculum with Lesson 06 — Kernel Memory Allocation and GFP Context. No upstream change in this run justifies skipping the planned lesson.


## Checkpoint 2026-11-28 08:12 IST — memory merges reconciled; no confirmed post-07:15 delta

### Release and integration status

- The [kernel.org release index](https://www.kernel.org/) lists mainline **7.4-rc4** (2026-11-22), stable **7.3.6** (2026-11-23), and longterm **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**. The published mainline release tag remains 7.4-rc4.
- The same index lists linux-next **next-20261127** (2026-11-27). No newer official daily snapshot was visible.
- Mainline commit views are not perfectly synchronized across mirrors. The prior checkpoint's f4585067 thermal merge remains the last recorded baseline in the lesson ledger. Current mirror views also expose the 7.4-rc5 development merges below. Direct git.kernel.org access was not available, so do not claim a verified new object hash for the live mainline tip.
- The merges below are development-branch mainline commits; they do not mean a published 7.4-rc5 release exists.

### Upstream briefing — memory-relevant merges reconciled

These merges were already present before the prior 07:15 IST checkpoint but were not fully described there. They are added here as a reconciliation, not falsely presented as newly merged after that checkpoint.

1. **Merged mainline — core MM, 7.4-rc5 development:** [1f1b6ca3145a1179d88b0033a871e4e187da0d4e](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e). Fixes folio-lock deadlocks in split/migration paths, stale TLB/data visibility cases, MADV_FREE data/stale-swap issues, device-memory migration use-after-free/oops cases and an mm lifetime bug when copy_process() fails. The [maintainer pull request](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/10608.html) states the changes had several days in linux-next after review. Hardware relevance: device-memory migration and page/folio lifetime are directly relevant to accelerators, HMM and shared-memory drivers. Do not backport isolated hunks without their locking/TLB/rmap dependencies.
2. **Merged mainline — MM hotfixes, 7.4-rc5 development:** [b312ada03437d5874a8dbac6b4a1d479c2af3da9](https://github.com/torvalds/linux/commit/b312ada03437d5874a8dbac6b4a1d479c2af3da9). The [maintainer summary](https://lore-kernel.gnuweeb.org/linux-mm/20261124224409.56e65d8ff1f72a1d485450ad%40linux-foundation.org/) describes swapcache/cluster races, hugetlb/TLB/migration fixes, list_lru/cgroup ID lifetime, MGLRU reparenting and memcg accounting corrections. It also reports a workload-specific swap allocation throughput improvement for an NVMe mysql/sysbench case. Hardware relevance: reclaim and cgroup accounting can affect I/O latency and memory pressure observed by device drivers. Benchmark figures are workload-specific.
3. **Merged mainline — SLUB/slab updates for 7.4:** [7a78f7ba9f24962c8033e0152bf34a7903ff61ba](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba). The [maintainer discussion](https://lkml.iu.edu/hypermail/linux/kernel/2610.2/16280.html) documents the sheaf/barn prefill performance work, restored memcg accounting for IPC message allocations, a cache-destroy/bootstrap race fix and oversized-kmalloc rejection. The cited 24% result applies to will-it-scale mmap1 on the maple_node cache, not all allocations.
4. **Merged mainline — networking fixes, 7.4-rc5 development:** [9437ee8b6cf607e883b36e44bd755968daaebd48](https://github.com/torvalds/linux/commit/9437ee8b6cf607e883b36e44bd755968daaebd48). The pull covers Wi-Fi, Bluetooth, CAN and Ethernet fixes, including an mlx5e NULL-pointer write in a peer-flow error path and XFRM validation of non-IP packets. Hardware relevance: error-path correctness in high-throughput drivers still depends on pointer validation and packet-type invariants.

### Trend observations

- **Object/page lifetime is a recurring correctness boundary — high confidence.** SLUB cache destruction, folio migration, rmap/TLB invalidation and device-memory migration all require that an object/page not be reused while another CPU, device or subsystem can still reference it.
- **Memory accounting must survive allocator fallback — high confidence.** The SLUB/IPC fix demonstrates that a fallback from a specialized cache to general kmalloc must preserve memcg charging semantics.
- **Allocator throughput is increasingly optimized through local caching and batching — evidence-backed but workload-specific.** The sheaf/barn prefill report gives a concrete benchmark result. Measure the real object/cache/workload before claiming a driver benefit.
- **Reclaim is an I/O/filesystem interaction, not a free background service — high confidence.** GFP masks and NOFS/NOIO scope exist because reclaim can recurse into subsystems and deadlock if a driver or filesystem holds the wrong resource.

### Lesson connection

Lesson 06 teaches the API-level decision. Follow it with the pinned v7.4-rc4 source in mm/slub.c, mm/page_alloc.c and mm/vmalloc.c; then compare the later 7.4-rc5 merge diffs above. Keep the source baseline and development merge status separate.

### Next checkpoint

- Recheck kernel.org for a new mainline release and linux-next daily tag.
- Re-query Linus's mainline merge history; note mirror divergence and use exact merge hashes when available.
- Do not repeat the memory merges above as new unless a subsequent commit changes the behavior.
- Continue with Lesson 07 — Kernel Object Lifetime, References and Error Unwinding.


## Checkpoint 2026-11-28 09:10 IST — new io_uring/hwmon merges; checkpoint reconciliation

### Release and integration status

- The [kernel.org release index](https://www.kernel.org/) still lists published mainline **7.4-rc4** (2026-11-22), stable **7.3.6** (2026-11-23), and LTS **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**.
- The official index still lists **linux-next next-20261127**. No next-20261128 snapshot is visible at this checkpoint.
- The latest visible Linus mainline commit in the GitHub commits history is the [io_uring pull 7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046](https://github.com/torvalds/linux/commit/7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046), committed 2026-11-28 02:56:58 UTC (08:26:58 IST). It is a merged mainline development commit; the public release index still says 7.4-rc4, so do not call this a released 7.4-rc5 feature.

### Upstream briefing

**New since the prior 08:12 IST checkpoint:**

1. **Merged mainline — io_uring fixes, 7.4 development:** [7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046](https://github.com/torvalds/linux/commit/7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046), committed 08:26:58 IST. Includes [a905ff43362e80590e54f6ea9ddb2d1a998aa01c](https://github.com/torvalds/linux/commit/a905ff43362e80590e54f6ea9ddb2d1a998aa01c), which moves the full io_ring_ctx_free() teardown to RCU work so fields are not dismantled while task-work readers can still inspect them; and [6f3159575d53eed2d54557aef2dd8373da7c0208](https://github.com/torvalds/linux/commit/6f3159575d53eed2d54557aef2dd8373da7c0208), which drains cached task_struct references on ring release. Hardware/driver relevance: asynchronous queue teardown, cached references and callbacks are analogous to firmware/DSP/PCIe queue lifetime. This is merged mainline development, not yet a released stable feature.
2. **Merged mainline — hwmon fixes, 7.4 development:** [ad5b48d7188721ba3a7a351d06a78f8030148e61](https://github.com/torvalds/linux/commit/ad5b48d7188721ba3a7a351d06a78f8030148e61), committed 08:23:49 IST. Includes a probe check corrected for single-collection Aquaero interfaces, half-precision PMBus peak comparisons, Lenovo dual-fan ACPI paths and a missing platform module alias. Driver lesson: validate firmware/interface cardinality before indexing optional collections, and ensure bus aliases exist for module autoload.

**Checkpoint reconciliation — merged before 08:12 IST but absent from the prior checkpoint's summary (not new after that checkpoint):**

3. **Merged mainline — workqueue drain fix:** [94ff2d27fafad99c63c02ab4d7e148c37e4eff80](https://github.com/torvalds/linux/commit/94ff2d27fafad99c63c02ab4d7e148c37e4eff80), included in the [workqueue pull](https://github.com/torvalds/linux/commit/e1faf0ed38d4f9b4ca75149428c78cf954586450). A drain pass could miss a chained work item queued onto another pwq and return before the queue was truly empty. The fix tracks started work and rechecks pwqs. The [maintainer report](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/04049.html) includes reproducers and the destroy/leak failure.
4. **Merged mainline — tracing fixes:** [673af170ceca345ce010aeeb1818172844f6b8c9](https://github.com/torvalds/linux/commit/673af170ceca345ce010aeeb1818172844f6b8c9). Includes atomic bitops/READ_ONCE for a trace-event flags race and fixes for ftrace recursion records and user-event fork failure.
5. **Merged mainline — BPF security/correctness fixes:** [d3a5ea8a82fabeb2314700c2e001130faf99df1f](https://github.com/torvalds/linux/commit/d3a5ea8a82fabeb2314700c2e001130faf99df1f). The pull summary describes verifier type/attach checks, CAP_PERFMON requirements where CAP_BPF alone exposed kernel addresses or task operations, speculation barriers, NULL checks and clearing uninitialized data in skb/XDP/socket helpers.
6. **Merged mainline — DRM fixes:** [c639ac6b9cf100b860408a3cf8d7eab268866cd7](https://github.com/torvalds/linux/commit/c639ac6b9cf100b860408a3cf8d7eab268866cd7). Includes dma-fence error-check ordering, TTM LRU cleanup on shutdown, unregistering hwmon before device unplug, GPU error-path/fence accounting and a V3D double-free fix.

The four reconciliation merges above have timestamps earlier than the previous 08:12 IST checkpoint. They are documented now because the earlier search missed them; they are not represented as new post-checkpoint activity.

### Trend observations

- **Object lifetime and teardown — high confidence, recurring:** io_uring now provides fresh evidence for full teardown after an RCU grace period and explicit draining of cached task references; the workqueue fix demonstrates that chained callbacks can outlive an apparently empty drain pass. DRM's device-unplug and double-free fixes reinforce the same requirement.
- **RCU versus reference counting — high confidence:** RCU protects readers traversing a published pointer; a kref protects a successfully acquired object beyond the read-side section. Deferring only the outer free is insufficient if members are torn down while readers still access them.
- **BPF verifier/security hardening — confirmed merged activity:** attach-type, pointer, capability and uninitialized-data checks continue to evolve. Treat verifier acceptance as a safety boundary that itself needs regression tests.
- **Driver probe and firmware-description validation — recurring:** the hwmon collection-count fix and module alias correction show that firmware/interface topology and module autoload are part of correct probe behavior, not incidental packaging.

### Validation and limits

- The latest mainline list was checked through the GitHub commits page and GitHub commit search; exact mainline tip was not fetched from git.kernel.org in this run.
- The official kernel.org index provides the current published release and linux-next snapshot. Direct linux-next Git object/hash was not independently queried; no newer snapshot than next-20261127 was visible.
- No proposed patch or linux-next-only change is presented as merged/released functionality here.
- The sequential curriculum continues with Lesson 08 — Execution Contexts and Synchronization. The new io_uring/workqueue lifetime fixes are used as source-archaeology examples, not as a reason to skip the foundations.

### Next checkpoint

Compare against mainline merge 7cd8495c0f16275c4f9abe1cef09a7b5fcd6d046 and linux-next next-20261127. Recheck the official release index, mainline commit history, subsystem pulls and mailing-list reports.


## Checkpoint 2026-11-29 08:14 IST — SoundWire, DMAengine, PHY, EFI and SPI fixes

### Release and integration status

- The [kernel.org release index](https://www.kernel.org/) currently lists published mainline **7.4-rc4** (2026-11-22), stable **7.3.6** (2026-11-23), and LTS **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275** (2026-11-23).
- The same index lists linux-next **next-20261127** (2026-11-27). No newer official daily snapshot was found in this check. The exact linux-next Git object/hash was not independently queried.
- The stable-review directory shows **7.3.7-rc2** dated 2026-11-26; this is a review candidate, not a published 7.3.7 release.
- The latest visible commit in the GitHub mirror's torvalds/linux commit search is [946d9ed1aa021d572467a1cdcdc2991f89b788a1](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1), committed 2026-11-28 22:04:07 UTC (2026-11-29 03:34 IST). Direct git.kernel.org tip access was not independently verified in this run.
- The published release tag remains 7.4-rc4. The merged development pulls below include tags labelled 7.4-rc5; they are **not** evidence that a published 7.4-rc5 release exists.

### Upstream briefing — changes since the 2026-11-28 09:10 IST checkpoint

1. **Merged mainline development — Qualcomm SoundWire IRQ/clock ordering:** [81403a0a7d70893ca5073aad48ae0c8508ac6c1a](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a), 2026-11-28 16:11:57 UTC. The Qualcomm controller now disables its IRQ before gating HCLK and enables it after the clock is prepared on resume. The [original review thread](https://lkml.iu.edu/2610.1/02715.html) documents the in-flight interrupt thread touching registers while the clock was being removed. Hardware symptoms included bus clash, parity and AUTO_ENUM_FAILED. **Follow-up proposal, not merged mainline:** [re-arm after gating](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13057.html) argues that masking the controller IRQ throughout clock stop can break peripheral-initiated wake (e.g. SDCA jack alerts). Keep the proposed wake fix separate from merged code.
2. **Merged mainline development — PHY fixes/reverts:** [fa65df6bc62e6380fd76031fe15677c9c70c1484](https://github.com/torvalds/linux/commit/fa65df6bc62e6380fd76031fe15677c9c70c1484), 2026-11-28 16:33:57 UTC. Includes reverting a Qualcomm PCIe PHY reset-skip optimization after a real link-training regression, plus delayed-work cancellation and clock/resource fixes. The [regression discussion](https://lkml.iu.edu/hypermail/linux/kernel/2610.3/17243.html) explains why a bootloader-reported PHY-up state did not prove the full host/PHY/endpoint sequence was usable.
3. **Merged mainline development — DMAengine error-path/lifetime fixes:** [bb13fcd7f4385fdf64340e5561a26bd951bc3d78](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), 2026-11-28 16:51:41 UTC. Renesas DMAC unmaps descriptors before recycling/freeing them and switches to pm_runtime_resume_and_get() for balanced failure semantics; STM32 MDMA drops a runtime-PM reference on an early -EBUSY path; idxd frees a minor ID on setup failure.
4. **Merged mainline development — watchdog/PM:** [e0768fa6b6413323037e33d670de9c3a65be318c](https://github.com/torvalds/linux/commit/e0768fa6b6413323037e33d670de9c3a65be318c), 2026-11-28 17:00:05 UTC. Avoids hardware access when a watchdog is stopped, stops a running watchdog during noirq suspend and restores it on resume, and fixes clock availability in an atomic restart handler. This is a useful example of why PM callbacks and restart context have different constraints.
5. **Merged mainline development — EFI/MMIO/cache ordering:** [f93eb7cfc4bfa5d46340f360873726e3e77f2365](https://github.com/torvalds/linux/commit/f93eb7cfc4bfa5d46340f360873726e3e77f2365), 2026-11-28 17:23:37 UTC. RISC-V EFI runtime MMIO mappings use PAGE_KERNEL_IO rather than PAGE_KERNEL; the pull also adds an arm64 zboot cache-maintenance barrier and handles stale EFI config tables across kexec. Device-memory attributes and cache barriers are separate from ordinary CPU locking.
6. **Merged mainline development — CIFS lifetime and endianness:** [088c27249716d8484acbd2fb2bc89f301e11cba4](https://github.com/torvalds/linux/commit/088c27249716d8484acbd2fb2bc89f301e11cba4), 2026-11-28 20:52:26 UTC. Fixes a server use-after-free in reconnect teardown, charset conversions and big-endian handling.
7. **Merged mainline development — Qualcomm GENI SPI sub-byte packing:** [946d9ed1aa021d572467a1cdcdc2991f89b788a1](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1), 2026-11-28 22:04:07 UTC. Hardware-reproduced corruption with unusual bits-per-word configurations was fixed by calculating FIFO packing and transfer lengths from bytes occupied per stored SPI word, and safely draining RX FIFO when no receive buffer exists.

### Trend observations

- **IRQ, clock and PM sequencing — recurring, high confidence:** SoundWire and watchdog fixes show that interrupt completion, register accessibility, clock state and suspend/wakeup state must be treated as one transition. The SoundWire follow-up proposal highlights the second-order risk: quiescing an IRQ must not accidentally suppress a required peripheral wake source.
- **Ownership and failure-path balance — recurring, high confidence:** DMA descriptor unmapping, PM usage-count balancing, delayed-work cancellation and CIFS reconnect references all require explicit cleanup on every error/teardown edge.
- **Protocol width versus memory representation — hardware-relevant:** the GENI SPI fix is a concrete reminder that bits-per-word, bytes-per-word in memory, FIFO packing and DMA length are distinct quantities. Include non-byte-aligned and sub-byte cases in driver validation.
- **Firmware handoff state is not proof of link readiness:** the Qualcomm PHY revert shows that a reported PHY-up bit can be stale or inconsistent with the host controller's later reset sequence. Validate the complete LTSSM/link/endpoint path.

### Lesson connection

Lesson 08 uses the merged SoundWire IRQ/clock change as a concrete synchronization case, the proposed peripheral-wake patch as an explicitly unmerged review item, and the DMAengine fixes to reinforce descriptor and PM ownership. Source baseline remains v7.4-rc4; later development merges are analysed separately.

### Validation and limitations

- Mainline merge metadata and diffs were inspected through the GitHub torvalds/linux mirror. The newest visible commit is recorded above; direct git.kernel.org mainline-tip verification was unavailable.
- kernel.org's official index supplies release and linux-next status. The exact linux-next object hash was not independently queried.
- No claim is made that 7.4-rc5 or 7.3.7 has been released.
- The SoundWire wake re-arm item is a proposal/review report, not a confirmed mainline merge in this checkpoint.

### Next checkpoint

Compare against mainline merge 946d9ed1aa021d572467a1cdcdc2991f89b788a1 and linux-next next-20261127. Recheck kernel.org, Linus mainline history, subsystem pulls and review threads. Continue the sequential curriculum with Lesson 09 — Task State, Process Creation and Scheduler Fundamentals.


## Checkpoint 2026-11-29 09:12 IST — Scheduler/task lifecycle and mainline reconciliation

### Release and integration status

- The official [kernel.org release index](https://www.kernel.org/) still lists mainline **7.4-rc4** (2026-11-22), stable **7.3.6** (2026-11-23), and LTS **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275** (2026-11-23).
- The same index still lists linux-next **next-20261127** (2026-11-27). No newer official daily snapshot was visible at this check. The exact linux-next Git object/hash was not independently queried.
- The GitHub torvalds/linux recent-commit listing at 09:12 IST showed [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46) as the newest visible mainline commit. Its recorded timestamp is 2026-11-29 02:14:47 UTC (07:44:47 IST).
- **Checkpoint reconciliation:** the previous 08:14 IST note listed 946d9ed1aa02 as the latest visible commit but did not include 3dbdc13bd4b3, even though the latter's recorded timestamp is 07:44 IST. This checkpoint corrects that omission. No mainline commit newer than 3dbdc13bd4b3 was returned by the current recent-commit listing. This is a correction to the prior checkpoint, not a claim of a post-08:14 merge.
- No published 7.4-rc5 or 7.3.7 release is inferred from pull-request tags or stable-review candidates.

### Upstream briefing

1. **Merged mainline — block integrity/discard fixes:** [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46), 2026-11-29 02:14:47 UTC. The block pull fixes discard splitting for non-power-of-two granularities, rejects zero-length secure-discard ranges, bounces user protection-information buffers when write-side reference-tag remapping would modify caller memory, and fixes ublk selftest header selection. The PI bounce is an ownership/immutability fix: remapping must operate on a private copy rather than a user buffer mapped read-only. The discard fixes protect boundary and cache-invalidation semantics. This merge predates the previous checkpoint timestamp but was omitted there.
2. **Merged mainline — sched_ext lifecycle races:** [f441d24349a3](https://github.com/torvalds/linux/commit/f441d24349a3fb7f0b0f8f76f05686e448fd0b10), 2026-11-25. Tejun Heo's pull describes an enable race where tasks could switch to sched_ext before static-key patching was complete, and a disable race where RT work could starve tasks falling back to fair scheduling during RCU teardown. The merge gates task routing until the core is ready, attaches fair-server bandwidth before fallback and carries ENQUEUE_RQ_SELECTED through the initial enqueue when CPU selection has already run. This is merged mainline, not merely a sched_ext proposal.
3. **Merged mainline — waitqueue traversal cleanup:** [964d54793da7](https://github.com/torvalds/linux/commit/964d54793da74d0fe3d8f3b5742590f954a21c97), 2026-11-26. Oleg Nesterov removes obsolete list-head checks and safe-from traversal logic in __wake_up_common() after the earlier wait-bookmark mechanism had already been removed. Treat this as cleanup, not as a newly introduced wakeup semantic.
4. **Merged mainline — BPF struct_ops type identity:** [80184a7381c1](https://github.com/torvalds/linux/commit/80184a7381c11eae0103f0c432e2adf6a5fd476f), 2026-11-26. The BPF association check now compares the BTF object as well as type ID/member index because numeric type IDs are not globally unique across modules. sched_ext and bpf_testmod callers pass the expected struct_ops type explicitly. The commit links to the [patch discussion](https://patch.msgid.link/20261125032938.670542-10-alexei.starovoitov@gmail.com).
5. **Merged mainline — Qualcomm GENI SPI packing:** [946d9ed1aa02](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1), 2026-11-28. The hardware-reproduced sub-byte bits-per-word fix distinguishes logical transfer bits from the bytes occupied in memory/FIFO packing. This remains a useful reminder for DMA length and FIFO boundary tests.

### Lesson 09 connection and source archaeology

- The sched_ext merge is a scheduler-class lifecycle example: class selection, runqueue enqueue and static-key enable/disable must transition consistently. A task must not become runnable in a class the active scheduler core cannot yet select.
- The waitqueue cleanup reinforces that a wakeup is a state/queue protocol. It does not mean the task executes immediately, and the waiter must always recheck its predicate.
- The BPF struct_ops fix reinforces that numeric identifiers alone may not uniquely identify a type across module/BTF contexts.
- The block and SPI fixes reinforce two hardware-driver lessons: user-buffer ownership must be explicit, and protocol bit width must not be confused with byte count or FIFO packing.

### Trend observations

- **Scheduler extensibility has lifecycle and type-safety requirements:** the sched_ext enable/disable race and BTF identity fix are two related, concrete changes. They support an engineering observation about class-transition and type-validation complexity; they are not enough by themselves to claim a broad long-term trend.
- **Wakeup correctness is separate from execution latency:** waitqueue traversal, task-state matching, runqueue placement and eventual CPU execution are distinct stages. Measure them separately in latency-sensitive driver/audio paths.
- **Data ownership remains a recurring driver correctness theme:** block PI bounce, DMA descriptor unmapping and runtime-PM reference balancing all require explicit ownership on success and error paths.
- **Protocol representation boundaries need negative tests:** SPI sub-byte packing and discard non-power-of-two granularities show why non-aligned lengths, zero-length requests and boundary splits belong in validation matrices.

### Validation and limitations

- Release and linux-next status came from the official kernel.org index.
- Mainline commit metadata/diffs were inspected through the GitHub torvalds/linux mirror. Direct git.kernel.org Git-object access remained unavailable (403).
- No newer linux-next snapshot or exact linux-next object hash was independently established.
- The sched_ext and BPF commits above are merged mainline; no proposal or linux-next-only patch is presented as released functionality.
- No scheduler tracepoint capture was performed in the lesson authoring environment because tracefs events and perf/trace-cmd were unavailable.

### Next checkpoint

Compare against mainline commit 3dbdc13bd4b313b3d94c0f719378a4641a39db46 and linux-next next-20261127. Recheck kernel.org, Linus mainline history, scheduler/subsystem pulls and lore.kernel.org. Continue with Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults.


## Checkpoint 2026-11-29 10:12 IST — Virtual memory lesson and upstream recheck

### Release and integration status

- The official [kernel.org release index](https://www.kernel.org/) was re-opened at 10:12 IST. It still lists published mainline **7.4-rc4** (2026-11-22), stable **7.3.6** (2026-11-23), and LTS **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275** (2026-11-23). The index still lists **next-20261127** as the latest linux-next snapshot.
- The GitHub torvalds/linux recent-commit listing still returns [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46) as the newest visible mainline merge. Its timestamp is 2026-11-29 02:14:47 UTC (07:44:47 IST), before the previous 09:12 IST checkpoint.
- **No newer mainline merge was visible after the 09:12 IST checkpoint.** This is a no-material-delta check, not a claim that upstream work stopped.
- No newer official linux-next snapshot or exact linux-next Git object hash was independently established.
- The index continues to identify 7.3.6 as stable; no 7.3.7 or 7.4 release is inferred from review candidates or pull tags.

### Upstream briefing — delta since 2026-11-29 09:12 IST

**No material new merge or release delta was identified in this interval.** The newest visible mainline commit remains the already-recorded block merge [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46), which fixes non-power-of-two discard splitting, zero-length secure-discard validation, user protection-information buffer bouncing and ublk selftest header selection. It predates the previous checkpoint and is not counted as a new change here.

A targeted search for new 2026-11-28/29 linux-mm page-fault/Maple Tree review threads did not surface a verifiable new item in this pass. This search is not an exhaustive mailing-list archive audit.

### Lesson 10 source archaeology and stable implementation notes

- The lesson uses the v7.4-rc4 implementation baseline and traces x86 do_user_addr_fault() and arm64 do_page_fault() into handle_mm_fault().
- The current v7.4-rc4 mm_struct contains mm_mt (Maple Tree), pgd, mmap_lock, page_table_lock, mm_users and mm_count. vm_area_struct describes [vm_start, vm_end) and carries VMA permissions/backing metadata.
- The VMA lock fast path is not the page table: lock_vma_under_rcu() stabilizes VMA metadata for fault lookup; __handle_mm_fault() then walks/allocates page-table levels and resolves huge-page/PTE faults.
- The 2022 Maple Tree fork-duplication change [c9dbe82cb99d](https://github.com/torvalds/linux/commit/c9dbe82cb99db5b6029c6bc43fcf7881d3f50268) documents native Maple Tree iteration and bulk node preallocation in dup_mmap(). It is historical design evidence, not a new upstream change.
- No proposal, linux-next-only change or unreleased functionality is promoted to merged/released status in this checkpoint.

### Trend observations

No new trend is claimed from this one-hour interval. The established observations remain:
- VMA metadata lookup, page-table translation and IOMMU translation are three separate structures/domains.
- Fault handling is a concurrency/lifetime protocol involving VMA stabilization, page-table updates, folio references and TLB invalidation.
- COW, DMA pinning and user-mapped device buffers make ownership and teardown ordering explicit driver concerns.

### Validation and limits

- Release/snapshot status came from the official kernel.org index.
- Mainline recent-commit metadata and the 3dbdc13bd4b3 merge diff were inspected through the GitHub torvalds/linux mirror. Direct git.kernel.org Git-object access remains unavailable.
- No new linux-next object hash, new MM pull request or new MM review thread was independently verified in this interval.
- The Lesson 10 lab is a userspace mmap/mincore/getrusage/fork-COW/mprotect experiment. It does not inspect kernel PTEs, test major file-backed I/O faults, exercise swap/THP or validate arm64/hardware behavior.

### Next checkpoint

Compare against mainline merge 3dbdc13bd4b313b3d94c0f719378a4641a39db46 and linux-next next-20261127. Recheck the kernel.org index, Linus mainline history, MM pulls and lore.kernel.org. Continue with Lesson 11 — Page Cache, Reclaim, Swap, Memory Pressure and OOM.


## Checkpoint 2026-11-29 11:19 IST — Lesson 11: page cache, reclaim, swap and OOM

### Release and integration status

Checked the official [kernel.org release index](https://www.kernel.org/) at 11:19 IST:

- Published mainline: **7.4-rc4**, dated 2026-11-22.
- Published stable: **7.3.6**, dated 2026-11-23.
- Published longterm: **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**, dated 2026-11-23.
- Latest listed linux-next snapshot: **next-20261127**. No newer snapshot or exact next Git object hash was independently established.
- Do not infer 7.4-rc5 publication from a pull request or merge tag.

### Mainline delta since the 2026-11-29 10:12 IST checkpoint

The GitHub torvalds/linux recent-commit listing shows one new mainline merge after that checkpoint:

1. **Merged mainline — SCSI fixes:** [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), timestamp 2026-11-29 04:50:44 UTC (10:20:44 IST). James Bottomley's pull includes an RPMB lifecycle correction, UFS, target, mpt3sas, lpfc and other fixes. The RPMB change moves unregister from the underlying device release callback to remove/unbind, serializes route requests and teardown with a mutex, clears the route callback before device deletion and returns -ENODEV for requests after unregister. Driver impact: devres cleanup does not automatically protect a child object exposed through another subsystem from external callbacks/references. Test route-vs-remove races and in-flight request lifetime.

No later mainline merge was visible in the recent-commit listing at this check. The already-recorded block merge [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46) remains pre-checkpoint (07:44:47 IST), so it is not counted as a new delta.

### Reconciled mainline merge omitted by the prior checkpoint

The prior 10:12 IST note did not mention core-MM merge [1f1b6ca3145a](https://github.com/torvalds/linux/commit/1f1b6ca3145a1179d88b0033a871e4e187da0d4e). It was already merged on 2026-11-27 at 18:11 UTC according to the [kernel pull tracker](https://lore.kernel.org/linux-mm/179580310260.1619291.6788259909947175750.pr-tracker-bot@kernel.org/), so it is a checkpoint correction, not a new merge since 10:12 IST.

The merge includes folio-lock deadlock fixes for split/migration, TLB/rmap ordering fixes for dirty file PMDs and CoW, deferred writable TLB flush before folio unlock in reclaim, MADV_FREE data-loss/stale-swap fixes, device-memory migration lifetime fixes, failed-copy_process() mm lifetime cleanup and shmem preservation after failed swap writes. For this lesson the key invariant is that reclaim must not free/reuse a folio while a stale writable translation or failed backing-store write can still expose its contents.

### MM mailing-list and subsystem review signals

1. **RFC/review — MGLRU lock hold time:** [Ridong Chen's RFC](https://lore.kernel.org/linux-mm/20261127060315.1119672-1-ridong.chen@linux.dev/) reports roughly 40% of cycles waiting for lru_lock in one 24-thread, single-memcg refault workload. The two proposed changes move LRU-size updates to once per zone and prefetch folio metadata outside the lock. The author reports up to +21.6% reads per CPU at 24 CPUs, while the one-CPU result is +0.3%. [MGLRU maintainer Kairui Song's response](https://lore.kernel.org/linux-mm/awnYv_mxag0b6Dny@KASONG-MC4/) raises complexity and other in-flight MGLRU work. This is an RFC, not merged functionality; the result is workload-specific.
2. **Proposed/review — mmap readahead folio-order race:** [patch and diff](https://lore.kernel.org/linux-mm/20261127072340.73758-1-zhaogongyi@bytedance.com/), [Jan Kara review](https://lore.kernel.org/linux-mm/pmv77fehocb557wy6vtcu2fank4uf54k42n22owpyuxxzxfgkj@46pvovh3r7jg/). page_cache_ra_order() read the minimum folio order before the shared invalidate lock; concurrent set_blocksize() could update the block size/order and allow an undersized folio, reaching a NULL dereference on the buffer-head path. The patch serializes order calculation with the invalidate lock. Jan Kara reviewed it positively; no mainline merge was confirmed in this checkpoint.
3. **Merged mainline — core MM 7.4-rc5 fixes:** see merge 1f1b6ca3145a above. This is particularly relevant to folio lock lifetime, TLB/rmap ordering, swap-write error handling and device-memory migration.
4. **Merged mainline — RPMB teardown lifetime:** see merge 4f069ab1ec24 above. This is relevant to external subsystem callbacks and the limits of devres-managed parent resource lifetime.

### Trend observations

- **Reclaim correctness is increasingly inseparable from TLB and folio lifetime:** the core-MM merge addresses stale writable translations, rmap ordering, split/migration lock deadlocks and failed swap-write preservation. This is a correctness trend supported by multiple fixes in one reviewed pull, not a new API claim.
- **MGLRU contention is an active optimization target under highly concurrent memcg reclaim:** the RFC gives a quantified stress workload and a measured scaling result, but maintainer review highlights complexity. Do not generalize the benchmark or describe the patch as merged.
- **Large-folio page-cache integration crosses MM and block-layer locking:** minimum folio order, block-size changes, mmap readahead and invalidate_lock must remain consistent. The reviewed patch is still proposed here.
- **Driver child-object lifetime must be independent of probe-time devres assumptions:** the RPMB fix serializes callbacks and unregister, while prior DMAengine fixes distinguish DMA mapping lifetime, descriptor lifetime and runtime-PM references.

AI-assisted kernel engineering: no new accepted/merged AI-specific kernel workflow was verified in this interval. Patch subjects that mention AI-generated fixes are not evidence of a trend or correctness by themselves.

### Validation and limitations

- Release and linux-next status came from the official kernel.org index.
- Mainline commit metadata/diffs came from the GitHub torvalds/linux mirror; direct git.kernel.org Git-object access remains unavailable.
- The SCSI merge 4f069ab1ec24 is the only new mainline merge identified after the 10:12 IST checkpoint.
- The core-MM merge 1f1b6ca3145a was already merged before the previous checkpoint and is explicitly recorded as a correction.
- MGLRU and mmap readahead changes remain RFC/proposed-review items at this checkpoint.
- No newer linux-next snapshot/object hash, full v7.4-rc4 build, arm64 test or hardware validation was established.

### Next checkpoint

Compare against mainline merge 4f069ab1ec243e6b60dc438772905855c60774e8 and linux-next next-20261127. Recheck kernel.org, Linus mainline history, MM/allocator/SLUB pulls and lore.kernel.org. Continue with Lesson 12 — Page Allocator Internals, Buddy Allocation, Per-CPU Page Lists, SLUB and Compaction.


## Checkpoint 2026-11-29 12:16 IST — Lesson 12 allocator internals and upstream recheck

Official [kernel.org release index](https://www.kernel.org/) at 12:16 IST: mainline 7.4-rc4; stable 7.3.6; LTS 6.18.65, 6.12.119, 6.6.163, 6.1.193, 5.15.226 and 5.10.275; latest listed linux-next next-20261127. No newer linux-next object hash was independently established.

### Mainline delta since 11:19 IST

The GitHub torvalds/linux listing was rechecked. Its newest visible merge remains [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), the SCSI fixes pull timestamped 2026-11-29 04:50:44 UTC (10:20:44 IST), already present in the 11:19 checkpoint.

**No newer mainline merge or release delta was visible after 11:19 IST.** This is a no-material-delta interval, not a claim that upstream work stopped.

### Reconciled MM merge omitted by the previous checkpoint

The previous checkpoint did not call out [b312ada03437](https://github.com/torvalds/linux/commit/b312ada03437d5874a8dbac6b4a1d479c2af3da9), merged 2026-11-25 at 17:24:43 UTC. This corrects checkpoint history; it is not a new merge since 11:19 IST.

The MM pull includes swapcache writeout for dirty folios without anonymous mappings; swap cluster-table publication under allocator locks; protection against stale reclaimers relocating populated clusters; list_lru fixes for memcg ID reuse/root-cgroup migration; MGLRU generation reparenting; memcg object-stock accounting fixes; and an OOM scan fix that keeps an exiting victim visible until its memory is released.

### Allocator source archaeology

1. **Merged mainline, earlier v7.4 integration — SLUB sheaves/barn:** [7a78f7ba9f24](https://github.com/torvalds/linux/commit/7a78f7ba9f24962c8033e0152bf34a7903ff61ba) pulled slab-for-7.4. It includes [1b87ea06a34b](https://github.com/torvalds/linux/commit/1b87ea06a34b213e45e3e0c4effd5043f15046ed), allowing a prefilled sheaf to refill from the per-node barn and retain leftovers in a partial sheaf. The commit reports +24.2% in a specific will-it-scale mmap1 test (192 processes, one-minute runs, maple_node cache); this is workload-specific, not a universal speedup.
2. **Merged MM fixes:** b312ada03437 shows allocator correctness spanning swap-cluster locking, memcg identity/lifetime, accounting and OOM victim visibility.
3. **Maintainer routing:** the [page/slab allocator MAINTAINERS discussion](https://lore.kernel.org/linux-mm/20261101-maint-page_alloc-update-v1-0-27e8c246b13d@kernel.org/) records dedicated page_alloc and slab allocator integration trees under the broader MM integration flow. Check current MAINTAINERS before sending patches.
4. **Latest visible mainline merge remains SCSI lifecycle:** [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8) moves RPMB unregister into remove/unbind and serializes request routing with teardown. It is not a new change in this interval.

### Trend observations

- Allocation performance uses batching and locality: current SLUB has per-CPU sheaves and a per-NUMA-node barn; PCP lists serve the page allocator. These reduce centralized lock traffic but add draining and CPU-hotplug requirements.
- Fragmentation is a placement/mobility problem, not just a free-byte count: buddy order, migratetype, zone, node, watermarks and pinned pages determine whether compaction can form a large block.
- Device memory requirements are separate from CPU allocation policy: DMA masks, IOMMU reachability, cache synchronization and ownership are defined by the DMA API/platform, not GFP_DMA or a guessed PFN.
- Memcg and swap fixes show that accounting/lifetime bugs can manifest as performance regressions or OOM events. This is evidence from b312ada, not a new allocator API.

### Proposed/review status and limitations

- Previously recorded MGLRU lock-contention RFC and mmap-readahead folio-order proposal remain proposal/review evidence, not merged functionality.
- No new page-allocator/SLUB review thread newer than the previous checkpoint was independently verified.
- Release/linux-next status came from kernel.org. Mainline history/diffs came from the GitHub torvalds/linux mirror. Direct git.kernel.org Git-object access remains unavailable.
- No newer linux-next object hash, full v7.4-rc4 build, arm64 build, allocator fault injection, CMA/compaction hardware test or real DMA experiment was performed.
- Lesson 12 lab is an educational buddy model plus read-only /proc observer; it does not test the kernel allocator.

### Next checkpoint

Compare against mainline merge 4f069ab1ec243e6b60dc438772905855c60774e8 and linux-next next-20261127. Recheck kernel.org, Linus history, MM/page_alloc/slab pulls and lore.kernel.org. Continue with Lesson 13 — NUMA, Memory Policy, Memory Hotplug, CMA and Device DMA Constraints.


## Recent merged-mainline briefing visible at 12:16 IST (context already present before this checkpoint)

The newest five commits in the GitHub torvalds/linux mainline listing were inspected. These are **merged mainline** changes, not linux-next or review proposals. Only the SCSI merge at 10:20 IST is newer than the prior 09:12 checkpoint; none is newer than the 11:19 checkpoint.

1. **SCSI/UFS RPMB lifecycle — [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), merged 2026-11-29 10:20 IST.** The pull decouples UFS RPMB device lifetime from devres and guards frame requests/teardown with a mutex. Previously an externally visible RPMB bus object could outlive the UFS driver's devres assumptions, risking a use-after-free during remove/unbind. The change moves unregister into explicit remove lifecycle and serializes frame routing with teardown. Impact: UFS secure-storage/RPMB request paths and driver removal. Backport only with the matching RPMB bus/core API and lifecycle context. Validate concurrent frame traffic, device unbind, controller reset, outstanding requests and module removal.
2. **Block discard and integrity-buffer correctness — [3dbdc13bd4b3](https://github.com/torvalds/linux/commit/3dbdc13bd4b313b3d94c0f719378a4641a39db46), merged 2026-11-29 07:44 IST.** Fixes discard splitting for non-power-of-two granularities, rejects zero-length secure discard, and bounces user protection-information buffers when writes remap reference tags. Previously dm-thin could miss a complete discard block; zero-length secure discard could invalidate page cache; PI tag remapping could write to pages mapped read-only by the caller. Impact: block layer, device mapper, integrity-protected storage and ublk selftests. Backport with care for the exact bio/discard and integrity APIs. Validate non-power-of-two granularities, split boundaries, zero-length ranges and PI write-buffer permissions.
3. **Qualcomm GENI SPI sub-byte transfers — [946d9ed1aa02](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1), merged 2026-11-29 03:34 IST.** Corrects packing and transfer-length calculations for unusual bits-per-word configurations below one byte. The pull explicitly says the issue was reproduced on actual hardware and could corrupt data. Impact: SPI core-to-GENI transfer formatting/FIFO or DMA feed. Driver-specific; backport to matching GENI implementations. Validate 1–7 bits per word, odd byte counts, transfer boundaries, chip-select continuity and PIO/DMA paths.
4. **CIFS DFS charset and reconnect lifetime — [088c27249716](https://github.com/torvalds/linux/commit/088c27249716d8484acbd2fb2bc89f301e11cba4), merged 2026-11-29 02:22 IST.** Fixes UTF-8/cache-charset conversion of DFS paths and a server use-after-free/unlock-order issue in reconnect termination. Impact: SMB client mount/reconnect and server-reference lifetime; not an SoC data path, but a useful concurrency/refcount case study. Validate non-UTF-8 iocharset mounts, DFS reconnect, concurrent unmount/reconnect and big-endian conversion.
5. **EFI firmware/runtime mapping and boot fixes — [f93eb7cfc4bf](https://github.com/torvalds/linux/commit/f93eb7cfc4bfa5d46340f360873726e3e77f2365), merged 2026-11-28 22:53 IST.** Includes RISC-V EFI runtime MMIO mapping with device attributes, x86 kexec handling of EFI config tables, and EFI stub memory-corruption/build fixes. Impact: boot, firmware runtime services, MMIO cacheability and architecture-specific memory attributes. Validate RISC-V runtime MMIO, x86 kexec table handling, Apple properties protocol bounds and EFI init failure paths.

### Cross-cutting observations from this briefing

- **Lifetime/teardown remains a recurring driver correctness theme:** UFS RPMB and CIFS reconnect fixes both address externally visible objects whose lifetime crosses asynchronous callbacks or teardown.
- **Protocol edge cases can become data-corruption bugs:** GENI sub-byte SPI packing and block integrity-buffer remapping show why unusual transfer sizes, granularity and memory permissions need explicit tests.
- **Firmware/MMIO attributes are part of memory correctness:** EFI runtime MMIO must use architecture-appropriate device attributes; CPU page allocator placement alone does not define safe device/firmware access.

These are selected recent fixes, not a statistical claim that the entire kernel is trending in only these directions. The 11:19-to-12:16 interval itself still has no newer mainline merge.


## Checkpoint — 2026-11-29 13:16 IST (Lesson 13: NUMA, hotplug, CMA and DMA constraints)

### Release and integration state

The [kernel.org release index](https://cdn.kernel.org/) was checked at 13:16 IST:

- Mainline: **7.4-rc4**, dated 2026-11-22.
- Latest stable: **7.3.6**, dated 2026-11-23.
- Stable 7.2.15 is marked EOL.
- Listed LTS releases: **6.18.65**, **6.12.119**, **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275**, dated 2026-11-23.
- Latest listed linux-next: **next-20261127**, dated 2026-11-27. No newer snapshot or independently verified linux-next object hash was available in this check.

### Mainline merge delta since the 12:16 IST checkpoint

The GitHub torvalds/linux commit listing was queried again, sorted by committer date. Its newest visible merge is still [4f069ab1ec243e6b60dc438772905855c60774e8](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), the SCSI fixes pull timestamped 2026-11-29 04:50:44 UTC (10:20:44 IST).

**No newer mainline commit or release delta was visible between 12:16 and 13:16 IST.** This is a no-material-delta interval, not a claim that upstream development stopped.

### Relevant recent merged-mainline changes carried forward

These changes were already present in the 12:16 checkpoint; they are included here only because they remain useful context for the current memory/device lesson.

1. **DMAengine fixes — [bb13fcd7f438](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), merged 2026-11-28 16:51:41 UTC.** The DMAengine fixes pull includes descriptor unmap/lifetime and runtime-PM reference-accounting fixes. Driver impact: descriptor ownership and device/runtime-PM lifetime must remain balanced through completion, termination and teardown. Validate partial submission, terminate_async/synchronize ordering, runtime suspend and error unwind.
2. **IOMMU fixes — [8c8611425a36](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb), merged 2026-11-27 20:23:42 UTC.** This is the v7.4-rc4 IOMMU fixes integration. Treat it as a merged subsystem pull; inspect its exact constituent commits before attributing a specific behavior change. DMA driver impact remains address translation, mapping lifetime, IOVA allocation and fault handling.
3. **EFI memory attributes — [f93eb7cfc4bf](https://github.com/torvalds/linux/commit/f93eb7cfc4bfa5d46340f360873726e3e77f2365), merged 2026-11-28 17:23:37 UTC.** Includes RISC-V EFI runtime MMIO mapping with device attributes, alongside x86 kexec and EFI stub fixes. Impact: architecture-specific memory attributes are part of safe MMIO mapping; CPU physical placement alone does not describe device access semantics.
4. **SoundWire IRQ/clock lifecycle — [81403a0a7d70](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a), merged 2026-11-28 16:11:57 UTC.** The SoundWire fixes pull includes the Qualcomm IRQ/clock ordering correction discussed in the previous checkpoint. Driver impact: IRQ teardown and clock gating must be serialized with in-flight bus events.
5. **SCSI/UFS RPMB lifetime — [4f069ab1ec24](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8), merged 2026-11-29 10:20 IST.** The RPMB bus object is explicitly unregistered during remove/unbind and frame routing is serialized with teardown. This remains the latest visible mainline merge.

No claim is made that any of these changes is newly merged after 12:16 IST.

### Pull-request and mailing-list scan

GitHub pull-request searches were run for NUMA, CMA, memory hotplug and DMA/IOMMU in torvalds/linux; they surfaced no matching PR results. Targeted lore.kernel.org searches for newer NUMA/hotplug/CMA/DMA discussion also returned no usable result in this run. This is a search result limitation, not proof that no proposal or discussion exists.

No new linux-next or proposed/review item was promoted to merged status. Previously recorded MGLRU lock-contention RFC and mmap readahead folio-order proposal remain proposal/review evidence only.

### Trend interpretation

No new upstream trend is claimed for this one-hour interval. The lesson's cross-cutting engineering observations are:

- **Locality and reachability are separate:** NUMA placement optimizes CPU memory locality; DMA masks and IOMMU mappings define device reachability. A local page is not automatically DMA-addressable.
- **Contiguity and translation are separate:** CMA supplies physical contiguity; IOMMU maps device IOVAs to physical pages. SG support can reduce the need for CMA but only if the device descriptor model and DMA API mapping support it.
- **Mobility and device ownership conflict:** long-term pins can block page migration and memory hot-remove. Drivers must stop/drain DMA before unmap/unpin/free.
- **Lifetime remains a recurring driver review theme:** the recent DMAengine, SoundWire and UFS fixes show why descriptor completion, IRQ/clock state and subsystem-visible child objects must be serialized with teardown. This is a cross-subsystem observation, not a claim of a newly measured trend.

### Validation and limitations

- Upstream release status came from kernel.org.
- Mainline history was checked through the GitHub torvalds/linux mirror. Direct git.kernel.org Git-object verification remains unavailable.
- No new linux-next object hash, full v7.4-rc4 build, arm64 build or real IOMMU/CMA/hotplug/DMA hardware experiment was performed.
- Lesson 13 lab passed on Linux 6.18.57 x86-64; it is a userspace NUMA probe, read-only topology observer and educational DMA constraint model. It does not test kernel memory hotplug or actual DMA hardware.

### Next checkpoint

Compare against mainline merge 4f069ab1ec243e6b60dc438772905855c60774e8 and linux-next next-20261127. Recheck kernel.org, Linus history, MM/IOMMU/DMAengine pulls and lore.kernel.org. Continue with **Lesson 14 — DMA API and IOMMU: Coherent vs Streaming Mapping, Scatter-Gather, SWIOTLB, Cache Ownership and DMAengine**.


## Checkpoint — 2026-11-30 23:15 IST (Lesson 14: DMA API and IOMMU)

### Release and integration state

The [official kernel.org index](https://cdn.kernel.org/) was checked for this run:

- Mainline: **7.4-rc5**, published 2026-11-29.
- Latest stable: **7.3.7**, published 2026-11-30.
- LTS: **6.18.66** and **6.12.120** published 2026-11-30; **6.6.163**, **6.1.193**, **5.15.226** and **5.10.275** remain listed from 2026-11-23.
- Latest listed linux-next: **next-20261127** (2026-11-27). No newer snapshot was listed through 2026-11-30.

The lesson is pinned to the v7.4-rc5 source tree. The official release index and the v7.4-rc5 header/docs are the version authorities; do not copy signatures from older kernel documentation without checking the pinned header.

### Mainline merge/release delta since the 2026-11-29 13:16 IST checkpoint

The GitHub torvalds/linux commit listing was checked through the v7.4-rc5 tag. The release commit [fe6ff8d5d675](https://github.com/torvalds/linux/commit/fe6ff8d5d675c01793b9f051d16055dd4aa75244) is timestamped 2026-11-29 22:20:14 UTC (2026-11-30 03:50:14 IST). The following are **merged mainline** changes, not linux-next or review proposals:

1. **EDAC VersalNet lifetime/error handling — [2dc1ae5b4658](https://github.com/torvalds/linux/commit/2dc1ae5b46584a151fcfda5699e76bf7f6fc577f), merged 2026-11-30 03:44 IST.** Fixes a use-after-free in remove_one_mc(), device_register() error handling in init_one_mc() and rpmsg channel-info initialization/name truncation. Driver lesson: error paths and remove paths must balance device references and not free an object while asynchronous or subsystem callbacks can still reach it.
2. **Scheduler/core-scheduling fixes — [945795c62731](https://github.com/torvalds/linux/commit/945795c627313ecb805efe6d7cfce35ecfd65787), merged 2026-11-30 03:11 IST.** Clears stale runqueue core/deadline-server picks, fixes forced-idle accounting and a TOCTOU race in CPU push-stop, and adds a core-sched forced-idle deadline-server selftest. Engineering relevance: shared scheduling state needs explicit invalidation when the chosen task changes; tests should cover forced-idle and replacement paths, not just normal selection.
3. **perf/BPF event lifetime fixes — [2328801b3140](https://github.com/torvalds/linux/commit/2328801b31400659a9bb87d9762a213715ac1d00), merged 2026-11-30 03:08 IST.** Cancels PMU hrtimers on unregister, fixes sysfs registration races and remove_on_exec UAF, and prevents BPF programs from reading an uninitialized sample address. Driver/tooling lesson: unregister must stop asynchronous timers and readers before object release; uninitialized event fields must never become BPF-visible.
4. **x86 urgent fixes — [2b51da20dc62](https://github.com/torvalds/linux/commit/2b51da20dc62934a4add515a59043002f2d31d96), merged 2026-11-30 03:18 IST.** Makes SafeRET robust against NMIs, fixes AMD SMCA bank lookup and applies Hygon erratum workarounds. Architecture lesson: entry/exit mitigations must be correct under asynchronous NMI arrival, not just the normal exception path.
5. **Locking/SRCU fixes — [0aa17b8efc7e](https://github.com/torvalds/linux/commit/0aa17b8efc7e1647f1fdb897eb319476958c6364), merged 2026-11-30 02:22 IST.** Fixes __bitlock() definition, disables context analysis for __free() helpers and makes srcu_dereference_check() reader-lock checking conditional. Review lesson: cleanup annotations and lock assertions must model the actual context and reader contract.
6. **Kernel security-reporting documentation — [a30be8b2de97](https://github.com/torvalds/linux/commit/a30be8b2de97d6430a91246d7d72e36a3696c2fd), merged 2026-11-30 01:38 IST.** Clarifies how to report security bugs, submit patch/reproducer separately, route maintainer reports and why AI-found bugs are handled publicly. This is a documentation/process change, not a new vulnerability policy inferred beyond the merged text.
7. **KHO debugfs lifetime fix — [d89b56aeb013](https://github.com/torvalds/linux/commit/d89b56aeb013309b75f18c505f989fd966eda80f), merged 2026-11-30 01:03 IST.** Removes debugfs exposure of incoming sub-FDT data owned by previous-kernel users, because those users may have freed the memory. This is a direct example of why debugfs visibility does not extend the lifetime of externally owned memory.

No new DMAengine or IOMMU merge was visible after the prior checkpoint. The most relevant already-merged DMA/IOMMU pull remains [8c8611425a36](https://github.com/torvalds/linux/commit/8c8611425a367d250339cdb05aa898971d35abdb), merged 2026-11-27: AMD Cezanne IOMMU-v2 page-table cache visibility, VeriSilicon runtime-PM/IRQ/TLB-resume fixes for RK3588 AV1 and Hyper-V domain/page-table lifetime on failed domain deletion. This is carried forward as context, not mislabeled as a new merge.

### DMAengine per-channel IOMMU: precise status

The v7.4-rc5 header already contains dmaengine_get_dma_device(chan). Its documented behavior is to return the per-channel device when chan_dma_dev is set, otherwise the provider device. The separate dmaengine_get_provider_device() helper identifies the provider device for channel/provider operations. This distinction was introduced in merged DMAengine work; see [61527d7e6998](https://github.com/torvalds/linux/commit/61527d7e6998e87b3acd04f1cd2f4d6814385051) and the [v7.4-rc5 header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/dmaengine.h).

The broader [DMA channel bus and FSL eDMA per-channel IOMMU v7 series](https://lists.openwall.net/linux-kernel/2026/11/16/263) remains **proposed/review**, not a merged mainline feature in this checkpoint. The v7 series rationale says channel devices were class devices without a bus, so the IOMMU core did not receive normal bus probe/release notifications. Assigning dev->bus after device_register() can unbalance bus references and cause a teardown UAF; the proposal registers the bus before channel devices and fixes FSL eDMA remove ordering so channel devices/IOMMU groups are released before vchan cleanup. The submitter reports repeated local i.MX95 bind/unbind and per-channel IOMMU tests using a local DT overlay; this is submitter-reported testing, not mainline CI or a merged feature. A [Nov-17 v6 review](https://lists.openwall.net/linux-kernel/2026/11/17/3162) separately discusses a struct-device/PASID-style association. Do not infer that every DMAengine channel has an independent IOMMU domain: the existing helper uses the per-channel device only when the provider sets chan_dma_dev.

### Evidence-backed trend observations

1. **DMA correctness is a lifecycle problem, not only an address problem.** The merged IOMMU pull includes page-table cache visibility, IRQ context, runtime-PM balance, TLB resume and domain lifetime. The DMAengine channel-bus review extends the same reasoning to device registration, per-channel IOMMU notification and remove ordering.
2. **Asynchronous teardown remains a recurring cross-subsystem risk.** EDAC, perf and KHO fixes all remove UAF paths where a timer, callback, debugfs reader or device reference outlived its owner. The correct validation pattern is to race completion/readers against unregister/remove and prove quiescence before freeing.
3. **Scheduler and observability code are adding explicit race regression tests.** The scheduler pull includes a forced-idle DL-server selftest while perf fixes address unregister/sysfs/BPF sample lifetime. This is a repeated emphasis on testing teardown and rare scheduling states, not a claim that one patch alone defines a trend.
4. **AI-assisted bug discovery is entering documented maintainer workflow.** The security-bugs documentation now explicitly discusses AI-found bugs and public handling. Treat this as a process clarification; reports still need a reproducible, technically precise issue and the documented disclosure route.

### Validation and limitations

- Kernel release and linux-next state were checked against kernel.org.
- Linus mainline history was checked via the GitHub torvalds/linux mirror and commit messages. Direct git.kernel.org object verification was unavailable.
- v7.4-rc5 DMA API/DMAengine headers and docs were inspected. No full v7.4-rc5 build, arm64 build, Sparse, lockdep, DMA API debug, IOMMU hardware, SWIOTLB forced-bounce test or audio/PCIe DMA hardware run was performed.
- Lesson 14's six-run C program is an educational userspace model only; it does not call the kernel DMA API.

### Next checkpoint

Compare against mainline release commit fe6ff8d5d675 and linux-next next-20261127. Recheck kernel.org, Linus mainline, DMAengine/IOMMU pulls and lore.kernel.org. Continue with **Lesson 15 — DMAengine Provider Internals, virt-dma, Cyclic DMA, Descriptor Rings, Residue and Audio PCM Integration**.


**Additional provenance limitation:** the GitHub connector exposed per-file commit history and full commit/merge messages, but rejected the GitHub /blame/ HTML endpoint; direct git.kernel.org object access was also unavailable. Line-level git blame is therefore not claimed for this checkpoint. Commit history, patch descriptions and the linked lore review were used instead.


## Checkpoint — 2026-12-01 00:17 IST (Lesson 15: DMAengine Provider Internals)

### Release and integration state

The [official kernel.org index](https://www.kernel.org/) was checked at 2026-12-01 00:17 IST:

- Mainline: **7.4-rc5**, published 2026-11-29.
- Latest stable: **7.3.7**, published 2026-11-30.
- LTS: **6.18.66** and **6.12.120**, published 2026-11-30; 6.6.163, 6.1.193, 5.15.226 and 5.10.275 remain listed from 2026-11-23.
- Latest listed linux-next: **next-20261127** (2026-11-27). The [linux-next mirror](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next) still exposes next-20261127 as its newest dated integration branch.

### Mainline merge delta since the 2026-11-30 23:15 IST checkpoint

The latest visible Linus mainline mirror head remains the v7.4-rc5 release commit [fe6ff8d5d675](https://github.com/torvalds/linux/commit/fe6ff8d5d675c01793b9f051d16055dd4aa75244), already recorded in the previous checkpoint. A fresh GitHub mainline commit query did not expose a newer commit or DMAengine merge after that release checkpoint. No newer linux-next snapshot was listed. Therefore **no material new mainline merge delta** is recorded for this short interval; no commit list is manufactured.

### Relevant proposed/review item added to this checkpoint

**DesignWare DMA provider completion/termination serialization — proposed/review, not merged.**

The [DMAengine DW v12 seven-patch series](https://lists.openwall.net/linux-kernel/2026/11/21/1223) was posted 2026-11-21 and a [virt-dma channel conversion review](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/06148.html) is dated 2026-11-25. The [queued-residue patch](https://lists.openwall.net/linux-kernel/2026/11/21/1227) explains that a status query which searches only the active descriptor can report zero residue for a submitted/issued transaction that has not started.

The series proposes to:
- serialize hardware completion, error recovery and termination under a per-channel lock;
- embed a virt_dma_chan and use common cookie/descriptor/callback ownership;
- keep the controller tasklet for hardware events while virt-dma handles client notifications;
- preserve software-LLP and hardware-LLP progress in the status path;
- report full remaining bytes for queued submitted/issued descriptors;
- preserve bus-error status and bytes not confirmed at the destination across polling and callback results.

**Current source comparison:** v7.4-rc5 drivers/dma/dw/core.c still has its private channel lock and descriptor queues. The merged-mainline TI EDMA provider at v7.4-rc5 already uses virt-dma. The DW conversion remains review material; do not present it as a released feature or claim it is in linux-next without a matching branch/source check.

### 3–8 item briefing

No new mainline merge was identified in this checkpoint. One relevant review item is retained because it directly informs provider design and the next lesson:

1. **Proposed/review — DesignWare completion/termination serialization:** v12 combines channel locking, virt-dma transaction ownership, callback draining and queued-residue reporting. The revision history shows review-driven changes to lock scope, error recovery and channel release. See the cover letter and Nov-25 review above.
2. **Merged mainline baseline — virt-dma helper:** the v7.4-rc5 virt-dma implementation provides common submitted/issued/completed lists, cookie handling and tasklet callbacks; TI EDMA is a concrete in-tree user.
3. **Merged mainline baseline — ALSA cyclic PCM client:** v7.4-rc5 sound/core/pcm_dmaengine.c prepares a cyclic descriptor, submits/issues it, updates software position in the period callback and derives the pointer from whole-buffer residue when the provider reports it.
4. **No new release/integration delta:** kernel.org still lists v7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120 and linux-next next-20261127.

### Evidence-backed trend observations

1. **Completion/termination serialization is a concrete provider-lifecycle concern.** The DW series has evolved through multiple revisions and maintainer reviews, repeatedly refining lock scope, error recovery, callback draining and channel release. This is evidence about this controller series, not proof that every DMAengine provider has the same defect.
2. **Residue quality affects client-visible correctness.** A queued-cookie or cyclic-residue error can mislead ALSA's PCM pointer and produce false underrun/overrun behavior even when payload DMA is progressing.
3. **Framework helpers do not remove hardware obligations.** virt-dma centralizes software queue/callback state, but providers must still prove controller idle, acknowledge IRQs, preserve hardware LLP state and stop peripheral request sources.
4. **Callback context is part of the lifetime contract.** Deferred tasklet callbacks avoid invoking clients under the hardware IRQ lock, but they are atomic-context callbacks and must be synchronized before client state is freed.

### Validation and limitations

- Release state was checked against kernel.org and the linux-next mirror.
- Mainline commit history was checked through the GitHub torvalds/linux mirror. Direct git.kernel.org object access was unavailable.
- v7.4-rc5 provider documentation, DMAengine header, virt-dma implementation, TI EDMA, DesignWare DMA and ALSA PCM helper were inspected.
- The DW v12 series was not applied or built; it remains proposed/review.
- Lesson 15's six-run C lab is an educational userspace state-machine model. It does not run virt-dma, real IRQs, locks, DMA hardware, ALSA or IOMMU.
- No full v7.4-rc5 build, arm64 build, Sparse, lockdep, DMA API debug, KUnit provider test or hardware audio/PCIe transfer was performed.

### Next checkpoint

Compare against mainline release commit fe6ff8d5d675 and linux-next next-20261127. Recheck kernel.org, Linus mainline, DMAengine/IOMMU pulls and lore.kernel.org review. Continue with **Lesson 16 — Platform Driver Model, Device Tree/ACPI Resources, MMIO, Probe Deferral and Device/Driver Binding**.


## Checkpoint — 2026-12-01 05:12 IST (Lesson 16: Platform Driver Model)

### Release and integration state

The [official kernel.org index](https://www.kernel.org/) was checked at 2026-12-01 05:12 IST:

- Mainline release tag: **7.4-rc5**, published 2026-11-29.
- Stable: **7.3.7**, published 2026-11-30.
- LTS: **6.18.66** and **6.12.120**, published 2026-11-30; 6.6.163, 6.1.193, 5.15.226 and 5.10.275 remain listed from 2026-11-23.
- Latest linux-next listed by kernel.org: **next-20261130**. The Google Gitiles branch page still displayed next-20261127 in its cached tag list; do not infer the newer tag's contents from that stale listing.

### Mainline delta since the 2026-12-01 00:17 IST checkpoint

The previous checkpoint compared the latest published release tag with itself and missed mainline merges already present after v7.4-rc5. This checkpoint corrects that baseline: a release tag is not the same thing as the current Linus branch head.

1. **Merged mainline after v7.4-rc5 — clock/power-domain fixes:** [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d), merged 2026-11-30 21:12 UTC (2026-12-01 02:42 IST). The pull message says Qualcomm Glymur PCIe/PHY power domains now use collapse voting for shared masters; USB/USB PHY domains use retention-on to preserve configuration across suspend. Samsung Exynos changes propagate -EPROBE_DEFER from AudioSubsystem input clocks, call pm_runtime_get_sync() before using Exynos5 sub-CMU resources, and defer until the power domain is available. This is in the Linus mainline branch after the v7.4-rc5 tag; it is not in the published v7.4-rc5 release artifact.
2. **Merged mainline before the prior checkpoint but previously omitted — virtio/vhost fixes:** [95c201c4d3b7](https://github.com/torvalds/linux/commit/95c201c4d3b78d2a1f273f40b13106a566de6272), merged 2026-11-30 17:20 UTC (22:50 IST). The earlier checkpoint failed to include it because it treated the v7.4-rc5 tag as the mainline head. Relevant subchanges:
   - [b31ad78b6fc8](https://github.com/torvalds/linux/commit/b31ad78b6fc87209556621f615020fc02390f005) moves of_node_put() from virtio driver remove to unregister_virtio_device(). The OF-node reference is acquired for device registration, not per driver bind. Repeated unbinds previously consumed references the device did not own; unregistering a never-bound device could leak the reference.
   - [803b45f83129](https://github.com/torvalds/linux/commit/803b45f83129f5140c84b4fa5d8614f4a36ce6b3) makes vhost-net teardown request synchronization before worker memory is freed. A tap detach can complete zerocopy skb callbacks on a different thread after vhost worker flush, so the old assumption that stopping virtqueues was sufficient did not cover all queueing producers.
3. **Merged mainline release boundary:** v7.4-rc5 remains the latest published mainline tag in the kernel.org index. The above merges are branch commits after that tag and must not be described as included in the v7.4-rc5 release.
4. **No newer published linux-next tag than next-20261130 was listed** by kernel.org at this checkpoint.

### Proposed/review: ACPI ARM64 static-table IRQ mapping deferral

The [RFC v2 0/9 series](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html), posted 2026-11-30 by Lorenzo Pieralisi, remains **proposed/review**, not merged mainline or released functionality.

The problem statement: ACPI static-table devices such as SMMUs, MPAM and MMIO timers can be created with GSI resources before the relevant IRQ domain exists. With GICv5 interrupt-wiring-block (IWB) domains, the controller's IRQ domain may only appear when the IWB driver probes. The RFC proposes returning -EPROBE_DEFER from acpi_register_gsi() when no matching domain exists and exposing the IRQ through standard platform_get_irq*() paths for static firmware nodes. The author reports GICv5 FVP testing with MMIO timer, SBSA watchdog and SMMUv3 IRQ routing; this is submitter-reported RFC testing, not mainline CI. The RFC must not be treated as a merged API.

### 3–8 item upstream briefing

1. **Merged mainline, post-rc5 — Exynos AudioSubsystem clock deferral:** propagate -EPROBE_DEFER from input clocks so the clock provider does not register a partially described mux tree.
2. **Merged mainline, post-rc5 — Exynos sub-CMU power sequencing:** runtime-resume the device before accessing its clock-controller resources and defer until the power domain is available.
3. **Merged mainline, post-rc5 — Qualcomm Glymur shared power domains:** use collapse voting for shared PCIe/PHY domains and retention-on for USB/PHY domains so one consumer does not destroy configuration needed by another or by resume.
4. **Merged mainline, pre-checkpoint correction — virtio OF-node lifetime:** pair the OF-node reference with device registration/unregistration rather than driver bind/unbind.
5. **Merged mainline, pre-checkpoint correction — vhost worker teardown:** synchronize external queueing producers as well as the worker thread before freeing worker state.
6. **Proposed/review — ACPI static-table IRQ deferral:** a late-created IRQ domain can be a supplier dependency for a platform device; the RFC aims to make platform_get_irq*() retryable.
7. **Release status:** mainline 7.4-rc5, stable 7.3.7, LTS 6.18.66/6.12.120 and linux-next next-20261130 remain the latest versions listed by kernel.org at the checkpoint.

### Evidence-backed trend observations

1. **Supplier readiness is a cross-framework probe contract.** The Exynos clock fixes and ACPI IRQ-domain RFC both show that clocks, power domains and interrupt domains can appear after consumers are enumerated. Correct -EPROBE_DEFER propagation is necessary; busy-waiting or treating every error as optional absence hides ordering defects.
2. **Power-domain ownership is not always exclusive.** Qualcomm Glymur's collapse-voting changes document shared PCIe domains and retention requirements for USB configuration. Drivers must understand shared masters and boot-firmware state rather than assuming a consumer can unilaterally power off a block.
3. **Firmware-node references belong to the object that acquired them.** The virtio fix moves OF-node release from driver unbind to device unregister. This is a concrete device-lifetime correction and a useful review rule for platform/firmware enumeration.
4. **Teardown must quiesce every producer, not just the primary worker.** The vhost fix shows a detach path can queue work from an external thread after a worker flush. Platform drivers should similarly account for IRQ, DMA completion, firmware callbacks, user requests and workqueue producers.

### Validation and provenance limitations

- Release state was checked against kernel.org; linux-next tag status was checked against the official index and the Gitiles mirror (whose tag listing lagged the official index).
- Mainline merge messages and diffs were inspected through the GitHub torvalds/linux mirror. Direct git.kernel.org object access was unavailable.
- The ACPI IRQ deferral series is RFC v2 and was not applied or built.
- Lesson 16's external module compiled with W=1 against 6.12.107 headers on a 6.18.64 host. It was not loaded. The DT example was not compiled/schema-validated because dtc/dt-schema were unavailable; Sparse was unavailable.
- No v7.4-rc5 full build, arm64 build, QEMU boot, real probe/deferred-probe run, runtime PM, MMIO, IRQ, DMA or hardware validation was performed.

### Next checkpoint

Compare against the latest Linus mainline merge after 19cc08c1a6a6 and kernel.org's next listed linux-next tag. Continue with **Lesson 17 — Interrupt Subsystem: IRQ Domains, irqchip, Threaded IRQs, MSI/MSI-X, Affinity, Ordering and Safe Teardown**.


---

## Checkpoint — 2026-12-01 22:16 IST (Lesson 17: IRQ domains, threaded IRQs and MSI/MSI-X)

### Release and integration state

The [official kernel.org index](https://www.kernel.org/) was checked at 2026-12-01 22:16 IST:

- Mainline release tag: **7.4-rc5** (2026-11-29).
- Stable: **7.3.7** (2026-11-30).
- LTS: **6.18.66**, **6.12.120**, **6.6.163**, **6.1.193**.
- **5.15.227** and **5.10.276** are marked EOL (2026-12-01).
- Latest linux-next tag listed: **next-20261201**.

The official linux-next browse link returned HTTP 403 during this run. The tag is confirmed by the kernel.org index, but its commit contents were not independently inspected.

### Mainline delta since the 2026-12-01 05:12 IST checkpoint

The previous checkpoint recorded Linus mainline head [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d). The current torvalds/linux GitHub mirror's master branch still points to that exact commit (committer timestamp 2026-11-30 21:12:04 UTC). **No newer mainline commit or merge was visible after the previous checkpoint.**

The following IRQ-related changes are already merged in mainline/v7.4-rc5 and are included as relevant source evidence, not as new post-checkpoint deltas:

1. **Merged mainline — GPIO IRQ teardown series:** [merge 3852adbb0111](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a), dated 2026-11-27 18:47 UTC. The pull message lists GPIO character-device locking/resource fixes, shared GPIO proxy teardown ordering, gpio-davinci lifetime/controller fixes and related driver corrections.
2. **Merged mainline — proxy/parent IRQ ordering:** [1f7d535465a5](https://github.com/torvalds/linux/commit/1f7d535465a5568187cbdfec3beb734bfb5e5015) removes shared GPIO proxies before freeing parent-controller IRQs. The commit message describes a double-free race when proxy release and parent chip removal interleave.
3. **Merged mainline — IRQ release serialization:** [93552fdc4a40](https://github.com/torvalds/linux/commit/93552fdc4a400ed2742f57502c42439a4b7da293) changes chip-removal ordering so character-device users release their IRQ actions before remaining parent IRQs and mappings are removed.
4. **Merged mainline — avoid a second free:** [dceb3a75ee33](https://github.com/torvalds/linux/commit/dceb3a75ee3300d98ecc6d1bfd1b45ef14fb5a13) prevents a userspace line-release path from freeing an IRQ again after gpiochip removal has already freed it.
5. **Merged mainline — irqchip resource/retrigger correctness:** [65cac1217004](https://github.com/torvalds/linux/commit/65cac1217004da03c3d2418bd7a7fda038117809), merged 2026-11-01, fixes wired MSI descriptor cleanup in irq-msi-lib and RISC-V IMSIC hardware retrigger reporting.

### Proposed/review

- **ACPI ARM64 static-table IRQ mapping deferral:** [RFC v2 0/9](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html), posted 2026-11-30. It proposes retryable IRQ mapping when a GICv5 interrupt-wiring-block domain appears after static ACPI-described devices. The author reports FVP testing, but this remains proposed/review and is not released functionality.
- **AI-assisted kernel engineering signal:** [UVC quirk sorting v3](https://lore-kernel.gnuweeb.org/linux-media/20261201-uvc-sorted-v3-0-a68b2f3afb08%40chromium.org/), posted 2026-12-01, says an LLM helped derive a regular expression for a device quirk group. This is one proposed/review patch-series example, not sufficient evidence of a broad trend.

### 3–8 item upstream briefing

1. No mainline merge after the previous checkpoint; mainline head remains 19cc08c1a6a6.
2. Kernel.org lists mainline 7.4-rc5, stable 7.3.7 and linux-next next-20261201.
3. LTS 6.18.66 and 6.12.120 are current; 5.15.227 and 5.10.276 are marked EOL.
4. The v7.4-rc5 GPIO pull includes multiple IRQ-action and chip-removal lifetime fixes.
5. The GPIO series demonstrates why child proxy release, userspace line requests, parent IRQ actions and irqdomain mappings must be serialized.
6. The November 1 irqchip pull fixed both wired MSI descriptor lifetime and RISC-V IMSIC retrigger reporting.
7. The ACPI IRQ-domain deferral series is still an RFC; it must not be treated as merged.
8. The UVC LLM-assisted regex example is a single review-stage signal; no AI-kernel-engineering trend is claimed.

### Evidence-backed engineering observations

1. **IRQ teardown is an ownership problem.** The GPIO series contains multiple fixes across proxy removal, notifier ordering, IRQ action release and double-free prevention. A virq mapping, irqaction, userspace request and parent chip have distinct lifetimes.
2. **Quiesce the device before synchronizing software.** synchronize_irq() drains in-flight handlers but does not stop a peripheral from asserting a new event. Mask the device source first and stop DMA/firmware producers independently.
3. **MSI descriptor lifetime and hardware retrigger are separate contracts.** Controller resource cleanup and delivery/retrigger semantics need independent tests.
4. **End-to-end latency crosses IRQ and scheduler boundaries.** A short hardirq does not guarantee a prompt threaded handler or userspace wakeup; correlate IRQ entry/exit with sched_wakeup/sched_switch.

### Validation and provenance limitations

- kernel.org release and linux-next tag state were read from the official index.
- Linus mainline head was checked through the torvalds/linux GitHub mirror; it remains 19cc08c1a6a6.
- linux-next browse returned HTTP 403; direct git.kernel.org objects and the current tip/irq branch were unavailable.
- GPIO merge messages and commit diffs were inspected. The ACPI IRQ RFC remains proposed/review.
- Line-level git blame was not available through the connected GitHub actions in this run; source archaeology uses merge messages, commit diffs and linked review evidence instead.
- Lesson 17's external module compiled with W=1 against 6.12.107 headers on a 6.18.64 host and was not loaded. The userspace model passed six checks and six consecutive runs. No actual irqdomain, irqchip, MSI-X, CPU-affinity, PREEMPT_RT, arm64 or hardware test was performed.

### Next checkpoint

Compare against the next kernel.org linux-next tag and the next Linus mainline merge after 19cc08c1a6a6. Continue with **Lesson 18 — Clocks, Resets, Regulators, Runtime PM, System Sleep and Device Power Sequencing**.


---

## Checkpoint — 2026-12-01 23:15 IST (Lesson 18: clock, regulator, reset and PM lifecycle)

### Release and integration state

The [official kernel.org index](https://www.kernel.org/) was rechecked at 23:15 IST:

- Mainline release candidate: **7.4-rc5** (2026-11-29); stable **7.3.7** (2026-11-30).
- Longterm: **6.18.66**, **6.12.120**, **6.6.163**, **6.1.193**.
- **7.2.15**, **5.15.227** and **5.10.276** are marked EOL.
- Latest linux-next listed: **next-20261130** (2026-11-30).

**Correction to the 22:16 checkpoint:** it recorded linux-next next-20261201. The current official kernel.org index lists next-20261130. The Gitiles mirror confirms tag object c38c0dcbcf0d701aa9775b6cdfeb219050efde8c pointing to commit 253f86660c1f882fbf554db5eaa34bc5d66dc7e8 (“Add linux-next specific files for 20261130”). No next-20261201 tag was found; next-20261130 is the verified snapshot.

### Mainline delta since 22:16 IST

The previous checkpoint recorded Linus mainline head [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d). The current torvalds/linux mirror still returns that commit as newest. **No newer mainline merge was visible after 22:16 IST.** The following are relevant current evidence, not new post-checkpoint deltas.

1. **Merged mainline after the v7.4-rc5 tag — clock/power-domain fixes:** [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d), merged 2026-11-30 21:12 UTC.
   - Qualcomm Glymur adds collapse voting for PCIe/PHY domains shared with other masters, including domains enabled by boot firmware, and changes USB/USB PHY GDSCs to RET/ON to preserve configuration across suspend.
   - Samsung Exynos propagates -EPROBE_DEFER from AudioSubsystem input clocks, runtime-resumes Exynos5 sub-CMU before register access, and defers until power domains are available.
   - **Call path:** platform clock-provider probe → supplier clock/power-domain readiness → runtime resume → clock-controller register access; domain transitions remain provider/genpd-owned.
   - **Impact:** avoids unilateral collapse of shared PCIe/PHY domains, preserves USB context and prevents a clock provider from accessing resources before its PM domain is ready.
   - **Backport/compatibility:** only with matching Qualcomm/Samsung provider code and platform description. Do not copy GDSC collapse/retention flags to unrelated SoCs.
   - **Regression/validation:** verify PCIe link training with concurrent masters, USB resume/configuration, Exynos deferred-probe completion and repeated PM cycles. This repository lab did not exercise those SoCs.

2. **Released mainline v7.4-rc5 — PM fixes:** [2cf42c49089d](https://github.com/torvalds/linux/commit/2cf42c49089d09e6b2a1dc35186f15721fe18c9c), from Rafael Wysocki's pm-7.4-rc5 pull.
   - **Old:** intel_pstate resume used a lock that could produce lockdep ordering warnings after a cpufreq-core change; CPU-online could retain stale cpuinfo.max_freq after HWP/turbo state changed while offline.
   - **New:** a dedicated power_ctl_update_lock serializes MSR power-control updates; CPU-online refreshes cpuinfo.max_freq while the policy write lock is held.
   - **Call path:** system resume → intel_pstate_resume(); CPU hotplug online → intel_pstate_cpu_online() → refresh CPU capability/frequency information.
   - **Impact/backport:** system resume and CPU-hotplug must preserve lock order and policy state. Backport only against matching intel_pstate/cpufreq context.
   - **Evidence/validation:** maintainer pull describes the lockdep regression and stale frequency state. This lesson did not test intel_pstate or CPU hotplug.

3. **Proposed/review — PM clock prepare-reference release:** [v2 cover letter](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07280.html), [patch 1/2](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07235.html), [patch 2/2](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/07257.html), posted 2026-11-10.
   - **Old:** pm_clk keeps a prepare reference from clock acquisition until entry removal. Prepare references propagate to parents, so a leaf can pin an ancestor such as Qualcomm RPM XO while all consumers are runtime/system suspended.
   - **Proposed:** for non-IRQ-safe devices, release the prepare reference across runtime suspend; retain atomic-safe behavior for IRQ-safe devices. Patch 1 derives lock selection from pm_runtime_is_irq_safe(); patch 2 unprepares on suspend.
   - **Call path:** pm_clk_suspend()/pm_clk_resume() in drivers/base/power/clock_ops.c, clock prepare/enable operations and device runtime-PM context.
   - **Impact/risk:** may reduce ancestor clock residency, but lock/context rules must remain correct. IRQ-safe devices cannot use a prepare operation that sleeps.
   - **Review evidence:** Rafael J. Wysocki's [2026-11-10 reply](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2611.1/08745.html) asks authors of related clock_ops.c changes to inspect each other's changes and provide feedback. No merged commit or linux-next inclusion was found at this checkpoint.
   - **Classification:** proposed/review only, not v7.4-rc5 functionality and not a backport candidate.

4. **linux-next integration snapshot:** [next-20261130 tag](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next.git/%2B/refs/tags/next-20261130) is confirmed by tag object and commit. It is integration/testing material, not a released kernel. Tag metadata was inspected; detailed Next/Trees and merge.log endpoints were not fully retrieved, so no specific PM patch is claimed to be present there.

### Concise upstream briefing

1. No new Linus mainline merge after 22:16 IST; head remains 19cc08c1a6a6.
2. Kernel.org lists mainline 7.4-rc5 and stable 7.3.7.
3. Current LTS releases are 6.18.66, 6.12.120, 6.6.163 and 6.1.193; 7.2.15, 5.15.227 and 5.10.276 are marked EOL.
4. kernel.org lists linux-next next-20261201; its tag browse endpoint returned 403, so no per-patch next-20261201 claim is made.
5. The merged clock/power pull provides Qualcomm shared-domain and Samsung Exynos supplier-ordering examples.
6. The v7.4-rc5 PM pull fixes intel_pstate resume locking and CPU-online max-frequency refresh.
7. The PM clock prepare-reference v2 series remains proposed/review; do not treat it as merged behavior.
8. No new AI-assisted kernel-engineering evidence was found since the prior checkpoint; the earlier single UVC review example remains a single signal, not a trend.

### Evidence-backed engineering observations

1. **Supplier readiness is register-access correctness.** Exynos clock-provider changes show that a consumer/provider must wait for input clocks and power-domain readiness; -EPROBE_DEFER is a dependency signal, not a reason to busy-wait.
2. **Shared power-domain ownership needs provider-level voting/retention.** Qualcomm changes multiple PCIe/PHY and USB/PHY GDSCs. This is evidence for the specific Glymur domains; do not generalize exact flags to other SoCs.
3. **Clock reference lifetime and PM callback context are coupled.** The proposed pm_clk series documents how prepare references pin ancestors and why IRQ-safe devices require atomic-safe operations. This is a review-stage design discussion, not a released change.
4. **System resume correctness includes lock ordering and state refresh.** The v7.4-rc5 intel_pstate pull demonstrates that CPU-hotplug and resume can expose stale policy data or lockdep regressions.

### Source archaeology and validation limits

- The 19cc merge message/diff were inspected through the torvalds/linux GitHub mirror. The 2cf42 PM merge message/diff and Rafael Wysocki's pull context were inspected.
- The PM clock v2 cover letter, both patch diffs and maintainer reply were inspected. No merge was found.
- The linux-next tag object was confirmed through the Gitiles mirror. Detailed merge.log/Next/Trees retrieval was incomplete; no per-patch linux-next claims are made.
- Line-level git blame was not available through the connected GitHub actions. Commit history, merge messages, source diffs and mailing-list review evidence were used instead.
- Lesson 18 model passed 17 assertions and six additional consecutive runs. Its module compiled with W=1 against 6.12.107 headers, but was not loaded on the 6.18.64 host. No actual clock, regulator, reset, genpd, runtime-PM callback, system sleep, wake IRQ, DMA, audio, PCIe, arm64 or hardware validation is claimed.

### Next checkpoint

Compare against the next official kernel.org linux-next tag and next Linus mainline merge after 19cc08c1a6a6. Continue with **Lesson 19 — PCI/PCIe Architecture, Enumeration, Configuration Space, BARs, AER, Reset and Recovery**.


---

## Follow-up mainline audit — 2026-12-01 23:15 IST (supersedes the earlier no-delta statement)

The previous 22:16 checkpoint recorded mainline head 19cc08c1a6a6, but that scan was incomplete. Current torvalds/linux history shows three merges timestamped 21:39–22:11 IST that were already in the branch by 22:16 but were missed, plus [MM fix 693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790) at 22:29 IST, after the checkpoint. Current mainline head is 693c2e04e3f1.

### New/previously missed merged mainline changes

1. **PM-domain fixes pull — [1ec0c4729b0d](https://github.com/torvalds/linux/commit/1ec0c4729b0d5827e0f1049295333cd07d8bf968)** (2026-12-01 22:11 IST; merged before the 22:16 checkpoint but missed by its scan). The pmdomain-v7.4-rc2 pull includes:
   - [genpd/device-link lifetime fix e279833a5362](https://github.com/torvalds/linux/commit/e279833a5362089b65aa512299782fccfc66e1ea): genpd_free_data() waits for pending device-link removals before dropping genpd->dev; freed state arrays and state_count are cleared.
   - [MediaTek MT8183 audio fix 837951cb3655](https://github.com/torvalds/linux/commit/837951cb36555651c5693ba6302c76724fc68b3d): mark the audio domain KEEP_DEFAULT_OFF because firmware may leave it partially on and genpd can mistake that for a fully initialized state; force a real off/on cycle. The patch comment ties this to silent audio after premature sync_state.
   - [Rockchip rollback fix faa6cd23f626](https://github.com/torvalds/linux/commit/faa6cd23f6269990b09ec63849239aae5cdb238b): if leaving idle mode fails during power-on, re-enter idle and call the low-level power-off path while PMU transition resources are held, avoiding a partially powered domain and preserving saved QoS state.
   - [Qualcomm RPMhPD fix 89625a08484d](https://github.com/torvalds/linux/commit/89625a08484d9f671ad76c7ec7c345edad301885): gfx and gmxc are exempted from the pre-sync_state maximum-corner clamp so their early votes use the normal active/sleep corner mapping.
   - The same pull fixes provider probe/remove leaks and reference accounting across Samsung, Renesas, i.MX, MediaTek and Rockchip: node references, notifier cleanup, successful-clock-only put, regulator supply ownership and failed-probe rollback.
   - **Call paths:** genpd provider remove → genpd_free_data() → wait for device-link removal → put genpd device; MT8183 provider initialization/sync_state → default-off policy → full power cycle; Rockchip genpd power_on → leave idle → rollback on failure; RPMhPD corner aggregation before/after sync_state.
   - **Hardware impact:** provider/consumer lifetime safety, deterministic MT8183 audio-domain initialization, transactional Rockchip power-on and correct early Qualcomm graphics-domain voting.
   - **Backport/compatibility:** provider-specific. Backport matching provider code and SoC data together; do not copy KEEP_DEFAULT_OFF, corner exceptions or rollback helpers to unrelated SoCs.
   - **Regression/validation:** race device-link add/remove with genpd provider unbind; cold-boot MT8183 with firmware leaving the audio domain partially on and verify a full off/on; inject Rockchip idle-request failures and verify rollback/QoS; exercise Qualcomm gfx/gmxc votes before sync_state. No hardware validation was performed by this lesson.

2. **LSM copy-up credential cleanup — [6f459d73d653](https://github.com/torvalds/linux/commit/6f459d73d653ad8c9dd2051be19a4b8b0c279886)** (2026-12-01 21:43 IST; missed by the previous scan). security_inode_copy_up() now releases credentials allocated by an earlier LSM hook and resets the output pointer to NULL if a later hook fails.
   - **Call path:** overlayfs copy-up → security_inode_copy_up() → stacked LSM hooks → cleanup on later-hook error.
   - **Impact:** prevents a credential reference leak on partial success/error.
   - **Backport/validation:** keep the output-pointer contract and surrounding hook semantics together; test an early allocating hook followed by a failing hook with refcount/leak checking. No runtime LSM test was performed.

3. **SELinux XFRM/audit fixes — [f3d1ce2b6ac3](https://github.com/torvalds/linux/commit/f3d1ce2b6ac3398b0fb33a58402f1ab20a95e0a9)** (2026-12-01 21:39 IST; missed by the previous scan).
   - XFRM context allocation rejects lengths that cannot fit ctx_len after adding the NUL terminator.
   - Network audit initialization sets sport/dport to zero before later population.
   - **Call paths:** SELinux XFRM user-context allocation → length validation; network audit initialization → packet/socket fields → AVC record.
   - **Impact/backport:** prevents length truncation/overflow and uninitialized audit fields; backport with the matching ctx_len type/helper. Validate boundary lengths around PAGE_SIZE/type_max and audit paths without a socket. No SELinux/XFRM runtime test was performed.

4. **kvmalloc IRQ-context guard — [693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790)** (2026-12-01 22:29 IST; genuinely after the 22:16 checkpoint).
   - **Old:** kvmalloc() could fall back to vmalloc() after a kmalloc attempt even with GFP_ATOMIC. vmalloc uses internal locks that are unsafe if the caller already holds a spinlock usable in hard/soft IRQ context.
   - **New:** __kvmalloc_node_noprof() checks irqs_disabled() or in_interrupt() before the vmalloc fallback and returns NULL instead of entering the unsafe path.
   - **Call path:** kvmalloc()/kvmalloc_node() → __kvmalloc_node_noprof() → kmalloc attempt → vmalloc fallback guard.
   - **Impact:** GFP_ATOMIC does not make every kvmalloc fallback safe in interrupt-disabled context; large allocations can now fail rather than entering an unsafe vmalloc path. Callers must handle NULL and avoid large kvmalloc allocations in IRQ context.
   - **Backport/risk/validation:** the commit fixes the non-blocking vmalloc support introduced by Fixes c6307674ed82. Backport with that context; audit callers that expect large kvmalloc success with GFP_ATOMIC. Validate hard-IRQ/softirq/IRQ-disabled call sites under lockdep and process-context fallback. This repository lab did not test the kernel allocator.

### Updated concise briefing

1. Mainline head is 693c2e04e3f1; the previous 22:16 scan missed three earlier merges and the 22:29 MM fix.
2. PM-domain pull 1ec0c4729b0d: genpd/device-link lifetime, MT8183 silent-audio initialization, Rockchip power-on rollback, Qualcomm RPMhPD sync_state and provider cleanup.
3. LSM merge 6f459d73d653: release partially created copy-up credentials if a later hook fails.
4. SELinux merge f3d1ce2b6ac3: XFRM context-length boundary and audit-port initialization.
5. MM commit 693c2e04e3f1: block unsafe vmalloc fallback from kvmalloc in interrupt-disabled contexts.
6. Kernel.org still lists mainline 7.4-rc5, stable 7.3.7, current LTS releases and linux-next next-20261201.
7. The next-20261201 browse endpoint returned 403; its tree contents are not independently verified.
8. The PM clock prepare-reference v2 series remains proposed/review; mainline status is not merged. linux-next inclusion is unverified because the latest snapshot cannot be browsed.

### Updated evidence-backed observations

1. **Genpd/device-link object lifetime is a recurring correctness boundary.** The new genpd_free_data() wait-before-put fix aligns with earlier device-link and child-object teardown fixes in UFS/GPIO drivers. Provider objects must outlive asynchronous link-removal work that still references them.
2. **SoC audio power-domain initialization is firmware-state-sensitive.** Exynos AudioSubsystem supplier deferral in 19cc08c1a6a6 and MT8183 KEEP_DEFAULT_OFF in 837951cb3655 both address audio bring-up assumptions around clock/domain readiness and bootloader state. This is evidence across two SoC implementations, not a universal sequence.
3. **Provider power transitions need transactional rollback.** The Rockchip rollback fix and earlier Qualcomm collapse/retention changes show that failed transitions/shared-domain assumptions must not leave hardware and genpd state divergent.
4. **Allocation flags do not override implementation context constraints.** The kvmalloc fix demonstrates that GFP_ATOMIC cannot make a vmalloc fallback safe while hard/soft IRQs are disabled. Audit the allocation call path, not only GFP flags.

### Updated validation and source-archaeology limits

- The pmdomain, LSM and SELinux merge messages/diffs and the kvmalloc fix were inspected through the torvalds/linux GitHub mirror; exact subcommits are linked above.
- The pmdomain provider diffs were inspected for genpd lifetime, MT8183 audio state, Rockchip rollback and Qualcomm RPMhPD corner handling.
- No full v7.4-rc5 build or hardware validation was performed for these upstream changes. Lesson 18's local lab validates only its userspace state model and compile-only illustrative module.


---

## Checkpoint 2026-12-02 00:14 IST — Lesson 19 PCI/PCIe run

### Release and tree status

Official [kernel.org release index](https://www.kernel.org/) at this checkpoint lists:
- Mainline: **7.4-rc5** (2026-11-29)
- Stable: **7.3.7** (2026-11-30)
- LTS: **6.18.66** and **6.12.120** (2026-11-30), **6.6.163** and **6.1.193** (2026-11-23)
- **5.15.227** and **5.10.276** are marked EOL (2026-12-01)
- Latest listed linux-next: **next-20261201** (2026-12-01)

The linux-next browse endpoint returned HTTP 403 in this run. The tag/date are confirmed by kernel.org; the tree contents and per-commit linux-next integration are not independently verified.

The previous repository checkpoint is 2026-12-01 23:15 IST with Linus mainline head **693c2e04e3f1**. A fresh GitHub mainline commit search still returned 693c2e04e3f1 as the newest visible commit. **No new mainline merge after the previous checkpoint was identified.** Do not report the already-recorded PM-domain, LSM, SELinux or kvmalloc merges as new.

### PCI v7.4 baseline selected for Lesson 19 — merged mainline, not a new delta

The [PCI v7.4 pull request](https://lkml.iu.edu/2610.2/14881.html) was merged by [17bb0e2f6c8043f70a693a5f3797471cbed354c8](https://github.com/torvalds/linux/commit/17bb0e2f6c8043f70a693a5f3797471cbed354c8) on 2026-10-24 and is part of the v7.4-rc5 source baseline. The pull contains 139 commits. It is not a post-23:15 delta; it is the current PCI implementation baseline and provides important source archaeology for this lesson.

Selected changes and impact:

1. **VMD DMA-write/MSI ordering errata — merged mainline.** [Meteor Lake MTL016, 7307899e](https://github.com/torvalds/linux/commit/7307899e381cb0c16245793a4adde7491d73a2b3) and [Arrow Lake ARL004, 2c88c2dc](https://github.com/torvalds/linux/commit/2c88c2dc18528489b403fe95741f5731e292f7ba). The commit message documents that the VMD may deliver a child MSI before the child's posted DMA writes containing an NVMe completion entry have reached memory. The VMD handler then demultiplexes to a child handler that sees no completion; block I/O is recovered only after timeout/polling. The workaround captures the initiating child configuration address and performs a child config read before dispatch. A read terminating at the VMD itself did not order against the child's writes. The change is specific to affected VMD IDs; it is not a generic reason to add delays or dummy reads to all MSI handlers. The Meteor Lake commit reports measurements on an affected laptop; those are submitter/commit-message results, not this repository's hardware test.

2. **Qualcomm Root Port link-down outbound blocker — merged mainline.** [967a73293ae5](https://github.com/torvalds/linux/commit/967a73293ae5f57af68e815942078e110c1f6d08). Old behavior allowed software to continue accessing downstream BAR/config space after link-down; accesses could fail to complete and create a Completion Timeout AER storm. The driver programs read/write outbound blocker ranges during supported IP revision post-init and enables the blocker in the link-down IRQ thread. A per-controller mutex serializes this with Root Port reset because reset reinitializes the same control register. Hardware impact is limited to Qualcomm controller revisions whose global IRQ can signal link-down. Backport only with matching IP-revision hooks/register definitions. Validate link-down, concurrent AER reset, blocker reprogramming and resume on the target SoC.

3. **MPS saved-state consistency — merged mainline.** [581cf67cb6f6](https://github.com/torvalds/linux/commit/581cf67cb6f66eabc6bcd7f61dd64b2559270507). Previously **pcie_set_mps()** changed the live Device Control register but not the PCI core's saved copy. A Root Port reset/recovery could restore an older, larger MPS than the endpoint below it, allowing malformed TLPs. The fix updates saved Device Control when MPS changes. Backport with the saved PCIe capability-state layout and reset flow; validate hot-add, pci=pcie_bus_safe, Root Port reset and endpoint MPSS combinations.

4. **P2PDMA provider lifetime and mapping teardown — merged mainline.** [PCI/P2PDMA RCU teardown fix 1b82c6657e95](https://github.com/torvalds/linux/commit/1b82c6657e957f598b6e19e045e0bbd5cb370083), included in [P2PDMA branch merge 1ce77df1f9a5](https://github.com/torvalds/linux/commit/1ce77df1f9a500ada1a19ff3b191dbcef6b9056d). The merge also corrects **pci_p2pdma_add_resource()** failure unwinding so BAR mappings are not removed while another registration is still using them. The P2PDMA provider pointer is cleared and RCU readers are synchronized before freeing state. This is relevant to FPGA/GPU/NVMe peer transfers: provider remove must revoke importer mappings and wait for readers before BAR-backed memory disappears.

5. **Endpoint NTB MSI-X selection — merged mainline.** [a5401ce3ab23](https://github.com/torvalds/linux/commit/a5401ce3ab2356b7861f53d09205008b7a49d57e). The endpoint function previously ignored the peer's MSI-X selection and raised MSI even when the host had configured MSI-X. The result could be an invalid MSI address, IOMMU faults and missing doorbell interrupts. The fix records the selected type, configures MSI-X table/PBA in the endpoint config BAR and raises the selected interrupt type. Validate both MSI and MSI-X, table/PBA sizing, IOMMU mappings and doorbell/link-event delivery.

6. **SoC controller integration examples — merged mainline.** The same pull contains [i.MX95 MPLLB bandwidth tuning 5a642c81b31b](https://github.com/torvalds/linux/commit/5a642c81b31bbd426edceb071ba50839c225220a), Renesas Gen4 controller/PM support, i.MX suspend-poweroff sequencing, Qualcomm link-down handling, MediaTek 64-bit translation-window truncation correction and DesignWare iATU fixes. These are controller/SoC-specific changes, not generic PCI-core settings. Backport with matching controller revision and firmware/DT binding. Validate link training, resource translation, suspend/resume and error recovery on the named platform.

### Proposed/review context — PCI Live Update roadmap

The [PCI core Live Update roadmap RFC](https://lkml.iu.edu/hypermail/linux/kernel/2610.0/02659.html) describes staged work for preserving VFIO-assigned devices across kexec. It says base PCI core support was applied to a liveupdate tree for 7.4, while saved-capability-state indexing, P2P preservation, ATS/PASID and SR-IOV work were separate future series with tentative targets. This is a roadmap, not proof that all those features are merged or released. No later status change was verified in this run.

### Trend observations (interpretation, not a single-commit claim)

1. **PCIe error containment and recovery are tightly coupled to access blocking and state restoration — high confidence.** Qualcomm link-down blocker, MPS saved-state repair, BAR restoration after D3hot in the same pull and AER/Root Port reset flows all show that recovery is more than toggling PERST#. Validate the full hierarchy and saved state.
2. **DMA completion visibility is a cross-layer contract — medium/high confidence.** Two VMD generations have documented MSI-ordering errata, while PCI documentation describes normal MSI ordering guarantees. The lesson is to identify the actual requester/bridge path and hardware erratum; do not generalize the workaround.
3. **PCIe peer/endpoint functionality requires explicit interrupt and lifetime ownership — high confidence.** P2PDMA RCU teardown and VNTB MSI-X selection both fix cases where address/interrupt mappings outlived or mismatched the owning provider/peer.
4. **SoC PCIe controller integration remains highly platform-specific — high confidence.** The v7.4 PCI pull spans DesignWare, Qualcomm, i.MX, Renesas, MediaTek, Rockchip, Xilinx and other controllers, with distinct PHY, iATU, reset, power and link quirks. Keep generic PCI-core behavior separate from controller-specific workarounds.
5. **AI-assisted patching is visible but not a standalone trend conclusion — low confidence.** The MPS and VMD commits include Assisted-by: LLM; normal maintainer review, source evidence and platform testing remain decisive. Two acknowledgements in one pull are an emerging signal, not proof of a general adoption rate.

### Source archaeology and validation limits

- The PCI pull request, merge message, exact subcommits and diffs were inspected through the public LKML archive and torvalds/linux GitHub mirror.
- v7.4-rc5 source was inspected for **pci_host_probe()**, scan/setup, function-driver probe/remove, DesignWare host initialization, AER recovery, PCI reset and the PCI/AER documentation.
- Line-level **git blame** was not available through the connected GitHub actions; commit messages, merge messages, source and diffs were used instead.
- No new mainline merge after 2026-12-01 23:15 IST was identified. linux-next tag/date is known but its browse endpoint returned 403, so no linux-next patch status is asserted.
- Lesson 19's lab is a userspace model plus read-only sysfs observation. No PCIe hardware, AER injection, reset, link retraining, DMA, IOMMU or P2PDMA test was performed.

### Next checkpoint

Compare against the next official kernel.org release/RC and linux-next tag, then inspect Linus mainline merges after 693c2e04e3f1. Continue with **Lesson 20 — USB 3.x, xHCI, URBs, Endpoints, DMA Rings, Interrupts, Runtime PM and Teardown**.


---

## Checkpoint 2026-12-02 12:16 IST — Lesson 20 USB/xHCI run

### Release and integration-tree status

Official [kernel.org release index](https://www.kernel.org/) at this checkpoint lists:

- Mainline: **7.4-rc5** (2026-11-29)
- Latest stable: **7.3.7** (2026-11-30)
- LTS: **6.18.66** and **6.12.120** (2026-11-30); **6.6.163** and **6.1.193** (2026-11-23)
- **5.15.227** and **5.10.276** are marked EOL (2026-12-01)
- Latest listed linux-next: **next-20261201** (2026-12-01)

The official index is [here](https://www.kernel.org/). Its linux-next browse link returned HTTP 403 during this run. The public Gitiles mirror still showed next-20261127 as its newest visible tag, so that mirror is stale relative to the official index. **The next-20261201 tag/date is confirmed; its individual tree contents and USB patch integration are not independently verified.**

### Linus mainline scan

The latest visible commit from a fresh GitHub commit query for torvalds/linux is **693c2e04e3f1** — [mm: kvmalloc: Bail if called with soft or hard IRQs disabled](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790), committer timestamp 2026-12-01 16:59:52 UTC (22:29 IST).

The previous repository checkpoint (2026-12-02 00:14 IST) already recorded the same mainline head. **No new Linus mainline merge after that checkpoint was identified. No material mainline delta for this run.** Do not relabel the earlier PM-domain, LSM, SELinux or kvmalloc changes as new.

### USB subsystem baseline selected for Lesson 20 — merged mainline, not a new delta

The [USB/Thunderbolt fixes pull request for v7.4-rc4](https://lkml.iu.edu/hypermail/linux/kernel/2611.2/00991.html) was merged by [f11fe7603df07fbb9fa02b0d385c1696c87a6dab](https://github.com/torvalds/linux/commit/f11fe7603df07fbb9fa02b0d385c1696c87a6dab). The pull contains 45 commits, including xHCI, DWC3, USB serial, Type-C and gadget fixes. The following selected changes are already in the v7.4-rc5 source baseline and predate the 00:14 IST checkpoint.

1. **xHCI giveback/EP0 cleanup after disconnect — [6895dbdc19d9](https://github.com/torvalds/linux/commit/6895dbdc19d927a2872bd4f111e1911874d5dce4), merged mainline.**
   - **Old:** endpoint recovery was skipped after root-port disconnect and the code assumed all URBs/endpoints would be discarded. Some HID devices briefly disconnect during multi-interface enumeration but usbcore can resuscitate the same usb_device/xHCI virtual device/EP0. Halted TDs could remain unreturned; class-driver probe then waited through control-transfer timeouts.
   - **New:** cancel/give back TDs on disconnected endpoints, clean EP0 for reuse after brief disconnect, and reject new URBs on endpoints marked for drop.
   - **Call path:** xHCI transfer-event/halted-endpoint path → cancelled-TD processing/giveback → usbcore completion; xhci_urb_enqueue() rejects new work for dropped/inactive endpoints.
   - **Impact/backport:** HID enumeration, root-port hotplug and repeated bind/unbind. The commit carries stable tags and names the two earlier disconnect/recovery changes it fixes. Backport the related endpoint-state logic together; do not cherry-pick only a flag check without the TD/EP0 cleanup contract.
   - **Regression risk/validation:** test root-port and hub-attached disconnects, short disconnect during interface probe, EP0 reuse, re-enumeration and callback giveback. The commit message reports a PFU HHKB keyboard reproducer and tester results; this repository did not run that hardware test.

2. **Update xHCI port flags while polling — [bb261776d1a2](https://github.com/torvalds/linux/commit/bb261776d1a29768b8fd84eb4f42d99dafa29c93), merged mainline.**
   - **Old:** link_inactive/connected state was primarily updated on port-change events. If several changes occurred before the hub cleared previous change bits, the hub could observe the new state by polling while the xHCI private flags remained stale.
   - **New:** xhci_get_port_status() also updates the flags from current PORTSC when the hub polls, outside the port-reset state.
   - **Call path:** xhci_hub_control() → xhci_get_port_status() → internal port state update.
   - **Impact/backport:** avoids treating a recovered port as disconnected/inactive and incorrectly setting EP_DROP_PENDING on a later endpoint STALL. Keep the reset guard and PORTSC semantics with the change.
   - **Validation:** test event-driven and poll-only status, reset completion, reconnect to U0, then force an endpoint STALL and verify the endpoint is not permanently marked for drop.

3. **Endpoint budget accounting on allocation failure — [3149e8b3237f](https://github.com/torvalds/linux/commit/3149e8b3237f58d4dd440fc64c45c93404c4b064), merged mainline.**
   - **Old:** with XHCI_EP_LIMIT_QUIRK, the default control endpoint reservation was incremented before xhci_alloc_virt_device(). On allocation failure, Disable Slot cleanup had no installed virtual device from which to release the reservation.
   - **New:** decrement the reservation under xhci->lock on the allocation-failure path.
   - **Call path:** xhci_alloc_dev() → reserve default endpoint → xhci_alloc_virt_device() failure → rollback accounting → Disable Slot.
   - **Impact/backport:** repeated enumeration/allocation failure no longer leaks software endpoint capacity. Backport with the matching quirk/accounting code.
   - **Validation:** fault-inject virtual-device allocation failure on a controller with the quirk; repeat until failure and success alternate; verify num_active_eps returns to baseline.

4. **Clear stale periodic bandwidth after S4 — [d1ec1859f3b8](https://github.com/torvalds/linux/commit/d1ec1859f3b8641e3e5c5953cc7dd8e63b54339f), merged mainline.**
   - **Old:** optimized hibernation resume recreated virtual devices/TT data while root-hub bandwidth tables survived, leaving stale periodic endpoint accounting.
   - **New:** xhci_rh_bw_cleanup() clears root-hub/TT interval data and resume resets active endpoint accounting.
   - **Call path:** xHCI S4 resume → virtual-device teardown/recreation → root-hub bandwidth cleanup → new endpoint bandwidth admission.
   - **Impact/backport:** USB interrupt/isochronous endpoint allocation and USB Audio after S4. Backport with the matching resume optimization and bandwidth structures.
   - **Validation:** repeated S4 with periodic endpoints behind root hubs and transaction translators; compare bandwidth admission and isochronous stream start before/after resume.

5. **DWC3 Xilinx ZynqMP cleanup ordering — [6c6508e742b4](https://github.com/torvalds/linux/commit/6c6508e742b47539224eb18cb23f7ed5d401dcb6), merged mainline.**
   - **Old:** ZynqMP init could leave PHY powered and resets deasserted on later probe failure/remove. Devres-only cleanup would run after clock disable; device_shutdown() does not call devres_release_all().
   - **New:** register teardown with devm_add_action_or_reset(), explicitly release it before clock gating on error/remove/shutdown, and guard reset assertions according to whether the PHY path was actually initialized.
   - **Call path:** dwc3_xlnx_init_zynqmp() → register action → error/remove/shutdown → explicit action release → clocks gated.
   - **Impact/backport:** Xilinx DWC3 PHY/reset/clock ordering. The reset action must execute while its required clocks are still running; do not copy the sequence to another SoC without checking its reset/PHY contract.
   - **Validation:** inject failures after PHY/reset init, exercise remove and shutdown, and verify reset assertion occurs before clock gating. No ZynqMP hardware test was performed in this repository run.

The pull request says many small USB fixes were found by Anthropic scans. This is evidence of AI-assisted bug finding in this particular pull; it is not evidence that patches bypassed maintainer review or that a broad AI adoption rate can be inferred.

### Proposed/review — xHCI command timeout and URB teardown hang

[November 4, 2026 thread: Tear down host on Reset Endpoint and Set TR Dequeue timeout](https://lore-kernel.gnuweeb.org/linux-usb/20261104105003.3ca4a3ac.michal.pecio@gmail.com/T/).

**Classification: proposed/review, not merged in v7.4-rc5.**

- **Old behavior described by the patch:** xhci_handle_command_timeout() aborts the command ring and converts the timed-out command to a No-Op TRB, so the original command handler does not run. Stop Endpoint timeout already halts/tears down the host, but Reset Endpoint and Set TR Dequeue timeout can leave endpoint state/cancelled TDs stuck. A driver waiting in usb_kill_urb() during unbind may then wait indefinitely.
- **Proposed behavior:** handle those endpoint-command timeouts like Stop Endpoint failure: halt the controller and give back outstanding URBs via xhci_hc_died().
- **Call path:** command-ring timeout work → command type check → host halt/HC-died path → URB giveback → usbcore completion/unbind.
- **Maintainer evidence/status:** Michal Pecio questioned urgency and suggested a broader policy of halting the controller on most command timeouts other than Address Device; he mentioned a possible 7.5 follow-up. The author agreed the narrow patch could be dropped in favor of the broader approach and should not carry Fixes/Cc: stable. No matching merged commit was found in the v7.4-rc5 baseline.
- **Reported testing and uncertainty:** the submitter reproduced a hang in QEMU/KVM by suppressing a Set TR Dequeue doorbell on a passed-through AMD xHCI controller. He also reported a separate Focusrite Scarlett Solo disconnect hang, but the thread did not establish that it followed the same command-timeout path. Keep the fault-injection result distinct from confirmed real-hardware root cause.
- **Impact/risk/validation:** if a command timeout leaves HCD/endpoint ownership unknowable, a driver cannot safely release buffers just because disconnect started. A controller-wide teardown can recover but is disruptive to every port; test timeout classes, normal cancellation, controller reset, multiple endpoints and hotplug before adopting any policy.

### Evidence-backed observations (USB topic interpretation, not a new post-checkpoint delta)

1. **URB/TD giveback and endpoint state are a repeated disconnect correctness boundary — high confidence.** The merged EP0/TD fix 6895dbdc, the polled port-state fix bb261776 and the command-timeout review all address different ways an endpoint can remain stuck or appear disconnected after link/port state changes. This supports a subsystem-level lesson: link-down, endpoint recovery, TD ownership and usbcore completion must be one state machine. It does not justify a generic workaround for every HCD/device.
2. **xHCI software accounting must be rebuilt with hardware state across failure and S4 — high confidence.** The allocation rollback 3149e8b3 and stale S4 bandwidth cleanup d1ec1859 both correct software resource accounting when hardware/virtual-device state is recreated or an allocation fails.
3. **SoC USB teardown ordering is not automatically solved by devres — high confidence.** The ZynqMP DWC3 fix 6c6508e7 explicitly runs reset/PHY teardown before clock gating and covers shutdown, which does not execute normal devres release. Resource cleanup order is part of the hardware contract.
4. **AI-assisted USB bug discovery is visible but adoption/trend confidence is limited.** Greg's pull notes Anthropic scans found multiple small USB fixes; one DWC3 commit also carries an Assisted-by attribution. This is evidence of tooling in this pull, not proof of a subsystem-wide trend or reduced maintainer review.

### Lesson 20 validation and archaeology limits

- v7.4-rc5 usbcore URB, HCD mapping/giveback, hub enumeration, xHCI core/ring/memory/PCI and USB host-side documentation were inspected through the torvalds/linux GitHub mirror.
- The USB fixes pull request and selected merged commit messages/diffs were inspected; the xHCI timeout patch thread and maintainer replies were inspected.
- The connected GitHub actions did not provide line-level git blame. Merge messages, commit history, source and diffs were used instead.
- The local userspace URB/ring model passed six tests and six consecutive executions; ASan/UBSan passed. The compile-only USB interface module built with W=1 against 6.12.107 headers, but was not loaded because the running kernel is 6.18.64.
- USB sysfs, debugfs usbmon and xHCI tracepoints were unavailable. No real USB/xHCI/audio, disconnect, runtime-PM, S4, arm64 or full v7.4-rc5 kernel build was performed.

### Next checkpoint

Compare the next official kernel.org release/RC and linux-next tag, then inspect Linus mainline merges after 693c2e04e3f1. Continue with **Lesson 21 — I2C/SMBus Controller, Adapter and Client Drivers, Repeated-Start Transfers, Fault Handling and Runtime PM**.


## Checkpoint 2026-12-02 13:18 IST — Lesson 21 I2C/SMBus run

### Repository and previous checkpoint

- Repository: katragadda1993/kernel_notes, branch main.
- Previous upstream checkpoint: 2026-12-02 00:14 IST; mainline head 693c2e04e3f1.
- A fresh mainline commit search still returned 693c2e04e3f1 as newest visible. **No new Linus mainline merge after the previous checkpoint was identified.**
- The linux-next tag/date is confirmed as next-20261201 (2026-12-01); its browse endpoint returned HTTP 403, so no individual linux-next commits are claimed as inspected.
- Official kernel.org index at 13:18 IST: mainline 7.4-rc5 (2026-11-29); stable 7.3.7 (2026-11-30); LTS 6.18.66 and 6.12.120 (2026-11-30), 6.6.163 and 6.1.193 (2026-11-23); 5.15.227 and 5.10.276 marked EOL (2026-12-01); linux-next next-20261201.

### Concise upstream briefing

1. **Merged mainline baseline — I2C v7.4 part 1:** [pull request](https://lkml.iu.edu/2610.2/12065.html), merge [bb436f2a8568](https://github.com/torvalds/linux/commit/bb436f2a8568d14f176475c79b0d5069f0a6f9e3). Includes SMBus block-read bounds, ACPI DMA-safe buffers, Qualcomm CCI stretching/timing, i.MX LPI2C per-channel DMA mapping device, DesignWare FIFO tuning and Novatek NT72676.
2. **Merged mainline baseline — I2C v7.4 part 2:** [pull request](https://lists.openwall.net/linux-kernel/2026/10/25/895), merge [25e7ab89f477](https://github.com/torvalds/linux/commit/25e7ab89f4774b0f842cee0e8a20c11f755924d5). Includes dynamic timeouts, i.MX transfer-mode changes, DesignWare block-read queueing, ACPI adapter reference cleanup, sh_mobile IRQ/MMIO ordering and a Rust I2C reference-safety correction.
3. **Merged mainline — dynamic timeout:** [core helper 6d49edd9](https://github.com/torvalds/linux/commit/6d49edd9a348b2d6549dac420152d30aeb970953) derives a transfer budget from byte count, bus frequency, safety factor and floor; [GENI integration 02d9f7b8](https://github.com/torvalds/linux/commit/02d9f7b8324d3a09b01c9a4c0ab0e6846e6691dc) applies it to FIFO, SE-DMA and GPI. Disabled config retains static timeout; user I2C_TIMEOUT overrides. Validate long/short transfers, stretch and arbitration.
4. **Merged mainline — I2C DMA/IOMMU mapping:** [i.MX LPI2C 49060010](https://github.com/torvalds/linux/commit/4906001042f89cc98f3b310254ab48a16132b17e) maps through dmaengine_get_dma_device(chan), preserving per-channel IOMMU domain correctness. Backports must use the target tree's available DMAengine API and validate map/unmap symmetry.
5. **Merged mainline — clock stretching and SMBus bounds:** [Qualcomm CCI 0265dfc5](https://github.com/torvalds/linux/commit/0265dfc5d2a8de303561ced996c46b38f95cb4ef) enables stretching for GMSL remote-target latency; [SMBus block read 68f38264](https://github.com/torvalds/linux/commit/68f382641f8c8034a7867f7ece8e29ca1ce18601) adds destination-length checking and -EMSGSIZE. The CCI change is controller-specific; test actual remote bridge timing. Audit client buffer lengths when backporting.
6. **Merged mainline — Rust I2C safety:** [f0e53c16](https://github.com/torvalds/linux/commit/f0e53c16b1562f06775e46ceb263b72785363674) removes an unsound Device-to-I2cClient reference conversion. This tightens type/lifetime safety; it is not evidence of a broad Rust driver migration by itself.
7. **Proposed/review — Rockchip shutdown polling:** [review thread](https://lore-kernel.gnuweeb.org/linux-i2c/20261127-rk3x-atomic-transfer-fix-v1-1-076c94c07241%40collabora.com/). Proposed disable_irq_nosync() instead of disable_irq() in an atomic polling/shutdown path where waiting for another CPU can deadlock. Reviewed-by was supplied; still not merged. Do not generalize to normal remove, which must synchronize handlers.
8. **Proposed/review — late-probe resources:** [R-Car DMA release discussion](https://lore-kernel.gnuweeb.org/linux-i2c/rc-b1-20261110-vc-182-eee62ef398fd%40gmail.com/) questions whether the described pre-Gen3 case can use DMA at all; keep the hardware scenario unresolved. [IMG-SCB PM cleanup](https://lore-kernel.gnuweeb.org/linux-i2c/20261126140522.3991135-1-congnt264%40gmail.com/) proposes balancing a runtime-PM/clock state if adapter registration fails. Neither is merged or validated.

### Selected change analysis

#### Dynamic timeout: static budget to transfer-aware budget

- **Old behavior:** controller drivers could rely on one static timeout that did not scale with transfer length, bus speed or stretching.
- **New behavior:** i2c_update_timeout() calculates a budget from message size, bus frequency, a driver safety multiplier and a minimum floor. The GENI driver applies this to FIFO, SE-DMA and GPI paths.
- **Motivation/evidence:** the core helper and GENI commits explicitly address transfer-dependent timing and stretch/fault tolerance.
- **Call path:** client i2c_transfer()/SMBus helper → core computes/uses adapter timeout → controller waits for FIFO/DMA/IRQ completion.
- **Hardware impact:** long transfers and slow buses receive a larger budget; short transfers need not wait for an unnecessarily large fixed timeout.
- **Compatibility/backport:** helper is conditional on CONFIG_I2C_DYNAMIC_TIMEOUT; disabled config is a no-op. User-configured I2C_TIMEOUT takes precedence. Backport the helper and controller caller together where dependencies require it.
- **Regression risks/validation:** zero bus frequency, integer overflow, overly permissive floor, stuck SCL and false timeout. Test byte-count/frequency matrix, arbitration retry, stretch and a real stuck-bus fault.

#### Per-channel DMA mapping device

- **Old behavior:** a controller could map through the provider device even when a DMAengine channel has its own device/IOMMU domain.
- **New behavior:** i.MX LPI2C uses dmaengine_get_dma_device(chan) for DMA mapping.
- **Call path:** I2C adapter selects DMA channel → obtains channel DMA device → maps safe message buffer → starts DMA → terminates/synchronizes → unmaps/copies back.
- **Hardware impact:** IOVA now belongs to the actual channel domain. Mapping through the wrong device can cause IOMMU faults or inaccessible addresses.
- **Compatibility/backport:** check API availability and channel device semantics in the target stable tree; do not copy v7.4 code blindly to older kernels.
- **Regression risks/validation:** mismatch of map/unmap device, DMA not terminated on transfer error, buffer freed before completion. Test IOMMU on/off, DMA threshold boundary, RX/TX, timeout and remove.

#### Qualcomm CCI stretching

- **Old behavior:** the controller did not always honor remote-target stretch while a GMSL path forwarded the transaction.
- **New behavior:** CCI enables SCL stretching for the documented topology.
- **Call path:** camera client register transfer → CCI adapter → serializer/deserializer → remote sensor; the bridge can hold SCL while the remote side completes.
- **Hardware impact:** prevents corrupted reads/dropped writes in the named configuration.
- **Compatibility/backport:** not a universal setting for all CCI revisions; verify controller revision, clock map and actual board topology.
- **Regression risks/validation:** a too-large stretch timeout can hide a stuck bus; too-small timeout causes false failures. Validate with logic analyzer and sensor read/write stress.

#### Proposed adapter teardown and PM cleanup

- **Old behavior described by the R-Car/IMG-SCB submissions:** late failures after adapter publication may leave lazily acquired DMA channels or runtime-PM/clock state unbalanced.
- **Proposed behavior:** release channels after client removal and force a consistent suspended/clock state if adapter registration fails.
- **Status:** proposed/review only. R-Car review explicitly questions whether the stated pre-Gen3 configuration can use DMA; no accepted patch or hardware result is claimed.
- **Call path:** controller probe → adapter registration → child client probe/transfer → later registration failure → adapter deletion → DMA/PM/clock cleanup.
- **Impact/risk:** publication makes clients live before controller probe returns. Resource cleanup must account for reentrant transfers and runtime-PM timers.
- **Validation:** inject failure after adapter registration and after first client transfer; inspect DMA channel refs, PM usage, clock state, adapter list and repeated bind/unbind.

### Evidence-backed trend observations

1. **Transfer-aware timeout policy — high confidence:** core helper and GENI integration both use byte count/frequency plus safety/floor, rather than a single arbitrary timeout.
2. **I2C DMA follows the per-channel DMA/IOMMU model — high confidence:** merged i.MX LPI2C change and R-Car lifetime review both show that channel identity and lifetime matter.
3. **Electrical bridge behavior affects software correctness — high confidence:** CCI stretching fix plus clock-map tolerance work show remote latency and divider rounding can corrupt sensor transactions.
4. **Adapter publication is a resource-lifetime boundary — medium/high confidence:** ACPI reference cleanup, sh_mobile IRQ/MMIO ordering and IMG-SCB/R-Car review all concern resources spanning registration, client probe and failure cleanup.
5. **Rust I2C type safety is active but still a narrow signal — medium confidence:** one merged conversion fix is concrete evidence; do not infer a broad migration trend.

### Source archaeology and validation limitations

- **Documented facts:** NXP UM10204 defines electrical/timing/address protocol; Linux v7.4-rc5 docs define adapter/client and SMBus APIs.
- **Observed code:** v7.4-rc5 core locks adapter transfers, checks suspended/quirk state, invokes adapter algorithm and retries arbitration loss within configured budget; SMBus core can use native callback or emulate using I2C messages.
- **Interpretation:** a successful probe/ACK does not prove repeated START, stretching, recovery or teardown correctness.
- Connected GitHub actions did not expose line-level git blame. Pull messages, exact commits/diffs, pinned source and review threads were inspected.
- No new mainline delta after 00:14. No individual linux-next change is claimed because browse returned HTTP 403. No new AI-assisted kernel-engineering trend was established in this interval.

### Next checkpoint

Compare the next official kernel.org release/RC and linux-next tag, then inspect Linus mainline merges after 693c2e04e3f1. Continue with **Lesson 22 — SPI Controller and Peripheral Drivers, SPI-MEM, Transfers, DMA, Chip Select, Modes and Runtime PM**.


## Checkpoint 2026-12-02 14:11 IST — Lesson 22 SPI controller/peripheral run

### Repository and previous checkpoint

- Previous checkpoint: 2026-12-02 13:18 IST (Lesson 21 I2C/SMBus).
- Repository main was inspected before writing; latest pre-run commit was e1df6f5301d4 (official I2C specification reference). Lessons 01–21 and the question bank through 336 were present; Lesson 22 path did not exist.
- Current lesson source baseline: Linux v7.4-rc5. This checkpoint distinguishes already-merged baseline changes from changes after the previous checkpoint. No new Linus merge was identified after 13:18 IST.

### Release and integration-tree status

- kernel.org index: mainline 7.4-rc5; stable 7.3.7; LTS 6.18.66, 6.12.120, 6.6.163 and 6.1.193; EOL 5.15.227 and 5.10.276.
- Latest listed linux-next snapshot: next-20261201. The git.kernel.org object-browse endpoint returned HTTP 403 in this run; the tag is confirmed but individual linux-next commits were not inspected or classified as released.
- Latest visible Linus mainline commit remains [693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790), dated 2026-12-01 16:59:52 UTC. It makes kvmalloc() bail before vmalloc fallback when IRQs are disabled/in interrupt context. This is not a new delta since the previous checkpoint. Engineering relevance: a SPI completion/IRQ path must not rely on a GFP_ATOMIC kvmalloc() call being safe if it could reach vmalloc.
- Targeted GitHub mainline commit search returned the same latest head and no newer SPI commit. No new SPI-specific proposed/review thread newer than the prior checkpoint was independently verified; do not infer that none exists.

### Concise upstream briefing

1. **Merged mainline — SPI v7.4 subsystem pull:** [merge 6ef8f742](https://github.com/torvalds/linux/commit/6ef8f742f9008132db003313bf7a6ca2edb8bbae), based on Mark Brown's [v7.4 pull message](https://lkml.iu.edu/2610.2/13392.html). The 136-commit pull is driver-heavy and records substantial DesignWare and Tegra210 QSPI performance work, spidev_test improvements, new controllers/flash support, and runtime-PM/error fixes. Old versus new: more efficient interrupt handling improves controller utilization; new devices gain supported bindings/drivers; the test utility covers more cases. Call path: spi_mem/spi_sync -> SPI core queue -> controller IRQ/FIFO/DMA -> completion. Hardware impact: sustained QSPI read/write throughput and controller coverage. Compatibility: mostly controller-specific; generic SPI APIs remain the contract. Risk: altered interrupt batching/CS timing, FIFO thresholds and PM paths. Validation: compare throughput/latency, CS/SCK waveforms, flash erase/program/read, stress and suspend/resume. Classification: merged mainline baseline, not a new post-13:18 merge.

2. **Merged mainline — SPI v7.4-rc1 fixes:** [merge c1c70a8431be](https://github.com/torvalds/linux/commit/c1c70a8431be6df4ada55ed4930ea9bac9baab48); maintainer pull summary [here](https://lore.landau.one/lkml/179408313163.1325067.12119711532236229290.pr-tracker-bot%40kernel.org/T/). Includes [Cadence QSPI DMA-completion/start race fix](https://github.com/torvalds/linux/commit/059518f775baecc9803fc97787bd0b17558f8047), a zero-length scatterlist fix for vmalloc buffers on 64-KiB-page systems, ACPI IRQ lookup only after confirming an SPI device, Pic32 descriptor-ring exhaustion handling, RTK NOR write-size limits and AMD FIFO validation. Old versus new: avoid starting a new QSPI transfer while prior DMA completion state is still active; reject or safely handle invalid/empty SG and exhausted rings instead of reaching SWIOTLB BUG_ON or reusing descriptors. Call path: SPI core message map -> controller DMA/IRQ -> next transfer/queue; ACPI child enumeration -> IRQ lookup. Compatibility/backport: the SG issue is architecture/page-size sensitive; controller fixes should be backported with dependencies. Risks: lost completions, duplicate CS transitions or incorrect failure accounting. Validation: KASAN, 64-KiB page config, DMA fault injection, descriptor wrap/exhaustion and concurrent transfer tests. Classification: merged mainline baseline.

3. **Merged mainline — DMAengine public API and per-channel mapping device:** [public API wrapper 2d57d6fd](https://github.com/torvalds/linux/commit/2d57d6fd1f569d350ab8c7fcae05dd455d9ae535), [SPI per-channel mapping commit 853de617](https://github.com/torvalds/linux/commit/853de617c4a6), and [core DMA-device selection cb5a159](https://github.com/torvalds/linux/commit/cb5a15943d7d9c78cc5bef86ee080010c1029c70). Mark Brown applied the public-API changes for v7.4; the [review/application message](https://lkml.iu.edu/2610.0/01704.html) explains the sequence. Old versus new: consumers stop calling provider-private issue-pending ops and stop assuming chan->device->dev is the DMA mapping device; use dma_async_issue_pending() and dmaengine_get_dma_device(chan). Call path: SPI core __spi_map_msg()/unmap -> TX/RX channel-specific DMA device -> DMA API/IOMMU -> controller. Hardware impact: per-channel IOMMU domains (chan_dma_dev=true) can differ between TX and RX. Compatibility/backport: use the public APIs available in the target branch; do not backport one side without its DMAengine support. Risk: map/unmap mismatch, stale mapping flags or IOVA faults on partial failures. Validation: TX-only, RX-only, full duplex, per-channel domain, partial-map failure, map/unmap count and IOMMU fault tests. Classification: merged mainline baseline.

4. **Merged mainline — runtime-PM accounting:** [SPI fixes v7.4-rc3 merge fdcd45bc](https://github.com/torvalds/linux/commit/fdcd45bc9cfee488b92efc4b7f43d6865ec82770) includes [core pump error-path fix bb5caf7a](https://github.com/torvalds/linux/commit/bb5caf7a2e0b2dae8e8905d32fc376703eabcfc4). Old behavior could double-decrement the runtime-PM usage count when message preparation failed; the fix assigns the balancing put to the proper caller/queue path. The same pull widens FSL LPSPI FCR TWATER/RXWATER fields to four bits for newer hardware. Call path: message pump PM get -> hardware/message preparation -> error/finalize/unprepare -> PM put. Hardware impact: avoids PM disable-depth imbalance and enables larger FIFO watermark values. Compatibility/backport: controller-specific field width must match SoC register definition. Risks: double put, leaked PM reference, premature clock gating or FIFO watermark truncation. Validation: inject errors at each pump stage, assert usage count returns to baseline, verify watermark values with register readback and hardware traffic. Classification: merged mainline baseline.

5. **Merged mainline — GENI sub-byte transfer packing:** [commit 5bb070e3](https://github.com/torvalds/linux/commit/5bb070e3f968b58901b5899b6a8970042ecf2882), merged by [SPI rc4 merge 946d9ed1](https://github.com/torvalds/linux/commit/946d9ed1aa021d572467a1cdcdc2991f89b788a1). The maintainer reports actual-hardware reproduction. On an IQ-9075 EVK, short 4-bit spidev loopback timed out; the old driver counted two protocol words per buffer byte and requested eight words per 32-bit FIFO entry although the packing vector supported four. New code uses byte-sized slots for sub-byte words and derives count from spi_bpw_to_bytes(), accounting for final RX padding and FIFO drain. Call path: transfer_one -> GENI packing config -> FIFO/DMA word count -> CS/completion. Compatibility/backport: affects unusual bits-per-word configurations; stable backport is controller-specific. Risk: buffer overrun/underrun, stale packing registers and late CS. Validation: 4/5/7-bit word lengths, final partial FIFO, PIO/DMA, loopback and logic-analyzer capture. Classification: merged mainline baseline.

6. **Merged mainline — SPI-MEM and controller resource/performance work:** the v7.4 pull includes QSPI performance and flash support; the v7.4-rc1 fixes also limit RTK NOR writes and fix Cadence QSPI completion ordering. Old versus new: native exec_op/dirmap paths can bypass generic per-transfer overhead when controller/flash capabilities match, while the generic spi_message fallback preserves portability. Hardware impact: flash read/program/erase latency and DMA ownership. Compatibility: controller mem_ops must accurately advertise operation support and size limits. Risk: incorrect dummy cycles, address width, CS continuity, DTR/DQS or page boundaries. Validation: compare native and fallback operation traces, SFDP-selected protocols, boundary reads/writes/erase and power-failure recovery. Classification: merged mainline baseline.

### Proposed/review status

- No newly posted SPI-specific proposal after the 13:18 checkpoint was independently verified in this targeted search.
- The April [SPI controller deregistration review series](https://lkml.iu.edu/hypermail/linux/kernel/2604.1/02833.html) remains useful source-archaeology evidence for resource lifetime: clocks, DMA and IRQs must not be released while child devices can still issue shutdown I/O. It is cited as historical review rationale, not mislabeled as a new proposal.
- linux-next next-20261201 is a confirmed integration snapshot only; individual changes remain unverified due the browse HTTP 403.

### Evidence-backed trend observations

1. **DMA abstraction and mapping ownership — high confidence:** SPI core/public DMAengine API changes, per-channel IOMMU mapping and the earlier KUnit partial-map unwind work all address the same repeated boundary: map/unmap device identity, direction and partial-failure ownership. This is supported by multiple commits and review threads, not one isolated patch.
2. **Controller completion/lifetime correctness — high confidence:** Cadence DMA completion/start ordering, runtime-PM balancing, descriptor-ring exhaustion and the earlier controller deregistration series cover separate paths but repeatedly show that completion, PM references and resources must outlive in-flight messages.
3. **Protocol width versus hardware packing — high confidence:** the GENI 4-bit fix and FSL LPSPI watermark field widening show that FIFO/register width, transfer word size, byte storage and hardware field width must be modeled independently.
4. **Performance work is increasingly measured at controller queue/IRQ level — medium/high confidence:** the v7.4 pull explicitly identifies DesignWare/Tegra210 QSPI interrupt-handling improvements and spidev_test coverage. Treat this as a release-level signal; validate per-controller throughput/latency and do not generalize a driver-specific optimization.
5. **AI-assisted kernel engineering is visible but not yet a broad SPI trend — medium confidence:** the per-channel SPI DMA mapping patch metadata discloses Claude assistance, while the v7.4 DMAengine pull describes AI-assisted driver improvements. These are evidence of disclosed tool use, not proof that AI-generated code is correct or accepted without human review. Maintainer review, tests and reproducer quality remain decisive.

### Source archaeology and validation limitations

- **Documented facts:** Linux v7.4-rc5 SPI docs define the controller/client/message/transfer abstraction; Mark Brown's v7.4 and rc1/rc3/rc4 pull messages state the reasons for selected fixes.
- **Observed code:** spi_transfer_one_message() manages generic CS/delay sequencing; __spi_map_msg() records TX/RX mapping devices before mapping and unwinds successful mappings; spi_mem_exec_op() tries native mem_ops then generic message fallback.
- **Engineering interpretation:** a successful spi_sync() does not prove correct electrical timing, target-level protocol status, DMA cache ownership or safe unbind.
- GitHub connector exposed commit history/diffs and source files but not line-level blame. Pull messages, exact commit diffs, pinned source and mailing-list review were used; no proprietary controller history is inferred.
- Lesson 22 userspace model passed ten assertions, six additional runs and ASan/UBSan. The example SPI module compiled against 6.12.107 headers but was not loaded on 6.18.64. No physical SPI/DMA/IOMMU/flash/audio/PM test or full v7.4-rc5 build is claimed.

### Next checkpoint

Compare the next official kernel.org release/RC and linux-next tag, inspect Linus merges after 693c2e04e3f1, and continue with **Lesson 23 — I3C Architecture, CCCs, Dynamic Address Assignment, IBI, Hot-Join, HDR and Linux I3C Controller/Target Drivers**.


## 2026-12-02 15:16 IST — Lesson 23 I3C checkpoint

**Compared with:** 2026-12-02 14:11 IST (Lesson 22 checkpoint).  
**Result:** no material upstream delta in this interval. Continue the curriculum; do not infer a new trend from the absence of merges.

### Release and integration status

Official [kernel.org release index](https://www.kernel.org/) at this checkpoint:

- Mainline pre-release: **7.4-rc5** (2026-11-29).
- Latest stable: **7.3.7** (2026-11-30).
- LTS: **6.18.66** and **6.12.120** (2026-11-30); **6.6.163** and **6.1.193** (2026-11-23).
- EOL lines shown: **5.15.227** and **5.10.276** (2026-12-01).
- Latest listed linux-next snapshot: **next-20261201** (2026-12-01).

Latest visible Linus mainline head remains [693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790), committed 2026-12-01 16:59:52 UTC. No newer merge was returned by the repository-scoped recent-commit scan after the previous 14:11 IST checkpoint. The commit itself is an MM/kvmalloc IRQ-context fix; it is not an I3C change.

The linux-next tag is confirmed, but the browse endpoint returned HTTP 403. Individual next-20261201 commits and subsystem integration status are therefore **unverified**; no linux-next patch is described as released functionality.

### I3C-relevant merged mainline baseline (not new post-checkpoint merges)

1. **Merged mainline — I3C v7.4 pull:** [merge 3ad1536d](https://github.com/torvalds/linux/commit/3ad1536d831a104b4134924d418b072b3f175e81). Alexandre Belloni's pull message records generic hub APIs, HDR-mode restriction to controller/bus/Target capability, ACPI multi-instance enumeration correction, WQ_HIGHPRI IBI workqueue, Synaptics SL2610 DesignWare support and MIPI HCI HDR-DDR/cleanup. This merge is already in v7.4-rc5 and predates the last checkpoint.
2. **Merged mainline — hub API and virtual buses:** [9d60a0ea](https://github.com/torvalds/linux/commit/9d60a0eafae188d2189f03501681f7c8f9503404) exports parent-bus address-slot and normal-use/maintenance locking helpers, CCC helpers and fwnode-aware master registration. The hub core uses these to forward transfers/CCCs/IBIs and preserve parent/child address ownership. The pull explicitly said individual hub drivers were still being developed.
3. **Merged mainline — HDR capability intersection:** [b968be9e](https://github.com/torvalds/linux/commit/b968be9e719302c6d74beb16224e9d956d26433d) fixes the old controller-only HDR check. The permitted modes now intersect controller support, bus-mode restrictions and Target BCR/GETHDRCAP capability. Mixed-slow/limited buses can prohibit HDR even when the controller supports it.
4. **Merged mainline — HCI DMA short-read safety:** [b1a25e8e](https://github.com/torvalds/linux/commit/b1a25e8e143ef880450e6399fb0733b66a1c29f0) applies bounce-buffer handling to short reads regardless of IOMMU presence because the controller writes complete DWORDs and can overwrite up to three bytes past the requested buffer. The commit carries a stable tag; check the exact target stable branch before relying on the fix.
5. **Merged mainline — HCI suspend/IBI/PM lifetime:** [9796ccba](https://github.com/torvalds/linux/commit/9796ccba1254f6bd3b7e6b650ad28ffc56daf6e9) orders ring stop, status polling, IRQ synchronization, IBI drain and ENABLE clear. [1570265b](https://github.com/torvalds/linux/commit/1570265b225757e3684a7c13c36915823f62675d) avoids hardware register access from free_ibi() when runtime PM may not be resumed.
6. **Merged mainline — MCTP I3C locking:** [750eb5ab](https://github.com/torvalds/linux/commit/750eb5ab457e62e221a9c8521e2274f14c85b387) returns directly on skb allocation failure instead of jumping to a cleanup label that unlocks a mutex not yet acquired. The commit credits Clang thread-safety analysis.

### Proposed/review and target-mode status

- No new I3C-specific mailing-list proposal after the 14:11 IST checkpoint was independently verified in this interval.
- The historical [I3C target-mode v9 series](https://lkml.iu.edu/2403.1/00775.html), posted 2024-03-08, proposes target-controller/function libraries, configfs binding and TTY-over-I3C. The series is **not** the v7.4-rc5 mainline API; include/linux/i3c/target.h is absent from the pinned tag. Do not use proposed target-mode interfaces in a v7.4-rc5 peripheral/client driver.
- No linux-next change is promoted to merged/released status because the snapshot's individual objects could not be inspected.

### Trend handling

No new trend conclusion is added for this short interval. The I3C baseline does show three recurring engineering concerns across multiple merged commits: (1) address/capability state must be reconciled across controller, bus and Target; (2) IBI/DMA/ring lifetime must survive PM and teardown races; and (3) controller transfer-width behavior must be validated independently of IOMMU configuration. These are **baseline observations supported by the cited merged fixes**, not new trends discovered after 14:11 IST.

### Source archaeology and validation limits

The Lesson 23 source archaeology records the merge message, exact diffs, controller/core call paths and the historical target-mode lore series. The GitHub connector exposed commit history/diffs and pinned source files but did not expose line-level blame. No proprietary hardware history is inferred.

The Lesson 23 userspace model passed 29 checks, six additional executions, ASan/UBSan and GCC -fanalyzer. The observer script passed shell syntax but no I3C sysfs bus was exposed. No physical controller, target, bus waveform, DAA, CCC, IBI, Hot-Join, HDR, hub, DMA/IOMMU or PM hardware test is claimed.

### Next checkpoint

Recheck kernel.org releases and linux-next, scan Linus merges after 693c2e04e3f1, and inspect new subsystem pull requests/review threads. Continue with Lesson 24: ALSA PCM and ASoC audio pipeline, DMAengine PCM, DAPM, clocks, XRUNs, tracing and teardown.


### Linus mainline merge-scan confirmation

The repository-scoped merge-message scan found the newest visible merge before this checkpoint was [1ec0c4729b0d](https://github.com/torvalds/linux/commit/1ec0c4729b0d5827e0f1049295333cd07d8bf968), the pmdomain v7.4-rc2 pull (2026-12-01 16:41:43 UTC). Other visible merges before the previous 14:11 IST checkpoint included:

- [6f459d73d653](https://github.com/torvalds/linux/commit/6f459d73d653ad8c9dd2051be19a4b8b0c279886) — LSM copy-up credential cleanup.
- [f3d1ce2b6ac3](https://github.com/torvalds/linux/commit/f3d1ce2b6ac3398b0fb33a58402f1ab20a95e0a9) — SELinux XFRM context bounds and audit port initialization.
- [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d) — clock/power-domain fixes including Exynos AudioSubsystem deferred probe and Qualcomm PCIe/USB collapse voting.
- [95c201c4d3b7](https://github.com/torvalds/linux/commit/95c201c4d3b78d2a1f273f40b13106a566de6272) — virtio/vhost lifetime and ring validation fixes.

The scheduler, perf, x86 and EDAC urgent merges were also dated 2026-11-29 UTC and predate the previous checkpoint. These are **merged mainline baseline changes**, not new changes in the 14:11–15:16 IST interval. Latest visible mainline HEAD remains 693c2e04e3f1 (2026-12-01 16:59:52 UTC), after those merges and before this checkpoint. No post-checkpoint merge was found.


## 2026-12-02 18:10 IST — Lesson 24 ALSA PCM/ASoC checkpoint

**Compared with:** 2026-12-02 15:16 IST (Lesson 23 I3C checkpoint).  
**Result:** **no material upstream delta after the previous checkpoint.** Continue the curriculum; do not infer a new trend from the absence of merges.

### Release and integration status

Official [kernel.org release index](https://www.kernel.org/) checked at 18:10 IST:

- Mainline pre-release: **7.4-rc5** (2026-11-29).
- Latest stable: **7.3.7** (2026-11-30).
- LTS: **6.18.66** and **6.12.120** (2026-11-30); **6.6.163** and **6.1.193** (2026-11-23).
- EOL lines shown: **5.15.227** and **5.10.276** (2026-12-01).
- Latest listed linux-next: **next-20261201** (2026-12-01).

The latest repository-scoped Linus mainline commit scan still reports [693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790), committed 2026-12-01 16:59:52 UTC. No newer mainline commit/merge was identified after the previous 15:16 IST checkpoint. The latest head is an MM/kvmalloc IRQ-context fix, not a sound change.

The linux-next tag is confirmed on kernel.org, but its browse endpoint is inaccessible to the inspected web source (HTTP 403). Individual next-20261201 commits and sound-subsystem integration are **unverified**; no linux-next change is presented as merged or released.

### Relevant merged mainline baseline — not new post-checkpoint merges

The sound fixes pull for v7.4-rc5 is already merged into mainline:

- [Linus merge 16a4afe366a2](https://github.com/torvalds/linux/commit/16a4afe366a22507ccb7b3302f956e6404aeb4b6).
- [Takashi Iwai pull request and maintainer summary](https://lkml.iu.edu/2611.3/11873.html).
- Sound-tree tag and top commit: [sound-7.4-rc5 / e79163b531ec](https://linux.googlesource.com/linux/kernel/git/tiwai/sound/%2B/refs/tags/sound-7.4-rc5).

The pull contains 48 commits and describes ALSA-core race/deadlock fixes, HD-audio probe/unbind fixes, USB-audio URB lifecycle fixes, FireWire bus-reset cleanup, ASoC memory-safety fixes, SOF control validation and Tegra268 ADMAIF support. The following are selected engineering changes:

1. **Merged mainline — linked PCM lock ordering:** [bedefcbb8a08](https://github.com/torvalds/linux/commit/bedefcbb8a0827e2758d6fc4a0601756eba7c248) fixes an ABBA deadlock in snd_pcm_action_nonatomic(). The old path could lock substream A then B on one CPU and B then A on another. The new group traversal takes each buffer mutex in a consistent order while the link-group read lock stabilizes membership. Hardware impact is indirect but serious: concurrent PREPARE/trigger operations on linked PCMs could hang streams. Backport only with the associated ALSA-core context and tests for linked streams; the commit itself does not prove all driver-level lock ordering is correct.

2. **Merged mainline — PCM buffer-access serialization:** [943f1b0dff8a](https://github.com/torvalds/linux/commit/943f1b0dff8afb8e88dae7cd011e3f0fa765675a) gates read/write and related operations against hw_params/hw_free changes. Previously a runtime channel/layout update could race a buffer operation still using the previous channel metadata, potentially indexing an allocation with a mismatched channel count. The change is in the ALSA core buffer-access path, not a DMA-controller workaround. Validate concurrent read/write/ioctl with repeated hw_params/hw_free and malformed channel layouts; do not backport only part of the lifetime protocol.

3. **Merged mainline — ASRC FIFO bounds:** [6b3f779dcac4](https://github.com/torvalds/linux/commit/6b3f779dcac4ea16e232019b68650395ad55f5a2) corrects fsl_asrc_m2m FIFO-drain sizing. The old check compared FIFO frames to bytes and failed to include frames drained in earlier retry iterations; with large output buffers and multichannel S24_LE, the drain could write beyond the output buffer. The fix accounts for all drained frames in bytes. The hardware path is ASRC memory-to-memory output drain; validate maximum channels/formats, near-limit buffer lengths and repeated drain loops.

4. **Merged mainline — ASRC/EASRC ownership and repeated hw_params:** [FSL series merge/commit 1c22a4053995](https://github.com/torvalds/linux/commit/1c22a4053995fa8786540a934f2191fa517ac1e5); [v2 maintainer discussion](https://lore-kernel.gnuweeb.org/linux-sound/20261116093751.138455-1-stefan.ghetu%40nxp.com/T/). Repeated hw_params could allocate another ASRC pair/context without releasing the previous one; failed hw_params followed by hw_free could release another stream's pair; DMA channels could leak or be released twice. The changes make ownership explicit and bound FIFO output. The cover letter reports validation on i.MX8MP and i.MX8QM; that is submitter-reported hardware validation. Backport the ordered series together where dependencies require it; test repeated hw_params, failed BE setup, concurrent streams and close/reopen.

5. **Merged mainline — SOF control boundary validation:** [3092b9e481fe](https://github.com/torvalds/linux/commit/3092b9e481fedc413bf7acda9edc04b0bd8cb28a); [review thread](https://lkml.iu.edu/hypermail/linux/kernel/2611.2/08773.html). snd_sof_enum_put() previously forwarded userspace enum indexes to IPC3/IPC4 without checking the upper bound. The fix rejects indexes beyond the advertised items before sending the DSP command. This protects firmware control paths from invalid values; validate with mixer selftests and malformed enum writes.

6. **Merged mainline — Tegra268 ADMAIF support:** [commit 57accdaa5028](https://github.com/torvalds/linux/commit/57accdaa50285b6cf185a74e821cc813a72009e7). Adds binding and SoC data for five RX and five TX interfaces using the Tegra264 ADMAIF register layout, with Tegra268-specific FIFO defaults and DAI/control tables. This is new SoC support, not evidence that every Tegra268 audio path has been tested on every board. Validate binding, channel count, FIFO defaults, DAI constraints and board clocks on target hardware.

7. **Merged mainline — USB-audio playback URB list race:** [commit 5a6fcabe156e](https://github.com/torvalds/linux/commit/5a6fcabe156e91c6ef2435a74f2d16e6dd39f7c7). A second endpoint-running check prevents a completion callback from queueing a playback URB after stop has raced with the earlier state check. This is relevant to Lesson 20's USB packet feeder and ALSA stream lifecycle. Stress concurrent start/stop/restart and verify the ready-list ownership.

8. **Merged mainline — TAS2781 SPI unbind lifetime:** [commit d1458f8c2282](https://github.com/torvalds/linux/commit/d1458f8c2282975f2bd7467cd3c3cf4c0c58c1ca). The shared I2C/SPI HDA helper used tas_hda->dev during remove/runtime-PM operations, but the SPI probe had not initialized it. Repeated unbind could dereference NULL. The fix assigns the device in the SPI probe; validate bind/unbind/failure paths and runtime-PM references.

### Trend observations — evidence-backed interpretation

1. **PCM synchronization and lifetime are recurring correctness boundaries.** The linked-substream ABBA fix, buffer-access gate, USB-audio ready-list race and TAS2781 unbind fix affect different layers but repeatedly show that stream state and object lifetime must be serialized across concurrent users, callbacks and teardown. This is a trend interpretation supported by multiple commits, not one isolated bug.

2. **ASoC resource ownership must survive repeated configuration and partial failure.** The FSL ASRC/EASRC series covers stale pair/context references, DMA leaks/double releases and FIFO bounds. The practical review rule is to track ownership per substream and make hw_free safe after every failed hw_params stage.

3. **DSP-facing controls are an input-validation boundary.** SOF enum bounds and ASRC buffer limits show that userspace-visible PCM/compress controls can influence firmware commands and memory movement. Validate counts, enum ranges, channel/format combinations and all computed byte lengths before IPC or DMA.

4. **Board-specific DAI topology remains a significant integration surface.** Tegra268 ADMAIF data, AMD ACP DMI overrides and codec-specific quirks demonstrate that common controller code still needs precise board/SoC description. A single DAI register-layout similarity does not prove identical FIFO, clock or channel capability.

5. **AI-assisted contribution is visible but not itself a new trend from this checkpoint.** [AMD ACP70 DMI quirk f8c9e089](https://github.com/torvalds/linux/commit/f8c9e089ed5c8daf78ca92ff0229ea696a29bcbd) includes an Assisted-by attribution. This is one merged example; it does not justify a general claim about AI-generated sound-driver changes. Normal maintainer review and hardware validation remain decisive.

### Compatibility, backport and validation notes

- The ALSA core locking/buffer-gate changes affect shared PCM paths; do not cherry-pick one half of a synchronization protocol without reviewing the exact target stable branch.
- FSL ASRC/EASRC fixes touch resource ownership and error unwinding; apply the dependent series in order and test repeated hw_params plus partial-failure cleanup.
- SOF enum validation changes userspace-invalid-input behavior from forwarding an out-of-range value to returning an error; this is the intended hardening behavior.
- Tegra268 support is additive but still depends on correct DT/board clock and pin configuration.
- USB-audio and TAS2781 fixes are device/driver-specific; do not generalize their state checks to every transport without inspecting its callback model.
- No full v7.4-rc5 build, arm64 build, KUnit, KASAN/KCSAN, lockdep or physical sound-card validation was run for this lesson.

### AI-assisted engineering status

The sound pull contains one DMI quirk with an Assisted-by attribution, but no newly verified post-15:16 AI-related merge or maintainer policy change was found. Treat this as a single disclosed contribution, not a broad trend. AI-assisted findings still require a minimal reproducer, source-level proof, test coverage, maintainer review and human accountability.

### Source archaeology and access limits

Lesson 24 inspected the exact v7.4-rc5 source files for PCM native state handling, PCM buffer/period logic, DMAengine PCM, ASoC PCM orchestration, DAPM, generic DMAengine PCM and simple-card. GitHub commit messages/diffs, the sound pull message and lore review threads were used to reconstruct motivations and call paths. The GitHub connector does not expose line-level blame in this workflow, so line-level git blame was not claimed. No proprietary hardware history is inferred.

### Lesson 24 lab validation

The C11 userspace PCM accounting model built with GCC 14.2.0 on Linux 6.18.64 x86-64 using -Wall -Wextra -Werror. It passed 15 checks, six additional executions, ASan/UBSan with leak detection and GCC -fanalyzer. This validates only arithmetic/state-model behavior. No kernel module, ALSA device, codec, DSP, DMAengine, I2S/TDM, SoundWire/HDA, audio loopback, runtime PM or physical hardware was tested.

### Next checkpoint

Recheck kernel.org release and linux-next status, scan Linus merges after 693c2e04e3f1, and inspect new sound/ASoC/DSP/firmware pull requests and lore threads. Continue with **Lesson 25 — SoundWire architecture, bus enumeration, manager/slave drivers, stream configuration, bandwidth allocation, bank switching, interrupts and audio integration**.

## Checkpoint 2026-12-02 22:16 IST — Lesson 25 SoundWire architecture and audio integration

**Compared with:** 2026-12-02 18:10 IST (Lesson 24 ALSA PCM/ASoC checkpoint).  
**Result:** no new Linus mainline merge was identified in this interval. A new linux-next snapshot is listed, and several SoundWire-specific maintainer/review discussions are relevant to the lesson. Keep proposals and maintainer-tree queue items separate from released functionality.

### Official release and integration status

The [kernel.org release index](https://www.kernel.org/) checked at 22:16 IST lists:
- Mainline: **7.4-rc5** (2026-11-29).
- Stable: **7.3.7** (2026-11-30).
- LTS: **6.18.66**, **6.12.120**, **6.6.163**, **6.1.193**.
- EOL: **5.15.227**, **5.10.276**.
- Latest linux-next tag: **next-20261202** (2026-12-02).

The next-20261202 tag is newer than the previous next-20261201 snapshot. Its [git.kernel.org browse endpoint](https://git.kernel.org/next/linux-next/h/next-20261202) returned an access error/HTTP 403 in this workflow. The tag/version is confirmed, but no individual linux-next object, diff or inclusion claim is made.

The latest repository-scoped Linus mainline commit search still returns [693c2e04e3f1](https://github.com/torvalds/linux/commit/693c2e04e3f1d4c59af236e1211b7b8cb165a790), committed 2026-12-01 16:59:52 UTC. It is the MM kvmalloc IRQ-context fix. **No new Linus mainline merge after the previous 18:10 IST checkpoint was identified.** The pmdomain, LSM, SELinux and SoundWire merges visible in the recent history predate this interval.

### Upstream briefing — 6 selected items

1. **Released/mainline status — kernel.org and linux-next:** v7.4-rc5, stable 7.3.7, the LTS/EOL set above and next-20261202 are the current official index values. The next tag is not a release and its individual content remains unverified because the browse endpoint is inaccessible.

2. **Merged mainline baseline — Qualcomm SoundWire IRQ/clock ordering:** [commit 6c067677](https://github.com/torvalds/linux/commit/6c067677192f054bbfa815caf04f536bb8dcdee2), included by [SoundWire fixes merge 81403a0a](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a). Old behavior: swrm_runtime_suspend() gated hclk after ClockStopNow while the threaded IRQ could still clear/re-read status and handle CLK_STOP_FINISHED. On x1e80100/glymur, hclk is the SoundWire clock, so the next clock-stop exit could produce bus clash, parity/AUTO_ENUM_FAILED and a detached speaker side. New behavior: disable_irq() before clk_disable_unprepare(), and enable_irq() after clk_prepare_enable(). Call path: runtime suspend/resume -> sdw_bus_clk_stop()/ClockStopNow -> threaded IRQ status handling -> hclk gate/restore. This is merged v7.4-rc5 functionality, not a new post-18:10 merge. The Fixes tag makes it a stable-backport candidate, but no specific stable backport was verified here. Regression risk: interrupt state must remain balanced across every resume/failure path. Validate clock-stop/resume loops, IRQ status clearing and Peripheral re-attachment on affected controller revisions. The [maintainer pull](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/13224.html) and [patch evidence](https://patchew.org/linux/20261009082639.22662-1-okerixx%40gmail.com/) explain the race.

3. **Proposed/review — multi-link bandwidth leak and bank-state rollback:** [November 12 v3 five-patch series](https://lore-kernel.gnuweeb.org/lkml/20261112141905.1372770-1-yung-chuan.liao@linux.intel.com/T/). Old behavior in the v7.4-rc5 baseline can leave lane bandwidth and per-port lane assignments inconsistent when a later link fails; allocator selection can use the wrong runtime, and a DEPREPARED stream can be omitted when prepared again. Proposed behavior moves lane_used_bandwidth into the bus-parameter snapshot, passes prepare/deprepare context, selects the current stream runtime, includes the current stream on re-prepare, snapshots each link and restores software state on failure. The series explicitly preserves curr_bank/next_bank if hardware may already have switched and clears stale lane assignments. Call path: sdw_prepare_stream() -> _sdw_prepare_stream() -> compute_params() -> sdw_compute_bus_params()/lane allocation -> port/transport programming -> do_bank_switch(). Hardware impact: aggregated audio across multiple links can fail admission or leave future streams with phantom bandwidth. The series changes internal callback/structure contracts and carries Fixes/Cc stable tags; apply as a coherent series and verify dependency order rather than cherry-picking only the final rollback patch. Review includes Reviewed-by and a Tested-by for 40 multi-link start/stop cycles plus pcm-test 24 pass/0 fail on one Dell Latitude 9420, but the exact aggregation failure was not hit. This is review/test evidence, not mainline CI or released behavior.

4. **Proposed/review — asynchronous SoundWire suspend/resume:** [November 27 series](https://lore-kernel.gnuweeb.org/linux-sound/20261127150101.48880-1-pmenzel@molgen.mpg.de/). Old behavior resumes Manager/Peripheral/link devices synchronously in DPM order. The author reported one Intel laptop's callback span falling from 28.9 ms to 17.1 ms across five measured s2idle cycles. Proposed behavior marks selected Manager/Peripheral and Intel link devices for asynchronous PM. The call path is DPM system resume -> manager/link callbacks -> Peripheral re-enumeration/register initialization -> ASoC deferred resume. Review found two risks: SoundWire control messages remain serialized by msg_lock, so parallel Peripheral resume may add contention or hurt BPT firmware download; and Intel's shared SHIM SYNC arm/SYNCGO ordering may race across links. Richard Fitzgerald described a possible interleaving that can leave the first multi-master CONFIG_UPDATE unarmed; Pierre-Louis Bossart suggested extending shared locking through the CONFIG_UPDATE or otherwise proving ordering. The report tested one Dell XPS 9315 with 50 s2idle cycles and playback/capture but did not test AMD/Qualcomm or all codec drivers. Device-link/ASoC ordering dependencies matter for backports. Validate multiple links, multiple Peripherals on one link, BPT, runtime resume, system resume, DSP/codec readiness and lockdep before any merge/backport. See [maintainer review](https://lore-kernel.gnuweeb.org/linux-sound/04ea4610-91ba-48ad-8b70-37d2fcc81df1@opensource.cirrus.com/) and [follow-up](https://lore-kernel.gnuweeb.org/linux-sound/61ee2317-bbf0-42cd-a43c-b1374cb69c25@linux.dev/). The series explicitly discloses AI assistance; that is provenance, not evidence of correctness.

5. **Proposed/review — wait for the Qualcomm frame generator to stop before gating hclk:** [November 29 patch](https://lkml.iu.edu/2611.3/15065.html). It reports a separate failure on one Lenovo ThinkPad T14s Gen 7 with a v3.1.0 controller: after the merged IRQ fix, sdw_bus_clk_stop() returned while the frame generator was still enabled in 13/40 traced suspends. The proposed change adds a short delay and polls link/frame-generator status before gating the clock. The submitter reported 34/120 silent starts before and none after on that platform; a different Gen 6/v2.0.0 controller did not reproduce the same failure. This is not merged functionality; the patch states limited controller/multi-master coverage and no stable tag. Call path: runtime suspend -> sdw_bus_clk_stop() -> frame-generator status -> hclk gate. The regression risk is a version-specific status/polling assumption or an unbounded suspend delay; validate controller revision guards, timeout behavior, multi-master and all error exits. This proposal also discloses LLM assistance; treat the measurements as author-reported platform evidence.

6. **Maintainer tree queue — SDCA port constraints:** Mark Brown [applied the v4 three-patch series to sound.git for-7.5](https://lkml.iu.edu/hypermail/linux/kernel/2611.1/08899.html). SDCA terminal constraints can advertise more formats/rates/channels than the selected SoundWire port can carry; the queued change intersects the DAI startup constraints with the selected port properties. This is maintainer-tree queue status, not mainline v7.4-rc5 functionality. Mark's message said linux-next integration would normally follow later and could still be dropped/reverted. Validate DAI startup/hw_params constraints against actual port capabilities and ensure no valid configuration is accidentally removed.

### Evidence-backed trend observations

1. **Bandwidth and lane accounting is a transaction/lifetime problem.** The multi-link review series spans the bus-parameter snapshot, allocator grouping, stream state and per-port lane assignments. A local rollback of one integer is insufficient; the stream runtime and every participating link must return to a mutually consistent state.

2. **Bank state and software snapshots are not interchangeable.** The multi-link review explicitly preserves curr_bank/next_bank because the hardware bank may have switched before a later failure. Error unwinding must distinguish reversible software reservations from hardware-visible state transitions.

3. **SoundWire runtime PM has multiple quiescence conditions.** The merged Qualcomm IRQ fix addresses threaded-handler register access; the later proposed frame-generator patch addresses physical link/frame-generator stop. The asynchronous PM series adds shared-SHIM ordering and serial message-channel concerns. These are distinct conditions, not one generic “wait for suspend” operation.

4. **Port capability intersection is moving into higher-level audio constraints.** The SDCA for-7.5 series intersects terminal and selected-port constraints at DAI startup. This prevents a higher layer from advertising a configuration that the chosen physical port cannot transport.

5. **AI-assisted kernel work is explicitly disclosed in selected SoundWire discussions, but no broad trend is inferred.** The async-PM proposal and Qualcomm frame-generator proposal mention LLM/Claude assistance; maintainer review identified a concrete cross-link race in the former, while the latter documents narrow hardware coverage. Human review, source proof, test breadth and maintainer acceptance remain decisive.

### Source archaeology and access limits

Lesson 25 used exact v7.4-rc5 source links for SoundWire bus enumeration, stream lifecycle, generic bandwidth allocation, Intel/Cadence controller paths and locking/error documentation; repository-scoped commit searches and merge messages; and lore review threads. The GitHub connector does not expose line-level git blame in this workflow, so no local git log/blame execution is claimed. The next-20261202 object browse was inaccessible, so individual linux-next changes are not described. No proprietary hardware history is inferred.

### Next checkpoint

Recheck kernel.org releases and linux-next, scan Linus mainline merges after 693c2e04e3f1, verify whether the SoundWire multi-link/async-PM/Qualcomm frame-generator proposals were merged, dropped or revised, and inspect the sound.git for-7.5 queue. Continue with **Lesson 26 — HDA architecture, Intel HD Audio controller, codec verbs, CORB/RIRB, BDL, DMA, stream tags, interrupts and power management**.



## Checkpoint 2026-12-03 10:13 IST — mainline merges advanced; HDA curriculum completed

### Release and tree status

- [kernel.org](https://www.kernel.org/) search/index reports mainline **7.4-rc5** dated 2026-11-29, stable **7.3.7** dated 2026-11-30, and LTS **6.18.66** and **6.12.120** dated 2026-11-30. Other LTS lines remain listed in the release index. These are release tags, not inferred from Linus development merges. Evidence: [kernel.org release index](https://www.kernel.org/).
- The repository's last confirmed linux-next snapshot is **next-20261202**. The accessible kernel.org page is lagging and the linux-next object-browse endpoint returned HTTP 403 in the previous inspection. No newer linux-next snapshot or its contents are claimed.
- Previous mainline head recorded in the repository: **693c2e04e3f1**. GitHub repository-scoped commit search found subsequent mainline merges on Dec 2–3. The latest returned merge is **d06ce6f1eb5eeffd4ebcfde345dc34a98131d106** (2026-12-03 01:16:28 UTC). Development merges do not by themselves establish a published 7.4-rc6 release.

### Upstream briefing — meaningful merged mainline changes since 2026-12-02 22:16 IST

1. **Merged mainline — vhost used-ring bounds and incomplete fix reverted:** [merge d06ce6f1](https://github.com/torvalds/linux/commit/d06ce6f1eb5eeffd4ebcfde345dc34a98131d106), containing [bounds check 700737df](https://github.com/torvalds/linux/commit/700737df3b825a1b9d0724acfc62b177f1e723df) and [revert 9842e945](https://github.com/torvalds/linux/commit/9842e945a0991c81993ce50926cc5a277ec1e5ba). A prior out-of-order-only wrap fix missed in-order dirty-log replay. The new guard rejects a used batch larger than the virtqueue size in both relevant helpers. Call path: vhost used-ring batching -> vhost_add_used_n()/vhost_add_used_n_in_order(). Hardware/driver relevance: virtio queue completion must never advance beyond ring capacity; validate wrap, dirty logging, in-order/out-of-order paths and adversarial batch counts. Stable Cc is present; backport the coherent revert+guard sequence, not the reverted partial fix.
2. **Merged mainline — UML NAPI lifecycle and Rust module loading:** [merge 0810bd27](https://github.com/torvalds/linux/commit/0810bd27d7bbccb4f579f1fbb1afc98687c4c7c3). [NAPI init-state fix 1d7d3e31](https://github.com/torvalds/linux/commit/1d7d3e3129ac959233b7832f9374140752afa551) records whether NAPI was enabled before disable/delete during a failed open; the commit message includes a panic stack and says static analysis found the path. [UML FD initialization fix 52231818](https://github.com/torvalds/linux/commit/5223181839096ad60d55b98d98497e939247bd0c) initializes optional received FDs to -1 and uses only actually received descriptors. Merge also contains a Rust module-loading fix. Driver lesson: cleanup must be conditional on successful acquisition/initialization, not just entry into a shared close label. Validate every failure point and repeated open/close.
3. **Merged mainline — MMC DMA/SG and remove lifetime fixes:** [merge 0df89587](https://github.com/torvalds/linux/commit/0df89587a56e0f0392a9d5380334fb87ec4f2690). The pull includes restoring the BCM2835 scatterlist after DMA setup failure, marking the end of truncated SG lists, dw_mmc remove races, and not treating a data CRC error as a completed transfer. Call path: MMC request -> SG preparation -> DMA setup/failure unwind -> completion/remove. SoC relevance: the same SG mutation/ownership and partial-transfer accounting issues occur in audio/PCIe/storage DMA clients. Validate DMA setup failure, retries, truncated SG, CRC error and remove with an active request.
4. **Merged mainline — media buffer lifetime and stream-start locking:** [merge 3f963696](https://github.com/torvalds/linux/commit/3f963696da4447986959d4a25c2ed69433ca3665). Includes videobuf2 publishing prepared buffers under mmap_lock and finishing prepared buffers during remove-bufs, plus AMD ISP4 stream-start buffer-list locking/self-deadlock fixes and IPU6 firmware/close ordering. Call path: vb2 buffer prepare/mmap/dequeue/remove and camera stream start/stop. Engineering relevance: buffer visibility, lock order and firmware-running checks apply to capture/audio pipelines. Backport dependencies must include the associated lifetime/locking fixes.
5. **Merged mainline — keyring/RCU teardown:** [merge 305f5f74](https://github.com/torvalds/linux/commit/305f5f74b6933d33fdefc217c4b9a8021098b515). Includes synchronization of key instantiation/rejection against type removal, direct return of user-session keyring where credentials must not be mutated, and rcu_barrier() before module unload for deferred callbacks. Driver lesson: a module cannot be unloaded while its RCU callbacks can still execute code in that module.
6. **Merged mainline — i915 VMA RCU free:** [merge a4e3ddc](https://github.com/torvalds/linux/commit/a4e3ddc683aed1e464b607defe73a0b4c69ec531), containing [4cd3c5bd](https://github.com/torvalds/linux/commit/4cd3c5bdf16789fc8c8736ed1a1a645b8cecb3b6). A lookup under RCU raced object close/free because the free path did not wait for a grace period. kfree_rcu() now protects readers. This is a general lifetime pattern for lockless lookups, not a recommendation to replace explicit references indiscriminately.
7. **Merged mainline — security and device initialization:** the keys merge above also addresses credential mutation and RCU callback lifetime. No additional HDA-specific mainline merge was identified in the inspected latest commit window; HDA Lesson 26 therefore uses the existing v7.4-rc5 source baseline rather than inventing a new HDA trend.

### Evidence-backed trend observations

- **Cleanup state must reflect completed initialization.** UML NAPI and FD fixes both distinguish “resource requested/open attempted” from “resource actually initialized/received.” This is repeated across independent resources and is directly applicable to probe/remove labels in drivers.
- **DMA/queue bounds and partial completion are correctness contracts.** vhost rejects batches exceeding ring capacity; MMC fixes SG restoration and CRC completion semantics. Validate producer/consumer wrap, ring capacity, SG mutation and completion status together.
- **Asynchronous callback lifetime extends beyond object unlink/free.** keyring RCU callbacks, i915 VMA readers and prior io_uring teardown fixes reinforce the need for grace periods/barriers or explicit draining before module/object memory is reclaimed.
- **Media and audio share buffer/firmware/lock-order failure patterns.** vb2 changes demonstrate that buffer publication and stream-start locking are part of correctness, not merely performance.

### Lesson connection and HDA checkpoint

Lesson 26 is the next curriculum step after ALSA/ASoC and SoundWire. It teaches the distinct HDA codec-control rings (CORB/RIRB) versus PCM BDL sample path, stream tags, SDnFMT, LPIB/position and safe DMA/IRQ/PM teardown. Pinned source baseline is v7.4-rc5; no new HDA-specific merge was found in this inspection window.

### Source access and verification limits

- Mainline commit evidence came from GitHub repository-scoped commit search, including exact commit messages and dates.
- kernel.org release status came from the release index search; its accessible page snapshot may lag the newest search-index content.
- linux-next next-20261202 is the last confirmed tag in the repository; individual snapshot objects could not be inspected because browse returned HTTP 403.
- Lore threads/subsystem PRs were not newly found for the HDA-specific window in this run; no unverified review patch is classified as merged.
- The GitHub connector supports file fetch and commit search, not local checkout/git blame; no line-level blame or local git log is claimed.

### Next checkpoint

Recheck kernel.org and linux-next; scan Linus mainline after d06ce6f1; verify follow-up vhost fixes and any new sound/HDA pull; inspect relevant lore threads. Continue with **Lesson 27 — DSP firmware and IPC: remoteproc, RPMsg, mailbox, shared memory, SCMI and audio offload lifecycle**.


## Checkpoint 2026-12-03 22:15 IST — remoteproc/DSP IPC lesson; mainline and subsystem reliability scan

### Release and tree status

- [kernel.org active releases](https://www.kernel.org/) reports mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66** and **6.12.120** (2026-11-30), **6.6.163** and **6.1.193** (2026-11-23), and **5.15.227 / 5.10.276 [EOL]** (2026-12-01). The latest indexed linux-next snapshot remains **next-20261202** (2026-12-02). Sources: [kernel.org index](https://www.kernel.org/) and [active release definitions](https://www.kernel.org/releases.html).
- Previous repository checkpoint: 2026-12-03 10:13 IST, mainline head then recorded as d06ce6f1 after the Dec 2/3 scan. A fresh GitHub commit search for torvalds/linux returned d06ce6f1 as the newest merge at 2026-12-03 01:16:28 UTC; no later mainline merge was returned in the inspected result set.
- linux-next tag next-20261202 is confirmed by kernel.org; its individual object browse was not successfully inspected. Do not infer that no linux-next changes exist.

### Briefing — merged mainline since the previous checkpoint

1. **vhost used-ring capacity guard and revert — merged mainline:** [merge d06ce6f1](https://github.com/torvalds/linux/commit/d06ce6f1eb5eeffd4ebcfde345dc34a98131d106), [guard 700737df](https://github.com/torvalds/linux/commit/700737df3b825a1b9d0724acfc62b177f1e723df), [revert 9842e945](https://github.com/torvalds/linux/commit/9842e945a0991c81993ce50926cc5a277ec1e5ba). The previous wrap-only adjustment missed in-order dirty-log replay. New checks reject used batches larger than queue capacity in both helpers. Impact: virtio/vhost completion must preserve ring bounds across wrap and dirty logging. Backport the coherent revert+guard, not the reverted partial fix; validate both in-order/out-of-order and wrap cases.
2. **UML lifecycle cleanup — merged mainline:** [merge 0810bd27](https://github.com/torvalds/linux/commit/0810bd27d7bbccb4f579f1fbb1afc98687c4c7c3), [NAPI state fix 1d7d3e31](https://github.com/torvalds/linux/commit/1d7d3e3129ac959233b7832f9374140752afa551), [FD initialization 52231818](https://github.com/torvalds/linux/commit/5223181839096ad60d55b98d98497e939247bd0c). Failure cleanup previously disabled/deleted NAPI before it had been initialized; optional received FDs were also used without proving they arrived. Track successful acquisition/initialization explicitly. Validate every probe/open failure label and repeated open/close.
3. **MMC DMA/scatterlist and remove fixes — merged mainline:** [merge 0df89587](https://github.com/torvalds/linux/commit/0df89587a56e0f0392a9d5380334fb87ec4f2690). Includes restoring the BCM2835 scatterlist after DMA setup failure, marking truncated SG ends, dw_mmc remove-race fixes and correct CRC-error completion semantics. Impact extends to audio/PCIe/storage DMA clients: validate SG mutation, retry and partial completion as one ownership contract.
4. **Media buffer publication and stream-start locking — merged mainline:** [merge 3f963696](https://github.com/torvalds/linux/commit/3f963696da4447986959d4a25c2ed69433ca3665). vb2 buffer publication/removal is synchronized with mmap locking; ISP stream-start buffer-list and self-deadlock fixes protect concurrent capture setup. Relevance: audio/video buffer visibility and firmware/stream teardown require explicit lock and lifetime rules.
5. **Keyring SRCU/RCU module lifetime — merged mainline:** [merge 305f5f74](https://github.com/torvalds/linux/commit/305f5f74b6933d33fdefc217c4b9a8021098b515). Type removal is synchronized with instantiation/rejection; module exit waits for deferred RCU callbacks. General lesson: unregistering an object is not sufficient if callbacks can still execute module code.
6. **i915 VMA RCU free — merged mainline:** [merge a4e3ddc](https://github.com/torvalds/linux/commit/a4e3ddc683aed1e464b607defe73a0b4c69ec531), [change 4cd3c5bd](https://github.com/torvalds/linux/commit/4cd3c5bdf16789fc8c8736ed1a1a645b8cecb3b6). RCU lookup raced with immediate free; kfree_rcu defers reclamation through a grace period. Apply RCU reclamation only when reader protocol truly uses RCU; explicit references remain necessary for longer-lived ownership.
7. **DSP/remoteproc review watch — proposal/review, not merged status:** the [AMD MBV BRAM RPMsg patch series](https://lists.openwall.net/linux-kernel/2026/10/14/2629) describes reserved-memory carveouts, resource-table exposure, mailbox notification, process-context RX dispatch, write-combined vring ordering and mailbox/clock sequencing. It is evidence of design discussion, not proof of merge. The [remoteproc mailing-list topic index](https://lore-kernel.gnuweeb.org/linux-remoteproc/topics_new.html) shows late-November threads on Qualcomm crash recovery, GLINK wakeup/channel teardown and K3 remoteproc changes; each must be individually checked before assigning merged status.

### Evidence-backed trend observations

- **Initialization-aware cleanup:** NAPI and FD fixes, plus the previous MMC/PM/audio examples, repeatedly show that a shared error label must know which resources were actually acquired or enabled.
- **Queue/DMA ownership is a cross-subsystem reliability theme:** vhost ring bounds, MMC SG restoration and media buffer publication all require explicit producer/consumer and lifetime contracts.
- **Asynchronous readers outlive unlink:** RCU/SRCU callback fixes demonstrate why object removal must be followed by grace-period/callback draining before module or object memory release.
- **Heterogeneous IPC has layered ownership:** remoteproc firmware/carveouts, virtio vrings, RPMsg endpoints, mailbox notifications and audio DMA buffers each have distinct lifetime/coherency contracts. The AMD review series illustrates clock ordering and write-combined vring notification concerns; it is not evidence of universal platform behavior.

### Lesson 27 source archaeology

Lesson 27 uses v7.4-rc5 remoteproc/RPMsg/mailbox/SCMI source and framework docs. The kernel documentation describes AMP remote processors and virtio-based RPMsg channels; the NXP i.MX DSP User Guide is included as a vendor-specific architecture example, not as a generic SoC claim. The AMD MBV BRAM series is used only as a review/design example. GitHub connector access supports repository file fetch and commit search, not a local checkout or line-level git blame; no local git log/blame is claimed.

### Next checkpoint

Recheck kernel.org stable/LTS and linux-next; inspect Linus merges after d06ce6f1; verify remoteproc topics and AMD mailbox/RPMsg series status; inspect any new sound/DSP/SCMI pulls. Continue with **Lesson 28 — networking foundations: net_device, NAPI, SKB lifecycle, DMA rings, ethtool, PHY/phylink, RSS and XDP**.


## Checkpoint 2026-12-03 23:19 IST — Lesson 28 networking and current upstream scan

### Release and tree status
- kernel.org index: mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66 / 6.12.120** (2026-11-30), **6.6.163 / 6.1.193** (2026-11-23); 5.15.227 and 5.10.276 are marked EOL (2026-12-01). Latest confirmed linux-next tag remains **next-20261202**; no next-20261203 tag was visible in the inspected kernel.org index.
- Previous checkpoint: 2026-12-03 22:15 IST, latest recorded Linus merge d06ce6f1. Fresh Git mirror results still show vhost merge d06ce6f1 and related vhost commit 700737df as recent head activity; no newer distinct Linus merge was established in the inspected results.
- linux-next individual objects remain unverified; kernel.org documents linux-next as a holding tree for next merge-window patches, not released mainline functionality.

### Briefing — 3–8 selected items
1. **Merged mainline — vhost used-ring capacity:** [merge d06ce6f1](https://github.com/torvalds/linux/commit/d06ce6f1eb5eeffd4ebcfde345dc34a98131d106), [guard 700737df](https://github.com/torvalds/linux/commit/700737df3b825a1b9d0724acfc62b177f1e723df), [revert 9842e945](https://github.com/torvalds/linux/commit/9842e945a0991c81993ce50926cc5a277ec1e5ba). Reject batches larger than virtqueue capacity in the relevant used-ring paths; the prior wrap-only approach missed in-order dirty-log replay. Driver impact: validate producer/consumer wrap and ring capacity; backport the complete revert+guard sequence rather than the incomplete intermediate fix.
2. **Merged mainline — UML NAPI initialization-aware cleanup:** [merge 0810bd27](https://github.com/torvalds/linux/commit/0810bd27d7bbccb4f579f1fbb1afc98687c4c7c3), [fix 1d7d3e31](https://github.com/torvalds/linux/commit/1d7d3e3129ac959233b7832f9374140752afa551). Avoid disabling/deleting NAPI that failed before successful setup. This directly reinforces net_device open/stop failure unwind; test every partial-open stage and repeated open/close.
3. **Merged mainline — virtio device OF-node lifetime:** [commit b31ad78](https://github.com/torvalds/linux/commit/b31ad78) releases the OF node when unregistering the virtio device. Device-tree reference lifetime matters in virtual and physical device enumeration.
4. **Merged mainline — vhost worker teardown:** [commit 803b45f](https://github.com/torvalds/linux/commit/803b45f) synchronizes worker freeing during vhost-net teardown. Queue workers and network-device removal must not race freed queue state.
5. **Merged mainline — AMT relay tunnel validation/lifetime:** [merge 3438691](https://github.com/torvalds/linux/commit/3438691) includes authenticated-update gating and a use-after-free fix when membership update re-arms a freed tunnel. Network control-plane inputs need validation and asynchronous tunnel lifetime protection.
6. **Merged mainline — BPF/XDP verifier and memory safety fixes:** examples in the BPF fixes history include [2fc7a17](https://github.com/torvalds/linux/commit/2fc7a1733992e28d4c89f57e2c237b85b236d83c) (reject slices beyond XDP packet end), [766907c](https://github.com/torvalds/linux/commit/766907c) (fail loads from an unset network header), and [401fce9](https://github.com/torvalds/linux/commit/401fce9) (clear bytes added by bpf_msg_push_data). These are verifier/helper correctness fixes, not new XDP API claims.
7. **Networking subsystem review watch:** [netdev tree activity](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/) includes Intel i40e/iavf lifetime and cleanup fixes in the netdev merge history, including ASQ command buffer leak on init failure and TX ring cleanup after RX allocation failure. Treat individual commits as merged only when their Linus merge is visible; do not infer a fresh net-next feature from a subsystem branch listing.

### Evidence-backed trend observations
- **Partial initialization must be represented explicitly:** UML NAPI and i40e/iavf allocation cleanup show why ndo_open error paths must track successful acquisition, not jump through unconditional teardown.
- **Queue bounds and completion ownership are cross-layer contracts:** vhost ring capacity, NIC TX/RX rings and XDP packet bounds require strict bounds and ownership checks.
- **Asynchronous teardown is a recurring network reliability theme:** vhost worker synchronization, AMT tunnel UAF and NIC ring cleanup show unregistering an object is not enough while workers/callbacks may still reference it.
- **BPF/XDP safety relies on verifier and helper invariants:** packet-bound, header-state and data-initialization fixes demonstrate that driver XDP integration must preserve metadata/data bounds and correct helper semantics.

### Source and evidence limits
- Release status from kernel.org index; Linus merge history from the Google Git mirror; exact commit links above.
- Search results do not establish a new net-next release or prove absence of every subsystem proposal. The latest visible linux-next tag is next-20261202; object-level snapshot scan was not available.
- No line-level git blame/local checkout is claimed. Source archaeology uses pinned source, merge messages and exact commit changes.
- Lesson 28 lab is a userspace model; no hardware/network benchmark or kernel module validation is claimed.

### Next checkpoint
Recheck kernel.org releases and linux-next; scan Linus merges and netdev/bpf pulls; inspect NAPI, XDP and netdev mailing-list review status. Continue with **Lesson 29 — VFS and filesystem fundamentals: inode/dentry/path, file operations, page cache, writeback, mount namespaces and filesystem driver lifecycle**.

## Checkpoint 2026-12-04 05:15 IST — Lesson 29 VFS/filesystem and cross-subsystem upstream scan

### Release and tree status
- [kernel.org active release index](https://www.kernel.org/) still lists mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66 / 6.12.120** (2026-11-30), **6.6.163 / 6.1.193** (2026-11-23), and **5.15.227 / 5.10.276 [EOL]** (2026-12-01).
- Latest indexed linux-next remains **next-20261202**. No next-20261203 snapshot was visible in the inspected index. linux-next object-level scan is incomplete; no individual patch is represented as merged/released based on the next tree.
- Previous repository checkpoint: 2026-12-03 23:19 IST. Mainline mirror now shows additional merged subsystem activity, including pmdomain, LSM, SELinux, clock and filesystem changes. Mainline commits after the v7.4-rc5 release are development-tree status, not a claim that they are included in the v7.4-rc5 tag or in a released stable kernel.

### Briefing — selected meaningful changes

1. **Merged mainline — XFS/iomap folio and extent ordering:** [XFS fixes merge f802b655](https://github.com/torvalds/linux/commit/f802b6558eb81bd5888d761a0cdc8afe5fd8c941). The pull includes fixes for dirty folios and extent-map changes, DIO completion before extent swapping, DAX restrictions on zoned inodes, mmap locking during file-attribute changes and ordering proc/sysfs init/teardown. The iomap change rounds the scan end to the filesystem block boundary around EOF because a delalloc reservation covers a whole block; punching only the beyond-EOF portion can also remove backing required by dirty data in the same block. Another XFS change invalidates whole folios before changing the block map, rather than relying on truncate behavior for a large folio straddling a range. Impact: filesystems must coordinate folio dirty state, GUP pins, DIO, extent updates and block reservations. Backports should include the full invariant/fix set and be validated with large folios, dirty EOF blocks, DIO and reflink/CoW cases.
2. **Merged mainline — dcache alias semantics for unlinked network inodes:** [a522dd871024](https://github.com/torvalds/linux/commit/a522dd871024a0f065bfa7638afdb929607f58fc). A prior check rejected __d_obtain_alias() with -ESTALE after inode marks were removed. That is invalid for network filesystems: NFS/FUSE file-handle lookup can legitimately obtain an inode with i_nlink == 0 while a remote client/server still keeps the object alive. The fix restores alias lookup/creation and documents that FS_DELETE_SELF notification/mark cleanup is a separate concern. Call path includes exportfs file-handle decode → filesystem fh_to_dentry()/get_parent() → d_obtain_alias(). Compatibility: network filesystems relying on file handles must be tested; fsnotify tests must account for a second FS_DELETE_SELF on a later alias/close as described by the commit. Stable was explicitly Cc'd; actual stable backport status must be checked separately.
3. **Merged mainline — generic power-domain lifetime and provider cleanup:** [pmdomain merge 1ec0c472](https://github.com/torvalds/linux/commit/1ec0c4729b0d5827e0f1049295333cd07d8bf968). The core waits for device-link removals before dropping genpd->dev, clears freed state arrays, and provider fixes balance references/notifiers/clocks on probe/remove failures. A MediaTek mt8183 audio-domain fix avoids trusting partially-on firmware state, which had caused silent audio. Hardware impact: dependent devices must not observe a provider object or power state after its backing device/resources are freed. Validate deferred probe, failed probe, sync_state and repeated bind/unbind; don't transplant provider-specific register sequences to other SoCs.
4. **Merged mainline — LSM overlayfs copy-up credentials:** [LSM merge 6f459d73](https://github.com/torvalds/linux/commit/6f459d73d653ad8c9dd2051be19a4b8b0c279886). If an earlier LSM hook allocates replacement credentials and a later hook fails, the wrapper now drops the allocated credentials and resets the output to NULL. This closes an error-path leak in overlayfs copy-up. Validate multiple stacked LSMs and failure after a prior hook succeeds.
5. **Merged mainline — clock/power integration:** [clock fixes merge 19cc08c1](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d). Qualcomm Glymur adds collapse voting for PCIe/PHY power domains shared with other masters and retains USB domains to preserve configuration across suspend; Exynos audio clock probe now handles deferred power-domain/clock availability and runtime-resumes before proceeding. Impact: PCIe/USB/audio drivers must respect shared power-domain ownership and PM ordering. Validate suspend/resume, probe deferral and concurrent domain users.
6. **Merged mainline — filesystem pull context:** [XFS merge f802b655](https://github.com/torvalds/linux/commit/f802b6558eb81bd5888d761a0cdc8afe5fd8c941) includes race, locking, DIO and folio/extent ordering fixes. A CIFS fixes merge is visible in mainline history, but individual CIFS changes were not inspected deeply enough here to claim behavior changes.
7. **Mainline status caveat:** kernel.org still publishes v7.4-rc5 as current mainline tag. Linus' Git development branch contains later merges (including rc6-targeted fixes) but they are not a released v7.4-rc6. Do not backport a merge tag as a stable release without checking dependencies and target branch.

### Evidence-backed trend observations
- **Folio/extent coordination:** XFS/iomap fixes repeatedly emphasize that dirty folios, large-folio invalidation, DIO and block-map changes must be serialized as one filesystem invariant.
- **Remote inode reachability differs from local link count:** file-handle-based network filesystems can legitimately resolve an unlinked inode; i_nlink == 0 alone cannot be a universal stale-handle test.
- **Failure unwind must release exactly what was acquired:** pmdomain notifier/clock/reference fixes and LSM credential cleanup are examples across distinct frameworks.
- **Power-domain sharing affects unrelated I/O:** PCIe/USB/audio clock fixes show that a device's apparent local PM transition may be constrained by other domain users and firmware state.

### Source archaeology and evidence limits
- Lesson 29 pins the VFS/path lookup/namei/filemap/superblock and blk-mq documentation to v7.4-rc5. Commit diffs inspected include XFS merge f802b655, dcache alias fix a522dd871024, pmdomain merge 1ec0c472, LSM merge 6f459d73 and clock merge 19cc08c1. The XFS pull message explicitly describes races, ordering, missing locks and proc/sysfs teardown; the dcache commit explains NFS/FUSE file-handle semantics and cites its fsnotify predecessor.
- kernel.org release index and Google Git mirror were inspected. The latest linux-next tag is confirmed, but full object-by-object snapshot inspection is not claimed. Some lore/fsdevel searches did not return sufficiently verifiable new threads for this narrow checkpoint; no unverified proposal is promoted to merged status.
- GitHub connector supports file/commit fetch, not a local checkout; no line-level git blame or local git log is claimed.
- Lesson 29 lab is a userspace model only. No kernel, real filesystem, block/NVMe, crash-consistency or hardware validation is claimed.

### Next checkpoint
Recheck kernel.org release and linux-next; inspect Linus fs/block/NVMe merges and fsdevel/block discussions; follow XFS/iomap folio fixes and dcache/file-handle follow-ups. Continue with **Lesson 30 — Block layer and blk-mq: bio/request lifecycle, queue limits, schedulers, DMA mapping, flush/FUA, timeouts and NVMe host drivers**.


## Checkpoint 2026-12-04 19:15 IST — Lesson 30 block layer / blk-mq / NVMe

### Release and tree status
- [kernel.org active releases](https://www.kernel.org/) lists mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66 / 6.12.120** (2026-11-30), **6.6.163 / 6.1.193** (2026-11-23), and **5.15.227 / 5.10.276 [EOL]** (2026-12-01).
- Latest visible linux-next snapshot is **next-20261203**. Tag confirmed; individual snapshot objects were not reviewed. linux-next is a staging tree, not a release.
- Linus mainline repository-scoped commit search shows additional commits since 2026-12-04 05:15 IST. These are merged mainline development history, not evidence of a new released 7.4 version.

### Briefing — selected changes
1. **Merged mainline — blk-mq queue removal synchronization:** [495f22c5](https://github.com/torvalds/linux/commit/495f22c5a99ac38e527294cdc4f3972718b9bee0). Previously tag-set unquiesce walked queues under quiesce_lock/RCU while queue removal unlinked and freed nested hctx state without the same lock. RCU retained request_queue but not hctx. The fix takes quiesce_lock around list removal. Commit documents PREEMPT_RT KASAN UAF in blk_mq_run_hw_queues during NVMe reset versus namespace removal. Stable Cc is present; check actual target stable tree before claiming backport. Validate reset/unquiesce against namespace removal with PREEMPT_RT/KASAN/lockdep.
2. **Merged mainline — mpt3sas NVMe PRP-list bounds:** [dd6ff53a](https://github.com/torvalds/linux/commit/dd6ff53a2706628cdd08edb202e36153de22fec9). A 4 KiB PRP page has 512 8-byte slots, but the final slot can be a chain pointer, leaving 511 data entries. PRP1 covers a possibly partial first page, so an unaligned O_DIRECT buffer can need an extra PRP. The commit documents an arm64/SMMUv3 KASAN overrun and lowers this driver's limit to 511 NVMe pages. Do not generalize the numeric cap to unrelated controllers; derive descriptor geometry. Validate boundary offsets, KASAN and IOMMU faults.
3. **Merged mainline — block/NVMe fixes merge:** [a904dcf3](https://github.com/torvalds/linux/commit/a904dcf3fdf29cdac99ea354789bc5c82df0d5ad). Maintainer pull describes NVMe/TCP TLS record and handshake callback lifetime, subsystem-lock deadlock, gendisk leak, stop-AEN-before-ANA teardown, namespace removal, target queue-binding rollback, overflow-safe target-file ranges and short-read/write handling. Validate failed connect, reconnect, TLS records, ANA changes and target short I/O.
4. **Merged mainline — SCSI/RPMB lifetime:** [4f069ab1](https://github.com/torvalds/linux/commit/4f069ab1ec243e6b60dc438772905855c60774e8). UFS RPMB child-device lifetime is decoupled from devres to avoid UAF; frame routing/teardown is mutex-protected. Validate failed probe, unbind during requests and regulator/M-PHY rollback.
5. **Merged mainline — ext4 flex_bg inode allocation:** [06954d44](https://github.com/torvalds/linux/commit/06954d44c6d0e8f3c1b0d7961ae217795b734c37). The commit describes sibling-directory inode-table contention and wasted reads under buffer locks. It changes group preference and reports a workload-specific improvement from about 290k to 780k empty files/s for its stated 16-task NVMe test. Not a universal performance claim; reproduce with matching geometry/workload.

### Evidence-backed trends
- Nested queue lifetime matters: RCU protection of an outer queue does not automatically retain hctx allocations; list membership and release need a shared synchronization contract.
- Descriptor geometry must include offsets and metadata slots: max transfer depends on first-page offset, chain-pointer reservation and mapped pages, not nominal bytes alone.
- Asynchronous storage teardown recurs across NVMe TLS callbacks, ANA work, namespace removal and RPMB requests; drain callbacks/work/references before release.
- Queue/layout tuning is workload-dependent; ext4 evidence must retain filesystem geometry and workload conditions.

### Source archaeology and limits
- Exact commit messages/diffs inspected: 495f22c5, dd6ff53a, a904dcf3, 4f069ab1 and 06954d44. Commit messages provide the race, KASAN, PRP arithmetic, maintainer rationale and ext4 workload methodology.
- Kernel.org release index and Linus repository commit search inspected. next-20261203 tag confirmed, but individual linux-next objects not reviewed. See [kernel.org linux-next guidance](https://www.kernel.org/doc/man-pages/linux-next.html).
- GitHub connector exposes file/commit fetch but no local checkout or line-level git blame; no local git log/blame is claimed.
- Lesson 30 lab is a userspace C11 model only; no kernel, NVMe, DMA/IOMMU, PCIe, power-cut or physical storage test is claimed.

### Next checkpoint
Recheck releases/linux-next and Linus block/NVMe/SCSI merges; inspect linux-block/lore discussions; track blk-mq quiesce lifetime, PRP/SGL limits, NVMe fabrics callback teardown, flush/FUA and ext4/XFS folio interactions. Next: **Lesson 31 — NVMe advanced host/target and fabrics: admin/I/O queues, PRP/SGL, MSI-X, ANA/multipath, NVMe-oF, TLS/authentication, reset/reconnect and performance**.


## Checkpoint 2026-12-05 06:11 IST — Lesson 31 NVMe host/target/fabrics

### Repository reconciliation
- Inspected main-branch PROGRESS, curriculum, README, interview bank, upstream watch and driver lifecycle track before starting.
- The prior docs named Lesson 31 as next, but the expected Lesson 31 lesson and lab files did not exist on main (GitHub contents API returned 404). This run creates Lesson 31 rather than assuming the earlier conversational completion claim was accurate.
- Existing question bank ended at 426; this lesson adds 427–436. Existing progress ledger recorded 30 completed lessons.

### Release/tree status
- kernel.org lists mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66 / 6.12.120** (2026-11-30), **6.6.163 / 6.1.193** (2026-11-23), and **5.15.227 / 5.10.276 [EOL]** (2026-12-01). [kernel.org](https://www.kernel.org/)
- Latest visible linux-next is **next-20261204** (2026-12-04). Tag presence verified; full object-level review not completed. It is a staging snapshot, not a release.
- Linus mainline has later development merges than published 7.4-rc5. [0d72e70d](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/0d72e70dfd66108a44c9b6a8bb7f04b3e9b07ae1) merges non-MM fixes including IPC receive permission rechecks after IPC_SET revocation and OCFS2/JBD2 teardown ordering. [47cee946](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/47cee94623de673b71c27c69a23228c8eaaf6fe4) merges sound-7.4-rc6 fixes: PCM mmap/buffer lifetime, OSS substream linking restrictions, timestamp calculation, ASoC PLL restart and device-specific HDA/USB-audio fixes. These are merged development commits, not evidence of a published 7.4-rc6 release.
- No new NVMe-specific mainline change after the previous 2026-12-04 19:15 checkpoint was sufficiently verified in this run.

### Brief upstream briefing
1. **Merged mainline — IPC permission race:** [0d72e70d](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/0d72e70dfd66108a44c9b6a8bb7f04b3e9b07ae1) pulls fixes that recheck receive permission when IPC_SET revocation races with a blocked receiver being placed on the wait list. Validate blocked receivers, permission revocation and queue wakeup ordering.
2. **Merged mainline — ALSA PCM mmap/buffer lifetime:** [47cee946](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/47cee94623de673b71c27c69a23228c8eaaf6fe4) merges sound fixes prohibiting PCM buffer allocation/free changes during mmap and rejecting incompatible hw_params changes while mapped. It also blocks PCM linking to/from OSS substreams. Validate mmap users, hw_params error paths, stream linking and close/unmap races.
3. **Merged mainline — ASoC PLL restart:** the same sound merge includes NAU8822 PLL reprogramming after disable. Validate physical clock configuration across repeated stream start/stop.
4. **Released/stable — kernel.org release index:** versions above are the currently listed release artifacts; 5.15 and 5.10 are marked EOL.
5. **linux-next — next-20261204:** snapshot identified only; no individual patch status claimed.

### Evidence-backed trend observations
- Mapping/object lifetime is explicit across subsystems: previous NVMe/TLS/ANA/queue teardown fixes and current PCM mmap lifetime fixes both require draining asynchronous users before reallocation/free.
- Authorization must be revalidated at consumption: IPC_SET demonstrates that checking permissions only before sleeping is insufficient when state can change before message consumption.
- Power-cycle/restart reconfiguration matters: ASoC PLL restart fix shows logical stream state and physical clock state can diverge across power transitions.

### Source archaeology and limits
- Lesson 31 links are pinned to v7.4-rc5: NVMe host core/PCI/TCP/RDMA/FC/fabrics, target core/configfs/TCP, NVMe docs, block docs and DMA API.
- Linus merge messages reviewed for 0d72e70d and 47cee946. The sound merge describes PCM buffer/mmap lifetime and codec PLL restart fixes.
- GitHub connector provides file/commit fetch but no local checkout or line-level blame; no local git log/blame is claimed.
- linux-next tag confirmed but object-level changes remain unverified. No physical NVMe/fabrics, kernel build or target interoperability result is claimed.

### Next checkpoint
Recheck kernel.org releases and linux-next; inspect NVMe/block merge messages and linux-nvme/lore review threads; prioritize host/target lifetime, fabrics reconnect, TLS/authentication, ANA and queue-generation correctness. **Next: Lesson 32 — DRM/KMS graphics architecture: GEM/TTM, PRIME/dma-buf, atomic modesetting, display pipelines, fences, IRQs and GPU recovery.**


## Checkpoint — 2026-12-05 17:10 IST (Asia/Kolkata)

### Release and integration status

- kernel.org currently lists mainline **7.4-rc5** (2026-11-29), stable **7.3.7** (2026-11-30), LTS **6.18.66** and **6.12.120** (2026-11-30), plus **6.6.163** and **6.1.193**. **5.15.227** and **5.10.276** are marked EOL. Source: https://www.kernel.org/ and https://www.kernel.org/releases.html
- Latest linux-next snapshot visible on the kernel.org index: **next-20261204**. Its exact object contents were not independently browsed in this run; no individual change is classified as linux-next based only on the tag name.
- Mainline Gitiles shows post-v7.4-rc5 merge activity. The kernel.org release tag remains 7.4-rc5; these post-tag merges are mainline development, not a new stable release.

### Briefing: relevant mainline merges since the prior recorded storage checkpoint

1. **Merged mainline — DRM fixes:** [2076c0591c1f](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/2076c0591c1f232f3c1e6ce047f189bcf59610b4), Linus merge of drm-fixes-2026-12-05-2. The merge message lists dma-fence timestamp ordering, TTM BO destruction in a move-to-null path, Panthor partial unmaps/syncobj handling, Nouveau interrupt arming and several bridge/display fixes. Impact: fence timestamp ordering affects userspace timeline observations; TTM cleanup and partial-unmap correctness affect BO lifetime and GPU VA safety. Backport only with the dependent driver/core context; validate fence ordering, partial unmap boundaries, reset and error unwind.
2. **Merged mainline — DRM misc fixes:** [f4d779ddb87d](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f4d779ddb87df93d193db5a1f01feea1c9057c60). Merge message separately lists dma-fence timestamp ordering, TTM BO lifetime, Panthor partial unmaps and bridge reset/disable fixes. This corroborates the graphics lesson's synchronization and object-lifetime emphasis; it is a second merge message, not by itself proof of a broad trend.
3. **Merged mainline — sched_ext fixes:** [1f9c740f15da](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/1f9c740f15dae336d5dea23faf51e451e7e9f55b). Maintainer pull describes unbounded format-string reads in BPF scheduler kfuncs, stale scheduler pointers on task exit, dispatch locking races and core-scheduling capability enforcement. Driver relevance: scheduler callbacks and BPF policy have strict lifetime/locking contracts; test under task exit, shared dispatch queues and core scheduling.
4. **Merged mainline — KVM fixes:** [5dff0c81e94c](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/%2B/5dff0c81e94cd72d52bdfbb6044462c1be10f8d0). Pull message includes bounds validation for guest-controlled interrupt identifiers during restore. Virtual-device lesson: validate guest-provided state before using it to index host-managed structures; exercise malformed migration/restore state.
5. **Proposed/review — IOMMU live-update state preservation:** [v8 00/18 discussion](https://lists.openwall.net/linux-kernel/2026/11/23/386). Mailing-list index shows an IOMMU live-update series with VT-d restore/reclaimed domain-ID patches. The v8 cover letter states it preserves IOMMU page tables, root/context entries and domains across live-update kexec, with restrictions on preserved file-backed mappings and early restore/reattach. This is a proposed series based on linux-next, not merged functionality; compatibility depends on LUO/iommufd/VT-d dependencies and requires live-update selftests plus device/VM DMA validation.
6. **Proposed/review — VFIO NVIDIA vGPU variant:** [v5 series in LKML index](https://lore-kernel.gnuweeb.org/nova-gpu/20261204144900.286240-1-xinmengs%40nvidia.com/T/). The index shows a Rust VFIO variant-driver series. The cover letter says this v5 series depends on separate Rust VFIO PCI abstractions and a vGPU manager series; it coordinates VF instance create/reset/release with the PF through typed SR-IOV APIs and restricts BAR1 access. A reviewer replied in-thread; it remains proposed/review, not merged Rust VFIO support. Validate PF/VF lifetime, first-open/last-close, FLR, BAR bounds and host/guest DMA isolation.

### Evidence-backed trend observations (interpretation)

- **Graphics lifetime/synchronization:** two DRM merge summaries list fence ordering, TTM object cleanup and partial-unmap fixes. This is repeated evidence of recurring correctness work around asynchronous GPU memory lifetime, not evidence that every driver shares the same bug.
- **BPF scheduler lifetime and locking:** sched_ext fixes address task-exit stale references, dispatch locking and capability constraints in one maintainer pull. Follow future fixes before inferring a multi-release trend.
- **Guest-controlled state validation:** KVM restore fixes explicitly bound guest-provided interrupt identifiers. This reinforces input-validation practice for virtualization state restore; one pull is a change, not a trend.
- **AI-assisted engineering:** the DRM merge message remarks on small MediaTek fixes being produced with an “AI hammer”. This is maintainer commentary, not evidence that AI-generated changes are independently reliable or that a general adoption trend has been quantified. Review, tests and hardware validation remain mandatory.

### Source and verification limits

- Release status came from kernel.org; mainline merge descriptions from the Torvalds Gitiles mirror; proposed/review activity from the LKML archive index.
- The exact diffs for every commit listed above were not all inspected in this run. The merge-message scope is reported as such; do not infer per-file implementation details without opening each commit diff.
- No full kernel build, DRM KUnit, IGT, VKMS, QEMU GPU, physical display, DMA/IOMMU or GPU reset test was performed as part of this upstream review.

### Next checkpoint

Compare against mainline head after the December 5 DRM/sched_ext/KVM merges; recheck kernel.org for a new RC/stable/LTS and linux-next snapshot; inspect exact diffs and maintainer threads before promoting any proposed IOMMU/VFIO work.


## Checkpoint 2026-12-06 17:10 IST — Lesson 33 virtualization

### Release and integration status
- [kernel.org](https://www.kernel.org/) currently reports mainline **7.4-rc5** (2026-11-29), stable **7.3.8** (2026-12-06), and LTS **6.18.67, 6.12.121, 6.6.164 and 6.1.194** (2026-12-06). It lists **linux-next next-20261204** (2026-12-04). linux-next is integration testing, not a released kernel. [Source](https://www.kernel.org/)
- The previous checkpoint was 2026-12-04 19:15 IST. The current release page confirms newer stable/LTS point releases. This run did not obtain a complete, reliable Linus merge-log delta or subsystem PR review set for Dec 5–6; no new virtualization mainline merge is claimed on that basis.
- Kernel.org's release taxonomy distinguishes mainline prepatch, stable and longterm maintenance trees. [Release model](https://www.kernel.org/releases.html)

### Relevant implementation evidence (baseline, not a new merge claim)
1. **Released baseline source — virtio ring DMA compatibility:** [v7.4-rc5 virtio_ring.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/virtio/virtio_ring.c). The implementation explicitly handles legacy DMA-quirk devices differently from devices using the DMA API. Engineering implication: do not cargo-cult legacy bypass behavior into a new driver; validate device feature negotiation, DMA domain and platform contract.
2. **Released baseline source — VFIO core and no-IOMMU policy:** [v7.4-rc5 vfio_main.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/vfio/vfio_main.c) and [VFIO documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/vfio.rst). VFIO's design makes the IOMMU isolation requirement explicit and exposes compatibility versus newer cdev/iommufd access models. No-IOMMU operation is not secure passthrough.
3. **Current public VFIO documentation:** [VFIO driver API](https://docs.kernel.org/driver-api/vfio.html) describes group/device use and mapping. Interface details must be checked against the target kernel; current docs may evolve beyond the v7.4-rc5 teaching baseline.

### Evidence-backed engineering observations
- **DMA ownership crosses trust boundaries:** guest GPA, host HPA and device IOVA must remain distinct. Queue descriptors and IOTLB mappings are security-sensitive objects, not just performance metadata.
- **Isolation is topological as well as software-defined:** a VF is not independently assignable merely because it has a BDF. IOMMU group/ACS and shared reset/firmware resources determine real isolation boundaries.
- **Migration is a device-state contract:** guest RAM copying alone is insufficient. In-flight DMA, queue indices, interrupt state, firmware state and destination compatibility must be represented or quiesced.
- **Teardown is a DMA safety proof:** stopping a queue or timing out does not prove posted writes are drained. IOVA reuse must follow a documented idle/reset boundary.

### Lesson 33 connection
The lesson uses Linux v7.4-rc5 as a pinned teaching baseline for KVM, virtio, vhost, VFIO, iommufd and PCI SR-IOV. The lab is a userspace model and does not establish hardware isolation. Proposed or linux-next changes are not promoted to released behavior without a separately verified merge/release reference.


## Checkpoint 2026-12-06 18:11 IST — Lesson 34 Rust for Linux

### Release and integration status
- kernel.org reports mainline **7.4-rc5** (2026-11-29), stable **7.3.8** (2026-12-06), LTS **6.18.67, 6.12.121, 6.6.164 and 6.1.194** (2026-12-06), and linux-next **next-20261204** (2026-12-04). linux-next is integration testing, not a release. [Kernel.org](https://www.kernel.org/) · [release model](https://www.kernel.org/releases.html)
- Previous checkpoint: 2026-12-06 17:10 IST. Mainline mirror exposes additional 7.4-rc6 fix merges dated Dec 5.

### Selected merged-mainline changes (not stable-release claims)
1. **BPF fixes — f675d60c148fd68d967d27270c79c75ad665d9c1.** Maintainer summary lists UAF fixes for links to modules still loading and inode storage, RCU-grace-period destruction for inode storage, rejection of raw-tracepoint/kprobe-multi links on modules still loading, skb checksum/transport-header fixes and buildid input validation. Impact: asynchronous module/BPF link publication and unload require lifetime/RCU discipline. Validate load-failure/unload races, RCU readers and skb decapsulation/offload combinations. [Merge](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f675d60c148fd68d967d27270c79c75ad665d9c1)
2. **Block/NVMe fixes — b95a6d4916b4ac6812a0d7b848b04d3bff185d83.** Maintainer summary includes NVMe-FC disconnect UAF and reconnect queue initialization, NVMe-TCP socket/poll lifetime and R2T overflow checks, multipath timer teardown, DMA-BUF size/SG bounds validation and waiting for MMIO after resume. It also bounds Write Zeroes and fabrics parameters. Test disconnect during poll, reconnect with partial queue setup, malformed R2T lengths, SG overrun, suspend/resume MMIO and timer cancellation. [Merge](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/b95a6d4916b4ac6812a0d7b848b04d3bff185d83)
3. **FireWire fixes — d14d00a5fea1ee2540be6a2238314b7ba1e41f86.** Maintainer summary describes UAF in build_tree error handling, deferring old ROM assignment until kmemdup succeeds, and retrying bulk page allocation after configuration-specific failure. Lesson: publish new state only after allocation succeeds; error paths need success-path ownership discipline. [Merge](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/d14d00a5fea1ee2540be6a2238314b7ba1e41f86)

### Rust-for-Linux baseline and trend interpretation
- v7.4-rc5 Rust docs describe bindings, abstractions and conditional configuration. Kernel crate documentation lists subsystem wrappers; leaf drivers should use abstractions rather than raw bindings. [Rust docs](https://www.kernel.org/doc/html/v7.4-rc5/rust/index.html) · [general information](https://www.kernel.org/doc/html/v7.4-rc5/rust/general-information.html) · [kernel crate](https://rust.docs.kernel.org/kernel/)
- No new Rust-specific mainline merge or dated Rust mailing-list series was independently verified in this checkpoint. Do not claim an adoption surge from one lesson or general commentary.
- Engineering observations, not trend claims: safe abstraction coverage is a prerequisite for leaf-driver Rust; pinning does not solve lifetime or DMA quiescence; FFI callback removal needs a defined drain guarantee.

### Verification limits
- Release data came from kernel.org; merge summaries came from the Torvalds Gitiles mirror and identify maintainer-stated scope. Not every file-level diff in these merge trees was inspected.
- GitHub connector provides repository contents but no local checkout for git blame/log. No local git blame or full kernel build is claimed.
- No kernel Rust build, KUnit, module load/unload, hardware DMA, PCIe, NVMe, BPF runtime or FireWire test was run for Lesson 34.


## Checkpoint 2026-12-07 03:18 IST — Lesson 35 security architecture

### Release and integration status
- kernel.org reports mainline **7.4-rc5** (2026-11-29), stable **7.3.8** (2026-12-06), LTS **6.18.67, 6.12.121, 6.6.164 and 6.1.194** (2026-12-06), and linux-next **next-20261204** (2026-12-04). linux-next is an integration tree, not a released kernel. [Kernel.org archive](https://cdn.kernel.org/) · [release model](https://www.kernel.org/releases.html)
- Previous checkpoint: 2026-12-06 18:11 IST. This run inspected recent Linus mainline merge commits dated Dec 6; it did not inspect every subsystem pull request or mailing-list thread.

### Selected merged-mainline changes (development tree, not a new stable-release claim)
1. **Tracing fixes — 530b1298053f061019cf07dc73e77ddd1448e96d.** The trace pull addresses RCU filter freeing when delayed-free descriptor allocation fails, reader-lock IRQ safety, panic-time ring-buffer deadlock avoidance, trace buffer file lifetime, readonly-instance EOF and autoremove/rmdir deadlock/UAF. Validate allocation failure, concurrent rmdir/autoremove, panic dump, splice read versus instance removal and IRQ nesting. [Merge and diff](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d)
2. **x86 SEV fix — 55b53566aca7ffffa2b0447ffc02e6b1dabca634.** The pull handles selected DR7 accesses in the #VC handler after GHCB teardown and terminates for unsupported cases. Validate SEV guest debug-register access around teardown and unsupported exit codes; do not generalize this to all no-GHCB exits. [Merge and diff](https://github.com/torvalds/linux/commit/55b53566aca7ffffa2b0447ffc02e6b1dabca634)
3. **Scheduler CPU-hotplug race fix — bb8d40b86d3f662f4ada53fcc36853d0f879821a.** The pull restructures forced affinity updates and fallback CPU selection to close a race between set_cpus_allowed_ptr() and CPU hotplug, adding lockdep assertions around scheduler state changes. Driver impact: CPU-affine IRQ/workqueue placement and per-CPU resource teardown must account for hotplug transitions. Validate repeated CPU online/offline while affinity and queue placement change. [Merge and diff](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a)
4. **perf permission/refcount fixes — 7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd.** The pull checks perf_allow_kernel() before applying a tracing-event filter and drops a cgroup CSS reference when storage setup fails. Security impact: permission checks must cover configuration paths, not only event creation; error paths must balance acquired references. [Merge and diff](https://github.com/torvalds/linux/commit/7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd)

### Evidence-backed observations (not claims of a broad new trend)
- Recent tracing fixes emphasize that RCU-protected objects need a guaranteed grace period even when auxiliary allocation fails; allocation failure cannot silently weaken lifetime safety.
- The SEV change illustrates security-sensitive exception handling after teardown: explicitly enumerate safe residual operations and fail closed for the rest.
- Scheduler affinity and CPU hotplug demonstrate that CPU topology changes are concurrent state transitions, not static configuration.
- perf's filter permission check shows observability/configuration interfaces are privileged attack surfaces too; access control must be applied at mutation time.

### Lesson 35 source baseline and validation boundary
- Lesson source-reading baseline remains v7.4-rc5: [credentials](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/cred.h), [capability implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/security/commoncap.c), [LSM hooks](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/lsm_hooks.h), [LSM dispatch](https://github.com/torvalds/linux/blob/v7.4-rc5/security/security.c), [seccomp](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/seccomp.c).
- The lab is a C11 userspace policy model only. Strict-warning normal and ASan/UBSan builds/runs passed five expected decisions. No kernel build, namespace/seccomp integration test, LSM/BPF LSM policy load, KUnit, kselftest, syzkaller or device/firmware test was run.
- GitHub connector exposes file contents and commit metadata, not a local checkout; no local git blame or full tree history walk is claimed. Mainline merge summaries/diffs above were inspected. linux-next was identified by kernel.org tag; its security changes were not individually diff-audited.


## Checkpoint — 2026-12-07 04:12 IST — Lesson 36 eBPF architecture and observability

- Repository reconciliation: Lesson 35 exists and is the latest sequential lesson; Lesson 36 path was absent before this run. Created Lesson 36 directly on main; no prior lesson overwritten.
- Lesson 36 covers BPF execution/program and attach types, verifier abstract-state reasoning, maps and ring/perf buffers, BTF/CO-RE, libbpf load/attach lifecycle, tracepoint/fentry/kprobe trade-offs, driver/DMA/audio/PCIe/firmware observability, security, concurrency and five failure-first engineering challenges.
- Interview bank extended with Questions 477–486 (4 fundamentals, 3 source/API, 2 debugging, 1 staff-level design); verify final numbering/count after update.
- Lab instructions provide environment discovery and a safe tracepoint workflow. No eBPF object was compiled/loaded, no verifier log captured and no BPF program attached in this run; these are documented steps, not test results.
- Upstream checkpoint: kernel.org as checked 2026-12-07 lists mainline 7.4-rc5, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261204. Mainline mirror shows new Dec 6 merges after prior checkpoint: x86 SEV GHCB-teardown #VC handling (55b53566), scheduler hotplug fix (bb8d40b8), perf fixes (7ec04510), locking fixes (0086c6d), parisc fixes (3056a4a), VFS fixes (96a5c14), FireWire fixes (d14d00a) and BPF fixes (f675d60). These are merged mainline development changes; not all are in a released kernel. The BPF pull is particularly relevant to skb metadata correctness after decapsulation and ESP offload; inspect exact commits before attributing broader behavior.
- BPF change detail: [f675d60 merge](https://github.com/torvalds/linux/commit/f675d60) includes BPF fixes; its visible history includes [3f3cec9](https://github.com/torvalds/linux/commit/3f3cec9), [b940234](https://github.com/torvalds/linux/commit/b940234) and [90224f1](https://github.com/torvalds/linux/commit/90224f1), addressing transport-header preservation/validity around decapsulation and ESP offload. Driver/network observability must not assume skb inner/transport metadata is initialized on every path.
- Upstream trend interpretation: (1) late-cycle fixes still emphasize teardown/lifetime and metadata validity across subsystem boundaries; (2) CPU hotplug and locking changes reinforce that observability and per-CPU state must account for topology transitions; (3) BPF fixes demonstrate that verifier-safe code can still expose semantic metadata bugs, so correctness tests must cover encapsulation/offload variants. These are observations from a small set of fixes, not claims of a long-term statistical trend.
- linux-next status is the latest kernel.org-listed snapshot next-20261204; no later snapshot was visible. Proposed/review changes are not promoted to merged status. Source inspection used upstream web mirrors and pinned v7.4-rc5 source links; GitHub connector does not provide local checkout/git blame, and no local git log/blame is claimed.
- Validation limitations: no kernel build, clang BPF compilation, bpftool load, verifier, BTF relocation, KUnit, kselftest, tracing overhead benchmark or hardware test was run.
- Next sequential lesson: Lesson 37 — eBPF networking and XDP, including skb/XDP data paths, redirect/devmap/cpumap, AF_XDP, offload boundaries and safe packet-path validation.


## Checkpoint — 2026-12-07 05:15 IST — Lesson 37 XDP/networking

- kernel.org current listing: mainline 7.4-rc5; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; linux-next next-20261204. No later snapshot listed. Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- **Merged mainline:** [e52523bdef238da29c42b6eff1dce00b09685fe3](https://github.com/torvalds/linux/commit/e52523bdef238da29c42b6eff1dce00b09685fe3) fixes stale skb->csum in bpf_redirect_neigh. The bug: bpf_push_mac_rcsum() added an L2 header that was then pulled; neighbour output later pushed a new L2 header deeper in the path. Fix uses forwarding checksum semantics. veth receive validation exposed stale CHECKSUM_COMPLETE metadata although packet bytes were correct. Regression test should cover tc ingress redirect-neigh to veth peer and checksum verification.
- **Merged mainline:** [f675d60 BPF fixes merge](https://github.com/torvalds/linux/commit/f675d60) includes transport-header metadata fixes for decapsulation/ESP offload and BPF lifetime/build validation. Do not generalize to all skb paths; inspect exact subcommits.
- **Merged mainline:** [7e3dc305a86e40ce1f9cd926ecd06d339468f5cb](https://github.com/torvalds/linux/commit/7e3dc305a86e40ce1f9cd926ecd06d339468f5cb) adjusts io_uring zcrx DMA synchronization for dma-buf-backed buffers; dma-buf users follow dma-buf synchronization contract, not indiscriminate dma_sync_* calls. Relevant to AF_XDP/zero-copy design: memory provenance determines synchronization API.
- Interpretation: packet bytes and skb metadata are independent correctness dimensions; zero-copy must respect memory-type-specific synchronization; reset and buffer ownership remain cross-layer invariants. These observations come from a small late-cycle fix sample, not a statistical trend claim.
- Linux XDP/AF_XDP source pinned to v7.4-rc5 in Lesson 37. kernel.org lists next-20261204; no later snapshot visible. No local checkout/git blame available through connector; no local git log/blame claimed.


## Checkpoint — 2026-12-07 06:11 IST — sched_ext and scheduler lifecycle

- **Released/stable status:** kernel.org listing on 2026-12-07 reports mainline 7.4-rc5 (Nov 29), stable 7.3.8 (Dec 6), LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (Dec 6); linux-next next-20261204 (Dec 4). https://www.kernel.org/ and https://cdn.kernel.org/.
- **Merged mainline:** [1f9c740f15dae336d5dea23faf51e451e7e9f55b — sched_ext fixes for v7.4-rc5](https://github.com/torvalds/linux/commit/1f9c740f15dae336d5dea23faf51e451e7e9f55b). Merge description identifies (1) scheduler logging kfunc reading an unbounded format string with a possible change between validation/use, and (2) exiting task retaining a pointer to scheduler later freed. This is a lifetime/TOCTOU correction in sched_ext diagnostics and task teardown. Driver/system relevance: dynamic BPF policy unload must not leave callbacks or task references pointing into freed policy state. Regression plan: concurrent task exit/fork with scheduler unload, malformed/long mutable format string attempts, verify abort/fallback and no UAF/KASAN report.
- **Pinned source baseline:** [v7.4-rc5 sched_ext documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/scheduler/sched-ext.rst), [core](https://github.com/torvalds/linux/tree/v7.4-rc5/kernel/sched/ext), [simple example](https://github.com/torvalds/linux/blob/v7.4-rc5/tools/sched_ext/scx_simple.bpf.c).
- **Trend interpretation:** programmable scheduling expands policy experimentation but retains kernel-managed lifecycle invariants; the fixes demonstrate that verifier acceptance does not eliminate TOCTOU or kernel object lifetime defects. This is an engineering observation based on the cited merge, not a statistical trend claim.
- linux-next latest visible remains next-20261204. No later snapshot was found in kernel.org listing. Proposed/review items are not presented as merged. No local git checkout was available for git log/blame; source archaeology is based on pinned source, documentation and merge description.


## Checkpoint — 2026-12-07 07:12 IST — Lesson 39 tracing/performance

- **Released/stable status:** kernel.org current listing: mainline 7.4-rc5 (2026-11-29); stable 7.3.8 (2026-12-06); LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06). **linux-next:** next-20261204 (2026-12-04); no newer snapshot visible in the archive. Sources: [kernel.org](https://www.kernel.org/) and [active releases](https://www.kernel.org/releases.html).
- **Merged mainline delta:** No new tracing/perf-specific merge was confidently verified since the 06:11 IST checkpoint. Do not invent a tracing trend or repurpose unrelated subsystem fixes as tracing changes.
- **Relevant previously verified merged change (context, not new delta):** [sched_ext fixes merge 1f9c740f](https://github.com/torvalds/linux/commit/1f9c740f15dae336d5dea23faf51e451e7e9f55b) addresses bounded/validated scheduler logging and task/scheduler lifetime. It remains relevant to tracing and dynamic instrumentation lifetime, but was already recorded in the prior checkpoint.
- **Trend interpretation:** Performance evidence must account for observer effect, per-CPU buffer loss, clock domains and cross-CPU causality. This is a methodological conclusion from tracing architecture, not a claim of a new upstream trend.
- **Pinned source baseline:** [ftrace.rst v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/ftrace.rst), [trace events](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/trace/events.rst), [trace core](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/trace/trace.c), [scheduler events](https://github.com/torvalds/linux/blob/v7.4-rc5/include/trace/events/sched.h).
- No local git checkout was available for git log/blame. No KUnit, kselftest, tracefs, perf, eBPF or hardware benchmark was run. Proposed/review and linux-next items are not described as merged.
\n\n## Checkpoint — 2026-12-07 08:11 IST — Testing and reliability\n\n- **Released/stable status:** kernel.org listing: mainline 7.4-rc5 (2026-11-29); stable 7.3.8 (2026-12-06); LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06). **linux-next:** next-20261204 (2026-12-04); no newer snapshot visible. Sources: https://www.kernel.org/ and https://cdn.kernel.org/.\n- **Merged mainline activity:** Linus tree history on Dec 5 lists block merge b95a6d4, io_uring merge 29217cb, watchdog merge f53e8e1, hwmon merge c612a7d, CIFS merge 0fbf78f and live-update fixes merge 8e5ca83. See https://github.com/torvalds/linux/commits. These are subsystem/mainline activity, not evidence of changes to KUnit/kselftest/syzkaller. Full patch-level test impact was not established in this checkpoint.\n- **Testing-specific delta:** No KUnit, kselftest, fault-injection, sanitizer or syzkaller mainline change was confidently verified from the inspected sources since the previous checkpoint. Do not invent one.\n- **Evidence-backed engineering observations (methodology, not a new upstream trend):** KUnit and kselftest test different contracts; CPU sanitizers do not prove device DMA correctness; fuzz coverage is not correctness; bisect identifies a transition, not necessarily root cause. Lesson 40 documents these distinctions with pinned v7.4-rc5 sources.\n- **Pinned sources:** https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/dev-tools/kunit ; https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kselftest.rst ; https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/fault-injection/fault-injection.rst ; https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kasan.rst ; https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/dev-tools/kcsan.rst ; https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/locking/lockdep-design.rst ; https://github.com/google/syzkaller/blob/master/docs/linux/kernel_configs.md.\n- No local checkout was available for git log/blame; source archaeology is based on pinned upstream docs and public repository history. No proposed/review patch is presented as merged. No kernel build, KUnit/kselftest, fuzzing or hardware validation was run.\n

## Checkpoint — 2026-12-07 09:18 IST — Lesson 41 memory debugging and VM reliability

### Release channels

Kernel.org archive at this checkpoint lists **mainline 7.4-rc5** (2026-11-29), **stable 7.3.8** (2026-12-06), LTS **6.18.67, 6.12.121, 6.6.164 and 6.1.194** (2026-12-06), and **linux-next next-20261204** (2026-12-04). Sources: [kernel.org](https://www.kernel.org/) and [kernel archive](https://cdn.kernel.org/).

### Selected upstream activity since 08:11 IST

1. **Merged mainline — scheduler/CPU hotplug:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Linus merge Dec 6. The merge message says it fixes a race between set_cpus_allowed_ptr() and CPU hotplug and includes preparatory fallback/forced-affinity restructuring. Call-path area: affinity changes and CPU-offline fallback. Driver impact is indirect: CPU affinity/NUMA locality for IRQ, workqueue and memory-placement strategies. Validation should stress affinity updates concurrent with CPU offline/online and verify tasks retain an allowed online CPU. This is a scheduler merge, not a memory allocator fix; backport only where the affected branch contains the race and the prerequisite refactoring is understood.
2. **Proposed/review — mincore/shmem/folio correctness:** linux-mm Dec 6 lists a mincore patch checking each page's own swap slot in a large shmem entry and a shmem patch changing replacement-folio lock/allocation ordering. These are not recorded as merged. Relevant to page-cache/shmem correctness and lock-order/reclaim behavior; compatibility/backport decisions wait for accepted commit and stable selection.
3. **Proposed/review — memory failure and HugeTLB:** linux-mm lists a v3 fix for races handling free HugeTLB folios. Treat as a review thread, not released behavior. Validation should exercise concurrent memory-failure handling and free/alloc transitions with appropriate VM debug configurations.
4. **Proposed/review — list_lru/XArray and memcg:** a two-patch thread addresses XArray node leakage at list_lru destruction and per-memcg list/XArray accounting. This could affect reclaimable object lifetime and accounting; verify merged code and memcg tests before relying on it.
5. **Proposed/review — zram/zsmalloc large-folio compression:** a v5 series explores multi-page compression granularity and synchronous multi-page swap-in. This is not a released feature. Performance claims require compression ratio, CPU cost, tail latency, reclaim interaction and memory accounting measurements.
6. **linux-next status:** archive reports a linux-next master build regression for commit 29beb21c on Dec 5. This is CI evidence about that snapshot only; it does not establish a mainline regression. Latest visible snapshot remains next-20261204.

Thread sources: [linux-mm topics new](https://lore-kernel.gnuweeb.org/linux-mm/topics_new.html) and [linux-mm archive](https://lore-kernel.gnuweeb.org/linux-mm/). The archive also shows vmalloc, KHO, CMA, MGLRU and migration discussions; they are not promoted to merged status here.

### Evidence-backed observations (interpretation, not claims of accepted trends)

- **Folio-size correctness:** shmem, HugeTLB, memory-failure and zram discussions illustrate that code must reason about compound/large folios and per-page state carefully; do not assume base-page granularity everywhere.
- **Accounting and lifetime are coupled:** list_lru/XArray cleanup and memcg accounting can turn a teardown bug into both a leak and incorrect resource attribution.
- **Reclaim policy is workload-sensitive:** the reported MGLRU reclaim behavior under a large inactive file cache is a report to investigate, not proof MGLRU is generally worse. Reproduce with kernel/config/workload and compare refault, PSI, reclaim and latency metrics.
- **NUMA/CPU placement crosses subsystem boundaries:** scheduler affinity/hotplug changes can alter locality and IRQ/work placement, but they do not themselves change allocator guarantees.

### Source archaeology and confidence

Pinned lesson implementation baseline remains v7.4-rc5: page_alloc.c, slub.c, vmscan.c, compaction.c, vmalloc.c, GFP definitions, DMA API, page_owner and kmem trace events. The GitHub connector did not provide a local clone for git log/blame; no local git log/blame is claimed. Web archive evidence identifies mailing-list status and patch versions, but no full maintainer review rationale is inferred beyond the thread subjects/snippets. Proposed/review, linux-next, merged mainline and released/stable remain explicitly separate.

**Next curriculum topic:** Lesson 42 — Advanced Memory Management: page tables, TLB shootdowns, huge pages, NUMA, migration, HMM and device memory.


## Checkpoint — 2026-12-07 10:19 IST — Lesson 42 advanced memory management

### Release channels

Kernel.org archive at this checkpoint lists **mainline 7.4-rc5** (2026-11-29), **stable 7.3.8** (2026-12-06), LTS **6.18.67, 6.12.121, 6.6.164 and 6.1.194** (2026-12-06), and **linux-next next-20261204** (2026-12-04). Sources: [kernel.org](https://www.kernel.org/) and [kernel archive](https://cdn.kernel.org/). The latest visible linux-next snapshot remains Dec 4.

### Delta since 09:18 checkpoint

- **Merged mainline:** No new page-table, TLB, NUMA, migration, HMM or device-memory merge was confidently verified with sufficient patch-level evidence in this run. Do not invent one.
- **Adjacent merged context:** scheduler affinity/CPU-hotplug merge [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a) remains relevant to CPU locality and IRQ/work placement but is not an MM change and is not counted as a new delta.
- **linux-next:** next-20261204 remains the latest visible snapshot. No later snapshot verified.
- **Proposed/review:** Previously noted linux-mm discussions on mincore/shmem folios, HugeTLB memory-failure races, list_lru/XArray accounting, zram large-folio compression, MGLRU reclaim and vmalloc/KHO work remain unpromoted here; this run did not independently establish their merge status. Treat as review/archive context only, not released behavior.

### Engineering observations (interpretation, not claimed upstream trends)

1. TLB invalidation is a distributed lifetime protocol: page-table updates, CPU TLBs and possibly device translation caches must agree before reuse.
2. NUMA optimization must include CPU, IRQ, memory controller and DMA endpoint topology; optimizing only task placement can move the bottleneck.
3. Huge-page policy is workload-dependent; TLB benefits must be weighed against compaction, fragmentation, migration and tail latency.
4. HMM/SVA and DMA mapping solve related but different problems. A process address-space view does not itself guarantee device quiescence or DMA safety.

### Sources and confidence

Lesson 42 links page-fault, migration, x86 TLB, MMU notifier, HMM, NUMA policy and DMA API sources pinned to v7.4-rc5. No local clone was available for git log/blame; no local source archaeology is claimed. Kernel.org release status is sourced directly from its archive. No new patch-specific maintainer rationale is inferred. Proposed/review, linux-next, merged mainline and released/stable remain distinct.


## Checkpoint — 2026-12-07 11:15 IST — Lesson 43 reclaim/compaction/MGLRU

### Release channels checked

- **Mainline:** v7.4-rc6, tag commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364), released 2026-12-06.
- **Stable:** 7.3.8 (2026-12-06).
- **LTS:** 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- **linux-next:** next-20261204 remains the latest snapshot confirmed in the checked archive; no next-20261207 snapshot was independently verified. linux-next is an integration tree, not released functionality.
- Sources: [Linus mainline tree](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux), [kernel.org release model](https://kernel.org/releases.html), [release archive](https://cdn.kernel.org/).

### Selected changes since 2026-12-07 10:19 IST

1. **Merged mainline — MM hotfixes:** [92d2746e2e6169138918209a813a4dbc14eaa473](https://github.com/torvalds/linux/commit/92d2746e2e6169138918209a813a4dbc14eaa473), Dec 6, Andrew Morton MM pull for v7.4-rc6. Includes DAMON walk/watermark and idle-time fixes, swapoff large-folio handling, DAX cachestat, HMM subpage offset correction, asynchronous mm drop in VMA read path, HugeTLB memcg charging, memcg ID cleanup, freezable kdamond and vmap drain workqueue changes. Merge description is the maintainer evidence; individual subpatches should be read before any backport.
2. **Merged mainline — large swap-in folio race:** [65f208e1e60850d6cb812661289d67ac12da37cd](https://github.com/torvalds/linux/commit/65f208e1e60850d6cb812661289d67ac12da37cd), included by the MM merge. Before: a concurrent PTE change (e.g. MADV_DONTNEED) could leave a large swap-cache folio not fully mappable; swapoff could map it anyway, with a later page fault reaching a kernel BUG. After: shared mappability check drops the unmappable folio and retries smaller swap-in. The commit describes a reproducer and deterministic-hypervisor confirmation. Call path: swapoff `unuse_pte()` and fault `do_swap_page()`; compatibility/backport requires the preceding large-folio swap-cache changes. Regression test: race swapoff, large mTHP swap-in and MADV_DONTNEED; exercise KASAN/VM stress.
3. **Merged mainline — kvfree_rcu/slab reclaim behavior:** [b51cf74eaf619ad60b5334d112c12e40eb6eb664](https://github.com/torvalds/linux/commit/b51cf74eaf619ad60b5334d112c12e40eb6eb664), slab pull for v7.4-rc6. Restores `rcutree.` boot-parameter prefix after kvfree_rcu moved from RCU to slab in 6.14 and clamps page-cache refill delay to at least 1 ms to avoid a possible deadlock under memory pressure when zero. Driver impact: deferred object freeing and reclaim workqueue progress can affect teardown and memory pressure. Check boot arguments and workqueue lock ordering; stable backport only with matching implementation.
4. **Merged mainline — scheduler hotplug:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6. Fixes affinity updates racing CPU hotplug. Not an MM change; impacts NUMA/IRQ locality experiments and placement assumptions.
5. **Merged mainline — tracing integration:** [530b1298053f061019cf07dc73e77ddd1448e96d](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d), trace-v7.4-rc5 merge visible in the v7.4-rc6 history. Included as subsystem activity, not a reclaim feature.

### Trend observations (interpretation, evidence bounded)

- **Folio-granularity correctness:** swapoff large folios and HMM device-private PMD subpage offsets appear in the same MM fix batch. This supports a concrete requirement to test subpage/compound-folio state across migration and swap; it does not prove all large-folio code is unsafe.
- **Reclaim lifecycle extends beyond vmscan:** kvfree_rcu workqueue behavior and DAMON/freezer integration show that freeing, deferred work and hibernation lifecycle can influence reclaim progress and safety.
- **Control-loop correctness matters:** DAMON watermark state and cancelled walk completion are correctness properties of memory policy control, not just performance knobs.

### Status distinctions and validation

- All five selected items above are **merged mainline** as of v7.4-rc6; only the stable/LTS version numbers above are **released/stable**. The individual MM fixes were not independently verified in each stable branch.
- **linux-next:** next-20261204; no newer snapshot verified.
- **Proposed/review:** previously recorded linux-mm reports/series (MGLRU report, shmem, HugeTLB, list_lru, zram, vmalloc) remain unpromoted absent a confirmed merge.
- No local clone/git log/blame was available. Commit and merge descriptions were inspected; no local git blame is claimed. No kernel build, MGLRU performance benchmark, KUnit/kselftest, cgroup stress, fault injection, HMM, DMA or physical hardware test was run.


## Checkpoint — 2026-12-07 12:16 IST — Lesson 44 / cgroup-v2 memory control

### Release and integration status
- **Mainline:** v7.4-rc6 (2026-12-06).
- **Stable:** 7.3.8 (2026-12-06).
- **LTS:** 6.18.67, 6.12.121, 6.6.164, 6.1.194 (2026-12-06).
- **linux-next:** next-20261204 (2026-12-04), latest snapshot confirmed; no Dec 7 snapshot verified.
- Sources: [kernel.org](https://www.kernel.org/), [release lifecycle](https://www.kernel.org/releases.html), [Linus mainline history](https://github.com/torvalds/linux/commits/master).

### Briefing (recent merged-mainline context; not a new delta since 11:15)
1. **MM fixes merge — merged mainline:** [92d2746e](https://github.com/torvalds/linux/commit/92d2746e2e6169138918209a813a4dbc14eaa473). The pull includes DAMON, swapoff/large-folio, HMM subpage offset, DAX cachestat, HugeTLB memcg charging and related lifetime fixes. Inspect each subcommit before backport; the merge is not a stable-branch inclusion claim.
2. **Large swap-in folio race — merged mainline:** [65f208e1](https://github.com/torvalds/linux/commit/65f208e1e60850d6cb812661289d67ac12da37cd). A concurrent PTE change could make a large swap-cache folio no longer fully mappable; swapoff could still map it and a later fault could hit a BUG. New behavior checks mappability and falls back to smaller swap-in. Regression test: race swapoff, large-folio swap-in and MADV_DONTNEED.
3. **Slab/kvfree_rcu — merged mainline:** [b51cf74e](https://github.com/torvalds/linux/commit/b51cf74eaf619ad60b5334d112c12e40eb6eb664). Restores the rcutree parameter prefix after implementation moved to slab and enforces a minimum refill delay to avoid memory-pressure deadlock. Validate boot arguments and deferred-free teardown on target branches.
4. **BPF fixes — merged mainline:** [f675d60](https://github.com/torvalds/linux/commit/f675d60), BPF fixes pull visible Dec 6; includes skb metadata correctness fixes. Relevant to networking instrumentation/redirect, not a memcg behavior change.
5. **I2C fixes — merged mainline:** [9d6d8bd](https://github.com/torvalds/linux/commit/9d6d8bd), fixes pull visible Dec 6; inspect subsystem diff for device-specific backport selection.
6. **Block and io_uring fixes — merged mainline:** [b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4) and [29217cb](https://github.com/torvalds/linux/commit/29217cb), Dec 5. Included as subsystem health/recovery context, not new memory-controller functionality.

### cgroup-v2 ABI facts (not a new kernel change)
- [v7.4-rc6 cgroup-v2 documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/cgroup-v2.rst) defines memory.min (hard protection within effective hierarchy), memory.low (best effort), memory.high (throttle/reclaim, not OOM trigger), memory.max (hard charge limit with reclaim/OOM behavior), memory.events and memory.events.local.
- The documented ABI explicitly allows some allocation failures to return without invoking OOM (e.g. caller/context/order/retry constraints). A cgroup memory limit is not a guarantee that every driver-owned or firmware-accessible byte is attributed to the initiating task.
- Call-path navigation: memcontrol.c charge/reclaim integration; vmscan.c reclaim; oom_kill.c OOM selection; page_alloc.c allocator slow path. Driver impact: preallocate bounded critical buffers, define quota and failure policy, and keep cgroup lifetime separate from DMA quiescence/IOMMU teardown.

### Delta assessment and trend observations
- **Since the previous 11:15 checkpoint:** no new Linus merge, stable release or linux-next snapshot independently verified in this run. Therefore **no material new upstream delta** is asserted. The briefing above is retained as current relevant context, not mislabelled as new.
- **Trend interpretation (bounded):** (1) large-folio correctness crosses swapoff, HMM and memcg paths (evidence: MM merge/subcommits); (2) deferred-free workqueue behavior can affect reclaim progress and deadlock safety (slab merge); (3) task/cgroup lifetime and device DMA lifetime remain separate contracts (cgroup-v2 ABI plus DMA/IOMMU lifecycle design). These are scoped engineering observations, not claims of a new subsystem-wide trend.
- **Proposed/review:** previously noted linux-mm topics (shmem, HugeTLB memory-failure, list_lru/XArray, zram large-folio, MGLRU reports and vmalloc/KHO) remain proposed/review unless a merge is independently confirmed. **linux-next** next-20261204 is an integration snapshot, not released functionality.
- **Released/stable:** release numbers above are published releases; no claim that each v7.4-rc6 MM fix is backported to every stable/LTS branch.

Source archaeology: inspected the existing repository checkpoint, kernel.org release page, Linus GitHub history and pinned v7.4-rc6 cgroup documentation/source entry points. No local kernel clone or lore maintainer thread with new memcg rationale was available; no git blame/local log is claimed. No kernel build, cgroup pressure, OOM, KUnit/kselftest or hardware test was run.


## Checkpoint — 2026-12-07 13:15 IST — Lesson 45 memory accounting

### Release and integration status
- **Mainline:** v7.4-rc6, dated 2026-12-06.
- **Stable:** 7.3.8, dated 2026-12-06.
- **LTS:** 6.18.67, 6.12.121, 6.6.164 and 6.1.194, dated 2026-12-06.
- **linux-next:** next-20261204, dated 2026-12-04; no newer snapshot verified.
- Sources: [kernel.org archive](https://www.kernel.org/), [active release lifecycle](https://www.kernel.org/releases.html).

### Briefing — relevant verified mainline context (not new since the 12:16 checkpoint)
1. **Merged mainline — MM fixes:** [92d2746e](https://github.com/torvalds/linux/commit/92d2746e2e6169138918209a813a4dbc14eaa473), includes large-folio swapoff, HMM subpage offset, HugeTLB memcg charging and DAMON fixes. Review subcommits and target branch before backport.
2. **Merged mainline — large swap-in folio mappability:** [65f208e1](https://github.com/torvalds/linux/commit/65f208e1e60850d6cb812661289d67ac12da37cd). A concurrent page-table change could leave a large folio only partially mappable; the new check falls back to smaller swap-in rather than creating a later fault/BUG path. Regression test should race swapoff, large-folio swap-in and unmap.
3. **Merged mainline — slab/kvfree_rcu:** [b51cf74e](https://github.com/torvalds/linux/commit/b51cf74eaf619ad60b5334d112c12e40eb6eb664). Restores the rcutree parameter prefix and enforces a minimum refill delay to avoid a memory-pressure deadlock. Validate boot parameter compatibility and deferred free under pressure.
4. **Merged mainline — BPF fixes:** [f675d60](https://github.com/torvalds/linux/commit/f675d60), includes skb metadata fixes relevant to packet processing; not a memory-controller change.
5. **Merged mainline — I2C fixes:** [9d6d8bd](https://github.com/torvalds/linux/commit/9d6d8bd), subsystem fixes; not a memcg/accounting feature.
6. **Merged mainline — block/io_uring fixes:** [b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4) and [29217cb](https://github.com/torvalds/linux/commit/29217cb), storage lifecycle context; no claim of new memory-accounting behavior.

### Delta and trend assessment
- Since 12:16 IST, no newer mainline merge or linux-next snapshot was independently confirmed. **No material new memory-accounting delta** is asserted; above items are retained context, not newly discovered changes.
- **Trend interpretation (bounded):** (a) large-folio correctness spans swapoff, HMM and memcg accounting; (b) deferred RCU/slab freeing can extend physical memory retention beyond logical release; (c) task/cgroup accounting does not establish DMA quiescence or firmware handle release. Evidence is the cited mainline fixes plus the v7.4-rc6 cgroup-v2/DMA API contracts. These are architectural interpretations, not a claim of new upstream trend.
- **Proposed/review:** previously recorded linux-mm discussions remain proposed/review unless a specific merge is confirmed. **linux-next** next-20261204 is not released functionality. **Released/stable** version labels above do not imply every rc6 fix is backported.
- Source archaeology: read the previous checkpoint and pinned v7.4-rc6 source/documentation entry points. No local kernel clone, git log/blame or new lore review thread was available/claimed. No kernel build, slab/page-cache lab, cgroup stress, KUnit/kselftest, fault injection or hardware test was run.
undefined

## Checkpoint — 2026-12-07 14:12 IST — Lesson 46 page cache, writeback and direct I/O

### Release and integration status
- **Mainline:** v7.4-rc6 (2026-12-06).
- **Stable:** 7.3.8 (2026-12-06).
- **LTS:** 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- **linux-next:** next-20261204 (2026-12-04); no newer snapshot found.
- Sources: [kernel.org current archive](https://www.kernel.org/) and [release lifecycle](https://www.kernel.org/releases.html).

### Upstream briefing and delta
- Re-read the 13:15 checkpoint and compared the current Linus repository commit listing. The visible v7.4-rc6 head remains [292ac9b6](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364).
- Relevant merged-mainline context already captured in the prior checkpoint: [VFS fixes 96a5c140](https://github.com/torvalds/linux/commit/96a5c140c94b2ffddc7396ad04190161c6caa87a), [block/io_uring fixes 29217cb](https://github.com/torvalds/linux/commit/29217cb), [scheduler hotplug fixes bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), [BPF fixes f675d60](https://github.com/torvalds/linux/commit/f675d60c148fd68d967d27270c79c75ad665d9c1) and [locking fixes 0086c6d8](https://github.com/torvalds/linux/commit/0086c6d89f196036895781359a9e067f37fcb9c7). These are merged mainline context, not fresh filesystem feature changes in this checkpoint.
- **Since 13:15 IST:** no newer linux-next snapshot or additional relevant VFS/block/NVMe merge independently confirmed. **No material new storage-specific delta** is asserted. The above commits are retained context, not presented as newly discovered.
- **Proposed/review:** no new storage proposal was independently verified in this run. **linux-next** remains an integration snapshot, not released functionality. **Released/stable:** version labels above do not imply every v7.4-rc6 change is backported to all stable/LTS branches.

### Bounded trend observations
1. Folio page-cache lifecycle must coordinate buffered I/O, mmap, truncate and writeback.
2. Durability is an end-to-end contract spanning filesystem ordering, block flush/FUA and device cache semantics.
3. Direct I/O trades some page-cache overhead for stricter alignment, pinning and coherency obligations.
These are architectural interpretations, not claims of a newly established subsystem trend.

### Source archaeology and evidence limits
Inspected the previous checkpoint, repository history, Linus commit listing, kernel.org release status and pinned v7.4-rc6 entry points in filemap, page-writeback, iomap and blk-mq. No local kernel clone, git blame or new lore maintainer rationale was available/claimed. Filesystem-specific call paths must be checked in the target filesystem implementation.

### Validation
Lesson 46 documents fio, VM counters and block tracepoint labs. No fio, trace-cmd, kernel build, filesystem fault injection, KUnit/kselftest, NVMe reset or physical storage/power-loss test ran.
Lesson commit: `58201fae77f7c5cef17597412543efa05c589566`.
Next: Lesson 47 — Block Layer and NVMe: blk-mq queues, tags, DMA, IRQs, timeout, reset and recovery.


## Checkpoint — 2026-12-07 15:12 IST — Lesson 47 blk-mq/NVMe

### Release and integration status
- Mainline: v7.4-rc6 (2026-12-06).
- Stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- linux-next: next-20261204 (2026-12-04); kernel.org shows no newer snapshot.
- Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.

### Storage-specific briefing and delta classification
- Merged mainline: prior checkpoint retains VFS fixes merge [96a5c140](https://github.com/torvalds/linux/commit/96a5c140c94b2ffddc7396ad04190161c6caa87a) and block/io_uring fixes [29217cb](https://github.com/torvalds/linux/commit/29217cb). Prior context only; no new storage behavior is attributed here.
- linux-next: next-20261204 is an integration snapshot, not released functionality. No newer snapshot verified.
- Proposed/review: no new NVMe/blk-mq proposal with a verifiable exact patch and maintainer rationale was independently confirmed.
- Released/stable: listed stable/LTS versions are published releases; this does not imply every v7.4-rc6 change is backported.
- Delta: since 14:12, no additional NVMe/blk-mq-specific Linus merge or exact maintainer pull/review was independently confirmed. No material new storage delta is asserted.

### Bounded engineering observations (not newly claimed upstream trends)
1. blk-mq queue mapping, MSI-X affinity and NUMA locality interact; evaluate with p99 latency and CPU cost.
2. Increasing queue depth can improve parallelism but expands outstanding-request memory and recovery-drain work.
3. Timeout/cancel is not equivalent to hardware DMA quiescence; queue memory reuse requires controller/PCIe/IOMMU lifetime proof.

These are architecture interpretations, not claims of a new trend supported by one commit.

### Source archaeology and evidence limits
Read the 14:12 checkpoint, Lesson 46 and pinned v7.4-rc6 entry points in block/blk-mq.c, block/blk-mq-tag.c, drivers/nvme/host/pci.c, drivers/nvme/host/core.c and include/linux/blk-mq.h. No local kernel clone, git log, git blame or new lore maintainer discussion was executed/confirmed. Lesson 47 includes reproducible commands for source archaeology. No proprietary hardware history is inferred.

### Validation
Lesson 47 includes safe block inventory, NVMe topology/IRQ observation, block tracepoint and disposable-file fio labs. No kernel build, fio, trace-cmd, NVMe reset, KUnit, blktests, kselftest, PCIe hot-remove or physical storage test ran. No test result is claimed.

Lesson commit: 21b458be5a7c05f965ce417168a54008b723c62d.

## Checkpoint — 2026-12-07 16:12 IST — Lesson 48 NVMe multipath/ANA

### Release and integration status
- Mainline: v7.4-rc6 (2026-12-06).
- Stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- linux-next: next-20261204 (2026-12-04); no newer snapshot observed.
- Sources: [kernel.org archive](https://www.kernel.org/) and [active release lifecycle](https://www.kernel.org/releases.html).

### Upstream briefing — relevant merged NVMe work newly surfaced in this review (merge predates the prior checkpoint)
1. **Merged mainline — NVMe fixes pull:** [merge 9125f5e11f5f22500bda18311a09df4a6b13665d](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d), dated 2026-12-03. Maintainer summary includes ANA timer teardown, delayed path removal and path activation latency fixes. Old behavior serialized an SRCU grace-period wait per namespace when making paths live; reviewed change overlaps grace periods and makes requeue work wait only if the cookie is not complete. Impact: many namespaces can see reduced ANA transition latency; correctness still requires no-path bios to reach requeue before it is kicked. Validate path activation/removal with many namespaces, concurrent I/O, lockdep/KCSAN and trace timestamps.
2. **Merged mainline — PCIe resume and doorbell correctness:** same pull includes a fix for resume when MMIO is slow to return and a missed doorbell after passthrough requests. Inspect exact subcommits before attributing register ordering. Validate delayed MMIO readiness, doorbells, outstanding commands and suspend/resume.
3. **Merged mainline — transport lifetime and bounds:** same pull includes NVMe/TCP polling socket use-after-release, R2T length overflow, target connect digest handling, dma-buf size/scatterlist bounds and fabrics timeout overflow validation. Impact: asynchronous socket lifetime and untrusted peer/DMA bounds. Backport with prerequisites; fuzz protocol lengths and exercise polling teardown.
4. **Merged mainline — FC reconnect and reservation reporting:** same pull includes FC host/target/fcloop reconnect/teardown fixes and reservation report retry/tail-data/legacy fallback fixes. Validate reconnect races and malformed/short reports.
5. **Proposed/review evidence — multipath SRCU optimization:** [review v5 thread, Nov 19](https://lists.openwall.net/linux-kernel/2026/11/19/1363) explains per-namespace grace-period serialization; [Nov 10 discussion](https://lists.openwall.net/linux-kernel/2026/11/10/2791) includes submitter measurements. The later pull is merged mainline; review posts remain rationale, not a separate release.
6. **Released/stable:** published versions above; do not infer v7.4-rc6 fixes exist in each stable/LTS branch.

### Trend observations (bounded evidence)
- **Asynchronous lifetime/teardown:** several independent fixes in the NVMe pull address ANA timer teardown, FC reconnect and TCP polling socket use-after-release. Concentrated correctness theme in one pull, not yet multi-release trend.
- **Bounds/input validation:** dma-buf SG bounds, TCP R2T length, fabrics timeout overflow and reservation report handling address several trust boundaries. Emerging review focus, not proven long-term trend.
- **Recovery sequencing:** slow MMIO resume and missed doorbell fixes show recovery includes register readiness and queue notification, not only timeout/reset logic.

### Source archaeology and evidence limits
- Merge evidence: [Linus mainline commit 9125f5e1](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d), with Jens/Keith maintainer summary.
- Review rationale: [multipath requeue thread](https://lists.openwall.net/linux-kernel/2026/11/19/1363); patch rationale/author-reported measurements [here](https://lists.openwall.net/linux-kernel/2026/11/10/2791).
- Lesson source baseline v7.4-rc6; internal NVMe interfaces are not stable ABI. Compare target branch and inspect exact subcommits before backport.
- No local kernel clone, git blame, complete lore archive review or hardware multipath validation is claimed.

### Validation
Read-only controller/subsystem/ANA inspection and trace observation plus disposable dual-path procedure documented. No kernel build, KUnit, blktests, nvme-cli execution, NVMe-oF target, dual-path hardware, failover injection or physical storage test ran.

Lesson commit: 0c0d9b8cf4ed9877d815b51b8070dcc6f29fd00b.


## Checkpoint 2026-12-07 17:15 IST — NVMe-oF transports and target architecture (Lesson 49)

### Release and integration-tree status
- Mainline: **v7.4-rc6**, dated 2026-12-06; tag commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Stable: **7.3.8**, dated 2026-12-06.
- Longterm: **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, dated 2026-12-06.
- Latest indexed linux-next: **next-20261204**, dated 2026-12-04. No newer snapshot was found at this check.
- Sources: [kernel.org](https://www.kernel.org/), [active releases](https://www.kernel.org/releases.html), [Linus mainline mirror](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/), [linux-next mirror](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Concise upstream briefing

1. **Merged mainline, earlier than this checkpoint:** [NVMe fixes merge 9125f5e11f5f22500bda18311a09df4a6b13665d (Dec 3)](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d). Maintainer summary includes TCP socket lifetime and R2T length, target Connect header digest, PCIe resume/doorbell, dma-buf SG bounds, FC reconnect/teardown and ANA fixes. This was already present at the previous 16:12 checkpoint; context only, not a new delta.
2. **Proposed/review, Dec 5:** [NVMe/TCP timeout during CONNECTING UAF, v7](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/). The report traces timeout completion freeing a bio while send references and receive parser state still point at the request. Proposed correction retires the command ID and drops transport references under the queue/socket lock order. It is not recorded as merged.
3. **Proposed/review, Dec 5:** [nvmet controller-wide authentication serialization](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/). Controller-wide DH-HMAC-CHAP keys are shared across queues; a queue-local auth mutex does not protect concurrent key replacement/use. Proposed controller mutex. The report says KASAN reproduced the UAF and identifies AI assistance in drafting; review/merge status remains distinct from the reported reproduction.
4. **Proposed/review, Dec 7:** [NVMe/TCP NIC topology-aware I/O queue scaling v6](https://lore.kernel.org/linux-nvme/). Queue topology and queue-info export proposal; no accepted commit verified.
5. **Proposed/review, Dec 7:** [nvme-fabrics sysfs mutex deadlock proposal](https://lore.kernel.org/linux-nvme/20261206-fix-krn-2026-0010-v1-1-2b3188ac1d78@windriver.com/), plus [nvme-pci dma-buf map memcg charge proposal](https://lore-kernel.gnuweeb.org/linux-nvme/topics_new.html). Neither is presented as merged/released.

### Trend observations (bounded; not a multi-release claim)
- Several independent recent NVMe reviews expose lifetime boundaries across timed-out requests, socket workers, controller-wide authentication state and sysfs callbacks. The repeated *problem class* supports heightened review attention to asynchronous lifetime/locking in fabrics, but this short window does not prove a long-term trend.
- Bounds/resource validation appears in recent NVMe work (R2T lengths, scatterlist bounds, queue-size bounds and proposed dma-buf accounting). Treat this as a near-term audit theme, not a released feature trend.
- NIC-topology-aware queue scaling is proposed performance work. Validate queue-to-CPU/NIC NUMA locality against p99/p99.9, CPU, power and reconnect behavior; do not assume more queues always help.
- One target-auth patch explicitly reports AI-assisted drafting. That is evidence of one disclosed workflow, not proof of an industry-wide AI-assisted kernel engineering trend.

### Driver/SoC impact
For storage gateways and SoCs, the critical cross-layer contract is request lifetime → transport references → DMA registration/pinning → target backend → firmware/device ownership. TCP avoids RDMA MR lifetime but has socket/parser/backpressure complexity; RDMA adds registered-memory and CQ/device teardown obligations; FC delegates significant state to LLDD/fabric. None permits freeing payloads merely because the block request timed out.

### Source archaeology and validation limits
Lesson 49 pins host fabrics/TCP/RDMA and nvmet core/configfs/TCP/RDMA source to v7.4-rc6. Reviewed the Dec 3 pull summary and Dec 5 lore patch bodies. No local kernel clone/git blame, target setup, kernel build, nvmet loopback, TCP/RDMA/FC, auth exchange, KUnit/blktests or hardware test is claimed.

### Curriculum
- Lesson 49: [NVMe-oF transports, target architecture and security](lessons/00-foundations/lesson-49-nvme-of-transports-target-architecture-security.md).
- Interview bank: Questions 607–616 added; bank endpoint 616.
- Next: Lesson 50 — NVMe-oF security/authentication, TLS and network isolation, discovery and multi-tenant resource governance.


## Checkpoint 2026-12-07 18:15 IST — Lesson 50 NVMe-oF security

Kernel.org status: mainline v7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; latest linux-next listing next-20261204. No newer release or snapshot than 17:15 verified.

### Briefing and classification
1. **Proposed/review:** [Dec 5 controller-wide DH-HMAC-CHAP serialization report](https://lore.kernel.org/linux-nvme/20261205004816.2017-2-ihopenre@gmail.com/). Shared controller key state can be accessed across admin/I/O queues; queue-local lock does not serialize cross-queue users. Inspect lock order, context and teardown before adopting a fix.
2. **Proposed/review:** [Dec 5 NVMe/TCP timeout during CONNECTING lifetime report](https://lore.kernel.org/linux-nvme/20261205230458.3354447-1-yhlee@isslab.korea.ac.kr/). Timeout completion can race transport references. Not claimed merged.
3. **Merged mainline, historical context only:** [Dec 3 NVMe fixes merge](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/9125f5e11f5f22500bda18311a09df4a6b13665d), already recorded before this checkpoint.

### Bounded trend interpretation
- Asynchronous request lifetime and shared controller state recur in recent NVMe review reports; short window is not a multi-release trend.
- Authentication, authorization and transport confidentiality must be validated independently.
- One AI-assisted patch disclosure is not evidence of an industry-wide trend.

No newer relevant Linus merge or linux-next snapshot independently verified. No new feature is claimed. Source baseline and review evidence are pinned in Lesson 50. No local git clone/blame or independent reproduction claimed.

 
## Checkpoint 2026-12-07 19:19 IST — Lesson 51 / v7.4-rc6 review

### Release and integration status
- kernel.org index checked 2026-12-07: mainline **7.4-rc6** (published 2026-12-06); stable **7.3.8**; LTS **6.18.67, 6.12.121, 6.6.164, 6.1.194**; linux-next **next-20261204**. kernel.org also marks 5.15.227 and 5.10.276 EOL. Source: [kernel.org archive](https://cdn.kernel.org/) and [release lifecycle](https://www.kernel.org/releases.html).
- Linus mainline history shows v7.4-rc6 plus new subsystem merges dated Dec 5–6. The previous repository checkpoint was 18:15 IST on Dec 7 and did not record these rc6 merge commits.
- Linus's [v7.4-rc6 announcement](https://lists.openwall.net/linux-kernel/2026/12/06/1496) says the RC is still unusually large, though smaller than rc5, with drivers, networking and selftests prominent. He asks for continued testing and says the planned 7.5 merge window should have pull requests ready before Christmas; this is maintainer process guidance, not a feature trend.

### Selected material delta — merged mainline, v7.4-rc6 development
1. **Block layer fixes:** [merge b95a6d49](https://github.com/torvalds/linux/commit/b95a6d49) on Dec 5. The mainline history confirms the block-7.4-20261205 pull. For NVMe-oF this is adjacent infrastructure: blk-mq request dispatch/completion and timeout behavior are part of the end-to-end latency/recovery path. Inspect the merge diff before attributing any specific behavioral change to it; no unverified per-patch claim is made here.
2. **VFS fixes:** [merge 96a5c14](https://github.com/torvalds/linux/commit/96a5c14) on Dec 6. Relevant to file-backed workload and target backend behavior; classify as VFS fixes merged into mainline, not a new NVMe transport feature.
3. **BPF fixes:** [merge f675d60](https://github.com/torvalds/linux/commit/f675d60) on Dec 6. The preceding mainline history includes [b940234](https://github.com/torvalds/linux/commit/b940234) (“Keep skb->transport_header for ESP offload”) and [90224f1](https://github.com/torvalds/linux/commit/90224f1) (“Don't use an unset inner transport header”). These are concrete packet-metadata correctness fixes; networking observability/offload programs must not assume an inner transport header is initialized after decapsulation.
4. **Scheduler urgent fixes:** [merge bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b8), Dec 6. Scheduler fixes are relevant when interpreting softirq, completion-worker and application scheduling delay; they do not by themselves establish an NVMe-specific performance improvement.
5. **Tracing fixes:** [merge 530b129](https://github.com/torvalds/linux/commit/530b129), Dec 6. Instrumentation correctness matters when correlating block/network latency; validate tracepoint semantics and overhead on the exact kernel under test.
6. **Locking urgent fixes:** [merge 0086c6d](https://github.com/torvalds/linux/commit/0086c6d), Dec 6. Review relevant lock ordering when diagnosing queue teardown, completion and recovery; the merge title alone is not evidence of a particular NVMe path change.
7. **I2C fixes:** [merge 9d6d8bd](https://github.com/torvalds/linux/commit/9d6d8bd), Dec 6. A separate bus subsystem update, retained in broad curriculum watch rather than presented as an NVMe trend.

### Evidence-backed trend observations
- **Recovery and lifetime remain cross-subsystem correctness concerns — medium/high confidence.** Earlier NVMe TCP timeout and auth proposals, plus the recorded USB, TEE, IOMMU and AF_XDP teardown fixes, repeatedly expose asynchronous references surviving a state transition. Treat this as a recurring engineering pattern, not a claim that all changes share one root cause.
- **Observability is part of correctness — medium confidence.** The tracing merge and recent BPF packet-header fixes show why telemetry consumers must validate metadata and fault behavior rather than treating traces as ground truth.
- **Tail latency is multi-layer — engineering interpretation.** Block, scheduler, networking, IRQ and target backend all participate in NVMe-oF completion. This is a measurement model, not an upstream feature trend.
- **AI-assisted kernel engineering — emerging practice, not newly established by this checkpoint.** Earlier USB/ext4 maintainer notes recorded LLM-assisted reports/patch validation; no fresh Dec 5–7 evidence found here raises confidence.

### What changed versus previous checkpoint
- New v7.4-rc6 mainline merges above are newly observed relative to the 18:15 IST repository checkpoint.
- No newer linux-next snapshot than next-20261204 is listed by kernel.org.
- Earlier Dec 3 NVMe merge 9125f5e11f5f22500bda18311a09df4a6b13665d remains historical context, not a new merge.
- Proposed/review NVMe TCP timeout lifetime and controller-wide DH-HMAC-CHAP synchronization discussions remain proposals unless a later merge/tag proves acceptance.

### Next review
Inspect exact per-commit diffs and relevant lore threads before making patch-level claims. Prioritize networking/TCP/NAPI and NVMe transport interactions for Lesson 52; keep release status and mainline-merged status distinct.


## Checkpoint — 2026-12-07 20:15 IST (Lesson 52 networking data path)

### Repository and release state
- Repository checkpoint inspected: previous dated checkpoint 2026-12-07 19:19 IST; Lesson 51 and interview bank through 636 were present. Lesson 52 is the next sequential lesson.
- kernel.org currently lists mainline v7.4-rc6 (2026-12-06), stable v7.3.8 (2026-12-06), and LTS v6.18.67, v6.12.121, v6.6.164 and v6.1.194 (2026-12-06). Source: https://cdn.kernel.org/ and https://www.kernel.org/releases.html
- Latest listed linux-next snapshot remains next-20261204 (2026-12-04). Do not describe it as mainline or released.
- Linus tree mirror at https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux shows v7.4-rc6 at 292ac9b693fa0ccb541abb54c60a8507507ce364 and recent merges including trace-v7.4-rc5 (530b129), x86 urgent (55b5356), sched urgent (bb8d40b8), perf urgent (7ec04510), locking urgent (0086c6d), VFS fixes (96a5c14), BPF fixes (f675d60), I2C fixes (9d6d8bd), block fixes (b95a6d49) and io_uring fixes (29217cb). These are merged mainline history in the rc6 tree.

### Concise upstream briefing
1. **Merged mainline — BPF packet metadata:** [b940234](https://github.com/torvalds/linux/commit/b940234) preserves skb transport-header state for ESP offload; [90224f1](https://github.com/torvalds/linux/commit/90224f1) avoids using an unset inner transport header. Impact: BPF/network telemetry and packet classification must validate metadata after encapsulation/decapsulation. Backport only after checking exact dependent skb/offload context; regression tests should cover encapsulated/decapsulated traffic and offload combinations.
2. **Merged mainline — BPF fixes merge:** [f675d60](https://github.com/torvalds/linux/commit/f675d60), present in v7.4-rc6. This is a fixes merge, not evidence of a new BPF architecture or sched_ext feature.
3. **Merged mainline — scheduler urgent:** [bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b8). Scheduler behavior is relevant to softirq, completion-worker and application delay analysis. Inspect constituent diffs before attributing any NVMe/TCP latency effect.
4. **Merged mainline — tracing fixes:** [530b129](https://github.com/torvalds/linux/commit/530b129). Instrumentation correctness matters when correlating network and block latency; tracepoint semantics and overhead must be checked on the exact kernel.
5. **Merged mainline — locking urgent:** [0086c6d](https://github.com/torvalds/linux/commit/0086c6d). Relevant to lock-order review across teardown/completion paths; merge title alone does not establish a particular networking behavior change.
6. **Merged mainline — block and io_uring fixes:** [b95a6d49](https://github.com/torvalds/linux/commit/b95a6d49) and [29217cb](https://github.com/torvalds/linux/commit/29217cb). These affect storage submission/completion context; inspect exact subcommits before claiming a networking optimization.
7. **Released/stable:** v7.3.8 and listed LTS releases are release-channel updates, not proof that every v7.4-rc6 mainline fix was backported.

### Lesson 52 implications and evidence-backed observations
- **Observed source/API contract:** NAPI bounds poll work and coordinates poll completion with interrupt rearm; exact IRQ sequencing is driver/hardware-specific. Sources pinned to v7.4-rc6: Documentation/networking/napi.rst, net/core/dev.c and individual NIC driver implementations.
- **Observed networking architecture:** RSS is hardware queue selection; RPS/RFS are software receive steering; XPS is transmit queue mapping. They are not interchangeable knobs. Source: Documentation/networking/scaling.rst at v7.4-rc6.
- **Merged-mainline packet metadata fixes** provide concrete evidence that offload/encapsulation state can make naive packet observers incorrect. This is a narrow correctness observation, not a broad trend claim.
- **Engineering interpretation:** NVMe/TCP tail latency spans NIC DMA, NAPI/softirq, TCP/socket buffering, transport parsing, block completion and target backend. Validate with synchronized per-queue/per-flow traces; do not infer causality from ping or average bandwidth.
- **No new linux-next snapshot** beyond next-20261204 was listed at this checkpoint. No additional December 7 networking subsystem merge or lore discussion was independently confirmed in the searches performed; do not invent one.
- No AI-assisted kernel engineering trend is claimed from this checkpoint. Previously noted individual disclosures remain isolated examples, not a repeated evidence base.

### Source baseline for Lesson 52
- [NAPI documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/napi.rst)
- [Networking scaling](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/scaling.rst)
- [Segmentation offloads](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/networking/segmentation-offloads.rst)
- [NVMe/TCP host](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/nvme/host/tcp.c)
- [page_pool](https://github.com/torvalds/linux/blob/v7.4-rc6/include/net/page_pool.h)

### Next review
Lesson 53: TCP internals/congestion control, retransmission timers, qdisc/pacing and how congestion/backpressure interacts with NVMe/TCP command deadlines. Recheck kernel.org, linux-next and mainline before making any new-status claim.



## Checkpoint — 2026-12-07 21:10 IST (Lesson 53: TCP internals/congestion control)

### Repository inspection and sequence
- Inspected main branch before writing: Lesson 52 was the latest file in `lessons/00-foundations/`; interview bank ended at Question 646; previous upstream checkpoint was 2026-12-07 20:15 IST.
- Added Lesson 53 as a new file. Existing lessons were not replaced.
- Six learning paths and the dedicated driver lifecycle/capstone track remain present.
- The README has historical stale pointers through earlier lessons; this run appends a new authoritative checkpoint rather than rewriting historical milestones.

### Release status (checked 2026-12-07)
- kernel.org lists mainline **v7.4-rc6** (2026-12-06), stable **v7.3.8** (2026-12-06), and LTS **v6.18.67**, **v6.12.121**, **v6.6.164**, **v6.1.194** (2026-12-06). Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html
- Latest listed linux-next snapshot: **next-20261204** (2026-12-04). This is integration testing, not released/mainline functionality.
- Linus mainline HEAD remains v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364` in the repository's recent commit listing. No newer Linus merge/commit was observed in the checks for this checkpoint.

### Upstream briefing and classification
1. **Merged mainline — tracing fixes:** [trace-v7.4-rc5 merge 530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d). Maintainer merge message documents a seq_lseek NULL dereference, zero-length dynamic-string filter matching, IRQ-safe ring-buffer reader locking, panic-time reader-lock deadlock avoidance, RCU filter lifetime and trace buffer file-reference fixes. For this lesson the important implication is instrumentation correctness and trace-buffer lifetime; it does not change TCP congestion control.
2. **Merged mainline — BPF fixes:** [merge f675d60](https://github.com/torvalds/linux/commit/f675d60). Earlier constituent packet metadata fixes [b940234](https://github.com/torvalds/linux/commit/b940234) and [90224f1](https://github.com/torvalds/linux/commit/90224f1) remain relevant to packet observers after ESP/inner-header transformations. No new BPF congestion-control API is claimed.
3. **Merged mainline — scheduler urgent fixes:** [bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b8). Potentially relevant to softirq/completion scheduling investigations; inspect constituent diffs before attributing network performance effects.
4. **Merged mainline — locking urgent fixes:** [0086c6d](https://github.com/torvalds/linux/commit/0086c6d). Relevant to lock-order correctness generally; no specific TCP semantic change is inferred from the merge title.
5. **Merged mainline — block fixes:** [b95a6d49](https://github.com/torvalds/linux/commit/b95a6d49). Relevant to storage completion context; not evidence of TCP behavior change.
6. **Released/stable:** v7.3.8 and listed LTS versions are distinct release channels. Do not assume every v7.4-rc6 fix is backported.

### Evidence-backed observations (not feature claims)
- Linux keeps congestion-control algorithms behind a pluggable framework; CUBIC and BBR use different signals and pacing/window strategies. Sources pinned to v7.4-rc6: `net/ipv4/tcp_cubic.c`, `net/ipv4/tcp_bbr.c`, `net/ipv4/tcp_cong.c` and `Documentation/networking/tcp_congestion_control.rst`.
- The BBR source comments describe delivery-rate/min-RTT estimates and STARTUP/DRAIN/PROBE_BW/PROBE_RTT state phases; its comments recommend fq pacing. This is implementation/documentation evidence, not a guarantee of lower p99 for NVMe-oF.
- TCP ACK, TCP retransmission, NVMe command completion and backend durability are separate events. This is a protocol/layering distinction, not a new kernel feature.
- **No new TCP congestion-control-specific mainline merge or newer linux-next snapshot was independently confirmed** relative to the 20:15 checkpoint. No TCP-specific proposed patch is promoted to merged status in this checkpoint.
- No new multi-release TCP trend or AI-assisted kernel-engineering trend is asserted from this limited interval.

### Lesson 53 source baseline
All implementation links are pinned to Linux v7.4-rc6:
- `net/ipv4/tcp.c`, `tcp_input.c`, `tcp_output.c`, `tcp_timer.c`, `tcp_cong.c`
- `net/ipv4/tcp_cubic.c`, `net/ipv4/tcp_bbr.c`
- `net/sched/sch_fq.c`, `net/sched/sch_generic.c`
- `drivers/nvme/host/tcp.c`, `drivers/nvme/target/tcp.c`
- `Documentation/networking/tcp_congestion_control.rst`, `Documentation/networking/ip-sysctl.rst`

### Validation honesty
- Lesson 53, observational commands and a disposable veth/netem experiment plan are documented.
- No kernel build, iperf3 run, netem experiment, congestion-control change, NVMe-oF traffic test, KUnit, kselftest or physical NIC/audio/DSP test was executed.
- No benchmark values or hardware behavior are asserted.

### Next lesson
**Lesson 54 — Linux qdisc, traffic control, AQM and network backpressure:** fq/fq_codel/CAKE concepts, HTB/TBF shaping, ECN/RED, queue limits, BQL, TX completion and how to protect NVMe-oF and audio deadlines under mixed traffic.


## Checkpoint — 2026-12-07 22:14 IST (Lesson 54: qdisc/AQM/BQL)

### Repository and previous checkpoint
- Inspected `main`, progress ledger, interview bank, curriculum, README, driver track and previous upstream checkpoint (2026-12-07 21:10 IST).
- Lesson 53 was latest; Lesson 54 added as a new file. Interview bank ended at 656; questions 657–666 appended.
- Source baseline for lesson: Linux v7.4-rc6, tag `292ac9b693fa0ccb541abb54c60a8507507ce364`.

### Release and tree status — checked 2026-12-07
- Mainline: **v7.4-rc6**, commit `292ac9b693fa0ccb541abb54c60a8507507ce364` (2026-12-06).
- Stable: **v7.3.8**.
- Longterm: **v6.18.67**, **v6.12.121**, **v6.6.164**, **v6.1.194**.
- Kernel.org also labels **5.15.227** and **5.10.276** EOL; do not describe them as maintained LTS streams.
- Latest listed linux-next: **next-20261204** (2026-12-04). It is an integration snapshot, not released functionality.
- Sources: [kernel.org release index](https://www.kernel.org/), [kernel.org archive](https://cdn.kernel.org/), [Linus mainline history](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/).

### Upstream briefing — classifications
1. **Merged mainline — v7.4-rc6 release/tag:** [292ac9b](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). This is a release-candidate tag, not stable 7.4.
2. **Merged mainline — tracing fixes:** [530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d). The merge message covers reader locking, RCU filter lifetime and trace-buffer/file-reference fixes; useful to engineers relying on tracing during queue/latency diagnosis.
3. **Merged mainline — x86 urgent:** [55b5356](https://github.com/torvalds/linux/commit/55b5356). Architecture fixes can affect interrupt/timer and performance measurement assumptions; inspect constituent diff before attributing network behavior.
4. **Merged mainline — scheduler urgent:** [bb8d40b8](https://github.com/torvalds/linux/commit/bb8d40b8). Relevant to CPU scheduling and softirq investigation; no specific qdisc behavior change inferred from the merge title.
5. **Merged mainline — perf urgent:** [7ec04510](https://github.com/torvalds/linux/commit/7ec04510). Relevant to performance tooling and measurement integrity; inspect constituent changes before using new interfaces.
6. **Merged mainline — locking urgent:** [0086c6d](https://github.com/torvalds/linux/commit/0086c6d). Synchronization correctness context; no qdisc feature claim.
7. **Merged mainline — VFS fixes:** [96a5c14](https://github.com/torvalds/linux/commit/96a5c14). Included as cross-subsystem maintenance context, not a networking change.

No additional qdisc/AQM/BQL-specific Linus merge was independently confirmed in this checkpoint interval. Searches for a new December 7 netdev/lore qdisc series did not produce a sufficiently verifiable specific patch. Do not invent one.

### Trend observations — evidence and confidence
- **Queueing delay is a cross-layer property (engineering interpretation; high confidence):** qdisc/NIC TX backlog is only one queue in a path that also includes TCP/socket, NVMe/TCP and target backend. The pinned qdisc and netdevice source supports the boundaries; no single qdisc can reserve DRAM bandwidth or bound firmware service.
- **Driver completion feedback is a correctness contract (source/API observation; high confidence):** BQL sent/completed byte accounting depends on driver TX submission/completion behavior. Reset and stale completion handling must be audited in the actual NIC driver.
- **Observability lifetime matters (cross-subsystem interpretation; medium confidence):** the trace merge's reader/RCU/reference fixes reinforce that instrumentation must remain correct under concurrent close/teardown; do not claim a broad new trend from one merge.
- No new qdisc algorithm, ECN behavior or BQL API is claimed as introduced in this interval. No multi-release trend or AI-assisted networking-development trend is asserted.

### Lesson 54 source baseline
Pinned implementation links in the lesson:
- `net/sched/sch_fq.c`, `sch_fq_codel.c`, `sch_codel.c`, `sch_red.c`, `sch_htb.c`, `sch_tbf.c`
- `include/linux/netdevice.h`, `net/core/dev.c`
- `Documentation/networking/codel.rst`, `Documentation/networking/scaling.rst`
- NVMe/TCP host `drivers/nvme/host/tcp.c`

### Validation
- Published read-only qdisc/NIC/BQL inventory and disposable namespace/veth qdisc replacement/cleanup commands.
- No kernel build, traffic benchmark, qdisc mutation on physical NIC, KUnit, kselftest, NIC reset, DMA teardown or audio/DSP hardware test executed.
- No performance numbers or hardware outcomes asserted.

### Next deep dive
Lesson 55 — network device TX/RX driver lifecycle and queue correctness: skb ownership, ndo_start_xmit, DMA descriptors, BQL, NAPI, XDP, reset/remove and generation-safe teardown.


## Checkpoint 2026-12-07 23:10 IST — Lesson 55 / NIC driver lifecycle

### Release and integration status
- kernel.org archive at this check: mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. The archive marks 5.15.227 and 5.10.276 EOL. Latest listed linux-next is **next-20261204**. Source: https://cdn.kernel.org/ and https://www.kernel.org/releases.html.
- Linus tag: [v7.4-rc6](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/refs/tags/v7.4-rc6), commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. [Linus's rc6 announcement](https://lists.openwall.net/linux-kernel/2026/12/06/1496) asks for continued testing and early 7.5 pull-request preparation; it calls drivers, networking and selftests prominent in rc6.
- No linux-next snapshot newer than next-20261204 was listed. Do not infer that no work exists; the indexed snapshot is the boundary of this check.

### Selected upstream briefing
1. **Merged mainline / v7.4-rc6 — TCP correctness:** rc6 includes fixes for CA module refcount underflow in `tcp_v4_syn_recv_sock()`, a spurious RST when a SYN_RECV race is lost, and zero `snd_cwnd_clamp` from a partially updated tcp_metrics entry. These affect connection creation/recovery and congestion state, not a new congestion-control feature. See [rc6 merge history](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux).
2. **Merged mainline / v7.4-rc6 — packet metadata:** `bpf_redirect_neigh()` stale `skb->csum` fix is in rc6. Packet metadata correctness matters to redirect/offload observability; it does not change generic NIC DMA ownership.
3. **Merged mainline / v7.4-rc6 — NIC driver fixes:** mlx5e ARFS NULL dereference, hinic probe behavior when firmware lacks optional RX VLAN filtering, stmmac uninitialized AXI burst-length array and r8169 RX-overflow interrupt ordering are listed in Linus's rc6 announcement. Compatibility implication: optional firmware capabilities should not make probe fail unless the feature is required; interrupt status must be handled before unmask/rearm according to device semantics.
4. **Merged mainline / v7.4-rc6 — sched_ext:** rc6 contains dispatch locking/state-transition fixes and selftests around runqueue locking and capability checks. Driver NAPI/softirq placement analysis must not assume a BPF scheduler can ignore runqueue invariants.
5. **Proposed/review — io_uring zcrx:** netdev list shows DMA-address alignment validation for large RX buffers. Treat as proposal until merged; alignment affects zero-copy receive registration and hardware DMA constraints.
6. **Proposed/review — e100 lifetime:** a patch fixes use-after-free of a control-buffer list in `e100_clean_cbs()`. Review the lifetime/unwind argument; do not report it as fixed in released kernels absent merge evidence.
7. **Proposed/review — netxen modernization series:** list includes proposed DMA barriers, cacheline-aligned stats, NAPI rearm, BQL, `napi_alloc_skb()`, rx_copybreak and doorbell batching. This is a review series, not a new driver behavior available to users.
8. **Proposed/review — Rust net/PHY callbacks:** proposal to pass `&Device` to callbacks without exclusive access; API direction is under review and not a generally available stable driver API.

### Trend observations (interpretation, not feature claims)
- **DMA ordering, IRQ rearm and lifetime recur together:** the netxen series proposes barriers and NAPI rearm changes, while the merged stmmac/r8169 fixes address initialization and interrupt ordering. This supports a correctness focus, not a claim that all NICs share one fix.
- **Firmware capability negotiation should distinguish optional from mandatory features:** hinic's merged probe fix is a concrete example; drivers should log/degrade for optional offloads while retaining hard failure for required datapath capabilities.
- **Zero-copy makes lifetime and alignment more visible:** zcrx DMA alignment is proposed/review; page_pool/XDP/AF_XDP references can outlive descriptors. This is an engineering concern spanning multiple mechanisms, not proof that a single new zero-copy API has landed.
- **Rust networking abstractions remain incremental:** the net/PHY callback proposal is review-stage. Assess merged abstraction coverage and C interop rather than forecasting wholesale driver conversion.

### Source and lesson connection
Lesson 55 pins generic contracts and implementation landmarks to v7.4-rc6: `include/linux/netdevice.h`, `net/core/dev.c`, DMA API, NAPI/page_pool documentation and ixgbe. The rc6 list is a release-candidate summary, while the netdev topic list is proposal evidence. For device-specific DMA barriers/interrupt ordering, consult the selected driver's own source and commit history.

### Validation and gaps
- Lesson 55 published with read-only NIC inventory, tracefs/source-inspection labs and a disposable VM traffic plan.
- No kernel build, module load, traffic benchmark, trace capture, DMA mapping/reset test, KUnit, kselftest or physical NIC/audio/DSP test ran. No local kernel clone or independent hardware reproducer was available.
- Next deep dive: **Lesson 56 — XDP, AF_XDP, page_pool and zero-copy packet processing**, including verifier/attach modes, redirect, UMEM rings, DMA/IOMMU and teardown.


## Upstream checkpoint — 2026-12-08 00:10 IST (Lesson 56)

### Release status
- kernel.org archive checked 2026-12-08: mainline 7.4-rc6 (2026-12-06); stable 7.3.8 (2026-12-06); LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06). 5.15.227 and 5.10.276 are marked EOL.
- Latest listed linux-next remains next-20261204 (2026-12-04); no newer snapshot was visible in the archive.
- Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html. A release candidate is not a stable release.

### Briefing
1. **Merged mainline — net-7.4-rc6:** Linus merge 007722b8211f7b34fdf21b1e6a9c32497633ea29 (Dec 3) incorporates Paolo Abeni's networking fixes. The merge summary explicitly includes not leaving napi->timer queued when deleting NAPI and unregistering xen-netfront's XDP RXQ before destroying page_pool. Lifecycle impact: NAPI timer callbacks and XDP RXQ/page_pool references must not outlive teardown. Test repeated interface down/up and XDP attach/detach under traffic. Exact merge: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/007722b8211f7b34fdf21b1e6a9c32497633ea29
2. **Merged mainline — RSS:** same merge includes ice/iavf fixes preventing unintended switch to symmetric RSS hashing. This changes flow-to-queue distribution and CPU affinity; validate RSS indirection and flow placement after upgrade.
3. **Merged mainline — mlx5e:** same pull includes ARFS NULL dereference fix. Validate accelerated flow-steering enable/disable and teardown on supported hardware before backport.
4. **Merged mainline — page_pool:** bnxt aggregation page-pool recycle-ring sizing fix is listed in the merge. Validate refill/recycle under sustained RX and teardown.
5. **Proposed/review — AF_XDP page-pool memory providers:** Björn Töpel's net-next v1 series posted 2026-11-10 proposes UMEM as a page_pool provider so drivers retain refill/recycle/DMA-sync logic rather than implementing a second AF_XDP RX allocator. It adds core provider installation/refill coordination, generation and capability concepts, and chunk/headroom/multi-buffer checks. Not in v7.4-rc6 baseline: https://lore.kernel.org/netdev/20261115131314.2d3ab96f@kernel.org/
6. **Proposed/review — follow-on scope:** the cover letter says netkit queue leases and bnxt work come later; do not imply they are included or merged.

### Proposed design analysis
Old approach described by the series: AF_XDP zero-copy commonly needs a second driver RX allocator/refill path. Proposed approach: page_pool provider abstraction reuses the driver's refill/recycle/DMA sync while core coordinates provider installation and refill/wakeup. Potential benefit is less duplicated allocator logic. New risk surface includes readable/unreadable netmem, retained-buffer capability, chunk geometry, queue generation on restart, UMEM unbind and DMA quiescence ordering. This is a cross-tree API series touching netmem, page_pool, XSK, netdevice queue management and fbnic; do not cherry-pick a driver conversion alone. Author-reported fbnic/QEMU measurements in the cover letter were not independently reproduced.

Validation plan: KUnit/state models for ring/provider transitions; BPF selftests for bind/unbind and need-wakeup; KASAN/KCSAN/lockdep; DMA API debugging and IOMMU fault checks; controlled hardware reset/hot-unplug. A userspace ring model cannot prove bus-master quiescence.

### Trend observations (engineering interpretation)
- NAPI/XDP/page_pool teardown remains a cross-object lifetime boundary, evidenced by two distinct fixes in the merged net pull; this is not a universal driver defect.
- AF_XDP zero-copy is being explored through common memory-provider abstractions, but the evidence is one proposal series, not a released API trend.
- RSS queue placement belongs in every XDP performance report; record queue count, indirection, IRQ/NAPI CPU placement and flow distribution alongside Mpps and latency.

### Source archaeology and limits
- Merge evidence: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/007722b8211f7b34fdf21b1e6a9c32497633ea29
- Maintainer pull rationale: https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/09136.html . Paolo Abeni notes the pull includes fixes from netfilter, Bluetooth, CAN and LoWPAN and a significant LLM-driven finding backlog; this is maintainer commentary, not evidence that generated patches are correct.
- Proposed series: https://lore.kernel.org/netdev/20261115131314.2d3ab96f@kernel.org/ . The reported performance figures are author-reported.
- No local upstream clone, git blame, independent benchmark, hardware reproducer or physical test was available. Claims beyond the cited merge summary require checking the pinned tree/diff.

### Validation and next step
Lesson 56 and commands are instructional only. No build, XDP attach, AF_XDP bind, BPF selftest, NIC benchmark, DMA/IOMMU, reset/hot-unplug, KUnit, kselftest or physical hardware test ran. Next: Lesson 57 — BPF verifier, maps, CO-RE/BTF and production XDP observability/security.


## Upstream checkpoint — 2026-12-08 01:12 IST (Lesson 57)

### Release status
- kernel.org archive checked 2026-12-08: mainline v7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (all listed 2026-12-06). 5.15.227 and 5.10.276 are marked EOL.
- Latest listed linux-next remains next-20261204 (2026-12-04); no newer snapshot was visible in the archive.
- Sources: https://cdn.kernel.org/ and https://www.kernel.org/releases.html . v7.4-rc6 is a pre-release, not stable.
- Linus mainline HEAD observed: v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Briefing
1. **Merged mainline — BPF fixes merge:** f675d60 is present in Linus's v7.4-rc6 history. The nearby merged fixes b940234 (preserve skb transport_header for ESP offload) and 90224f1 (avoid an unset inner transport header) correct packet metadata assumptions after encapsulation/decapsulation. Impact: BPF packet parsers and telemetry must validate header offsets/metadata for the actual skb path. Exact history: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/f675d60
2. **BPF-next, not mainline — verifier pass/equation work:** bpf-next has verifier work to verify in passes with equations in state, plus follow-up fixes for path precision and allocation failure. The series author explicitly says the fixes do not make the verifier accept unsafe programs; they address analysis correctness/robustness. Not v7.4-rc6 functionality. Evidence: https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/2bf3351c5f894697e8443eeef5333d4c4ce90cab and https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/4bac3a5d8dc979c4bc77e10c0a015dae3e5ed4f9
3. **BPF-next, not mainline — many main programs per load:** preparatory change 8021b5d states that the next patch allows one BPF_PROG_LOAD to contain multiple main programs sharing called functions; current verifier assumptions around subprogram 0 are refactored. This is preparatory, not released behavior. https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/8021b5d6fe0b943ef13016dcd6e77f89eb0ad206
4. **BPF-next — cancellation semantics:** c846c98 consolidates runtime cancellation handling for loops, recursion, arena faults and bpf_throw; rationale is to avoid continuing with partially valid results after fatal runtime conditions. Not mainline baseline. https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/c846c98451b96c2e3f0e7f792f7b3424b3b03479
5. **BPF-next — sockmap correctness:** the BPF tree contains a merge addressing corking, redirects, recvmsg and socket-death handling. It is relevant to stream-parser/verdict lifetime and backpressure, but do not describe it as v7.4-rc6 functionality unless Linus merge evidence is found. https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/HEAD
6. **Merged mainline — general release-candidate context:** trace, x86, scheduler, perf, locking, VFS, I2C, block and io_uring merges appear in the Linus history after the previous checkpoint. They are not all BPF changes and are not automatically backported to stable. https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux

### Trend observations (carefully scoped)
- Verifier analysis precision and resource handling are active development topics across multiple bpf-next commits; this is a trend in the BPF-next development stream, not a released verifier redesign.
- Runtime cancellation is being made more uniform across distinct BPF failure modes in a proposed/in-flight bpf-next series; assess resulting struct_ops/sched_ext/TCP callback semantics before adoption.
- Packet metadata correctness remains important across decapsulation/offload paths; two distinct merged fixes support this narrow observation, not a claim of broad verifier change.
- Multi-main-program loading is being prepared in bpf-next; it may change verifier/load organization but is not baseline API.

### Compatibility, risks and validation
- Do not backport bpf-next verifier refactors independently of their dependent commits. Verifier state representation and program load behavior are core security-sensitive code.
- For merged skb metadata fixes, backport only to trees with the same surrounding skb/offload semantics; test ESP/offload, decapsulation, BPF parser, tunnels and non-offload paths.
- Validate verifier work with tools/testing/selftests/bpf, targeted verifier tests, KASAN/KCSAN/lockdep where relevant, CONFIG_NET and !CONFIG_NET builds, and architecture/JIT coverage. No such tests were run in this authoring session.
- BTF/CO-RE labs are instructional; no compile, BPF_PROG_LOAD, verifier run, XDP attach or benchmark was performed.

### Source archaeology and limits
- Linus history mirror: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux
- BPF-next verifier pass merge and maintainer summary: https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/2bf3351c5f894697e8443eeef5333d4c4ce90cab
- BPF-next many-main-program preparation and stated no-functional-change rationale: https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/8021b5d6fe0b943ef13016dcd6e77f89eb0ad206
- BPF-next cancellation rationale: https://kernel.googlesource.com/pub/scm/linux/kernel/git/bpf/bpf-next/%2B/c846c98451b96c2e3f0e7f792f7b3424b3b03479
- No local upstream clone/git blame, independent verifier test, BPF selftest or hardware reproducer was available. Claims are limited to visible commit summaries and pinned source landmarks.

### Next lesson
Lesson 58 — BPF tracing and observability: tracepoints, kprobes/fentry, BTF attach, ringbuf/perfbuf, bpftrace, CO-RE production tooling, overhead and safe deployment.


## Upstream checkpoint — 2026-12-08 02:12 IST (Lesson 58)

### Repository comparison
- Inspected main before authoring: Lesson 57 exists; Lesson 58 did not; interview bank ended at 696. Previous checkpoint: 01:12 IST.
- Added Lesson 58 pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and revision status
- kernel.org archive checked 2026-12-08: mainline v7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194. 5.15.227 and 5.10.276 are marked EOL.
- Latest listed official linux-next snapshot remains next-20261204. A separate linux-next integration mirror has a Dec 6 merge report; it is not the official named snapshot or a release.
- Linus mainline HEAD remains v7.4-rc6, 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Briefing
1. **Merged mainline — tracing fixes merge:** Linus merged trace-v7.4-rc5 as 530b129, present in v7.4-rc6. Inspect the merge diff and component commits before attributing behavior; merge title alone does not establish individual API details. https://code.googlesource.com/linux/torvalds/linux/+/530b129
2. **Proposed/review — tracefs backup-instance races:** Dec 3 series reports empty-read blocking and deadlock/UAF when rmdir races with backup autoremove. Tracefs reader/instance lifetime concern; not claimed merged. https://lore-kernel.gnuweeb.org/lkml/?t=20261203024438
3. **Proposed/review — kprobe-multi on inlined functions:** RFC explores BTF-assisted discovery/attachment to inlined functions and argument metadata. Compiler inlining complicates symbol-level instrumentation; lifetime, semantics and overhead need review. https://lore-kernel.gnuweeb.org/lkml/?t=20261203024438
4. **Proposed/review — weak typed ksyms without kernel BTF:** Dec 7 libbpf bpf-next series explores loading objects with weak typed kernel symbols without BTF. This is not general CO-RE support. https://lore.jethome.com/lkml/
5. **Proposed/review — arm64 BPF instruction-sync IPI reduction:** bpf-next series targets instruction synchronization overhead; requires architecture-specific correctness and cross-CPU visibility validation. https://lore.jethome.com/lkml/
6. **Merged mainline context — BPF packet metadata:** b940234 and 90224f1 were already in v7.4-rc6 before this checkpoint; context, not new Dec 8 merges. https://code.googlesource.com/linux/torvalds/linux/+/b940234

### Trend observations
- Tracefs object lifetime: review attention to readers, backup instances, autoremove and removal races is a concrete tracing lifecycle theme; cited series remains proposed/review.
- BTF-dependent observability portability: weak-typed-ksym and inlined-function proposals show active work where symbol/type information is incomplete; they do not guarantee cross-kernel probe portability.
- Architecture cost of BPF runtime changes: arm64 instruction-sync IPI reduction is a targeted proposal, not evidence of a broad released performance trend.
- Observer effect remains a design constraint: event transport, per-CPU aggregation and probe choice trade diagnostic fidelity against cache contention, memory and hot-path latency.

### Compatibility, risks and validation
- Tracepoint fields/availability vary by kernel/config; inspect target tracefs formats.
- fentry/fexit needs target BTF/function/attach support; CO-RE field relocation does not guarantee function attachment compatibility.
- kprobe/kretprobe depends on symbol/inlining/blacklist and instance capacity. Validate missed-return accounting.
- Do not backport proposed tracefs/BPF attachment changes without dependencies and subsystem review. Validate concurrent reader/instance removal and attach/detach.
- Recommended: tracing/BPF selftests, KASAN/KCSAN/lockdep, attach/detach stress, stalled consumers, ringbuf exhaustion, architecture/JIT coverage and no-probe versus probe A/B. None ran for Lesson 58.

### Sources and limits
- Archive: https://cdn.kernel.org/
- Linus history: https://code.googlesource.com/linux/torvalds/linux/
- Trace merge: https://code.googlesource.com/linux/torvalds/linux/+/530b129
- Trace race review: https://lore-kernel.gnuweeb.org/lkml/?t=20261203024438
- BPF/libbpf proposals: https://lore.jethome.com/lkml/
- linux-next integration mirror (not official snapshot): https://kernel.googlesource.com/pub/scm/linux/kernel/git/sashal/linux-next/+/dc4f7cef6108bb4d54f196707f7bbd87dea16025
- No local kernel clone/git blame, tracing capture, BPF load, selftest, benchmark or hardware reproducer was available. No test results are claimed.

### Next lesson
Lesson 59 — BPF CO-RE production tooling and kernel telemetry pipeline: libbpf skeleton lifecycle, event schema/versioning, ring-buffer loss accounting, perf sampling, deployment/rollback, privilege model and production overhead budgets.


## Upstream checkpoint — 2026-12-08 03:14 IST (Lesson 59)

### Repository comparison
- Inspected `main` before authoring: Lesson 58 exists; Lesson 59 did not; interview bank ends at Question 706. Last dated upstream checkpoint: 2026-12-08 02:12 IST.
- Added Lesson 59: BPF CO-RE production tooling and kernel telemetry pipeline. Pinned source baseline remains Linus v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and snapshot status
- kernel.org current release page reports mainline v7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 marked EOL.
- The kernel.org front page now lists linux-next next-20261207 (2026-12-07). The CDN archive mirror page still displays next-20261204; record this mirror/index discrepancy rather than claiming a single source says both. Official front-page listing is the freshest observed index.
- Linus mainline remains v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364. No later mainline commit was visible at this checkpoint.

### Briefing (3–8 items; material delta assessment)
1. **No material new mainline delta since 02:12 IST:** Linus HEAD remains v7.4-rc6. The trace, x86, scheduler, perf, locking and VFS merges described in the previous checkpoint remain the latest visible merge context; do not relabel them as new.
2. **Released/stable:** kernel.org lists stable 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194, all dated 2026-12-06. Stable/LTS are distinct from the v7.4-rc6 development baseline.
3. **linux-next:** latest front-page snapshot observed is next-20261207. No newly inspected BPF/tracing series from this snapshot is promoted to released functionality in this checkpoint.
4. **Merged mainline context:** trace-v7.4-rc5 merge 530b129 and BPF packet metadata fixes b940234/90224f1 remain relevant to observability correctness, but were already recorded in the prior checkpoint.
5. **Proposed/review context:** tracefs backup-instance lifetime, kprobe-multi/inlined-function attachment, weak typed kernel symbols without BTF and arm64 instruction-sync IPI reduction remain review/development leads from the previous checkpoint; no new status transition independently verified here.
6. **Lesson-specific source evidence:** v7.4-rc6 ringbuf docs explain shared cross-CPU ordering/memory motivations and non-blocking reservation; libbpf overview and bpftool-gen docs describe skeleton open/load/attach/destroy lifecycle. These are source/documentation facts, not new kernel features.

### Trend observations
- **Schema compatibility is an operational contract:** independent producer/consumer rollout, persistent map reuse and event layout evolution require versioning and explicit rejection/migration. This is engineering interpretation grounded in the skeleton/map and ring-buffer APIs.
- **Telemetry loss is multi-stage:** kernel reservation failure, userspace decode rejection, bounded queue drop and exporter persistence failure must be counted separately. This is a design recommendation, not a kernel guarantee.
- **Topology remains workload-dependent:** shared ringbuf ordering/memory efficiency, sharded buffer scalability and per-CPU aggregation have different contention/fidelity trade-offs. Kernel documentation explains the shared ringbuf motivation; sharding/aggregate selection is engineering interpretation.
- **Observer effect spans the pipeline:** producer work, map contention, wakeups, userspace callback and export I/O can perturb latency-sensitive audio/DSP and networking. Validate with controlled A/B rather than inferring causality.

### Compatibility, risks and validation
- CO-RE field relocation does not promise helper, kfunc, attach-type or semantic compatibility. Record kernel BTF/build identity, libbpf/clang/bpftool versions and object hash.
- A generated skeleton is tied to its BPF ELF interface. Regenerate and test it with the exact object; do not hand-edit generated headers.
- Ringbuf reserve is non-blocking. Count failed reservations; never retry/spin in IRQ, NAPI or other hot paths.
- Pinned maps outlive an individual process/FD if other references/pins remain. Version schemas and reconcile stale pins before rollout.
- Validate old/new producer-consumer matrix, truncated/unknown records, ring exhaustion, stalled consumer, daemon crash/restart, partial attach failure, duplicate attach and rollback.
- Recommended: BPF selftests, verifier logs, decoder fuzzing, KASAN/KCSAN/lockdep where applicable, no-probe/tracepoint/fentry/kprobe A/B, and hardware correlation of IRQ/NAPI, NVMe and ALSA periods. No tests ran for Lesson 59.

### Exact source and release references
- Kernel release/index: https://www.kernel.org/ and https://cdn.kernel.org/
- Release lifecycle: https://www.kernel.org/releases.html
- Linus v7.4-rc6: https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364
- v7.4-rc6 ringbuf docs: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst
- v7.4-rc6 libbpf overview: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/libbpf/libbpf_overview.rst
- v7.4-rc6 skeleton generator: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/bpf/bpftool/Documentation/bpftool-gen.rst
- v7.4-rc6 ringbuf consumer implementation: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/lib/bpf/ringbuf.c
- Ringbuf design history/documentation: https://docs.kernel.org/6.2/bpf/ringbuf.html

### Source archaeology and limits
- Documented rationale: ringbuf addresses per-CPU perf-buffer memory utilization and cross-CPU event ordering; map integration reuses map tooling/introspection.
- Observed source: libbpf maps consumer and producer/data areas, validates map type and dispatches records; exact pinned source above.
- Engineering interpretation: use bounded event records for incident timelines and per-CPU maps for always-on aggregates; select sharding only after measurement.
- No local upstream clone/git blame, build, BPF load, attach, BPF selftest, decoder fuzz, benchmark or physical audio/NIC/DMA test was executed. No test result is claimed.

### Next lesson
Lesson 60 — Production eBPF telemetry operations: privilege separation, bpffs ownership, map persistence/migration, service supervision, multi-kernel compatibility matrix, resource quotas, auditability and fleet rollout.



## Upstream checkpoint — 2026-12-08 04:13 IST (Lesson 60)

### Repository comparison
- Inspected `main` before authoring: Lesson 59 present; interview bank ends at Question 716; previous checkpoint 03:14 IST. Added Lesson 60 on production eBPF operations/fleet deployment.
- Pinned curriculum source baseline remains Linus v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and integration status
- kernel.org front page: mainline v7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207.
- CDN archive index continues to show next-20261204 while front page shows next-20261207. Treat as index/mirror discrepancy; do not claim both are the same snapshot.
- Linus mainline HEAD remains 292ac9b693fa0ccb541abb54c60a8507507ce364. No material new mainline merge delta verified since 03:14 IST.
- The prior merged trace/BPF changes remain context only: [trace fixes merge 530b129](https://github.com/torvalds/linux/commit/530b129), [ESP-offload skb metadata b940234](https://github.com/torvalds/linux/commit/b940234), [inner-header metadata 90224f1](https://github.com/torvalds/linux/commit/90224f1).

### Briefing
1. **Mainline: no material new delta verified.** v7.4-rc6 remains Linus HEAD; no new merge is invented for this checkpoint.
2. **Released/stable:** kernel.org lists 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194, dated 2026-12-06.
3. **linux-next:** front page lists next-20261207; CDN mirror index still lists next-20261204. Snapshot-specific patch status was not independently revalidated here.
4. **Merged mainline context:** trace/BPF fixes 530b129, b940234 and 90224f1 are previously reported; no status upgrade or new date claimed.
5. **Proposed/review:** earlier tracefs/kprobe-multi/weak-ksym/arm64 leads remain unconfirmed for status transition; no new BPF operations proposal promoted to mainline.
6. **Operations source focus:** pinned v7.4-rc6 `kernel/bpf/syscall.c` and `fs/bpf/inode.c` show object syscall and bpffs implementation surfaces; map pins/FDs/links have distinct references. No local kernel git clone or blame was available.

### Evidence-backed trend observations (facts vs interpretation)
- **Object lifetime vs process lifetime:** BPF FDs and bpffs pins are independent references; daemon crash alone does not imply object destruction. Production reconciliation is an engineering requirement.
- **Map schema as operational ABI:** type/size/flags/BTF/semantics must be validated across independent producer/consumer upgrades; pinning is not migration.
- **Least privilege and policy are deployment-specific:** capabilities, LSM, lockdown, namespace and attach type affect authorization; do not prescribe a universal capability set.
- **Resource budgets must include topology:** per-CPU map memory scales with possible CPUs; event transport and userspace queue/spool can become a system-wide denial-of-service path.

### Compatibility, risks and validation
- CO-RE does not guarantee helper/kfunc/attach or semantic compatibility. Capture BTF identity, kernel config, architecture, verifier log, policy/audit and toolchain tuple.
- Never delete pins by PID/name alone. Validate owner/generation and actual object references; avoid cross-tenant writable bpffs directories.
- Use dual-map migration for incompatible state where rollback is required; reset only reconstructible ephemeral data.
- Health gates include attach/hook counters, ring reservation failures, collector queue drops, CPU/memory/spool, workload p99 and audio XRUN indicators.
- Validate partial failure at each load/attach/pin/commit boundary, crash/restart, kernel upgrade, schema mismatch, decoder fuzz, BPF selftests, KASAN/KCSAN/lockdep where applicable and no-agent/aggregate/sample/full-stream A/B.
- No kernel build, BPF load/attach, service rollout, fault injection, selftest, fuzz, benchmark, KUnit or physical hardware test ran for Lesson 60.

### Pinned sources and release evidence
- Kernel release/index: https://www.kernel.org/ ; CDN: https://cdn.kernel.org/
- Release lifecycle: https://www.kernel.org/releases.html
- Linus v7.4-rc6: https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364
- BPF syscall/object operations: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/kernel/bpf/syscall.c
- bpffs implementation: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/fs/bpf/inode.c
- BPF ringbuf docs: https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/bpf/ringbuf.rst
- BPF selftests: https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/tools/testing/selftests/bpf

### Source archaeology and limits
- Documented facts: BPF objects are referenced through FDs and pins; kernel BPF syscall and bpffs source files are pinned above.
- Observed behavior to inspect: object get/pin/unpin and inode reference handling in the pinned source; no local git blame/history execution was available.
- Engineering proposals: generation manifests, state machine, health gates and dual-map rollout are educational deployment patterns, not upstream kernel APIs.
- Current linux-next listing and stable release status are from kernel.org. No new subsystem PR/review transition independently verified in this pass. AI-assisted kernel engineering trend not evidenced; no claim made.

### Next lesson
Lesson 61 — BPF security, LSM interaction, capabilities, lockdown, delegation and multi-tenant isolation.


## Upstream checkpoint — 2026-12-08 05:12 IST (Lesson 61)

### Repository comparison
- Inspected `main` before authoring: Lesson 60 exists; Lesson 61 did not; interview bank ends at Question 726; previous upstream checkpoint is 04:13 IST.
- Added Lesson 61 on BPF security, LSM interaction, capabilities, delegation and multi-tenant isolation. Curriculum source baseline remains Linus v7.4-rc6, commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and tree status
- kernel.org: mainline v7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; linux-next next-20261207. 5.15.227 and 5.10.276 are marked EOL. https://www.kernel.org/ and https://cdn.kernel.org/
- Linus HEAD remains 292ac9b693fa0ccb541abb54c60a8507507ce364. No material new mainline merge delta after the previous 04:13 checkpoint was verified.
- **Merged mainline context, not a new delta:** [BPF fixes pull f675d60](https://lore-kernel.gnuweeb.org/bpf/20261206013621.3015100-1-alexei.starovoitov%40gmail.com/) includes token inode reopen prevention, links rejected on modules still loading, RCU-delayed inode-storage destruction, build-id file-read validation and skb metadata/checksum fixes.
- **Merged mainline, specific lifetime fix:** [f6f85b59](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875) delays inode-storage destruction until after an RCU grace period because RCU path walks can still invoke BPF LSM on an inode. It is in the current mainline history; not a new feature since Lesson 60.
- **Merged framework rationale:** [LSM pull discussion, 2026-10-16](https://lkml.iu.edu/2610.2/02930.html) describes namespace hooks/object blobs/audit records and mount-idmap context. The maintainer notes some hooks had no in-tree users at that point; Landlock and future SELinux/BPF LSM consumers were expected. Do not infer universal hook use.
- **Proposed/review:** [BPF LSM policy-object kfunc series](https://lists.openwall.net/linux-kernel/2026/09/09/2683) and [LSM hook extension discussion](https://kernsec.org/pipermail/linux-security-module-archive/2026-September/059454.html). No status transition to mainline independently verified in this run.
- **Next documentation, not v7.4-rc6 functionality claim:** [BPF signing docs](https://docs.kernel.org/next/bpf/signing.html) describe recording a signature verdict and using LSM policy to enforce it. The document explicitly states signing is orthogonal to capability checks and verifier safety.

### Briefing and trend observations
1. Mainline unchanged since 04:13; no new merge invented.
2. BPF fixes f675d60 provides a cluster of security/lifetime correctness work: token inode reopen prevention, links to modules still loading rejected, and inode storage freed only after RCU grace period. Old risk: object or target lifetime could race active operations; new code adds checks/deferred destruction. Driver/security impact: policy hooks can still execute during RCU path walks; test inode teardown and attach-to-module timing. Backport only with matching BPF inode-storage/token/link infrastructure.
3. The inode-storage fix f6f85b59 specifically addresses use-after-free when an RCU path walk creates/uses storage after security_inode_free(). Validate concurrent path walk, inode eviction and BPF LSM execution under KASAN/KCSAN/RCU debugging.
4. LSM namespace/idmap hook additions show framework extensibility, but their exact consumers and policy semantics are per-LSM. Check the hook contract and active LSM stack; do not assume an allow from one LSM overrides a denial from another.
5. BPF signing docs in `next` tree describe provenance verdicts; signature verifies origin/integrity under a trust key, not program correctness or runtime safety. Do not backport or advertise it as a v7.4-rc6 API without source/tag verification.

### Trend interpretation (evidence scoped)
- BPF object/target lifetime across RCU and LSM execution is a concrete correctness theme (f675d60/f6f85b59), not a general claim that all BPF storage is broken.
- LSM hook extensibility is intended to support multiple policy consumers, but hooks should preserve generic contracts; the October merge discussion names future consumers rather than proving all are merged.
- Signature provenance, authorization, verifier safety and runtime policy are separate controls; next-tree signing documentation explicitly preserves capability and verifier checks.
- No new AI-assisted kernel engineering trend was evidenced in this checkpoint.

### Compatibility, risk and validation
- Authorization varies by command, program type, attach type, user namespace, active LSM stack, lockdown, config and distribution backports. Capture exact errno, audit log, verifier log and effective credentials.
- Do not backport token/inode-storage changes without dependent BPF object/RCU lifetime context. Test token inode reopen, module loading/attach races, concurrent RCU path walk and inode storage destruction.
- Validate BPF LSM selftests, negative authorization matrix, LSM stacking, KASAN/KCSAN/lockdep, policy-map update races and cross-tenant map/pin access. None ran in this authoring run.
- No local upstream clone/git blame, BPF load/attach, token delegation test, audit-policy experiment, KUnit, kselftest, fuzz, benchmark or hardware validation was available. Claims are limited to pinned source, kernel.org index and maintainer discussion.

### Sources
- Kernel releases: https://www.kernel.org/ ; https://cdn.kernel.org/
- Linus v7.4-rc6: https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364
- BPF fixes pull rationale: https://lore-kernel.gnuweeb.org/bpf/20261206013621.3015100-1-alexei.starovoitov%40gmail.com/
- RCU inode-storage fix: https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875
- LSM namespace/idmap rationale: https://lkml.iu.edu/2610.2/02930.html
- Proposed BPF LSM policy kfuncs: https://lists.openwall.net/linux-kernel/2026/09/09/2683
- Next-tree signing documentation: https://docs.kernel.org/next/bpf/signing.html

### Next lesson
Lesson 62 — Linux LSM architecture in depth: SELinux, AppArmor, Landlock, IPE, integrity, audit, stacking and policy lifecycle.


## Checkpoint 2026-12-08 06:18 IST — LSM architecture and policy composition

### Repository reconciliation
main was inspected before this run. Lesson 61 and Questions 727–736 were the latest lesson/bank checkpoint; Lesson 62 was absent. Previous checkpoint: 2026-12-08 05:12 IST.

### Release and tree status
- kernel.org archive/front page: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06).
- **5.15.227** and **5.10.276** are marked EOL.
- Latest linux-next listed: **next-20261207** (2026-12-07).
- Linus mainline HEAD: **292ac9b693fa0ccb541abb54c60a8507507ce364**, v7.4-rc6. No new LSM-specific Linus merge after the 05:12 checkpoint was verified.

Sources: [kernel.org archive](https://cdn.kernel.org/), [release lifecycle](https://www.kernel.org/releases.html), [Linus mainline commits](https://github.com/torvalds/linux/commits/master).

### Selected briefing

1. **Released/mainline baseline — Landlock task-scoped restrictions.** Landlock is a stackable LSM intended to let even unprivileged tasks add restrictions without relaxing existing DAC/LSM controls. ABI/config/boot enablement is target-kernel dependent. [v7.4-rc6 userspace ABI](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/userspace-api/landlock.rst).
2. **Released/mainline baseline — LSM build-time composition.** LSMs are selected through CONFIG_LSM and boot-time lsm=, not ordinary dynamically loaded modules. The configured list/order and framework constraints are part of the deployed security configuration. [Security Kconfig](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/Kconfig) and [LSM initialization](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/lsm_init.c).
3. **Merged mainline context — BPF fixes pull f675d60.** The December 6 BPF pull includes token inode reopen prevention and inode-storage RCU lifetime corrections. The latter matters when BPF LSM runs during an RCU path walk. [Maintainer pull rationale](https://lore-kernel.gnuweeb.org/bpf/20261206013621.3015100-1-alexei.starovoitov%40gmail.com/) and [inode-storage fix f6f85b59](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f6f85b59efbda05fcc03472f57012759879f9875). Already in v7.4-rc6, not new since 05:12.
4. **Proposed/review — Landlock mediation of capabilities guarding LSM policies.** [v2 six-patch series, 2026-11-17](https://lists.openwall.net/linux-kernel/2026/11/17/1380), with [v3 follow-up, 2026-11-18](https://lists.openwall.net/linux-kernel/2026/11/18/2155). It proposes security_capable_lsm() and a capable_lsm hook to prevent Landlock capability-use restrictions being bypassed by internal cap_capable() checks guarding SELinux/AppArmor/Smack policy. The series explicitly discusses atomic context, other-task credentials and avoiding behavior changes for existing capable consumers including BPF LSM. No merge into Linus mainline confirmed in this pass.
5. **Proposed/review context — Landlock namespace-use restrictions.** [v6 series, 2026-10-14](https://lists.openwall.net/linux-kernel/2026/10/14/775) proposes mediation of namespace create/join/acquire through new hooks and per-type rules. Treat as review context; current merge status not independently confirmed.
6. **Released/documented behavior — IPE integrity policy.** IPE evaluates immutable integrity properties for operations such as execution, firmware and module loading; policy deployment/activation and audit are documented separately from SELinux/AppArmor MAC. [IPE docs](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/ipe.rst).

### Old versus proposed behavior: capable_lsm

The November proposal explains a composition gap: some LSMs guard their own policy management with cap_capable() to avoid asking every other LSM to authorize the capability. A Landlock domain that denies general capability use may therefore fail to constrain those policy-management checks.

Proposed design: a dedicated LSM-aware capability hook identifies the policy-owning LSM. This avoids changing the semantics observed by all existing generic capable hook consumers (including BPF LSM), but means a capability-restricting LSM may need to implement both general and LSM-specific capability mediation.

Impact: policy-management operations for SELinux/AppArmor/Smack and Landlock composition. Risk: hook context can be atomic and credentials may belong to a different task; implementations must not sleep or assume current_cred(). Compatibility: proposed API only until merged; do not use in released driver/policy code without target-tree verification. Validation: Landlock selftests under Landlock+Smack/AppArmor, SELinux loaded policy, non-root UID/GID, atomic-context call paths and audit expectations.

### Evidence-backed trend observations

- **Policy composition is an active correctness concern:** multiple November revisions of Landlock capability mediation show that restricting a capability at the generic hook is insufficient if policy-management paths deliberately use lower-level checks.
- **LSM hook contracts need explicit policy-owner identity:** the proposed dedicated capable hook aims to avoid changing semantics observed by every existing generic capability hook consumer.
- **Security and lifetime intersect:** merged BPF inode-storage/RCU correction is a concrete example of an LSM program executing while object lifetime cleanup is in progress.

These are scoped observations based on multiple review revisions plus a merged fix, not claims of a newly shipped LSM feature.

### Driver/SoC impact and validation
- MAC policy may constrain which service opens ALSA/device-control nodes or requests firmware, but does not validate firmware compatibility or stop DMA.
- IPE integrity of a firmware/module artifact does not replace chip-revision/ABI checks, signature-policy design, IOMMU isolation or driver reset sequencing.
- Policy denial does not revoke an already-open FD or quiesce an active device. Driver remove/reset must independently stop submissions, synchronize IRQ/work, stop DMA/firmware and only then release memory.
- Test VFS hooks, inherited Landlock domains, mount namespaces/idmapped mounts, policy update concurrency, IPE firmware/module operations, LSM ordering and audit. Use KASAN/KCSAN/lockdep and relevant Landlock/SELinux/AppArmor/IPE tests.
- No local upstream clone/git blame, kernel build, policy test, selftest, KUnit, sanitizer, QEMU or hardware validation ran in this authoring pass.

### Sources
- [LSM dispatcher, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/security.c)
- [LSM hook definitions, v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/include/linux/lsm_hook_defs.h)
- [SELinux hooks](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/security/selinux/hooks.c)
- [AppArmor source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/apparmor)
- [Landlock source](https://github.com/torvalds/linux/tree/292ac9b693fa0ccb541abb54c60a8507507ce364/security/landlock)
- [IPE documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/admin-guide/LSM/ipe.rst)
- [Landlock capability mediation review](https://lists.openwall.net/linux-kernel/2026/11/17/1380)

### Next lesson
Lesson 63 — Linux Integrity Architecture: IMA, EVM, fs-verity, dm-verity, module/firmware signatures, keyrings and measured/verified boot.


## Checkpoint — 2026-12-08 07:18 IST — IMA/EVM, fs-verity and firmware trust

### Repository reconciliation
Inspected main before authoring. Lesson 62 was latest; Questions 737–746 were present; previous upstream checkpoint was 06:18 IST. Added Lesson 63 and Questions 747–756. Six learning paths and driver lifecycle/capstone retained.

### Release/tree status
Kernel.org lists mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 (2026-12-06), linux-next next-20261207. 5.15.227 and 5.10.276 marked EOL. Linus HEAD remains v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. No new integrity-specific Linus merge after 06:18 was independently verified. Sources: https://www.kernel.org/ and https://cdn.kernel.org/.

### Selected briefing (3–8 items)

1. **Released/stable — fs-verity/IPE notification ordering correction.** Upstream [28d74059fddbd8ae83c7715056b303c402071f6f](https://github.com/torvalds/linux/commit/28d74059fddbd8ae83c7715056b303c402071f6f), stable backport [5f0436428b871b2cc800228837ea49a44d5169ec](https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux/%2B/5f0436428b871b2cc800228837ea49a44d5169ec). Old behavior notified LSM integrity state before fs-verity enablement had irrevocably succeeded; enablement could fail (e.g. insufficient xattr space), leaving stale trusted state. New behavior moves notification to successful enablement paths. Call path: FS_IOC_ENABLE_VERITY -> filesystem enable -> LSM integrity notification -> IPE evaluation. Driver relevance: same commit-point discipline applies when publishing firmware trust state. Compatibility: stable backport exists; verify vendor tree. Validate xattr failure injection, retry and IPE decision.
2. **Released/stable development-tree fix; verify exact target inclusion — IPE dm-verity root-hash RCU.** [Commit 2776e9c28513a1c855a94792b292cbcc533418c8](https://kernel.googlesource.com/pub/scm/linux/kernel/git/jack/linux-fs/%2B/2776e9c28513a1c855a94792b292cbcc533418c8). Old root hash could be freed during ->preresume while policy evaluation dereferenced it. New RCU reclamation matches an evaluation path already under rcu_read_lock(). Risk: resume/reconfiguration race; validate concurrent readers and target resume under KASAN/KCSAN/lockdep. Do not assume every stable/vendor kernel includes it.
3. **Merged mainline historical context — IMA/EVM ML-DSA sigv3.** Mimi Zohar's [v7.2 integrity pull](https://lists.openwall.net/linux-kernel/2026/06/18/1150) documents post-quantum ML-DSA signatures limited to sigv3 for IMA/EVM. This is prior merged development, not a new v7.4-rc6 delta. Validate config, signature format and key support.
4. **Merged mainline historical context — TPM init ordering and IMA policy measurement.** [v7.3 integrity pull](https://www.mail-archive.com/linux-kernel%40vger.kernel.org/msg2650983.html) explains CONFIG_IMA_INIT_LATE_SYNC to avoid TPM-bypass mode when TPM init is delayed, trading away possible early measurements; raw policy rules are also measured. This is historical merged context.
5. **Documentation baseline — fs-verity trust anchors.** Current docs distinguish integrity from authenticity and describe IMA, IPE, trusted userspace and built-in signatures. Built-in PKCS#7 support has limitations/attack-surface implications; not a new patch. https://www.kernel.org/doc/html/next/filesystems/fsverity.html

### Evidence-backed trend observations
- Integrity state must be published only after the underlying filesystem state commits (fs-verity/IPE ordering correction).
- Root-hash/object lifetime across resume/reconfiguration requires RCU/refcount discipline (IPE dm-verity fix).
- IMA/EVM signature and TPM ordering support continues to evolve, while early-measurement coverage and key/config compatibility remain deployment trade-offs.
No single commit is presented as a broad trend. No new AI-assisted kernel engineering trend was evidenced.

### Source archaeology and validation limits
- fs-verity fix documents failure after early LSM notification (e.g. xattr-space failure) and moves notification to successful enablement paths.
- IPE dm-verity fix explicitly relies on an existing RCU read-side evaluation path.
- v7.2/v7.3 integrity maintainer pulls document ML-DSA, TPM init ordering and policy measurement rationale.
- No local upstream clone/git blame, kernel build, IMA/EVM appraisal, fs-verity/dm-verity test, TPM attestation, module/firmware load, KUnit, kselftest, fuzzing or physical hardware validation ran.

### Driver/SoC implications
A verified signature does not establish DSP ABI, chip stepping, memory map, rollback policy, IOMMU protection or successful IPC handshake. After verification, validate manifest/target, configure DMA/IOMMU, boot firmware, complete IPC handshake, and keep teardown independent of policy denial. Integrity failure must not leave a remote processor executing partially loaded memory.

### Next lesson
Lesson 64 — Secure Boot, UEFI trust, shim/MOK, kernel keyrings, module signing, kexec verification, measured boot, TPM attestation and end-to-end SoC secure boot.

## Checkpoint — 2026-12-08 08:16 IST — Secure Boot and SoC trust

### Repository reconciliation
Inspected main: Lesson 63 latest, Questions 747–756 present, prior checkpoint 07:18 IST. Added Lesson 64 and Questions 757–766. Six learning paths and driver lifecycle/capstone retained.

### Release/tree status
Kernel.org: mainline 7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194; EOL 5.15.227/5.10.276; linux-next next-20261207. Linus HEAD 292ac9b693fa0ccb541abb54c60a8507507ce364. https://www.kernel.org/ and https://cdn.kernel.org/

### Upstream briefing
- No material new mainline delta since 07:18 IST independently confirmed.
- Existing merged v7.4-rc6 context: trace 530b129, x86 urgent 55b5356, scheduler bb8d40b8, perf 7ec04510, locking 0086c6d, VFS 96a5c14, BPF f675d60, block b95a6d4. Prior context, not new changes.
- Stable/LTS versions are released status. linux-next next-20261207 is integration, not released functionality.
- No UEFI/TPM-specific PR/review status transition independently confirmed; no speculative patch promoted.

### Trend observations
1. Trust is not transitive: firmware Secure Boot, shim/MOK, kernel keyrings, module verification, kexec and IMA/TPM are separate paths.
2. Signatures prove authenticity, not freshness; anti-rollback needs protected monotonic state.
3. Verified firmware still requires SoC/ABI/bounds validation, IOMMU/DMA setup, reset sequencing and IPC handshake.
4. Measured boot supplies evidence, not enforcement by itself.

No AI-assisted kernel engineering trend evidenced. No local upstream clone/git blame, firmware spec or proprietary boot details available.

### Next
Lesson 65 — Kernel keyrings and cryptographic API internals.


## Checkpoint — 2026-12-08 09:19 IST — Kernel keyrings and Crypto API internals

### Repository reconciliation
Inspected the live main branch before authoring. Lesson 64 is latest; interview bank ends at Question 766; previous dated upstream checkpoint is 08:16 IST. Six learning paths and driver lifecycle/capstone track remain present. Added Lesson 65 and Questions 767–776. Base repository head: 07dbbddef4c10099158e6b690e3b1eeef60c0284.

### Release and integration status
Kernel.org on 2026-12-08: mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194; 5.15.227 and 5.10.276 marked EOL; linux-next next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Linus HEAD remains v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364 as last repository-verified mainline baseline; no newer mainline HEAD/merge was independently established in this pass. linux-next is integration, not released functionality.

### Selected upstream briefing
1. **Proposed/review — KEYCTL_PKEY opt-in split, v3 series posted 2026-11-25.** [Patch 1/9](https://lists.openwall.net/linux-kernel/2026/11/25/2791) proposes factoring CONFIG_KEYCTL_PKEY out of CONFIG_ASYMMETRIC_KEY_TYPE and making the userspace KEYCTL_PKEY operations opt-in/off by default. Motivation stated by author: systems needing asymmetric keys only for in-kernel signature verification should not expose the userspace private-key operation interface; other key types may use it without pulling the asymmetric key implementation. Old configuration couples the UAPI operation option to asymmetric-key support; proposed behavior separates them. Impact: kernel configs, keyctl UAPI availability, distro config and embedded/secure-boot images. Compatibility/backport: config symbols and userspace expectations change; do not treat proposal as v7.4-rc6 behavior. Risk: config dependency/defconfig changes and accidental loss of needed UAPI. Validate built-in/module combinations, keyctl negative tests and in-kernel module/firmware verification with KEYCTL_PKEY disabled. Current review/merge status not independently confirmed beyond the v3 posting.
2. **Merged mainline baseline — asymmetric key verification and PKCS#7 semantics.** v7.4-rc6 [pkcs7_verify.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/pkcs7_verify.c) calculates digest, locates signer and calls public-key verification, then checks internal chain. The source documentation explicitly distinguishes internal consistency from external trust-anchor matching. This is existing behavior, not a new merge. Compatibility: consumer-specific trust and usage policy remain required. Validate untrusted signer, blacklisted key, malformed chain, unsupported algorithm and valid signature under untrusted cert.
3. **Merged mainline baseline — key subtype verification contract.** v7.4-rc6 [public_key.c](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/asymmetric_keys/public_key.c) dispatches through asymmetric key subtype and crypto signature/public-key operations. Hardware implementations may be selected only through supported algorithm interfaces and key contracts. Not a new feature claim.
4. **Historical merged context — ML-DSA/PKCS#7 integration.** Earlier 2026 PKCS#7 review [v15 series](https://lists.openwall.net/linux-kernel/2026/01/26/1016) documents allowing an algorithm to own its digest processing for signature formats such as ML-DSA. Historical context only; not a new December change.
5. **Proposed/review — crypto hardware key management.** [CMH key provisioning discussion](https://lkml.iu.edu/hypermail/linux/kernel/2609.2/06005.html) explains a boundary: generic transforms accept raw key material, while a secure hardware datastore may require opaque handles and management verbs (create/import/derive/destroy) not represented by the generic transform API. This is review context, not a claim of merged generic key API.

### Evidence-backed trend observations
- **Separate algorithm support from userspace private-key UAPI:** the KEYCTL_PKEY proposal explicitly seeks asymmetric verification without enabling userspace key operations.
- **Trust policy remains distinct from signature mathematics:** the existing PKCS#7 source explicitly says internal consistency does not match the message against external trust anchors.
- **Hardware-resident keys expose an abstraction boundary:** the CMH discussion describes management/provisioning verbs and opaque private keys that a raw-key transform setup cannot represent. This supports a narrowly scoped management interface plus generic transforms where applicable, not a second private crypto stack.

No new AI-assisted kernel engineering trend was evidenced. No broad trend is inferred from a single patch.

### Source archaeology and validation limits
Lesson pins Crypto API, asymmetric-key, PKCS#7, X.509 and key-service sources to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Review evidence is explicitly classified. No local kernel clone/git blame, build, crypto selftest, keyctl test, module verification, QEMU, hardware crypto, firmware load, KUnit, kselftest or physical hardware validation ran.

### Driver/SoC implications
Cryptographic verification can use software or a registered accelerator; acceleration adds DMA, IRQ, reset, runtime-PM and request-lifetime obligations. A private key held in hardware may not fit a raw-key setkey contract. Firmware trust still requires immutable verify/load bytes, signed manifest binding, target/ABI/rollback validation, IOMMU configuration, reset sequencing and IPC handshake. Revoking a key does not cancel already-submitted accelerator work or quiesce DSP DMA.

### Next lesson
Lesson 66 — Linux Crypto API implementation and hardware accelerator driver engineering: shash/ahash, skcipher/aead, akcipher/sig/KPP, crypto_engine, async request lifecycle, DMA, queueing, fallback, runtime PM and accelerator reset/recovery.




## Checkpoint — 2026-12-08 10:14 IST — Crypto API hardware accelerator drivers

### Repository reconciliation
Inspected live main before authoring: Lesson 65 exists at masterclass/lessons/00-foundations/lesson-65-kernel-keyrings-crypto-api-asymmetric-pkcs7-x509.md; interview bank ends at Question 776; latest upstream checkpoint was 2026-12-08 09:19 IST. Added Lesson 66 and Questions 777–786. Six learning paths and driver lifecycle/capstone remain present. The repository's root README and some masterclass README/progress top summaries still contain older historical lesson counts; this checkpoint is authoritative and those older entries are retained as history rather than silently rewritten.

### Release and tree status
Kernel.org checked 2026-12-08: mainline 7.4-rc6 (2026-12-06); stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 marked EOL; linux-next next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Linus mainline HEAD remains v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Recent trace/x86/sched/perf/locking/VFS/BPF/block merges are already included in the 09:19 checkpoint; no new mainline merge since that checkpoint was verified. linux-next is an integration tree, not released functionality.

### Selected upstream briefing
1. **Proposed/review — QCE runtime-PM reference spans asynchronous DMA completion.** [Bartosz Golaszewski, QCE v15 patch, posted 2026-12-07](https://lkml.rescloud.iu.edu/2612.0/17768.html). The report says qce_handle_queue() previously held a runtime-PM reference only until dispatch returned, although the request completed later in a DMA callback. Autosuspend could gate clocks/drop interconnect vote during active transfer. The proposal acquires the PM ref for dispatch and releases it from async completion or dispatch-failure path. Call path: queue handler -> request setup -> DMA -> qce_async_request_done() -> completion work. Driver impact: clock/interconnect lifetime must cover actual hardware use, not the software submit call. Compatibility: targeted QCE lifecycle fix; no generic Crypto API contract change claimed. Risk: leaked refs on rare error paths versus premature suspend if put occurs too early. Validate delayed DMA, queue errors, autosuspend, timeout/reset and balanced runtime-PM usage. Patch v15 posting is proposed/review evidence, not proof of merge or inclusion in v7.4-rc6.
2. **Merged mainline baseline — crypto_engine queue contract.** [crypto/crypto_engine.c at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/crypto/crypto_engine.c). The engine queues generic async requests, pumps driver operations and provides typed finalization helpers. It does not own DMA mapping, device reset, runtime-PM references or hardware quiescence. This is existing framework behavior, not a new merge.
3. **Merged mainline baseline — QCE implementation.** [QCE core at v7.4-rc6](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/core.c) and [common request path](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/drivers/crypto/qce/common.c) show the concrete queue/dispatch/completion boundary used for source archaeology.
4. **Documented architecture — crypto_engine lifecycle.** [Crypto Engine documentation](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/crypto/crypto_engine.rst) documents allocation/start/stop/exit and per-request prepare/execute/finalize hooks. It does not promise hardware-specific cancellation or DMA teardown.

### Engineering observations (not broad trend claims)
- An asynchronous operation's resource lifetime extends beyond dispatch return. The QCE v15 review is a concrete proposed correction; the source architecture explains why drivers must own the device-side lifetime.
- Queue frameworks centralize scheduling mechanics but do not eliminate hardware ownership. Treat DMA, PM, IRQ, reset and exactly-once completion as separate contracts.
- Hardware acceleration must be measured against software for real request-size distributions; queueing, DMA mapping, wakeups and PM transitions can dominate small operations.

No new AI-assisted kernel engineering trend was evidenced. A single QCE patch series is not generalized into a subsystem-wide trend.

### Source archaeology and validation limits
Lesson 66 pins Crypto API architecture, crypto_engine, QCE core/common, DMA API and runtime-PM sources to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Mailing-list evidence is explicitly proposed/review. No local upstream clone/git blame, kernel build, crypto selftest, QCE hardware test, DMA/IRQ/PM experiment, KUnit, kselftest, sanitizer, benchmark or physical hardware validation ran.

### Driver/SoC implications
For a PCIe or SoC crypto accelerator, keep the PM/interconnect vote and DMA mappings alive until completion or proven quiescence. A timeout/IRQ/reset race needs a single terminal transition. On reset/removal, stop submissions, quiesce bus mastering, synchronize IRQ/work/callbacks, complete outstanding requests once, then unmap/free. The same lifetime discipline applies to DSP firmware loading, SoundWire/HDA DMA and firmware IPC.

### Next lesson
Lesson 67 — Linux Crypto API algorithm implementation and provider selection: algorithm registration, templates, priorities, fallback, SIMD constraints, selftests, testmgr, crypto manager, provider autoloading, and compatibility/security validation.

## Checkpoint — 2026-12-08 11:17 IST — Lesson 67

### Repository comparison
Inspected main before authoring: Lesson 66 latest, interview bank through Question 786, previous checkpoint 10:14 IST. Read this watch, Lesson 66, interview bank, progress, curriculum, README files and driver engineering track. Added Lesson 67 on algorithm/driver identity, registration/allocation, manager lookup, priority/eligibility, templates, fallback, execution context and testmgr. Added Questions 787–796. Six learning paths retained.

### Release and tree status
Kernel.org lists mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 are EOL. Latest listed linux-next is next-20261207. Linus HEAD remains 292ac9b693fa0ccb541abb54c60a8507507ce364. Sources: https://www.kernel.org/ and https://github.com/torvalds/linux/commits.

### Brief upstream briefing
1. Released/mainline: 7.4-rc6 is a pre-release, not stable; stable is 7.3.8.
2. Released/LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194.
3. EOL: 5.15.227 and 5.10.276 marked EOL on kernel.org.
4. linux-next: next-20261207 is the latest listed integration snapshot, not released functionality.
5. Merged mainline context: Dec 6 history includes tracing 530b129, x86 urgent 55b5356, scheduler urgent bb8d40b, perf urgent 7ec0451, locking urgent 0086c6d, VFS fixes 96a5c14, BPF fixes f675d60 and I2C fixes 9d6d8bd. These predate this checkpoint and are not newly reported. https://github.com/torvalds/linux/commits
6. Proposed/review: QCE v15 runtime-PM lifetime correction posted Dec 7 remains proposed/review based on the inspected posting: https://lkml.rescloud.iu.edu/2612.0/17768.html. Not assumed merged or present in v7.4-rc6.

### Evidence-backed observations
- Provider priority is selection metadata among eligible implementations, not proof of performance. Verify selected driver and benchmark realistic workloads.
- Fallback is semantic: in-flight replay can be unsafe for nonce/stateful operations, AEAD and non-exportable keys.
- Provider lifetime is distinct from transform/request lifetime; unregister/remove must drain active work before freeing provider-private state.
- QCE PM/DMA lifetime is a concrete proposed fix, not enough evidence for a broad trend claim.

### Source archaeology and validation
Lesson 67 pins Crypto API architecture, headers, crypto manager/core and QCE references to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Exact allocator/manager call paths must be checked in the target tree; no oversimplified universal call graph asserted. No local upstream clone/git blame, build, provider test, testmgr run, benchmark, KUnit, kselftest, sanitizer or hardware experiment ran.

### Driver/SoC impact
For crypto, DSP and other pluggable engines, distinguish advertised provider capability from silicon capability. Reject unsupported SG/length/alignment, define fallback explicitly, keep key semantics intact, and drain callbacks before freeing device state.

### Next lesson
Lesson 68 — Crypto templates and composed constructions: instance/child-transform lifetime, parameter validation, AEAD composition, autoload/dependencies, registration unwind and test vectors.



## Checkpoint — 2026-12-08 12:17 IST — Lesson 68

### Repository reconciliation
Inspected live main before authoring: Lesson 67 exists; interview bank ends at Question 796; previous checkpoint is 11:17 IST. Read the trend watch, Lesson 67, bank, progress, curriculum and driver track. Added Lesson 68 on template/instance/spawn/tfm/request distinctions, child dependency lifetime, AEAD composition, registration unwind, async teardown and test strategy. Added Questions 797–806. Six learning paths and driver lifecycle/capstone remain maintained.

### Release and tree status
Kernel.org front page on 2026-12-08: mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 marked EOL; linux-next next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Linus GitHub mainline history now shows Dec 7 commits after v7.4-rc6; the latest observed commit is [36727e33dc6a7655d52370afb22696a0b418d70c](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c). The prior v7.4-rc6 base 292ac9b693fa0ccb541abb54c60a8507507ce364 is therefore no longer the latest observed mainline commit. linux-next remains an integration tree, not released functionality.

### Brief upstream briefing
1. **Merged mainline — arm64 build-warning fix, 36727e3 (Dec 7).** The orphaned myri10ge driver's dummy RDMA buffer was partially initialized before an aligned 64-bit MMIO copy; arm64 compiler diagnostics reported an uninitialized u64 read. The patch initializes the whole buffer at declaration and moves DMA-address field setup into the initializer. Call path: myri10ge_dummy_rdma() -> myri10ge_pio_copy() -> __iowrite64_copy(). Hardware/driver implication: compiler-visible initialization matters even when a device protocol only consumes selected words; initialize the full transfer image. Compatibility: narrowly scoped driver build fix; validate arm64 GCC/Clang and ensure exact MMIO payload remains correct. Evidence: https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c
2. **Merged mainline — ath10k restart disconnect quirk, 13781ef (Dec 7).** Sets hw_restart_disconnect for QCA6174 hw3.2. Commit message reports firmware restart can reset a MAC sequence number while association appears intact, leaving traffic stalled until disconnect/reconnect. Call path: hardware restart -> reconfig completion -> station disconnect/reassociation. This is a specific hardware-parameter quirk; the commit explicitly says broader applicability needs driver maintainer judgment. Do not generalize to all ath10k devices. Evidence: https://github.com/torvalds/linux/commit/13781efe819fdb9a5f5b786f7711214566dde6f0
3. **Merged mainline — userfaultfd wait-state simplification, 266bb18 (Dec 7).** After an earlier change made handle_userfault() schedule at most once and return VM_FAULT_RETRY, the waken flag and associated stores/order comment were no longer consumed and were removed. This is a focused cleanup reflecting the new fault retry contract, not a generic memory-management redesign. Evidence: https://github.com/torvalds/linux/commit/266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2
4. **Merged mainline context — block/NVMe fixes in v7.4-rc6, b95a6d4 (Dec 5).** Maintainer pull message groups NVMe-FC UAF/reconnect fixes, NVMe-TCP socket/poll and length/alignment fixes, multipath timer teardown, missed doorbell handling, DMA-BUF SG bounds validation and MMIO-after-resume wait. This was already part of the prior v7.4-rc6 baseline, so it is recorded as important baseline context, not a new post-11:17 delta. Evidence: https://github.com/torvalds/linux/commit/b95a6d4916b4ac6812a0d7b848b04d3bff185d83
5. **Crypto subsystem:** no new crypto-template/AEAD-specific mainline merge or fresh subsystem pull request was independently verified in this pass. The QCE runtime-PM v15 series remains proposed/review as recorded in the 10:14 checkpoint; do not treat it as merged.
6. **linux-next:** next-20261207 is the latest kernel.org listed snapshot. No specific crypto-template change was confirmed from that snapshot during this pass.

### Evidence-backed observations (interpretation, not claims of broad trend)
- Full initialization of data passed to wide MMIO-copy primitives prevents compiler-visible uninitialized reads and makes the complete transfer image deterministic.
- Firmware restart recovery may need protocol-level disconnect/reassociation, not just register reinitialization; the ath10k fix is hardware-specific evidence, not a universal rule.
- Fault-handler simplification can remove state that became redundant after a call-path contract changed; validate the complete wait/retry protocol before deleting ordering state.
- NVMe fixes in the v7.4-rc6 baseline repeatedly emphasize lifetime, bounds, reconnect and resume ordering. This is a cluster in one pull, not enough alone to claim a multi-release trend.

No AI-assisted kernel engineering trend was evidenced. No crypto-specific new merge was invented.

### Source archaeology and validation limits
Lesson 68 pins Crypto API architecture, api docs, algapi infrastructure, crypto core, authenc, GCM and testmgr to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. New mainline commits are linked individually. GitHub commit pages and merge messages were inspected; no local upstream clone/git blame, build, crypto testmgr, AF_ALG experiment, KUnit, kselftest, KASAN/KCSAN, fuzzing or hardware validation ran. Labs are reproducible instructions only.

### Driver/SoC implications
Composed crypto algorithms add a dependency graph above provider/request lifetimes. For SoC crypto, DSP and firmware pipelines, ensure child provider, DMA mappings, PM/interconnect votes, IRQ/work and callback state outlive in-flight operations. Reset/FLR must quiesce DMA before releasing child/request buffers. AEAD fallback must not replay partially executed nonce-bearing operations blindly.

### Next lesson
Lesson 69 — Crypto API test infrastructure, fuzzing, compliance, performance and provider regression engineering.

## Checkpoint — 2026-12-08 13:18 IST — Lesson 69

### Repository comparison
Inspected live `main` before authoring: Lesson 68 is latest; interview bank ends at Question 806; previous checkpoint is 12:17 IST. Read this watch, Lesson 68, question bank, PROGRESS, CURRICULUM, DRIVER-ENGINEERING-TRACK and both README files. Added Lesson 69 on testmgr, KAT/negative/differential testing, provider identity, fuzzing, async/DMA fault injection, compliance boundaries and reproducible performance. Added Questions 807–816. Six learning paths and driver lifecycle/capstone retained.

### Release and tree status
Kernel.org front page on 2026-12-08: mainline 7.4-rc6 (Dec 6), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 marked EOL; latest listed linux-next next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Kernel.org explains RC versus stable/longterm lifecycle at https://www.kernel.org/releases.html.

GitHub Linus mainline history still shows Dec 7 as newest visible commit date; no post-12:17 mainline commit was verified in this pass. Latest observed commits remain 36727e3 (myri10ge arm64 initialization/build fix), 13781ef (QCA6174-specific ath10k restart disconnect quirk) and 266bb18 (remove redundant userfaultfd waken state). These are merged mainline and already recorded in the previous checkpoint, not new deltas. https://github.com/torvalds/linux/commits

### Brief upstream briefing
1. **Released:** 7.3.8 stable and LTS 6.18.67/6.12.121/6.6.164/6.1.194; mainline 7.4-rc6 remains a pre-release.
2. **EOL:** kernel.org marks 5.15.227 and 5.10.276 EOL.
3. **linux-next:** next-20261207 is latest listed integration snapshot; not a release.
4. **Merged mainline context:** Dec 7 commits 36727e3, 13781ef and 266bb18 remain the newest visible mainline commits; no new delta since last checkpoint.
5. **Crypto subsystem:** no new crypto/testmgr-specific merge or fresh maintainer pull was independently verified in this pass. No proposed patch is promoted to shipped functionality.
6. **Source observation:** pinned v7.4-rc6 crypto/testmgr.c has CONFIG_CRYPTO_SELFTESTS gating alg_test(), CONFIG_CRYPTO_SELFTESTS_FULL slow/fuzz coverage, configurable fuzz_iterations, poisoned output buffers, SG-layout variants and checks for SG metadata mutation. This is code archaeology, not a new merge.

### Evidence-backed engineering observations
- Test configuration is part of the result: without CONFIG_CRYPTO_SELFTESTS, alg_test() is a no-op in the pinned source.
- KATs, SG-layout/poison checks and randomized fuzzing cover different failure classes; no one class proves correctness.
- Provider identity must be observed explicitly; /proc/crypto inventory and algorithm name alone do not prove a given request used hardware.
- Compliance certification and side-channel resistance are separate claims from testmgr success.
These are testing-design observations from the pinned implementation and engineering interpretation, not broad new subsystem trends.

### Source archaeology and validation limits
Lesson 69 pins crypto/testmgr.c, crypto/algapi.c, Crypto API docs and KUnit/testing docs to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Observed testmgr details include no-op alg_test() without CONFIG_CRYPTO_SELFTESTS, full-test controls and fuzz_iterations, SG configurations (in-place/out-of-place, split/page-crossing/unaligned), poison checks and SG metadata integrity checks. No local upstream clone/git blame, kernel build, testmgr invocation, AF_ALG known-answer test, fuzz run, KUnit, kselftest, KASAN/KCSAN, benchmark or hardware validation was executed.

### Driver/SoC implications
For crypto/DSP/PCIe engines, regression must include fragmented DMA, alignment, queue saturation, async completion, timeout/late IRQ, reset, PM and remove. A software KAT cannot validate descriptor ownership or bus-master quiescence. Keep telemetry secret-safe: provider, sizes, sequence, queue depth and status are useful; keys/plaintext are not.

### Next lesson
Lesson 70 — Crypto accelerator performance, side-channel analysis, hardware fault handling and production qualification.

## Checkpoint — 2026-12-08 14:16 IST — Lesson 70

### Repository comparison
Inspected live main before authoring: Lesson 69 latest; interview bank through Question 816; previous checkpoint 13:18 IST. Read UPSTREAM-TREND-WATCH, Lesson 69, interview bank, PROGRESS, CURRICULUM, DRIVER-ENGINEERING-TRACK and both README files. Added Lesson 70 on accelerator performance, side-channel threat modeling, DMA/IRQ/timeout/reset/firmware fault handling, exactly-once completion, quiescence and production qualification. Added Questions 817–826. Six learning paths and driver lifecycle/capstone retained.

### Release and tree status — checked 2026-12-08
Kernel.org lists mainline 7.4-rc6 (Dec 6), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194; 5.15.227 and 5.10.276 are marked EOL; latest listed linux-next is next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Release lifecycle: https://www.kernel.org/releases.html. RC is a pre-release; linux-next is an integration tree, not released functionality.

Linus mainline history still shows Dec 7 commits 36727e3 (myri10ge arm64 build fix), 13781ef (QCA6174 hw3.2 restart-disconnect quirk) and 266bb18 (remove unused userfaultfd waken flag); v7.4-rc6 tag is 292ac9b. No later mainline merge was verified relative to the 13:18 checkpoint. Sources: https://github.com/torvalds/linux/commits and https://linux.googlesource.com/linux/kernel/git/torvalds/linux/.

### Brief upstream briefing
1. Released: 7.3.8 stable and LTS 6.18.67/6.12.121/6.6.164/6.1.194; 7.4-rc6 remains mainline pre-release.
2. EOL: 5.15.227 and 5.10.276 are marked EOL by kernel.org.
3. linux-next: next-20261207 remains the latest listed integration snapshot.
4. Merged mainline, already present at prior checkpoint: 36727e3 initializes the complete myri10ge dummy DMA/MMIO transfer image, avoiding an uninitialized wide-copy read; 13781ef applies a device-specific QCA6174 hw3.2 firmware-restart disconnect quirk; 266bb18 removes state made redundant by the revised userfaultfd retry path. Do not report these as new deltas.
5. Crypto-specific: no new crypto accelerator/performance merge or fresh maintainer pull was independently verified in this pass. The QCE runtime-PM v15 posting remains proposed/review, not confirmed merged: https://lkml.rescloud.iu.edu/2612.0/17768.html.

### Evidence-backed engineering observations
- End-to-end accelerator performance must include PM, DMA mapping, queue, IRQ and completion overhead; provider priority is not a benchmark.
- A timeout is not proof of DMA quiescence. Teardown must synchronize device ownership, IRQ/work/callback lifetime and PM references.
- Constant-time implementation is not a complete system side-channel proof; queue timing, shared resources, power and observability are separate threat surfaces.
These are engineering interpretations supported by the Crypto API/DMA/PM architecture, not claims of a new broad upstream trend.

### Source archaeology and validation limits
Lesson 70 pins Crypto API, crypto_engine, DMA, runtime-PM and PCI error-recovery references to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. The C11 exactly-once sample is a userspace state model, not a kernel or DMA proof. No local upstream clone/git blame, kernel build, accelerator benchmark, side-channel experiment, DMA/IRQ/PM fault injection, KUnit, kselftest, sanitizer, energy measurement or physical hardware qualification was executed. Labs are instructions only.

### Driver/SoC implications
For crypto, DSP and PCIe accelerators, keep DMA mappings, PM/interconnect votes and callback state alive until completion or proven quiescence. Use generation-tagged completions across reset. On firmware crash, invalidate stale handles and reject old-generation completions. Do not log keys/plaintext. Qualify page-crossing SG, queue saturation, suspend, reset, hot-unplug and recovery.

### Next lesson
Lesson 71 — Hardware accelerator power, thermal and interconnect co-design: runtime PM, OPP/devfreq, ICC bandwidth votes, autosuspend latency, QoS, thermal throttling, queue-aware power policy and recovery validation.


## Checkpoint — 2026-12-08 15:12 IST — Lesson 71

### Repository comparison
Inspected live `main` before authoring: Lesson 70 latest; interview bank through Question 826; prior checkpoint 14:16 IST. Read UPSTREAM-TREND-WATCH, Lesson 70, PROGRESS, CURRICULUM, DRIVER-ENGINEERING-TRACK and both README files. Added Lesson 71 on runtime PM, OPP/devfreq, clocks, regulators, interconnect votes, thermal constraints, SCMI and queue-aware performance. Added Questions 827–836. Six learning paths and driver lifecycle/capstone retained.

### Release and integration status
Kernel.org on 2026-12-08 lists mainline 7.4-rc6 (Dec 6), stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194, 5.15.227 and 5.10.276 marked EOL, and linux-next next-20261207. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. RC is a pre-release; linux-next is an integration snapshot, not released functionality.

GitHub mainline history retrieved in this run still shows Dec 7 individual commits 36727e3 (myri10ge arm64 initialization/build fix), 13781ef (QCA6174 hw3.2 restart-disconnect quirk) and 266bb18 (remove redundant userfaultfd waken flag). Dec 6 merge commits visible include trace 530b129, x86 55b5356, sched bb8d40b, perf 7ec0451, locking 0086c6d, VFS 96a5c14, FireWire d14d00a, BPF f675d60 and I2C 9d6d8bd. These commits predate the 14:16 checkpoint and are reconciliation/context, not post-checkpoint deltas. No new Dec 8 Linus merge was confirmed in the retrieved commit history.

### Brief upstream briefing
1. **Proposed/review — devfreq suspended-device target serialization (v7, Dec 5):** https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14508.html. The patch describes PM QoS, sysfs, cooling, OPP notifiers and governors reaching ->target() while hardware may be powered off. It proposes locking suspend state, deferring eligible updates and applying them on resume with passive-governor exceptions. Includes failure semantics and an RK3588 example. Not treated as merged v7.4-rc6 behavior.
2. **Proposed/review — shared sync_state helper for clocks/ICC/genpd (v4, Dec 6–7):** https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/16802.html. One device can provide multiple resource frameworks but driver core exposes one sync_state callback slot. Series proposes a shared callback fan-out after consumers probe. Not baseline API.
3. **Proposed/review — SCMI clock discovery on demand (RFC):** https://lkml.rescloud.iu.edu/2612.0/04231.html. Reports synchronous discovery of 432 clocks where four are DT-referenced, with about 129 ms SCMI traffic in the cited platform example. Lazy/DT-only discovery could reduce boot critical path but sacrifices full clk_summary visibility and some dynamic DT/notifier behavior. Author notes lookup errno and notifier refcount issues requiring correction. Not merged.
4. **Proposed/review — Realtek RTD1625 clock/reset v17:** https://lists.openwall.net/linux-kernel/2026/11/24/257. Shared clock/reset register space is split using auxiliary devices. PLL wait up to 500 us moves from atomic enable to sleepable prepare with regmap_read_poll_timeout; prepare_lock serializes relevant operations. Review activity remains distinct from released support.
5. **Merged mainline, pre-existing at previous checkpoint:** Dec 6 trace/x86/sched/perf/locking/VFS/FireWire/BPF/I2C merges listed above; Dec 7 individual commits 36727e3, 13781ef and 266bb18. Do not call them new changes after 14:16.
6. **Released/stable:** 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194 published Dec 6; 7.4-rc6 remains pre-release. 5.15.227/5.10.276 EOL.

### Evidence-backed trend observations
- **Resource-provider synchronization is an active integration problem (medium confidence):** shared sync_state v4 spans clock, ICC and genpd; SCMI RFC separately highlights firmware-backed provider discovery and fw_devlink boot dependencies. Related concerns, distinct proposals; no merged generic solution inferred.
- **Power-state races recur across policy entry points (medium confidence):** devfreq v7 proposal explicitly lists PM QoS, sysfs, cooling, OPP notifier and governors. All can outlive hardware register accessibility; target callbacks need a synchronized suspended-state contract.
- **Execution-context correctness in clock drivers (strong evidence for cited review):** RTD1625 series moved a potentially 500-us wait to sleepable prepare context. Do not generalize its specific timing to other PLLs.
- **Firmware protocol latency can dominate boot (platform-specific emerging evidence):** SCMI RFC quantifies a 432-clock example and the cost of serial protocol discovery. One RFC is not a broad adoption trend.
- **AI-assisted kernel engineering:** no new evidence in this checkpoint changes the previous assessment.

### Source archaeology and validation limits
Lesson 71 pins framework references to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364 and links dated maintainer discussions for proposed work. Observed maintainer rationale is distinguished from engineering interpretation. No local upstream clone/git blame, kernel build, devfreq operation, thermal stress, SCMI measurement, KUnit, kselftest, sanitizer, benchmark or hardware experiment was executed.

### Driver/SoC implications
For DSP/audio, GPU, crypto and camera devices, define the ownership boundary for runtime-PM refs, clocks, voltage and interconnect votes across asynchronous work. Treat thermal caps and policy updates as concurrent sources. Verify firmware command accepted/processed/DMA-complete semantics before dropping resources. Never access registers after suspend or release votes while hardware can still issue memory traffic.

### Next lesson
Lesson 72 — Runtime PM and system sleep deep dive: PM core ordering, device links, wakeup sources, autosuspend, genpd, suspend-to-idle/deep, async suspend, noirq phases, firmware handoff and resume failure recovery.


## Checkpoint — 2026-12-08 16:11 IST — Lesson 72

### Repository comparison
Inspected live `main` before authoring. Lesson 71 is latest; the interview bank ends at Question 836; the previous checkpoint is 15:12 IST. Read the prior checkpoint, current progress, curriculum, driver track, bank and README files. Added Lesson 72 on runtime PM/system sleep coordination, device links, wakeup sources, genpd, noirq phases, asynchronous DMA/firmware ownership and resume recovery. Added Questions 837–846. Six learning paths and driver lifecycle/capstone retained.

### Release and integration status
Kernel.org on 2026-12-08 lists mainline **7.4-rc6** (Dec 6), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261207**. **5.15.227** and **5.10.276** are marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. v7.4-rc6 is a release candidate; linux-next is an integration tree, not a released kernel. See also the kernel.org documentation index: https://www.kernel.org/doc/html/.

### Mainline merge comparison
GitHub Linus history was checked against the prior checkpoint. HEAD remains v7.4-rc6, **292ac9b693fa0ccb541abb54c60a8507507ce364**. Latest dated individual commits remain Dec 7: [36727e3 myri10ge arm64 build/initialization fix](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c), [13781ef QCA6174 hw3.2 restart-disconnect quirk](https://github.com/torvalds/linux/commit/13781efe819fdb9a5f5b786f7711214566dde6f0), and [266bb18 userfaultfd redundant waken flag removal](https://github.com/torvalds/linux/commit/266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2). These were already present in the previous checkpoint; no new mainline merge delta was confirmed. Mainline history: https://github.com/torvalds/linux/commits.

### Brief upstream briefing
1. **Released:** stable 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194, published Dec 6. Mainline 7.4-rc6 remains pre-release.
2. **linux-next:** next-20261207 remains the latest kernel.org-listed snapshot; no next-20261208 tag was listed.
3. **Merged mainline context, not a new delta:** Dec 7 myri10ge, ath10k and userfaultfd commits listed above. Their specific behavior is documented in prior checkpoint; do not re-report as newly merged.
4. **PM source behavior:** v7.4-rc6 runtime-PM docs and PM core show four runtime meta-states, usage/dependency accounting, serialized callbacks, autosuspend and system-sleep coordination. A successful runtime suspend means the device will not process data or communicate with CPU/RAM until resume; it is stronger than a cosmetic low-power status.
5. **System-sleep ordering:** documentation describes prepare/suspend/suspend_late/suspend_noirq and corresponding resume phases. Prepare prevents new children from being registered; suspend ordering is bottom-up to keep suppliers/bridges available. See pinned source links in Lesson 72.
6. **No new PM-specific merge/review transition independently confirmed:** the prior devfreq suspended-target v7, shared clock/ICC/genpd sync_state v4, SCMI lazy clock discovery RFC and RTD1625 clock v17 remain proposed/review leads from the previous checkpoint. No status promotion is claimed.

### Evidence-backed observations
- **Runtime PM is a contract, not a frequency knob:** PM core's suspended state promises no device processing or CPU/RAM communication. This requires quiescing DMA and firmware activity before power removal.
- **Dependency ordering is necessary but not sufficient:** device links and genpd can order suppliers/consumers; device-specific DMA completion, firmware protocol and stale IRQ handling remain the driver's responsibility.
- **Wakeup is a separate hardware path:** an always-on wake detector may remain powered while the functional block is inaccessible. The IRQ handler must not read unpowered registers.
- **System resume policy is a correctness/energy trade-off:** restoring all devices is robust when firmware/physical state is uncertain; preserving runtime-suspended descendants is only valid on constrained kernel-controlled paths where hierarchy state is known.

These are source-grounded design observations and engineering interpretation, not claims of a new broad upstream trend. No new AI-assisted kernel engineering evidence was verified.

### Source archaeology and validation limits
Lesson 72 pins PM APIs, PM core, runtime PM, device links and genpd to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. References include Documentation/power/runtime_pm.rst, Documentation/driver-api/pm/devices.rst, drivers/base/power/runtime.c, drivers/base/power/main.c, drivers/base/core.c and drivers/base/power/domain.c. No local upstream clone/git blame or PM hardware experiment was available. Labs are instructions only; no kernel build, suspend/resume, wakeup, runtime-PM, firmware, PCIe, audio, KUnit, kselftest, sanitizer or hardware validation ran.

### Driver/SoC implications
For DSP/audio, PCIe, crypto, camera and GPU devices, hold PM/clock/regulator/interconnect references until the last hardware memory transaction is complete. Treat mailbox acknowledgement and DMA completion as distinct unless firmware contract proves otherwise. On crash/reset, invalidate old IPC generations and reject stale completions. Restore supplier power and IOMMU context before enabling consumer traffic. Keep wake IRQ handling independent of inaccessible functional registers.

### Next lesson
Lesson 73 — PM QoS, wakeup latency, suspend blockers, freezer, suspend-to-idle versus deep sleep, hibernation and platform firmware handoff.


## Checkpoint — 2026-12-08 17:10 IST — Lesson 73

### Repository comparison
Inspected live `main` before authoring: Lesson 72 is latest; interview bank ends at Question 846; prior checkpoint is 16:11 IST. Read this trend watch, Lesson 72, interview bank, progress, curriculum, driver lifecycle track and both README files. Added Lesson 73 on PM QoS, wakeup latency, freezer, suspend-to-idle, platform deep sleep, hibernation image/restore and SoC wake/recovery. Added Questions 847–856. Six learning paths and driver lifecycle/capstone retained.

### Release and integration status — 2026-12-08
Kernel.org currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261207**. **5.15.227** and **5.10.276** are marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. Kernel.org release policy distinguishes pre-release RC, stable and longterm branches: https://www.kernel.org/releases.html. The latest linux-next snapshot is an integration tree, not a release.

### Mainline merge comparison
Compared with the 16:11 checkpoint, GitHub's Linus master commit page still shows Dec 7 as the newest individual commit date. Latest individual commits remain:
- [36727e3 — myri10ge arm64 build/initialization fix](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c)
- [13781ef — QCA6174 hw3.2 firmware-restart disconnect quirk](https://github.com/torvalds/linux/commit/13781efe819fdb9a5f5b786f7711214566dde6f0)
- [266bb18 — remove redundant userfaultfd waken flag](https://github.com/torvalds/linux/commit/266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2)

The v7.4-rc6 tag is [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). No post-16:11 mainline merge was independently confirmed. Dec 6 trace, x86, scheduler, perf, locking, VFS, BPF, I2C and block merges were already in the previous baseline; they are not repeated as new deltas. Mainline history: https://github.com/torvalds/linux/commits.

### Brief upstream briefing
1. **Released stable:** 7.3.8 (2026-12-06).
2. **Released LTS:** 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
3. **Mainline pre-release:** 7.4-rc6 (2026-12-06); not a stable release.
4. **linux-next integration:** next-20261207 remains the latest kernel.org-listed snapshot; no next-20261208 tag was listed.
5. **EOL:** kernel.org marks 5.15.227 and 5.10.276 EOL.
6. **Merged mainline:** no new merge delta after the previous checkpoint was confirmed; Dec 7 myri10ge, ath10k and userfaultfd commits remain the newest visible individual commits.
7. **PM-specific review:** no new PM QoS/freezer/hibernation pull or status transition was independently confirmed in this pass. Earlier devfreq suspended-target v7, shared clock/ICC/genpd sync_state v4, SCMI lazy clock discovery RFC and RTD1625 clock v17 remain review leads, not assumed v7.4-rc6 APIs.

### Evidence-backed observations (trend interpretation, not new feature claims)
- **Latency policy and power-state choice are separate from wake capability.** The v7.4-rc6 PM QoS and wakeup frameworks have separate request/event ownership and consumers. A latency request can constrain state selection but does not create an always-on wake route.
- **Task quiescence is not hardware quiescence.** The freezer operates on tasks; DMA engines and remote processors need their own stop/acknowledgement/reset protocol. This repeats the resource-lifetime pattern already evidenced in the IOMMU, crypto accelerator and runtime-PM checkpoints.
- **Restore is a distinct reliability boundary.** Hibernation snapshot/image I/O and the restore kernel introduce compatibility, integrity, storage availability and fallback concerns beyond ordinary device resume.
- **No new AI-assisted kernel engineering evidence** was confirmed in this checkpoint.

### Source archaeology and validation limits
Lesson 73 pins PM QoS, wakeup, freezer, suspend, hibernation, snapshot and swap/image I/O sources to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. The lesson separates documented framework contracts from platform-specific state behavior and engineering interpretation. No local upstream clone/git blame or target firmware source was available; no proprietary platform sleep behavior inferred. Labs are read-only instructions or disposable-VM plans. No kernel build, PM QoS mutation, suspend/resume, hibernation, QEMU, wake IRQ, KUnit, kselftest, sanitizer or physical hardware validation ran.

### Driver/SoC implications
For audio/DSP/PCIe/crypto, task freezing does not stop DMA or firmware. Close admission, drain/abort requests, prove bus-master quiescence, synchronize IRQ/work, preserve wake path and keep PM/QoS references balanced. On resume restore suppliers before consumers and validate firmware generation before publishing interfaces.

### Next lesson
Lesson 74 — Linux Device Power Policy and Wakeup Debugging in Practice: PM QoS internals, cpuidle governor decisions, wakeup-source tracing, suspend statistics, PM test modes, ACPI/PSCI/SCMI state selection and reproducible latency/energy experiments.


## Checkpoint — 2026-12-08 18:15 IST — Lesson 74

### Repository comparison
Inspected live `main` before authoring: Lesson 73 latest; interview bank through Question 856; previous checkpoint 17:10 IST. Read trend watch, Lesson 73, interview bank, progress, curriculum, driver track and README files. Lesson 74 focuses on practical power-policy diagnosis: PM QoS ownership, cpuidle governor/driver separation, wakeup-source correlation, tracefs, PM test stages, immediate wake and residency analysis. Added Questions 857–866. Six learning paths and driver lifecycle/capstone preserved.

### Release and integration status
Kernel.org lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, linux-next **next-20261207**; 5.15.227 and 5.10.276 are EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. RC is pre-release; linux-next is integration testing, not a release.

### Mainline comparison and briefing
Compared the previous checkpoint with Linus' visible commit history. No newer mainline merge after the prior checkpoint was verified. The v7.4-rc6 baseline already includes:
1. [Trace fixes merge 530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d): fixes include ring-buffer reader locking with IRQ state, panic-path deadlock avoidance, RCU-safe filter freeing and trace instance/file lifetime races. This matters because PM diagnosis depends on trustworthy tracing; validate trace-buffer behavior and avoid treating trace instrumentation as timing-neutral.
2. [Scheduler urgent merge bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a): fixes race between set_cpus_allowed_ptr() and CPU hotplug, with fallback-CPU selection/locking restructuring. CPU hotplug and per-CPU idle policy/debug tooling must be tested together; backports need scheduler-context review.
3. [x86 urgent merge 55b5356](https://github.com/torvalds/linux/commit/55b53566aca7ffffa2b0447ffc02e6b1dabca634): SEV #VC handler handles DR7 accesses after GHCB teardown. Relevant to VM/firmware transition robustness, not a generic PM API change.
4. [VFS fixes merge 96a5c14](https://github.com/torvalds/linux/commit/96a5c140c94b2ffddc7396ad04190161c6caa87a): fixes include kernfs active-reference recheck, chroot namespace checks, direct-I/O polling and filesystem lifetime. Indirect relevance: debugfs/sysfs and PM diagnostic interfaces rely on correct object lifetime.
5. [FireWire fixes merge d14d00a](https://github.com/torvalds/linux/commit/d14d00a5fea1ee2540be6a2238314b7ba1e41f86): use-after-free error path and allocation retry fixes. Illustrates error-unwind correctness in bus/device teardown.

These are **merged mainline in the v7.4-rc6 baseline**, not post-checkpoint deltas. The three Dec 7 individual commits (myri10ge 36727e3, ath10k 13781ef, userfaultfd 266bb18) are older and already checkpointed. Exact commit links above permit source/diff inspection.

### Review and integration leads
The shared clock/interconnect/genpd `sync_state` v4 series remains review material: [linux-pm archive](https://lore-kernel.gnuweeb.org/linux-pm/?t=20261207015115). Do not assume it is released. The earlier devfreq suspend-target v7, SCMI lazy clock discovery RFC and RTD1625 clock v17 remain proposed/review leads. Kernel.org's next-20261207 remains the latest listed linux-next snapshot; no later tag independently verified.

### Evidence-backed engineering observations
- Trace infrastructure lifetime/locking fixes matter to PM diagnosis: a tracing UAF/deadlock can corrupt the evidence used to explain a power transition. This is an integration observation, not a new tracing feature.
- CPU hotplug and per-CPU idle-state observations share lifecycle boundaries; sample/aggregate per-CPU data with online-state awareness.
- Policy rejection, failed entry and immediate wake are distinct failure classes; only a correlated timeline distinguishes them.
- No repeated evidence sufficient to claim a new AI-assisted kernel engineering trend was identified.

### Source archaeology and validation limits
Lesson 74 pins PM QoS, CPUIdle governor/core, wakeup and trace interfaces to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Merge messages for the selected upstream changes document the races/lifetime motivations summarized above. No local upstream clone/git blame or target firmware source was available. Labs are read-only or disposable-VM instructions; no kernel build, QoS mutation, suspend/resume, wake IRQ, cpuidle benchmark, KUnit, kselftest, sanitizer or physical hardware validation ran.

### Driver/SoC implications
For DSP/audio/PCIe, correlate IRQ/wakeup-source events with PM callbacks and CPUIdle residency; keep wake routing in an always-on domain where required. Do not use global QoS removal as a workaround. Close admission, drain work, prove DMA/firmware quiescence, synchronize IRQ/work and release PM/ICC references only after completion.

### Next lesson
Lesson 75 — CPUIdle, cpuidle governors, PSCI/ACPI idle states, hierarchical idle, tick broadcast, timer wakeups and package/core residency validation.
## Checkpoint — 2026-12-08 19:18 IST — Lesson 75

### Repository comparison
Inspected live `main` before authoring: Lesson 74 latest, interview bank through Question 866, previous upstream checkpoint 18:15 IST. Read trend watch, Lesson 74, bank, README, curriculum, progress and driver track. Added Lesson 75 on CPUIdle governor/core/driver separation, PSCI/ACPI/DT state descriptions, target residency/exit latency, timer broadcast, coupled/hierarchical idle, CPU hotplug, IRQ topology and SoC validation. Added Questions 867–876. Six learning paths and driver lifecycle/capstone remain preserved.

### Release and integration status
Kernel.org at 2026-12-08: mainline **7.4-rc6** (Dec 6), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (Dec 6), linux-next **next-20261207** (Dec 7); 5.15.227 and 5.10.276 marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. v7.4-rc6 is pre-release; linux-next is integration testing.

### Upstream briefing
1. No newer Linus mainline commit after the 18:15 checkpoint was verified. GitHub's visible history still shows Dec 7 individual commits and Dec 6 v7.4-rc6 merges: https://github.com/torvalds/linux/commits.
2. Relevant merged baseline changes remain trace-v7.4-rc5 (530b129), sched-urgent (bb8d40b), x86-urgent (55b5356), VFS fixes (96a5c14), FireWire fixes (d14d00a), plus BPF fixes (f675d60) visible in the v7.4-rc6 history. They predate this checkpoint and are not new deltas.
3. No new CPUIdle/PSCI/ACPI idle-specific mainline merge or newly confirmed subsystem pull request was established in this run.
4. linux-next latest listed remains next-20261207; no later snapshot independently verified.
5. No new review item was promoted to a confirmed release. Earlier PM/devfreq/sync_state/SCMI proposals remain proposals unless merged evidence appears.

### Evidence-backed observations
- The mainline history includes multiple cross-subsystem correctness merges (tracing, scheduler/hotplug, BPF, VFS, bus fixes); this reinforces lifetime/concurrency review but is not evidence of a single new CPUIdle trend.
- CPUIdle selection, driver entry and physical package residency are separate observability layers; this is a framework interpretation grounded in the pinned core/driver interfaces, not a claim about a particular SoC.
- No repeated maintainer evidence sufficient to assert a new AI-assisted kernel engineering trend was found.

### Source archaeology and validation limits
Lesson 75 pins CPUIdle documentation, core, governor, PSCI driver, ACPI processor idle, DT binding and tick-broadcast source to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Exact links are included. Public merge history was checked; no local upstream clone/git blame or target firmware sources were available. Labs are read-only instructions. No kernel build, counter experiment, CPU hotplug stress, firmware call, KUnit, kselftest, energy measurement or physical hardware validation ran.

### Driver/SoC implications
Audio/DSP/PCIe drivers must not assume a CPU idle state implies device-domain retention or package sleep. Correlate IRQ/timer routing, runtime PM, firmware state, DMA ownership and shared cluster dependencies. Keep always-on wake routing independent of functional MMIO; measure package energy separately from CPUIdle counters.

### Next lesson
Lesson 76 — CPU hotplug, scheduler idle balance, tick/nohz, IRQ affinity and isolation: how topology, housekeeping, timer placement and workload placement interact with idle residency and latency.



## Checkpoint — 2026-12-08 20:18 IST — Lesson 76

### Repository comparison
Inspected live `main` before authoring: Lesson 75 latest; interview bank through Question 876; previous upstream checkpoint 19:18 IST. Read UPSTREAM-TREND-WATCH.md, Lesson 75, interview bank, PROGRESS.md, CURRICULUM.md, DRIVER-ENGINEERING-TRACK.md and README files. Added [Lesson 76](lessons/00-foundations/lesson-76-cpu-hotplug-nohz-irq-affinity-housekeeping-rcu-isolation.md) on CPU hotplug, scheduler/IRQ affinity, NOHZ, housekeeping, RCU callbacks, per-CPU lifetime and isolation trade-offs. Added Questions 877–886. Six learning paths and driver lifecycle/capstone preserved.

### Release and integration status — 2026-12-08
Kernel.org lists mainline **7.4-rc6** (Dec 6), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261207**. 5.15.227 and 5.10.276 are marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. RC is pre-release; linux-next is integration testing, not released functionality.

### Upstream briefing
1. **Merged mainline, already present in v7.4-rc6:** [scheduler/CPU-hotplug merge bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a). Ingo Molnar's pull message identifies a race between `set_cpus_allowed_ptr()` and CPU hotplug. The commit context explains IRQ affinity changes waking interrupt threads which subsequently update task affinity while CPUHP can change valid CPUs. New locking/fallback restructuring addresses this. Hardware/driver impact: IRQ thread placement and CPUHP migration must be tested together; backports need scheduler-context review and stress testing.
2. **Merged mainline, prior checkpoint baseline:** [tracing fixes 530b129](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d) improve ring-buffer locking/lifetime and panic/RCU paths. Relevant because isolation diagnosis relies on tracing; instrumentation itself must be treated as a concurrent subsystem.
3. **Merged mainline, prior checkpoint baseline:** [scheduler urgent merge bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a) is the directly relevant CPUHP/affinity change. It was already recorded at 18:15/19:18; this checkpoint deepens its call-path impact, not a newly merged commit.
4. **linux-next:** latest kernel.org listed snapshot remains next-20261207. No later snapshot independently verified.
5. **Proposed/review:** earlier devfreq suspend-target, shared provider sync_state, SCMI lazy clock discovery and RTD1625 clock series remain leads only; none is promoted to released functionality here.
6. No new CPU isolation/NOHZ-specific mainline merge or fresh AI-assisted kernel engineering trend was confirmed after the prior checkpoint.

### Evidence-backed observations
- Scheduler task-affinity and IRQ delivery affinity are distinct mechanisms but interact through threaded IRQs; the bb8d40b merge supplies concrete evidence of their CPUHP race.
- NOHZ_FULL and CPU isolation shift duties rather than erase them; housekeeping/RCU/timer requirements remain. This is an architectural interpretation grounded in the pinned docs and implementation.
- Explicit IRQ pinning can improve locality but adds hotplug migration obligations; managed/unbound placement reduces some lifecycle burden but may add latency and cache movement. This is a trade-off, not a universal trend claim.
- No repeated evidence sufficient to claim a new AI-assisted kernel engineering trend was found.

### Source archaeology and validation limits
Lesson 76 pins CPUHP, scheduler, IRQ affinity, NOHZ, RCU and CPU isolation sources to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. The scheduler merge message for bb8d40b is used as documented rationale. No local upstream clone/git blame or target firmware source was available. Labs are instructions; no kernel build, hotplug, tracing, KUnit, kselftest, sanitizer or physical hardware validation ran.

### Driver/SoC implications
For audio/SoundWire/DMIC, PCIe/NVMe, DSP and DMA: map IRQ, threaded handler, NAPI/workqueue, queue and completion CPU placement; migrate before CPU offline; synchronize readers/work before freeing per-CPU state. CPU placement never changes DMA ownership. Validate audio period jitter, PCIe completion tail latency, RCU progress, housekeeping saturation, energy and recovery across repeated CPUHP transitions.

### Next lesson
Lesson 77 — Scheduler internals, EAS/NUMA topology, load balancing, sched domains and capacity-aware placement: connect task wakeup and migration to IRQ locality, heterogeneous cores, CPU frequency, cache/NUMA costs and power.


## Checkpoint — 2026-12-08 21:19 IST — Lesson 77

### Repository comparison
Inspected live `main` before authoring: Lesson 76 latest, interview bank through Question 886, previous upstream checkpoint 20:18 IST. Read UPSTREAM-TREND-WATCH.md, Lesson 76, interview bank, PROGRESS.md, CURRICULUM.md, DRIVER-ENGINEERING-TRACK.md and both README files. Added Lesson 77 on scheduler internals, EEVDF, EAS, asymmetric CPU capacity, NUMA locality, wakeup/migration, SoC IRQ/DMA/audio interactions and measurement methodology. Added Questions 887–896. Six learning paths and driver lifecycle/capstone retained.

### Release and integration status
Kernel.org checked 2026-12-08: mainline **7.4-rc6** (Dec 6), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (Dec 6), linux-next **next-20261207** (Dec 7); 5.15.227 and 5.10.276 marked EOL. Sources: https://www.kernel.org/ and https://cdn.kernel.org/. v7.4-rc6 is pre-release; linux-next is integration testing, not released functionality.

### Upstream briefing — reconciled mainline history
The GitHub mainline commit search returned the same visible latest history as the prior checkpoint; no commit newer than the prior checked Dec 7 head was established. The following Dec 6–7 merged items were newly reconciled into this checkpoint's evidence inventory; they are already merged in the current mainline/v7.4-rc6 history, not newly merged since 20:18 IST:

1. **Merged mainline — perf urgent, 7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd:** [merge and diff](https://github.com/torvalds/linux/commit/7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd). The pull fixes a css reference leak when perf cgroup storage allocation fails and checks `perf_allow_kernel()` in PERF_EVENT_IOC_SET_FILTER. Old failure path returned without dropping css; new path balances the reference. Security behavior now checks kernel profiling permission before tracepoint filter mutation. Driver impact: perf-based scheduler/IRQ profiling labs must account for permissions and resource failure; backport review must preserve lock/refcount paths. Validate allocation-failure unwind and permission-denied behavior.
2. **Merged mainline — futex PI requeue, 0086c6d89f196036895781359a9e067f37fcb9c7:** [merge and diff](https://github.com/torvalds/linux/commit/0086c6d89f196036895781359a9e067f37fcb9c7). The old warning/check dereferenced or compared a lock pointer even after the waiter had already been unqueued and a private hash resize could have freed the old bucket. The check now occurs only while the waiter remains queued. This is a lifetime/ordering lesson for wait paths; validate signal/timeout/requeue races and hash resize under stress.
3. **Merged mainline — parisc fixes, 3056a4a23e22dba4a8522e14e0ad649a620cd7d0:** [merge and diff](https://github.com/torvalds/linux/commit/3056a4a23e22dba4a8522e14e0ad649a620cd7d0). Includes single-evaluation `__get_user()` pointer handling, page-aligned BSS, interrupt/RCU and CPU teardown fixes. Motivation includes side effects from evaluating a pointer expression twice and a potential boot layout issue. Architecture impact: generic assumptions about macros, early mappings and IRQ/RCU entry must be checked on non-x86 architectures. Validate parisc build/boot and uaccess side-effect tests; do not generalize an architecture-specific patch as an API change.
4. **Merged mainline — BPF fixes, f675d60c148fd68d967d27270c79c75ad665d9c1:** [merge and diff](https://github.com/torvalds/linux/commit/f675d60c148fd68d967d27270c79c75ad665d9c1). Pull rationale includes module-load races for raw tracepoint/kprobe_multi links, inode-storage RCU teardown, BPF token inode reopening, skb header/checksum correctness and bounded/validated build-id reads. Old lifetime and packet metadata assumptions are tightened. Driver impact: BPF observability and networking paths must respect module/inode lifetime and skb metadata after decapsulation. Validate module-load/unload races, RCU grace periods, packet offload and malformed ELF inputs.
5. **Merged mainline — AI-assisted BPF regression fixes, 3f3cec96f838bb02b3b831cfa9cbf112c2b23741 and b9402346df887f453f5d2f3993a8addfe5b6c0db:** [merge](https://github.com/torvalds/linux/commit/3f3cec96f838bb02b3b831cfa9cbf112c2b23741), [ESP offload fix](https://github.com/torvalds/linux/commit/b9402346df887f453f5d2f3993a8addfe5b6c0db). The merge message explicitly says AI-generated tests reproduced two skb decapsulation regressions on v7.4-rc5 and passed with fixes. One path mishandled an unset inner transport header with a wrapped offset; another cleared encapsulation state before ESP transmit still needed the ESP header. The fix keeps header semantics valid through `bpf_skb_adjust_room()` / `bpf_skb_net_shrink()` / XFRM transmit. This is concrete evidence of AI-assisted test generation in review/merge workflow, not evidence that generated patches can bypass human review. Backport risk is packet/offload behavior; validate GSO/non-GSO, ESP, decap and short-packet regressions.
6. **Merged mainline — scheduler/CPUHP race remains relevant, bb8d40b86d3f662f4ada53fcc36853d0f879821a:** [commit](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a). Previously documented; re-used here as scheduler lesson source archaeology. IRQ-thread affinity updates can race CPU hotplug while task affinity is changed. This is not a new commit in this checkpoint.

### Evidence-backed observations
- **Lifetime and unwind correctness (high confidence):** perf css refcount, futex waiter/hash lifetime, BPF inode storage RCU grace period and module-load link checks recur across independent fixes. This is a cross-subsystem correctness pattern, not a newly introduced framework.
- **AI-assisted validation (medium confidence, emerging practice):** BPF merge explicitly attributes reproducing tests to AI-generated tests; earlier USB merge discussion and ext4 KUnit rationale were recorded in prior checkpoint. Repeated evidence supports an emerging test-generation workflow, not autonomous patch acceptance.
- **Scheduler and placement remain topology/lifetime problems (medium confidence):** CPUHP/IRQ-thread affinity race plus CPUIdle/NOHZ work in Lessons 75–76 support measuring placement and migration across IRQ, runqueue, memory and power domains. No new EAS/NUMA-specific merge was established.
- **Architecture portability remains a recurring review requirement (medium confidence):** parisc uaccess/BSS/IRQ fixes show why x86-only validation is insufficient. This is a general engineering interpretation backed by the merged architecture fix, not a claim of a new architecture trend.

### Lesson source archaeology and validation limits
Lesson 77 pins scheduler core, fair scheduler, scheduler topology, scheduler docs, energy model docs and NUMA policy docs to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Public merge commit messages/diffs were inspected for the selected mainline changes. No local upstream clone/git blame, target SoC energy model, firmware sources or platform telemetry were available. Labs are instructions only. No kernel build, perf recording, affinity mutation, NUMA migration, KUnit, kselftest, sanitizer, audio/PCIe/DSP hardware test or energy measurement ran.

### Driver/SoC implications
Audio/SoundWire/DMIC completion, PCIe MSI-X/blk-mq queues, DSP mailbox workers and DMA completion consumers must be evaluated as end-to-end pipelines. Coordinate IRQ placement, task wakeup, cache/NUMA locality, CPU capacity/frequency/thermal pressure and NoC contention. Scheduler migration never changes DMA ownership or IOMMU mapping lifetime. Do not pin kernel workers to CPUs without a CPUHP, cpuset, isolation and teardown plan.

### Next lesson
Lesson 78 — Scheduler tracing and performance diagnosis: perf sched, ftrace scheduler events, PSI, runqueue latency, schedstat, perf counters, BPF observability and reproducible regression analysis.


## Checkpoint 2026-12-08 — 22:11 IST (Lesson 78)

### Repository comparison
- Inspected live `main` before authoring: Lesson 77 exists; Lesson 78 did not exist. Interview bank is continuously numbered through Question 896. Prior checkpoint: 2026-12-08 21:19 IST. Current repository head before this lesson: `9415bf37d93364cc0d4e96c3f749ba9b8ebf8a95`.
- Added Lesson 78: scheduler tracing and performance diagnosis. It is pinned to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.
- Added Questions 897–906.

### Release/tree status checked
- kernel.org: mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. The index also lists 5.15.227 and 5.10.276 as end-of-life branches.
- Latest indexed linux-next snapshot: **next-20261207**. No newer snapshot was established at check time.
- Linus mainline history: latest visible commit set remains Dec 7; no additional merge after the previous 21:19 checkpoint was verified. Do not interpret an unchanged tree as a new upstream delta.

### Mainline briefing (selected relevant existing changes; not new post-checkpoint deltas)
1. **Merged mainline — tracing fixes, 530b1298053f061019cf07dc73e77ddd1448e96d:** [merge and maintainer rationale](https://github.com/torvalds/linux/commit/530b1298053f061019cf07dc73e77ddd1448e96d). Steven Rostedt's merge description covers IRQ-safe ring-buffer reader locking, panic-time best-effort dump behavior, RCU-safe event-filter reclamation after a delayed-free allocation failure, trace event file lifetime, and event filter semantics. Old failure modes include a filter being freed without the needed RCU grace period when descriptor allocation failed, and reader-lock deadlock risk in interrupt/panic contexts. Driver impact: tracing used to debug IRQ/DMA/PM must not create a second deadlock or UAF. Validate with trace event enable/disable churn, IRQ-context polling and panic-path review; do not trigger panic tests on production systems.
2. **Merged mainline — scheduler/CPUHP affinity race, bb8d40b86d3f662f4ada53fcc36853d0f879821a:** [commit](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a). Already analyzed in Lesson 76: IRQ-thread affinity updates can race CPU hotplug while task affinity is changed. Relevant when correlating IRQ placement with wake-to-run.
3. **Merged mainline — perf cgroup reference/error-path fix, 7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd:** [merge](https://github.com/torvalds/linux/commit/7ec0451069a65a7cd6d9b2d1db2cbf3888064dfd). The error path drops the CSS reference when perf cgroup storage allocation fails; the merge also includes profiling permission validation. Instrumentation must balance references and respect access controls.
4. **Merged mainline — BPF lifetime and packet metadata fixes, f675d60c148fd68d967d27270c79c75ad665d9c1:** [merge](https://github.com/torvalds/linux/commit/f675d60c148fd68d967d27270c79c75ad665d9c1). Covers module/inode storage lifetime and packet metadata/checksum paths. Relevant to BPF-based observability and packet tracing.
5. **Merged mainline — AI-generated BPF regression tests, 3f3cec96f838bb02b3b831cfa9cbf112c2b23741:** [merge](https://github.com/torvalds/linux/commit/3f3cec96f838bb02b3b831cfa9cbf112c2b23741). The merge message explicitly credits AI-generated tests for reproducing skb decapsulation regressions. This is evidence of AI-assisted test generation, not autonomous patch acceptance.

### Trend observations
- **Instrumentation must be concurrency-safe (high confidence):** tracing merge fixes cover IRQ locking, panic behavior, RCU reclamation and event-file lifetime. These are concrete changes within one tracing pull; treat as correctness themes, not a multi-release trend claim.
- **Lifetime/error-unwind remains cross-subsystem (high confidence):** perf CSS references, BPF RCU/module lifetime and tracing filter reclamation show repeated independent examples.
- **AI-assisted regression reproduction is emerging (medium confidence):** the BPF merge message documents generated tests; normal review, test evidence and maintainer acceptance remain mandatory.
- **Device pipeline diagnosis requires correlation (engineering interpretation):** scheduler wake-to-run, IRQ delivery, DMA/firmware completion and userspace completion are distinct intervals; no single trace source proves the full chain.

### Proposed/review and linux-next
No new tracing/scheduler series was independently verified as merged after the prior checkpoint. No proposed patch is presented as released functionality. linux-next remains an integration/testing tree, not a release.

### Lesson 78 source archaeology and limitations
- Pinned source: `include/trace/events/sched.h`, `kernel/sched/core.c`, `kernel/sched/fair.c`, `kernel/trace/trace.c`, `kernel/trace/ring_buffer.c`, trace/ftrace docs and PSI docs at v7.4-rc6.
- Public merge message for 530b129 was inspected. GitHub repository contents and history were inspected, but no local upstream clone/git blame or target-specific firmware source was available.
- Labs are instructions only. No build, perf recording, tracefs mutation, BPF program, KUnit, kselftest, sanitizer, audio/PCIe/DSP test or benchmark was run.

### Driver/SoC implications
For audio/SoundWire/DMIC, correlate controller IRQ, DMA period, ALSA callback, DSP mailbox and userspace consumer. For PCIe/NVMe, correlate MSI-X, blk-mq tag/request, block completion and task wakeup. For DSP reset, include request generation IDs so stale completions cannot be joined to a new request. Count trace/BPF drops; incomplete tail samples can bias p99.

### Next lesson
Lesson 79 — PSI, perf counters and BPF-based latency aggregation: pressure attribution, CPU/memory/I/O stalls, histogram design, event loss, and reproducible performance regression analysis.


## Checkpoint 2026-12-08 — 23:14 IST (Lesson 79)

### Repository comparison
- Inspected live `main` before authoring: Lesson 78 latest; interview bank through Question 906; prior checkpoint 22:11 IST. Added Lesson 79 and Questions 907–916. Existing lessons were preserved.
- Lesson 79: PSI, perf counters and BPF-based latency aggregation. Source baseline Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.

### Release/tree status
- kernel.org at 23:14 IST: mainline **7.4-rc6**; stable **7.3.8**; longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. **5.15.227** and **5.10.276** are marked EOL.
- Latest linux-next snapshot listed: **next-20261207**. No newer Dec 8 snapshot was confirmed.
- Linus history now includes two commits after the 22:11 checkpoint: `266bb18` (userfaultfd unused `waken` flag removal) and `36727e3` (myri10ge arm64 build fix). These are merged mainline, not release claims about stable/LTS.

### Briefing (3 selected items)
1. **Merged mainline — userfaultfd cleanup, [266bb18](https://github.com/torvalds/linux/commit/266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2):** removes an unused wake-state flag from userfaultfd wait-queue handling. The relevant path is the userfaultfd fault wait/wake handling in `mm/userfaultfd.c`; inspect the exact diff before backporting because waitqueue ordering and task wakeup semantics are concurrency-sensitive. Impact is VM/userfaultfd consumers rather than PSI directly. Regression validation should stress concurrent fault, wake, unregister and release; no test was run here.
2. **Merged mainline — myri10ge arm64 build fix, [36727e3](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c):** fixes an architecture-specific build failure in a network driver. Hardware runtime behavior is not inferred from a build fix. Validate relevant arm64 config/build and driver compile coverage; no build was run here.
3. **No material new PSI/perf/BPF merge verified:** tracing, scheduler, perf and BPF merges already described in the 22:11 checkpoint remain historical baseline. Do not relabel them as new. Kernel.org still lists linux-next next-20261207.

### Evidence-backed observations
- **Lifetime/concurrency remains cross-subsystem:** userfaultfd wake/wait semantics and the earlier tracing/perf/BPF lifetime fixes demonstrate why observability and VM paths require explicit synchronization and ownership review. This is a recurring correctness theme, not a claim of a new unified trend.
- **Architecture build coverage matters:** the myri10ge arm64 fix is a concrete reminder that generic driver code may fail on a less-tested architecture; cross-builds belong in validation.
- **Measurement triangulation:** PSI, PMU counters and BPF histograms measure different layers. Combining them is an engineering method, not proof that any one metric identifies causality.

### Proposed/review, linux-next and AI-assisted engineering
- No new relevant PSI/perf/BPF proposal or subsystem review thread was independently confirmed in this checkpoint. No linux-next item is presented as merged/released.
- No new AI-assisted kernel engineering evidence was confirmed after the previous checkpoint.

### Lesson 79 validation status
- Labs are instructional only. No kernel build, PSI workload, perf run, BPF compilation/execution, KUnit, kselftest, sanitizer, benchmark or hardware test was performed.
- Public source references are pinned to v7.4-rc6. No local upstream clone/git blame was available; source archaeology is based on pinned source and public commit history. Do not claim target-specific firmware behavior.

### Next lesson
Lesson 80 — eBPF verifier, BTF, CO-RE and safe kernel observability: verifier state, program types, helper/kfunc contracts, attach mechanisms, map lifetime, ring-buffer backpressure and production deployment.


## Checkpoint 2026-12-09 — 00:16 IST (Lesson 80)

### Repository comparison
- Inspected live `main`: Lesson 79 latest; interview bank through Question 916; prior checkpoint 2026-12-08 23:14 IST; HEAD `53cf9a54c4ddb0bdbeb2e069f347b68ddded1434`.
- Added Lesson 80: eBPF verifier, BTF, CO-RE and safe kernel observability. Pinned source baseline v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Added Questions 917–926.

### Release and tree status
- kernel.org checked 2026-12-09 00:16 IST: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** are marked EOL (2026-12-01).
- Latest indexed linux-next: **next-20261207**. No newer snapshot was visible in the kernel.org index at check time.
- Queried Linus mainline commits since prior checkpoint (2026-12-08 17:44 UTC). One new merge was returned: `a881f0a88e12fc971c84ea699875540ecc3681e0`, EROFS fixes for 7.4-rc7. This is merged into mainline, not a claim that 7.4-rc7 has been released.

### Briefing
1. **Merged mainline — EROFS 7.4-rc7 fixes, [a881f0a](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0), 2026-12-08 17:59:55 UTC.** Gao Xiang's merge description lists out-of-bounds metadata access for certain block-backed `fsoffset=` values, preserving unspecified options on remount, and rejecting enabling `inode_share` on remount to avoid a NULL dereference. The diff validates alignment, adjusts metadata-read boundary calculation using the base offset, preserves existing options for reconfigure, and rejects the unsupported transition. Relevant path: fs_context parse/reconfigure -> EROFS superblock/metadata reads. Driver/storage impact: malformed image/mount metadata and remount state are trust boundaries; block-backed image parsing needs offset+length overflow/bounds tests. Backport only with matching fs_context/EROFS context and test the exact stable tree. Validate malformed offsets, remount option preservation, inode_share transition rejection and read error paths. No test run here.
2. **Proposed/review — BPF global-variable BTF completeness, [PATCH bpf-next 0/6, 2026-12-08 01:49 UTC](https://lore-kernel.gnuweeb.org/lkml/?t=20261208022826).** The series proposes including all global variables in vmlinux/module BTF; its patches touch libbpf VAR/DATASEC deduplication, read-only data-section overlap, resolve_btfids, kallsyms placement and a tristate Kbuild option. Potential impact: richer BTF visibility for global data and CO-RE/tooling, with build/link/BTF-size and symbol-layout compatibility implications. It is a proposal, not merged or released functionality. Review and validate BTF generation, dedup correctness, module/vmlinux consistency, endian handling and CO-RE consumers if it progresses.
3. **No new BPF verifier/CO-RE mainline merge verified in the queried interval.** The BPF global-variable BTF series is review-only. Do not present it as available on v7.4-rc6.

### Evidence-backed trend observations
- **BTF metadata scope is an active tooling topic (early signal, not yet a trend):** the six-patch bpf-next series proposes expanding global-variable coverage across vmlinux and modules. One series alone is not enough to claim a sustained trend.
- **Bounds validation and state-preserving reconfiguration recur in storage fixes (interpretation):** EROFS fixes address offset alignment/metadata bounds and preserving options across remount. This reinforces validating untrusted offsets and state transitions in parsers; it is not evidence of a new kernel-wide policy.
- **Verifier acceptance is not semantic portability (engineering guidance):** BTF/CO-RE can adapt supported layout relocations but cannot guarantee internal function, helper/kfunc or field-meaning stability. This follows from the documented verifier/BTF model, not a new feature claim.

### Lesson 80 source and validation limits
- Pinned sources: v7.4-rc6 `kernel/bpf/verifier.c`, `kernel/bpf/syscall.c`, `kernel/bpf/btf.c`, UAPI BTF/BPF headers and BPF selftests/docs. Source links are in Lesson 80.
- GitHub public commit metadata and diff for EROFS merge inspected; lore index confirms the BPF-next series subject/date. Full review-thread discussion and local upstream git blame were not inspected. No proprietary firmware or target SoC sources available.
- Labs are instructions only. No BPF compile/load, verifier run, attach/detach, BTF/CO-RE runtime test, kernel build, KUnit, kselftest, sanitizer, performance or hardware test was executed.

### Driver/SoC implications
BPF telemetry must remain optional and must not become a driver correctness dependency. For audio/DSP, correlate DMA period, IRQ, ALSA callback and firmware response using device and reset generation IDs. For PCIe/NVMe, correlate vector, queue, tag and request generation. Bound maps/ring buffers, count losses, avoid raw DMA addresses/pointers as durable identities, and test module unload/device remove/reset/CPU hotplug with the observer attached.

### Next lesson
Lesson 81 — BPF maps, ring buffers, links, pinning and production lifecycle: map ABI, per-CPU versus shared contention, link ownership, bpffs, upgrades, rollback, memory accounting and service supervision.


## Checkpoint 2026-12-09 — 01:13 IST (Lesson 81)

### Repository comparison
- Inspected live `main` before authoring: Lesson 80 latest; interview bank through Question 926; previous checkpoint 2026-12-09 00:16 IST; prior head `2585d4279d11411258e92f6eff8a0b469dc4b845`.
- Added [Lesson 81](lessons/00-foundations/lesson-81-bpf-maps-ringbuf-links-pinning-production-lifecycle.md), pinned to Linux v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Added Questions 927–936.
- Six learning paths and the dedicated driver lifecycle/capstone remain active.

### Release and tree status
- kernel.org checked 2026-12-09 01:13 IST: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** remain marked EOL (2026-12-01).
- Latest indexed linux-next snapshot remains **next-20261207** (2026-12-07); no newer snapshot confirmed on kernel.org.
- Linus mainline history checked against the previous checkpoint. No new relevant merge after the already recorded EROFS merge `a881f0a88e12fc971c84ea699875540ecc3681e0` was independently established in this interval. Do not count older BPF fixes or Dec 8 commits as fresh deltas.

### Briefing — no material new delta
1. **Released/stable:** kernel.org still lists stable 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194. Release channel semantics: [kernel.org release policy](https://www.kernel.org/releases.html).
2. **Mainline:** 7.4-rc6 remains the current pre-release baseline. Existing EROFS fixes `a881f0a` and BPF fixes from the preceding checkpoint remain part of historical baseline, not new merges for this checkpoint.
3. **linux-next:** next-20261207 remains the newest indexed snapshot. No new relevant BPF maps/ring-buffer/link lifecycle merge was verified.
4. **Proposed/review:** the BPF global-variable BTF series noted at 00:16 remains review-only in this checkpoint; it is not treated as merged or released. No new proposal with sufficiently verified technical detail was selected.

### Trend observations (evidence classification)
- **No new trend asserted.** Lesson 81 focuses on established map/link/pinning contracts, not a newly merged feature.
- **Engineering interpretation:** explicit ownership and idempotent cleanup are essential because kernel-object references can outlive a loader process. This is a lifecycle design conclusion, not a new upstream trend.
- **Engineering interpretation:** ring-buffer backpressure must be represented as observable data loss; a telemetry consumer must never become a dependency of DMA/IRQ completion.
- **No AI-assisted kernel engineering trend claimed:** no new repeated evidence or maintainer discussion was verified in this interval.

### Source and validation boundaries
- Lesson source links are pinned to v7.4-rc6 commit `292ac9b693fa0ccb541abb54c60a8507507ce364`, including BPF syscall, ringbuf, map implementation, UAPI, documentation and selftests.
- GitHub repository history and lesson/progress/interview/checkpoint files were inspected. No local upstream clone was available for git blame or local merge-graph archaeology. Public kernel.org and Linus history were checked; no full new lore review thread was confirmed.
- Labs are instructions only. No kernel/BPF build, map creation, ring-buffer run, link attach/detach, pin/unpin, stress, KUnit, kselftest, sanitizer, benchmark or physical hardware test was executed.
- Lesson 81 covers map choice, shared/per-CPU aggregation, ring/perf transport, FD/pin/link ownership, map schema versioning, upgrade/rollback, supervisor recovery and device-generation correlation for audio/DSP/PCIe.

### Next lesson
Lesson 82 — BPF production deployment, CO-RE compatibility testing, capability boundaries and observability service reliability: kernel/BTF matrix testing, signed artifacts and provenance, least-privilege loader/collector split, bpffs namespace design, health checks, audit and reproducible upgrade/rollback testing.

## Checkpoint 2026-12-09 — 02:13 IST (Lesson 82)

### Repository comparison
- Inspected live main before authoring: Lesson 81 latest; interview bank through Question 936; prior checkpoint 2026-12-09 01:13 IST. Added Lesson 82 and Questions 937–946. Existing lesson and six-path/driver-capstone material preserved.
- Lesson 82 source baseline remains Linux v7.4-rc6 commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364).

### Release and integration status checked
- [kernel.org](https://www.kernel.org/) currently indexes mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** are marked EOL (2026-12-01). See [release categories and policy](https://www.kernel.org/releases.html).
- The latest indexed linux-next snapshot is now **next-20261208** (2026-12-08), one day newer than the previous checkpoint's next-20261207. This is an integration snapshot only; it is not a release and no specific BPF change is inferred from the tag date.
- Linus mainline history was checked through the current visible Dec 9 history. The visible head/recent commits include [36727e33dc6a7655d52370afb22696a0b418d70c](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c) and [266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2](https://github.com/torvalds/linux/commit/266bb18a180c86e80a4f9fcccbb91cb3b15d1fa2); both were already noted in earlier checkpoints, so neither is counted as a new post-01:13 delta.

### Upstream briefing (3 items; no new BPF feature claimed)
1. **Released/stable:** kernel.org still lists stable 7.3.8 and LTS 6.18.67/6.12.121/6.6.164/6.1.194. This is release-channel status, not a new BPF API. The 5.15 and 5.10 longterm entries are explicitly EOL in the current index.
2. **Merged mainline — portability baseline, not a new delta:** [myri10ge arm64 build fix 36727e3](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c). Linus's commit message records an uninitialized tail in a 16-word I/O buffer diagnosed by an arm64 build; initializing the whole array and moving the first six fields into the initializer resolves the compiler warning. This is a build/initialization correctness fix, not evidence of changed runtime PCIe behavior. It was already recorded before this checkpoint. Driver lesson: initialize every word consumed by an I/O copy primitive and keep cross-architecture W=1/build coverage; validate on actual target configs before backporting.
3. **Merged mainline — BPF baseline, no new delta:** the Dec 6 BPF fixes merge [f675d60c148fd68d967d27270c79c75ad665d9c1](https://github.com/torvalds/linux/commit/f675d60c148fd68d967d27270c79c75ad665d9c1) and associated skb transport-header fixes were already visible at the prior checkpoint. No new BPF map, ring-buffer, link, CO-RE or deployment API merge was verified after 01:13 IST.

### Trend observations and confidence
- **No new trend asserted.** The only newly indexed tree fact is next-20261208. A newer linux-next date alone does not establish a feature trend.
- **Engineering interpretation:** production BPF compatibility is a capability graph (BTF + program type + attach target + helper/kfunc + config + policy), not a kernel-version comparison. This is the teaching synthesis of existing documented interfaces, not a newly merged feature.
- **Engineering interpretation:** a two-generation rollout must coordinate kernel links, map/event schema, collector readiness and reader drain; BPF link creation alone is not a transaction over the service.
- **AI-assisted kernel engineering:** no new repeated maintainer evidence was independently confirmed in this interval; no trend claim added.

### Proposed/review and source archaeology
- The BPF global-variable BTF series noted at the 00:16 checkpoint remains historical review context only; this run did not establish a new accepted merge or release status for it. It is not taught as released functionality.
- The public Linus commit diff for 36727e3 was inspected. No local upstream clone/git blame was available. No new full lore review thread or subsystem pull-request rationale was independently verified in this interval. No proprietary firmware or target SoC source was available.

### Lesson 82 validation boundaries
- Lesson 82 includes BTF/feature preflight, CO-RE compilation, skeleton generation, loader/collector separation, compatibility manifests, rollout/rollback and failure-injection labs.
- Commands are instructions only. No clang/BPF compile, verifier/load, attach/detach, bpffs mutation, compatibility CI, KUnit, kselftest, sanitizer, performance measurement or hardware test was run.
- The BPF observer is explicitly optional: DMA, IRQ, ALSA, PCIe and firmware correctness must not depend on event collection or userspace availability.

### Next checkpoint
Compare against linux-next next-20261208 and the current Linus mainline head; do not repeat 36727e3, 266bb18 or the Dec 6 BPF merge as fresh unless their status or implementation changes. Next lesson: Lesson 83 — BPF tracing and programmable scheduling at subsystem boundaries, including sched_ext contracts, BPF trampolines, iterator semantics and JIT/verifier portability.


## Checkpoint 2026-12-09 — 03:17 IST (Lesson 83)

### Repository comparison
- Inspected live `main`: Lesson 82 latest; interview bank through Question 946; prior upstream checkpoint 02:13 IST. Read Lesson 82, progress, curriculum, interview bank, driver capstone and prior trend checkpoint before authoring.
- Added [Lesson 83](lessons/00-foundations/lesson-83-sched-ext-bpf-scheduler-contracts-jit-portability-production-safety.md), pinned to Linux v7.4-rc6 commit [292ac9b693fa0ccb541abb54c60a8507507ce364](https://github.com/torvalds/linux/commit/292ac9b693fa0ccb541abb54c60a8507507ce364). Added Questions 947–956.
- Six learning paths and the dedicated driver lifecycle/capstone remain active.

### Release and integration status
- [kernel.org](https://www.kernel.org/) checked 2026-12-09: mainline **7.4-rc6** (2026-12-06); stable **7.3.8** (2026-12-06); longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** are marked EOL (2026-12-01). Release channel meanings are documented in [kernel.org releases](https://www.kernel.org/releases.html).
- Latest indexed linux-next is **next-20261208** (2026-12-08). It is an integration snapshot, not a released kernel. No commit hash for that snapshot was independently established in this run.
- Linus's visible mainline history was checked. Recent entries include Dec 7 commits [36727e33dc6a7655d52370afb22696a0b418d70c](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c) (myri10ge arm64 build fix), [13781ef](https://github.com/torvalds/linux/commit/13781ef) (ath10k restart-disconnect handling) and [266bb18](https://github.com/torvalds/linux/commit/266bb18) (userfaultfd unused flag removal), plus Dec 6 BPF/scheduler/trace/locking/VFS/I2C merges already in v7.4-rc6. These were already visible at or before the previous checkpoint; no newer sched_ext-specific mainline merge was verified after 02:13 IST.
- Mainline recent merge index: [Linus commit history](https://github.com/torvalds/linux/commits/master).

### Upstream briefing — no new sched_ext delta
1. **Released/stable:** 7.3.8; LTS 6.18.67/6.12.121/6.6.164/6.1.194. 5.15.227 and 5.10.276 are marked EOL. This is release status, not a scheduler feature.
2. **Mainline:** 7.4-rc6 remains the pre-release source baseline. The Dec 6 scheduler merge [bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b) (CPU hotplug/task-affinity race fixes) and BPF fixes [f675d60](https://github.com/torvalds/linux/commit/f675d60) are already part of this baseline and are not new post-02:13 changes.
3. **linux-next:** next-20261208 is newer than next-20261207. No sched_ext feature is inferred from the snapshot date; no relevant patch was promoted from linux-next to released status in this check.
4. **Proposed/review:** no new sched_ext series with a verified technical diff and maintainer rationale was selected in this interval. The earlier BPF global-variable BTF series remains a review lead only, not functionality claimed by Lesson 83.

### Evidence-backed observations
- **Documented contract, not a new trend:** sched_ext is dynamically switchable and has fallback to fair scheduling on error/stalled runnable tasks. The pinned documentation explicitly marks struct_ops/kfunc API as unstable.
- **Engineering interpretation:** CPU placement policy and device completion ownership are separate domains. A scheduler cannot fix lost DMA completion, stale firmware response or broken IRQ acknowledgement.
- **Engineering interpretation:** global versus per-CPU DSQs is a locality/contention trade-off, not a universally superior queue architecture.
- **No AI-assisted engineering trend asserted:** no new repeated maintainer evidence was confirmed in this interval.

### Source and validation boundaries
- Lesson links pin documentation, core, header, examples and selftests to v7.4-rc6.
- GitHub public history and repository files were inspected. No local upstream git clone was available for git blame or local merge-graph analysis. No full new lore review thread or subsystem pull-request rationale was verified in this interval; no proprietary firmware/SoC sources were available.
- Labs are instructions only. No sched_ext build, verifier load, scheduler enable/disable, CPU hotplug, perf/ftrace capture, KUnit, kselftest, sanitizer, benchmark, audio/DSP/PCIe/NVMe or hardware validation was run.

### Driver/SoC implications
For audio, measure IRQ-to-thread, DMA-to-ALSA period, runnable-to-running, firmware response and userspace consumption separately. For PCIe/NVMe, account for MSI-X affinity, blk-mq queue mapping, completion CPU and NUMA placement. Reset generation, DMA ownership and firmware request lifetime remain driver contracts independent of scheduler policy.

### Next lesson
Lesson 84 — BPF trampolines, fentry/fexit, iterator programs and typed kernel instrumentation: attach mechanics, module/function lifetime, recursion, error paths, verifier constraints and tracing overhead.


## Checkpoint 2026-12-09 — 04:14 IST (Lesson 84)

### Repository comparison
- Inspected live `main`: Lesson 83 latest; bank through Question 956; prior checkpoint 03:17 IST. Read the previous checkpoint and current Lesson 83, progress, curriculum, interview bank and driver engineering track.
- Added [Lesson 84](lessons/00-foundations/lesson-84-bpf-trampolines-fentry-fexit-iterators-typed-instrumentation.md); added Questions 957–966.
- Six learning paths and dedicated driver lifecycle/capstone remain active.

### Release and integration status
- [kernel.org](https://www.kernel.org/) current indexed page at this check: mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** are marked EOL (2026-12-01). See [release channel definitions](https://www.kernel.org/releases.html).
- Latest indexed linux-next is **next-20261208** (2026-12-08). No next-20261209 snapshot was verified. linux-next is integration testing, not a released kernel.
- Linus public history still shows Dec 7 as the newest visible commit date. Dec 6 merges include trace `530b129`, scheduler `bb8d40b`, perf `7ec0451`, locking `0086c6d`, and BPF fixes `f675d60`; these were already in the Lesson 83 baseline. Dec 7 commits `36727e3` (myri10ge arm64 build fix), `13781ef` (ath10k restart/disconnect handling) and `266bb18` (userfaultfd flag cleanup) are also pre-existing checkpoint context, not new changes since 03:17.
- Public history: [Linus mainline commits](https://github.com/torvalds/linux/commits/master).

### Upstream briefing — no material new BPF/trampoline delta
1. **Released/stable:** 7.3.8 and the listed LTS point releases remain the indexed stable baseline; 5.15/5.10 are EOL.
2. **Merged mainline:** no post-03:17 mainline commit specific to BPF trampoline, fentry/fexit or BPF iterator was independently established. The trace/BPF/scheduler merges from Dec 6 are not repeated as new.
3. **linux-next:** next-20261208 remains the latest indexed integration snapshot; no new status promotion is inferred.
4. **Proposed/review:** no new fentry/fexit/iterator series with a verified diff and maintainer rationale was selected. No unverified proposal is taught as functionality.
5. **AI-assisted kernel engineering:** no repeated maintainer evidence sufficient to claim a trend was verified in this interval.

### Evidence-backed observations
- **Source behavior (pinned v7.4-rc6):** `kernel/bpf/trampoline.c` maintains trampoline structures, updates images and uses multiple lifetime mechanisms during detach/reclamation. It includes comments describing why tasks may remain in old images and why patching skip sites plus grace/reference handling is required.
- **Source behavior:** `kernel/trace/bpf_trace.c` contains tracing/probe integration and module-related bookkeeping; `kernel/bpf/syscall.c` owns BPF object operations. These are not interchangeable with a stable userspace ABI guarantee.
- **Engineering interpretation:** typed fentry/fexit is a useful middle ground between semantic tracepoints and instruction-level kprobes, but it depends on the deployed kernel's BTF/prototype/attach contract.
- **Engineering interpretation:** BPF iterator output is a traversal, not automatically a global atomic snapshot; subsystem lifetime rules determine safe object references.
- **Trend rule:** no trend is inferred from a single commit or from an unchanged release/index.

### Source archaeology and validation boundaries
- Inspected pinned `kernel/bpf/trampoline.c`, `kernel/bpf/syscall.c`, `kernel/trace/bpf_trace.c` and `include/linux/bpf.h` at commit `292ac9b693fa0ccb541abb54c60a8507507ce364`. Trampoline source contains explicit locking and deferred retirement paths. No local upstream clone/git blame was available.
- No fresh lore review thread or subsystem pull request with a verified technical rationale was found in this interval. Do not claim a new design motivation beyond source comments.
- Labs are instructions only. No BPF compile/load/attach, iterator read, module unload stress, KUnit, kselftest, sanitizer, perf benchmark or hardware test was run.
- No proprietary firmware or target SoC source was available.

### Driver/SoC implications
For audio, use semantic period/IRQ events where available and fentry only for validated internal gaps; separately timestamp DMA completion, DSP mailbox response and runnable-to-running. For PCIe/NVMe, correlate queue/tag, vector, completion CPU and generation while avoiding per-descriptor event floods. Observability must not extend runtime-PM residency or outlive device/module state.

### Next lesson
Lesson 85 — BPF iterators and kernel object introspection in depth: seq_file semantics, RCU, per-subsystem consistency, namespace filtering and safe export contracts.


## Checkpoint 2026-12-09 — 05:15 IST (Lesson 85)

### Repository comparison
- Live main inspected: Lesson 84 latest; bank through Question 966; previous checkpoint 04:14 IST. Added Lesson 85 and Questions 967–976. Six learning paths and driver lifecycle/capstone remain active.

### Release and integration status
- kernel.org indexes mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. **5.15.227** and **5.10.276** are EOL. See https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Latest indexed linux-next: **next-20261208**. No newer snapshot verified; linux-next is integration testing, not released functionality.
- Linus public history https://github.com/torvalds/linux/commits/master still shows Dec 7 as newest visible date. Dec 6 trace (530b129), scheduler (bb8d40b), perf (7ec0451), locking (0086c6d), VFS (96a5c14), I2C (9d6d8bd), block (b95a6d4) and io_uring (29217cb) merges are prior baseline, not new since 04:14.

### Upstream briefing — no material new iterator delta
1. **Released/stable:** 7.3.8 and four listed LTS point releases remain indexed; 5.15/5.10 EOL.
2. **Merged mainline:** no post-04:14 seq_file/BPF iterator change independently verified.
3. **linux-next:** next-20261208 remains latest indexed snapshot.
4. **Proposed/review:** no new iterator-specific PR or lore series with verified diff and maintainer rationale selected.
5. **AI-assisted engineering:** no repeated maintainer evidence; no trend claimed.

### Evidence-backed observations
- **Source behavior:** seq_file implements read/seek iteration; partial reads do not imply a global snapshot.
- **Source behavior:** BPF iterator core delegates traversal/context to target-specific implementations; inspect each target's lifetime contract.
- **Engineering interpretation:** RCU lifetime, refcounted allocation lifetime, device-operational lifetime and multi-field consistency are distinct.
- No trend inferred from one commit or unchanged index.

### Archaeology and validation boundaries
- Lesson 85 pins seq_file documentation/implementation, BPF iterator core, UAPI and selftests to 292ac9b693fa0ccb541abb54c60a8507507ce364.
- No local upstream clone for git blame/full merge graph. Public Linus history and kernel.org index inspected. No fresh iterator-specific lore rationale verified.
- Labs only; no build, BPF load, iterator read, selftest, KUnit, KASAN/KCSAN/lockdep, performance or hardware validation.

### Driver implications
A referenced PCIe object does not authorize MMIO after remove/reset. DSP/audio records need device instance, reset generation and request sequence. Use iterators for bounded low-rate inventory and trace streams for temporal causality with explicit loss accounting.

### Next lesson
Lesson 86 — kernel tracing architecture: tracepoints, ftrace, perf, tracefs, filters, triggers, histograms and low-overhead driver latency analysis.


## Checkpoint 2026-12-09 — 06:16 IST (Lesson 86)

### Repository comparison
- Read main branch Lesson 85, its preceding Lesson 84, PROGRESS, curriculum, interview bank, driver engineering track and the 05:15 IST upstream checkpoint.
- Added Lesson 86 on tracing architecture and Questions 977–986. Lesson 85 remains the correct predecessor; no duplicate lesson topic was created.

### Release and integration status
- [kernel.org](https://www.kernel.org/) currently indexes mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. **5.15.227** and **5.10.276** are marked EOL. Release channel meanings are documented at https://www.kernel.org/releases.html.
- Latest indexed linux-next remains **next-20261208** (2026-12-08). No next-20261209 snapshot verified. linux-next is integration testing, not released functionality.
- Linus public history https://github.com/torvalds/linux/commits/master still exposes Dec 7 as the newest visible commit date. No newer mainline merge independently verified after the previous 05:15 checkpoint.

### Upstream briefing — no material delta since 05:15
1. **Released/stable:** versions above remain current in the kernel.org index; EOL status for 5.15/5.10 remains explicit.
2. **Merged mainline baseline:** trace-v7.4-rc5 merge [530b129](https://github.com/torvalds/linux/commit/530b129) and perf-urgent merge [7ec0451](https://github.com/torvalds/linux/commit/7ec0451) are Dec 6 history already present at the previous checkpoint. They are not new changes in this run.
3. **linux-next:** next-20261208 remains latest indexed; no newer snapshot verified.
4. **Proposed/review:** no new trace/ftrace/perf pull request or lore series with independently checked diff and maintainer rationale was selected in this interval.
5. **AI-assisted kernel engineering:** no repeated maintainer evidence establishing a trend; no trend claimed.

### Evidence and interpretation
- **Source behavior:** pinned ftrace documentation describes build-time function call-site recording and runtime filtering/activation; eligible functions vary with compiler, architecture, config, inlining and notrace annotations.
- **Source behavior:** trace events expose explicit event formats; tracefs provides event/tracer controls. Per-CPU buffering and loss accounting must be considered when interpreting records.
- **Engineering interpretation:** semantic tracepoints are the preferred durable subsystem contract; function tracing is best for temporary call-path discovery; perf sampling is statistical CPU attribution; BPF is justified when in-kernel filtering/aggregation is needed.
- No new trend inferred from unchanged release/index data or from merge records alone.

### Archaeology and validation boundary
- Lesson 86 pins ftrace/events documentation, trace core, ftrace implementation, scheduler/IRQ trace event headers and ftrace selftests to commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Public Linus history and kernel.org indexes inspected. No local upstream git clone was available for git log/blame or full merge-diff archaeology; no new trace-specific lore review rationale independently verified.
- Labs are instructions. No kernel build, tracefs/ftrace/perf execution, trace-cmd/BPF capture, KUnit, kselftest, sanitizer, benchmark or hardware validation was run.

### Driver implications
- DMA submit/complete needs stable queue/request identity and reset generation; timestamp proximity is not a correlation key.
- PCIe/NVMe should correlate queue + command + generation. DSP/RPMsg needs endpoint + sequence + firmware generation.
- Report p50/p99/p99.9/max, event loss, CPU overhead and buffer footprint. Distinguish IRQ delivery, deferred completion and scheduler wakeup.
- Instrumentation must not extend runtime-PM residency or sleep/allocate/take inappropriate locks in IRQ-context callbacks.

### Next lesson
Lesson 87 — practical tracing experiments: trace-cmd/perf/BPF comparison, tracepoint design and performance regression methodology.


## Checkpoint 2026-12-09 — 07:19 IST (Lesson 87)

### Repository comparison
- Inspected main branch before authoring: Lesson 86 was latest; interview bank ended at Question 986; previous checkpoint was 06:16 IST. Reviewed progress, curriculum, interview bank, driver capstone and repository READMEs.
- Added Lesson 87 on practical tracing experiments and performance regression methodology; Questions 987–996 added.
- This checkpoint is a status refresh, not a claim that every subsystem has a new change.

### Release and integration status
- [kernel.org](https://www.kernel.org/) indexes mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. **5.15.227** and **5.10.276** are marked EOL.
- Latest indexed linux-next is **next-20261208** (2026-12-08). No next-20261209 snapshot verified. linux-next is integration testing, not released functionality.
- Release-channel definitions: https://www.kernel.org/releases.html

### Upstream briefing — no material delta since 06:16
1. **Released/stable:** versions above remain the kernel.org index; 5.15/5.10 EOL status remains explicit.
2. **Merged mainline:** Linus public history https://github.com/torvalds/linux/commits/master still exposes Dec 7 as the newest visible date. No newer mainline commit/merge independently verified since the previous checkpoint.
3. **Tracing baseline:** trace-v7.4-rc5 merge [530b129](https://github.com/torvalds/linux/commit/530b129) and perf-urgent merge [7ec0451](https://github.com/torvalds/linux/commit/7ec0451) are Dec 6 baseline already recorded at 06:16, not new changes.
4. **Other relevant mainline context:** Dec 7 [myri10ge arm64 build fix](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c) is a driver portability fix already visible at the previous checkpoint; it is not a new delta in this interval.
5. **linux-next:** next-20261208 remains latest indexed; no next-20261209 snapshot verified.
6. **Proposed/review:** no tracing/perf PR or lore series with independently verified patch diff and maintainer rationale was selected for this interval.
7. **AI-assisted kernel engineering:** no repeated maintainer evidence establishing a trend; no trend claimed.

### Evidence-backed observations
- **Source/documented behavior:** trace event formats and ftrace controls are exposed through tracefs; perf sampling/counting is statistical and PMU multiplexing affects interpretation.
- **Engineering interpretation:** a trace is an experiment whose validity depends on event loss, clock domain, observer overhead and causal identity, not simply event volume.
- **Interpretation:** tail-latency regression gates require controlled thermal/PM/affinity state and enough samples; twenty runs are an exploratory starting point, not automatic p99 confidence.
- No trend inferred from unchanged release indexes or a single unrelated commit.

### Archaeology and validation boundary
- Lesson 87 pins tracing/perf documentation and source directories to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- Public kernel.org release index and Linus commit history inspected. No local upstream git clone was available for git log/blame or full merge-graph archaeology. No new trace/perf maintainer rationale from lore was independently verified.
- Labs are instructions only; no trace-cmd/tracefs, perf, BPF, parser, benchmark, KUnit, kselftest, sanitizer, power or hardware run is claimed.

### Driver implications
- Audio/SoundWire/DMIC/DSP timelines must separate DMA completion, IRQ/deferred work, firmware mailbox, ALSA callback and consumer scheduling.
- PCIe/NVMe joins need queue/tag, request sequence and reset generation; distinguish intentional abort from lost completion and lost trace record.
- Report event loss, observer overhead, sample count and percentile uncertainty. Tracing must not gate device progress or extend PM residency.

### Next lesson
Lesson 88 — PMU counter interpretation, multiplexing, CPU frequency/thermal normalization and statistical benchmarking for kernel engineers.

## Checkpoint 2026-12-09 08:11 IST — PMU and benchmark methodology

### Release and integration status (verified from kernel.org)

- Mainline: **7.4-rc6**, dated 2026-12-06.
- Stable: **7.3.8**, dated 2026-12-06.
- Longterm: **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, dated 2026-12-06.
- **5.15.227** and **5.10.276** are marked EOL by the current release index.
- Latest linux-next indexed: **next-20261208**, dated 2026-12-08. This is an integration snapshot, not a release.
- Sources: [kernel.org release index](https://www.kernel.org/), [active release policy](https://www.kernel.org/releases.html).

### Mainline and subsystem briefing since the previous 07:19 IST checkpoint

1. **No new relevant Linus mainline merge verified after 07:19 IST.** Public mainline history still shows Dec 7 as the newest visible commit date. This is a no-material-delta checkpoint, not evidence that development stopped.
2. **Existing v7.4-rc6 tracing/scheduler/perf/locking/VFS merges remain baseline.** The Dec 6 trace merge `530b129`, scheduler-urgent merge `bb8d40b`, perf-urgent merge `7ec0451`, locking-urgent merge `0086c6d` and VFS fixes merge `96a5c14` were already visible at the previous checkpoint; do not count them as new.
3. **Dec 7 mainline entries remain baseline:** [myri10ge arm64 build fix](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c), [ath10k QCA6174 restart handling](https://github.com/torvalds/linux/commit/13781ef) and [userfaultfd unused flag removal](https://github.com/torvalds/linux/commit/266bb18). The myri10ge change is a portability/build-quality reminder; it is not a PMU feature.
4. **linux-next:** no snapshot newer than next-20261208 was verified at this checkpoint.
5. **Proposed/review:** no new PMU/perf series with an exact diff and maintainer rationale was selected. No new claim about AI-assisted kernel engineering is made.

### Trend observations

No new trend is asserted from this interval. A single fix or merge is not a trend. Continue monitoring PMU event semantics, perf scheduling/multiplexing, architecture-specific PMU support and thermal/energy observability as curriculum themes, not as newly established upstream trends.

### Lesson 88 engineering implications

- Generic perf event names do not erase CPU-model-specific semantics. Record PMU identity and event definition.
- Multiplexed counts need enabled/running time and representativeness caveats; scaling is not a cure for phase bias.
- Shared LLC/interconnect/memory-controller events are not automatically attributable to one process or device.
- For audio/DSP/PCIe/NVMe, combine CPU PMU evidence with device-stage events and reset-aware request identity.

**Lesson added:** [Lesson 88 — PMU Performance Counters, Frequency, Thermal Effects and Statistical Benchmarking](lessons/00-foundations/lesson-88-pmu-performance-counters-frequency-thermal-statistical-benchmarking.md). Questions 997–1006 added to the interview bank. Labs are documentation only; no PMU/perf capture, benchmark, kernel build, KUnit, kselftest or hardware validation was run.

**Next:** Lesson 89 — practical benchmark methodology: workload isolation, queueing, latency histograms, confidence intervals and reproducible regression triage.

 
## Checkpoint 2026-12-09 09:13 IST — queueing and benchmark engineering

### Release/integration status
- Mainline **7.4-rc6** (2026-12-06); stable **7.3.8** (2026-12-06).
- LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06).
- **5.15.227** and **5.10.276** are marked EOL in the current kernel.org index.
- Latest indexed linux-next: **next-20261208** (2026-12-08), an integration snapshot, not released functionality.
- Sources: [kernel.org](https://www.kernel.org/), [release policy](https://www.kernel.org/releases.html).

### Briefing since previous checkpoint (08:11 IST)
1. **Released/stable:** versions above remain current in kernel.org's live release index.
2. **Merged mainline:** Linus public history's newest visible date remains Dec 7. No later mainline commit was independently verified after 08:11 IST.
3. **Previously merged baseline:** trace-v7.4-rc5 [530b129](https://github.com/torvalds/linux/commit/530b129), scheduler urgent [bb8d40b](https://github.com/torvalds/linux/commit/bb8d40b), perf urgent [7ec0451](https://github.com/torvalds/linux/commit/7ec0451), locking urgent [0086c6d](https://github.com/torvalds/linux/commit/0086c6d) and VFS fixes [96a5c14](https://github.com/torvalds/linux/commit/96a5c14) are already in the prior checkpoint, not new delta.
4. **Dec 7 mainline entries:** [myri10ge arm64 build fix](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c), [ath10k restart handling](https://github.com/torvalds/linux/commit/13781ef) and [userfaultfd unused flag removal](https://github.com/torvalds/linux/commit/266bb18) are also baseline, not new changes in this interval.
5. **linux-next:** next-20261208 remains the latest indexed snapshot; no next-20261209 verified.
6. **Proposed/review:** no benchmark/perf/PMU proposal with an exact patch diff and independently verified maintainer rationale was selected for this interval.
7. **AI-assisted kernel engineering:** no repeated maintainer evidence establishes a trend; no trend claimed.

### Trend observations
No new trend is asserted from this interval. The current engineering themes are methodological, not claims of newly merged kernel features:
- **Interpretation:** request identity must survive tag/PID reuse, reset and firmware generation changes to make latency joins valid.
- **Interpretation:** open-loop and closed-loop workloads answer different questions; coordinated omission can hide stalls in closed-loop tests.
- **Interpretation:** p99 is a property of a defined request population and measurement boundary; stage percentiles cannot be summed.
- No trend inferred from a single commit or unchanged release index.

### Source archaeology and evidence boundary
- Lesson 89 pins block, blk-mq, NVMe, DMA API, trace event, perf and sound documentation to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.
- kernel.org release index and Linus public commit history were checked. No local upstream clone was available for git log/blame/merge graph inspection; no new relevant lore review rationale was independently verified.
- Lesson 89 queueing equations and failure scenarios are engineering analysis/hypotheses, not claims about a specific proprietary implementation.

### Driver implications
- Audio/DMIC: separate offered sample/period cadence, DMA completion, IRQ, ALSA period and consumer scheduling; use stream/reset generation.
- PCIe/NVMe: correlate queue/tag with unique request sequence and reset generation; distinguish timeout, abort, retry and stale completion.
- DMA: timestamps must respect ownership transfer, mapping direction, barriers and sync semantics.
- Firmware IPC: include boot generation and request sequence; account for backpressure and cancellation.
- Runtime PM: define whether resume latency belongs in the objective; do not silently warm away a production path.

### Validation boundary and next lesson
Lesson 89 lab is a synthetic userspace C11 model. It is documented only; no compile/run, perf capture, kernel build, KUnit, kselftest, sanitizer, benchmark or hardware test was executed.
Next: Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets for hardware pipelines.


## Checkpoint 2026-12-09 10:12 IST — scheduler, IRQ affinity and real-time latency

### Release/integration status
- Mainline 7.4-rc6 (2026-12-06); stable 7.3.8 (2026-12-06).
- LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194 (2026-12-06).
- 5.15.227 and 5.10.276 are marked EOL by kernel.org.
- Latest indexed linux-next: next-20261208 (2026-12-08), integration snapshot, not release.
- Sources: [kernel.org](https://www.kernel.org/), [active release policy](https://www.kernel.org/releases.html).

### Briefing since 09:13 IST
1. **Released/stable:** release index unchanged: mainline 7.4-rc6, stable 7.3.8 and LTS versions above; 5.15/5.10 EOL.
2. **Merged mainline — prior baseline, not new:** [scheduler-urgent merge bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6. Exact diff inspected. Fixes race between set_cpus_allowed_ptr() and CPU hotplug; refactors __select_fallback_rq()/__set_cpus_allowed_force(), adds lockdep assertions for pi_lock/runqueue ownership and changes fallback behavior.
3. **Old/new behavior:** prior migration helper could silently fail if destination became disallowed during concurrent hotplug; revised stopper path rechecks allowed CPUs and chooses fallback before moving queued task. Affinity helper lock contract is made explicit. This is scheduler-core behavior, not a driver API.
4. **Driver impact:** IRQ threads, device kthreads and userspace service tasks may be pinned while topology changes. Do not assume CPUs remain online. Managed MSI-X affinity and scheduler task affinity have different owners. Backport associated lock/helper changes together.
5. **Risks/validation:** stress CPU hotplug with task affinity, cpuset changes and IRQ-thread migration; test RT tasks, lockdep and queue/vector locality; verify target IRQ controller.
6. **Mainline history:** [Linus history](https://github.com/torvalds/linux/commits/master) still showed Dec 7 as newest visible date; no newer merge after 09:13 independently verified.
7. **linux-next/proposed:** next-20261208 remains latest indexed; no next-20261209 verified. No new scheduler/IRQ/PREEMPT_RT PR or lore series with independently verified diff plus maintainer rationale selected. No-material-delta is not proof development stopped.

### Trend observations
No new trend asserted for this interval. Existing themes are teaching focus, not newly established trends:
- Documented design: PREEMPT_RT threads much interrupt work and transforms lock semantics for preemptibility; raw_spinlock remains a low-level boundary.
- Engineering interpretation: queue/vector locality trades cache locality against IRQ concentration, task wakeup delay and throughput.
- Engineering interpretation: real-time driver deadlines include device, IRQ, deferred work, framework and consumer; scheduler-only latency is not end-to-end.
- No AI-assisted kernel trend claimed without repeated maintainer evidence.

### Source archaeology and evidence boundary
- Exact merge diff fetched for bb8d40b86d3f662f4ada53fcc36853d0f879821a; inspected kernel/sched/core.c, include/linux/sched.h, kernel/cgroup/cpuset.c and kernel/kthread.c changes.
- kernel.org and Linus public history checked. No local upstream clone for git log/blame; no new relevant lore rationale independently verified.
- Lesson 90 links pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. Labs documented only; no compile, trace, perf, cyclictest, CPU hotplug, affinity mutation, PREEMPT_RT, KUnit, kselftest, sanitizer or hardware validation.

### Lesson/interview
- [Lesson 90 — CPU scheduling, IRQ affinity, threaded interrupts and real-time latency budgets](lessons/00-foundations/lesson-90-cpu-scheduling-irq-affinity-threaded-interrupts-realtime-latency-budgets.md)
- Questions 1017–1026 added.
- Next: Lesson 91 — PREEMPT_RT internals, RT mutex/PI, raw-spinlock boundaries, threaded IRQ lifecycle and driver migration validation.

## Checkpoint 2026-12-09 11:13 IST — PREEMPT_RT driver engineering

### Release/integration status
- kernel.org index still reports mainline 7.4-rc6 and stable 7.3.8 (both dated 2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06); 5.15.227 and 5.10.276 are marked EOL.
- Latest indexed linux-next: next-20261208 (2026-12-08). This is an integration snapshot, not a released kernel.
- Sources: [kernel.org](https://www.kernel.org/) and [active release policy](https://www.kernel.org/releases.html).

### Briefing since 10:12 IST
1. **Released/stable:** no change to the indexed release set since the prior checkpoint.
2. **Merged mainline — no new merge verified:** GitHub's public Linus history still lists Dec 7, 2026 as the newest visible commit date. Dec 6 scheduler-urgent merge [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a) remains baseline, not a new change in this interval.
3. **linux-next:** next-20261208 remains latest indexed; no next-20261209 verified.
4. **Proposed/review:** no PREEMPT_RT/locking/IRQ proposal with exact diff plus independently verified maintainer rationale was selected in this interval.
5. **Trend interpretation:** no new repeated evidence to claim a PREEMPT_RT integration trend or AI-assisted kernel engineering trend. One lesson or one patch is not a trend.
6. **Validation:** lesson 91 uses pinned v7.4-rc6 source documentation and provides a driver migration audit. No RT kernel was built or booted.

### Evidence and engineering interpretation
- **Documented fact:** [PREEMPT_RT theory](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/core-api/real-time/theory.rst) describes sleeping spin locks, PI and forced-threaded interrupt handling. [Lock types](https://github.com/torvalds/linux/blob/292ac9b693fa0ccb541abb54c60a8507507ce364/Documentation/locking/locktypes.rst) documents lock-specific RT semantics.
- **Observed source boundary:** lesson links are pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364. The RT design must be audited at the exact target tree/config; vendor RT patches may differ.
- **Engineering interpretation:** driver migration is a caller-context and lock-contract audit, not a mechanical conversion of spinlocks to raw locks. IRQ thread priority cannot repair device-source acknowledgement, DMA ownership, or a lock cycle.
- **No new mainline behavioral change selected:** the prior scheduler hotplug fix and existing RT semantics remain context only.

### Driver implications
- **DMA/audio:** scheduler priority does not fix cache coherency, descriptor ownership or a missing DMA barrier; separate hard IRQ, threaded control path, ALSA period and consumer deadline.
- **PCIe/NVMe:** synchronize IRQ threads and stop DMA before descriptor/request memory retirement; preserve queue and reset generation.
- **Firmware IPC:** never wait synchronously for mailbox/RPMsg completion while holding a lock needed by completion.
- **Runtime PM:** define a wake/PM-reference protocol before threaded register access; hard IRQ cannot take a sleepable runtime-PM reference.
- **CPU hotplug:** managed IRQ affinity and task affinity have different owners; validate worker migration and queue locality.

### Source archaeology and limitations
- Read the existing upstream checkpoint, Lesson 90, interview bank, progress/curriculum, driver track and both READMEs before this lesson.
- Kernel.org release index and public Linus commit history were checked. No local upstream clone was available for git log/blame/merge-graph inspection; no new lore review rationale was independently verified.
- Lesson 91 labs are instructional only. No clone/build, RT boot, tracing, lockdep, KCSAN/KASAN, KUnit, kselftest, CPU hotplug, device reset or hardware experiment was executed.
- Next: Lesson 92 — lockdep, lock classes, lock ordering, ww_mutex and deadlock diagnosis in real driver call graphs.


## Checkpoint 2026-12-09 12:19 IST — Lockdep and deadlock diagnosis

### Repository comparison
- Previous checkpoint: 2026-12-09 11:13 IST, Lesson 91; bank ended at Question 1036.
- Current main inspected: Lesson 91 is sequential; Lesson 92 did not exist. Interview bank tail was 1036. Read the upstream watch and progress before this run.
- Added Lesson 92 and Questions 1037–1046. Lesson links are pinned to v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and integration status (12:19 IST)
- Mainline: 7.4-rc6 (2026-12-06); stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- 5.15.227 and 5.10.276 are marked EOL in the kernel.org index.
- Latest kernel.org linux-next index: next-20261208 (2026-12-08), integration snapshot, not a release.
- Sources: [kernel.org](https://www.kernel.org/), [release policy](https://www.kernel.org/releases.html), [linux-next tree](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next).

### Briefing since 11:13 IST
1. **Merged mainline, Dec 8 — speculative-execution hardening helpers:** [merge b83b037f934ea2bca81cc159e11e6814bb435ac7](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7). Linus's merge message describes ternary_nospec() and ternary_nospec_eq() as data-dependent selection helpers for Spectre-v1 control-speculation cases, including file-type checks before accessing private_data. x86 and arm64 implementations use conditional move/select sequences. The message warns that inputs must themselves be data dependencies: a prior control dependency does not become a data dependency automatically. Driver impact: validate object type before private-data access; this is not a lifetime/refcount primitive. Backport only with architecture helper and call-site semantics, then validate generated code and architecture behavior.
2. **Merged mainline, Dec 8 — EROFS fixes:** [merge a881f0a88e12fc971c84ea699875540ecc3681e0](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0), tagged for 7.4-rc7 fixes. Storage/filesystem correctness activity; not a lockdep API change.
3. **Merged mainline, Dec 8 — probes fixes:** [merge cdbff996b9c6c0da838ae123222f7454a4888001](https://github.com/torvalds/linux/commit/cdbff996b9c6c0da838ae123222f7454a4888001), trace/probe maintenance relevant to observability. Inspect constituent diffs before inferring specific probe semantics.
4. **Released/stable:** release set above unchanged from the 11:13 checkpoint.
5. **linux-next:** next-20261208 remains latest indexed; no next-20261209 verified.
6. **Proposed/review:** no lockdep/ww_mutex proposal with exact diff and independently verified maintainer rationale selected in this interval.

### Trend observations (evidence-limited)
- **Security-hardening interpretation — medium confidence:** Dec 8 adds a reusable architecture-aware data-dependent selection helper and several call-site conversions. One merge is a meaningful change, not enough by itself to establish a sustained trend.
- **Observability interpretation — low confidence:** probes fixes matter to diagnostics, but this interval does not establish a repeated tracing trend.
- No new lockdep/ww_mutex API trend claimed. Lesson 92 teaches established contracts, not newly merged functionality.
- No AI-assisted kernel engineering trend claimed; repeated maintainer evidence was not verified.

### Source archaeology and limits
- Inspected Linus public commit history through Dec 8 and opened exact merge b83b037; its merge message/diff identifies rationale, x86/arm64 implementations and converted file-type checks.
- Mainline history now includes Dec 8 merges; the previous 11:13 statement that Dec 7 was newest is superseded.
- Kernel.org release and linux-next indexes checked. No local full upstream clone was available for git log/git blame; no new lockdep lore thread independently verified.
- No kernel build, lockdep reproduction, lockstat, KUnit, kselftest, sanitizer, RT boot or hardware validation performed.

### Driver implications
- DMA/PCIe: lockdep cannot prove descriptor ownership, DMA barriers or device quiescence.
- Audio/DSP: never wait for mailbox/RPMsg while holding a lock required by completion; correlate request ID and firmware generation.
- Runtime PM: avoid PM waits under queue/state locks needed by resume callbacks; split operation and revalidate.
- GPU reservations: use subsystem ww_mutex protocol for dynamic multi-object reservations; teaching sketch is not drop-in code.
- PREEMPT_RT: lock context and IRQ-safe/unsafe annotations must match actual execution semantics.

### Next
Lesson 93 — RCU, refcounting and object lifetime across driver teardown, hot-unplug and asynchronous completion.

 
## Checkpoint 2026-12-09 13:16 IST — RCU, refcounting and object lifetime

### Repository comparison
- Previous checkpoint: 12:19 IST, Lesson 92; interview bank ended at Question 1046.
- Inspected live main and fetched Lesson 92, interview bank, progress, curriculum, driver track, upstream watch and READMEs. Lesson 93 did not exist; bank tail was 1046.
- Added Lesson 93 and Questions 1047–1056. Source baseline is v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release/integration index (13:16 IST)
- Mainline: 7.4-rc6; stable: 7.3.8.
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194.
- 5.15.227 and 5.10.276 are marked EOL.
- Latest kernel.org linux-next index remains next-20261208; no next-20261209 snapshot verified.
- Sources: [kernel.org](https://www.kernel.org/), [release policy](https://www.kernel.org/releases.html), [linux-next tree](https://git.kernel.org/pub/scm/linux/kernel/git/next/linux-next.git/).

### Briefing since 12:19
- No additional Linus mainline merge with independently verified exact diff and maintainer rationale was identified in this interval. The Dec 8 ternary-nospec, EROFS and probes merges remain prior-checkpoint baseline, not fresh changes.
- No new linux-next snapshot verified.
- No RCU/refcount-specific subsystem pull request or lore discussion selected without exact patch and maintainer evidence.
- Stable/LTS index unchanged.
- Classification: no material delta verified in this interval; this does not imply development stopped.

### Trend observations
- No new trend claim. RCU+refcount remains an established lifetime design pattern, not a newly merged trend.
- AI-assisted kernel engineering trend not established by repeated maintainer evidence.
- The main engineering theme is a design principle, not an upstream trend: reachability, memory lifetime, logical validity and hardware quiescence must be proven separately.

### Source archaeology and limitations
- Lesson uses pinned v7.4-rc6 RCU, rculist, refcount, kref and device-core source paths.
- Read current kernel.org index and official RCU documentation. No local full upstream clone was available for git log/blame/merge graph or broad lore archaeology; no new RCU maintainer thread was independently verified.
- Labs are documented only. No source clone/build, userspace model execution, KASAN, KCSAN, lockdep, KUnit, kselftest, module unload, device reset or physical hardware validation performed.

### Driver implications
- PCIe/NVMe: generation-tagged request identity and proven DMA quiescence before ring/request memory retirement.
- Audio/DSP: open handles may outlive component removal; keep software state alive while making hardware operations fail safely.
- Firmware IPC: request references survive until response/timeout/cancel ownership is resolved; reject stale generation replies.
- Runtime PM: callbacks must not dereference freed component state; PM references and object references have separate ownership.
- Module unload: drain callbacks/work/IRQ paths before module text and data disappear.

### Next
Lesson 94 — DMA ownership, cache coherency, IOMMU faults and teardown as an end-to-end lifetime proof.

## Checkpoint 2026-12-09 14:15 IST — DMA ownership, coherency and IOMMU

### Repository comparison
- Previous checkpoint: 13:16 IST, Lesson 93; interview bank ended at Question 1056.
- Re-read live main: Lesson 93, interview tail, progress, curriculum, upstream watch and driver lifecycle track. Lesson 94 absent; next sequential number is 94.
- Added Lesson 94 and Questions 1057–1066. Teaching baseline remains Linux v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release and integration status
- Released mainline: 7.4-rc6 (2026-12-06).
- Released stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (indexed 2026-12-06).
- EOL labels: 5.15.227 and 5.10.276.
- linux-next: latest kernel.org index remains next-20261208; no next-20261209 snapshot verified.
- Sources: [kernel.org](https://www.kernel.org/), [release lifecycle](https://www.kernel.org/releases.html), [linux-next tree](https://git.kernel.org/pub/scm/linux/kernel/git/next/linux-next.git/).

### Briefing since 13:16
1. **Merged mainline baseline, not new since previous checkpoint:** [ternary-nospec merge b83b037](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7), Dec 8. Data-dependent selection helpers address speculative type confusion. Linus' merge message warns inputs must themselves be data dependencies. Security hardening, not a DMA API.
2. **Proposed/review, not merged:** [dma-buf RFC 00/16: dma_shared_buf and dma_addr_list](https://lore-kernel.gnuweeb.org/lkml/?t=20261201070831), Dec 1. Proposes a shared DMA representation and importer mapping paths, including VFIO, RDMA, iommufd and DRM/xe. Potential exporter/importer boundary changes if accepted; not released API. Risks include representation conversion, pin/fence lifetime, IOMMU domain ownership and partial unwind. Validate with dma-buf selftests and importer/exporter integration if it progresses.
3. **Proposed/review:** [RISC-V IOMMU MSI remapping and IOMMU_DMA v8](https://lore-kernel.gnuweeb.org/linux-iommu/?t=20261204133206), Dec 4. Includes iommu_dma_prepare_msi_list() and RISC-V IMSIC MSI address-list integration. Potential interrupt address translation change on supported systems; not released. Validate MSI allocation/remap, requester/domain routing and teardown.
4. **Proposed pull request:** [AMD IOMMU v7.5 updates, 38 patches](https://lore-kernel.gnuweeb.org/linux-iommu/?t=20261204133206), Dec 4. Includes device-table locking, PPR draining before PASID detach, SVA/PASID lifetime and interrupt cleanup. Review-stage, not 7.4 behavior. Regression targets include concurrent PASID detach, page-request overflow, reset and fault-log handling.
5. **Proposed/review:** [AMD IOMMU GCR3 lifetime/PPR completion v2](https://lore-kernel.gnuweeb.org/linux-iommu/?t=20261204133206), Dec 4. Page-table and page-request lifetime series; keep distinct from the v7.5 pull request until merge status is checked.
6. **Released/stable:** release set unchanged from 13:16. No new stable release observed.
7. **Mainline:** newest indexed Linus merge remains Dec 8; no Dec 9 DMA/IOMMU mainline merge with exact diff independently verified.

### Evidence-backed trend observations (careful classification)
- **IOMMU lifecycle and invalidation correctness — emerging focus, medium confidence:** AMD v7.5 pull request contains coordinated changes around PPR draining, PASID lifetime, device-table serialization and attach/detach state. Repeated evidence within one proposed series, not released trend.
- **DMA-buf representation evolution — review-stage, medium confidence:** 16-patch RFC and related SGT DMA mapping discussion show active exploration of address-list representations and importer/exporter separation. Proposal only; no compatibility commitment.
- **Interrupt remapping portability — review-stage, low-to-medium confidence:** RISC-V MSI address-list work is a concrete proposal connecting IOMMU DMA infrastructure with IMSIC. One series is not a broad architecture trend.
- **AI-assisted kernel engineering:** no repeated maintainer evidence verified; no trend asserted.

### Source archaeology and limits
- Opened lore archive pages and inspected visible patch-series inventories/titles for dma_shared_buf, RISC-V MSI remapping and AMD IOMMU updates. Classified as RFC/proposed/review, not merged.
- Kernel.org index and release lifecycle documentation checked. No local full upstream clone for complete git log/blame or full pull-request constituent-diff audit. Do not infer implementation behavior from subject lines alone.
- No new DMA/IOMMU mainline commit after 13:16 independently verified. This bounded statement does not prove no patch merged elsewhere.

### Driver impact
- PCIe/NVMe: DMA address is not CPU pointer; reset must prove no more device access before ring/payload unmap/free; correlate IOMMU faults with RID, IOVA, queue and generation.
- Audio/DMIC: streaming direction and sync boundaries matter on non-coherent SoCs; ALSA period completion is not whole-ring quiescence.
- DSP/remoteproc: firmware timeout does not prove shared-memory DMA stopped; require stop/reset acknowledgement or retention/isolation design.
- SoC interconnect: DMA master/firewall/IOMMU attribution is needed before changing masks or cache behavior.

### Validation status
- Labs are instructions and expected-output guides only. No kernel clone/build, dma-api-debug run, IOMMU fault injection, KUnit, kselftest, KASAN/KCSAN or hardware validation performed.
- Next: Lesson 95 — PCIe DMA queues, MSI-X completion, reset recovery and IOMMU isolation as a full driver case study.


## Checkpoint 2026-12-09 15:13 IST — PCIe DMA queues, MSI-X and reset recovery

### Repository comparison
- Previous checkpoint: 14:15 IST, Lesson 94; interview bank ended at Question 1066.
- Re-read live main: Lesson 94 present; Lesson 95 absent; bank tail 1066. Inspected progress, curriculum, lesson 94, driver engineering track and both READMEs.
- Added Lesson 95 and Questions 1067–1076. Source baseline v7.4-rc6 commit 292ac9b693fa0ccb541abb54c60a8507507ce364.

### Release/integration index (15:13 IST)
- Mainline: 7.4-rc6 (2026-12-06).
- Stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- 5.15.227 and 5.10.276 marked EOL.
- Latest kernel.org linux-next index: next-20261208 (2026-12-08); no next-20261209 snapshot visible.
- Sources: [kernel.org](https://www.kernel.org/) and [active release policy](https://www.kernel.org/releases.html).

### Briefing since 14:15
1. **Released/mainline index:** no newer kernel.org release/RC or stable/LTS version than the prior checkpoint.
2. **linux-next:** no newer snapshot indexed; next-20261208 remains latest.
3. **Linus mainline:** no newer PCIe/DMA merge with exact commit diff and maintainer rationale independently verified during this run.
4. **PCIe/IOMMU pull requests and lore:** targeted searches returned no new independently verifiable series in this interval. Previously recorded dma-buf shared-address RFC, AMD IOMMU v7.5 and RISC-V MSI remapping remain proposed/review; they are not released APIs.
5. **Stable/backport:** no new stable release observed. Mainline v7.4-rc6 APIs in this lesson must not be assumed present in older LTS trees without checking each target tree.

### Trend observations
- No new evidence-backed trend asserted in this interval. The previous review-stage IOMMU lifecycle and DMA-buf representation observations remain proposals, not accepted direction.
- PCIe multi-queue/MSI-X, IOMMU isolation and reset correctness are mature engineering concerns, not a new trend inferred from this single lesson.
- AI-assisted kernel engineering: no repeated maintainer evidence verified; no trend claim.

### Source archaeology and limits
- Pinned references: v7.4-rc6 PCI driver docs, MSI HOWTO, PCI error recovery, DMA API HOWTO/API, PCI MSI implementation, PCI error core, NVMe PCI driver and IOMMU DMA implementation.
- No local full upstream clone available for git log/blame or full merge-constituent audit. No new lore maintainer discussion was independently verified; absence of search results is not proof no discussion exists.
- Kernel.org release/index pages were checked. Do not treat proposals as merged/released.

### Engineering impact
- PCIe/NVMe: queue/tag/generation identity and endpoint DMA quiescence precede ring reuse.
- Networking: vector sharing, NAPI, affinity migration and backpressure influence tail latency.
- Audio/DSP: cyclic DMA period completion is not whole-ring quiescence; firmware timeout is not proof DMA stopped.
- SoC/accelerator: correlate requester identity, IOMMU domain, interconnect/firewall and DMA mapping timeline.

### Validation status
- Lesson labs are instructions only. No build, lspci, trace-cmd, QEMU, DMA API debug, AER/FLR, IOMMU fault injection, KUnit, kselftest, KASAN/KCSAN or hardware validation performed.
- Next: Lesson 96 — PCIe error containment, AER/DPC, surprise removal and recovery orchestration.


## Checkpoint 2026-12-09 16:17 IST — PCIe AER/DPC and surprise removal

### Repository comparison
- Previous checkpoint: 15:13 IST, Lesson 95; bank ended at Question 1076.
- Re-read live main: Lesson 95 present; Lesson 96 absent; bank tail 1076. Inspected Lesson 95, progress, curriculum, driver track and both READMEs.
- Added Lesson 96 and Questions 1077–1086. Pinned lesson source baseline to v7.4-rc6, commit `292ac9b693fa0ccb541abb54c60a8507507ce364`.

### Release and integration status (16:17 IST)
- Mainline: 7.4-rc6 (2026-12-06).
- Stable: 7.3.8 (2026-12-06).
- LTS: 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (2026-12-06).
- 5.15.227 and 5.10.276 marked EOL.
- Latest kernel.org indexed linux-next: next-20261208; no next-20261209 snapshot visible.
- Sources: [kernel.org](https://www.kernel.org/) and [release lifecycle](https://www.kernel.org/releases.html).

### Briefing since 15:13
1. **Released/mainline index:** no newer release/RC or stable/LTS point release indexed.
2. **linux-next:** next-20261208 remains the latest indexed snapshot.
3. **PCIe/AER/DPC mainline:** no new exact Linus merge/diff with maintainer rationale independently verified in this interval.
4. **PCIe/IOMMU review:** no new relevant series independently verified; previously noted DMA-buf and AMD/RISC-V IOMMU proposals remain proposed/review, not released functionality.
5. **AER documentation:** v7.4-rc6 AER HOWTO and PCI error recovery docs explicitly distinguish correctable, non-fatal and fatal handling; fatal channel recovery requires reset under the documented policy, while non-fatal recovery may proceed without reset if all affected drivers agree. This is documented framework behavior, not a new feature.

### Trend observations
- No new evidence-backed kernel development trend asserted since 15:13. AER/DPC, surprise removal and recovery orchestration are established reliability mechanisms; this lesson is curriculum progression, not trend evidence.
- Prior review-stage DMA-buf/IOMMU lifecycle themes remain proposals only.
- No repeated maintainer evidence for AI-assisted kernel engineering was verified; no trend claim.

### Source archaeology and limits
- Reviewed kernel.org current release index/lifecycle page and v7.4-rc6 PCI AER HOWTO/error-recovery documentation.
- Exact pinned source: `Documentation/PCI/pci-error-recovery.rst`, `Documentation/PCI/pcieaer-howto.rst`, `drivers/pci/pcie/`, `drivers/pci/pci.c` and `include/linux/pci.h`.
- No full local upstream clone for git log/blame or complete merge-constituent audit. No new lore maintainer thread was independently verified. Do not infer platform-specific DPC behavior or proprietary reset scope.

### Engineering impact
- NVMe/storage: request outcome may be ambiguous after link loss; exactly-once completion and safe disconnect/recovery are essential.
- Networking: freeze TX/RX/NAPI and preserve packet ownership while link and IRQ state recover.
- Audio/DSP: stop period callbacks, invalidate firmware epochs and prove shared DMA access has ceased before buffer reuse.
- Multifunction accelerator: coordinate shared reset engines, sibling functions and IOMMU/PASID state.
- SoC Root Complex: firmware-first error reporting and host-controller recovery can change what the endpoint driver observes; platform evidence is required.

### Validation status
- Labs are instructions only. No source checkout/build, lspci, QEMU, AER/DPC injection, FLR, hot-unplug, DMA API debug, KUnit, kselftest, KASAN/KCSAN or physical hardware validation performed.
- Next: Lesson 97 — PCIe Root Complex/platform integration, firmware-first error handling and host-controller recovery.


---

## Checkpoint — 2026-12-09 17:12 IST (Lesson 97: PCIe Root Complex and host-controller integration)

### Release and tree state

- [kernel.org](https://www.kernel.org/) still lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), and LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). The index marks **5.15.227** and **5.10.276** EOL (2026-12-01). The [release lifecycle page](https://www.kernel.org/releases.html) explains mainline RC versus stable/LTS semantics.
- Latest official linux-next index: **next-20261208** (2026-12-08). No next-20261209 snapshot was listed when checked.
- Linus mainline mirror: latest inspected commit [b83b037f934ea2bca81cc159e11e6814bb435ac7](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7), merge `ternary-nospec`, committed 2026-12-08 18:18:20 UTC. The 20-commit history contains no commit newer than this; it predates the prior 16:17 IST checkpoint. **No new mainline merge delta since that checkpoint was verified.**

### 3–8 item upstream briefing

1. **No new mainline delta since 16:17 IST:** the current mirror head remains `b83b037f...`; the nospec helper series and surrounding fd-type hardening were already present before the previous checkpoint. Do not re-report as newly merged.
2. **Released/indexed state unchanged:** mainline 7.4-rc6, stable 7.3.8 and the four current LTS point releases above remain the official index state.
3. **linux-next unchanged:** next-20261208 remains the latest indexed integration snapshot; it is not a released kernel.
4. **Proposed/review — host bridge/ECAM removal lifetime:** [PCI/ACPI v3 patch 12/13](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/20795.html), posted 2026-12-07. The author documents a root-bus initial-reference/release-callback problem, stale host bridge windows on re-add, ECAM invalidation while config accesses are in flight, resource-tree detachment and SR-IOV PF/VF reference lifetime. It proposes separating synchronous invalidation/resource removal from final backing-object release. This is review material, not merged behavior.
5. **Proposed/review — native DPC ownership:** [v3 series cover letter](https://lists.openwall.net/linux-kernel/2026/11/18/2976) proposes `host_bridge->native_dpc` as the single Linux DPC ownership decision, avoiding an accidental dependency on AER driver/MSI availability while respecting firmware control negotiation. It is not assumed to be in v7.4-rc6.
6. **Merged/documented baseline — host-controller design guide:** the PCI host-controller driver guide is present in the v7.4 documentation. It documents Host Bridge/Root Port distinction, firmware discovery, DT resource description, generic ECAM and reuse of DesignWare/Cadence infrastructure. This is documentation in the source baseline, not a newly merged feature in this checkpoint.

### Evidence-backed observations (trend versus single change)

- **Host-bridge teardown is a multi-object lifetime problem — evidence-backed design observation, not a new trend claim.** The Dec 7 review series identifies bus references, ECAM configuration objects, resource-tree nodes, in-flight config accesses and SR-IOV VF/PF links as independent lifetime edges. Validate final merged code before depending on its proposed API changes.
- **Firmware ownership must be explicit — review-stage evidence.** The DPC ownership series discusses ACPI `_OSC`, AER and DPC control as related but distinct decisions. Do not infer native service ownership from the presence of a capability alone.
- **Translation and interrupt plumbing are independent bring-up milestones — documented architecture.** Host-controller documentation distinguishes config access, outbound/inbound windows, INTx and MSI/MSI-X. Enumeration success does not establish correct DMA or MSI operation.
- **Driver reuse is an upstream maintainability strategy — documented maintainer guidance.** Generic ECAM or common IP cores reduce duplicated config/ATU/MSI logic; new custom code needs a demonstrable hardware difference.

### Source archaeology and limitations

- Read the pinned v7.4-rc6 host-controller, ACPI PCI, PCI core, ECAM and DesignWare source paths and the current kernel host-controller documentation.
- Inspected Linus's GitHub mirror commit history (20 commits) and the exact Dec 7 ECAM/host-bridge patch diff/rationale. The patch explains why `pci_remove_root_bus()`/initial reference handling, synchronous invalidation, resource detachment and final release cannot be collapsed into one free operation.
- Read the DPC ownership v3 cover letter. It is proposed/review only.
- No full local upstream clone; no git blame. The mainline history was obtained through the GitHub mirror, not a direct local git checkout. The linux-next index confirms the snapshot name but no per-patch inclusion is claimed.

### Engineering impact

- SoC integration: sequence supplier clocks/regulators/resets/PHY before controller register access; defer cleanly if providers are unavailable.
- PCI resource mapping: audit `ranges` and `dma-ranges` independently; CPU BAR MMIO and endpoint DMA use different directions/address domains.
- MSI: trace the RC MSI write/parent IRQ/IRQ domain independently of endpoint MSI-X table programming.
- Error handling: establish native versus firmware-first AER/DPC ownership before touching service registers.
- Remove/reprobe: keep config object, bus and resource lifetimes valid until old readers and child buses release their references.

### Validation status

- Lesson 97 labs are instructions only. No DT schema check, build, QEMU, `lspci`, config-space transaction, MSI, IOMMU, PM, remove/reprobe, KUnit, kselftest or physical SoC PCIe test was run.
- No test result or hardware behavior is claimed. Next: Lesson 98 — USB host/device controller architecture, xHCI rings/TRBs, DMA, interrupts and reset/recovery.




## Checkpoint 2026-12-09 18:18 IST — Lesson 98 (USB/xHCI)

### Release and integration status

- [kernel.org release index](https://www.kernel.org/) checked 2026-12-09: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). **5.15.227** and **5.10.276** are marked EOL in the index.
- Latest listed integration snapshot: **linux-next next-20261208** (2026-12-08). This is the same snapshot recorded at the previous 17:12 IST checkpoint; no newer snapshot is listed by kernel.org at this check.
- Mainline release tag remains 7.4-rc6. No newer USB/xHCI mainline merge commit or tagged release delta was independently verified during this interval. The search for recent USB/xHCI subsystem discussion did not return a sufficiently verifiable new series/commit; no change is invented.

### Material delta since 17:12 IST

**No material upstream delta verified.** Do not re-label the previously recorded PCI/ACPI host bridge lifetime or DPC ownership proposals as new. Those remain proposed/review evidence only. No new xHCI feature is asserted to be merged, linux-next-only or released in this checkpoint.

### Lesson 98 source baseline and engineering focus

- Lesson: [USB Host/Device Controllers, xHCI Rings, TRBs, DMA and Recovery](lessons/00-foundations/lesson-98-usb-xhci-rings-trbs-dma-interrupts-recovery.md).
- Implementation baseline is pinned to **v7.4-rc6**: USB core URB path, HCD core, xHCI ring/event processing, xHCI memory, DWC3, USB audio and DMA API documentation.
- The lesson separates command/transfer/event ring producers and consumers; cycle-bit protocol from CPU locking; coherent descriptor memory from streaming payload mappings; cancellation from hardware quiescence; and host-controller role from gadget/UDC role.
- Source archaeology instructions use git log/blame on xhci-ring.c, xhci.c and USB URB core. A local full upstream clone and blame were not available in this run; no commit-history rationale is fabricated.

### Trend observations (carry-forward, not new claims)

1. **Driver lifetime/resource ownership — recurring engineering theme, high confidence from prior checkpoints.** Prior independent USB, DMA, networking and TEE fixes remain evidence; this run adds a teaching synthesis, not a new upstream trend observation.
2. **AI-assisted bug discovery — emerging workflow, not a kernel feature.** Previously recorded maintainer references to generated reports and KUnit remain unchanged; no new evidence was verified in this interval.

### Briefing

There are zero new verified upstream changes to brief for this interval. The release table and linux-next snapshot are refreshed against kernel.org; the lesson proceeds because the curriculum checkpoint was already explicitly Lesson 98. Proposed/review work remains labelled separately.

### Validation and gaps

- Lesson 98 labs are instructions only. No xHCI build, module build, usbmon capture, URB stress, controller reset, role switch, USB audio test, KUnit, kselftest or physical USB/SoC experiment was run.
- Recent USB subsystem PR/lore delta and exact Linus merge-head SHA were not independently established in this interval. Recheck on the next run rather than infer from an empty search result.
- Next curriculum focus: Lesson 99 — USB gadget/UDC and DWC3 dual-role lifecycle, endpoint request queues, EP0 control transfers, role-switch coordination, PHY/PM and teardown, unless repository/upstream inspection finds a higher-priority gap.


## Checkpoint — 2026-12-09 19:15 IST

**Comparison baseline:** previous authoritative checkpoint 2026-12-09 18:18 IST (Lesson 98, linux-next next-20261208).

### Release and integration status
- kernel.org current index: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (all listed 2026-12-06).
- linux-next remains **next-20261208** (2026-12-08); no newer snapshot shown by the official index.
- 5.15.227 and 5.10.276 are marked EOL by kernel.org.
- Source baseline for Lesson 99 remains v7.4-rc6; proposed/review work is not treated as released behavior.

### Mainline changes since the prior checkpoint
1. **Merged mainline — EROFS remount and metadata safety fixes:** [merge a881f0a88e12fc971c84ea699875540ecc3681e0](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0), containing [fsoffset alignment and metadata bounds fix c9f1f6a547f699016bbe3425ea34828b042139c7](https://github.com/torvalds/linux/commit/c9f1f6a547f699016bbe3425ea34828b042139c7). The commit message documents an out-of-bounds metadata-read reproduction on block-backed mounts and validation of offset/alignment before mapping/copying. This is a VFS/filesystem safety change, not USB functionality; it is relevant to the curriculum's failure-first validation practice. Backport suitability must be judged against the introducing commit and dependent helpers; regression validation should cover aligned/unaligned offsets, remount option preservation and KASAN.
2. **Merged mainline — no new USB gadget/UDC/DWC3 merge identified** in the inspected recent Linus history. Do not claim gadget behavior changed in this interval.
3. **Merged mainline, already visible in previous checkpoint's history but now re-confirmed:** [ternary-nospec merge b83b037f934ea2bca81cc159e11e6814bb435ac7](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7). The merge adds data-dependency helpers to mitigate speculative type confusion at file-operation checks; commit rationale warns that inputs must themselves be data dependencies. It is not a USB change and is not a new delta since 18:18.
4. **Merged mainline — tracing fixes:** [probes fixes merge cdbff996b9c6c0da838ae123222f7454a4888001](https://github.com/torvalds/linux/commit/cdbff996b9c6c0da838ae123222f7454a4888001), including a uprobe SRCU lease/timer ordering fix. Not a USB change and not promoted as a new USB trend.
5. **Merged mainline — wireless restart behavior:** [ath10 restart/disconnect change 13781efe819fdb9a5f5b786f7711214566dde6f0](https://github.com/torvalds/linux/commit/13781efe819fdb9a5f5b786f7711214566dde6f0). Commit evidence describes stale MAC sequence state after firmware restart; narrowly hardware-specific and not evidence of a general firmware-recovery trend.
6. **Merged mainline — build hygiene:** [myri10ge arm64 initialization fix 36727e33dc6a7655d52370afb22696a0b418d70c](https://github.com/torvalds/linux/commit/36727e33dc6a7655d52370afb22696a0b418d70c). Commit records a compiler-diagnosed uninitialized stack element; useful as a cross-architecture build lesson, not USB functionality.

### Proposed/review and linux-next
- No new USB gadget/UDC/DWC3 patch series with an independently verified exact review thread was identified in this interval. Do not invent a proposal.
- linux-next snapshot unchanged at next-20261208; no USB behavior is called released solely because it may exist in an uninspected branch.
- No fresh subsystem PR/lore evidence sufficient to claim a USB gadget trend was established in this run.

### Trend observations (evidence threshold)
- **No new USB gadget trend established.** One run with no relevant USB merge is not a trend.
- **Reliability work continues to emphasize lifetime and bounds proofs across unrelated subsystems:** EROFS validates offsets before metadata access; uprobes fix timer/SRCU lease expiry ordering. These are separate changes, not one subsystem trend.
- **Cross-architecture build coverage remains valuable:** the myri10ge fix was exposed by an arm64 build and compiler warning, but one commit is a lesson, not a repeated trend.
- **AI-assisted kernel engineering:** no new maintainer-backed evidence in this checkpoint. Do not treat an LLM-related commit message elsewhere as a broad trend without repeated evidence.

### Lesson 99 curriculum link
[Lesson 99 — USB Gadget Framework, UDC and DWC3 Dual-Role Lifecycle](lessons/00-foundations/lesson-99-usb-gadget-udc-dwc3-dual-role-lifecycle.md) is an instructional continuation based on v7.4-rc6. It covers configfs composition, composite/UDC boundaries, EP0 stages, endpoint request ownership, DWC3 role switching, PHY/PM integration and teardown. No gadget bind, build, usbmon, KUnit, kselftest or hardware test was run.

## Checkpoint — 2026-12-09 20:14 IST

**Comparison baseline:** 2026-12-09 19:15 IST (Lesson 99; kernel.org linux-next next-20261208).

### Release and branch status
- Official kernel.org index still lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208** (2026-12-08). No newer snapshot was shown.
- 5.15.227 and 5.10.276 remain marked EOL.
- GitHub's latest inspected Linus history still ends at the previously recorded b83b037f934ea2bca81cc159e11e6814bb435ac7 (ternary-nospec merge); no newer mainline merge was verified since 19:15. Earlier EROFS/probes/build fixes are not new deltas.

### USB Type-C / PD review activity since 19:15
1. **Proposed/review — UCSI silent PPM completion recovery:** [PATCH v4, 2026-12-09 05:43 UTC, “recover from silent PPM completion in sync_control”](https://lore-kernel.gnuweeb.org/linux-usb/). Proposal, not released behavior. It highlights the distinction between firmware command completion and OS observation of the expected notification. Impact: UCSI command wait/recovery and transport event path; validate lost/late notification, timeout and concurrent remove.
2. **Proposed/review — UCSI ACPI use-after-free on remove:** [PATCH v4 series, 2026-12-09 01:45 UTC](https://lore-kernel.gnuweeb.org/linux-usb/). Review-stage lifetime work around ACPI transport teardown. Validate repeated bind/unbind, pending notification, timeout and KASAN/KCSAN/lockdep. Do not assume v7.4-rc6 includes it.
3. **Proposed/review — Cadence USB3 fast OTG timing after power-lost resume:** [PATCH v2, 2026-12-09 05:47 UTC](https://lore-kernel.gnuweeb.org/linux-usb/). Narrow controller/platform PM behavior, not generic Type-C policy.
4. **Proposed/review — UCSI connector/alternate-mode state:** [recent UCSI review topics](https://lore-kernel.gnuweeb.org/linux-usb/topics_new.html) include connector-update ordering, silent completion and ACPI removal lifetime.
5. **Proposed/review — TCPC/TCPM safety and power integration:** recent topics include TCPCI BC1.2 current reporting, alert registration order, TCPM array bounds and suspend IRQ handling.

### Mainline / linux-next classification
- **Merged mainline:** no new USB Type-C/TCPM/UCSI merge verified in the interval. Latest inspected Linus history unchanged from previous checkpoint.
- **linux-next:** official latest snapshot remains next-20261208; above patch subjects are not proof of inclusion.
- **Released/stable:** kernel.org versions above; no proposal is represented as released functionality.

### Evidence-backed trend observations
- **Trend 1 — UCSI command/event and teardown lifetime:** independent review threads address silent PPM completion and ACPI remove use-after-free. Repeated evidence supports a subsystem reliability focus on command completion/notification ordering and transport lifetime.
- **Trend 2 — connector policy spans more than role switching:** TCPCI/TCPM review subjects cover current-limit reporting, IRQ ordering, bounds checks and PM. These expose integration risks across power reporting, event delivery and suspend.
- **Trend 3 — power-loss resume requires controller-specific restoration:** the Cadence OTG timing proposal and earlier Type-C/TCPC resume/IRQ topics show generic role state does not guarantee controller/PHY restoration.
- **AI-assisted kernel engineering:** no new maintainer-backed evidence in this interval; no trend claimed.

### Lesson 100 curriculum link
[Lesson 100 — USB Type-C, USB Power Delivery, UCSI, TCPM and Connector Policy](lessons/00-foundations/lesson-100-usb-typec-power-delivery-ucsi-tcpm-policy-and-recovery.md). Source baseline v7.4-rc6. Review activity is clearly labeled proposed/review; no PD analyzer, TCPC, VBUS, role-swap, build, KUnit or hardware validation was executed.

## Checkpoint — 2026-12-09 21:12 IST

**Compared with:** 2026-12-09 20:14 IST (Lesson 100; linux-next next-20261208).

### Release status
- kernel.org currently lists mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208**. No newer snapshot was visible at this check. [Official index](https://www.kernel.org/).
- 5.15.227 and 5.10.276 are marked EOL.

### Upstream briefing
1. **Proposed/review — USB4 platform NHI v4 series (14 patches):** [cover letter and thread](https://lore.jethome.com/lkml/20261209061910.GD210128%40black.igk.intel.com/T/), posted Dec 5 and active through Dec 9. The series argues that the current framework couples core, PCI NHI and Intel ICM in one PCI-dependent module; newer ARM64 SoCs may expose an ACPI platform NHI. Proposed changes decouple core from PCI, make PCI NHI/ICM optional and add platform NHI. Not merged/released based on evidence inspected.
2. **Proposed/review — PCI NHI opt-in:** [patch 9/14](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14281.html) describes moving PCI NHI/ICM into a separately selected module. Hardware impact: SoCs without PCI-attached routers need not carry that transport. Compatibility risk: module dependencies, symbol exports, init/exit order and users of internal APIs.
3. **Proposed/review — error unwind and initialization ordering:** cover letter describes probe race/unwind work. Validate every failure point after resource acquisition, IRQ setup and before domain publication; use fault injection and repeated bind/unbind.
4. **Proposed/review — link training/disconnect behavior:** series overview includes timeout and dynamic disconnect handling. Regression risks include delayed enumeration, false disconnect, stale router state and retry loops.
5. **Merged mainline — USB4/Thunderbolt fixes for v7.4-rc5:** [commit 730acad0b8](https://github.com/torvalds/linux/commit/730acad0b8) fixes XDomain property response, infinite retry on ERROR_NOT_READY and premature port removal when component_add fails. Commit says changes were in linux-next without reported issues before merge. Validate XDomain retry termination and component lifetime. This is distinct from the proposed platform-NHI architecture.
6. **Merged mainline — security helper series:** [ternary-nospec merge b83b037f934ea2bca81cc159e11e6814bb435ac7](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7). Adds data-dependent selection helpers to mitigate speculative type confusion in fd/private_data checks, with x86 CMOV and arm64 CSEL/CSDB implementations. Not USB4 functionality; relevant to security engineering and architecture-specific validation.
7. **Merged mainline — tracing/probes and filesystem fixes:** [probes fixes cdbff996](https://github.com/torvalds/linux/commit/cdbff996b9c6c0da838ae123222f7454a4888001) and [EROFS fixes a881f0a8](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0). These address SRCU lease/timer ordering and metadata offset/remount safety, respectively; unrelated to USB4.

### Evidence-backed trend observations
- **Trend 1 — USB4 host-controller transport diversity:** the platform-NHI series is repeated architectural evidence within a coherent 14-patch proposal and maintainer discussion, not yet a merged trend in released kernels. If accepted, it broadens USB4 host integration beyond PCI NHI.
- **Trend 2 — asynchronous topology/lifetime hardening:** the merged Thunderbolt fixes cover retry termination, XDomain property response and component lifetime. Alongside proposed NHI unwind changes, this warrants targeted disconnect/retry/remove stress, but does not justify claiming a general subsystem-wide trend yet.
- **Trend 3 — speculative type confusion defenses:** the merged ternary-nospec helper and multiple call-site conversions demonstrate a coherent security change across core, networking and architecture code. Inputs must themselves be data dependencies; the helper is not a generic fix for arbitrary control-dependent conditions.
- **AI-assisted kernel engineering:** no new maintainer-backed trend evidence established in this checkpoint.

### Lesson 101 link and validation
[Lesson 101 — USB4/Thunderbolt routers, tunnels and platform NHI](lessons/00-foundations/lesson-101-usb4-thunderbolt-router-tunnels-platform-nhi.md). Source baseline v7.4-rc6. Labs documented only; no build, Thunderbolt enumeration, USB4 tunnel, PCIe hotplug, DP, IOMMU, KUnit, kselftest or hardware test performed.


## Checkpoint — 2026-12-09 22:12 IST

Compared with 21:12 IST (Lesson 101; kernel.org linux-next next-20261208).

### Release status
Fresh kernel.org index still lists mainline 7.4-rc6 (2026-12-06), stable 7.3.8, LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194 and linux-next next-20261208 (2026-12-08). 5.15.227 and 5.10.276 are EOL. [Official index](https://www.kernel.org/). No newer snapshot was visible. Latest Linus merge history could not be independently advanced beyond the previously recorded b83b037f934ea2bca81cc159e11e6814bb435ac7 and Thunderbolt merge 730acad0b83d; no new mainline USB4 merge is claimed.

### Upstream briefing
1. **Proposed/review — USB4 host-router UUID v3, Dec 7:** [patch v3](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/18879.html). UID-derived host UUID may not be unique; peers can mistake each other for a loop and fail lane bonding. Proposal randomizes UUID for USB4 host routers not managed by ICM. sysfs unique_id and thunderbolt-net MAC derived from Domain UUID consequently change each domain probe. Not merged/released in this checkpoint.
2. **Proposed/review — platform NHI v4, 14 patches:** [cover letter](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14278.html). Separates core from PCI NHI/ICM, adds platform NHI, narrows exports, consolidates teardown and proposes always-on wake IRQ handling.
3. **Proposed/review — lane link-up timeout:** [patch 12](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14290.html) reports retimer/equalization delays and proposes a longer lane-up wait.
4. **Proposed/review — separate unplugged and link-up waits:** [patch 13](https://lkml.indiana.edu/hypermail/linux/kernel/2612.0/14284.html) proposes shorter unplugged detection and longer training wait. Empirical values are not USB4 specification limits.
5. **Released/stable — PCIe adapter Detect precondition:** [commit 69a7b98770b7e80deec0465d97710611a0e51774](https://github.com/torvalds/linux/commit/69a7b98770b7e80deec0465d97710611a0e51774) checks upstream/downstream PCIe adapter state before tunnel setup. Check availability in each target branch.
6. **Historical rationale:** [2020 ICM router-operation proxy discussion](https://lkml.indiana.edu/hypermail/linux/kernel/2011.2/06219.html) documents firmware-owned router operations and asynchronous NVM-auth response ordering; direct register access can race firmware.

### Classification and implications
- Merged mainline: no new USB4 merge independently verified since 21:12.
- linux-next: latest official snapshot remains next-20261208; review patches are not evidence of inclusion.
- Proposed/review: UUID v3 and platform-NHI v4/timing changes above.
- Released/stable: PCIe adapter Detect precondition above.
- Backport risks: UUID changes sysfs/network identity; NHI split affects Kconfig, modules, exported symbols and init/exit; timeout tuning risks false disconnect or excess recovery latency.

### Evidence-backed observations
- Identity correctness affects fabric topology: UUID v1/v2/v3 discussion documents host-to-host loop detection and lane-bonding failure; proposal remains under review.
- Platform-NHI proposal repeatedly separates PCI-specific transport from core and narrows exported internals; coherent proposal evidence, not proof of acceptance.
- Link training and unplugged detection have distinct timing phases; validate across retimers, resume paths and partners rather than applying a blanket delay.
- AI-assisted kernel engineering: no maintainer-backed new evidence; no trend claimed.

### Lesson 102
[USB4 Connection Manager: Router Discovery, Authorization, Control Transactions, Tunnel Allocation and Recovery](lessons/00-foundations/lesson-102-usb4-connection-manager-router-discovery-authorization-tunnel-recovery.md). Baseline v7.4-rc6. Covers software CM/ICM, topology, identity/authorization, async transaction generation, tunnel path setup, PCIe readiness and disconnect/reset. Labs documented only; no build, tunnel, PCIe, IOMMU, KUnit, kselftest or hardware test run.


## Checkpoint — 2026-12-09 23:19 IST

**Compared with:** 2026-12-09 22:12 IST (Lesson 102; latest recorded linux-next next-20261208).

### Release and integration status
- Fresh kernel.org index still reports mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208**. The index marks 5.15.227 and 5.10.276 EOL. [Official kernel.org index](https://www.kernel.org/).
- No newer linux-next snapshot was visible at this check.
- The repository's previous checkpoint records the latest independently inspected Linus merge history. This run did not independently establish a newer Linus mainline merge SHA or a new USB4 bandwidth-allocation merge; no new commit is invented or inferred from the lesson topic.

### Upstream briefing
1. **Released/mainline baseline — v7.4-rc6 Thunderbolt implementation:** inspect [drivers/thunderbolt](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt), especially tunnel/path/CM code. This is the implementation baseline for Lesson 103, not a new merge since 22:12.
2. **Proposed/review — platform NHI v4:** remains the prior checkpoint's proposal; no acceptance or release is inferred.
3. **Proposed/review — host-router UUID v3:** remains review-stage evidence from the prior checkpoint; not treated as merged.
4. **Proposed/review — link-training/unplugged timing separation:** remains review-stage; empirical timing values must not be treated as protocol-wide constants.
5. **Merged mainline — previously recorded Thunderbolt lifecycle fixes:** XDomain response, ERROR_NOT_READY retry termination and component lifetime remain relevant historical mainline evidence, not a new change in this interval.
6. **No material new USB4 delta verified:** no new bandwidth arbitration, fairness or tunnel-admission commit/review series was independently confirmed during this run.

### Trend observations and engineering interpretation
- **Resource graph, not scalar bandwidth:** the architecture requires reasoning about multiple hops, directions and shared adapters. This is a design implication of router/path/tunnel topology, not evidence that Linux v7.4-rc6 exposes a generic public bandwidth allocator.
- **Reservation versus throughput:** configured tunnel capacity and measured application throughput are distinct quantities. This is a measurement/validation principle, not a newly merged kernel feature.
- **Cross-subsystem QoS:** USB3 audio, DP and PCIe storage may contend in shared fabric and SoC resources. Validate with synchronized measurements; do not claim a universal fairness policy from generic tunnel code.
- **AI-assisted kernel engineering:** no new maintainer-backed evidence established in this interval; no trend claimed.

### Lesson 103 and validation
[Lesson 103 — USB4 Bandwidth Allocation, Tunnel Resource Arbitration and QoS](lessons/00-foundations/lesson-103-usb4-bandwidth-allocation-tunnel-resource-arbitration.md). It provides a userspace C model for per-edge/per-direction admission, a concurrency and rollback analysis, protocol-specific demand discussion and SoC interconnect experiments. The sample was not compiled/run; no USB4/DP/PCIe/USB3 hardware test, kernel build, KUnit, kselftest, IOMMU injection or benchmark is claimed.

### Gaps
- No local full Linux git clone or git-blame run was available in this automation environment; pinned source links and repository history references are provided for reproducible archaeology.
- No new subsystem pull request or lore discussion with evidence of bandwidth-arbitration changes was verified. The previous review-stage items remain classified as such.


## Checkpoint — 2026-12-10 00:11 IST

**Compared with:** 2026-12-09 23:19 IST (Lesson 103; official linux-next next-20261208).

### Release and integration status
- kernel.org still lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208** (2026-12-08). No newer official linux-next snapshot was visible at this check. 5.15.227 and 5.10.276 are EOL. [Official release index](https://www.kernel.org/).
- Linus mainline mirror history now explicitly shows the recent merges: [ternary-nospec merge b83b037f934ea2bca81cc159e11e6814bb435ac7](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/b83b037f934ea2bca81cc159e11e6814bb435ac7), [EROFS fixes merge a881f0a88e12fc971c84ea699875540ecc3681e0](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/a881f0a88e12fc971c84ea699875540ecc3681e0), and [probes fixes merge cdbff996b9c6c0da838ae123222f7454a4888001](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/cdbff996b9c6c0da838ae123222f7454a4888001). These are merged mainline, not necessarily released stable functionality.
- A dated Google Git mirror snapshot reports mainline tree at b83b037 and no later USB4 merge in the inspected interval. This is a mirror snapshot, not a substitute for fetching the full local git history. [Mainline log mirror](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/).

### Concise upstream briefing
1. **Merged mainline — speculative type-confusion hardening:** b83b037 merges ternary-nospec helpers; the merge rationale describes converting control speculation into data dependencies, with call-site examples around file/private_data type checks. Review architecture-specific x86 CMOV and arm64 CSEL/CSDB implementations and validate compiler/architecture behavior. This is a security development, not a USB4 feature.
2. **Merged mainline — EROFS fixes:** a881f0a merges fixes including metadata-offset alignment/read safety and remount option handling. Relevant to filesystem robustness; unrelated to USB4.
3. **Merged mainline — probes fixes:** cdbff996 merges tracing/probe fixes. Relevant to observability and instrumentation lifetime, but no Thunderbolt-specific tracing feature is claimed.
4. **Released baseline — USB4 debug/test configuration:** v7.4-rc6 Thunderbolt Kconfig contains optional dangerous debugfs configuration-space write and lane-margining support, KUnit tests and a DMA loopback test driver. These are config-gated validation facilities, not generic production interfaces. [Pinned Kconfig](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/thunderbolt/Kconfig).
5. **Proposed/review — platform NHI v4, UUID v3 and link-training timing:** remain from prior checkpoints; no evidence here establishes merge/release. Do not use proposed timing values as protocol limits.
6. **No material new USB4 observability/performance merge verified:** no new USB4 tracepoint, generic bandwidth arbitration, or maintainer-backed tracing series was independently confirmed in this interval.

### Evidence-backed trend observations
- **Security hardening across call sites:** the ternary-nospec series spans common helpers and architecture implementations plus filesystem/networking call sites. This is a coherent merged change; validate both semantics and generated code on x86 and arm64. [Merge evidence](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/b83b037f934ea2bca81cc159e11e6814bb435ac7).
- **Observability should be layered and config-aware:** generic tracefs/ftrace and Thunderbolt-specific debug facilities have different availability and risk profiles. This is a documented interface fact and engineering interpretation, not evidence of a newly added USB4 trace ABI.
- **Fault-injection maturity:** Thunderbolt Kconfig exposes KUnit and optional DMA loopback test support, while generic kernel fault-injection and sanitizers provide additional validation. Availability does not mean the current machine has these configs enabled or that tests were executed.
- **AI-assisted kernel engineering:** no new maintainer-backed evidence in this interval; no trend claimed.

### Lesson 104 and validation
[Lesson 104 — USB4/Thunderbolt Observability, Performance Characterization and Fault-Injection Validation](lessons/00-foundations/lesson-104-usb4-observability-performance-characterization-fault-injection.md). Covers trace discovery, dynamic ftrace/debug, sysfs/debugfs boundaries, cross-layer timeline, statistical performance analysis, audio/NVMe coexistence diagnosis, reset/hot-unplug/PM and test strategy. No trace capture, benchmark, kernel build, KUnit, kselftest, sanitizer or hardware test was performed.

### Source and archaeology limitations
- Repository file inspection and lesson sequencing were performed through GitHub contents API on main. A local clone, git log and git blame were not available in this run; lesson provides pinned v7.4-rc6 source links and explicit archaeology steps.
- Current upstream status was checked through kernel.org and a read-only mainline Git mirror; no claim of exhaustive subsystem PR/lore coverage is made. No new USB4 review thread with verified material change was found for this short interval.



## Checkpoint — 2026-12-10 01:16 IST (Lesson 105)

Compared with the previous checkpoint at 00:11 IST, which recorded Linux v7.4-rc6 and official linux-next next-20261208.

### Release / integration status

- Official kernel.org archive currently surfaced mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261208**. [Official archive](https://cdn.kernel.org/).
- A third-party release index reports next-20261209, but the official kernel.org result still shows next-20261208. Treat next-20261209 as unverified, not an official checkpoint.
- No fresh Linus merge SHA, new USB4-specific merge, or security-related Thunderbolt pull request was independently verified in this run. Previously recorded mainline commits are historical context, not new delta.
- Mainline/released baseline for this lesson: [Linux v7.4-rc6 Thunderbolt documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst), [Thunderbolt drivers](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/thunderbolt), and [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst).

### Concise upstream briefing

1. **Released/documented — authorization and deauthorization:** Thunderbolt admin documentation describes per-device authorization. Deauthorization can tear down the PCIe tunnel and effectively trigger PCI hot-remove. Storage devices may lose access; application/filesystem quiescence matters. [Pinned v7.4-rc6 documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst).
2. **Released/documented — IOMMU DMA protection:** the documentation exposes domain-level `iommu_dma_protection` status on supported platforms and explains that IOMMU protection constrains DMA to driver-allocated/mapped regions. This is not device authentication or a guarantee against all endpoint/driver attacks.
3. **Released/documented — policy automation example:** documentation shows a udev example for auto-authorization when DMA protection is reported. It is an example, not a universal recommendation; platform topology, trust assumptions and user policy still matter.
4. **Mainline source baseline — PCI/IOMMU/DMA:** use v7.4-rc6 Thunderbolt, PCI and IOMMU source to audit requester identity, groups, mappings and teardown. No new commit is claimed solely because this lesson studies those paths.
5. **Proposed/review:** no new Thunderbolt security patch series was independently confirmed for this checkpoint. Prior UUID/platform-NHI proposals remain in their earlier classifications and are not counted as new changes.
6. **linux-next:** official index still surfaced next-20261208; no security-related USB4 delta from a newer official snapshot was verified.

### Evidence-backed trend observations

- **Policy and confinement are orthogonal:** documented authorization state controls whether the device/tunnel is enabled; IOMMU translation controls DMA reachability. This is an architectural distinction supported by the admin guide, not a new trend claim.
- **Topology determines isolation granularity:** PCIe requester IDs, bridges, aliases and ACS/IOMMU group behavior determine whether functions can be isolated independently. Validate the actual platform rather than assuming one function per domain.
- **Revocation is a lifetime protocol:** deauthorization/hot-remove must coordinate outstanding I/O, DMA, IRQs and filesystem/storage state. This is an engineering consequence of documented PCIe tunnel removal and DMA ownership rules.
- **No AI-assisted kernel engineering trend update:** no new maintainer-backed evidence was established in this run.

### Lesson 105 and validation

[Lesson 105 — USB4/Thunderbolt Security, DMA Isolation, Authorization and Threat Modeling](lessons/00-foundations/lesson-105-usb4-thunderbolt-security-dma-isolation-authorization-threat-modeling.md). Questions 1167–1176 added. Labs are read-only inspection and userspace logic models. No compilation, execution, physical DMA/IOMMU attack, hot-unplug, reset, KUnit, kselftest, KASAN or KCSAN result is claimed.



### Mainline history addendum — 2026-12-10 01:16 IST

A fresh mirror of Linus's mainline log was inspected after the initial checkpoint update. It shows the following merged mainline activity; these are not USB4 changes, and none is presented as a USB4 security feature:

1. **Merged mainline — ternary nospec helpers:** [b83b037f934ea2bca81cc159e11e6814bb435ac7](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7). The merge adds architecture implementations of `ternary_nospec()` and `ternary_nospec_eq()`, with x86 conditional-move and arm64 conditional-select sequences, and converts selected fd-type checks. Motivation in Linus's merge message: avoid speculative type confusion with data dependencies and avoid an assumed generic performance penalty. Call sites include file/fd validation paths. Driver implication: do not cargo-cult the helper; the merge message explicitly warns that inputs must themselves be data dependencies. Backport only with the helper and architecture support appropriate to the target tree; validate generated code and speculation assumptions.
2. **Merged mainline — EROFS 7.4-rc7 fixes:** [a881f0a88e12fc971c84ea699875540ecc3681e0](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0). The merge validates fsoffset alignment and adjusts metadata-read bounds, preserves unspecified remount options and rejects enabling inode sharing during remount to avoid a NULL dereference. Impact is filesystem/parser robustness, not USB4. Backporting individual hunks requires matching EROFS structures/helpers; test malformed offsets, remount option preservation and error paths.
3. **Merged mainline — probes fixes:** [cdbff996b9c6c0da838ae123222f7454a4888001](https://github.com/torvalds/linux/commit/cdbff996b9c6c0da838ae123222f7454a4888001). The kprobe jump-range test changes an inclusive upper bound to a half-open range. Uprobe return-instance timer handling adds ordering and avoids repeatedly postponing an already pending timer, preventing nested return probes from indefinitely delaying SRCU lease expiry. This is directly relevant to observability tooling used in Lesson 104: probe unregister/lifetime and instrumentation reliability. Backport with care around timer/RCU context and exact source version; validate nested return probes and unregister stress.
4. **Merged mainline — BPF fixes:** [f675d60](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/f675d60) is identified as a BPF fixes merge in the mainline log; the short SHA was not expanded to a verified full commit in this run, so no detailed behavioral claim is made.

### Classification correction

The release status and absence of a USB4 security-specific merge remain unchanged. The earlier statement that no fresh Linus merge SHA was independently verified is superseded by this addendum: the mirror log and GitHub commit diffs above were inspected. These commits are **merged mainline**, not necessarily in a released stable kernel yet. Official kernel.org currently surfaced v7.4-rc6 and linux-next next-20261208; no newer official linux-next snapshot was confirmed. A third-party listing of next-20261209 is not promoted to official status.

### Trend confidence

These individual merges are changes, not automatically trends. The nospec merge is evidence of continued hardening against speculative type confusion; the probes merge is evidence of continued attention to probe lifetime and timer/RCU correctness. More releases and maintainer discussion are needed before calling either a multi-release trend. No new USB4-specific trend is claimed.


## Checkpoint — 2026-12-10 02:16 IST (Lesson 106)

Compared with the previous dated checkpoint at 01:16 IST.

### Release and integration status
- **Released/stable:** kernel.org lists stable 7.3.8 and LTS 6.18.67, 6.12.121, 6.6.164 and 6.1.194 (all dated 2026-12-06).
- **Mainline RC:** 7.4-rc6 (2026-12-06); no later RC listed at inspection.
- **linux-next:** official archive now lists `next-20261209` (2026-12-09), newer than the prior `next-20261208`.
- **Linus mainline:** GitHub commit search still returns previously inspected leading merges: `b83b037f934ea2bca81cc159e11e6814bb435ac7` (nospec), `a881f0a88e12fc971c84ea699875540ecc3681e0` (EROFS), `cdbff996b9c6c0da838ae123222f7454a4888001` (probes), plus newer SHAs `13de73abd1005327054d7f574099a7af6e52f7e6`, `aa4de5963c8e3f956affefdc161aefe19f943659`, `a81a4d7804b4379744ece09c62ace8efb44840bc`, `41503c80bfc1c73951cebb06f506e3f2019c3927`, `87ea563af75aff83b97417b9478ec828366076d5`, `b744b50f24320726694597ade66858f38efbef43`. Search output did not provide their subjects/diffs; no claims are made about those unknown commits.
- **Subsystem PR/review:** GitHub PR search for `repo:torvalds/linux thunderbolt` returned no result in the connector query. No new Thunderbolt merge/review is claimed.
- **AI-assisted kernel engineering:** no maintainer-backed upstream change was verified in this checkpoint.

### Briefing (selected evidence)
1. **Released/stable:** 7.3.8 and listed LTS versions above; see [kernel.org archive](https://cdn.kernel.org/).
2. **Mainline RC:** v7.4-rc6 remains the latest official RC found.
3. **linux-next:** official snapshot advanced to [next-20261209](https://cdn.kernel.org/).
4. **Merged mainline:** prior nospec, EROFS and probes fixes remain the only changes with sufficiently inspected subjects/diffs for this checkpoint; no new USB4 firmware update feature was verified.
5. **Observed implementation (v7.4-rc6):** Thunderbolt NVM code uses vendor-specific validation callbacks, separates write from authentication, and distinguishes host-root from downstream-router activation.
6. **Userspace ecosystem:** fwupd documents signed metadata/update workflow and enterprise approved-firmware policy; this is userspace governance, not a kernel ABI change.

### Evidence-backed trend observations (interpretations, not feature claims)
- Firmware deployment is a multi-stage system transaction: trusted metadata, payload/device matching, kernel transport, controller authentication, activation and health verification. Evidence: [Thunderbolt admin guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/thunderbolt.rst), [fwupd workflow](https://github.com/fwupd/fwupd).
- Enterprise approval policy is increasingly expressible above the kernel transport layer; fwupd documents approved firmware configuration. This does not imply a new kernel feature.
- Kernel NVM support remains vendor/generation-aware; the pinned `nvm.c` and `switch.c` use vendor callbacks and distinct USB4/legacy paths. This is observed source behavior, not proprietary-history inference.

### Lesson 106 source archaeology and validation status
Pinned v7.4-rc6 `Documentation/admin-guide/thunderbolt.rst`, `drivers/thunderbolt/nvm.c` and `drivers/thunderbolt/switch.c` were fetched and inspected. The code validates vendor image structure/device identity, writes headers/data through transport-specific paths, then authenticates separately. Runtime PM and domain locking protect NVM reads. No local git log/blame or complete lore review thread was available. No build, C lab execution, firmware update, power-cut, recovery, KUnit, kselftest or hardware test was run.

**Classification:** stable/LTS and RC statuses are released/official; linux-next is a development snapshot; described NVM behavior is source-observed at v7.4-rc6; no new USB4 firmware merge or multi-release trend is claimed.

## Checkpoint 2026-12-10 03:18 IST — Lesson 107 firmware/IPC deep dive

### Release and integration status

Checked against the previous 2026-12-10 02:16 IST checkpoint. The official [kernel.org release index](https://www.kernel.org/) still reports mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), longterm **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06), and linux-next **next-20261209** (2026-12-09). The 5.15 and 5.10 branches are marked EOL on the index. No newer official linux-next snapshot was observed in this check.

### Delta since previous checkpoint

**No material new upstream delta verified since the previous checkpoint.** The current mainline commit listing still shows the previously reviewed Dec 8 ternary-nospec series and Dec 6 v7.4-rc6 merge activity. No new remoteproc/RPMsg/SCMI merge, subsystem pull request or maintainer discussion with a sufficiently verified exact revision was selected for this short interval. This is not a claim that no patches exist; it is a statement that no new material item was verified for this checkpoint.

### Lesson-linked source baseline (released development snapshot, not new feature claims)

- remoteproc lifecycle and ELF loader: [remoteproc_core.c, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_core.c) and [remoteproc_elf_loader.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/remoteproc/remoteproc_elf_loader.c).
- RPMsg dispatch/virtio queues: [rpmsg_core.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/rpmsg_core.c) and [virtio_rpmsg_bus.c](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/rpmsg/virtio_rpmsg_bus.c).
- SCMI framework and providers: [drivers/firmware/arm_scmi](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/firmware/arm_scmi).

These are existing source implementations, not changes introduced in this checkpoint. RPMsg documentation explicitly describes virtio-based messaging and warns that remote processors can have broad physical-memory/device access; treat that as a security boundary and constrain exposed channels/messages.

### Evidence-backed engineering observations (interpretation, not release claims)

1. **Control/data-plane separation matters:** RPMsg is appropriate for bounded commands and events; sustained PCM/sample payloads usually need a separately designed DMA/shared-memory path. This follows from virtqueue message-buffer semantics and DMA ownership requirements; validate on each SoC.
2. **Restart identity is a protocol requirement:** endpoint recreation alone does not make old in-flight responses safe. A firmware generation/epoch plus transaction ID is a useful client-level defense against stale completions.
3. **Mailbox is notification, not necessarily payload:** provider-specific FIFO/doorbell semantics differ. Inspect controller callbacks and atomic/sleeping context rather than assuming a uniform transport.
4. **SCMI is a management plane:** clock/reset/performance requests should use framework providers and correct PM ordering; do not hold atomic locks over potentially sleepable firmware transactions.

No trend is inferred from one commit or from this single checkpoint. Proposed patches, linux-next-only work and unverified lore results are not presented as released functionality.

### Validation gaps

No local git log/blame or complete lore review archaeology was available. No kernel build, firmware boot, mailbox/RPMsg/SCMI transaction, DMA/IOMMU experiment, KUnit, kselftest or hardware test was run. See [Lesson 107](lessons/00-foundations/lesson-107-remoteproc-rpmsg-mailbox-scmi-firmware-ipc-lifecycle.md).



## Checkpoint — 2026-12-10 04:14 IST (Lesson 108; compared with 03:18)

### Official release status and integration snapshot

The official [kernel.org archive](https://cdn.kernel.org/) currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261209** (2026-12-09). These are the latest labels observed on the official archive at this check. The Linus GitHub mainline history already contains additional merge commits after the RC6 archive label; do not infer a newer released/RC version from individual commits.

### Selected mainline briefing (merged mainline; not a claim of stable backport)

1. **Xen security/fix pull — merged mainline:** [merge a05103f5540130b1e8f2ebb8836b04c6f28cc504](https://github.com/torvalds/linux/commit/a05103f5540130b1e8f2ebb8836b04c6f28cc504), described by its merge message as XSA-544 through XSA-547 fixes. The pull includes Xen event/device lifetime, block-backend device references, PCI config-space validation and network-backend concurrency fixes.
2. **Xen netback multicast updates — merged mainline:** [eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d](https://github.com/torvalds/linux/commit/eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d). Old assumption: each NAPI poll is serialized. New evidence: different queue NAPI instances can run concurrently, so per-vif list/count updates gain a spinlock while readers retain RCU semantics. Impact: multi-queue virtual networking; validate parallel add/delete, limit enforcement and reader lifetime. Backport requires matching struct and list implementation context.
3. **Xen block-backend lifetime — merged mainline:** [9a4a429a9682a019397fe138615ea4aa99c6203b](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b). A device reference is held from ring connection through deferred disconnect/free because worker cleanup still dereferences xenbus device state. This is directly relevant to remote-device teardown and deferred work lifetime.
4. **Xen event-channel lifetime — merged mainline:** [d03e35d8317a1bf2d8c0878472c37fb0aa181307](https://github.com/torvalds/linux/commit/d03e35d8317a1bf2d8c0878472c37fb0aa181307). Event allocation takes a xenbus device reference and delayed IRQ cleanup drops it only after detaching the IRQ info pointer. This protects a teardown-time spurious event from accessing freed per-device data.
5. **Xen netback control-ring reset — merged mainline:** [d369d8cad458e6d1cc66b92a3f9e03c7286b7b45](https://github.com/torvalds/linux/commit/d369d8cad458e6d1cc66b92a3f9e03c7286b7b45). Old hash settings could outlive a control-ring connection and poison a later reconnect. The fix unbinds the IRQ before clearing cached configuration, preventing a concurrent request from restoring stale state.
6. **NFS server lease wait fix — merged mainline:** [merge e844957d87c06463e4a63eae5a2544b9fec88b31](https://github.com/torvalds/linux/commit/e844957d87c06463e4a63eae5a2544b9fec88b31). The merge removes an unintended lease wait while holding a parent lock; relevant as a lock-order/sleeping-under-lock review example, though not firmware-specific.

### Evidence-backed engineering observations (not broad trend claims)

- This pull contains repeated, independent examples of **lifetime extending beyond logical disconnect**: deferred block cleanup and event-channel cleanup need explicit device references. This is a cluster of related fixes in one security pull, not proof of a multi-release kernel trend.
- It also documents a concurrency assumption failure: per-queue NAPI does not serialize shared per-device state when multiple queues poll concurrently. Similar reasoning must be applied to multiple DSP callback queues/workers; execution-context labels alone do not prove mutual exclusion.
- Resetting protocol state requires first preventing new writers: unbind/synchronize the control source before clearing cached state. The same principle applies to mailbox/RPMsg shutdown, but this is an engineering analogy, not a claim that Xen code is used by remoteproc.
- The NFS fix illustrates that a lock held across an operation that can wait on external progress can create a deadlock/latency hazard; audit lock dependencies and sleepability in firmware recovery paths.

### Lesson 108 source and validation status

Lesson 108 uses v7.4-rc6 source references for remoteproc, RPMsg, DMA API, ALSA and ASoC. The recovery state machine and generation-tagged request design are engineering guidance. A generation prevents stale control completions but does not stop DMA. Platform hardware must prove bus-master quiescence, reset-domain coverage and IOMMU invalidation ordering. No local git log/blame or full lore review archaeology was performed. No build, C lab execution, DSP firmware boot/crash, audio, DMA/IOMMU, KUnit, kselftest, KASAN/KCSAN or hardware validation was performed.

**Classification:** kernel.org versions are official release-index labels; the Xen/NFS changes above are merged mainline commits; no claim is made that they are in stable/LTS or a released 7.4 kernel. linux-next remains a development snapshot. No new remoteproc/RPMsg/SCMI merge was identified in the inspected recent mainline items.



 
## Checkpoint 2026-12-10 05:19 IST — Lesson 109 DMA architecture

### Release / integration status

Rechecked official [kernel.org](https://www.kernel.org/) after the 04:14 checkpoint. The displayed labels remain mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261209**. 5.15 and 5.10 are marked EOL in the archive. These are release-index labels, not inferred from the Linus merge log. The official page describes RC as pre-release and linux-next as integration testing; neither should be called stable functionality.

### Delta versus 04:14 checkpoint

**No material new upstream delta was verified in this interval.** The official linux-next label has not advanced. No exact new DMAengine/DMA API/IOMMU/PCIe pull or maintainer-reviewed change was independently verified for this checkpoint. The Xen lifetime/concurrency merge set already documented above remains relevant; it is not repeated as new activity.

### Lesson source baseline and architecture implications

Lesson 109 uses Linux v7.4-rc6 pinned references:
- [DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api-howto.rst)
- [DMA API reference](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/core-api/dma-api.rst)
- [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/client.rst)
- [DMAengine provider guide](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst)
- [IOMMU tree](https://github.com/torvalds/linux/tree/v7.4-rc6/drivers/iommu)

### Evidence-backed engineering observations (not trends or new feature claims)

1. DMA address translation is an abstraction boundary: CPU pointer, physical address and device DMA address must remain distinct.
2. Coherency is not ordering: descriptor publication and MMIO doorbell ordering still need the architecture/device contract.
3. IOMMU isolation does not prove quiescence: stale transactions after reset remain a temporal lifetime risk.
4. DMAengine centralizes controller operations but does not transfer payload lifetime responsibility away from the client.

These are documented framework semantics and engineering interpretations, not a claim of a new multi-release trend. No single commit is being promoted to a trend.

### Validation and archaeology limits

No local git log/blame or complete lore/patchwork archaeology was run. No build, C lab compile/run, DMAengine transfer, IOMMU fault injection, audio stream, PCIe reset, KUnit, kselftest, KASAN/KCSAN or hardware test was run. Exact cache maintenance, reset coverage, idle indication and IOTLB completion remain architecture/provider/platform-specific and require target evidence.


## Checkpoint — 2026-12-10 06:10 IST (Lesson 110; compared with 05:19)

### Official release and integration status

The official [kernel.org release index](https://www.kernel.org/) still lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261209** (2026-12-09). 5.15.227 and 5.10.276 are marked EOL. The RC and linux-next labels are not released stable functionality. See [release index](https://www.kernel.org/) and [release-channel definitions](https://www.kernel.org/releases.html).

### Delta versus 05:19 checkpoint

**No material new upstream DMAengine/DMA API/IOMMU delta was verified in this interval.** The official release and linux-next labels are unchanged. No new exact DMAengine provider pull, mainline merge or maintainer-reviewed change with enough source evidence was selected. The provider guide and current v7.4-rc6 implementation remain the lesson baseline. This is a no-material-delta checkpoint, not a claim that no patches exist.

### 3–8 item upstream briefing

1. **Released/stable:** Linux 7.3.8 remains the stable release shown by kernel.org (2026-12-06). This is release status, not a DMAengine feature claim.
2. **Mainline pre-release:** Linux 7.4-rc6 remains the current RC label (2026-12-06); treat it as a test baseline, not stable deployment guidance.
3. **linux-next:** next-20261209 remains the latest official integration snapshot. No provider-specific delta was confirmed from a newer snapshot.
4. **Documentation/API contract:** [DMAengine provider guide, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/dmaengine/provider.rst) explicitly separates asynchronous terminate from synchronize. Synchronize must ensure descriptor memory is no longer accessed and completion callbacks are drained.
5. **Implementation baseline:** [DMAengine core, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/dma/dmaengine.c) and [public interfaces](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/dmaengine.h) are the exact code paths assigned for provider/client source archaeology. No new merge is inferred from those stable source links.

### Evidence-backed engineering observations (interpretation, not new trends)

- **Termination is a two-phase lifetime boundary:** asynchronous stop request and synchronous proof of no hardware/callback access are distinct. This is directly specified by the provider guide.
- **Virtual-channel abstraction does not imply physical concurrency:** provider scheduling policy and hardware engine count determine whether channels truly run in parallel.
- **Callback context is an implementation property:** clients must inspect provider behavior and avoid sleepable operations from atomic callbacks.
- **Cookie accounting is not hardware identity:** provider state must reconcile hardware completion with channel-scoped software cookies.

These are architecture observations, not a claim of a new multi-release trend. No single commit is promoted to a trend.

### Source archaeology and validation limits

The v7.4-rc6 provider/client documentation, DMAengine core/API paths are linked above. A local git log/blame, full Linus merge-history comparison, complete subsystem pull-request review and full lore thread archaeology were not completed in this run; no claim of exhaustive mailing-list inspection is made. No new exact DMAengine merge was verified. Lesson 110's C11 lab and expected output are instructional only: no compile/run, DMAengine test-client, kernel build, KUnit, kselftest, lockdep, KASAN, KCSAN, physical controller, cyclic audio, SPI/UART transfer, PM or reset validation was performed.

**Classification:** kernel.org entries are official released/RC/integration labels; the DMAengine behavior above is pinned v7.4-rc6 documentation/API behavior; no new mainline, linux-next or proposed DMAengine change is asserted. See [Lesson 110](lessons/00-foundations/lesson-110-dmaengine-provider-internals-virtual-channels-irq-completion-termination.md).


### Newly inspected mainline DMAengine fix pull — 2026-12-10 06:10 IST

The prior 05:19 checkpoint said no new DMAengine delta was verified. A focused GitHub mainline history inspection for this lesson surfaced an earlier but previously unrecorded merge: [bb13fcd7f4385fdf64340e5561a26bd951bc3d78](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78), merge title **dmaengine-fix-7.4**, authored/committed by Linus on 2026-11-28. This is a correction to the prior checkpoint's coverage, not a claim that the merge occurred after 05:19 on 2026-12-10.

Selected changes and evidence:

1. **Merged mainline — R-Car DMA descriptor unmapping:** [0ca154b10168d8874b871edf5510640c51b326c3](https://github.com/torvalds/linux/commit/0ca154b10168d8874b871edf5510640c51b326c3). The completion thread now calls dma_descriptor_unmap() before dma_cookie_complete(); channel reinitialization/termination cleanup also unmaps. Maintainer/commit rationale: otherwise streaming mappings attached to descriptors leak and can exhaust IOVA or SWIOTLB resources, causing later dma_map_* failures. Call path: descriptor preparation/mapping → hardware completion or channel reinit → unmap → cookie completion/recycle. Driver impact: completion and abort paths must both release mapping ownership. Regression risk: unmapping too early while hardware still accesses payload, or double-unmapping if provider/client ownership is misunderstood. Validate with repeated transfers, terminate/error loops, DMA API debug, IOMMU and SWIOTLB.
2. **Merged mainline — R-Car runtime-PM balance:** [d3c108c095712a3b7eab292ef7ea9a57ff5cd5d7](https://github.com/torvalds/linux/commit/d3c108c095712a3b7eab292ef7ea9a57ff5cd5d7). Replaces pm_runtime_get_sync() with pm_runtime_resume_and_get() because failed get_sync still increments the usage counter. Old behavior could leak a PM usage reference on resume failure; new helper leaves failure accounting balanced. Validate resume-failure injection, repeated channel allocation/free and subsequent autosuspend.
3. **Merged mainline — STM32 MDMA suspend unwind:** included in merge diff [bb13fcd7...](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78). If an active channel vetoes suspend, the path now pm_runtime_put_sync()s before returning -EBUSY. Validate repeated suspend vetoes and PM usage accounting.
4. **Merged mainline — IDXD cdev allocation unwind:** the same merge adds ida_free() on cdev setup failure. Partial probe/setup must release minor-number allocation as well as device references. Validate injected cdev creation failure followed by successful retry.
5. **Merged mainline — IDXD ABI version metadata:** the merge corrects the documented kernel version from 6.20.0 to 7.0. This is documentation/ABI metadata, not a driver runtime behavior change.

The merge message from Vinod Koul explicitly groups these as error-handling/resource-leak fixes in STM32 and R-Car plus IDXD minor-number and ABI corrections. The exact subcommit diffs above provide the old/new behavior and rationale. Release-index status remains mainline 7.4-rc6, stable 7.3.8, LTS 6.18.67/6.12.121/6.6.164/6.1.194 and linux-next next-20261209. This checkpoint does not assert the fixes are in a stable/LTS backport; check the target branch changelog/diff before backporting.

**Trend confidence:** these multiple fixes within one pull show a recurring engineering concern—balanced resource lifetime across error/completion paths—but one pull is not enough to claim a multi-release trend. Lesson 110 includes this as a concrete source case study. Full lore thread review and local git blame/log remain incomplete.


### Checkpoint — 2026-12-10 07:16 IST

**Official release/integration labels:** kernel.org currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, and linux-next **next-20261209** (2026-12-09). linux-next is an integration snapshot, not a released kernel. [Kernel.org index](https://www.kernel.org/) · [release lifecycle explanation](https://www.kernel.org/releases.html). No newer official index entry was observed in this check.

**Selected mainline changes since the previous checkpoint (classification: merged mainline):**

1. **Workqueue freeze/thaw liveness:** [Linus merge 07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), 2026-12-10, merges Tejun Heo's 7.4-rc6 workqueue fix. Pull message: after freeze/thaw, work on an unbound workqueue could stall until unrelated work completed, potentially forever. Driver impact: deferred DMA completion/recovery work must not assume that queueing implies prompt execution across freezer transitions. Validate freeze/thaw with pending unbound work and ensure device stop/remove paths do not wait on work that cannot progress. This is a mainline fix; stable backport presence was not checked.
2. **Cgroup freezer/task iteration consistency:** [Linus merge 469d8be](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36), 2026-12-10, includes fixes for a task missed during failed migration in css_task_iter and freezer state races involving descendants and siglock. Driver/test impact: suspend/freeze tests using cgroups need to distinguish subtree-frozen from a parent-only state; stress migration/freeze/thaw around asynchronous workers. Not a DMA API change.
3. **sched_ext fork/class-transition race:** [Linus merge 1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396), 2026-12-10, merges fixes preventing double enable or unmatched disable when a task changes scheduler/cgroup while still being forked. Impact: custom scheduling policies must validate task lifecycle transitions and fork/cgroup stress. This is a merged fix, not a new sched_ext ABI claim.
4. **Xen security/lifetime series:** [Linus merge a05103f](https://github.com/torvalds/linux/commit/a05103f5540130b1e8f2ebb8836b04c6f28cc504), 2026-12-09, pulls XSA-544–547 fixes. Examples: [multiqueue multicast list serialization](https://github.com/torvalds/linux/commit/eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d), [xenbus device reference for events](https://github.com/torvalds/linux/commit/d03e35d8317a1bf2d8c0878472c37fb0aa181307), [blkback device lifetime](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b), and [PCI config-space validation](https://github.com/torvalds/linux/commit/dfcc1c2997bae07570f819a21d1a6cf4c904e955). Old behavior included shared-list updates from independent NAPI instances without serialization, and asynchronous events retaining pointers without a device reference; fixes add locking/reference lifetime and validate offsets. Hardware/driver lesson: queue-per-CPU does not make per-device shared state private; deferred work needs an object lifetime reference. Validate parallel queue updates, disconnect/event races and malformed config offsets. The merge is mainline; exact stable backports were not verified.
5. **arm64 compat-vDSO build guard:** [commit 6718b911](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb), 2026-12-10, hides AArch64-only inline-assembly nospec helpers from the AArch32 compat vDSO because Clang rejects the `rZ` constraint there. Impact: architecture header changes must be checked in all consumers/ABIs, not just the native kernel build.

**DMAengine-specific delta:** no newer DMAengine provider merge was verified after the previously recorded [dmaengine-fix-7.4 merge bb13fcd7](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78). Lesson 111 therefore teaches v7.4-rc6 virt-dma implementation rather than inventing a new provider feature. The previous R-Car unmap and runtime-PM accounting corrections remain the concrete DMA case study.

**Evidence-backed observations (not promoted to multi-release trends):**
- Recent selected fixes repeatedly expose lifecycle boundaries: queued work after freezer transitions, tasks during fork/class changes, and Xen objects/events during disconnect. This is a cluster of independent fixes in the current mainline window, not sufficient evidence for a multi-release trend.
- Multi-queue concurrency remains a real design hazard: separate NAPI instances can execute concurrently while mutating one per-device list; per-queue execution context is not per-device mutual exclusion.
- Deferred execution and memory lifetime are coupled: a work item/event must retain the object it will dereference, and teardown must cancel/drain it before releasing that object.
- For DMA providers, the previous merge's independent mapping, PM-reference and ID-allocation unwind fixes reinforce resource-ledger discipline; no claim is made that one merge establishes a long-term trend.

**Classification and limitations:** all five selected commits above are merged into Linus mainline based on the GitHub mainline commit history inspected on 2026-12-10. The kernel.org release labels remain 7.4-rc6/7.3.8/LTS values above; do not assume the fixes are already in stable/LTS. No new linux-next-only or proposed/review item was selected. No AI-assisted kernel engineering trend was asserted because no repeated maintainer/commit evidence was established. Full lore thread archaeology, full subsystem pull-request review and local git log/blame remain incomplete. No tests are claimed from commit descriptions.



## Checkpoint — 2026-12-10 08:18 IST

**Release status (kernel.org, checked 2026-12-10):** mainline 7.4-rc6 (dated 2026-12-06), stable 7.3.8, LTS 6.18.67 / 6.12.121 / 6.6.164 / 6.1.194, linux-next next-20261209 (2026-12-09). linux-next is integration testing, not a release. [Kernel archive](https://cdn.kernel.org/) · [release lifecycle](https://www.kernel.org/releases.html).

**Selected changes since the 07:16 checkpoint — classification: merged mainline:**

1. **Speculation-safe ternary selection helpers:** [merge b83b037](https://github.com/torvalds/linux/commit/b83b037) brings the ternary-nospec series into mainline. The series adds [generic helpers](https://github.com/torvalds/linux/commit/b744b50), architecture implementations for [x86](https://github.com/torvalds/linux/commit/87ea563) and [arm64](https://github.com/torvalds/linux/commit/41503c8), then uses the helper in [sock_from_file()](https://github.com/torvalds/linux/commit/a81a4d7) and hardens [fd type checks in fs](https://github.com/torvalds/linux/commit/aa4de59) and [fsnotify](https://github.com/torvalds/linux/commit/13de73a). Old behavior used separate type-selection/check patterns; the new helper provides a common speculation-aware ternary/equality selection primitive and call sites apply it where attacker-influenced type selection matters. Impact: security-sensitive dispatch and file-descriptor validation; not a DMAengine feature. Compatibility: source-level helper is in this mainline series; stable backport status must be checked per target tree and architecture. Regression risks include compiler/architecture code generation and compat builds. Validate native and compat configurations, inspect generated assembly, and exercise fd-type rejection paths. The GitHub mainline history lists these commits on Dec 8; [mainline history](https://github.com/torvalds/linux/commits).
2. **EROFs fixes:** [merge a881f0a](https://github.com/torvalds/linux/commit/a881f0a) is labelled erofs fixes for 7.4-rc7. The observed mainline history also includes [metadata alignment/read validation](https://github.com/torvalds/linux/commit/c9f1f6a). Classification is merged mainline; this is storage/filesystem robustness, not a DMA change. Validate malformed/misaligned metadata and remount behavior against the relevant filesystem tests before backporting.
3. **Tracing/probes fixes:** [merge cdbff99](https://github.com/torvalds/linux/commit/cdbff99) is a probes-fixes merge for 7.4-rc6. It is relevant to observability infrastructure; no claim is made that it changes DMA provider tracepoints. Validate tracing configurations and probe attach/detach paths on the target build.
4. **Block and io_uring integration:** [block merge b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4) and [io_uring merge 29217cb](https://github.com/torvalds/linux/commit/29217cb) entered mainline during the current rc window. Their presence is a subsystem integration checkpoint, not evidence of a specific DMA API change; inspect individual diffs before asserting driver impact.

**DMAengine delta:** no new DMAengine provider/API merge was positively identified in this interval. The previously recorded [DMAengine fixes merge bb13fcd7](https://github.com/torvalds/linux/commit/bb13fcd7f4385fdf64340e5561a26bd951bc3d78) remains the concrete provider resource-unwind example. Lesson 112 therefore focuses on testing and evidence rather than inventing a new provider feature.

**Evidence-backed observations (not a claim of multi-release trend):**
- The ternary-nospec series spans a generic helper, two architecture implementations and multiple security-sensitive call sites. This is stronger evidence of a coordinated hardening effort than a single isolated commit, but one merge window does not establish a long-term trend.
- Mainline activity includes simultaneous filesystem, tracing, block and io_uring fixes during the rc phase; these are classified by their merge labels, not treated as a single architectural trend.
- DMA provider reliability still requires layered validation: state-machine tests cannot prove bus quiescence; DMATEST cannot alone prove cyclic audio deadlines or reset safety; HIL is required for actual controller behavior.

**Review status and limitations:** Findings above are merged-mainline classifications from the visible Linus GitHub commit history. No linux-next-only or proposed/review patch is promoted to released status. kernel.org release index does not establish that any mainline change is backported to a given stable/LTS branch. Full lore thread and subsystem pull-request patch review, local git log/blame and generated-assembly validation were not completed. No test result is claimed.


## Checkpoint — 2026-12-10 09:19 IST

**Release status:** kernel.org currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, and linux-next **next-20261209** (2026-12-09). [Official archive](https://www.kernel.org/) · [release lifecycle](https://www.kernel.org/releases.html). linux-next is an integration snapshot, not a released kernel.

**Comparison with 08:18 IST checkpoint:** no newer Linus mainline merge or commit was positively verified in the inspected public commit history during this run. The visible history remains led by Dec 8 merges (including ternary-nospec, EROFS and probes fixes) and Dec 5 block/io_uring merges. No new DMAengine/DMA API/IOMMU/interconnect change was established. Do not manufacture a delta from an unchanged listing.

**Existing selected mainline items retained (not new this checkpoint):**
- [Ternary-nospec merge b83b037](https://github.com/torvalds/linux/commit/b83b037), generic helper [b744b50](https://github.com/torvalds/linux/commit/b744b50), x86 [87ea563](https://github.com/torvalds/linux/commit/87ea563), arm64 [41503c8](https://github.com/torvalds/linux/commit/41503c8), and security-sensitive call sites [a81a4d7](https://github.com/torvalds/linux/commit/a81a4d7), [aa4de59](https://github.com/torvalds/linux/commit/aa4de59), [13de73a](https://github.com/torvalds/linux/commit/13de73a). Classification: merged mainline; stable backport status must be checked per target tree.
- [EROFs fixes merge a881f0a](https://github.com/torvalds/linux/commit/a881f0a), including [metadata alignment/read validation c9f1f6a](https://github.com/torvalds/linux/commit/c9f1f6a). Classification: merged mainline.
- [Tracing/probes fixes merge cdbff99](https://github.com/torvalds/linux/commit/cdbff99). Classification: merged mainline; no specific DMA provider tracepoint change asserted.
- [Block merge b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4) and [io_uring merge 29217cb](https://github.com/torvalds/linux/commit/29217cb). Classification: merged mainline integration; individual driver effects require diff inspection.
- Prior [DMAengine fixes merge bb13fcd7](https://github.com/torvalds/linux/commit/bb13fcd7) remains the concrete mapping-unwind/runtime-PM resource-accounting case; not a new change in this checkpoint.

**Lesson 113 interpretation (not a kernel feature claim):** throughput and deadline behavior must be measured independently. Queue wait, hardware service, IRQ delivery and callback scheduling are distinct intervals. A DMA controller's fair arbitration cannot eliminate a shared downstream NoC/DRAM bottleneck. Fixed priority can starve bulk traffic; equal round-robin can still miss a latency-sensitive client's deadline when service quanta are non-preemptible. These are engineering observations, not claims about a particular SoC implementation.

**Evidence-backed observations:**
1. The nospec work is a coordinated generic-helper + architecture implementation + call-site series, but this single merge window is not evidence of a multi-release trend.
2. Current rc activity spans security, filesystem, tracing and block/io_uring fixes; this is subsystem breadth, not one unified trend.
3. DMA validation still requires distinct software-state, real transfer, end-to-end orchestration and hardware-in-the-loop evidence.

**Review status and limitations:** kernel.org status and visible Linus commit listing checked. Full linux-next diff scan, subsystem pull-request patch review and lore thread archaeology were not completed. No new linux-next-only or proposed/review item is asserted. No local git log/blame was available. No tests or benchmark are claimed.


## Checkpoint — 2026-12-10 10:17 IST (Lesson 114)

**Release status:** kernel.org index checked today: mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, linux-next **next-20261209** (2026-12-09). [Official archive](https://www.kernel.org/). linux-next is integration-only, not released functionality.

**Comparison with 09:19 IST:** GitHub Linus mainline recent-commit listing was queried again. The latest visible sequence remains the Dec 8-era changes already covered; no newer merge was positively established. No new interconnect framework, ICC provider, DMA API, IOMMU or DMAengine change was verified. Therefore no new feature delta is claimed.

**Selected upstream briefing (existing evidence, not new this checkpoint):**
1. **Merged mainline — workqueue freeze/thaw liveness:** [07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f). Relevant to suspend/resume work execution; inspect exact workqueue freeze/thaw path and test suspend/resume ordering. No ICC-specific behavior asserted.
2. **Merged mainline — sched_ext fork-transition race:** [1746acc7](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396). Scheduler lifecycle/race hardening; not an interconnect feature.
3. **Merged mainline — Xen lifetime/security fixes:** [9a4a429a](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b). Object lifetime/security relevance; no SoC NoC implication.
4. **Previously recorded merged mainline — ternary-nospec series:** [merge b83b037](https://github.com/torvalds/linux/commit/b83b037f934ea2bca81cc159e11e6814bb435ac7) and generic/architecture/call-site commits listed above. Coordinated hardening in one merge window; not yet evidence of a multi-release trend.
5. **Previously recorded merged mainline — EROFS and tracing/probes fixes:** [EROFs merge a881f0a](https://github.com/torvalds/linux/commit/a881f0a88e12fc971c84ea699875540ecc3681e0), [probes merge cdbff99](https://github.com/torvalds/linux/commit/cdbff99). Filesystem/observability robustness; no ICC-specific effect claimed.
6. **Previously recorded merged mainline — block/io_uring integration:** [block b95a6d4](https://github.com/torvalds/linux/commit/b95a6d4), [io_uring 29217cb](https://github.com/torvalds/linux/commit/29217cb). Integration checkpoint only; individual diffs are needed for driver claims.

**Lesson 114 source evidence:** v7.4-rc6 [interconnect core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/interconnect/core.c), [public header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/interconnect.h), [documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/interconnect.rst). The documented API uses kB/s for average/peak values. Core updates per-path requests, aggregates node requests and invokes provider operations. The core rollback of request state after provider error does not prove all partial physical provider writes were reversed; inspect each provider. API success is not a universal hard-latency guarantee.

**Evidence-backed observations:**
- Generic consumer/path abstraction separates consumer intent from provider-specific topology and register policy; this is an architectural abstraction, not a promise of uniform hardware QoS.
- Multiple clients sharing nodes require aggregation; average/peak semantics and final mapping to clock/QoS levels remain provider-dependent.
- Runtime PM, clocks, DMA quiescence and ICC votes are separate resource lifetimes; correct teardown order must be designed at the consumer/provider boundary.

**Classification/review limits:** release status and GitHub mainline commit listing checked. No new linux-next-only or proposed/review patch is promoted. Full linux-next diff scan, relevant subsystem pull-request patch review, lore discussion review and local git log/blame remain incomplete. No tests, benchmark or hardware experiment claimed.


## Checkpoint — 2026-12-10 11:18 IST

**Release status:** kernel.org lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, and linux-next **next-20261209** (2026-12-09). [Official archive](https://www.kernel.org/) · [release lifecycle](https://www.kernel.org/releases.html). linux-next is an integration snapshot, not released functionality.

**Comparison with 10:17 IST checkpoint — newly inspected Linus mainline history:**

1. **Merged mainline — Xen netback stale control/hash state:** [d369d8c](https://github.com/torvalds/linux/commit/d369d8cad458e6d1cc66b92a3f9e03c7286b7b45). Old disconnect handling flushed cache but retained hash configuration beyond a control-ring lifetime; a later connection without a control ring could continue hashing stale state and a future control connection could hit a non-empty-cache assertion. New behavior resets hash configuration after flush and unbinds the control interrupt before deinitialization, closing a reconfiguration race. Impact: Xen network backend reconnection and protocol state. Regression risk: disconnect/reconnect variants and control requests racing teardown. Validate multi-queue connect/disconnect with and without control ring, cache-empty invariant and concurrent control request. The commit identifies XSA-547; stable Cc is not proof of backport in each branch.
2. **Merged mainline — Xen netback cross-queue multicast serialization:** [eefd1a5](https://github.com/torvalds/linux/commit/eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d). Old code assumed updates were serialized because each ran in NAPI poll, but separate queue NAPI instances can execute concurrently on different CPUs. New per-vif spinlock serializes shared list/count updates while readers retain RCU traversal. Impact: multi-queue backend correctness; test concurrent add/delete of same address, capacity limit races, RCU readers and kfree_rcu lifetime under KCSAN/lockdep.
3. **Merged mainline — Xen pciback config-space bounds:** [dfcc1c2](https://github.com/torvalds/linux/commit/dfcc1c2997bae07570f819a21d1a6cf4c904e955). Old validation checked alignment but not that the offset stayed within the config-space page. New bounds validation closes an invalid access path. Impact: virtualized PCI config access; test aligned offsets at page boundary, crossing/out-of-range requests and malformed frontend input. Backport review must consider surrounding validation context.
4. **Merged mainline — Xen object lifetime fixes:** [blkback xenbus reference](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b) keeps xenbus-device alive until deferred blkif disconnect finishes; [event reference](https://github.com/torvalds/linux/commit/d03e35d8317a1bf2d8c0878472c37fb0aa181307) holds a device reference from event allocation through event free, preventing a teardown-time spurious event from touching freed per-device data. Validate delayed worker/event completion concurrent with disconnect and final release; use refcount/debug-object instrumentation and stress reconnect/remove.
5. **Merged mainline — workqueue freeze/thaw liveness:** [587aacc](https://github.com/torvalds/linux/commit/587aacc3f2b9c29cd9ded3f20b223f4357f50789). Commit evidence describes a pending pwq with no inactive work surviving thaw/cancel and causing a newly queued item to stall until another pwq completes. It reports reproduction on arm64 suspend/resume and QEMU pm_test=freezer. New logic skips the pending test when there are no inactive items and attempts activation. Driver relevance: freezable workqueues used in suspend/resume paths. Validate repeated freeze/thaw, cancellation of last inactive item, and work queued immediately after thaw; do not assume this fixes every PM deadlock.
6. **No new CCF/genpd merge positively established** in this inspection. Lesson 115 is a source-based provider study, not a report of a new clock framework feature. Existing ternary-nospec, EROFS, tracing/probes and block/io_uring entries remain as prior checkpoint items, not new deltas.

**Evidence-backed observations (careful scope):**
- The Dec 9 Xen changes address four distinct failure classes in one subsystem: stale protocol state, cross-queue synchronization, bounds validation and object lifetime. This is a coherent security/reliability batch; it is not evidence of a universal new API trend.
- Workqueue fix has concrete suspend/resume reproduction evidence in its commit message, supporting freeze/thaw as a meaningful stress dimension for PM-related work.
- CCF provider correctness remains an engineering concern grounded in v7.4-rc6 clk_ops contracts: shared topology, callback context and partial hardware programming must be modeled truthfully. No new feature/merge is claimed.

**Classification and limits:** The above commits are visible in Linus mainline history. Cc stable tags do not prove a given commit is present in every stable/LTS release; verify target branch changelogs/commit ancestry. No linux-next-only or proposed/review patch is promoted. Kernel.org release index and visible Linus commit history checked. Full linux-next diff scan, subsystem pull-request patch review, lore thread review, local git log/blame and provider-specific source archaeology remain incomplete. No tests or hardware behavior are claimed.


## Checkpoint — 2026-12-10 12:15 IST

**Release status:** kernel.org lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, and linux-next **next-20261209** (2026-12-09). [Official archive](https://cdn.kernel.org/) · [release lifecycle](https://www.kernel.org/releases.html). linux-next is an integration snapshot, not released functionality.

**Compared with 11:18 IST — selected new Linus mainline history on Dec 10:**

1. **Merged mainline — workqueue fixes for 7.4-rc6:** [merge 07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f). The merge is visible in Linus history. The underlying workqueue fix [587aacc](https://github.com/torvalds/linux/commit/587aacc3f2b9c29cd9ded3f20b223f4357f50789) addresses a pending pwq with no inactive work that could stall newly queued work after freeze/thaw. PM impact: freezable workqueues can participate in suspend/resume recovery. Regression validation should repeat freezer transitions, cancel the last inactive item, then enqueue work and verify forward progress. The merge is mainline; no blanket stable/LTS presence inferred.
2. **Merged mainline — cgroup fixes:** [merge 469d8be](https://github.com/torvalds/linux/commit/469d8be) appears in Dec 10 Linus history. Prior underlying freezer fixes [1af3dc8](https://github.com/torvalds/linux/commit/1af3dc8) and [4e381a1](https://github.com/torvalds/linux/commit/4e381a1) address checking the freeze trap under siglock and checking own tasks/descendants for frozen state. Relevant to orchestration of system/service freeze, but not a genpd API change. Validate concurrent task exit/freeze and descendant state.
3. **Merged mainline — sched_ext fixes:** [merge 1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396). Lifecycle/fork transition race fixes; scheduler correctness, not power-domain functionality. Validate fork/exit and scheduler switch stress with appropriate debug configurations.
4. **Merged mainline — libcrypto fixes:** [merge c19bf10](https://github.com/torvalds/linux/commit/c19bf10). A crypto-library maintenance merge; no direct reset/genpd hardware impact asserted without individual patch analysis.
5. **Merged mainline — arm64 compat-vDSO assembly compatibility:** [6718b91](https://github.com/torvalds/linux/commit/6718b91). Build/ABI compatibility fix; relevant to arm64 platform validation, but not evidence of a power framework change.

**No reset-controller/genpd-specific merge positively established** in the inspected mainline sequence. No new linux-next-only or proposed/review patch is promoted. A complete linux-next diff and relevant subsystem pull-request/lore review was not completed.

**Evidence-backed observations:**
- Recent mainline maintenance repeatedly addresses asynchronous lifecycle and freeze/thaw forward progress (workqueue, cgroup and sched_ext). This is a small same-window cluster, not yet a multi-release trend.
- Reset core v7.4-rc6 uses SRCU to protect consumer handles against provider unregister and accounts shared reset users; this is observed source behavior, not a new API.
- genpd public flags document strict callback constraints such as IRQ-safe callbacks not sleeping and parent-domain compatibility; provider correctness depends on honoring the declared execution context.

**Lesson 116 source evidence:** [reset core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/reset/core.c), [reset provider API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/reset-controller.h), [genpd core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/base/power/domain.c), [genpd header](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/pm_domain.h). The lesson separates documented API contracts, source-observed SRCU/shared accounting and engineering recovery proposals.

**Source archaeology/validation limits:** GitHub file/commit interfaces were used; local git log/blame and full lore/subsystem pull-request archaeology remain outstanding. No KUnit, kernel build, reset waveform, PM stress, firmware, DMA/IOMMU or physical hardware validation is claimed. Cc stable or merge presence does not prove every target stable/LTS branch contains a patch.


## Checkpoint — 2026-12-10 13:19 IST

**Release status:** kernel.org lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67 / 6.12.121 / 6.6.164 / 6.1.194**, and linux-next **next-20261209** (2026-12-09). The 5.15.227 and 5.10.276 branches are marked EOL on the current index. [Kernel.org](https://www.kernel.org/) · [Release lifecycle](https://www.kernel.org/releases.html). linux-next is integration, not a released kernel.

**Compared with 12:15 IST — selected mainline changes:**

1. **Merged mainline — fsnotify file-descriptor type validation:** [13de73abd1005327054d7f574099a7af6e52f7e6](https://github.com/torvalds/linux/commit/13de73abd1005327054d7f574099a7af6e52f7e6), 2026-12-10. Old inotify/fanotify paths compared `fd_file(f)->f_op` and then separately fetched `fd_file(f)->private_data` as an fsnotify_group. New code uses `verify_file()` and reads private_data from the verified file object. This ties type validation to the object subsequently used, reducing the gap between validation and dereference. Call paths: `inotify_add_watch()`, `inotify_rm_watch()`, `do_fanotify_mark()`. Driver/security lesson: validate an acquired object and retain that validated reference; do not validate one lookup and consume a potentially different/untrusted handle. Backport review must check availability/semantics of verify_file() in the target tree. Regression tests: wrong fd types, closed/reused fd races, valid inotify/fanotify operations and concurrent close.
2. **Merged mainline — NFSv4 create lease/locking fix:** [merge e844957d87c06463e4a63eae5a2544b9fec88b31](https://github.com/torvalds/linux/commit/e844957d87c06463e4a63eae5a2544b9fec88b31), 2026-12-10. The pull description says a lease wait introduced in the 7.4-rc window must be removed. The diff adds verifier matching before opening an existing file, uses O_NONBLOCK for the lookup/open path to avoid blocking on break_lease while holding the parent lock, and clears O_NONBLOCK from the cached file flags. This preserves exclusive-create/verifier semantics while avoiding an unsafe lock/wait interaction. Regression matrix: O_EXCL existing file, matching/mismatching verifier, active lease, nonblocking error translation, parent lock contention and concurrent client create. Backport carefully: the surrounding nfsd create/verifier flow and dentry_open behavior may differ.
3. **Previously recorded, not new since 12:15:** workqueue freeze/thaw, cgroup freezer, sched_ext and arm64 compat-vDSO merges remain in the previous checkpoint. No new regulator/OPP/devfreq/genpd merge was positively established.

**Trend observations (bounded confidence):**
- **Validated-object use:** fsnotify's change is one concrete example of validating and then using the same referenced object. It supports a useful secure-coding principle, not a claim of a new subsystem-wide trend.
- **Lock scope versus blocking side effects:** the nfsd fix is a concrete example of avoiding a potentially blocking lease operation under a parent lock. It reinforces a recurring kernel design review question: identify waits/callbacks under locks and prove the lock ordering/forward progress.

**Lesson 117 source evidence:** [regulator core](https://github.com/torvalds/linux/blob/v7.4-rc6/drivers/regulator/core.c), [provider API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/driver.h), [consumer API](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/consumer.h), [machine constraints](https://github.com/torvalds/linux/blob/v7.4-rc6/include/linux/regulator/machine.h), [regulator documentation](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/driver-api/regulator.rst). No regulator-specific upstream feature merge is claimed.

**Classification and limitations:** mainline commits were checked through the GitHub torvalds/linux commit history and exact commit diff. Kernel.org supplied release and linux-next labels. No newer linux-next snapshot than next-20261209 was visible. No linux-next-only/proposed patch is promoted. Full linux-next diff scan, regulator subsystem PR/lore review and local git log/blame remain incomplete. No build, KUnit, benchmark, PMIC measurement or hardware test is claimed.


## Checkpoint 2026-12-10 — 14:12 IST (Lesson 118)

### Repository comparison

- Inspected main before selecting the lesson: Lesson 117 is latest; interview bank ends at Question 1296; Lesson 118 did not exist. Read Lesson 117, Lesson 107 (remoteproc/RPMsg/mailbox/SCMI overview), progress, curriculum, upstream checkpoint, driver track and READMEs.
- Lesson 107 already covers SCMI's role in the firmware architecture. Lesson 118 therefore narrows to Performance protocol internals, OPP/level translation, CPUFreq policy sharing, ordinary transfers, fast channels, limits and notifications.
- Added Questions 1297–1306 with 4 fundamentals, 3 source/API, 2 debugging and 1 architecture/trade-off question.

### Release and integration status checked

- Kernel.org index on 2026-12-10: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**; linux-next **next-20261209** (2026-12-09). 5.15.227 and 5.10.276 are marked EOL. Sources: [kernel.org](https://www.kernel.org/) and [release policy/status](https://www.kernel.org/releases.html).
- No newer linux-next snapshot than next-20261209 was visible.
- Linus mainline history currently exposes the 7.4-rc6 fix merges already noted in the previous checkpoint: [workqueue 07aa4b0](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), [cgroup 469d8be](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36), [sched_ext 1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396), [libcrypto c19bf10](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789) and [arm64 compat-vDSO 6718b91](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb). These were not counted as new since the previous 13:19 checkpoint because current commit metadata predates that checkpoint and they were already recorded in Lesson 116's earlier checkpoint.
- The [SCMI shared-memory/protocol-table patch series posted 2026-11-16](https://lists.openwall.net/linux-kernel/2026/11/16/1904) was found as historical proposed/review material. It describes uninitialized reg_io_width selection and missing protocol-ID table handling. It predates the last checkpoint; final merged/released status was not independently established here. It is not presented as a new feature or released behavior.
- No new SCMI Performance-specific mainline merge or post-checkpoint linux-next/proposed change was positively established. Therefore **no material upstream delta** is recorded for this interval; no artificial trend is inferred.

### Current upstream briefing (context, not new delta)

1. **Merged mainline — workqueue freeze/thaw:** the already-recorded fix addresses a pending unbound workqueue item that could stall after thaw. Driver impact: resume paths relying on freezable workqueues need liveness validation. [Merge](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f).
2. **Merged mainline — cgroup freezer/task iteration:** fixes frozen-state and task-iteration races. Driver impact: do not infer device/workqueue quiescence from a single task/cgroup state observation. [Merge](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36).
3. **Merged mainline — sched_ext fork/class-change lifecycle:** prevents enable/disable accounting errors while a task is still being forked. Driver impact: a concrete example of lifecycle state transitions racing with publication. [Merge](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396).
4. **Merged mainline — crypto cache maintenance:** adds a missing dcache flush in AES-XTS/CBC-CTS wrapper fast paths. Driver impact: CPU cache maintenance and device DMA coherency are distinct contracts; do not transfer this fix mechanically to a driver. [Merge](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789).
5. **Merged mainline — arm64 compat-vDSO build correctness:** gates AArch64-only inline assembly helpers away from AArch32 compat-vDSO compilation. Driver impact: architecture-specific inline asm must be validated across compat build targets. [Commit](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb).

### Trend observations

- **No new trend asserted.** The current interval adds no newly verified post-checkpoint evidence. Previous checkpoint observations remain hypotheses to track, not claims strengthened by these already-known merges.
- **SCMI protocol complexity is observable in source:** Performance implementation has separate message and fast-channel paths, level/OPP mapping and notification handling. This is an implementation observation, not evidence of a new upstream trend.
- **Firmware policy is multi-agent:** Linux CPUFreq QoS/limits and firmware-side limits can interact. This is an architectural interpretation grounded in pinned SCMI interfaces and consumer code; platform-specific arbitration must be confirmed from firmware documentation.

### Lesson and validation status

- Lesson 118 source baseline is v7.4-rc6. Exact files inspected: drivers/firmware/arm_scmi/perf.c, include/linux/scmi_protocol.h, drivers/cpufreq/scmi-cpufreq.c, drivers/firmware/arm_scmi/driver.c, drivers/firmware/arm_scmi/shmem.c and include/trace/events/scmi.h.
- OPP model and source/trace commands are instructional; not executed. No kernel build, SCMI transport/firmware test, CPUFreq benchmark, KUnit, kselftest, trace capture, audio DSP workload, physical clock/rail measurement or hardware validation is claimed.
- GitHub source and repository files/history were inspected. Full local git log/git blame, complete SCMI subsystem PR review and full lore archaeology remain outstanding. No proprietary firmware behavior inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active. No previous lesson was overwritten.
- Next candidate: **Lesson 119 — SCMI transport internals and reliability: shared-memory channel state, mailbox signaling, transfer IDs/sequences, timeout/recovery and fault injection**, subject to fresh inspection.


## Checkpoint 2026-12-10 — 15:16 IST (Lesson 119)

### Release and integration status

- Kernel.org currently lists mainline **7.4-rc6** (2026-12-06), stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**, and linux-next **next-20261209** (2026-12-09). The kernel.org page still marks 5.15.227 and 5.10.276 EOL. Sources: [kernel.org index](https://www.kernel.org/) and [release policy](https://www.kernel.org/releases.html).
- linux-next mirror branch/tag view shows next-20261209 as latest; no next-20261210 snapshot was visible.
- Queried recent Linus mainline commits and compared their timestamps and subjects with the 2026-12-10 14:12 IST checkpoint. The newest visible relevant merges are not new to this interval. **No material post-checkpoint upstream delta is claimed.**

### 3–8 item upstream briefing

No new 3–8-item interval briefing is warranted: the current check did not establish new post-checkpoint changes. The following are retained as context only and must not be counted as new findings:

1. **Merged mainline — workqueue freeze/thaw liveness:** [07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f). The merge explains an unbound pending work item could stall after freeze/thaw when no inactive work existed. Driver implication: test resume work progress, not merely successful thaw.
2. **Merged mainline — cgroup freezer/task iteration:** [469d8be6](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36). Fixes freezer state and task-iterator races. Driver implication: one state observation is not proof every asynchronous producer is quiescent.
3. **Merged mainline — sched_ext fork/class transition:** [1746acc7](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396). Prevents duplicate enable/disable state transitions while a task is being forked. Engineering implication: lifecycle state transitions need serialization with object publication.
4. **Merged mainline — Xen XSA-544–547:** [a05103f5 merge](https://github.com/torvalds/linux/commit/a05103f5540130b1e8f2ebb8836b04c6f28cc504), including [multiqueue multicast serialization](https://github.com/torvalds/linux/commit/eefd1a52182c4b44dfff3eaaf2b987bbf25ca23d), [stale hash configuration reset](https://github.com/torvalds/linux/commit/d369d8cad458e6d1cc66b92a3f9e03c7286b7b45), [PCI config bounds validation](https://github.com/torvalds/linux/commit/dfcc1c2997bae07570f819a21d1a6cf4c904e955) and [xenbus device lifetime reference](https://github.com/torvalds/linux/commit/9a4a429a9682a019397fe138615ea4aa99c6203b). Commit messages describe NAPI concurrency across queues, protocol state surviving disconnect, bounds validation and deferred lifetime. These are earlier than this checkpoint and already present in the prior watch history.
5. **Merged mainline — NFS lease/parent-lock ordering:** [e844957d](https://github.com/torvalds/linux/commit/e844957d87c06463e4a63eae5a2544b9fec88b31). Avoids a potentially blocking lease operation while holding the parent lock. General lesson: identify blocking side effects under locks and prove forward progress.
6. **Merged mainline — crypto cache maintenance and arm64 compat build:** [c19bf102](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789) adds a dcache flush in AES wrapper fast paths; [6718b911](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb) gates AArch64-only inline-asm helpers away from compat-vDSO. These are context, not new trends.

### Trend observations

- **No new trend asserted.** This interval contains no positively established new evidence beyond the previous checkpoint. Existing trend hypotheses remain hypotheses.
- **Source-observed SCMI architecture:** v7.4-rc6 has distinct protocol/core, transport, shared-memory and mailbox layers. This is an implementation observation, not a new upstream trend.
- **Engineering interpretation — timeout is not cancellation:** Linux waiter timeout does not prove remote firmware stopped executing. Recovery must account for late responses, non-idempotent operations and channel/token reuse; exact guarantees are protocol/platform-specific.
- **Engineering interpretation — transport observability is layered:** a mailbox event, validated SCMI response, firmware-reported performance level and measured physical rail/clock are different evidence. Correlate them rather than treating one as proof of all others.

### Lesson 119 relevance and evidence

- Lesson 119 deepens Lessons 107 and 118 without repeating them: transaction allocation/matching, shared-memory publication and ordering, mailbox signaling, timeout-vs-cancel, stale response ambiguity, IRQ/timeout double-finalization, firmware restart, bounded backpressure and teardown.
- Source links are pinned to v7.4-rc6 for SCMI core driver.c, shmem.c, mailbox.c, common.h, protocol API, mailbox framework APIs and SCMI trace events.
- No new SCMI transport merge or post-checkpoint SCMI PR/lore series was verified. Full linux-next diff scan and exhaustive SCMI maintainer/lore archaeology remain incomplete.
- Labs are model/source/trace instructions only; no C execution, kernel build, KUnit, sanitizers, firmware/transport test, trace capture or hardware test is claimed.


## Checkpoint 2026-12-10 — 16:11 IST (Lesson 120)

### Release and integration status

- Kernel.org index checked at 16:11 IST: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06); linux-next **next-20261209** (2026-12-09). Kernel.org still labels 5.15.227 and 5.10.276 EOL. Sources: [kernel.org archive](https://cdn.kernel.org/) and [release policy](https://www.kernel.org/releases.html).
- Gitiles linux-next tag **next-20261209** resolves to tag object **0e01c5826b375c5eb9268316519dc8a052d78556**, commit **15908e5a31434d8e401f705a065ad534c8a6b22a**. The merge log includes page-cache headers, agents, HiSilicon, TSM, fwctl, CRC, KUnit, capabilities, power sequencing, IOMMUFD, KSPP, sysctl, EFI and CXL trees. This is **linux-next integration**, not merged mainline or released functionality.
- GitHub mainline commit index shows Dec 10 merges: workqueue **07aa4b0**, cgroup **469d8be**, sched_ext **1746acc**, libcrypto **c19bf10**, arm64 compat-vDSO **6718b91**. These are already included in the 15:16 checkpoint's context and are not claimed as new post-checkpoint changes. [Mainline commit index](https://github.com/torvalds/linux/commits).
- No newer linux-next snapshot than next-20261209 was visible. No new post-15:16 SCMI-specific mainline merge or SCMI notification/discovery proposal was positively established in this run.

### 3–8 item upstream briefing

No new 3–8 item post-checkpoint mainline briefing is warranted. Do not re-label previously recorded commits as fresh changes. Relevant integration observation only: next-20261209 includes the IOMMUFD, fwctl, KSPP and power-sequencing trees in the daily integration snapshot; each remains **linux-next** until merged by Linus. No specific commit from those trees is promoted here without a verified diff and maintainer rationale.

### Trend observations

- **No new cross-release trend asserted.** One linux-next snapshot is not evidence of a trend.
- **Source/engineering observation:** SCMI discovery, event delivery and transport completion are separate layers. A notification callback is not proof of a physical resource transition.
- **Engineering interpretation:** multi-agent resource management makes requested, effective and constrained state distinct. Client policy should reconcile against authoritative protocol state where the specification requires it.
- **Validation priority:** event callback lifetime, subscription rollback, stale event after firmware restart and bounded event-storm handling deserve KUnit/sanitizer/fault-injection coverage. This is a lesson-derived engineering recommendation, not a newly merged kernel feature.

### Lesson 120 status and gaps

- Published Lesson 120 on SCMI protocol discovery, version/attribute/command capability checks, notification subscription, callback context, multi-agent semantics, event ordering/coalescing, restart, SoC/audio examples and a C11 reconciliation model.
- Added Questions 1317–1326 (4 fundamentals, 3 source/API, 2 debugging, 1 design trade-off).
- Source baseline is v7.4-rc6. Exact release-pinned source links and source-inspection commands are included. The model and labs are instructional and unexecuted.
- Web/source review did not establish a new SCMI-specific PR/lore series since the last checkpoint. Full linux-next SCMI path diff, subsystem pull-request review, exhaustive lore archaeology, local git log/blame and platform firmware specification review remain outstanding.
- No kernel build, C lab execution, KUnit, KCSAN, KASAN, lockdep, firmware notification/restart test, trace capture, DSP/audio test or physical clock/voltage validation is claimed.


## Checkpoint 2026-12-10 — 17:17 IST (Lesson 121)

### Release and integration status

- Kernel.org index refreshed at 17:17 IST: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06); 5.15.227 and 5.10.276 marked EOL. Latest visible linux-next remains **next-20261209** (2026-12-09). Sources: [kernel.org index](https://www.kernel.org/) and [release policy](https://www.kernel.org/releases.html).
- The linux-next mirror lists next-20261209; no next-20261210 tag was visible at this check. Daily integration status must not be represented as Linus mainline or released functionality.
- Refreshed [Linus mainline commit index](https://github.com/torvalds/linux/commits). Dec 10 merge groups visible: workqueue **07aa4b0**, cgroup **469d8be**, sched_ext **1746acc**, libcrypto **c19bf10**, arm64 compat-vDSO **6718b91**. All were already included in the 16:11 IST checkpoint. Dec 9 Xen/NFS changes also predate that checkpoint. **No new post-16:11 mainline merge is positively established.**

### Upstream briefing

No new 3–8 item interval briefing is warranted: there are no positively verified new post-checkpoint changes. Do not repeat prior commits as fresh activity. Relevant existing commit links and old/new analysis remain in the 16:11 checkpoint.

### Trend observations

- **No new trend asserted.** No repeated evidence since the previous checkpoint.
- **Source/engineering observation:** SCMI sensor telemetry is separate from thermal policy and physical actuation. A sample, notification, cooling-device state, frequency request and measured clock/rail are distinct evidence.
- **Engineering interpretation:** sample freshness and timestamp provenance should be first-class policy inputs. A stale plausible reading can be more hazardous than an explicit read error.
- **Validation priority:** timestamp/session reset, bounded event queues, sensor callback teardown and thermal/audio deadline correlation deserve fault-injection and trace coverage. These are lesson-derived recommendations, not new upstream features.

### Lesson 121 relevance and evidence

- Published Lesson 121 on sensor discovery/descriptors, reading modes, timestamp clock domains, freshness, thermal integration, bounded telemetry and firmware restart.
- Added Questions **1327–1336** (4 fundamentals, 3 source/API, 2 debugging, 1 design trade-off).
- Source baseline v7.4-rc6; source links pin SCMI, thermal and public protocol header paths. Platform firmware contract required for sensor IDs, units, timestamps, sampling and notification guarantees.
- C11 freshness/hysteresis model and source commands are instructional only and were not executed. No kernel build, KUnit, sanitizers, firmware, trace, thermal, audio or physical sensor test is claimed.
- Full linux-next SCMI sensor diff, subsystem PR/lore review, local git log/blame and target firmware documentation remain outstanding.


## Checkpoint 2026-12-10 — 18:14 IST (Lesson 122)

### Release and integration status

- Kernel.org index refreshed at 18:14 IST: mainline **7.4-rc6** (2026-12-06), stable **7.3.8** (2026-12-06), LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194** (2026-12-06). 5.15.227 and 5.10.276 are marked EOL. Latest visible linux-next remains **next-20261209**; no next-20261210 tag was visible. [Kernel.org](https://www.kernel.org/) and [release policy](https://www.kernel.org/releases.html).
- Refreshed Linus mainline log. Since the 17:17 checkpoint, newly visible merged mainline entries include [b83b037 ternary-nospec merge](https://github.com/torvalds/linux/commit/b83b037), [a881f0a EROFS fixes merge](https://github.com/torvalds/linux/commit/a881f0a), [cdbff99 tracing probes fixes merge](https://github.com/torvalds/linux/commit/cdbff99), and [e844957 NFS server fixes merge](https://github.com/torvalds/linux/commit/e844957). The merge log also shows [a05103f Xen XSA544 merge](https://github.com/torvalds/linux/commit/a05103f). These are merged mainline, not stable release claims. [Current Linus log](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/%2Blog).
- The visible mainline entries do not show a new thermal subsystem pull after the previous checkpoint. No thermal-specific linux-next or proposed change was positively verified in this interval. A full thermal tree pull-request/lore audit remains outstanding.

### Interval briefing (classified)

1. **Merged mainline — speculative-execution helper series:** b83b037 merges the ternary-nospec work; component commits add helper and x86/arm64 implementations and convert selected call sites. This is security hardening, not a thermal feature. Compatibility review should focus on architecture support and generated code; validate affected bounds/type-check paths and architecture builds. [Merge](https://github.com/torvalds/linux/commit/b83b037).
2. **Merged mainline — EROFS fixes:** a881f0a integrates EROFS fixes in the 7.4-rc7 cycle. Filesystem metadata/read validation is relevant to storage reliability but unrelated to thermal policy. Review exact constituent commits before backporting. [Merge](https://github.com/torvalds/linux/commit/a881f0a).
3. **Merged mainline — tracing probes fixes:** cdbff99 integrates trace/probe fixes. Observability tools are part of kernel validation infrastructure; do not infer a thermal behavior change from a tracing merge. [Merge](https://github.com/torvalds/linux/commit/cdbff99).
4. **Merged mainline — NFS server fixes:** e844957 integrates NFSd fixes. Relevant to VFS/network filesystem reliability, not the thermal framework. [Merge](https://github.com/torvalds/linux/commit/e844957).
5. **Merged mainline — Xen XSA544:** a05103f integrates Xen security advisory fixes. Hypervisor users should inspect constituent changes and affected backport trees. [Merge](https://github.com/torvalds/linux/commit/a05103f).
6. **Released/stable — thermal power_allocator NULL dereference correction:** CVE-2026-143455 describes a supported no-passive/no-active-trip configuration where power_allocator dereferenced a NULL trip pointer while updating zone instances. Fixed in mainline 7.4-rc1 by [d3515092](https://github.com/torvalds/linux/commit/d3515092f1bff9cfb4d99ea82dcd4ac66f32f50d), stable 7.3.6 by [fc28db21](https://github.com/torvalds/linux/commit/fc28db21ba3f6d449fa93fe1ededa3ca90310f28), and identified stable backports include [6.18 fix](https://git.kernel.org/stable/c/a51779512fd1a8555f17a59f662de6b1a7db0692) and [6.12 fix](https://git.kernel.org/stable/c/92bbe16fa31693144e199b2843fc46e0959a6712). Root cause and affected configurations are documented by the CVE announcement. [CVE announcement](https://lists.openwall.net/linux-cve-announce/2026/12/05/46).

### Trend observations (evidence-bounded)

- **Thermal configuration must be treated as adversarially sparse:** CVE-2026-143455 is concrete evidence that valid absence of active/passive trips must be handled safely. This is a specific defect, not by itself a broad trend claim.
- **Control-loop observability needs multiple state layers:** sensor sample, trip state, governor target, cooling-device state and physical response are distinct. This is engineering interpretation derived from framework boundaries, not a new upstream feature.
- **No new trend asserted** from the small post-checkpoint mainline interval; no repeated evidence for a new thermal, power or cooling-device direction.

### Lesson 122 status and limitations

- Published Lesson 122 on thermal zones/trips, governors, thermal instances, cooling devices, CPUFreq/devfreq cooling, concurrency/lifetime, empty-trip failure handling, sensor-to-policy latency and DSP/audio/NoC integration.
- Added Questions **1337–1346** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off).
- Source baseline v7.4-rc6. Source links pin thermal core, headers, governors, CPUFreq cooling and documentation. Platform trip topology, units, sensor semantics and actuator state mapping remain board/firmware specific.
- C hysteresis model and source-navigation lab are instructional and **not executed**. No kernel build, KUnit, kselftest, KASAN, KCSAN, lockdep, thermal hardware, sensor calibration, cooling actuator, CPUFreq/devfreq, audio/DMA or physical SoC validation is claimed.
- Full local git log/blame, exhaustive linux-next thermal diff, thermal maintainer pull-request/lore review and target-board thermal model/schematic review remain outstanding. No proprietary hardware behavior inferred.
- Six learning paths and dedicated driver lifecycle/capstone remain active; prior lessons preserved. Next candidate: **Lesson 123 — CPUFreq cooling and thermal pressure: policy limits, scheduler capacity, frequency invariance and deadline-aware DSP/CPU interactions**, subject to fresh inspection and non-duplication check.




## Checkpoint 2026-12-10 — Lesson 123 / 19:14 IST

### Release and tree status

- Kernel.org at 19:14 IST: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**. Latest visible linux-next is **next-20261209**; no next-20261210 tag was visible. linux-next remains an integration tree, not a released kernel. [Kernel archives](https://cdn.kernel.org/) · [release policy](https://www.kernel.org/releases.html) · [linux-next tags](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Interval briefing and classification

1. **Merged mainline — workqueue freeze/thaw stall fix:** [07aa4b02beee4a457f4d96b3a26d1a51faa2538f](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), merge message dated 2026-12-09 UTC. The merge description states that after freeze/thaw, work queued on an unbound workqueue could stall until an unrelated work item completed, potentially indefinitely. The fix addresses a pending pwq with no inactive work items. **Old behavior:** a queued item could remain blocked behind an unrelated completion after thaw. **New behavior:** the workqueue path handles that empty-inactive-work condition rather than depending on an unrelated completion. Driver impact: thermal policy, telemetry and firmware-recovery paths that depend on unbound workqueues should include freeze/thaw stress. Validate queue progress, ordering, cancellation and teardown; do not infer a thermal-specific change. Backport assessment must include the exact target workqueue implementation and dependencies. [Linus merge record](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/master).
2. **Merged mainline context — ternary-nospec:** [b83b037](https://github.com/torvalds/linux/commit/b83b037), already recorded in the prior checkpoint. Security hardening using data dependencies to constrain selected speculative accesses; no new interval claim.
3. **Merged mainline context — EROFS, tracing probes, NFSd and Xen XSA544:** [a881f0a](https://github.com/torvalds/linux/commit/a881f0a), [cdbff99](https://github.com/torvalds/linux/commit/cdbff99), [e844957](https://github.com/torvalds/linux/commit/e844957), [a05103f](https://github.com/torvalds/linux/commit/a05103f). These remain prior checkpoint context, not newly discovered thermal functionality.

No new CPUFreq/thermal-specific mainline pull, linux-next change or proposed/review series was positively verified in this interval. Full subsystem PR and lore review remains outstanding.

### Trend observations (bounded)

- A concrete workqueue fix demonstrates that freeze/thaw correctness can affect deferred driver policy and telemetry progress. One fix is not enough evidence to claim a broad trend.
- CPUFreq policy bounds, observed frequency, scheduler thermal pressure and system fabric throughput are distinct state dimensions. This is engineering interpretation of subsystem boundaries, not a newly merged feature.
- No new repeated-evidence trend asserted.

### Lesson 123 and validation status

- Published [Lesson 123 — CPUFreq Cooling, Thermal Pressure and Scheduler Capacity](lessons/00-foundations/lesson-123-cpufreq-cooling-thermal-pressure-scheduler-capacity.md). Topics: shared CPUFreq policies, cooling state mapping, requested/effective/observed frequency, thermal pressure, frequency invariance, architecture-specific capacity, CPU hotplug, deferred work and DSP/NoC/audio deadline correlation.
- Added Questions **1347–1356** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off).
- Source links are pinned to v7.4-rc6 CPUFreq, thermal cooling, scheduler and arm64 trees. Capacity model and source-navigation lab are instructional and **not executed**. No kernel build, KUnit, kselftest, CPU hotplug stress, trace capture, benchmark, firmware/DSP/audio or physical SoC validation is claimed.
- Full local git blame, CPUFreq/scheduler maintainer PR and lore archaeology, exhaustive linux-next diff and target-platform topology validation remain outstanding. No proprietary hardware behavior inferred.
- Six learning paths and driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: **Lesson 124 — CPUFreq driver internals and transition mechanisms**, subject to fresh inspection.



## Checkpoint 2026-12-10 — Lesson 124 / 20:10 IST

### Release and integration status

- Kernel.org: mainline **7.4-rc6**, stable **7.3.8**, LTS **6.18.67**, **6.12.121**, **6.6.164**, **6.1.194**; 5.15.227 and 5.10.276 marked EOL. Latest visible linux-next **next-20261209**; no next-20261210 tag found. [Kernel.org](https://www.kernel.org/) · [release policy](https://www.kernel.org/releases.html) · [linux-next mirror](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Interval briefing and precise classification

1. **Merged mainline, already present at the previous checkpoint:** [07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), workqueue unbound pending-pwq freeze/thaw stall. Not a new interval finding.
2. **Merged mainline, history refreshed but timestamp predates previous checkpoint:** [469d8be](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36) cgroup/freezer/task-iteration races; [1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396) sched_ext fork/class-change enable/disable race; [c19bf10](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789) crypto dcache flush/link correction; [6718b91](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb) arm64 compat vDSO assembler constraint fix. These are v7.4-rc6 mainline history, not claimed as new since 19:14 and not stable release claims.
3. **Released/stable review context, not a new feature:** [342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7](https://github.com/torvalds/linux/commit/342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7), CPUFreq force-target on resume. Stale policy->cur could trigger equality short-circuit and skip .target() for relevant target-based drivers lacking .get(). The fix sets force_target during resume and adjusts policy limit bookkeeping. Exact commit diff was inspected. A 6.18.67-rc1 stable review discussion exists: https://kernelthread.org/t/20261204100627.522266145%40linuxfoundation.org. Do not assume inclusion in every stable tarball without checking its changelog/commit ancestry.
4. No new CPUFreq-specific mainline merge, linux-next-only CPUFreq patch or proposed/review series after the last checkpoint was positively established. The visible linux-next tag remains next-20261209.

### Evidence-backed engineering observations

- **Cache is not hardware truth across suspend:** the force-target fix is concrete evidence. Driver resume should re-establish or verify operating point rather than blindly trust policy->cur.
- **Fast switch is a strict execution-context contract:** v7.4-rc6 driver documentation and core API require non-sleeping, serialized behavior; blocking SCMI/regulator work is incompatible with that path.
- **Shared-resource arbitration weakens frequency-as-throughput assumptions:** OPP/clock/regulator/SCMI boundaries mean policy request, clock readback and delivered DSP/NoC service are separate measurements. This is engineering interpretation, not a newly merged kernel feature.

No new repeated-evidence trend is asserted from this short interval.

### Lesson 124 and validation

- Published [Lesson 124 — CPUFreq Driver Internals: Policy Lifecycle, Transitions and Recovery](lessons/00-foundations/lesson-124-cpufreq-driver-internals-transitions-policy-lifecycle.md). Covers callback contracts, per-policy lifetime, fast/slow transition paths, OPP sequencing, firmware arbitration, suspend/resume stale state, hotplug and remove races.
- Added Questions **1357–1366** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off).
- C model and source-inspection lab are instructional and **not executed**. No kernel build, KUnit, kselftest, suspend/resume hardware test, hotplug stress, firmware transition, trace capture or audio/DSP HIL validation is claimed.
- Exact commit 342d3a73c5dbc2f1cd0c5142e2d11bda4dc54cd7 diff and metadata were inspected; full CPUFreq maintainer-tree/lore review, exhaustive linux-next diff, local git blame and board-specific power sequencing review remain outstanding.
- Six learning paths and driver lifecycle/capstone remain active; prior lessons preserved. Next candidate: **Lesson 125 — CPUFreq governors and scheduler-driven performance control**.


## Authoritative checkpoint — 2026-12-10 21:17 IST

- Re-inspected main before authoring: Lesson 124 is latest; Lesson 125 path was absent. Interview bank ends at Question 1366. The authoritative progress tail records Lesson 124 at 20:10 IST. Older README/masterclass README summaries and curriculum headers are stale snapshots; use the dated progress tail for sequence.
- Published [Lesson 125 — CPUFreq Governors and Scheduler-Driven Performance Control](lessons/00-foundations/lesson-125-cpufreq-governors-schedutil-pelt.md). Scope: PELT, schedutil update-util path, rate limiting, frequency invariance, policy constraints, transition modes, hotplug/callback lifetime and SoC audio/DSP/NoC deadline analysis.
- Added Questions **1367–1376** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off) with answer checkpoints.
- Kernel.org checked 2026-12-10 21:17 IST: mainline **7.4-rc6** (2026-12-06); stable **7.3.8**; LTS **6.18.67, 6.12.121, 6.6.164, 6.1.194**; 5.15.227 and 5.10.276 marked EOL; latest listed linux-next **next-20261209**. No next-20261210 tag visible. Sources: https://www.kernel.org/ and https://www.kernel.org/releases.html.
- Linus merge review: latest selected mainline scheduler merge visible is [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/bb8d40b86d3f662f4ada53fcc36853d0f879821a), dated 2026-12-06, scheduler urgent fixes including a race between set_cpus_allowed_ptr() and CPU hotplug plus preparatory refactoring. This predates the previous 20:10 IST checkpoint; not new interval activity. No later post-20:10 merge or CPUFreq/schedutil-specific pull was positively verified. Prior workqueue/cgroup/sched_ext/crypto/arm64 items remain prior checkpoint context.
- **Upstream briefing:** no material new release/linux-next/mainline delta positively established after the 20:10 checkpoint. The scheduler hotplug merge is retained as context only. Classification: merged mainline, not a newly released feature. Kernel.org confirms next-20261209; no next-20261210 snapshot is listed. Subsystem PR and lore review for schedutil proposals was not exhaustive.
- Trend interpretation: (1) scheduler CPU-affinity/hotplug serialization remains a concrete correctness concern, supported by the Dec 6 scheduler fix; (2) policy frequency, actual frequency, scheduler capacity and fabric throughput remain distinct observability dimensions. The latter is engineering interpretation, not a new upstream feature. No trend inferred from a single commit.
- Lesson sources are pinned to v7.4-rc6 schedutil, scheduler, CPUFreq core/header and documentation. The C PELT-like decay model and sysfs/tracefs commands are instructional; **not executed**. No kernel build, KUnit, kselftest, hotplug stress, governor switch, trace capture, benchmark, firmware/DSP/audio or hardware validation is claimed.
- Full local git log/blame, exhaustive schedutil/CPUFreq linux-next diff, complete subsystem PR/lore review and target-board DVFS/firmware contract validation remain outstanding. No proprietary behavior inferred.
- Six learning paths and the dedicated driver lifecycle/capstone remain active. Previous lessons preserved. Next candidate: Lesson 126, selected only after fresh repository inspection.



## Authoritative checkpoint — 2026-12-10 22:18 IST (Lesson 126)

### Release and integration status

Kernel.org checked 2026-12-10 22:18 IST:
- Mainline: **7.4-rc6** (2026-12-06)
- Stable: **7.3.8** (2026-12-06)
- LTS: **6.18.67, 6.12.121, 6.6.164, 6.1.194** (2026-12-06)
- EOL labels: **5.15.227** and **5.10.276**
- Latest listed linux-next: **next-20261209**; no next-20261210 snapshot listed.
Sources: [kernel.org](https://www.kernel.org/) · [active release policy](https://www.kernel.org/releases.html) · [linux-next](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### 3–8 item upstream briefing

1. **Merged mainline — workqueue fixes, Dec 10:** [07aa4b0](https://github.com/torvalds/linux/commit/07aa4b0), merge of wq-for-7.4-rc6-fixes. The previous checkpoint already recorded the pending-pwq freeze/thaw stall class; retain as mainline integration context, not a new driver API. Deferred telemetry and policy work must still have bounded progress and teardown.
2. **Merged mainline — cgroup/freezer fixes, Dec 10:** [469d8be](https://github.com/torvalds/linux/commit/469d8be), cgroup-for-7.4-rc6-fixes. Relevant to task iteration/freezer state and lifecycle reasoning. Do not infer a new scheduler policy from a cgroup correctness merge.
3. **Merged mainline — sched_ext fixes, Dec 10:** [1746acc](https://github.com/torvalds/linux/commit/1746acc), sched_ext-for-7.4-rc6-fixes. The merge history records a fork/class-change enable/disable race fix. This is sched_ext/BPF scheduler lifecycle work, not a change to ordinary fair scheduling policy.
4. **Merged mainline, earlier than this interval — scheduler affinity/hotplug race:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6. Ingo Molnar's merge message describes the race between set_cpus_allowed_ptr() and CPU hotplug. The [maintainer/syzbot explanation](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2612.0/11604.html) reconstructs IRQ-thread affinity update, stopper migration, CPU offline and migrate_disable/enable interleaving. Fix chooses a valid fallback runqueue when the chosen CPU is no longer allowed. This is important source archaeology for Lesson 126 but is not a new post-21:17 change.
5. **Merged mainline, Dec 9 adjacent subsystem context:** [a05103f](https://github.com/torvalds/linux/commit/a05103f), Xen XSA544 merge. Relevant to virtualized device/interrupt lifecycle; not a scheduler feature.
6. **Merged mainline, Dec 9 adjacent subsystem context:** [e844957](https://github.com/torvalds/linux/commit/e844957), NFS server fixes. Not directly relevant to the current scheduler lesson.

The Dec 10 commit list was checked via [Linus mainline history](https://github.com/torvalds/linux/commits). The list above is intentionally filtered; it is not an exhaustive merge dump.

### Lesson 126 source archaeology and impact

- Exact scheduler fix: [bb8d40b diff/commit](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a).
- Maintainer discussion explains the triggering syzbot sequence: IRQ affinity changes wake IRQ threads; `set_cpus_allowed_ptr()` selects a CPU; that CPU can go offline before stopper migration completes; the task's current CPU and allowed mask can diverge; later migration-disable/enable exposes the invariant violation.
- The fix's fallback selection and helper refactoring make the migration land on a valid allowed CPU. Hardware/driver impact: IRQ threads, pinned workers, cpusets and hotplug need race-safe affinity handling; driver code should use supported affinity APIs, not scheduler internals.
- Backport caution: scheduler locking and helper dependencies are coupled; do not transplant a one-line conceptual fix without the full target-branch patch series and stress testing.

### Trend observations (bounded)

- **Concurrency across lifecycle domains:** the Dec 6 affinity/hotplug fix plus Dec 10 cgroup and sched_ext lifecycle fixes show several distinct task-state/CPU-lifecycle races being corrected. This is a short-window observation, not proof of a broad trend.
- **Scheduler policy is not end-to-end latency:** EEVDF fairness, affinity, CPU capacity, CPUFreq, IRQ service, DMA and NoC bandwidth are distinct system dimensions. This is engineering interpretation, not a newly merged feature.
- **No linux-next promotion:** kernel.org still lists next-20261209; no newer snapshot or specific proposed scheduler series was positively verified in this run.

### Lesson 126 and validation

- Published [Lesson 126 — CPU Scheduling Internals: Runqueues, Wakeups, Migration and Load Balancing](lessons/00-foundations/lesson-126-cpu-scheduling-runqueues-wakeups-migration-load-balancing.md).
- Added Questions **1377–1386** (4 fundamentals, 3 source/API, 2 debugging, 1 architecture trade-off).
- Pinned sources: v7.4-rc6 scheduler core/fair/topology/header, EEVDF and scheduler documentation; exact Dec 6 commit and maintainer discussion linked.
- pthread affinity lab is instructional and **not executed**. No kernel build, KUnit, kselftest, perf trace, syzkaller, CPU-hotplug stress, sanitizers, hardware, firmware or audio validation is claimed.
- Full local git blame, exhaustive scheduler PR/lore review, linux-next tree diff and target-board IRQ topology validation remain outstanding. No proprietary hardware history inferred.
- Six learning paths and driver lifecycle/capstone remain active; previous lessons preserved. Next candidate: Lesson 127, after fresh repository inspection.


 
## Authoritative checkpoint — 2026-12-10 23:18 IST (Lesson 127)

### Release and integration status
Kernel.org/CDN checked at 23:18 IST: mainline 7.4-rc6; stable 7.3.8; LTS 6.18.67, 6.12.121, 6.6.164, 6.1.194; 5.15.227 and 5.10.276 EOL; latest listed linux-next next-20261209. No next-20261210 snapshot shown. Sources: [CDN kernel.org](https://cdn.kernel.org/) · [release policy](https://www.kernel.org/releases.html) · [linux-next](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Interval briefing and classification
1. **No material new delta after 22:18 IST was positively established.** Dec 10 mainline commits below were already present in the previous checkpoint and are not newly merged in this interval.
2. **Merged mainline, Dec 10 — workqueue:** [07aa4b02](https://github.com/torvalds/linux/commit/07aa4b02beee4a457f4d96b3a26d1a51faa2538f), wq-for-7.4-rc6-fixes; prior context for deferred-work progress/teardown.
3. **Merged mainline, Dec 10 — cgroup/freezer:** [469d8be](https://github.com/torvalds/linux/commit/469d8be630a2ade5da000b06bd1e12412400af36), cgroup-for-7.4-rc6-fixes; task/freezer lifecycle correctness, not new scheduler policy.
4. **Merged mainline, Dec 10 — sched_ext:** [1746acc](https://github.com/torvalds/linux/commit/1746acc780bfdb79d27e0dfbba66c6a737d89396), fork/class-change enable/disable race correction; not EAS or ordinary fair scheduling.
5. **Merged mainline, Dec 10 — crypto:** [c19bf10](https://github.com/torvalds/linux/commit/c19bf10219fda08c9dcaa8aea6a9d324e2348789), dcache flush/link correction; adjacent cache correctness context.
6. **Merged mainline, Dec 10 — arm64:** [6718b91](https://github.com/torvalds/linux/commit/6718b91131e0bfc85d0579a2857a9f3f8332cefb), compat vDSO assembler constraint/build correction.
7. **Merged mainline, earlier context:** [bb8d40b86d3f662f4ada53fcc36853d0f879821a](https://github.com/torvalds/linux/commit/bb8d40b86d3f662f4ada53fcc36853d0f879821a), Dec 6 scheduler set_cpus_allowed_ptr()/CPU-hotplug migration race; predates prior checkpoint and is not a new EAS feature.

History: [torvalds/linux commits](https://github.com/torvalds/linux/commits). No post-22:18 scheduler/EAS-specific merge or subsystem pull was positively identified. No new proposed/review EAS series or next-only EAS change confirmed. Relevant PR/lore coverage is not exhaustive.

### Lesson 127 source and engineering implications
- Published [Lesson 127 — Scheduler Domains, NUMA and Energy-Aware Scheduling](lessons/00-foundations/lesson-127-scheduler-domains-numa-energy-aware-scheduling.md).
- Exact baseline links pinned to v7.4-rc6: Documentation/scheduler/sched-energy.rst, sched-capacity.rst, Documentation/power/energy-model.rst, kernel/sched/topology.c, fair.c, energy.c, kernel/power/energy_model.c, include/linux/energy_model.h and schedutil.
- EAS depends on heterogeneous capacity, EM performance-domain cost data and scale-invariant utilization/governor assumptions. Scheduler root-domain boundaries and EM performance domains are not interchangeable; exclusive cpusets can make one EM domain intersect multiple root domains.
- A CPU placement prediction is not CPUFreq acknowledgement, DSP scheduling, NoC bandwidth reservation or audio deadline guarantee. Validate CPU, memory locality, DMA, firmware and interconnect separately.

### Bounded trend observations
- Short-window workqueue, cgroup/freezer and sched_ext fixes address distinct lifecycle races. This is not evidence of scheduler redesign or EAS trend.
- EAS is a cross-framework contract among scheduler topology, EM provider data and schedutil/frequency invariance: documented architecture, not a new merge.
- CPU energy prediction can diverge from total SoC energy and workload deadlines due to shared rails, memory locality, DSP, DMA and NoC. Engineering interpretation only.

### Validation and gaps
Lesson 127 labs are instructional and **not executed**. No kernel build, KUnit, kselftest, trace capture, calibrated power measurement, hotplug/cpuset stress, NUMA migration, firmware/DSP or physical SoC validation is claimed. No local git clone/log/blame was available; full local blame, exhaustive linux-next diff, relevant maintainer PR/lore review and board-specific EM calibration remain outstanding. No proprietary hardware behavior inferred. Previous checkpoints retained; six learning paths and driver lifecycle/capstone remain active.


## Authoritative checkpoint — 2026-12-11 00:11 IST (Lesson 128)

### Release/integration status
Kernel.org checked at 00:11 IST: mainline **7.4-rc6**; stable **7.3.8**; LTS **6.18.67, 6.12.121, 6.6.164, 6.1.194**; 5.15.227 and 5.10.276 EOL. Latest linux-next listed is **next-20261209**; the integration mirror also lists next-20261208 and next-20261207. Sources: [kernel.org](https://www.kernel.org/) · [release status](https://www.kernel.org/releases.html) · [linux-next branches](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Interval briefing: since 2026-12-10 23:18 IST
1. **Merged mainline — MM TLB batching correctness:** [ecdd76e78d56d51bf195362dadf8860d861b0a35](https://github.com/torvalds/linux/commit/ecdd76e78d56d51bf195362dadf8860d861b0a35), merge of mm-core-7.4-rc7. The pull description calls out a counter overflow in batched TLB flushing during unmap (notably reclaim/migration), theoretically triggerable by unprivileged users and capable of leaving stale writable TLB entries. The diff separates pending and flushed batch counters and changes wrap handling. Hardware/driver implication: migration/unmap correctness and writable-translation revocation are security/correctness boundaries; stale TLB state is not merely a performance issue. Backport the complete dependency-aware fix, not a hand-copied counter change. Validate reclaim/migration/unmap stress, architecture TLB behavior, KCSAN/lockdep where applicable and targeted regression tests.
2. **Merged mainline — s390 memory and parser robustness:** [15e8f9651c2027eaee7a0db01a8a219876f47287](https://github.com/torvalds/linux/commit/15e8f9651c2027eaee7a0db01a8a219876f47287), s390-7.4-4. The merge message identifies malformed SCLP GDS parsing that could loop or read out of bounds, plus set_memory handling of identity-map holes and crash-kernel protection using a virtual rather than physical address. This is architecture-specific; do not generalize s390 identity-map semantics to arm64/x86. Driver lesson: validate firmware-provided record lengths and address domains, and keep virtual/physical address contracts explicit.
3. **Proposed/review — NUMA signal for non-migratable memory:** [Qiliang Yuan's 8-patch sched/numa series](https://lore.kernel.org/linux-mm/20261206-feat-numab-series-v1-0-2af21ad24718@linux.dev/). It proposes accessed-bit sampling for DMA-pinned folios, hugetlb and DAX mappings, then feeding node-locality observations into task placement/load balancing. It discusses secondary MMUs and per-process thread sample sharing. Motivation: ordinary hinting-fault balancing skips memory it cannot migrate and consequently loses a locality signal. This is **not merged, not linux-next-confirmed here and not released**. The cover letter reports VM-only results for specific topologies and describes shared-buffer limitations; those results are author-reported, not independently reproduced.
4. **linux-next:** latest listed snapshot remains next-20261209. No newer snapshot was visible; no next-only status is inferred for the proposed NUMA series.
5. **No other selected new subsystem merge** was positively established for this short interval. Avoid treating unrelated commit noise as trend evidence.

### Source/call-path and compatibility notes
- TLB fix: unmap/reclaim/migration paths accumulate pending flush work and later flush translations. Counter wrap must not make pending and completed generations appear equal. The merge diff changes mm_struct batch accounting and flush-side synchronization. Architecture TLB implementations and backport branch structure must be checked before backport.
- s390 fix: crash-kernel protection now passes the virtual mapping address to set_memory helpers; page-table walkers skip holes only within the defined identity-map range. SCLP parsers reject malformed event entries. The impact is limited to s390 paths in this merge.
- NUMA proposal: existing task_numa_work()/hinting-fault feedback does not sample the same way for non-migratable mappings. Proposed mm page-table walk tests/clears accessed bits and accounts accesses by folio node; later patches influence task placement. This adds scan and secondary-MMU correctness questions. Review thread is proposal evidence, not acceptance.

### Bounded trend observations
- **MM translation revocation is a correctness boundary:** the new TLB batching fix is concrete evidence that batching counters must preserve revocation semantics under large unmap/migration workloads. One merge is a change, not by itself a broad trend.
- **NUMA balancing has a visibility/mobility tension:** the proposed series highlights a design gap where safe non-migration also removes the normal hinting-fault signal. This is one proposal, not yet an established merged trend.
- **Firmware/input parsing and address-domain correctness remain recurring engineering concerns:** s390 fixes are architecture-specific examples; no universal trend claim is made from this single pull.

### Lesson 128 and validation
- Published [Lesson 128 — NUMA Balancing, Memory Locality and Task/Page Migration](lessons/00-foundations/lesson-128-numa-balancing-memory-locality-task-page-migration.md).
- Added Questions 1397–1406.
- Exact baseline sources pinned to v7.4-rc6: NUMA memory policy docs, kernel/sched/fair.c, mm/memory.c, mm/mempolicy.c, mm/migrate.c, mm/rmap.c and page migration docs.
- NUMA topology and bounded C microbenchmark labs are instructional and **not executed**. No kernel build, KUnit, kselftest, NUMA migration stress, KVM/VFIO/RDMA, physical SoC, DSP or audio validation claimed.
- Full local git blame and exhaustive linux-next diff/subsystem maintainer review remain outstanding. No proprietary platform history inferred.


## Upstream checkpoint — 2026-12-11 01:16 IST (Lesson 129)

Compared with the 2026-12-11 00:11 IST checkpoint (Lesson 128).

### Release and integration status
- **Mainline pre-release:** v7.4-rc6 (kernel.org listing dated 2026-12-06).
- **Stable:** v7.3.8.
- **Longterm:** v6.18.67, v6.12.121, v6.6.164, v6.1.194.
- **EOL listings:** v5.15.227 and v5.10.276.
- **Latest linux-next visible:** next-20261209. No next-20261210/11 snapshot was visible in the inspected kernel.org/Google Git listing.
- Sources: [kernel.org current releases](https://www.kernel.org/), [release policy](https://www.kernel.org/releases.html), [linux-next branches and commits](https://kernel.googlesource.com/pub/scm/linux/kernel/git/next/linux-next/).

### Briefing (3–8 items; status kept explicit)

1. **Merged mainline, prior context only:** Dec 10 Linus merges include workqueue 07aa4b0, cgroup/freezer 469d8be, sched_ext 1746acc, crypto c19bf10 and arm64 compat-vDSO 6718b91. These were already present at the prior 00:11 checkpoint; no later mainline merge is positively established in this interval. [Linus commit history](https://github.com/torvalds/linux/commits/master).
2. **Proposed/review:** linux-mm topic index lists a DAMON core 32-bit overflow fix in region merging (Dec 10). The index exposes subject and thread count, but the individual patch/diff and disposition were not verified here. Do not treat as merged. [linux-mm archive](https://lore.kernel.org/linux-mm/).
3. **Proposed/review:** linux-mm topic index lists MGLRU reclaim scan-accounting fixes (Dec 10). Exact patch IDs and merge status were not established; treat as review-only evidence. [linux-mm archive](https://lore.kernel.org/linux-mm/).
4. **Proposed/review:** [sched/numa v6 series](https://lore.kernel.org/linux-mm/topics_new.html) is listed as "stop VMA scan filters from gating promotion". It appears to refine the promotion eligibility path from the previously recorded non-migratable-memory sampling proposal; the archive listing alone does not establish acceptance or release.
5. **Maintainer discussion, not API:** [Dec 9 memory hotness/promotion meeting notes](https://lore-kernel.gnuweeb.org/linux-mm/20261209205032.95343-1-ravis.opensrc%40gmail.com/T/) record concern about adding source-node/swap parameters directly to reclaim and discussion of a generalized migration interface for promotion, demotion and ordinary migration. Follow-up patch was discussed, not confirmed merged.
6. **Released/stable:** kernel.org lists v7.3.8 and LTS versions above; this is release status, not evidence that the proposed DAMON/MGLRU patches are present in those trees.

### Evidence-backed observations (bounded, not overclaimed)
- Multiple same-day MM review threads cover DAMON region accounting and MGLRU scan accounting. This is evidence of active correctness work in observation/reclaim accounting, not proof of a redesign.
- NUMA promotion eligibility is being refined across a v6 review series. Treat as ongoing review, not released behavior.
- Maintainer discussion favors separating generic migration intent (promote/demote/ordinary migration) from reclaim-specific controls; this is a design direction under discussion, not an accepted API.
- DAMON/DAMOS itself remains a policy/observation framework: sampling is approximate and "tried" differs from "applied". This is established documentation, not a newly merged feature.

### Lesson 129 source and engineering relevance
- [DAMON design, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/mm/damon/design.rst)
- [DAMON usage, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/usage.rst)
- [DAMON reclaim, v7.4-rc6](https://github.com/torvalds/linux/blob/v7.4-rc6/Documentation/admin-guide/mm/damon/reclaim.rst)
- [DAMON core](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/core.c), [sysfs](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/sysfs.c), [reclaim module](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/damon/reclaim.c), [memory tiers](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/memory-tiers.c), [vmscan](https://github.com/torvalds/linux/blob/v7.4-rc6/mm/vmscan.c).
- Hardware implications: proactive reclaim shifts work earlier but can cause refault/writeback and NVMe contention; tier migration must respect pin ownership, hotplug, TLB and secondary-MMU invalidation; audio/DSP shared buffers need explicit allocation/pin semantics and deadline measurements.
- Compatibility/backport: no proposed series is recommended for backport. For stable backports, require a merged fix and dependency review against the target branch; DAMON sysfs attributes and memory-tier interfaces are version/config dependent.
- Validation: inspect DAMOS tried/applied/quota stats, VM scan/steal/refault/demotion counters, PSI, writeback, NVMe latency, migration failures and application p99. KUnit/kselftest, fault injection, memory hotplug and KVM/VFIO validation remain platform-dependent.

### Evidence limits
The public archive topic index was inspected, but complete individual patch series, subsystem maintainer pull requests, full lore review discussions and a local git log/blame were not exhaustively fetched. No local source build, kernel test, DAMON activation, tier migration, CXL/NVMe, DMA, DSP/audio or physical hardware test was run. Do not claim otherwise.


## Upstream checkpoint — 2026-12-16 05:16 IST (Lesson 130)

Compared with the last dated checkpoint, 2026-12-11 01:16 IST.

### Release and integration state
- **Mainline pre-release:** Linux v7.4-rc7, published Dec 13.
- **Stable:** v7.3.9, published Dec 14.
- **Longterm:** v6.18.68, v6.12.122, v6.6.165 and v6.1.195, published Dec 14.
- **EOL:** v5.15.227 and v5.10.276.
- **Latest linux-next:** next-20261215, dated Dec 15.
- Primary source: [kernel.org](https://www.kernel.org/) and [release policy](https://www.kernel.org/releases.html).

### Briefing: selected changes and review (status explicit)

1. **Merged mainline — virtio/vhost/vDPA pull, Dec 14:** [741be8d29b7ed4f9410ff8e70589e93b816f150a](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/741be8d29b7ed4f9410ff8e70589e93b816f150a). Michael Tsirkin's pull message explicitly cites a vDPA regression introduced in the -rc cycle plus older vhost/virtio bugs. Changes include vhost-vdpa VA/IOTLB validation and zero-size unmap rejection, mlx5 vDPA workqueue/lock and VQ cleanup fixes, and virtio queue/balloon changes. Old behavior admitted invalid/ambiguous mapping inputs or had cleanup/locking issues; new checks reject invalid operations and correct cleanup/notification behavior. Call paths include vhost-vdpa mapping, mlx5 VQ setup/removal and virtqueue callback enable. Driver impact: validate mapping lengths/IOVA ranges, unwind partially created queues, never flush work under a lock that the worker needs, and re-test notification races. Backports require per-fix dependency review; do not assume whole pull applies cleanly to older vhost APIs.
2. **MM subsystem integration tree, not yet confirmed Linus-merged:** [mm-stable review status, Dec 13](https://kernel.googlesource.com/pub/scm/linux/kernel/git/akpm/mm.git/%2B/refs/tags/mm-stable-2026-12-13-20-23). The pull summary contains memcg memory.high enforcement cleanup for remote charges/kernel threads, memory.high/memory.swap.high overflow fixes, MGLRU reclaim scan accounting, DAMOS core-filter selection, vmalloc/ioremap mapping batching, userfaultfd fixes and cgroup selftest error handling. This is **subsystem integration/pull candidate**, not mainline/released status. Old versus new details are described in the pull summary; individual commit diffs were not all fetched. Risks include throttle bypass/over-throttle, changed reclaim attribution and mapping/scan regressions. Validate 32/64-bit boundaries, cgroup selftests, PSI, reclaim and mapping stress before adoption/backport.
3. **Proposed/review — OOM teardown ordering:** [linux-mm archive, Dec 14](https://lore-kernel.gnuweeb.org/linux-mm/?t=20261214160749) lists revisions around when MMF_OOM_SKIP becomes visible relative to page-table release and RCU barriers. Review concern: OOM victim visibility must not let another selector race address-space teardown or stale references. This is not merged functionality; test concurrent OOM, exit_mmap, RCU readers and memory pressure if a patch is accepted.
4. **Proposed/review — MGLRU accounting:** same archive lists v2 fixes for overflow in proportional reclaim protection and honoring the scan_folios page budget. The intended old/new behavior is indicated by subjects, but exact diff/disposition was not verified. Do not claim released.
5. **Proposed/review — userfaultfd and VMA locking:** archive lists lost-wakeup and missing-entry wait fixes plus VMA read-lock API error-code/RCU changes. These affect fault waiters, write-protect and page movement; require stress around wakeup ordering and concurrent VMA modification. No acceptance inferred.
6. **Mainline release-candidate milestone:** [v7.4-rc7 commit](https://github.com/torvalds/linux/commit/0c2bc7e77f8a46125d6da37a048612fe7dd4be24), Dec 13. RC is pre-release, not stable.
7. **linux-next:** next-20261215 is the latest listed snapshot. No claim that any individual review patch above is included until the relevant tree diff is checked.

### Evidence-backed trend observations (bounded)
- **Memcg enforcement/accounting correctness:** multiple subsystem items address memory.high/swap.high arithmetic, remote charge enforcement and cgroup selftest failure paths. This supports an active correctness theme; it does not establish a new memcg architecture.
- **Reclaim accounting discipline:** MGLRU scan-budget/proportional-protection proposals and DAMOS filter placement work show repeated attention to accounting the work actually done versus work requested. Individual changes remain in their stated integration/review states.
- **Asynchronous lifetime and wakeup ordering:** OOM/RCU, userfaultfd waiters, vDPA workqueue locking and virtqueue callback fixes all require producer/consumer teardown reasoning. This is a cross-subsystem engineering observation, not a single kernel feature.
- **Device memory correctness:** virtio/vDPA mapping and queue cleanup fixes reinforce the importance of strict IOTLB validation and unwind after partial setup. Do not generalize beyond the inspected pull.

### Source archaeology and compatibility
- Linus mainline history shows the Dec 14 vhost merge and its maintainer pull rationale. [Kernel.org Linus history](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/master).
- MM pull status and reviewed-patch statistics are recorded in [Andrew Morton's mm-stable tag](https://kernel.googlesource.com/pub/scm/linux/kernel/git/akpm/mm.git/%2B/refs/tags/mm-stable-2026-12-13-20-23). A subsystem tree is not the same as Linus mainline.
- Review subjects and timestamps are visible in [linux-mm archive](https://lore-kernel.gnuweeb.org/linux-mm/?t=20261214160749). Exact per-patch disposition remains unverified.
- Stable backports: only backport a confirmed fix with its dependencies and target-branch semantics reviewed. Never backport a proposal or a whole integration pull based solely on a topic summary.

### Lesson 130 connection and validation
- Lesson 130: [Memory Cgroups, PSI, Reclaim and OOM Management](lessons/00-foundations/lesson-130-memory-cgroups-psi-reclaim-oom-management.md).
- Source baseline v7.4-rc7: cgroup-v2 docs, PSI docs, memcontrol.c, vmscan.c, oom_kill.c, cgroup core, psi.c and cgroup selftests.
- Hardware implications: memory.high stalls can delay audio/DSP users; memory.max OOM must not be confused with device quiescence; pinned DMA buffers may not be reclaimable; virtio/vDPA mapping validation and queue unwind are relevant to virtualized I/O.
- Labs are instructional and unexecuted. No kernel build, cgroup stress, OOM injection, PSI trigger, KUnit, selftests, DMA, virtio, DSP/audio or hardware validation claimed.
- Full local git blame and exhaustive patch-by-patch MM/vDPA mailing-list review remain outstanding.


## Upstream checkpoint — 2026-12-23 05:48 IST (Lesson 131)

Compared with the last dated checkpoint, 2026-12-16 05:16 IST.

### Release and integration state

- **Mainline released:** Linux v7.4, tagged Dec 20. Tag commit: [87b69755cfd30f028f8f8822a7f1ea88036f7d88](https://github.com/torvalds/linux/commit/87b69755cfd30f028f8f8822a7f1ea88036f7d88).
- **Stable:** v7.3.10 (Dec 19).
- **Longterm:** v6.18.70 (Dec 20), v6.12.123, v6.6.166 and v6.1.196 (Dec 19).
- **EOL:** v5.15.227 and v5.10.276.
- **Latest linux-next listed:** next-20261221 (Dec 21). This is an integration snapshot, not a release.
- Sources: [kernel.org current releases](https://www.kernel.org/), [kernel.org release policy](https://www.kernel.org/releases.html), [linux-next snapshot](https://cdn.kernel.org/).

### Briefing — selected changes (classification explicit)

1. **Released mainline baseline:** v7.4 was tagged Dec 20. This is the source baseline for Lesson 131. v7.5 merge-window work below is newer mainline development, not part of the v7.4 release.
2. **Merged mainline — MM 7.5 merge-window pull, Dec 22:** [d544377548e72e2c9e3e1f30121799f77030d16b](https://github.com/torvalds/linux/commit/d544377548e72e2c9e3e1f30121799f77030d16b). David Hildenbrand's pull summary lists batching PTE-mapped large folios in GUP-fast, release semantics in set_page_refcounted(), memcg memory.high enforcement rework, vma_flags_t/mmap_prepare conversion, TLB ordering fixes during reclaim, and MGLRU changes. The GUP series reduces repeated per-PTE reference/pincount work while retaining per-page unshare and PTE-safety rules. The refcount change publishes a fully initialized page with release ordering so speculative GUP-fast references cannot observe partially initialized pincount state on weakly ordered systems. Pull details: https://lkml.iu.edu/2612.2/11342.html. The individual GUP-fast review explains the per-PTE cost and batching rationale: https://lkml.iu.edu/2611.1/09325.html and https://lkml.iu.edu/hypermail/2611.1/09333.html. Do not call these v7.4 stable features.
3. **Merged mainline — IOMMUFD, Dec 21/22:** [9fc5f7c9f134ac982b8c2257167e808c90afbc49](https://github.com/torvalds/linux/commit/9fc5f7c9f134ac982b8c2257167e808c90afbc49). Adds IOMMU_GET_RECOMMENDED_RESERVATIONS and IOMMU_IOAS_RESERVE_IOVAS. A VMM can query host-bridge MMIO windows that may be routed as PCIe peer-to-peer traffic and opt to reserve corresponding IOVA ranges in an IOAS. The interfaces are advisory/opt-in; existing userspace behavior is unchanged. The pull also fixes object lifetime/UAF and pinned-page error paths, including unmapping a failing batch before releasing pins and accounting the hw_queue page array to memcg. Diff summary: https://code.danielnagel.at/github-mirror/linux/commit/9fc5f7c9f134ac982b8c2257167e808c90afbc49. Driver/VMM impact: validate reservation ranges and ordering, keep IOAS lifetime separate from page-pin lifetime, and test P2P windows behind switches. Backports require the new UAPI and IOMMU core dependencies.
4. **Merged mainline — RDMA, Dec 22:** [c912c0c963de8cfd561de2f7711a06eb3a623f6c](https://github.com/torvalds/linux/commit/c912c0c963de8cfd561de2f7711a06eb3a623f6c). Jason Gunthorpe's pull includes mlx5 adversarial mode for confidential-computing guests with a strict IOMMU, plus generalized completion actions. The stated motivation is preventing a rogue device from compromising the kernel when strict IOMMU protection is expected. Treat the claimed coverage as maintainer/vendor scope, not a universal device guarantee. Pull: https://lkml.iu.edu/2612.2/15428.html.
5. **Proposed/RFC — folio-range pin interface, not merged:** [Nov 18 RFC](https://lists.openwall.net/linux-kernel/2026/11/18/3543) proposes returning folio ranges rather than a page array for selected pinning paths, building on GUP-fast batching. This is design exploration only; no released API or downstream adoption is implied.
6. **Previously merged context, not a new delta:** [0c96cc29d5403fd53da416cbb3689282fecf5b24](https://github.com/torvalds/linux/commit/0c96cc29d5403fd53da416cbb3689282fecf5b24), Dec 15, fixes a race where deferred THP splitting could race with migration freeing an unmapped anonymous folio. It predates the Dec 16 checkpoint and is retained as context for folio lifetime, not counted as a new change in this interval.

### Bounded trend observations

- **MM lifetime correctness spans page references, folio initialization and translation invalidation:** GUP-fast batching, release ordering in set_page_refcounted(), and the earlier THP migration/shrinker fix are separate concrete changes. They support a correctness theme, not a claim that one new pinning architecture has been adopted.
- **IOMMUFD is exposing more explicit address-space policy:** advisory PCIe P2P IOVA reservations and object-lifetime fixes show continued work on VMM/IOMMU address-space safety. This is a bounded observation from this merge.
- **MM maintainer integration is becoming more component-oriented:** the Dec 20 pull explains routing memblock, slab, core and page_alloc through component trees and integrating them into one MM PR. Maintainer-stated workflow change; not a kernel API change.
- **Tool-assisted bug finding is acknowledged, but not a broad trend proof:** the IOMMUFD pull says several bugs were probably found by AI review and syzkaller. Record this as maintainer commentary for this pull, not evidence that AI-generated patches are generally accepted or correct.

### Lesson 131 relevance and validation

- Primary source baseline pinned to v7.4: Documentation/core-api/pin_user_pages.rst, mm/gup.c, include/linux/mm.h, include/linux/mm_types.h, mm/mmu_notifier.c, include/linux/mmu_notifier.h, mm/migrate.c, RDMA umem and tools/testing/selftests/mm/gup_test.c.
- GUP-fast batching is in the merged MM 7.5 merge-window pull. Its old path performed repeated per-PTE folio-reference/pincount and related work; the new path scans compatible consecutive PTEs for the same folio and batches the remaining reference grabs while preserving unshare/protection/lockless-PTE rules. Hardware impact is lower CPU overhead for hot pinning users such as O_DIRECT, io_uring registered buffers and RDMA registration; it does not change the requirement to unpin only after device quiescence.
- The set_page_refcounted() ordering change uses release semantics so speculative readers such as GUP-fast do not observe a page before folio/pincount initialization is visible. This matters especially on weakly ordered architectures; it is not a replacement for the pin/unpin API contract.
- IOMMUFD reservation ioctls are advisory and opt-in. They address PCIe P2P routing windows and IOVA allocation policy, not page pinning, DMA cache coherency or device reset lifetime.
- Compatibility/backport: v7.5 merge-window changes must not be described as present in v7.4 stable. Backport individual fixes only after reviewing dependencies, UAPI additions, IOMMU core helpers and the target branch's GUP internals.
- Validation: gup_test pin-fast/basic benchmarks; concurrent fork/munmap/mprotect/mremap; THP split/collapse; partial pin/map failure; notifier invalidation; device reset/hot-unplug; IOMMU fault injection; KASAN/KCSAN/lockdep; RDMA/VFIO/GPU HIL; audio period tail latency. Only the bounded mlock observer was executed for Lesson 131. No kernel GUP, DMA, IOMMU, RDMA, SVA or hardware test is claimed.

### Evidence limits

Public kernel.org release state, Linus mainline history, MM maintainer pull details, IOMMUFD/RDMA merge records and GUP-fast review messages were inspected. A local source clone/git log/blame and exhaustive review of every patch in the MM and RDMA pulls were not available. No new trend is claimed from one commit alone.
