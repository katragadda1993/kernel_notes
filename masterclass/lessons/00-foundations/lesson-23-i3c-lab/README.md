# Lesson 23 lab — I3C bus-management state model

This lab is a deterministic C11 userspace model of selected Linux I3C core contracts. It is **not** an I3C electrical/protocol emulator, controller driver, target controller, or hardware test.

## Requirements

- GCC or Clang with C11 support
- `make`
- Optional: AddressSanitizer and UndefinedBehaviorSanitizer support

## Build and run

```sh
make clean all
make test
make sanitize
```

Expected final line:

```text
SUMMARY: 28 checks, 0 failure(s)
```

## What is modeled

- I2C and I3C address-slot separation, including a legacy I2C address reserved before DAA.
- Unique 48-bit PID checking and deterministic PID ordering as an approximation of DAA arbitration winners.
- Preferred dynamic-address reservation and a SETDASA-like static-address preassignment.
- ENTDAA-like assignment of remaining unaddressed targets.
- Bus normal-use versus maintenance exclusion, corresponding conceptually to the Linux I3C bus rw-semaphore.
- CCC support/error handling.
- Preallocated IBI slots, maximum payload enforcement, queue exhaustion, disable/drain and free ordering.
- Hot-Join-triggered DAA for a late target.
- HDR-DDR capability intersection across controller, bus configuration and target, plus even-byte Data Word validation.
- Shutdown rejection of new transfers and DAA.

## Deliberate simplifications

The model sorts PIDs to produce a deterministic arbitration order; it does not generate open-drain bit waveforms, BCR/DCR wire exchange, CCC framing, parity, T-bit, CRC, bus timing, clock stretching, or electrical arbitration. It uses a small synthetic address table and one HDR mode. The model's `normal_begin()`/`maintenance_begin()` flags are sequential assertions, not a pthread concurrency proof and not a replacement for the kernel's `rw_semaphore`, `ibi_lock`, spinlocks or workqueues.

The model's IBI handler is a counter, not an actual kernel workqueue callback. It demonstrates slot ownership and drain-before-free requirements only.

## Suggested hardware follow-up

On a non-production I3C board, capture SDA/SCL during RSTDAA/ENTDAA, GETPID/GETBCR/GETDCR, ENEC/DISEC, an IBI, Hot-Join and one SDR/HDR transfer. Record controller revision, bus mode, target PID/BCR/DCR, assigned address, SCL rate, pull-up configuration, IRQ count, DMA mapping device, IOMMU stream ID and runtime-PM state. Do not assume the synthetic output predicts hardware timing or behavior.

## Upstream source baseline

Linux `v7.4-rc5`:

- `drivers/i3c/master.c`
- `include/linux/i3c/master.h`
- `include/linux/i3c/device.h`
- `drivers/i3c/device.c`
- `drivers/i3c/master/dw-i3c-master.c`
- `drivers/i3c/master/mipi-i3c-hci/core.c`
- `drivers/i3c/master/mipi-i3c-hci/dma.c`
- `drivers/i3c/hub.c`
- `Documentation/devicetree/bindings/i3c/i3c.yaml`
