# Lesson 14 lab — DMA mapping and ownership model

This is a **userspace educational model**, not the Linux DMA mapper and not a real DMA test. It demonstrates:

1. CPU physical and device DMA/IOVA addresses can differ.
2. A 32-bit DMA engine can reach high physical RAM through a low IOVA when an IOMMU maps it.
3. dma_map_sg() may coalesce input entries; hardware uses mapped_nents, while dma_unmap_sg() uses original nents.
4. Streaming buffers move between CPU and device ownership in a defined order.

## Build and run

~~~sh
make clean all
./dma_model
make check
~~~

Expected final line: PASS: SG count, DMA mask and streaming ownership model

The model uses five original SG entries, produces three synthetic DMA segments, rejects a 64 KiB boundary-crossing range and exercises a reusable DMA_FROM_DEVICE ownership cycle.

## Files

- dma_model.c — deterministic SG/IOVA/ownership model.
- Makefile — strict build and six-run validation.
- validation.log — actual build/test output from the stated host.

## Limitations

- The model only merges physically adjacent input ranges; real IOMMU backends may coalesce differently.
- Synthetic IOVAs do not program IOMMU page tables or TLBs.
- No cache maintenance, DMA barriers, bus mastering, descriptor fetch, IRQ, SWIOTLB or DMAengine hardware is exercised.
- No kernel module is built or loaded.

Use the pinned [Linux v7.4-rc5 DMA API HOWTO](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/dma-api-howto.rst) and [DMAengine client guide](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/dmaengine/client.rst) for real drivers.
