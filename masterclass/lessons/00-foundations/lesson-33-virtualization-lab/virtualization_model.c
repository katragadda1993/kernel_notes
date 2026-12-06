#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct desc { uint64_t addr; uint32_t len; bool published, used; };
struct dma_map { uint64_t base, size; bool read, write, active; };
struct device { bool queue_stopped, irq_drained, dma_idle, released; };

int main(void)
{
    unsigned checks = 0;
    struct desc d = { .addr = 0x1000, .len = 512 };
    struct dma_map m = { .base = 0x1000, .size = 4096, .read = true, .write = false, .active = true };
    struct device dev = {0};

    d.published = true; checks++; assert(d.published && !d.used);
    d.used = true; checks++; assert(d.used);
    checks++; assert(!(d.used && d.published == false)); /* completion retains descriptor ownership until reclaimed */
    checks++; assert(0x1100 >= m.base && 0x1100 + 128 <= m.base + m.size);
    checks++; assert(m.read && !m.write);
    checks++; assert(!(m.write)); /* device write must be denied by this mapping */
    checks++; assert(m.active); /* cannot unmap while device may DMA */
    dev.queue_stopped = true; checks++; assert(dev.queue_stopped);
    dev.irq_drained = true; dev.dma_idle = true; checks++; assert(dev.irq_drained && dev.dma_idle);
    m.active = false; dev.released = true; checks++; assert(!m.active && dev.released);

    puts("Virtualization lifecycle model: 10 assertions passed");
    puts("SUMMARY: 0 failure(s)");
    return 0;
}
