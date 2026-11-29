#!/usr/bin/env python3
"""Read-only NUMA, memory-hotplug and CMA inventory; performs no writes."""
import glob
import json
import re
from pathlib import Path

ROOT = Path('/sys/devices/system')

def read(path):
    try:
        return Path(path).read_text().strip()
    except (OSError, UnicodeError):
        return None

def parse_ranges(value):
    if not value:
        return []
    out = []
    for part in value.split(','):
        if '-' in part:
            a, b = (int(x) for x in part.split('-', 1))
            out.extend(range(a, b + 1))
        elif part.strip():
            out.append(int(part))
    return out

nodes_online = parse_ranges(read(ROOT / 'node/online'))
node_data = []
for nid in nodes_online:
    base = ROOT / f'node/node{nid}'
    distance = read(base / 'distance')
    node_data.append({
        'node': nid,
        'cpulist': read(base / 'cpulist'),
        'meminfo': read(base / 'meminfo'),
        'distance': distance.split() if distance else None,
    })

block_size_text = read(ROOT / 'memory/block_size_bytes')
try:
    block_size = int(block_size_text, 0) if block_size_text else None
except ValueError:
    block_size = None

blocks = []
for path in sorted(glob.glob(str(ROOT / 'memory/memory[0-9]*'))):
    p = Path(path)
    if not re.fullmatch(r'memory\d+', p.name):
        continue
    blocks.append({
        'id': p.name,
        'state': read(p / 'state') or read(p / 'online'),
        'valid_zones': read(p / 'valid_zones'),
        'removable': read(p / 'removable'),
    })

meminfo = read('/proc/meminfo') or ''
cma = {}
for key in ('CmaTotal', 'CmaFree'):
    m = re.search(rf'^{key}:\s*(.+)$', meminfo, re.M)
    cma[key] = m.group(1) if m else None

cma_debug = []
for path in sorted(glob.glob('/sys/kernel/debug/cma/*')):
    p = Path(path)
    if p.is_dir():
        cma_debug.append({'name': p.name, 'base_pfn': read(p / 'base_pfn'),
                          'count': read(p / 'count'), 'used': read(p / 'used')})

cmdline = read('/proc/cmdline') or ''
result = {
    'online_nodes': nodes_online,
    'nodes': node_data,
    'memory_block_size_bytes': block_size,
    'memory_block_count': len(blocks),
    'memory_blocks_sample': blocks[:12],
    'cma_meminfo_kB': cma,
    'cma_debugfs': cma_debug,
    'cma_cmdline_tokens': [x for x in cmdline.split() if x.startswith('cma=')],
    'read_only': True,
    'limitations': 'A sysfs/procfs snapshot only; it does not prove that memory can be offlined or that a CMA allocation will succeed.'
}
print(json.dumps(result, indent=2))
