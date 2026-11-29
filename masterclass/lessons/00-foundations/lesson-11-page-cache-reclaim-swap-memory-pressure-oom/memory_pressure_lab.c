#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/types.h>
#include <unistd.h>

static long page_size;

static void print_meminfo(const char *tag)
{
    FILE *f = fopen("/proc/meminfo", "r");
    char line[256];
    unsigned long long available = 0, cached = 0, swap_total = 0, swap_free = 0;

    if (!f) {
        printf("[%s] /proc/meminfo unavailable: %s\n", tag, strerror(errno));
        return;
    }
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "MemAvailable: %llu kB", &available) == 1)
            continue;
        if (sscanf(line, "Cached: %llu kB", &cached) == 1)
            continue;
        if (sscanf(line, "SwapTotal: %llu kB", &swap_total) == 1)
            continue;
        if (sscanf(line, "SwapFree: %llu kB", &swap_free) == 1)
            continue;
    }
    fclose(f);
    printf("[%s] MemAvailable=%llu MiB Cached=%llu MiB Swap=%llu/%llu MiB free/total\n",
           tag, available / 1024, cached / 1024, swap_free / 1024,
           swap_total / 1024);
}

static void print_cgroup_snapshot(void)
{
    static const char *const files[] = {
        "/sys/fs/cgroup/memory.current",
        "/sys/fs/cgroup/memory.high",
        "/sys/fs/cgroup/memory.max",
        "/sys/fs/cgroup/memory.swap.current",
        "/sys/fs/cgroup/memory.events",
        "/sys/fs/cgroup/memory.pressure",
    };
    size_t i;

    puts("[cgroup-v2] available root-cgroup observations:");
    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        FILE *f = fopen(files[i], "r");
        char buf[512];
        if (!f) {
            printf("  %s: unavailable (%s)\n", files[i], strerror(errno));
            continue;
        }
        printf("  %s: ", files[i]);
        while (fgets(buf, sizeof(buf), f)) {
            size_t n = strlen(buf);
            if (n && buf[n - 1] == '\n')
                buf[n - 1] = '\0';
            printf("%s | ", buf);
        }
        puts("");
        fclose(f);
    }
}

static void print_faults(const char *tag, const struct rusage *before,
                         const struct rusage *after)
{
    printf("[%s] minor_faults_delta=%ld major_faults_delta=%ld\n", tag,
           after->ru_minflt - before->ru_minflt,
           after->ru_majflt - before->ru_majflt);
}

static size_t count_resident(void *addr, size_t length)
{
    size_t pages = length / (size_t)page_size;
    unsigned char *vec = calloc(pages, sizeof(*vec));
    size_t i, resident = 0;

    if (!vec) {
        perror("calloc(mincore vector)");
        return SIZE_MAX;
    }
    if (mincore(addr, length, vec) != 0) {
        perror("mincore");
        free(vec);
        return SIZE_MAX;
    }
    for (i = 0; i < pages; i++)
        resident += !!(vec[i] & 1);
    free(vec);
    return resident;
}

static int write_all_at(int fd, const void *buf, size_t len, off_t offset)
{
    const unsigned char *p = buf;
    size_t done = 0;

    while (done < len) {
        ssize_t n = pwrite(fd, p + done, len - done, offset + (off_t)done);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (n == 0) {
            errno = EIO;
            return -1;
        }
        done += (size_t)n;
    }
    return 0;
}

int main(int argc, char **argv)
{
    char path[] = "./lesson11-cache-XXXXXX";
    char *anon = MAP_FAILED, *file_map = MAP_FAILED;
    unsigned char *page = NULL;
    struct rusage r0, r1, r2;
    struct statfs sfs;
    size_t mib = 32, bytes, pages, i, anon_resident;
    int fd = -1, rc = EXIT_FAILURE;

    page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) {
        fprintf(stderr, "cannot determine page size\n");
        return EXIT_FAILURE;
    }
    if (argc > 2) {
        fprintf(stderr, "usage: %s [MiB, default 32; maximum 128]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        char *end = NULL;
        unsigned long value;
        errno = 0;
        value = strtoul(argv[1], &end, 10);
        if (errno || !end || *end || value == 0 || value > 128) {
            fprintf(stderr, "size must be an integer from 1 to 128 MiB\n");
            return EXIT_FAILURE;
        }
        mib = (size_t)value;
    }
    if (mib > SIZE_MAX / (1024U * 1024U)) {
        fprintf(stderr, "size overflow\n");
        return EXIT_FAILURE;
    }
    bytes = mib * 1024U * 1024U;
    pages = bytes / (size_t)page_size;
    if (bytes % (size_t)page_size) {
        fprintf(stderr, "requested size is not page aligned\n");
        return EXIT_FAILURE;
    }

    printf("page_size=%ld bytes workload=%zu MiB pages=%zu\n", page_size,
           mib, pages);
    print_meminfo("before");
    print_cgroup_snapshot();
    if (getrusage(RUSAGE_SELF, &r0) != 0) {
        perror("getrusage");
        goto out;
    }

    anon = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (anon == MAP_FAILED) {
        perror("mmap anonymous");
        goto out;
    }
    for (i = 0; i < bytes; i += (size_t)page_size)
        anon[i] = (char)(i / (size_t)page_size);
    anon_resident = count_resident(anon, bytes);
    printf("[anonymous] touched=%zu MiB resident=%zu/%zu pages\n", mib,
           anon_resident, pages);

    fd = mkstemp(path);
    if (fd < 0) {
        perror("mkstemp");
        goto out;
    }
    if (ftruncate(fd, (off_t)bytes) != 0) {
        perror("ftruncate");
        goto out;
    }
    page = malloc((size_t)page_size);
    if (!page) {
        perror("malloc page buffer");
        goto out;
    }
    for (i = 0; i < (size_t)page_size; i++)
        page[i] = (unsigned char)(i * 31U + 7U);
    for (i = 0; i < bytes; i += (size_t)page_size) {
        if (write_all_at(fd, page, (size_t)page_size, (off_t)i) != 0) {
            perror("pwrite file page");
            goto out;
        }
    }
    if (fsync(fd) != 0) {
        perror("fsync");
        goto out;
    }
    if (fstatfs(fd, &sfs) == 0)
        printf("[file] created %zu MiB temporary file; filesystem magic=0x%lx\n",
               mib, (unsigned long)sfs.f_type);
    file_map = mmap(NULL, bytes, PROT_READ, MAP_SHARED, fd, 0);
    if (file_map == MAP_FAILED) {
        perror("mmap file");
        goto out;
    }
    {
        volatile unsigned long checksum = 0;
        for (i = 0; i < bytes; i += (size_t)page_size)
            checksum += (unsigned char)file_map[i];
        printf("[file-cache] read-touch checksum=%lu resident=%zu/%zu pages\n",
               checksum, count_resident(file_map, bytes), pages);
    }

    if (getrusage(RUSAGE_SELF, &r1) != 0) {
        perror("getrusage after touch");
        goto out;
    }
    print_faults("touch", &r0, &r1);
    print_meminfo("after-touch");
    print_cgroup_snapshot();

    if (munmap(file_map, bytes) != 0) {
        perror("munmap file");
        file_map = MAP_FAILED;
        goto out;
    }
    file_map = MAP_FAILED;
    {
        int advice = posix_fadvise(fd, 0, (off_t)bytes, POSIX_FADV_DONTNEED);
        if (advice != 0)
            printf("[advice] POSIX_FADV_DONTNEED returned %s; cache drop not requested successfully\n",
                   strerror(advice));
        else
            puts("[advice] POSIX_FADV_DONTNEED issued; it is advisory, not a reclaim guarantee");
    }
    file_map = mmap(NULL, bytes, PROT_READ, MAP_SHARED, fd, 0);
    if (file_map == MAP_FAILED) {
        perror("mmap file after advice");
        goto out;
    }
    printf("[after-advice] file-cache resident snapshot=%zu/%zu pages (not a guarantee of future residency)\n",
           count_resident(file_map, bytes), pages);
    if (munmap(file_map, bytes) != 0) {
        perror("munmap file after advice");
        file_map = MAP_FAILED;
        goto out;
    }
    file_map = MAP_FAILED;

    if (getrusage(RUSAGE_SELF, &r2) != 0) {
        perror("getrusage final");
        goto out;
    }
    print_faults("post-advice", &r1, &r2);
    print_meminfo("after-advice");
    puts("NOTE: no global memory pressure, swap exhaustion, or OOM was induced.");
    puts("NOTE: mincore reports residency; it does not expose PFNs or prove eviction.");
    puts("NOTE: cgroup counters may be unavailable, delegated, or include sibling workloads.");
    rc = EXIT_SUCCESS;

out:
    if (file_map != MAP_FAILED)
        munmap(file_map, bytes);
    if (anon != MAP_FAILED)
        munmap(anon, bytes);
    if (fd >= 0)
        close(fd);
    unlink(path);
    free(page);
    return rc;
}
