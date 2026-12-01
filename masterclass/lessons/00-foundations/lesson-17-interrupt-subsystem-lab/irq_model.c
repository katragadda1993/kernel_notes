/* SPDX-License-Identifier: MIT
 * Deterministic userspace model for Lesson 17. This is not a kernel IRQ core.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

enum irq_result { IRQ_NONE = 0, IRQ_HANDLED = 1, IRQ_WAKE_THREAD = 2 };

struct irq_vector {
	bool device_masked;
	bool oneshot_line_masked;
	bool stopping;
	unsigned pending;
	unsigned handled;
	unsigned wakeups;
	unsigned inflight;
};

static enum irq_result top_half(struct irq_vector *v)
{
	if (!v->pending)
		return IRQ_NONE; /* Shared-line demultiplexing: not our interrupt. */

	v->device_masked = true;
	v->oneshot_line_masked = true;
	if (v->stopping)
		return IRQ_HANDLED;

	v->wakeups++;
	v->inflight++;
	return IRQ_WAKE_THREAD;
}

static enum irq_result thread_fn(struct irq_vector *v)
{
	unsigned batch;

	/* Drain all latched events accumulated while the source was masked. */
	batch = v->pending;
	v->pending = 0;
	v->handled += batch;

	if (!v->stopping)
		v->device_masked = false;
	v->oneshot_line_masked = false; /* IRQ core releases IRQF_ONESHOT mask. */
	if (v->inflight)
		v->inflight--;
	return IRQ_HANDLED;
}

static void raise_event(struct irq_vector *v, unsigned count)
{
	v->pending += count; /* Device status/FIFO latches events while masked. */
	if (!v->device_masked && !v->oneshot_line_masked)
		(void)top_half(v);
}

static int check(bool ok, const char *name)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	return ok ? 0 : 1;
}

int main(void)
{
	struct irq_vector v = {0};
	struct irq_vector vectors[4] = {{0}};
	int failures = 0;

	failures += check(top_half(&v) == IRQ_NONE,
			  "shared IRQ returns IRQ_NONE when status is absent");

	raise_event(&v, 1);
	failures += check(v.wakeups == 1 && v.device_masked && v.oneshot_line_masked,
			  "top half masks source and wakes threaded handler");
	raise_event(&v, 4);
	(void)thread_fn(&v);
	failures += check(v.handled == 5 && !v.device_masked && !v.oneshot_line_masked,
			  "thread drains events latched during oneshot masking");

	raise_event(&v, 1);
	v.stopping = true;
	v.device_masked = true; /* remove() masks the peripheral source first */
	(void)thread_fn(&v);
	failures += check(v.device_masked && v.inflight == 0,
			  "teardown does not re-enable source and drains in-flight thread");

	raise_event(&vectors[2], 3);
	failures += check(vectors[2].wakeups == 1 && vectors[0].wakeups == 0 &&
			  vectors[1].wakeups == 0 && vectors[3].wakeups == 0,
			  "four-vector MSI-X model keeps vector state independent");
	(void)thread_fn(&vectors[2]);
	failures += check(vectors[2].handled == 3, "selected MSI-X vector drains its own events");

	printf("SUMMARY: %d failure(s)\n", failures);
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
