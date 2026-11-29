#!/usr/bin/env python3
"""Educational model of DMA mask, maximum segment size and boundary splitting."""

DMA_MASK_32 = (1 << 32) - 1

def dma_mask_ok(address, length, mask):
    if length <= 0:
        return False
    end = address + length - 1
    return end >= address and (address & ~mask) == 0 and (end & ~mask) == 0

def split_segments(address, length, max_segment_size, boundary_mask):
    if length <= 0 or max_segment_size <= 0:
        raise ValueError('length and max_segment_size must be positive')
    boundary_size = boundary_mask + 1
    if boundary_size & (boundary_size - 1):
        raise ValueError('boundary_mask must be 2^n - 1')
    out = []
    current = address
    remaining = length
    while remaining:
        to_boundary = boundary_size - (current & boundary_mask)
        chunk = min(remaining, max_segment_size, to_boundary)
        out.append((current, chunk))
        current += chunk
        remaining -= chunk
    return out

if __name__ == '__main__':
    base = 0x1FFF0000
    length = 256 * 1024
    max_seg = 128 * 1024
    boundary = 0xFFFF  # descriptor must not cross a 64 KiB boundary
    print(f'32-bit mask accepts 0x{base:x}+{length}: {dma_mask_ok(base, length, DMA_MASK_32)}')
    print(f'32-bit mask accepts 0x{0x1_0000_0000:x}+4096: {dma_mask_ok(0x1_0000_0000, 4096, DMA_MASK_32)}')
    segments = split_segments(base, length, max_seg, boundary)
    print(f'segments={len(segments)} max_segment={max_seg} boundary={boundary + 1}')
    for i, (addr, size) in enumerate(segments):
        assert size <= max_seg
        assert (addr & boundary) + size <= boundary + 1
        assert dma_mask_ok(addr, size, DMA_MASK_32)
        print(f'  [{i}] dma=0x{addr:08x} len={size}')
    print('PASS: descriptor constraints satisfied in the model')
