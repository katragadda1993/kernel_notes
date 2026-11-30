# Lesson 15 lab — DMAengine provider model

This is an educational userspace model, not a Linux kernel provider. It does not include kernel headers, register hardware, request a DMA channel or call the DMAengine API.

## Build and run

~~~sh
make clean all check
~~~

Compiler used for the recorded run: GCC 14.2.0 with `-O2 -g -Wall -Wextra -Werror -std=c11`.

The model covers active/queued cookie residue, queue advancement, cyclic whole-buffer residue wrap, invalid period geometry, termination callback suppression and ring capacity.

The model passed `make clean all check` and six consecutive executions on Linux 6.18.57 x86-64. This does not validate real IRQs, locks, virt-dma, DMA hardware, IOMMU, ALSA or kernel teardown.
