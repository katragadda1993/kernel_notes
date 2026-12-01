#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

static int parse_bdf(const char *s, unsigned *domain, unsigned *bus,
                     unsigned *dev, unsigned *fn)
{
    char tail;
    if (sscanf(s, "%x:%x:%x.%x%c", domain, bus, dev, fn, &tail) != 4)
        return -1;
    if (*domain > 0xffff || *bus > 0xff || *dev > 0x1f || *fn > 7)
        return -1;
    return 0;
}

static uint64_t bar_size(uint64_t mask, int is_64bit, int io_space)
{
    uint64_t attr_mask = io_space ? 0x3ULL : 0xfULL;
    uint64_t address_mask = mask & ~attr_mask;
    if (is_64bit)
        return (~address_mask) + 1;
    return (uint32_t)(~(uint32_t)address_mask) + 1U;
}

static double pcie_gbps_per_lane(unsigned gen)
{
    static const double rates[] = {0.0, 0.250, 0.500, 0.984615,
                                   1.969230, 3.938461};
    if (gen >= sizeof(rates) / sizeof(rates[0]))
        return 0.0;
    return rates[gen];
}

static int mps_supported_by_all(const unsigned *supported, size_t n,
                                unsigned bytes)
{
    for (size_t i = 0; i < n; i++)
        if (supported[i] < bytes)
            return 0;
    return 1;
}

int main(void)
{
    unsigned domain, bus, dev, fn;
    if (parse_bdf("0000:5e:00.1", &domain, &bus, &dev, &fn))
        return 1;
    printf("PASS BDF: %04x:%02x:%02x.%u\n", domain, bus, dev, fn);

    if (!parse_bdf("0000:00:32.0", &domain, &bus, &dev, &fn)) {
        puts("FAIL invalid device number accepted");
        return 1;
    }
    puts("PASS BDF range validation");

    uint64_t size32 = bar_size(0xfffff000ULL, 0, 0);
    if (size32 != 0x1000) {
        printf("FAIL 32-bit BAR size=%" PRIx64 "\n", size32);
        return 1;
    }
    printf("PASS 32-bit memory BAR mask -> size 0x%" PRIx64 "\n", size32);

    uint64_t size64 = bar_size(0xfffffffff0000000ULL, 1, 0);
    if (size64 != 0x10000000ULL) {
        printf("FAIL 64-bit BAR size=%" PRIx64 "\n", size64);
        return 1;
    }
    printf("PASS 64-bit memory BAR mask -> size 0x%" PRIx64 "\n", size64);

    unsigned mps_path[] = {512, 256, 512, 128};
    if (mps_supported_by_all(mps_path, 4, 256)) {
        puts("FAIL oversized MPS accepted");
        return 1;
    }
    if (!mps_supported_by_all(mps_path, 4, 128)) {
        puts("FAIL safe MPS rejected");
        return 1;
    }
    puts("PASS path MPS ceiling: 128 bytes (minimum supported along path)");

    double gen3 = pcie_gbps_per_lane(3);
    if (gen3 < 0.984 || gen3 > 0.985) {
        printf("FAIL Gen3 rate=%.6f GB/s\n", gen3);
        return 1;
    }
    printf("PASS Gen3 x4 theoretical encoded rate ~= %.2f GB/s per direction before TLP/DLLP overhead\n",
           gen3 * 4.0);

    puts("PASS model: no config-space writes, BAR sizing writes, reset or link retraining");
    puts("SUMMARY: 0 failure(s)");
    return 0;
}
