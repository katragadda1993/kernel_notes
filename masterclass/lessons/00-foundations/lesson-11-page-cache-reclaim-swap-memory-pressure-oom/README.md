# Lesson 11 lab — page cache and memory pressure observer

This is a bounded userspace observation exercise. It does **not** try to exhaust RAM or force an OOM.

## Build

~~~sh
make clean all
~~~

Compiler flags: -O2 -g -Wall -Wextra -Werror -std=c11.

## Run

~~~sh
./memory_pressure_lab       # default 32 MiB anonymous + 32 MiB file mapping
./memory_pressure_lab 16    # 16 MiB per mapping
~~~

The accepted range is 1–128 MiB. The program:

1. Reads selected global /proc/meminfo counters.
2. Reads cgroup v2 root files when they are accessible.
3. Touches one byte per base page in an anonymous mapping.
4. Creates and fsyncs a bounded temporary file, maps it read-only and touches one byte per page.
5. Uses mincore() to observe residency and getrusage() to record fault deltas.
6. Unmaps the file, issues POSIX_FADV_DONTNEED, then takes another mincore() snapshot.

## Interpret carefully

- mincore() reports whether pages are resident at the instant of the query. It does not reveal PFNs or page-table entries.
- POSIX_FADV_DONTNEED is advisory. Filesystem, dirty state, references and concurrent users can affect whether cache is actually dropped.
- The temporary file is created in the current working directory. Its filesystem type is printed because overlayfs, tmpfs and disk filesystems account/cache data differently.
- getrusage() minor/major fault deltas are process accounting and can vary by host/kernel.
- cgroup files may be hidden, read-only, delegated or reflect sibling workloads.
- The program never writes VM sysctls or cgroup controls and does not intentionally create memory pressure, swap activity or OOM.

## Optional cgroup v2 exercise

Only when a user systemd manager and memory-controller delegation are available:

~~~sh
systemd-run --user --scope --unit=lesson11-lab \
  -p MemoryAccounting=yes \
  -p MemoryHigh=64M \
  -p MemoryMax=192M \
  -p MemorySwapMax=0 \
  ./memory_pressure_lab 48
~~~

Verify the effective limits first. The high boundary can trigger reclaim/throttling; the max is deliberately above the bounded test footprint. This is not an OOM test. The program's built-in snapshot reads the visible cgroup mount root; inspect the transient scope itself from a second terminal with: cg=$(systemctl --user show lesson11-lab.scope -p ControlGroup --value); cat "/sys/fs/cgroup${cg}/memory.events". Skip it if delegation or controller support is unavailable.

## Example validation environment

Linux 6.18.57 x86-64, GCC 14.2.0, 4 KiB pages. Six consecutive 16 MiB runs built and passed. Each observed 4096/4096 anonymous pages resident, 4096/4096 file pages resident before DONTNEED, 4367 minor faults and zero major faults; after the advisory request, mincore observed 0/4096 file pages resident in this container's overlayfs environment. These values are observations, not portable pass criteria.
