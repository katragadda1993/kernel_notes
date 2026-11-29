// SPDX-License-Identifier: GPL-2.0
/*
 * Lesson 08: execution contexts and synchronization.
 * A bounded producer kthread demonstrates a mutex, spinlock, wait queue,
 * atomic progress counter and completion. This is a teaching module only.
 */
#include <linux/atomic.h>
#include <linux/completion.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/wait.h>

#define LESSON08_MAX_SAMPLES 32
#define LESSON08_MAX_DELAY_MS 100
#define LESSON08_TIMEOUT_MS 5000

static unsigned int target_samples = 5;
module_param(target_samples, uint, 0444);
MODULE_PARM_DESC(target_samples, "Number of sample events to produce (0..32)");

static unsigned int delay_ms = 10;
module_param(delay_ms, uint, 0444);
MODULE_PARM_DESC(delay_ms, "Delay between events in milliseconds (0..100)");

struct lesson08_state {
	struct mutex config_lock;
	spinlock_t sample_lock;
	wait_queue_head_t progress_wq;
	struct completion producer_done;
	atomic_t produced;
	unsigned int target;
	unsigned int delay;
	u32 last_sample;
};

static struct lesson08_state state;
static struct task_struct *producer_task;

static int lesson08_producer(void *unused)
{
	unsigned int target;
	unsigned int delay;
	unsigned int i;
	unsigned long flags;

	mutex_lock(&state.config_lock);
	target = state.target;
	delay = state.delay;
	mutex_unlock(&state.config_lock);

	for (i = 0; i < target && !kthread_should_stop(); i++) {
		spin_lock_irqsave(&state.sample_lock, flags);
		state.last_sample = i + 1;
		atomic_inc(&state.produced);
		spin_unlock_irqrestore(&state.sample_lock, flags);

		wake_up_interruptible(&state.progress_wq);

		if (delay)
			msleep_interruptible(delay);
	}

	complete(&state.producer_done);
	return 0;
}

static int __init lesson08_sync_init(void)
{
	long waited;
	unsigned long flags;
	u32 last_sample;
	int ret = 0;

	if (target_samples > LESSON08_MAX_SAMPLES ||
	    delay_ms > LESSON08_MAX_DELAY_MS)
		return -EINVAL;

	mutex_init(&state.config_lock);
	spin_lock_init(&state.sample_lock);
	init_waitqueue_head(&state.progress_wq);
	init_completion(&state.producer_done);
	atomic_set(&state.produced, 0);

	mutex_lock(&state.config_lock);
	state.target = target_samples;
	state.delay = delay_ms;
	mutex_unlock(&state.config_lock);

	producer_task = kthread_run(lesson08_producer, NULL,
				    "lesson08_producer");
	if (IS_ERR(producer_task)) {
		ret = PTR_ERR(producer_task);
		producer_task = NULL;
		return ret;
	}

	waited = wait_event_interruptible_timeout(
		state.progress_wq,
		atomic_read(&state.produced) >= target_samples,
		msecs_to_jiffies(LESSON08_TIMEOUT_MS));
	if (waited < 0) {
		ret = (int)waited;
		goto stop_producer;
	}
	if (!waited && target_samples) {
		ret = -ETIMEDOUT;
		goto stop_producer;
	}

	if (!wait_for_completion_timeout(&state.producer_done,
					msecs_to_jiffies(LESSON08_TIMEOUT_MS))) {
		ret = -ETIMEDOUT;
		goto stop_producer;
	}

	spin_lock_irqsave(&state.sample_lock, flags);
	last_sample = state.last_sample;
	spin_unlock_irqrestore(&state.sample_lock, flags);

	pr_info("lesson08_sync: produced=%d last_sample=%u target=%u\n",
		atomic_read(&state.produced), last_sample, target_samples);

stop_producer:
	/* Required on failed module_init(): module_exit() will not run. */
	if (producer_task) {
		kthread_stop(producer_task);
		producer_task = NULL;
	}

	if (ret)
		pr_err("lesson08_sync: initialization failed: %d\n", ret);
	return ret;
}

static void __exit lesson08_sync_exit(void)
{
	if (producer_task) {
		kthread_stop(producer_task);
		producer_task = NULL;
	}
	pr_info("lesson08_sync: unloaded\n");
}

module_init(lesson08_sync_init);
module_exit(lesson08_sync_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Linux Kernel Programming Masterclass");
MODULE_DESCRIPTION("Lesson 08 execution-context and synchronization lab");
