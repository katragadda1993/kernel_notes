# Lesson 28 networking lab

C11 userspace ownership/state model only; not a NIC, DMA engine, NAPI scheduler or XDP verifier emulator.

```sh
make clean all check
gcc -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer net_model.c -o net_model_san
ASAN_OPTIONS=detect_leaks=1 ./net_model_san
```

Expected summary: `SUMMARY: 18 checks passed (userspace ownership model only)`.

Checks: TX descriptor publication; CPU/device ownership transitions; zero-length rejection; bounded ring full/wrap/reuse; NAPI budget; XDP head-bound checks. No real DMA ordering, IRQ/NAPI scheduling, PHY, XDP verifier, AF_XDP, IOMMU or performance validation.
