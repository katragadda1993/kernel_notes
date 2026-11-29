#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int private_value = 10;
static int thread_shared_value = 10;

static long gettid_linux(void)
{
    return syscall(SYS_gettid);
}

static char proc_state(pid_t pid)
{
    char path[64];
    char line[4096];

    snprintf(path, sizeof(path), "/proc/%ld/stat", (long)pid);
    FILE *f = fopen(path, "r");
    if (!f)
        return '?';
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        return '?';
    }
    fclose(f);

    /* comm is parenthesized and may itself contain spaces or ')' characters. */
    char *right = strrchr(line, ')');
    if (!right || right[1] != ' ' || right[2] == '\0')
        return '?';
    return right[2];
}

static void *thread_worker(void *arg)
{
    (void)arg;
    thread_shared_value += 5;
    printf("[pthread] pid(TGID)=%ld tid=%ld shared=%d\n",
           (long)getpid(), gettid_linux(), thread_shared_value);
    return NULL;
}

static int wait_for_state(pid_t pid, char wanted, int attempts)
{
    const struct timespec delay = {.tv_sec = 0, .tv_nsec = 1000000};

    for (int i = 0; i < attempts; i++) {
        if (proc_state(pid) == wanted)
            return 0;
        nanosleep(&delay, NULL);
    }
    return -1;
}

int main(void)
{
    int ready_pipe[2], release_pipe[2];
    int *shared_value;
    pid_t child;
    char token;
    int status;
    int observed_sleep = 0;
    int observed_zombie = 0;
    int rc;

    setvbuf(stdout, NULL, _IONBF, 0);
    shared_value = mmap(NULL, sizeof(*shared_value), PROT_READ | PROT_WRITE,
                        MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared_value == MAP_FAILED) {
        perror("mmap");
        return 1;
    }
    *shared_value = 10;

    if (pipe(ready_pipe) || pipe(release_pipe)) {
        perror("pipe");
        return 1;
    }

    child = fork();
    if (child < 0) {
        perror("fork");
        return 1;
    }

    if (child == 0) {
        close(ready_pipe[0]);
        close(release_pipe[1]);
        private_value = 99; /* COW: this write is private to the child. */
        __atomic_store_n(shared_value, 99, __ATOMIC_RELEASE);
        token = 'R';
        if (write(ready_pipe[1], &token, 1) != 1)
            _exit(2);
        if (read(release_pipe[0], &token, 1) != 1)
            _exit(3); /* blocked here: normally TASK_INTERRUPTIBLE (S in /proc). */

        printf("[child]  pid=%ld tid=%ld private=%d shared=%d\n",
               (long)getpid(), gettid_linux(), private_value,
               __atomic_load_n(shared_value, __ATOMIC_ACQUIRE));
        close(ready_pipe[1]);
        close(release_pipe[0]);
        _exit(0);
    }

    close(ready_pipe[1]);
    close(release_pipe[0]);
    if (read(ready_pipe[0], &token, 1) != 1) {
        fprintf(stderr, "parent: child did not signal readiness\n");
        return 1;
    }

    printf("[parent] pid=%ld child=%ld private=%d shared=%d child_state=%c\n",
           (long)getpid(), (long)child, private_value,
           __atomic_load_n(shared_value, __ATOMIC_ACQUIRE), proc_state(child));

    if (wait_for_state(child, 'S', 100) == 0) {
        observed_sleep = 1;
        printf("[state] child is sleeping in pipe read: /proc state S\n");
    } else {
        printf("[state] child did not remain observably in S; current=%c\n",
               proc_state(child));
    }

    token = 'G';
    if (write(release_pipe[1], &token, 1) != 1) {
        perror("release pipe write");
        return 1;
    }
    close(ready_pipe[0]);
    close(release_pipe[1]);

    if (wait_for_state(child, 'Z', 1000) == 0) {
        observed_zombie = 1;
        printf("[state] child exited but is not yet reaped: /proc state Z\n");
    } else {
        printf("[state] zombie state was not observed (current=%c)\n",
               proc_state(child));
    }

    if (waitpid(child, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }
    printf("[parent] waitpid reaped child; /proc state now=%c; exit=%d\n",
           proc_state(child), WIFEXITED(status) ? WEXITSTATUS(status) : -1);

    pthread_t thread;
    printf("[main]  pid(TGID)=%ld tid=%ld shared=%d\n",
           (long)getpid(), gettid_linux(), thread_shared_value);

    rc = pthread_create(&thread, NULL, thread_worker, NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(rc));
        return 1;
    }
    rc = pthread_join(thread, NULL);
    if (rc != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(rc));
        return 1;
    }
    printf("[main]  after join: pid(TGID)=%ld tid=%ld shared=%d\n",
           (long)getpid(), gettid_linux(), thread_shared_value);

    munmap(shared_value, sizeof(*shared_value));
    if (!observed_sleep || !observed_zombie) {
        fprintf(stderr, "PARTIAL: COW/shared-memory and pthread checks ran, but a task-state observation was missed.\n");
        return 2;
    }
    puts("PASS: fork COW, MAP_SHARED visibility, S/Z/reap states, and pthread TGID/TID behavior observed.");
    return 0;
}
