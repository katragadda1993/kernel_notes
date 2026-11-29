#!/usr/bin/env python3
"""Read-only snapshot of Linux buddy and slab allocator observability."""
from __future__ import annotations
import argparse
import json
import os
import re
from pathlib import Path


def read_text(path: str) -> str | None:
    try:
        return Path(path).read_text(errors="replace")
    except (OSError, PermissionError):
        return None


def parse_buddyinfo(text: str, page_size: int) -> list[dict]:
    rows = []
    for line in text.splitlines():
        m = re.match(r"Node\s+(\d+),\s+zone\s+(\S+)\s+(.*)$", line)
        if not m:
            continue
        node, zone, tail = m.groups()
        counts = [int(x) for x in tail.split()]
        free_pages = sum(count * (1 << order) for order, count in enumerate(counts))
        nonzero = [
            {"order": order, "blocks": count,
             "pages_per_block": 1 << order,
             "block_bytes": (1 << order) * page_size}
            for order, count in enumerate(counts) if count
        ]
        rows.append({"node": int(node), "zone": zone,
                     "free_pages": free_pages,
                     "free_bytes": free_pages * page_size,
                     "orders": nonzero})
    return rows


def parse_slabinfo(text: str, top: int) -> list[dict]:
    rows = []
    for line in text.splitlines():
        if not line or line.startswith(("slabinfo", "#")):
            continue
        parts = line.split(":")
        head = parts[0].split()
        if len(head) < 6:
            continue
        try:
            name = head[0]
            active, total, objsize, objperslab, pagesperslab = map(int, head[1:6])
            slabdata = parts[2].split() if len(parts) > 2 else []
            active_slabs = int(slabdata[1]) if len(slabdata) > 1 else None
            total_slabs = int(slabdata[2]) if len(slabdata) > 2 else None
        except ValueError:
            continue
        rows.append({"cache": name, "active_objects": active,
                     "total_objects": total, "object_size": objsize,
                     "active_object_bytes": active * objsize,
                     "object_capacity_bytes": total * objsize,
                     "objects_per_slab": objperslab,
                     "pages_per_slab": pagesperslab,
                     "active_slabs": active_slabs, "total_slabs": total_slabs})
    rows.sort(key=lambda x: x["active_object_bytes"], reverse=True)
    return rows[:top]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--top", type=int, default=12, help="top slab caches to show")
    args = ap.parse_args()
    page_size = os.sysconf("SC_PAGE_SIZE")
    buddy_text = read_text("/proc/buddyinfo")
    slab_text = read_text("/proc/slabinfo")
    report = {
        "page_size_bytes": page_size,
        "buddyinfo_available": buddy_text is not None,
        "zones": parse_buddyinfo(buddy_text, page_size) if buddy_text else [],
        "slabinfo_available": slab_text is not None,
        "top_slab_caches_by_active_object_bytes": parse_slabinfo(slab_text, args.top) if slab_text else [],
        "optional_sources": {
            "/proc/pagetypeinfo": read_text("/proc/pagetypeinfo") is not None,
            "/proc/zoneinfo": read_text("/proc/zoneinfo") is not None,
            "/proc/allocinfo": read_text("/proc/allocinfo") is not None,
            "/sys/kernel/debug/page_owner_stacks/show_stacks": read_text("/sys/kernel/debug/page_owner_stacks/show_stacks") is not None,
        },
        "interpretation_limits": [
            "buddyinfo is a snapshot; allocations/frees can race the read",
            "free block counts do not reveal all migratetype constraints; inspect pagetypeinfo too",
            "slab active_object_bytes is an object-payload estimate, not physical slab bytes or fragmentation",
            "a free high-order block is not a guarantee that a future constrained allocation can use it",
        ],
    }
    print(json.dumps(report, indent=2))
    return 0 if buddy_text is not None and slab_text is not None else 2


if __name__ == "__main__":
    raise SystemExit(main())
