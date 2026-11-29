#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static long faults_minor(void)
{
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) {
        perror("getrusage");
        exit(EXIT_FAILURE);
    }
    return ru.ru_minflt;
}

static size_t resident_pages(void *addr, size_t len, size_t page_size)
{
    size_t pages = len / page_size;
    unsigned char *vec = calloc(pages, sizeof(*vec));
    if (!vec) {
        perror("calloc mincore vector");
        exit(EXIT_FAILURE);
    }
    if (mincore(addr, len, vec) != 0) {
        perror("mincore");
        free(vec);
        exit(EXIT_FAILURE);
    }
    size_t resident = 0;
    for (size_t i = 0; i < pages; ++i)
        resident += !!(vec[i] & 1U);
    free(vec);
    return resident;
}

int main(void)
{
    const long page_size_long = sysconf(_SC_PAGESIZE);
    if (page_size_long <= 0) {
        fprintf(stderr, "invalid page size\n");
        return EXIT_FAILURE;
    }
    const size_t page_size = (size_t)page_size_long;
    const size_t pages = 2048;
    const size_t length = pages * page_size;

    unsigned char *region = mmap(NULL, length, PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (region == MAP_FAILED) {
        perror("mmap");
        return EXIT_FAILURE;
    }

    printf("page_size=%zu bytes, mapping=%zu bytes (%zu pages)\n",
           page_size, length, pages);
    printf("resident immediately after mmap: %zu/%zu pages\n",
           resident_pages(region, length, page_size), pages);

    const long before_touch = faults_minor();
    for (size_t i = 0; i < pages; ++i)
        region[i * page_size] = (unsigned char)(i & 0xffU);
    const long after_touch = faults_minor();
    const size_t resident_after_touch = resident_pages(region, length, page_size);
    printf("write-touch minor-fault delta: %ld\n", after_touch - before_touch);
    printf("resident after write-touch: %zu/%zu pages\n",
           resident_after_touch, pages);

    for (size_t i = 0; i < pages; ++i) {
        if (region[i * page_size] != (unsigned char)(i & 0xffU)) {
            fprintf(stderr, "data verification failed at page %zu\n", i);
            munmap(region, length);
            return EXIT_FAILURE;
        }
    }

    fflush(NULL);
    const unsigned char parent_value = region[0];
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        munmap(region, length);
        return EXIT_FAILURE;
    }
    if (child == 0) {
        const long child_before = faults_minor();
        region[0] = 0x5aU;
        const long child_after = faults_minor();
        printf("child: value=%u, write minor-fault delta=%ld\n",
               (unsigned int)region[0], child_after - child_before);
        fflush(stdout);
        _exit(EXIT_SUCCESS);
    }

    int status = 0;
    if (waitpid(child, &status, 0) != child) {
        perror("waitpid");
        munmap(region, length);
        return EXIT_FAILURE;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "child failed\n");
        munmap(region, length);
        return EXIT_FAILURE;
    }
    printf("parent after child write: value=%u (expected %u)\n",
           (unsigned int)region[0], (unsigned int)parent_value);
    if (region[0] != parent_value) {
        fprintf(stderr, "MAP_PRIVATE isolation check failed\n");
        munmap(region, length);
        return EXIT_FAILURE;
    }

    if (mprotect(region + page_size, page_size, PROT_READ) != 0) {
        perror("mprotect");
        munmap(region, length);
        return EXIT_FAILURE;
    }
    printf("mprotect: second page changed to read-only; read=%u\n",
           (unsigned int)region[page_size]);

    if (munmap(region, length) != 0) {
        perror("munmap");
        return EXIT_FAILURE;
    }
    puts("PASS: demand allocation, page residency, private COW isolation and VMA protection change observed.");
    return EXIT_SUCCESS;
}
