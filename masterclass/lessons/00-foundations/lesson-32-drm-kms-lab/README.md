# Lesson 32 DRM/KMS lab

Run from this directory:

```sh
make clean check
make clean check CFLAGS='-O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer'
```

The model covers atomic commit validation/preparation/arm failures, framebuffer pin accounting, pending-fence completion, vblank references, stop gating and overflow-safe arithmetic. Expected output: `DRM/KMS model: 12 assertions passed` and `SUMMARY: 0 failure(s)`. This is a userspace state model; it does not exercise DRM ioctls, a GPU, display controller, DMA/IOMMU, real IRQs, vblank hardware or physical scanout.
