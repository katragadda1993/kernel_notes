#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double seconds(struct timespec a, struct timespec b)
{
    return (double)(b.tv_sec - a.tv_sec) +
           (double)(b.tv_nsec - a.tv_nsec) / 1000000000.0;
}

int main(int argc, char **argv)
{
    char *end = NULL;
    unsigned long mib;
    long page_size = sysconf(_SC_PAGESIZE);
    size_t bytes;
    volatile unsigned char *buf;
    struct timespec start, stop;

    if (argc != 2 || page_size <= 0) {
        fprintf(stderr, "usage: %s <MiB, 1..512>\n", argv[0]);
        return 2;
    }
    errno = 0;
    mib = strtoul(argv[1], &end, 10);
    if (errno || !end || *end || mib < 1 || mib > 512 ||
        mib > SIZE_MAX / (1024UL * 1024UL)) {
        fprintf(stderr, "invalid size (allowed 1..512 MiB)\n");
        return 2;
    }
    bytes = (size_t)mib * 1024U * 1024U;
    buf = malloc(bytes);
    if (!buf) {
        perror("malloc");
        return 1;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &start)) {
        perror("clock_gettime");
        free((void *)buf);
        return 1;
    }
    for (size_t off = 0; off < bytes; off += (size_t)page_size)
        buf[off] = (unsigned char)(off / (size_t)page_size);
    if (clock_gettime(CLOCK_MONOTONIC, &stop)) {
        perror("clock_gettime");
        free((void *)buf);
        return 1;
    }
    printf("allocated=%lu MiB page_size=%ld first_touch=%.6f seconds\n",
           mib, page_size, seconds(start, stop));
    free((void *)buf);
    return 0;
}
