# Lesson 33 lab — virtualization lifecycle model

This is a deterministic C11 userspace model, not a KVM/VFIO/IOMMU emulator.

## Build and run

```sh
make clean check
make clean check CFLAGS='-O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer'
```

Expected output:

```
Virtualization lifecycle model: 10 assertions passed
SUMMARY: 0 failure(s)
```

## What it models

- Virtqueue descriptor ownership transitions.
- Rejection of invalid completion identifiers and double completion.
- IOVA range and read/write permission checks.
- Refusal to unmap while device DMA remains active.
- Refusal to release memory until queues and device are quiesced.

No real KVM VM, vhost backend, VFIO assignment, IOMMU mapping, SR-IOV VF, interrupt remapping, migration or physical device test is performed.
