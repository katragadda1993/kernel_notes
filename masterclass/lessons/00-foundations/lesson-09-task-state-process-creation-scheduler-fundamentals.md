# Lesson 09 — Task State, Process Creation and Scheduler Fundamentals

**Stage:** 3 — Core kernel internals  
**Source baseline:** Linux v7.4-rc4  
**Duration:** 60 minutes  
**Lab:** fork/clone semantics, copy-on-write, task states, zombie reaping and pthread TGID/TID identity

> **Core mental model:** Linux schedules tasks. A process is a user-facing grouping of one or more tasks that share selected resources. A task becoming runnable, being placed on a CPU runqueue, and actually executing are three different events.

## 1. Learning objectives and 60-minute agenda

By the end of this lesson, you should be able to:

- distinguish a Linux task, thread, process, PID and thread-group ID;
- explain the important task states and why TASK_RUNNING does not mean “currently on a CPU”;
- trace fork/clone/clone3 through kernel_clone(), copy_process(), sched_fork() and wake_up_new_task();
- explain how wait queues and try_to_wake_up() move tasks from sleep to runnable;
- describe per-CPU runqueues, scheduling classes, CPU selection and context switching;
- understand why the fair scheduling class is now based on EEVDF rather than the original CFS selection rule;
- debug a task that is sleeping, stuck in uninterruptible sleep, starved, or waking on an unexpected CPU;
- relate host scheduling latency to an ALSA/DMA audio pipeline without confusing CPU scheduling with hardware DMA progress.

| Minutes | Topic |
|---|---|
| 00–05 | Lesson 08 recap; task versus process |
| 05–15 | task_struct, PID/TID/TGID and resource sharing |
| 15–25 | Task states, blocking and wakeup protocol |
| 25–37 | fork/clone creation path and scheduler initialization |
| 37–47 | Runqueues, scheduling classes, EEVDF and context switch |
| 47–53 | Audio/SoC timing example and debugging |
| 53–58 | Hands-on lab and source-trace exercise |
| 58–60 | Knowledge check and next lesson |

## 2. Why Linux has tasks rather than one process object per application

Lesson 08 established that locks and wait primitives must be selected from the execution context and shared-state contract. The next question is: **what exactly is the scheduler protecting and selecting?**

Linux's fundamental schedulable entity is a task, represented by a struct task_struct. A task normally corresponds to one kernel-scheduled thread. A multithreaded process therefore has multiple task_struct objects.

The word *process* is useful at the API and userspace level, but it is not a single scheduler object. A process is commonly the thread group identified by a TGID, together with resources shared by its threads.

### 2.1 Task, process and thread

| Term | Practical meaning | Kernel representation |
|---|---|---|
| Task | One schedulable execution context | One task_struct |
| Thread | A task that belongs to a thread group and shares selected process resources | task_struct plus shared group/resource objects |
| Process | Usually the thread group and its shared resources | group_leader, signal_struct and related objects |
| TID | ID of one task/thread | task_struct PID identity |
| TGID | ID shared by all threads in a process | Thread-group identity; userspace getpid() reports this |
| PID namespace ID | Namespace-relative view of a task's ID | struct pid with namespace mappings |

A task_struct contains scheduler state and links to other objects. Important fields include:

- __state and exit_state: execution/exit state;
- pid, tgid and group_leader: task and thread-group identity;
- real_parent and parent: parent relationships;
- mm and active_mm: user address-space relationship;
- files, fs, signal and sighand: references to resource objects;
- sched_class and sched_entity: scheduler policy and fair-class accounting;
- on_rq and on_cpu: runqueue/execution bookkeeping.

Do not treat task_struct as a stable userspace ABI. Its layout and fields are kernel implementation details and can change between releases.

### 2.2 Shared resources are separate objects

A thread group can share some or all of these objects:

- mm_struct — virtual address space and page-table ownership;
- files_struct — descriptor table;
- fs_struct — current working directory and root directory;
- sighand_struct — signal dispositions and handlers;
- signal_struct — thread-group signal/accounting state;
- namespaces and other subsystem objects.

This separation is important for drivers and kernel subsystems. A file descriptor number is not a struct file pointer, a PID is not a task_struct pointer, and a device reference does not automatically keep every object reachable from a task alive.

### 2.3 fork() versus pthread creation

A normal fork creates a new task and a new process/thread group. The child receives a logically separate address space. Linux normally implements the initial memory separation using copy-on-write (COW): page tables and memory-management metadata are prepared so that private pages can be shared until one side writes. A write fault then creates a private copy as required.

A pthread is different. The userspace threading library uses the clone-family interface with flags that share the address space and other resources. The new thread has its own task_struct and TID, but shares the TGID and selected process resources.

Do not reduce this to “fork copies everything” or “threads share everything.” Each resource has its own sharing rule.

### 2.4 Clone flags that matter

The UAPI definitions in include/uapi/linux/sched.h include:

| Flag | Effect |
|---|---|
| CLONE_VM | Share the address space |
| CLONE_FILES | Share the file-descriptor table |
| CLONE_FS | Share filesystem context |
| CLONE_SIGHAND | Share signal handlers |
| CLONE_THREAD | Join the same thread group |
| CLONE_VFORK | Parent waits for child exec/exit completion |
| CLONE_NEWNS / CLONE_NEWUSER / CLONE_NEWPID | Create selected namespaces |

The kernel validates flag combinations. For example, CLONE_THREAD requires compatible signal-handler and address-space sharing. A userspace library's exact flags are an implementation detail; inspect the actual syscall when that detail matters.

**Important distinction:** fork() normally gives the child a new descriptor table, but the entries refer to the same open file descriptions. Therefore file offsets and some file status state can still be shared after fork. CLONE_FILES is the stronger operation that shares the descriptor table itself.

## 3. Task states: state is not the same as CPU placement

The state definitions are in include/linux/sched.h. In v7.4-rc4, TASK_RUNNING is zero. That zero value is intentional and is one reason task state must be interpreted carefully.

### 3.1 Important states

| Kernel state | Common /proc state | Meaning |
|---|---|---|
| TASK_RUNNING | R | Runnable or currently running |
| TASK_INTERRUPTIBLE | S | Sleeping; a matching wakeup or signal can make it runnable |
| TASK_UNINTERRUPTIBLE | D | Sleeping for a condition that ordinary signals do not normally interrupt |
| TASK_KILLABLE | Usually D | Uninterruptible wait that permits fatal-signal wakeup |
| TASK_STOPPED | T | Stopped by job control |
| TASK_TRACED | t | Stopped for tracing/debugging |
| TASK_WAKING | Usually transient | Wakeup transition in progress |
| TASK_PARKED | Usually not a normal userspace state | Kernel thread parked |
| TASK_NEW | Internal | New task is not yet eligible to run |
| EXIT_ZOMBIE | Z | Task exited; parent/observer has not completed reaping |
| EXIT_DEAD | X / disappearing | Final exit/release state |

Two state domains matter:

1. task_struct->__state describes the task's execution/wait state.
2. task_struct->exit_state describes exit/reaping state.

EXIT_ZOMBIE is not simply another value that should be ORed into __state. The exit path sets exit_state to EXIT_ZOMBIE and notifies the parent. wait()/waitpid() or another autoreap path eventually permits release.

### 3.2 TASK_RUNNING does not mean currently executing

A task in TASK_RUNNING may be:

- executing on a CPU; or
- runnable and waiting on a runqueue.

The scheduler separately tracks whether a task is queued and whether it is currently on a CPU. In source, task_on_rq_queued(), task_curr() and the on_rq/on_cpu bookkeeping answer different questions.

A useful mental model:

~~~text
TASK_RUNNING
    |
    +-- on_cpu = true  -> executing now
    |
    +-- on_rq = queued -> runnable, waiting for CPU time
~~~

Do not read on_rq/on_cpu directly from userspace or build driver logic around these internal fields. Use tracepoints and documented interfaces for observation.

### 3.3 D state is a symptom, not a root cause

A task shown as D may be waiting for storage, a device response, a page fault dependency, a filesystem lock, a driver completion, or another uninterruptible condition. D does not prove that the kernel is deadlocked.

Useful evidence:

- /proc/PID/wchan — wait-channel symbol when available;
- /proc/PID/stack — kernel stack, normally requiring privilege;
- /proc/PID/status and /proc/PID/stat;
- blocked-task reports, lockdep output, I/O traces and driver logs.

SIGKILL does not instantly make an uninterruptible waiter disappear. The task must first reach a point where the pending fatal signal can be acted on or the awaited condition resolves.

### 3.4 Three commonly confused “idle” concepts

- The per-CPU idle task is a special task selected when no ordinary runnable work is available.
- TASK_IDLE is a task-state combination based on uninterruptible sleep and TASK_NOLOAD.
- SCHED_IDLE is a userspace scheduling policy with extremely low fair-class weight.

They are not synonyms.

## 4. Blocking and waking: the condition is the contract

A task usually blocks because it cannot make progress until a condition becomes true. A wait queue is a mechanism for sleeping and waking; it is not the condition itself.

### 4.1 Correct wait pattern

Prefer a helper such as wait_event_interruptible() or wait_for_completion() rather than open-coding task-state changes.

Conceptual flow:

~~~text
Waiter                                      Producer
------                                      --------
check condition
condition false
register on wait queue
set sleep state
recheck condition
schedule()
                                            update condition
                                            publish state/data
                                            wake wait queue
run again
recheck condition
condition true
finish wait
~~~

The waiter must recheck the predicate after waking. Wakeups can be spurious, another consumer may have taken the resource, and a signal or timeout may also end the wait.

A producer should update the condition before issuing the wakeup. If the condition/data is protected by a lock, the lock establishes the relevant ordering. If lockless state is used, the design needs an explicit memory-ordering argument. A wakeup is not a substitute for protecting arbitrary shared data.

### 4.2 try_to_wake_up()

In v7.4-rc4, wake_up_process() routes through try_to_wake_up(). The scheduler must coordinate task state, the task's runqueue and possible CPU migration. It uses task and runqueue synchronization; remote wakeups may require additional queueing and rescheduling work.

Important properties:

- the target may already be running or runnable;
- a successful wakeup does not mean the task executes immediately;
- CPU affinity and CPU-hotplug state constrain placement;
- the task may wake on another CPU;
- the caller must keep the task object valid for the duration of the operation.

For a kthread created with kthread_create(), wake_up_process() is a valid way to start it. Drivers should not call internal wake_up_new_task(), write task->__state directly, or retain a raw task_struct pointer without a lifetime rule.

### 4.3 Lost wakeup: the classic failure

A bad design checks a condition, then goes to sleep without a protocol that prevents the producer from changing the condition and waking the task in the gap.

The fix is not “add a delay.” Use the wait-queue/completion APIs correctly, update the predicate before wakeup, and use the lock or release/acquire protocol that protects the predicate. The v7.4-rc4 try_to_wake_up() implementation explicitly pairs ordering with the waiter's state-setting protocol.

## 5. Process creation: from syscall to runnable task

The main v7.4-rc4 source path is in kernel/fork.c and kernel/sched/core.c.

~~~text
userspace fork()/clone()/clone3()
              |
              v
      kernel_clone(args)
              |
              v
      copy_process(...)
        | allocate/duplicate task_struct
        | copy or share credentials/resources
        | copy_mm / copy_files / copy_sighand ...
        | allocate PID identity
        | scheduler setup
        v
      task is fully constructed
              |
              v
      sched_fork() -> TASK_NEW
              |
              v
      kernel_clone() publishes fork event
              |
              v
      wake_up_new_task()
        | TASK_RUNNING
        | select CPU
        | activate on runqueue
        | trace wakeup_new
        | check preemption
              |
              v
      scheduler may run child
~~~

The exact order of resource operations is visible in copy_process(); the diagram is a conceptual summary, not a replacement for the source.

### 5.1 kernel_clone() and copy_process()

In v7.4-rc4:

1. kernel_clone() receives struct kernel_clone_args.
2. It calls copy_process().
3. copy_process() creates and initializes the task, copies or shares resources according to flags, handles PID allocation and performs scheduler setup.
4. On failure, copy_process() follows explicit bad_fork_* cleanup paths and returns an error pointer.
5. On success, kernel_clone() records the fork trace event and obtains the child PID.
6. It calls wake_up_new_task().
7. The child can be scheduled before the parent returns to userspace.

This last point matters when writing tests: never assume the parent always prints before the child. The observed order is a scheduling outcome, not a fork API guarantee.

### 5.2 Why TASK_NEW exists

sched_fork() initializes scheduler bookkeeping and sets the new task's __state to TASK_NEW. The source comment explains the reason: the task must not run, and an external wakeup must not insert it into a runqueue, before construction is complete.

This is a construction/publication boundary:

- before publication: initialize all required task and resource state;
- after publication: other kernel paths may find or wake the task;
- before freeing: stop new references and wait for existing users to finish.

This is the same lifetime discipline used in drivers when a device object is initialized before registration.

### 5.3 wake_up_new_task() and CPU selection

wake_up_new_task() changes the new task to TASK_RUNNING, chooses a CPU, activates the task on that CPU's runqueue, emits sched_wakeup_new and checks whether the current task should be preempted.

The source comment explains why CPU selection is performed here rather than earlier: cpus_ptr may change during the fork path, and a CPU selected earlier may go offline due to CPU hotplug.

This is a useful example of a general kernel rule: a placement decision is valid only while the constraints used to make it remain valid.

### 5.4 fork, vfork, clone and exec

| Operation | New task? | Address-space behavior | Parent behavior |
|---|---|---|---|
| fork() | Yes | New mm_struct with COW semantics | Parent and child continue independently |
| vfork() | Yes | Temporarily shared address space | Parent waits until child execs or exits |
| clone() / clone3() | Yes | Depends on flags | Depends on flags and exit signal |
| pthread_create() | Yes | Normally shares VM and thread-group resources | Caller continues |
| execve() | No new task in the normal case | Replaces current task's userspace image/mm | Current task becomes new program image |

execve() is not a synonym for fork(). It replaces the current task's userspace program image. A fork followed by exec is a common shell pattern, but the two operations solve different problems.

## 6. Scheduler architecture: runqueues and scheduling classes

Linux uses per-CPU runqueues. A runqueue tracks the currently executing task, runnable tasks, scheduling-class state, clock/accounting information and load-balancing state.

A simplified path:

~~~text
event (block / wakeup / preemption / yield / tick)
                    |
                    v
             __schedule()
                    |
                    v
          choose active sched_class
                    |
                    v
             pick_next_task()
                    |
                    v
       prev == next ? ---- yes ---> keep running
                    |
                    no
                    v
             context_switch()
                    |
          +---------+----------+
          |                    |
      address-space         register/stack
      management            switch_to()
          |                    |
          +---------+----------+
                    v
            finish_task_switch()
~~~

Not every call into the scheduler causes a context switch. If the current task remains the best choice, the scheduler can release its locks and continue without switching.

### 6.1 Scheduling classes

The v7.4-rc4 linker script orders scheduler classes from higher to lower precedence:

1. stop — per-CPU stopper/stop-machine-related work;
2. deadline — SCHED_DEADLINE;
3. real-time — SCHED_FIFO and SCHED_RR;
4. fair — SCHED_NORMAL and SCHED_BATCH;
5. sched_ext — optional BPF-defined scheduling class when configured/active;
6. idle — per-CPU idle task.

The exact active class chain depends on configuration and sched_ext state. The fair and sched_ext classes can be skipped/selected as sched_ext takes over or returns tasks to fair scheduling.

Do not confuse policy names with class names. SCHED_IDLE is a policy, not the per-CPU idle scheduling class.

### 6.2 Fair scheduling and EEVDF

The original CFS design was merged in Linux 2.6.23. Its documentation describes an ideal multitasking CPU: each runnable entity would receive a proportional share of CPU time. CFS tracked normalized virtual runtime and selected the entity with the smallest virtual runtime.

Linux began transitioning the fair class to EEVDF in 6.6. EEVDF means Earliest Eligible Virtual Deadline First.

At a conceptual level:

- virtual runtime tracks service received, normalized by task weight;
- lag represents whether an entity is owed service or has received more than its fair share;
- only eligible entities are considered;
- among eligible entities, the scheduler chooses the earliest virtual deadline;
- a shorter requested slice can improve responsiveness without discarding the fairness model.

The v7.4-rc4 fair scheduler still uses the historical name fair_sched_class and CFS-related data structures, but the selection logic includes pick_eevdf(). Do not teach the old “always pick the smallest vruntime” rule as the complete current algorithm.

### 6.3 Real-time and deadline policies

- SCHED_FIFO: fixed-priority real-time scheduling; a running task can continue until it blocks, yields, exits or is preempted by higher-priority work.
- SCHED_RR: real-time fixed priority with round-robin time slicing among equal-priority tasks.
- SCHED_DEADLINE: reservation-oriented scheduling using runtime, relative deadline and period, with admission/bandwidth checks.
- SCHED_NORMAL: ordinary fair scheduling.
- SCHED_BATCH: fair-class policy with batch-oriented behavior.
- SCHED_IDLE: extremely low-weight fair policy.

Real-time policy is not a magic latency switch. A badly designed SCHED_FIFO thread can starve kernel workers or other critical tasks. A deadline reservation must be based on measured worst-case execution time and a realistic period. Affinity, IRQ placement, CPU capacity, power state and firmware/interrupt latency still matter.

### 6.4 Context switch is more than saving registers

In v7.4-rc4, __schedule() chooses the next task and calls context_switch() when the task changes. context_switch() handles address-space/TLB context where required and calls the architecture switch path. The switch_to() macro performs the architecture-specific register/stack transition.

A kernel thread has no ordinary userspace mm. The scheduler uses active_mm/lazy-TLB handling for kernel-thread transitions; therefore not every context switch is a full address-space switch.

## 7. SoC/audio example: scheduler latency versus DMA progress

Consider stereo PCM playback at 48 kHz with 128 frames per period.

\[
T_{period} = \frac{128}{48000} = 2.667\ \text{ms}
\]

At 96 kHz, the same 128-frame period is only 1.333 ms.

A typical host-side path is:

~~~text
ALSA userspace thread
       |
       | writes/commits PCM data
       v
ALSA PCM / ASoC driver
       |
       v
DMA descriptors and ring
       |
       v
DMA engine -> interconnect -> SRAM/DRAM
       |
       v
DSP / serial interface / codec
       |
       v
period IRQ -> handler/thread -> snd_pcm_period_elapsed()
       |
       v
waiter becomes runnable -> scheduler selects CPU -> userspace refills
~~~

Important distinctions:

1. Once a DMA descriptor is owned by the engine, the DMA transfer can progress while the userspace task is sleeping.
2. The host scheduler does not schedule the DMA engine or the codec.
3. If the host thread is not scheduled before the available PCM/DMA buffering is exhausted, the stream may underrun.
4. A DMA FIFO underflow, an ALSA XRUN and a codec/serial-clock failure are different failure classes and require different evidence.

For a 48 kHz, 128-frame period, measure IRQ-to-wakeup, wakeup-to-on-CPU, application refill time and next descriptor submission. Do not report one aggregate “audio latency” when the stages are independently measurable.

### Practical debug sequence

- Verify DMA pointer/descriptor progress and FIFO status first.
- Trace the DMA/PCM period interrupt and the call into ALSA.
- Trace sched_wakeup for the audio TID and sched_switch when it actually runs.
- Inspect CPU affinity, competing real-time tasks, cgroup CPU limits and IRQ affinity.
- Compare the measured wake-to-run delay with the remaining buffer slack.
- Check runtime PM, clock gating and firmware IPC separately.

The DSP firmware may have its own scheduler and real-time execution model. Linux schedules the host-side process and kernel threads; it does not directly schedule DSP firmware tasks.

## 8. Debugging playbook

| Symptom | Likely cause | Evidence / next step |
|---|---|---|
| Process is R but not progressing | Runnable but not getting CPU, affinity/cgroup constraint, high-priority load | sched_switch, per-CPU runqueue pressure, affinity and cgroup CPU settings |
| Process is S indefinitely | Wait predicate never becomes true, lost event, missing completion | wchan, stack, waitqueue condition, producer/IRQ/firmware logs |
| Process is D | Uninterruptible I/O/resource wait | kernel stack, block/device trace, driver completion and timeout path |
| Process is Z | Parent has not reaped child, or autoreap semantics differ | waitpid/waitid, SIGCHLD disposition, parent lifecycle |
| Child runs before parent prints | Normal scheduling outcome after wake_up_new_task() | Do not rely on print order; synchronize with pipes/events in tests |
| Audio thread wakes late | CPU contention, affinity, RT priority inversion, IRQ placement or power-state exit | sched_wakeup/sched_switch plus IRQ and PM traces |
| Thread appears on unexpected CPU | Affinity changed, CPU hotplug, scheduler placement/load balance | sched_migrate_task, cpuset and sched_setaffinity state |
| Fork fails under load | PID/resource limit, memory pressure, security/namespace constraint | errno, RLIMIT_NPROC, cgroup pids.max, memory pressure and audit logs |

### Useful observation commands

~~~sh
# Thread IDs and states for one process
ps -L -o pid,tid,ppid,stat,psr,ni,pri,cls,rtprio,comm -p "$PID"

# Per-task scheduling statistics and policy-related data
cat /proc/"$PID"/sched
cat /proc/"$PID"/status

# Every task in a thread group
ls /proc/"$PID"/task/

# CPU affinity
taskset -pc "$PID"

# Scheduling policy and priority
chrt -p "$PID"
~~~

When available, useful scheduler tracepoints include:

- sched:sched_process_fork
- sched:sched_process_exec
- sched:sched_process_exit
- sched:sched_wakeup
- sched:sched_wakeup_new
- sched:sched_switch
- sched:sched_migrate_task

For example, with trace-cmd installed and tracefs enabled:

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

Or use perf sched record/timehist. These tools may be unavailable or restricted in containers. A missing trace facility is not evidence that the scheduler event did not happen.

## 9. Source archaeology: scheduler extensibility and wakeup correctness

### 9.1 sched_ext enable/disable race — merged mainline

The merged sched_ext fixes in commit [f441d24349a3](https://github.com/torvalds/linux/commit/f441d24349a3fb7f0b0f8f76f05686e448fd0b10) are directly relevant to process creation and scheduler class transitions.

The pull description documents two races:

- During enable, a task could switch to sched_ext before the scheduler core had finished patching all static-key call sites. The task could become runnable while the core was not yet consistently selecting sched_ext tasks.
- During disable, tasks falling back to fair scheduling could be starved by a real-time task while teardown waited for RCU grace periods.

The merged changes gate task routing until the enable patching is complete, attach fair-server bandwidth before fallback, and pass ENQUEUE_RQ_SELECTED on the initial enqueue when CPU selection has already run.

**Engineering lesson:** changing a task's scheduling class is a lifecycle transition. The scheduler must agree on the task's class before enqueue, dequeue, wakeup and selection paths can safely observe it. A task must not become runnable in a class that the active scheduler chain cannot yet select.

### 9.2 Waitqueue cleanup — merged mainline

Commit [964d54793da7](https://github.com/torvalds/linux/commit/964d54793da74d0fe3d8f3b5742590f954a21c97) removes obsolete list-head checks and safe-from iteration logic in __wake_up_common(). Its commit message explains that the logic remained after wait bookmarks had already been removed.

This is a cleanup, not a new wakeup API. It is a good example of source archaeology: follow the earlier optimization, find the later removal, then remove stale scaffolding without claiming a behavioral change that the diff does not establish.

### 9.3 BPF struct_ops type identity — merged mainline

Commit [80184a7381c1](https://github.com/torvalds/linux/commit/80184a7381c11eae0103f0c432e2adf6a5fd476f) tightens the association between a BPF program and a struct_ops map. Numeric BTF type IDs are not globally unique across modules, so the check also compares the BTF object/type context. sched_ext is one of the callers affected by the association API change.

This is a type-identity and validation issue, not a scheduling-policy algorithm change.

## 10. Hands-on lab

The lab is deliberately a userspace program. It demonstrates observable process/task semantics without pretending to inspect private kernel structures.

It checks:

1. fork creates a child with a private COW variable;
2. MAP_SHARED memory remains visible to both processes;
3. a child blocked in pipe read appears as S;
4. an exited but unreaped child appears as Z;
5. waitpid reaps the child;
6. a pthread has the same TGID/getpid() but a different TID/gettid().

Files:

- [Lab README](lesson-09-task-state-process-creation-scheduler-fundamentals/README.md)
- [fork_sched_lab.c](lesson-09-task-state-process-creation-scheduler-fundamentals/fork_sched_lab.c)
- [Makefile](lesson-09-task-state-process-creation-scheduler-fundamentals/Makefile)

Build and run:

~~~sh
cd masterclass/lessons/00-foundations/lesson-09-task-state-process-creation-scheduler-fundamentals
make clean all
./fork_sched_lab
~~~

Expected output shape (PIDs vary):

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

The lab does not prove which CPU the scheduler selected or measure kernel wakeup latency. Use scheduler tracepoints for that.

### Validation record

- Compiler: GCC 14.2.0.
- Build flags: -O2 -g -Wall -Wextra -Werror -pthread.
- Build: passed.
- Runtime: six consecutive runs reached PASS and observed both S and Z states.
- Host: x86-64 Linux 6.18.57.
- perf, trace-cmd, bpftrace, strace and mounted scheduler tracefs events were unavailable in this environment; kernel tracepoint correlation is therefore documented but not claimed as executed.
- No kernel module, full v7.4-rc4 build, arm64 test or hardware scheduler measurement was performed.

## 11. Exercises

- **Beginner:** Explain why a pthread has a distinct TID but the same getpid() value as the main thread.
- **Beginner:** Explain why TASK_RUNNING includes a runnable task waiting on a CPU.
- **Beginner:** Compare TASK_INTERRUPTIBLE, TASK_UNINTERRUPTIBLE and EXIT_ZOMBIE.
- **Intermediate:** Trace fork through kernel_clone(), copy_process(), sched_fork() and wake_up_new_task(). Identify the point at which the child becomes eligible to run.
- **Intermediate:** Explain why copy_files() and CLONE_FILES are not the same operation.
- **Intermediate:** Capture sched_wakeup and sched_switch for a blocked worker. Calculate wake-to-run latency and distinguish it from the worker's execution time.
- **Advanced:** Review the sched_ext enable race in f441d24349a3. Explain why a static-key patching transition must be synchronized with task class selection.
- **Advanced:** A 96 kHz, 128-frame PCM stream reports XRUNs only under CPU load. Design a trace plan that separates DMA progress, period IRQ delay, task wakeup latency, scheduling delay and application refill time.
- **Advanced:** Explain how CPU hotplug and affinity changes make early fork-time CPU selection unsafe.
- **Architecture/design:** Choose between fair, SCHED_FIFO/RR and SCHED_DEADLINE for a periodic audio host thread. Include budget, starvation, IRQ placement, affinity, power-state exit and failure-recovery trade-offs.

## 12. Knowledge check

1. Is one task_struct allocated per process or per schedulable thread?
2. Why does TASK_RUNNING not prove that the task is executing?
3. Why is EXIT_ZOMBIE separate from __state?
4. What does CLONE_VM change, and how does that differ from CLONE_FILES?
5. Why does sched_fork() assign TASK_NEW?
6. What does wake_up_new_task() do after task construction?
7. Why can a wakeup return successfully without the task executing immediately?
8. What is the conceptual difference between CFS virtual runtime and EEVDF virtual deadline selection?
9. Why can a high-priority SCHED_FIFO task create starvation even when it is behaving according to policy?
10. In an ALSA DMA pipeline, which stages are controlled by the Linux scheduler and which continue independently in hardware?

Answer checkpoints: [Interview question bank](../../INTERVIEW-QUESTION-BANK.md), questions 207–216.

## 13. References

All implementation links below are pinned to Linux **v7.4-rc4**.

- [kernel/fork.c — copy_process() construction](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/fork.c#L2029-L2055)
- [kernel/fork.c — scheduler setup and resource sharing in copy_process()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/fork.c#L2290-L2348)
- [kernel/fork.c — kernel_clone() and wake_up_new_task() call](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/fork.c#L2744-L2840)
- [kernel/sched/core.c — sched_fork()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c#L4877-L4910)
- [kernel/sched/core.c — wake_up_new_task()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c#L5015-L5055)
- [kernel/sched/core.c — try_to_wake_up()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c#L4330-L4410)
- [kernel/sched/core.c — __schedule() and context-switch call](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c#L7211-L7394)
- [kernel/sched/core.c — context_switch()](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/core.c#L5525-L5588)
- [kernel/exit.c — zombie state and reaping](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/exit.c#L740-L780)
- [include/linux/sched.h — task-state definitions](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/sched.h#L106-L152)
- [include/linux/sched.h — sched_entity](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/sched.h#L573-L610)
- [include/linux/sched.h — task_struct](https://github.com/torvalds/linux/blob/v7.4-rc4/include/linux/sched.h#L836-L900)
- [kernel/sched/sched.h — scheduling-class declarations and active-class iteration](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/sched.h#L2909-L2928)
- [include/uapi/linux/sched.h — clone flags](https://github.com/torvalds/linux/blob/v7.4-rc4/include/uapi/linux/sched.h#L11-L35)
- [include/asm-generic/vmlinux.lds.h — scheduling-class order](https://github.com/torvalds/linux/blob/v7.4-rc4/include/asm-generic/vmlinux.lds.h#L155-L164)
- [kernel/sched/fair.c — pick_eevdf() and fair_sched_class](https://github.com/torvalds/linux/blob/v7.4-rc4/kernel/sched/fair.c#L1132-L1185)
- [Documentation/scheduler/sched-design-CFS.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/scheduler/sched-design-CFS.rst)
- [Documentation/scheduler/sched-eevdf.rst](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/scheduler/sched-eevdf.rst)
- [sched_ext documentation](https://github.com/torvalds/linux/blob/v7.4-rc4/Documentation/scheduler/sched-ext.rst)
- [sched_ext merged fixes, 2026-11-25](https://github.com/torvalds/linux/commit/f441d24349a3fb7f0b0f8f76f05686e448fd0b10)
- [Waitqueue bookmark cleanup, 2026-11-26](https://github.com/torvalds/linux/commit/964d54793da74d0fe3d8f3b5742590f954a21c97)
- [BPF struct_ops BTF identity fix, 2026-11-26](https://github.com/torvalds/linux/commit/80184a7381c11eae0103f0c432e2adf6a5fd476f)
- [fork(2)](https://man7.org/linux/man-pages/man2/fork.2.html)
- [clone(2)](https://man7.org/linux/man-pages/man2/clone.2.html)
- [waitpid(2)](https://man7.org/linux/man-pages/man2/waitpid.2.html)
- [proc_pid_stat(5) — Linux process state reporting](https://man7.org/linux/man-pages/man5/proc_pid_stat.5.html)

## 14. Completion criteria

Draw the object-sharing graph for fork() and pthread_create(), then trace the new task from TASK_NEW to runqueue activation. Explain every state transition, wakeup predicate and CPU-placement constraint. Capture a scheduler wakeup/switch trace on a system with tracefs or perf enabled. For an audio workload, prove whether the limiting factor is hardware DMA progress, IRQ delivery, wakeup latency, scheduler delay or application refill time.

**Next lesson:** Lesson 10 — Virtual Memory, Address Spaces, Page Tables and Page Faults.
