#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

static long read_status_kb(const char *key)
{
    FILE *f = fopen("/proc/self/status", "r");
    char *line = NULL;
    size_t cap = 0;
    long value = -1;

    if (!f)
        return -1;
    while (getline(&line, &cap, f) >= 0) {
        long parsed;
        if (sscanf(line, "%*[^:]: %ld kB", &parsed) == 1 &&
            strncmp(line, key, strlen(key)) == 0) {
            value = parsed;
            break;
        }
    }
    free(line);
    fclose(f);
    return value;
}

static long long read_vmstat_counter(const char *key)
{
    FILE *f = fopen("/proc/vmstat", "r");
    char name[128];
    long long value;

    if (!f)
        return -1;
    while (fscanf(f, "%127s %lld", name, &value) == 2) {
        if (strcmp(name, key) == 0) {
            fclose(f);
            return value;
        }
    }
    fclose(f);
    return -1;
}

static void show_pin_counters(const char *label)
{
    long long acquired = read_vmstat_counter("nr_foll_pin_acquired");
    long long released = read_vmstat_counter("nr_foll_pin_released");

    printf("%s: nr_foll_pin_acquired=%lld nr_foll_pin_released=%lld\n",
           label, acquired, released);
    if (acquired < 0 || released < 0)
        puts("  counters unavailable on this kernel/configuration");
}

int main(int argc, char **argv)
{
    char *end = NULL;
    unsigned long mb = 16;
    long page_size = sysconf(_SC_PAGESIZE);
    size_t bytes;
    unsigned char *area;
    struct rlimit limit;
    long before, after;
    int locked_ok = 0;

    if (argc > 2) {
        fprintf(stderr, "usage: %s [MiB, 1..256]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        errno = 0;
        mb = strtoul(argv[1], &end, 10);
        if (errno || !end || *end || mb < 1 || mb > 256) {
            fprintf(stderr, "MiB must be an integer in 1..256\n");
            return 2;
        }
    }
    if (page_size <= 0 || mb > SIZE_MAX / (1024UL * 1024UL)) {
        fputs("invalid page size or allocation size\n", stderr);
        return 2;
    }

    bytes = (size_t)mb * 1024U * 1024U;
    area = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (area == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    for (size_t off = 0; off < bytes; off += (size_t)page_size)
        area[off] = (unsigned char)(off / (size_t)page_size);

    printf("allocated_and_touched=%lu MiB page_size=%ld bytes\n",
           mb, page_size);
    if (getrlimit(RLIMIT_MEMLOCK, &limit) == 0) {
        if (limit.rlim_cur == RLIM_INFINITY)
            puts("RLIMIT_MEMLOCK=unlimited");
        else
            printf("RLIMIT_MEMLOCK soft_limit=%llu bytes\n",
                   (unsigned long long)limit.rlim_cur);
    }

    before = read_status_kb("VmLck");
    show_pin_counters("before mlock");
    if (mlock(area, bytes) == 0) {
        locked_ok = 1;
        printf("mlock=success VmLck_before=%ld kB VmLck_after=%ld kB\n",
               before, read_status_kb("VmLck"));
    } else {
        printf("mlock=failed errno=%d (%s); continuing without locked pages\n",
               errno, strerror(errno));
    }

    puts("NOTE: mlock/VmLck is not a test of GUP FOLL_PIN or DMA mapping.");
    puts("      The vmstat counters are system-wide and may change due to other tasks.");
    show_pin_counters("after mlock attempt");

    if (locked_ok && munlock(area, bytes) != 0)
        perror("munlock");
    after = read_status_kb("VmLck");
    printf("after munlock: VmLck=%ld kB\n", after);
    show_pin_counters("after munlock");

    if (munmap(area, bytes) != 0) {
        perror("munmap");
        return 1;
    }
    puts("PASS: bounded mapping lifecycle completed; no kernel pin semantics inferred.");
    return 0;
}
