# Lesson 30 lab — block/bio/blk-mq ownership model

C11 userspace teaching model, not a kernel block-layer/NVMe emulator. Checks segment accounting, queue-limit validation, bounded request-ring backpressure/completion, LBA range overflow and flush/FUA intent representation.

```sh
make clean all
./blk_model
make sanitize
```

Expected final line: `SUMMARY: 7 checks, 0 failures`.

No blk-mq, real tags, DMA mapping, IOMMU, NVMe PRP/SGL, PCIe, interrupts, timeouts, filesystem durability or physical storage test is implied. See validation.log.
