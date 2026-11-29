# Lesson 13 — NUMA, Memory Policy, Memory Hotplug, CMA and Device DMA Constraints

**Source baseline:** Linux v7.4-rc4  
**Duration:** 60 minutes  
**Learning paths:** Linux foundations; driver engineering; hardware/SoC integration; debugging and performance

## Objectives

By the end of this lesson, you should be able to:

- Read NUMA node topology and explain local versus remote memory placement.
- Distinguish task memory policy, VMA memory policy and cpuset restrictions.
- Trace a VMA page allocation through mempolicy into the page allocator.
- Explain memory add, online, offline and physical remove as separate operations.
- Describe why memory offlining can fail and why ZONE_MOVABLE helps without guaranteeing success.
- Explain CMA, MIGRATE_CMA, reserved-memory integration and the difference between CMA and IOMMU translation.
- Set and validate DMA masks, segment limits and boundaries without confusing CPU physical addresses with device DMA addresses.
- Design an audio/DSP or PCIe buffer strategy that accounts for NUMA locality, addressability, contiguity, pinning and hot-remove.

## Session plan

| Time | Topic |
|---|---|
| 00–05 | Lesson 12 recap; physical locality versus allocation policy |
| 05–15 | NUMA topology, distances, first-touch and device locality |
| 15–27 | Task/VMA policies and the v7.4-rc4 allocation path |
| 27–39 | Memory add/online/offline/remove lifecycle |
| 39–49 | CMA, DMA masks, IOMMU and segment constraints |
| 49–55 | Read-only topology and DMA-constraint labs |
| 55–60 | Debugging exercise, knowledge check and next lesson |

## 1. Why NUMA and device memory constraints matter

NUMA means Non-Uniform Memory Access. A NUMA node is a locality domain containing CPUs and/or memory. A CPU can access memory attached to another node, but the latency and available bandwidth can differ. Firmware describes topology and relative node distances; the distance matrix is a relative topology metric, not a direct nanosecond measurement.

Do not confuse these concepts:

| Concept | Meaning |
|---|---|
| NUMA node | CPU/memory locality domain |
| Zone | Addressability/placement class inside a node, such as DMA32 or NORMAL |
| Pageblock | Unit used by migration and compaction |
| Memory block | Hotplug sysfs unit that can be onlined/offlined |
| CMA area | Region reserved for later physically contiguous allocations |
| IOVA | Device-visible address in an IOMMU domain |
| DMA mask | Maximum device DMA address bits supported by the device/platform contract |

A NUMA-aware CPU workload may be slow when its threads execute on node 0 while repeatedly touching pages on node 1. A PCIe or SoC device can have a different locality from the CPU submitting work. A device's DMA mask can also prevent it from reaching memory above a physical address boundary even when the CPU can access that memory.

**First-touch principle:** under the normal local allocation policy, the CPU/node that faults a previously untouched anonymous page strongly influences where that page is allocated. Pinning the thread to a CPU and touching pages from that CPU is therefore a common NUMA initialization technique. It is not an immutable placement guarantee: memory policy, cpusets, automatic NUMA balancing, migration and memory pressure can change the result.

### Discover topology

~~~bash
cat /sys/devices/system/node/online
for f in /sys/devices/system/node/node*/cpulist; do echo "$f: $(cat "$f")"; done
for f in /sys/devices/system/node/node*/distance; do echo "$f: $(cat "$f")"; done
cat /sys/devices/system/memory/block_size_bytes
numactl --hardware 2>/dev/null || true
numastat -m 2>/dev/null || true
cat /proc/<PID>/numa_maps
~~~

Useful per-node interfaces include node cpulists, node meminfo and node distance. For a process, /proc/PID/numa_maps reports each VMA's policy and node-resident page counts. Check /proc/sys/kernel/numa_balancing when automatic NUMA balancing may affect placement.

For a device, inspect dev_to_node(dev) in the driver and the platform firmware description. On a non-NUMA system or a device without known locality, the node can be NUMA_NO_NODE. Never invent a node from the PCI bus number or from the CPU currently running probe().

## 2. Memory policy: who chooses the node?

Linux has policy scopes. The default policy is local allocation after boot. A task can install a process policy; a VMA can override it for a virtual address range; shared-memory policy can describe selected shared objects.

The main user interfaces are:

- set_mempolicy(): set the calling task's policy.
- get_mempolicy(): query the task or address policy/placement.
- mbind(): install a policy on a virtual address range and optionally request migration.
- numactl: userspace convenience tool that uses these interfaces.

Common policies:

| Policy | Intended behavior |
|---|---|
| MPOL_DEFAULT | Remove the current explicit policy and fall back to the next scope |
| MPOL_LOCAL | Prefer the node local to the CPU performing the allocation |
| MPOL_PREFERRED | Prefer one node; allocation can fall back to other nodes |
| MPOL_BIND | Restrict eligible allocations to the specified node mask for applicable zones |
| MPOL_INTERLEAVE | Distribute page allocations across the selected nodes |
| MPOL_PREFERRED_MANY | Prefer a node mask, with fallback beyond it under pressure |
| MPOL_WEIGHTED_INTERLEAVE | Interleave according to per-node weights |

Example commands, where node IDs are illustrative:

~~~bash
numactl --hardware
numactl --cpunodebind=0 --membind=0 ./workload
numactl --cpunodebind=1 --preferred=1 ./workload
numactl --interleave=0,1 ./workload
~~~

A task policy and a cpuset are not interchangeable. The cpuset is an administrative restriction on which CPUs and memory nodes a task may use. When both are configured, cpuset memory restrictions take priority over the task's memory policy. In cgroup v2, inspect cpuset.mems.effective as well as the task's policy.

Important semantics:

- A task policy affects allocations made after the policy is installed. It does not automatically migrate pages that were already faulted in.
- mbind() normally controls future allocation in the range. MPOL_MF_MOVE can request migration of existing pages; MPOL_MF_MOVE_ALL is privileged and can fail.
- VMA policy applies to anonymous pages. For a MAP_PRIVATE file mapping it applies when a write fault creates an anonymous COW page. A MAP_SHARED regular-file page-cache allocation does not simply obey the VMA policy.
- Task policy is per task. In a multithreaded process, installing it in one thread does not retroactively rewrite sibling threads' policies.
- MPOL_BIND is not a promise that allocation always succeeds. If eligible nodes cannot satisfy the request, the allocation can fail.
- Automatic NUMA balancing can migrate pages after initial placement. Measure actual placement instead of trusting the requested policy string.

### v7.4-rc4 allocation call path

A simplified anonymous VMA fault allocation path is:

~~~text
handle_mm_fault()
  -> anonymous fault / COW path
     -> vma_alloc_folio()
        -> get_vma_policy()
        -> alloc_pages_mpol()
           -> policy_nodemask()
           -> __alloc_frozen_pages_noprof()
              -> page allocator zonelist / watermarks / fallback
~~~

In v7.4-rc4, policy_nodemask() translates MPOL_PREFERRED, MPOL_BIND, MPOL_INTERLEAVE, MPOL_WEIGHTED_INTERLEAVE and preferred-many state into a preferred node and/or nodemask. alloc_pages_mpol() passes that placement constraint into the page allocator. The page allocator still applies zone, GFP, watermark, cpuset, nodemask and fallback rules.

Kernel code can use node-aware allocation helpers such as alloc_pages_node() or kmalloc_node() when locality is known. They do not turn a CPU virtual address into a DMA address and they do not bypass the device's DMA mask. A device-local node is a placement hint; the DMA API remains responsible for the device mapping contract.

Pinned source: [mm/mempolicy.c policy_nodemask()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mempolicy.c#L2286-L2355), [alloc_pages_mpol() and vma_alloc_folio()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mempolicy.c#L2475-L2555).

## 3. Memory hotplug: add, online, offline and remove are different

Memory hotplug is used for capacity-on-demand, VM memory resizing, replacing hardware and logically/physically removing memory. Hypervisors and virtio-mem can add or remove memory without a human inserting a DIMM.

The lifecycle is not one operation:

~~~text
Firmware / hypervisor / memory-device event
  -> add physical resource to a NUMA node
  -> architecture adds the memory range and memory-block devices
  -> online memory block
       -> associate PFNs with a zone
       -> update node/zone accounting and allocator visibility
  -> later offline request
       -> isolate pageblocks and disable conflicting PCP/LRU activity
       -> migrate movable pages away
       -> verify the range is isolated
       -> mark pages/sections offline
  -> physical/logical remove
       -> require every memory block in the range to be offline
       -> remove architecture mapping, memory blocks and resource
~~~

### Add and online

The v7.4-rc4 add path is approximately:

- add_memory() / add_memory_resource() are serialized by device hotplug locking.
- __add_memory_resource() enters the memory-hotplug critical section.
- It adds the memory to the node's resource accounting, onlines/registers a node if needed, calls arch_add_memory(), creates memory-block devices and registers the range under the node.
- If requested, the memory-block devices are then onlined.
- online_pages() requires mem_hotplug_lock in write mode. It associates PFNs with a zone, performs memory notifications, onlines the page range, updates present-page counts and rebuilds zonelists if a zone becomes populated.

### Offline and remove

offline_pages() is much more demanding:

1. Require a valid aligned range and reject memory holes or unsupported multi-zone ranges.
2. Disable PCP and LRU cache activity that could race page isolation.
3. Isolate the pageblocks.
4. Notify memory-hotplug clients.
5. Scan for movable pages and migrate them, usually to another node when possible.
6. Dissolve eligible free hugetlb folios and verify the whole range is isolated.
7. Remove the pages from the allocator and update node/zone state.
8. On failure, undo isolation, notify cancellation and return an error.

remove_memory() checks that all memory blocks in the range are already offline before removing the physical memory resource and architecture mapping. Offline is therefore not synonymous with physically removing a DIMM or hypervisor memory device.

Relevant locks and reader contracts:

- device_hotplug_lock serializes device/memory hotplug operations and online/offline requests.
- mem_hotplug_lock protects memory topology changes. online_pages() and offline_pages() require its write side.
- get_online_mems()/put_online_mems() let readers stabilize online-memory topology while they access it.
- Driver code must not retain raw page or PFN assumptions across a hot-remove operation without a valid lifetime/locking contract.

### Memory block sysfs

~~~bash
cat /sys/devices/system/memory/block_size_bytes
cat /sys/devices/system/memory/auto_online_blocks
for s in /sys/devices/system/memory/memory*/state; do
    printf '%s: ' "$s"; cat "$s"
done
for z in /sys/devices/system/memory/memory*/valid_zones; do
    printf '%s: ' "$z"; cat "$z"
done
~~~

The block size is architecture/platform dependent. A memory block may span holes or multiple zones; such a block may not be offlineable. valid_zones reports the zone association. A state of online, offline or going-offline is a state observation, not proof that the block can be removed immediately.

### ZONE_MOVABLE and page pinning

ZONE_MOVABLE improves hot-remove reliability by limiting it to allocations that are expected to be movable. Most ordinary kernel allocations—page tables, kmalloc objects and many driver-private structures—are unmovable and must be kept in kernel zones. User anonymous pages and page-cache pages are generally movable.

ZONE_MOVABLE is not a guarantee. Huge pages, device memory, long-term pins, memory holes, notifiers, page migration failures and temporary kernel-zone shortages can prevent offlining.

Long-term page pins used by RDMA, VFIO or device mappings are particularly important. A page that a device must continue accessing cannot be migrated out from under that device. Long-term pinning can therefore block memory hot-remove or make pinning fail when the page would need to leave ZONE_MOVABLE. Keep DMA mapping lifetime and page-pin lifetime explicit.

Pinned source: [memory add path](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c#L1500-L1620), [offline_pages() migration/isolation path](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c#L1930-L2200), [remove requires offline blocks](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c#L2295-L2355), [memory hotplug documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/memory-hotplug.rst#L140-L190).

## 4. CMA: physically contiguous pages without permanently wasting the whole pool

Some devices cannot consume scatter-gather lists or do not have a usable IOMMU. Camera/video frame buffers, display engines and some DSP/firmware interfaces may require physically contiguous memory. Large high-order buddy allocations are fragile under fragmentation.

CMA (Contiguous Memory Allocator) was designed to make later physically contiguous allocations possible while allowing the unused region to serve movable/reclaimable allocations in the meantime.

The core idea:

1. Reserve an aligned region early.
2. Mark its pageblocks with MIGRATE_CMA.
3. Permit only suitable movable/reclaimable allocations to use that region while CMA is idle.
4. When a contiguous allocation is requested, use the CMA bitmap to select a range, isolate it and migrate movable occupants out.
5. Return physically contiguous pages or fail if the range cannot be made available.

CMA is not a magic pool that can move pinned pages. A long-term DMA pin, unmovable kernel page, insufficient area, alignment constraint or memory pressure can make an allocation fail.

### Device Tree example

Illustrative 64-bit-address-cell reserved-memory layout:

~~~dts
/ {
    reserved-memory {
        #address-cells = <2>;
        #size-cells = <2>;
        ranges;

        audio_cma: dma-pool@90000000 {
            compatible = "shared-dma-pool";
            reusable;
            reg = <0x0 0x90000000 0x0 0x08000000>;
            alignment = <0x0 0x00200000>;
            /* Add linux,cma-default only if this is the intended default pool. */
        };
    };

    audio@12340000 {
        memory-region = <&audio_cma>;
    };
};
~~~

The addresses and sizes above are illustrative only. They must match the SoC memory map and reserved-memory binding. The v7.4-rc4 CMA reserved-memory setup accepts the shared-dma-pool compatible, requires reusable and rejects no-map for a CMA region. The linux,cma-default property makes the region the default CMA area. A device-specific memory-region is associated with the device through the reserved-memory device-init path; the CMA ops set the device's CMA area.

The driver should normally use the DMA API, such as dma_alloc_coherent(), rather than calling cma_alloc() directly. In the direct DMA backend, dma_alloc_attrs() can reach dma_direct_alloc(), which calls dma_alloc_contiguous(). That helper checks a device-specific CMA area, optionally a per-NUMA CMA area, and then the default CMA area before falling back to page allocation. The returned physical pages are still checked against the device's coherent DMA constraints.

~~~c
ret = devm_of_reserved_mem_device_init(dev);
if (ret)
    return dev_err_probe(dev, ret, "reserved-memory setup failed\n");

/* The DMA API chooses the platform/device mapping implementation. */
cpu_addr = dma_alloc_coherent(dev, ring_bytes, &dma_handle, GFP_KERNEL);
if (!cpu_addr)
    return -ENOMEM;
~~~

Do not add the reserved-memory call blindly to every driver. It is required only when the platform describes and assigns a reserved pool to that device. Check the binding and the subsystem's DMA allocation contract.

Useful observability:

- /proc/meminfo: CmaTotal and CmaFree, when exported.
- /sys/kernel/debug/cma/<area>/: base_pfn, count, order_per_bit and bitmap when debugfs/CMA debugging is enabled.
- CMA allocation tracepoints and allocation-failure logs.
- CMA debugfs has write-only alloc/free controls; do not use those on production systems.

Pinned source: [CMA initialization](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/cma.c#L273-L315), [cma_alloc()/cma_release()](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/cma.c#L928-L1005), [DMA contiguous allocation and per-device/per-node/default selection](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/contiguous.c#L410-L470), [reserved-memory CMA setup](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/contiguous.c#L535-L585), [reserved-memory device association](https://github.com/torvalds/linux/blob/v7.4-rc4/drivers/of/of_reserved_mem.c#L690-L755), [CMA debugfs](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/cma_debugfs.rst).

## 5. DMA constraints: mask, segment size, boundary and translation

A CPU physical address and a device DMA address are not interchangeable. Depending on the platform, the DMA address can be a bus address or an IOVA translated by an IOMMU. The DMA API returns the address that the device must use.

### DMA mask

A 32-bit DMA mask means the device can address DMA addresses in the 0 to 0xffffffff range. It does not mean that the CPU has only 32-bit physical addresses.

Set the mask during probe, before mapping or allocating device buffers:

~~~c
int ret;

ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(64));
if (ret) {
    ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
    if (ret)
        return dev_err_probe(dev, ret,
                             "no supported DMA addressing mode\n");
}
~~~

The 64-bit attempt is valid only if the hardware and platform support it. If the streaming and coherent address widths differ, configure dma_set_mask() and dma_set_coherent_mask() separately. Do not ignore a failed mask setup and truncate the DMA address in software.

A PCIe device may support a 64-bit BAR but only 32-bit DMA. BAR/MMIO addressing and device-to-RAM DMA addressing are different capabilities.

### Segment limits and scatter-gather

Some engines impose a maximum descriptor length or cannot cross a segment boundary. Where the device's dma_parms are initialized, a driver can communicate constraints with dma_set_max_seg_size() and dma_set_seg_boundary(). Use the actual hardware specification; do not copy arbitrary values.

~~~c
/* Example only: hardware descriptor cannot cross a 64 KiB boundary. */
dma_set_max_seg_size(dev, 128 * 1024);
dma_set_seg_boundary(dev, DMA_BIT_MASK(16));
~~~

dma_map_sg() can merge adjacent input entries, particularly when an IOMMU provides a suitable contiguous IOVA. It returns the number of DMA segments actually mapped. Iterate that returned count when programming descriptors, but pass the original input nents to dma_unmap_sg(). A zero return from dma_map_sg() is a mapping failure.

### CMA versus IOMMU

| Requirement | CMA | IOMMU |
|---|---|---|
| Physical pages contiguous | Yes, for a successful CMA allocation | Not required |
| Device-visible IOVA translation | Not provided by CMA itself | Yes |
| Can map scattered physical pages | No, CMA returns a contiguous physical range | Yes, subject to mapping/API constraints |
| Needs device DMA mask and DMA API | Yes | Yes |
| Can solve a device with no SG and no IOMMU | Often, if the device can address the CMA range | No IOMMU is available |

If a device supports SG, dma_map_sg() may map multiple physical ranges and may merge them into fewer DMA segments. If it requires one continuous device-visible segment, do not assume an IOMMU will always provide exactly that: check the returned mapping and device descriptor model. CMA solves physical contiguity; IOMMU solves address translation. Neither removes the need to obey the DMA API.

Device Tree concepts are separate:

- dma-ranges describes a bus DMA address translation window.
- iommus associates the device with an IOMMU.
- memory-region associates a reserved-memory region such as a device-specific CMA pool.

### Coherent versus streaming ownership

- dma_alloc_coherent() returns a CPU pointer and a DMA handle. The two are not interchangeable with physical addresses. Coherent visibility does not eliminate the need for descriptor ordering barriers such as dma_wmb()/dma_rmb() where the hardware ownership protocol requires them.
- Streaming mappings use dma_map_single()/dma_map_sg() and a direction. For reused streaming mappings, use the appropriate dma_sync_*_for_cpu/device() transitions before touching data from the corresponding owner.
- Check dma_mapping_error() for single/page mappings and handle dma_map_sg() failure.
- Stop the bus master and drain outstanding transactions before unmapping or freeing memory.

Pinned source: [DMA mask API](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api.rst#L92-L130), [scatter-gather mapping](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api.rst#L321-L355), [dma_set_mask() implementation](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/mapping.c#L930-L960), [dma_alloc_attrs() backend dispatch](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/mapping.c#L633-L684), [direct DMA allocation and device-node selection](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/direct.c#L117-L151), [mask/segment helper definitions](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/dma-mapping.h#L649-L725).

## 6. Worked SoC and audio examples

### Example A — 8-channel, 96 kHz audio DMA

Assume 32-bit containers:

- Byte rate = 96,000 frames/s × 8 channels × 4 bytes = 3,072,000 bytes/s.
- A 256-frame period contains 256 × 8 × 4 = 8,192 bytes.
- Period duration = 256 / 96,000 = 2.667 ms.

The ring is small, but the path is latency-sensitive. Allocate descriptors and period metadata during PCM setup. Use coherent DMA for descriptor ownership if that matches the controller contract, and map payloads through the DMA API. A device-specific CMA pool is useful only if the platform/device requires contiguous physical pages or its DMA backend selects that pool. If SG and an IOMMU are available, a scatter-gather payload can avoid reserving a large contiguous area.

If the device is on a different NUMA node from the submitting CPU, measure both DMA completion and host wake-to-run latency. A node-local allocation can improve CPU access locality but cannot override the DMA mask or device address translation.

### Example B — 32-bit PCIe DMA on a machine with RAM above 4 GiB

A device with a 32-bit DMA mask cannot directly consume an arbitrary DMA address above 4 GiB. Possible platform solutions include:

1. IOMMU maps physical pages above 4 GiB into a device-visible IOVA below 4 GiB.
2. SWIOTLB uses bounce buffers when required and configured.
3. A direct-DMA platform may need an addressable DMA32/CMA region.
4. The driver may use SG if the device supports multiple descriptors.

The correct choice depends on the device's address width, IOMMU topology, DMA ops and descriptor model. Do not use virt_to_phys() and truncate the result to 32 bits.

### Example C — hot-remove versus long-term DMA pin

A userspace DSP pipeline pins pages for device DMA and the hypervisor asks to remove the memory block containing those pages. The memory-offline path must migrate every movable page and isolate the entire range. A page that remains pinned or otherwise unmovable can cause -EBUSY. The driver must stop and drain DMA before unpinning; the memory hotplug code must never migrate a page while the device still owns it.

## 7. Failure signatures and debug workflow

| Symptom | Likely boundary | Evidence to collect |
|---|---|---|
| Application is slower on a multi-node system | CPU/page placement | CPU affinity, node distances, numa_maps, numastat, NUMA balancing |
| mbind() succeeds but pages are on another node | First-touch, existing pages, cpuset or migration | Apply policy before touching; inspect cpuset.mems.effective and numa_maps |
| MPOL_BIND allocation returns ENOMEM | No eligible memory in policy mask/zone | Policy mask, cpuset, node free pages, GFP/zone constraints |
| Memory block offline returns EBUSY | Unmovable/pinned page, notifier or migration failure | dmesg, memory state, page owner, page pins, hugepages, memory block valid_zones |
| CMA allocation fails | No area, insufficient free contiguous bitmap range, pinned pages/alignment | CmaFree, debugfs CMA bitmap, CMA tracepoints and device area assignment |
| DMA fails only above 4 GiB | DMA mask or IOVA mapping | dma_set_mask* return, DMA API debug, IOMMU fault, bus address window |
| DMA corrupts at descriptor boundary | Segment size/boundary/length bug | Actual mapped nents, sg_dma_address/len, descriptor limit and boundary checks |
| DMA works on one SoC but not another | DMA ops/cache/IOMMU differences | DMA mask, coherent/streaming API, sync direction, IOMMU, dma-ranges, SWIOTLB |

A disciplined investigation records the allocation node, GFP, order, task/VMA policy, cpuset, device NUMA node, DMA mask, mapping type, IOVA, mapped SG count, segment boundary, pin lifetime and teardown state.

## 8. Lab

See [Lesson 13 lab directory](lesson-13-numa-memory-policy-hotplug-cma-dma-constraints/README.md).

~~~bash
make clean all
./numa_policy_probe 8
python3 memory_topology.py
python3 dma_constraint_model.py
make check
~~~

The lab does not write to memory-hotplug sysfs, reserve CMA, change global memory policy or access real DMA hardware.

### Actual validation performed

Environment: Linux 6.18.57 x86-64, GCC 14.2.0, Python 3.13.5, 4 KiB pages.

- C program compiled with -O2 -g -Wall -Wextra -Werror -std=c11.
- mbind(MPOL_BIND) to the first online node succeeded in this container before first-touch.
- The 8 MiB anonymous mapping touched 2,048 pages; /proc/self/numa_maps reported bind:0 and N0=2048.
- Read-only topology observer found one online node (node 0), CPU list 0-4, distance 10, 48 memory blocks and memory block size 8,000,000 bytes on this host.
- The host did not expose CmaTotal/CmaFree or CMA debugfs areas.
- A sample memory block reported valid_zones=none; no hotplug operation was attempted. A read-only removable attribute is not a guarantee that the block can be offlined.
- DMA model accepted a 256 KiB range below the 32-bit mask, rejected a range beginning at 4 GiB, and split the valid range into four 64 KiB segments due to the modeled boundary.
- Python syntax validation and JSON output validation passed.

**Not tested:** multiple NUMA nodes, automatic NUMA balancing migration, memory hot-add/offline/remove, actual CMA allocation, IOMMU/SWIOTLB, DMA hardware, non-coherent cache maintenance, arm64, full v7.4-rc4 kernel build or a real audio/PCIe board. The DMA constraint program is an educational model, not the Linux DMA mapper.

## 9. Exercises

### Beginner

1. Explain why node distance 20 is not a direct statement of 20 ns.
2. Compare MPOL_PREFERRED, MPOL_BIND and MPOL_INTERLEAVE.
3. Explain why a VMA policy does not place pages that were faulted before mbind().
4. Calculate the addressable range of a 32-bit DMA mask.

### Intermediate

1. Run the lab on a two-node VM. Compare default, preferred, bind and interleave policies; inspect numa_maps after first-touch.
2. Pin the allocating thread to node 0 and then node 1. Explain why changing CPU affinity after touching memory does not automatically migrate every page.
3. Trace vma_alloc_folio() to alloc_pages_mpol() and policy_nodemask().
4. Read a platform's dma-ranges, iommus and memory-region properties. Explain which one describes translation, which one selects an IOMMU and which one selects reserved memory.

### Advanced

1. In a disposable VM with memory hot-add support, inspect memory block size, state and valid_zones. Online a new block to ZONE_MOVABLE, then attempt offlining only after quiescing workloads. Record why it succeeds or fails. Never do this on a production host.
2. Given a CMA allocation failure, distinguish no CMA area, insufficient area size, alignment/bitmap fragmentation and unmovable/pinned pages.
3. For a 32-bit DMA engine on a 64-bit system, compare IOMMU-backed SG, SWIOTLB bounce and DMA32/CMA allocation.
4. Audit a user-page DMA path for pin, map, submit, completion, unmap and unpin ordering. Explain how each step interacts with memory hot-remove.

### Staff-level design review

Design a memory architecture for a multi-codec audio SoC with a DSP on a separate memory node, a 32-bit peripheral DMA engine, an IOMMU, and a hypervisor that can hot-remove memory. Define:
- Which objects are CPU-only, coherent DMA, streaming DMA or firmware-shared.
- Which allocations should use device NUMA locality and which require a reserved pool.
- Whether the engine needs physical contiguity, contiguous IOVA or SG descriptors.
- How the DMA mask and segment boundary are enforced.
- How long-term user-page pins are avoided or bounded.
- How stop/reset/remove guarantees DMA has ceased before unmap, unpin and memory release.
- What telemetry proves node placement, IOMMU mapping, descriptor ownership and hot-remove safety.

## 10. Knowledge check

1. Does MPOL_BIND override cpuset.mems.effective? **No. The cpuset restriction takes priority.**
2. Does mbind() automatically migrate already-resident pages? **Not by default. Use migration flags when appropriate, and handle failures/permissions.**
3. Does offline mean physical memory has been removed? **No. The range must be offline before remove_memory() can remove its architecture mapping/resource.**
4. Why can hot-remove fail in ZONE_MOVABLE? **Pinned/unmovable pages, huge pages, migration failures, holes or other constraints can still prevent isolation.**
5. What does CMA reserve? **A physically contiguous region whose idle pageblocks can serve suitable movable/reclaimable allocations until a contiguous allocation is requested.**
6. Does an IOMMU make physical pages contiguous? **No. It translates device IOVAs to physical pages; it can map scattered pages and may merge SG segments in the DMA API.**
7. Does a 64-bit PCI BAR prove 64-bit DMA capability? **No. BAR/MMIO and device-to-RAM DMA address widths are separate.**
8. What nents does dma_unmap_sg() receive? **The original input nents, not the smaller mapped count returned by dma_map_sg().**

## Key takeaways

- NUMA policy controls placement; cpusets constrain allowed nodes; inspect actual placement.
- Memory policy is applied at allocation time unless migration is explicitly requested.
- Memory hot-add, online, offline and remove are separate phases with explicit locking and migration.
- ZONE_MOVABLE improves hot-remove reliability but long-term pins and unmovable allocations remain important.
- CMA provides physical contiguity by migrating movable occupants out of a reserved area.
- IOMMU provides device address translation; SG support and DMA API semantics determine how physical fragments are exposed.
- DMA mask, coherent mask, segment size and segment boundary are part of the device contract.
- Stop/drain DMA before unmapping, unpinning or freeing memory.

## Next lesson

**Lesson 14 — DMA API and IOMMU: Coherent vs Streaming Mapping, Scatter-Gather, SWIOTLB, Cache Ownership and DMAengine.**

## References

- [NUMA memory policy, v7.4-rc4](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/numa_memory_policy.rst)
- [Memory hotplug, v7.4-rc4](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/memory-hotplug.rst)
- [Memory policy implementation](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/mempolicy.c)
- [Memory hotplug implementation](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/memory_hotplug.c)
- [CMA implementation](https://github.com/torvalds/linux/blob/v7.4-rc4/mm/cma.c)
- [DMA contiguous/CMA device integration](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/contiguous.c)
- [Direct DMA allocation](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/direct.c)
- [DMA mapping core](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/dma/mapping.c)
- [DMA API documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/core-api/dma-api.rst)
- [CMA debugfs documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/admin-guide/mm/cma_debugfs.rst)
- [Reserved-memory device association](https://github.com/torvalds/linux/blob/v7.4-rc4/drivers/of/of_reserved_mem.c)
- [CMA design proposal, December 2010](https://lkml.iu.edu/hypermail/linux/kernel/1012.1/02207.html)
- [CMA DMA-framework integration series, February 2012](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/1202.2/02800.html)
