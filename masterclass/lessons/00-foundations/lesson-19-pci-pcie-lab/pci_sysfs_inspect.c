#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SYSFS_PCI "/sys/bus/pci/devices"
#define CFG_BYTES 4096

static uint16_t le16(const unsigned char *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int read_text(const char *path, char *buf, size_t size)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    if (!fgets(buf, (int)size, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    buf[strcspn(buf, "\r\n")] = '\0';
    return 0;
}

static void read_link_basename(const char *path, char *buf, size_t size)
{
    char tmp[512];
    ssize_t n = readlink(path, tmp, sizeof(tmp) - 1);
    if (n < 0) {
        snprintf(buf, size, "-");
        return;
    }
    tmp[n] = '\0';
    const char *base = strrchr(tmp, '/');
    const char *name = base ? base + 1 : tmp;
    if (size) {
        strncpy(buf, name, size - 1);
        buf[size - 1] = '\0';
    }
}

static unsigned count_entries(const char *path)
{
    DIR *d = opendir(path);
    if (!d)
        return 0;
    unsigned n = 0;
    struct dirent *de;
    while ((de = readdir(d)))
        if (de->d_name[0] != '.')
            n++;
    closedir(d);
    return n;
}

static unsigned count_resource_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    char line[256];
    unsigned n = 0;
    while (fgets(line, sizeof(line), f)) {
        unsigned long long start = 0, end = 0, flags = 0;
        if (sscanf(line, "%llx %llx %llx", &start, &end, &flags) == 3 &&
            (start || end || flags))
            n++;
    }
    fclose(f);
    return n;
}

static const char *speed_name(unsigned speed)
{
    switch (speed) {
    case 1: return "2.5 GT/s";
    case 2: return "5.0 GT/s";
    case 3: return "8.0 GT/s";
    case 4: return "16.0 GT/s";
    case 5: return "32.0 GT/s";
    case 6: return "64.0 GT/s";
    default: return "unknown/reserved";
    }
}

static void inspect_config(const char *path)
{
    unsigned char cfg[CFG_BYTES] = {0};
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        printf("    config: unavailable (%s)\n", strerror(errno));
        return;
    }
    ssize_t got = pread(fd, cfg, sizeof(cfg), 0);
    close(fd);
    if (got < 64) {
        printf("    config: short read (%zd bytes)\n", got);
        return;
    }

    unsigned header = cfg[0x0e] & 0x7f;
    unsigned status = le16(&cfg[0x06]);
    printf("    config: %zd bytes, header-type=%u, capabilities=%s\n",
           got, header, (status & 0x10) ? "present" : "not advertised");

    unsigned pcie_pos = 0;
    if (status & 0x10) {
        unsigned pos = cfg[0x34] & ~3u;
        unsigned char seen[256] = {0};
        for (unsigned steps = 0; pos >= 0x40 && pos + 2 <= (unsigned)got &&
                                  steps < 48; steps++) {
            if (seen[pos])
                break;
            seen[pos] = 1;
            unsigned id = cfg[pos];
            unsigned next = cfg[pos + 1] & ~3u;
            if (id == 0x10) {
                pcie_pos = pos;
                break;
            }
            if (!next || next < 0x40)
                break;
            pos = next;
        }
    }

    if (pcie_pos && pcie_pos + 0x14 <= (unsigned)got) {
        uint16_t link_cap = le16(&cfg[pcie_pos + 0x0c]);
        uint16_t link_sta = le16(&cfg[pcie_pos + 0x12]);
        unsigned max_speed = link_cap & 0xf;
        unsigned max_width = (link_cap >> 4) & 0x3f;
        unsigned cur_speed = link_sta & 0xf;
        unsigned cur_width = (link_sta >> 4) & 0x3f;
        printf("    PCIe: capability@0x%02x, max=%s x%u, current=%s x%u\n",
               pcie_pos, speed_name(max_speed), max_width,
               speed_name(cur_speed), cur_width);
    } else {
        printf("    PCIe: standard capability not readable/present\n");
    }

    unsigned aer = 0;
    if (got >= 0x104) {
        unsigned pos = 0x100;
        for (unsigned steps = 0; pos >= 0x100 && pos + 4 <= (unsigned)got &&
                                  steps < 256; steps++) {
            uint32_t h = le32(&cfg[pos]);
            if (!h || h == 0xffffffff)
                break;
            if ((h & 0xffff) == 0x0001) {
                aer = pos;
                break;
            }
            unsigned next = (h >> 20) & 0xfff;
            if (!next || next < 0x100 || (next & 3))
                break;
            pos = next;
        }
    }
    printf("    AER extended capability: %s", aer ? "present" : "not readable/present");
    if (aer)
        printf(" at 0x%03x", aer);
    putchar('\n');
}

int main(int argc, char **argv)
{
    unsigned limit = 8;
    if (argc > 1) {
        char *end = NULL;
        unsigned long v = strtoul(argv[1], &end, 10);
        if (!end || *end || v == 0 || v > 1024) {
            fprintf(stderr, "usage: %s [max-devices:1..1024]\n", argv[0]);
            return 2;
        }
        limit = (unsigned)v;
    }

    DIR *d = opendir(SYSFS_PCI);
    if (!d) {
        perror(SYSFS_PCI);
        return 1;
    }

    printf("Read-only PCI sysfs inspection (%s)\n", SYSFS_PCI);
    printf("No config writes, BAR probes, resets, driver binds or resource mmaps are performed.\n");
    unsigned shown = 0;
    struct dirent *de;
    while ((de = readdir(d)) && shown < limit) {
        if (de->d_name[0] == '.')
            continue;
        char dir[512], path[640], vendor[64], device[64], class[64], driver[128];
        char iommu[128], numa[64], speed[64], width[64], max_speed[64], max_width[64];
        snprintf(dir, sizeof(dir), "%s/%s", SYSFS_PCI, de->d_name);
        snprintf(path, sizeof(path), "%s/vendor", dir);
        if (read_text(path, vendor, sizeof(vendor))) continue;
        snprintf(path, sizeof(path), "%s/device", dir);
        if (read_text(path, device, sizeof(device))) continue;
        snprintf(path, sizeof(path), "%s/class", dir);
        if (read_text(path, class, sizeof(class))) snprintf(class, sizeof(class), "?");
        snprintf(path, sizeof(path), "%s/driver", dir);
        read_link_basename(path, driver, sizeof(driver));
        snprintf(path, sizeof(path), "%s/iommu_group", dir);
        read_link_basename(path, iommu, sizeof(iommu));
        snprintf(path, sizeof(path), "%s/numa_node", dir);
        if (read_text(path, numa, sizeof(numa))) snprintf(numa, sizeof(numa), "?");
        snprintf(path, sizeof(path), "%s/current_link_speed", dir);
        if (read_text(path, speed, sizeof(speed))) snprintf(speed, sizeof(speed), "n/a");
        snprintf(path, sizeof(path), "%s/current_link_width", dir);
        if (read_text(path, width, sizeof(width))) snprintf(width, sizeof(width), "n/a");
        snprintf(path, sizeof(path), "%s/max_link_speed", dir);
        if (read_text(path, max_speed, sizeof(max_speed))) snprintf(max_speed, sizeof(max_speed), "n/a");
        snprintf(path, sizeof(path), "%s/max_link_width", dir);
        if (read_text(path, max_width, sizeof(max_width))) snprintf(max_width, sizeof(max_width), "n/a");
        snprintf(path, sizeof(path), "%s/resource", dir);
        unsigned resources = count_resource_lines(path);
        snprintf(path, sizeof(path), "%s/msi_irqs", dir);
        unsigned vectors = count_entries(path);

        printf("\n%s  vendor=%s device=%s class=%s\n", de->d_name, vendor, device, class);
        printf("    driver=%s iommu-group=%s numa-node=%s resource-lines=%u MSI-IRQs=%u\n",
               driver, iommu, numa, resources, vectors);
        printf("    sysfs-link: current=%s x%s max=%s x%s\n",
               speed, width, max_speed, max_width);
        snprintf(path, sizeof(path), "%s/config", dir);
        inspect_config(path);
        shown++;
    }
    closedir(d);
    printf("\nInspected %u device(s). Results describe this host/container only.\n", shown);
    return shown ? 0 : 1;
}
