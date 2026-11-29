# Lesson 12 lab — Buddy allocator and SLUB observability

This lab contains a deterministic buddy model and a read-only /proc observer.

Build/run:
~~~bash
gcc -O2 -g -Wall -Wextra -Werror -std=c11 -o buddy_model buddy_model.c
./buddy_model
python3 -m py_compile allocator_observer.py
python3 allocator_observer.py --top 12
~~~

The C model demonstrates order splitting, coalescing and external fragmentation. It is not Linux's allocator and omits zones, PCP, migration types, watermarks, NUMA, compaction, concurrency and DMA.

Expected model output:
~~~text
Buddy allocator model: 64 base pages, 4 KiB each (256 KiB total)
initial                        free_pages=64 largest_order=6
alloc order 2 -> start=0 pages=4
alloc order 3 -> start=8 pages=8
after split allocations        free_pages=52 largest_order=5
after coalescing frees          free_pages=64 largest_order=6
fragmented: free every other page free_pages=32 largest_order=0
request order 3 (8 contiguous pages) -> FAIL as expected
after freeing remaining pages  free_pages=64 largest_order=6
request order 3 after coalescing -> start=0
PASS: split, allocate, free, coalesce and fragmentation invariants
~~~

The Python observer parses /proc/buddyinfo and /proc/slabinfo. It is a non-atomic snapshot; slab object-byte totals are estimates, not physical slab fragmentation. It cannot identify exact allocation callers, guarantee a future allocation or reveal DMA reachability. Read /proc/pagetypeinfo and /proc/zoneinfo alongside it. For DMA, use the DMA API.
