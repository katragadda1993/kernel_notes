# Lesson 29 lab — VFS/page-cache/writeback state model

This is a userspace C11 teaching model, not a Linux VFS or filesystem emulator.

## Build and run

```sh
make
./vfs_model
make sanitize
```

The model covers bounded folio slots, EOF and short-read behavior, dirty/writeback transitions, invalid indices and capacity exhaustion. Expected final line: `SUMMARY: 0 failure(s)`.

No kernel, filesystem, block device, NVMe, mount namespace, DMA or durability test is implied.
