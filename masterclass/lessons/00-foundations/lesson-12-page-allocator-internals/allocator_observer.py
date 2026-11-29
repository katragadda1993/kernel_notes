#!/usr/bin/env python3
"""Read-only buddy/slab allocator snapshot."""
from __future__ import annotations
import argparse, json, os, re
from pathlib import Path

def read(path):
    try: return Path(path).read_text(errors="replace")
    except OSError: return None

def buddy(text, page_size):
    out=[]
    for line in text.splitlines():
        m=re.match(r"Node\s+(\d+),\s+zone\s+(\S+)\s+(.*)$",line)
        if not m: continue
        node,zone,tail=m.groups(); counts=[int(x) for x in tail.split()]
        pages=sum(n*(1<<o) for o,n in enumerate(counts))
        orders=[{"order":o,"blocks":n,"pages_per_block":1<<o,"block_bytes":(1<<o)*page_size} for o,n in enumerate(counts) if n]
        out.append({"node":int(node),"zone":zone,"free_pages":pages,"free_bytes":pages*page_size,"orders":orders})
    return out

def slabs(text, top):
    out=[]
    for line in text.splitlines():
        if not line or line.startswith(("slabinfo","#")): continue
        parts=line.split(":"); h=parts[0].split()
        if len(h)<6: continue
        try:
            name=h[0]; active,total,size,per_slab,pages_per_slab=map(int,h[1:6])
            sd=parts[2].split() if len(parts)>2 else []
            active_slabs=int(sd[1]) if len(sd)>1 else None
            total_slabs=int(sd[2]) if len(sd)>2 else None
        except ValueError: continue
        out.append({"cache":name,"active_objects":active,"total_objects":total,"object_size":size,
                    "active_object_bytes":active*size,"object_capacity_bytes":total*size,
                    "objects_per_slab":per_slab,"pages_per_slab":pages_per_slab,
                    "active_slabs":active_slabs,"total_slabs":total_slabs})
    return sorted(out,key=lambda x:x["active_object_bytes"],reverse=True)[:top]

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument("--top",type=int,default=12);args=ap.parse_args()
    ps=os.sysconf("SC_PAGE_SIZE"); b=read("/proc/buddyinfo");s=read("/proc/slabinfo")
    report={"page_size_bytes":ps,"buddyinfo_available":b is not None,"zones":buddy(b,ps) if b else [],
            "slabinfo_available":s is not None,"top_slab_caches_by_active_object_bytes":slabs(s,args.top) if s else [],
            "optional_sources":{p:read(p) is not None for p in ["/proc/pagetypeinfo","/proc/zoneinfo","/proc/allocinfo","/sys/kernel/debug/page_owner_stacks/show_stacks"]},
            "interpretation_limits":["buddyinfo is a racing snapshot","migration-type constraints require pagetypeinfo","slab object bytes are not physical slab fragmentation","free high-order blocks do not guarantee a constrained allocation"]}
    print(json.dumps(report,indent=2));return 0 if b is not None and s is not None else 2
if __name__=="__main__": raise SystemExit(main())
