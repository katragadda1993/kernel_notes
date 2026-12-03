# Lesson 29 — VFS and Filesystem Engineering: inode, dentry, path lookup, file operations, page cache, folios, writeback and mount namespaces

**Source baseline:** Linux v7.4-rc5 (all source links below are pinned to this tag).  
**Track:** Systems foundations → VFS/storage; driver lifecycle/capstone integration.  
**Suggested duration:** 90–120 minutes.

## Learning objectives

By the end, you should be able to:

1. Trace `openat()`, `read()`, `write()`, `mmap()` and `fsync()` through syscall, VFS and filesystem operations.
2. Explain the distinct roles and lifetimes of superblock, inode, dentry, mount, path and open file description.
3. Describe pathname lookup, dcache hits/misses, permissions and mount namespaces.
4. Explain page-cache folios, dirty tracking, writeback and the difference between visibility and durability.
5. Design safe filesystem error paths, references, locking and teardown.
6. Diagnose stale data, writeback errors, reclaim stalls, inode/dentry leaks and mount propagation surprises.

## Why VFS exists: engineering motivation and history

Linux supports many filesystem implementations behind a common interface. VFS provides shared pathname, permission, file-descriptor and caching semantics while filesystem-specific code supplies inode/dentry operations, address-space operations and storage layout. The abstraction lets applications use ordinary file APIs across ext4, XFS, Btrfs, tmpfs, procfs and network filesystems without knowing each on-disk format.

Historically, the page cache evolved from page-oriented cache management toward folio-aware interfaces. A folio represents one or more physically contiguous pages and allows filesystem/MM code to operate on larger cache units while preserving base-page indexing semantics where required. Do not treat every folio as exactly one page.

## Architecture and object model

```text
userspace openat/read/write/mmap/fsync
             |
        syscall layer
             |
      VFS path/file APIs
       /       |        \
    mount    dentry    inode
       \       |        /
         filesystem methods
                 |
        address_space/page cache
                 |
       writeback / block layer
                 |
        blk-mq → NVMe/SATA/virtio
```

- **super_block:** mounted filesystem instance and superblock operations.
- **inode:** filesystem object metadata and inode operations; an inode is not a pathname.
- **dentry:** cached name-to-inode relationship, including negative dentries.
- **vfsmount/mount:** attachment of a filesystem tree at a mountpoint.
- **path:** mount plus dentry; mount context matters because the same dentry can be visible through different mounts.
- **struct file:** an open file description with file operations, position and private state; multiple file descriptors can reference the same open file.
- **address_space:** page-cache mapping and writeback operations associated with an inode.
- **folio:** page-cache unit; index and size must be handled correctly for large folios.

## Pinned upstream source map

Use these v7.4-rc5 paths; compare with the exact code in your target release before backporting.

- [VFS overview documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/filesystems/vfs.rst)
- [Path lookup documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/filesystems/path-lookup.rst)
- [VFS core](https://github.com/torvalds/linux/tree/v7.4-rc5/fs)
- [Name lookup and open path](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/namei.c)
- [File descriptor and file operations](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/open.c)
- [Read/write syscall implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/read_write.c)
- [Filemap/page-cache implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/filemap.c)
- [Writeback implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/fs)
- [Mount namespace implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/namespace.c)
- [Filesystem registration and superblocks](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/super.c)
- [Block multiqueue documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/blk-mq.rst)

## Call-path walkthroughs

### openat()

Conceptual path (helpers and exact internal factoring can vary by flags/filesystem):

```text
openat/openat2 syscall
  → do_sys_openat2()
  → do_filp_open()
  → path_openat()
  → path lookup (namei)
  → permission / mount / symlink checks
  → filesystem lookup/create as required
  → dentry/inode references
  → file allocation and f_op->open()
  → install fd
```

The dcache accelerates lookup but is not the authority for filesystem persistence. Negative dentries cache absence. RCU-walk handles eligible lookup portions without taking ordinary references; it may fall back to ref-walk when an operation needs blocking or stronger references. Symlinks, mount crossings, revalidation and filesystem-specific behavior complicate the walk.

### read()

```text
read/pread64
 → ksys_read / vfs_read
 → file->f_op->read_iter (or legacy read path)
 → generic_file_read_iter where applicable
 → filemap/page-cache lookup
 → filesystem read_folio/readahead on miss
 → copy to userspace
```

A cache hit does not imply disk I/O. A miss can trigger readahead and filesystem/block I/O. Direct-I/O paths differ and must not be conflated with buffered I/O.

### write() and writeback

```text
write/pwrite
 → vfs_write / call_write_iter
 → generic_file_write_iter (for common buffered filesystems)
 → page-cache folio allocation/lookup and copy
 → mark dirty / update inode metadata
 → later writeback worker or sync operation
 → filesystem mapping/writepages
 → block layer request
 → device completion
```

A successful buffered `write()` usually means data was accepted into the kernel cache, not that it is on nonvolatile media. `fdatasync()`/`fsync()` request persistence according to filesystem/device guarantees; directory fsync may be needed for durable create/rename metadata. Device caches, barriers/FUA and filesystem journal semantics matter.

### mmap()

File-backed mappings connect VM faults to the file's address_space. A page fault may locate or populate a folio and install a PTE. Shared writable mappings create dirtying/writeback interactions; private mappings use copy-on-write semantics. Do not assume mmap is equivalent to read() or that dirty mapped data is durable without synchronization.

## Filesystem operations and API responsibilities

- `struct file_system_type`: registration, mount and filesystem identity.
- `struct super_operations`: inode allocation/eviction and superblock lifecycle.
- `struct inode_operations`: lookup/create/link/unlink/rename and metadata operations.
- `struct dentry_operations`: revalidation, hashing/comparison and dentry release hooks where needed.
- `struct file_operations`: open/read_iter/write_iter/iterate_shared/llseek/fsync/mmap and other file behavior.
- `struct address_space_operations`: read_folio, readahead, writepages, dirty_folio and invalidate/release hooks as applicable.
- `mapping->host`: associated inode; mapping lifetime must be respected.
- `filemap_*()` helpers: generic page-cache operations; use only when filesystem semantics match their contract.
- `register_filesystem()` / `unregister_filesystem()`: filesystem type registration; unregister does not mean active mounts can be ignored.

Never copy a function signature from a different kernel release without checking the pinned header. VFS interfaces evolve.

## Concurrency, references and lifetime

1. **Dentry/inode are different objects.** Dentry references protect name-cache objects; inode references protect filesystem objects. Neither is a substitute for a mount/path reference.
2. **Open file lifetime:** fd close drops a reference, but duplicated descriptors or in-flight operations can keep `struct file` alive.
3. **Locking:** inode locks, dentry locks, rename locking, mapping locks, folio locks and filesystem-private locks protect different invariants. Do not invent a global lock order; inspect the target filesystem and VFS contract.
4. **RCU-walk:** readers may observe objects under RCU rules. Never free/reuse an object merely because it was removed from a lookup structure.
5. **Writeback:** dirty state can be redirtied while I/O is in flight. Completion must not erase a newer dirtying event.
6. **Unmount:** stop new references, detach mounts according to namespace semantics, wait for active users and release filesystem-private resources only after the VFS lifecycle permits it.
7. **Errors:** preserve writeback errors for later observation; propagate allocation, I/O, quota, permission and shutdown failures. Avoid reporting success after a partial copy unless the API contract permits a short write.

## Practical storage and SoC integration

- **NVMe:** buffered writes dirty page-cache folios; filesystem writeback maps extents and submits bios/requests through blk-mq to NVMe queues. Completion is not synonymous with durable media unless flush/FUA and device guarantees are satisfied.
- **DMA/IOMMU:** filesystem page-cache memory is not automatically a device DMA buffer. Block drivers map bios/scatterlists using the correct DMA device and IOMMU domain.
- **PCIe recovery:** a controller reset or surprise removal can fail outstanding block I/O. Filesystem error handling and writeback error reporting must not silently convert device loss into success.
- **Audio/DSP:** ordinary PCM DMA buffers are not the page cache. An audio application may store recordings in files, but the real-time PCM ring and file writeback path have different latency and ownership contracts.
- **Power:** runtime PM of a storage controller must be balanced with queue activity, flushes and suspend ordering; filesystem sync alone cannot compensate for broken controller PM.

## Debugging scenarios

### Data visible before reboot, missing after reboot
Check whether the application only called write(), whether fsync/fdatasync succeeded, directory metadata was synchronized, filesystem journal/flush semantics were honored, and the device honored flush/FUA. Distinguish application-level durability protocol from kernel cache visibility.

### Read returns stale data after an external device update
Check cache coherency protocol, direct I/O vs buffered I/O mixing, invalidate/revalidation semantics, mmap mappings and whether the filesystem/device supports coherent external modification. Do not blindly invalidate live dirty folios.

### Unmount hangs
Inspect open files, cwd/root references, bind mounts, namespace references, active writers, filesystem workers, writeback and references held by kernel subsystems. Use mountinfo and task stacks; do not force-free in-use objects.

### Writeback stalls or ENOSPC
Inspect dirty/writeback folios, writeback error state, quota, reserved blocks, filesystem allocation, block queue health and device timeout/reset logs. ENOSPC may occur after earlier buffered writes appeared to succeed.

## Runnable lab: page-cache and writeback model

The companion C11 model is intentionally a small deterministic teaching model, not a VFS emulator.

```sh
cd lesson-29-vfs-lab
make
./vfs_model
make sanitize
```

Expected summary from the recorded run:

```text
SUMMARY: 0 failure(s)
```

It models bounded folio slots, reads, EOF/short reads, dirty/writeback transitions and invalid-index/capacity errors. It does **not** implement real page cache, locking, filesystem I/O, journaling, mount namespaces or block DMA.

Additional real-kernel observation exercises:

```sh
# Inspect mount and namespace topology
findmnt -T .
cat /proc/self/mountinfo | head

# Observe file metadata and open descriptors
stat ./some-file
ls -l /proc/$$/fd

# Observe block devices and queue properties (where available)
lsblk -o NAME,MAJ:MIN,ROTA,SIZE,TYPE
cat /sys/block/<device>/queue/scheduler

# Trace writeback/page-cache events only when tracefs exposes them
sudo trace-cmd list -e | grep -E 'writeback|filemap|block'
```

Expected output is environment-dependent. Do not run destructive mount, filesystem corruption, raw block-device or forced-unmount experiments on a production system.

## Exercises

- **Beginner:** draw the objects created/referenced by openat() and explain why inode != pathname.
- **Intermediate:** compare buffered read, O_DIRECT and mmap; identify which path populates or bypasses page cache.
- **Intermediate:** create a file, write content, fsync it, rename it and explain why directory fsync may be needed for durable namespace changes.
- **Advanced:** instrument writeback and block completion for a large file; correlate folio dirtying, filesystem extent mapping and blk-mq requests.
- **Advanced/staff:** design unmount and device-removal behavior for a filesystem backed by a hot-removable PCIe NVMe device. Specify reference ownership, outstanding I/O cancellation/completion, writeback error propagation, freeze/suspend interaction and recovery policy.

## Common failure modes checklist

- Treating dentry, inode, path and file as synonyms.
- Assuming every read reaches storage or every write is durable.
- Treating every folio as one base page.
- Confusing page-cache data with direct-I/O buffers.
- Dropping references before asynchronous callbacks finish.
- Clearing dirty state without considering redirty/writeback races.
- Ignoring directory durability after create/rename.
- Assuming unregister_filesystem() forcibly removes active mounts.
- Ignoring namespace/mount references during unmount.
- Claiming a filesystem test passed based only on a userspace model.

## References

- [Linux v7.4-rc5 VFS documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/filesystems/vfs.rst)
- [Linux v7.4-rc5 path lookup documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/filesystems/path-lookup.rst)
- [Linux v7.4-rc5 fs/namei.c](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/namei.c)
- [Linux v7.4-rc5 mm/filemap.c](https://github.com/torvalds/linux/blob/v7.4-rc5/mm/filemap.c)
- [Linux v7.4-rc5 fs/super.c](https://github.com/torvalds/linux/blob/v7.4-rc5/fs/super.c)
- [Linux v7.4-rc5 block multiqueue documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/block/blk-mq.rst)
- [Filesystem development documentation](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/filesystems)

## Source archaeology notes

Documented fact: VFS documentation defines the common object/operation model; path-lookup documentation describes RCU-walk/ref-walk constraints. Observed source: namei.c implements pathname resolution and filemap.c implements shared page-cache paths. Engineering interpretation: lifetime bugs often occur at boundaries between dentry/inode/mount/file references and asynchronous writeback/device completion. No proprietary filesystem or hardware history is inferred.

---
**Next lesson:** Lesson 30 — Block layer and blk-mq: bio/request lifecycle, queue limits, schedulers, DMA mapping, flush/FUA, timeouts and NVMe host drivers.
