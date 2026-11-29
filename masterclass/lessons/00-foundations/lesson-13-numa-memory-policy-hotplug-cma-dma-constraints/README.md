# Lesson 13 lab — NUMA, hotplug, CMA and DMA constraints

This is a read-only/low-risk userspace lab. It does not online/offline RAM, reserve CMA, change NUMA policy globally, or access device DMA hardware.

## Build and run

~~~bash
make clean all
./numa_policy_probe 8
python3 memory_topology.py
python3 dma_constraint_model.py
make check
~~~

numa_policy_probe maps a small anonymous range, attempts mbind(MPOL_BIND) to the first online node before first-touch, touches one byte per page and reports its /proc/self/numa_maps line. Container policy, seccomp, cpusets or kernel configuration may reject the NUMA syscall; the program reports the errno and continues with the default policy. Do not infer that the policy was applied when it failed.

memory_topology.py reads node distances/CPU lists, memory-block size/state and CMA counters if exposed. It is a snapshot and does not establish that a memory block can be offlined or that CMA has a usable contiguous range.

dma_constraint_model.py models a 32-bit DMA mask, maximum descriptor segment size and a 64 KiB boundary. It is not the kernel DMA mapper and does not allocate or map real DMA memory.

## Safety

Never write to /sys/devices/system/memory/memoryX/state, change CMA settings or allocate huge test buffers on a production system. Hotplug and CMA experiments belong in a disposable VM or dedicated development board with console access and a recovery plan.
