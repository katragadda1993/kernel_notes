#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <linux/mempolicy.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#define MAX_NODES_BITS 1024
#define MASK_WORDS (MAX_NODES_BITS / (8 * sizeof(unsigned long)))

static int first_online_node(void)
{
    FILE *fp = fopen("/sys/devices/system/node/online", "r");
    char buf[256];
    int node = -1;

    if (!fp)
        return -1;
    if (fgets(buf, sizeof(buf), fp)) {
        char *p = buf;
        while (*p && (*p < '0' || *p > '9'))
            p++;
        if (*p)
            node = (int)strtol(p, NULL, 10);
    }
    fclose(fp);
    return node;
}

static void show_numa_maps(uintptr_t start)
{
    FILE *fp = fopen("/proc/self/numa_maps", "r");
    char *line = NULL;
    size_t cap = 0;
    char prefix[32];
    int found = 0;

    if (!fp) {
        perror("fopen /proc/self/numa_maps");
        return;
    }
    snprintf(prefix, sizeof(prefix), "%" PRIxPTR, start);
    while (getline(&line, &cap, fp) >= 0) {
        if (!strncmp(line, prefix, strlen(prefix))) {
            printf("numa_maps: %s", line);
            found = 1;
            break;
        }
    }
    if (!found)
        puts("numa_maps: mapping line not found (VMA may have merged)");
    free(line);
    fclose(fp);
}

int main(int argc, char **argv)
{
    long page_size = sysconf(_SC_PAGESIZE);
    size_t bytes = 8U * 1024U * 1024U;
    void *region;
    unsigned long mask[MASK_WORDS] = {0};
    int node = first_online_node();
    int cpu = sched_getcpu();
    int mode = -1;
    size_t i;
    long rc;

    if (argc > 1) {
        char *end = NULL;
        unsigned long requested = strtoul(argv[1], &end, 10);
        if (!end || *end || requested < 1 || requested > 1024) {
            fprintf(stderr, "usage: %s [MiB: 1..1024]\n", argv[0]);
            return 2;
        }
        bytes = requested * 1024UL * 1024UL;
    }
    if (page_size <= 0 || node < 0 || node >= MAX_NODES_BITS) {
        fprintf(stderr, "cannot determine page size or supported online NUMA node\n");
        return 1;
    }

    printf("page_size=%ld bytes\n", page_size);
    printf("online_node_first=%d current_cpu=%d workload=%zu bytes\n", node, cpu, bytes);

    rc = syscall(SYS_get_mempolicy, &mode, NULL, 0UL, NULL, 0UL);
    if (rc == 0)
        printf("task_policy_mode=%d (MPOL_DEFAULT=%d)\n", mode, MPOL_DEFAULT);
    else
        printf("get_mempolicy unavailable: errno=%d (%s)\n", errno, strerror(errno));

    region = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (region == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    mask[node / (8 * sizeof(unsigned long))] |=
        1UL << (node % (8 * sizeof(unsigned long)));
    rc = syscall(SYS_mbind, region, bytes, MPOL_BIND, mask,
                 (unsigned long)MAX_NODES_BITS, 0UL);
    if (rc == 0)
        printf("mbind=success policy=MPOL_BIND node=%d (applied before first touch)\n", node);
    else
        printf("mbind unavailable: errno=%d (%s); continuing with default policy\n",
               errno, strerror(errno));

    for (i = 0; i < bytes; i += (size_t)page_size)
        ((volatile unsigned char *)region)[i] = (unsigned char)(i / (size_t)page_size);

    printf("touched_pages=%zu\n", (bytes + (size_t)page_size - 1) / (size_t)page_size);
    show_numa_maps((uintptr_t)region);

    if (munmap(region, bytes) != 0) {
        perror("munmap");
        return 1;
    }
    puts("PASS: NUMA policy probe completed; inspect the reported policy and placement rather than assuming mbind succeeded.");
    return 0;
}
