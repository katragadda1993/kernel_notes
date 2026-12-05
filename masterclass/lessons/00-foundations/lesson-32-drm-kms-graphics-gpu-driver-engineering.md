# Lesson 32 — DRM/KMS Graphics Architecture and GPU Driver Engineering

**Source baseline:** Linux v7.4-rc5, with post-baseline mainline fixes explicitly classified separately.  
**Audience:** kernel beginners progressing to graphics/SoC driver engineering.  
**Suggested time:** 90–120 minutes.

## Learning objectives

By the end, explain the DRM device model; distinguish GEM, TTM, dma-buf and fences; trace an atomic KMS commit; reason about framebuffer/BO pinning and scanout lifetime; describe vblank/page-flip completion; and design a safe GPU/display reset and remove sequence.

## Why this subsystem exists

Linux graphics grew from device-specific framebuffer interfaces toward a shared DRM infrastructure so display modesetting, memory objects, command submission, synchronization and userspace ABI could be coordinated across drivers. KMS separates display configuration from rendering. Atomic modesetting makes a proposed display state explicit and validates it before hardware programming. GEM provides common buffer-object infrastructure; TTM adds placement/eviction management used by drivers with more complex VRAM/system-memory domains. These are different layers, not competing names for one allocator.

## Architecture and data flow

**Display path:** userspace atomic ioctl → DRM atomic state construction → object/property validation → driver atomic_check → prepare/commit tail → acquire/pin framebuffer backing storage → program plane/CRTC/encoder/bridge state → latch at hardware boundary → vblank/page-flip event → release old state and references.

**Rendering path (driver-dependent):** userspace submits commands through a driver ABI → validate command buffers/resources → schedule job → reserve dependencies → GPU execution → dma_fence signals → dependent work/page flips may proceed.

**Memory path:** GEM object or TTM buffer object → backing pages/VRAM placement → DMA/IOMMU mapping as required → framebuffer plane pitches/offsets/formats → display engine scanout. A dma-buf shares storage across devices; an implicit/explicit fence communicates completion. Sharing memory does not by itself establish producer/consumer ordering.

## Core objects

- `drm_device`: one DRM device and its driver operations/features.
- `drm_file`: per-open-file client state; lifetime may outlive device unplug notification.
- `drm_mode_config`: KMS object registry/configuration.
- `drm_plane`, `drm_crtc`, `drm_encoder`, `drm_connector`: display pipeline objects. Modern drivers may use bridges and panels downstream of encoders.
- `drm_framebuffer`: metadata describing one or more memory planes, formats, pitches and offsets; it is not the memory allocation itself.
- GEM object: driver/shared object abstraction; TTM BO additionally participates in placement, reservation and eviction.
- `dma_fence` / `dma_resv`: asynchronous completion and reservation dependencies.
- `drm_pending_vblank_event`: userspace event lifetime associated with a commit/page flip.

## Atomic KMS walkthrough

1. Userspace issues TEST_ONLY or a real atomic commit with object properties.
2. Core builds a new `drm_atomic_state`; state duplication and object locks protect concurrent updates.
3. Driver `atomic_check` validates combinations: format/modifier, plane scaling, bandwidth, clock, routing, shared PLL and memory constraints.
4. Commit preparation obtains resources and waits for required dependencies. Nonblocking commits must not sleep in the ioctl's critical path.
5. Commit tail performs modeset disables/enables, plane updates and bridge operations in the ordering required by the driver.
6. Hardware latch/flip completion is asynchronous. Vblank IRQ or hardware event signals completion and emits the requested event/fence.
7. Old framebuffer/BO references and pins are released only when hardware can no longer fetch from them.

Exact source entry points (v7.4-rc5):
- DRM core: https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/gpu/drm
- Atomic helpers: https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/gpu/drm/drm_atomic_helper.c
- Atomic ioctl: https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/gpu/drm/drm_atomic_uapi.c
- KMS helpers: https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/gpu/drm
- GEM core: https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/gpu/drm/drm_gem.c
- TTM: https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/gpu/drm/ttm
- dma-buf: https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/dma-buf
- dma-fence: https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/dma-buf/dma-fence.c
- Documentation: https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/gpu

## GEM, TTM, dma-buf and synchronization

GEM is a common object model and handle infrastructure, not a universal physical-memory allocator. TTM handles buffer placement/eviction and resource management for drivers that need it. A framebuffer references a buffer object plus layout metadata. dma-buf exports/imports shared storage between drivers; attachment mapping is device-specific and can yield different DMA addresses/SG layouts. Reservation objects coordinate implicit fences. Explicit sync passes fences directly.

For an SoC display + camera + GPU pipeline, a camera may write a dma-buf, GPU may transform it, then display scans it out. Each producer/consumer transition needs a valid fence dependency and mapping/cache ownership. Do not assume identical IOVA across devices or that a fence alone performs cache maintenance.

## IRQ, vblank, reset and lifetime

- Hard IRQ work should acknowledge/latch minimal status and defer operations that may sleep.
- Vblank counters/events need correct enable/disable reference accounting and wrap-safe sequence handling.
- A page-flip event must be delivered once; error/reset paths must not leave userspace waiting forever.
- GPU job completion fences and display commit completion are related but not identical.
- On reset/unplug: stop new submissions/commits, disable or mask hardware interrupts, synchronize IRQs, cancel/drain workers, stop DMA/scanout, resolve or signal outstanding fences with errors, then release mappings/BOs and finally device-private state.
- Device removal does not imply all `drm_file` references vanish immediately. Use the subsystem's unplug/open-file lifetime patterns.

## SoC integration examples

- Display controller fetches framebuffers over AXI/NoC; atomic_check must reject bandwidth/clock combinations the fabric cannot sustain.
- Shared PLLs with HDMI/DSI/DP bridges require cross-object clock validation and ordered enable/disable.
- IOMMU mappings are per display/GPU/camera device; dma-buf attachment maps for each consumer.
- Runtime PM must keep display clocks, power domains and memory interconnect votes active while scanout or command execution needs them.
- DSP-produced video frames or AI accelerator outputs can feed KMS via dma-buf, but synchronization and format/modifier compatibility remain explicit design constraints.

## Debugging scenarios

1. **Black screen after atomic commit:** inspect TEST_ONLY result, connector/bridge detect, plane format/modifier, pitch/offset, clocks, power domains, pinctrl, IOMMU faults and vblank IRQ.
2. **Corruption/tearing:** check producer fence wait, dma-buf attachment mapping, cache synchronization on non-coherent systems, descriptor/framebuffer lifetime and latch boundary.
3. **Page-flip event never arrives:** inspect vblank enable refs, IRQ status/ack, CRTC state transition, commit-tail completion and reset races.
4. **GPU hang during suspend:** stop submissions, drain scheduler/jobs, signal fences, runtime-PM usage, reset sequencing and IRQ/work cancellation.
5. **Memory pressure/slow allocation:** inspect TTM placement/eviction, pin counts, reservation locks, shrinker behavior and fragmentation; do not confuse GEM handles with pinned scanout references.

## Common failure modes

- Freeing old framebuffer storage before scanout has latched the new state.
- Treating dma-buf sharing as implicit synchronization.
- Reusing DMA addresses across different IOMMU domains.
- Sleeping in atomic/IRQ context.
- Returning success from atomic_check without validating shared bandwidth/clock constraints.
- Leaking vblank references or page-flip events on commit failure.
- Releasing BOs while GPU jobs or display fetches remain active.
- Runtime-suspending a shared power/clock domain still used by another pipeline.
- Resetting hardware without invalidating stale completion/interrupt state.

## Runnable lab

Directory: [lesson-32-drm-kms-lab](lesson-32-drm-kms-lab/).

```sh
make clean check
make clean check CFLAGS='-O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer'
```

Expected output:
```
DRM/KMS model: 12 assertions passed
SUMMARY: 0 failure(s)
```

The model checks atomic-check/prepare/arm failure unwind, framebuffer pin accounting, pending-fence lifetime, vblank references, stop gating and integer overflow. It is a userspace lifecycle model, not a DRM emulator or hardware test.

## Exercises

- **Beginner:** draw a plane→CRTC→encoder/bridge→connector path and explain framebuffer metadata versus backing GEM object.
- **Intermediate:** extend the model with two pending commits and reject releasing the old framebuffer until its fence completes.
- **Advanced:** design a nonblocking atomic commit for two CRTCs sharing a PLL and interconnect budget; explain locking, rollback and vblank completion.
- **Staff:** diagnose a camera→GPU→display pipeline corruption report on a non-coherent SoC with per-device IOMMU domains and runtime PM.

## Source archaeology and evidence classification

The v7.4-rc5 baseline is the teaching API reference. A later mainline DRM fixes merge, [2076c0591c1f](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/2076c0591c1f232f3c1e6ce047f189bcf59610b4), includes fixes for dma-fence timestamp ordering, TTM BO cleanup, Panthor partial unmaps/syncobj handling, Nouveau interrupt masking and display bridge reset/disable behavior. This is **merged mainline after the v7.4-rc5 tag**, not a feature to assume in that tag. The subsystem merge message is evidence of scope; inspect individual diffs before backporting.

A separate DRM misc fixes merge, [f4d779ddb87d](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/f4d779ddb87df93d193db5a1f01feea1c9057c60), documents timestamp ordering, TTM BO lifetime and partial unmap fixes. These repeated fixes support an engineering observation that graphics correctness heavily depends on synchronization and object lifetime; they do not prove a new general trend from one merge alone.

## References

- [DRM/KMS documentation](https://docs.kernel.org/gpu/)
- [DRM driver internals](https://docs.kernel.org/gpu/drm-internals.html)
- [DRM memory management](https://docs.kernel.org/gpu/drm-mm.html)
- [dma-buf documentation](https://docs.kernel.org/driver-api/dma-buf.html)
- [DMA API HOWTO](https://docs.kernel.org/core-api/dma-api-howto.html)
- [Linux v7.4-rc5 DRM source](https://github.com/torvalds/linux/tree/v7.4-rc5/drivers/gpu/drm)

## Knowledge check

1. Why is framebuffer metadata not the allocation?
2. What does atomic_check guarantee, and what must it not do?
3. Why can dma-buf import produce a different DMA address on each device?
4. When is the old framebuffer safe to unpin?
5. Why are GPU job fences and vblank/page-flip completion distinct?
6. What must be drained before freeing device-private memory on unplug?
