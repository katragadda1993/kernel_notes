# Lesson 09 Lab — Fork, Task State and Thread Identity

## Purpose

This userspace lab demonstrates the observable semantics that the kernel task model must implement:

- fork() creates a child with a logically separate private address space using copy-on-write;
- MAP_SHARED memory is visible to parent and child;
- a child blocked in pipe read is normally reported as S;
- an exited child remains Z until the parent reaps it;
- pthread_create() creates a distinct TID within the same TGID.

The program does not inspect private task_struct fields, select a CPU, or measure kernel scheduling latency. Use tracepoints for those questions.

## Build and run

Requirements: Linux, GCC or Clang, pthreads, /proc mounted.

~~~sh
make clean all
./fork_sched_lab
~~~

Expected output shape (PID/TID values vary):

~~~text
[parent] pid=520 child=521 private=10 shared=99 child_state=S
[state] child is sleeping in pipe read: /proc state S
[child]  pid=521 tid=521 private=99 shared=99
[state] child exited but is not yet reaped: /proc state Z
[parent] waitpid reaped child; /proc state now=?; exit=0
[main]  pid(TGID)=520 tid=520 shared=10
[pthread] pid(TGID)=520 tid=522 shared=15
[main]  after join: pid(TGID)=520 tid=520 shared=15
PASS: fork COW, MAP_SHARED visibility, S/Z/reap states, and pthread TGID/TID behavior observed.
~~~

The /proc state parser searches for the final closing parenthesis in /proc/PID/stat because the comm field can contain spaces and closing parentheses.

## Scheduler trace extension

On a host with tracefs enabled and the required privileges:

~~~sh
sudo mount -t tracefs tracefs /sys/kernel/tracing 2>/dev/null || true
cd /sys/kernel/tracing
echo 0 | sudo tee tracing_on
echo | sudo tee trace
for event in sched_process_fork sched_wakeup sched_wakeup_new sched_switch sched_process_exit; do
    echo 1 | sudo tee "events/sched/$event/enable"
done
echo 1 | sudo tee tracing_on
/path/to/fork_sched_lab
echo 0 | sudo tee tracing_on
sudo cat trace
~~~

If trace-cmd is installed:

~~~sh
sudo trace-cmd record \
  -e sched:sched_process_fork \
  -e sched:sched_wakeup \
  -e sched:sched_wakeup_new \
  -e sched:sched_switch \
  -e sched:sched_process_exit \
  -- ./fork_sched_lab
sudo trace-cmd report
~~~

For perf:

~~~sh
perf sched record -- ./fork_sched_lab
perf sched timehist
~~~

Tracepoint availability depends on kernel configuration and permissions. These optional commands were not run in the authoring environment because perf, trace-cmd, bpftrace, strace and mounted scheduler tracefs events were unavailable.

## Authoring validation

- GCC 14.2.0
- -O2 -g -Wall -Wextra -Werror -pthread
- Build passed.
- Six consecutive runs observed S and Z and reached PASS.
- Host kernel: 6.18.57, x86-64.

No kernel module or full v7.4-rc4 kernel build is part of this lab.
