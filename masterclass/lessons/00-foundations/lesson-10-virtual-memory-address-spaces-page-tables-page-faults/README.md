# Lesson 10 Lab — Demand Paging and Copy-on-Write

## Purpose

Observe the difference between a virtual mapping and resident pages, record minor-fault deltas, exercise private COW after fork(), and change a VMA's permissions with mprotect().

This is a userspace experiment. It does not read private kernel PTEs or claim to identify physical PFNs.

## Requirements

- Linux with MMU and mmap()/mincore() support
- GCC or compatible C compiler
- make
- fork(), waitpid(), getrusage() and mprotect()

## Build and run

~~~sh
make clean all
./vm_fault_lab
~~~

## Expected output shape

PIDs are not printed and page size is discovered at runtime. On the authoring host (Linux 6.18.57 x86-64, 4 KiB pages), six consecutive runs produced:

~~~text
page_size=4096 bytes, mapping=8388608 bytes (2048 pages)
resident immediately after mmap: 0/2048 pages
write-touch minor-fault delta: 2048
resident after write-touch: 2048/2048 pages
child: value=90, write minor-fault delta=1
parent after child write: value=0 (expected 0)
mprotect: second page changed to read-only; read=1
PASS: demand allocation, page residency, private COW isolation and VMA protection change observed.
~~~

Fault counts and mincore() residency can vary with page size, kernel configuration, memory pressure and unrelated process activity. mincore() is a residency hint, not a PTE dump. getrusage() counters are process accounting, not a direct hardware fault counter.

## What to explain

1. mmap() creates a VMA before every page is resident.
2. First writes to untouched anonymous pages trigger demand allocation.
3. fork() initially shares eligible pages through COW.
4. The child's write is isolated from the parent's MAP_PRIVATE view.
5. mprotect() changes permissions; the lab only reads the protected page to avoid intentionally generating SIGSEGV.

## Optional inspection

~~~sh
perf stat -e page-faults,minor-faults,major-faults ./vm_fault_lab
~~~

The perf command is optional and requires perf plus appropriate permissions.
