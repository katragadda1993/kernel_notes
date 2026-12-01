# Lesson 17 — Interrupt Subsystem: IRQ Domains, irqchip, Threaded IRQs, MSI/MSI-X, Affinity and Safe Teardown

**Track:** device-driver engineering + register-level hardware programming + SoC integration  
**Duration:** 60 minutes  
**Pinned source baseline:** Linux **v7.4-rc5**  
**Previous lesson:** [Lesson 16 — Platform Driver Model, Device Tree/ACPI, MMIO and Probe Deferral](lesson-16-platform-driver-device-tree-acpi-mmio-probe-deferral.md)

## Learning objectives

By the end of this lesson, you should be able to:

1. Distinguish a hardware interrupt number (hwirq) from a Linux virtual IRQ (virq).
2. Explain how an IRQ domain translates firmware/controller interrupt specifiers into Linux IRQ descriptors.
3. Distinguish an interrupt-controller driver (irqchip) from a peripheral interrupt consumer.
4. Trace the generic IRQ dispatch path through a flow handler and registered action.
5. Choose between a short hard-IRQ primary handler and a threaded handler.
6. Use shared IRQs, IRQF_ONESHOT, MSI/MSI-X and vector affinity correctly.
7. Stop a device interrupt source and synchronize all in-flight handlers before freeing state.
8. Debug interrupt storms, missing interrupts, CPU imbalance and end-to-end latency on GPIO, audio, DMA and PCIe devices.

## 60-minute plan

| Time | Activity |
|---|---|
| 00–05 | Recap Lesson 16 and distinguish device IRQ resources from IRQ handling |
| 05–15 | hwirq/virq, irq_domain, irq_data, irq_chip and flow handlers |
| 15–27 | request_threaded_irq(), shared lines, hardirq/thread context and IRQF_ONESHOT |
| 27–37 | MSI/MSI-X allocation, vector mapping and affinity |
| 37–47 | Safe teardown, IRQ races and source archaeology |
| 47–55 | Build the threaded-IRQ consumer and run the userspace state model |
| 55–60 | Debugging checklist, exercises and knowledge check |

## 1. Why Linux has a generic interrupt subsystem

A SoC may have a GIC, an interrupt controller inside a GPIO block, a PCIe MSI controller, an IOMMU fault interrupt, a DSP mailbox interrupt and several cascaded controllers. Each controller has its own register layout, numbering, trigger semantics and acknowledgement rules.

A peripheral driver should not need to know how a GIC distributor or an MSI remapping unit is programmed. Linux separates three responsibilities:

- **irqchip:** knows how to mask, unmask, acknowledge, EOI, retrigger and configure a particular interrupt controller.
- **IRQ domain:** translates that controller's hardware interrupt namespace into Linux IRQ descriptors and, for hierarchical domains, connects parent and child interrupt-controller layers.
- **Consumer driver:** requests a Linux IRQ and services the device-specific cause.

This is the same separation introduced in Lesson 16 between firmware enumeration, platform-device registration, driver matching and probe. A device's Device Tree or ACPI interrupt resource describes the wiring; it is not itself the Linux IRQ handler.

Pinned reading: [Generic IRQ handling, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/genericirq.rst) and [IRQ domain documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/irq/irq-domain.rst).

## 2. hwirq, virq, irq_desc, irq_data and irq_domain

Do not assume the number printed in a peripheral manual is the Linux IRQ number.

- **hwirq:** number understood by a particular interrupt controller. For a GIC this is an interrupt ID; for a GPIO irqchip it may be a GPIO line; for an MSI domain it may identify an MSI vector or event.
- **virq:** Linux's virtual IRQ number used by generic IRQ APIs such as request_threaded_irq().
- **irq_desc:** generic descriptor for a Linux IRQ. It holds state, actions and the flow handler.
- **irq_data:** per-domain interrupt data, including the hardware IRQ and controller/domain association. Hierarchical domains can have parent irq_data layers.
- **irq_domain:** mapping and allocation object connecting a firmware/controller specifier to Linux IRQ state. An IRQ domain is not an IOMMU domain: the former maps interrupt identifiers, while the latter maps device DMA addresses.

A simplified translation path is:

~~~text
Device Tree / ACPI interrupt specifier
                  |
                  v
       firmware-node translation
                  |
                  v
        child irq_domain (GPIO/MSI)
                  |
             parent domain
                  |
                  v
        Linux IRQ descriptor (virq)
                  |
                  v
       request_threaded_irq(virq, ...)
~~~

The exact firmware translation function depends on the architecture, controller and firmware representation. Common generic entry points include irq_create_fwspec_mapping() and irq_domain_alloc_irqs(). Do not hard-code a global IRQ number from a board manual into a portable driver.

The v7.4-rc5 implementation is in [kernel/irq/irqdomain.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/irqdomain.c) and the public structures are in [include/linux/irqdomain.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/irqdomain.h). Depending on the domain type, irq_domain_ops supplies translation and allocation/free/activation callbacks. Controller drivers connect irq_chip operations to a flow handler; peripheral consumers do not create these mappings themselves.

### Hierarchical domains

A GPIO controller can be a child interrupt controller whose output is connected to a parent GIC input. A PCIe MSI domain can sit above an interrupt-remapping or platform MSI controller. Hierarchical domains preserve the parent relationship instead of flattening every controller's hardware details into one global number.

The IRQ-domain allocation path deliberately separates resource allocation from activation. In v7.4-rc5, __irq_domain_alloc_irqs() allocates IRQ descriptors and hardware resources; irq_domain_activate_irq() is a later stage that programs the hardware. That separation makes allocation failures easier to unwind before enabling a source.

### irq_chip: controller operations

A controller driver supplies operations through struct irq_chip. Depending on the controller and flow, these can include:

- irq_mask() / irq_unmask()
- irq_ack() or irq_eoi()
- irq_set_type()
- irq_set_affinity()
- irq_retrigger()
- irq_get_irqchip_state() / irq_set_irqchip_state()

These callbacks are controller-side operations. A normal GPIO, audio, DMA or PCIe endpoint driver should consume an IRQ rather than install an irq_chip or call internal irq-domain allocation functions.

Pinned sources: [include/linux/irq.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/irq.h), [include/linux/irqdomain.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/irqdomain.h), [drivers/irqchip/irq-gic-v3.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/irqchip/irq-gic-v3.c).

## 3. Generic IRQ dispatch and flow handlers

A simplified runtime path is:

~~~text
CPU exception / architecture interrupt entry
                  |
                  v
      irqchip identifies pending hwirq
                  |
                  v
    generic_handle_domain_irq(domain, hwirq)
                  |
                  v
          Linux irq_desc / virq
                  |
                  v
     flow handler selected for trigger
                  |
                  v
        registered irqaction handler
                  |
          +-------+-------+
          |               |
       IRQ_HANDLED    IRQ_WAKE_THREAD
                          |
                          v
                    IRQ thread_fn
~~~

The architecture and controller determine the exact entry function. The generic layer then applies the flow handler and invokes registered actions. See [kernel/irq/handle.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/handle.c), [kernel/irq/chip.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/chip.c) and [kernel/irq/irqdesc.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/irqdesc.c).

Common flow-handler families:

| Flow | Typical behavior | Common use |
|---|---|---|
| Level | Mask/ack around service and unmask when safe; a still-asserted level can retrigger | Level-sensitive SoC peripheral |
| Edge | Acknowledge edge and preserve/replay pending edges according to controller semantics | GPIO edge, MSI-like event |
| Fast-EOI | Run action and issue EOI through the controller | GIC-style interrupt flows |
| Per-CPU | Handle a CPU-local interrupt with per-CPU state | Per-CPU timer or local event |

The irqchip and flow-handler combination must match the electrical/controller semantics. A level interrupt that is not acknowledged or whose device source is not cleared can immediately reassert and create an interrupt storm. An edge interrupt can be lost if hardware does not latch events while masked and software masks it for too long.

Do not manually acknowledge a GIC interrupt from a peripheral driver. The irqchip owns controller acknowledgement/EOI; the consumer owns its device status and cause registers.

## 4. Consumer API: hard IRQ plus threaded handler

The primary handler runs in hard-IRQ context. It must be short and must not sleep. It normally:

1. Reads a documented device status register.
2. Returns IRQ_NONE if the shared line is not for this device.
3. Masks the peripheral's interrupt source if slower service is required.
4. Captures the minimum state needed by the thread.
5. Returns IRQ_WAKE_THREAD.

The thread function runs in task context. It can take a mutex, perform a sleepable bus transaction, drain a mailbox/FIFO, process status and re-enable the device source after it has safely cleared the cause.

Example:

~~~c
static irqreturn_t demo_irq_top(int irq, void *data)
{
        struct demo *d = data;
        u32 status = readl(d->base + REG_STATUS);

        if (!(status & IRQ_PENDING))
                return IRQ_NONE; /* Important for IRQF_SHARED. */

        writel(IRQ_SOURCE, d->base + REG_MASK_SET);
        return IRQ_WAKE_THREAD;
}

static irqreturn_t demo_irq_thread(int irq, void *data)
{
        struct demo *d = data;
        u32 status = readl(d->base + REG_STATUS);

        if (status & IRQ_PENDING)
                writel(status & IRQ_ACK_MASK, d->base + REG_ACK);

        if (!READ_ONCE(d->stopping))
                writel(IRQ_SOURCE, d->base + REG_MASK_CLEAR);

        return IRQ_HANDLED;
}
~~~

This is pseudocode: register offsets, acknowledgement masks and write-one-to-clear semantics must come from the actual hardware specification. Never copy a status value back to an ACK register without checking which bits are documented as writable/acknowledgeable.

### request_threaded_irq()

The core API is:

~~~c
request_threaded_irq(irq, handler, thread_fn, flags, name, dev_id);
devm_request_threaded_irq(dev, irq, handler, thread_fn,
                          flags, name, dev_id);
~~~

For a platform device, obtain the Linux IRQ with platform_get_irq(pdev, index). Propagate a negative error, including -EPROBE_DEFER, rather than converting it into a guessed IRQ.

Important flags:

- **IRQF_ONESHOT:** keep the Linux IRQ line masked while the threaded handler is running. This is particularly useful for level-triggered devices whose peripheral cause must be cleared in the thread.
- **IRQF_SHARED:** allow multiple actions on one line. Every action must use a non-NULL unique dev_id and return IRQ_NONE when the interrupt is not from its device.
- **IRQF_NO_THREAD:** opt out of forced threading only when the hardware/handler truly requires hard-IRQ context.
- **IRQF_TRIGGER_*:** specify trigger type only when the driver owns that policy. For firmware-described platform devices, the interrupt controller and firmware description normally establish the trigger type; do not override it casually.

The registration call path is request_threaded_irq() → __setup_irq() in [kernel/irq/manage.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/manage.c). In [kernel/irq/handle.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/handle.c), IRQ_WAKE_THREAD leads to __irq_wake_thread().

### Shared IRQ rules

A shared handler must identify its own source from device status. Returning IRQ_HANDLED unconditionally can hide an unclaimed interrupt and make diagnosis harder. The dev_id passed at registration is also used to identify the action during free_irq().

For a shared line, all participants must agree on compatible trigger/polarity and sharing flags. Do not use a shared IRQ as a substitute for a proper interrupt-controller or MSI design.

### PREEMPT_RT note

On PREEMPT_RT, many interrupt handlers are threaded and lock semantics differ from a non-RT kernel. A normal spinlock_t is not automatically a raw hard-IRQ lock on RT. Use raw_spinlock_t only for the small sections that truly must remain atomic, and follow the target kernel's locking rules. Do not assume that a function is always executed in hardirq context merely because it is named an IRQ handler.

Pinned APIs: [include/linux/interrupt.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/interrupt.h), [kernel/irq/manage.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/manage.c).

## 5. PCIe MSI and MSI-X

Legacy INTx uses a pin-based, often shared interrupt. MSI and MSI-X use device-generated memory-write messages that are translated by the platform's MSI/interrupt-domain infrastructure into Linux IRQs.

- **MSI:** vector count is constrained by the MSI capability's allocation rules and the vectors are associated with one message configuration.
- **MSI-X:** table entries are independently programmable and support more flexible per-vector routing/affinity. This is useful for multi-queue NICs, NVMe queues and PCIe accelerator/DMA engines.

A modern PCI driver typically:

~~~c
int nvec;

nvec = pci_alloc_irq_vectors_affinity(pdev, min_vecs, max_vecs,
        PCI_IRQ_MSIX | PCI_IRQ_MSI | PCI_IRQ_INTX | PCI_IRQ_AFFINITY,
        &affd);
if (nvec < 0)
        return nvec;

for (i = 0; i < nvec; i++) {
        int irq = pci_irq_vector(pdev, i);

        ret = request_threaded_irq(irq, queue_irq, queue_thread,
                                   IRQF_ONESHOT, name, queue[i]);
        if (ret)
                goto err_free_irqs;
}

/* On teardown: free each requested IRQ action before freeing vectors. */
~~~

The returned count can be smaller than max_vecs. Build queue-to-vector mappings using the count actually returned; do not assume one vector per queue. If the minimum cannot be met, the allocation fails. Use pci_irq_vector() to obtain the Linux IRQ for a device-relative vector index.

For manual allocation, free every registered IRQ action before calling pci_free_irq_vectors(). If devm_request_threaded_irq() is used, ensure the managed IRQ actions are released with devm_free_irq() before freeing the vectors, or use a managed PCI/MSI lifecycle whose release ordering is correct. Do not free the vector table while an irqaction can still reference its virq.

Affinity can be requested during vector allocation with pci_alloc_irq_vectors_affinity() and PCI_IRQ_AFFINITY. pci_irq_get_affinity() reports the mask associated with a vector when one was allocated with explicit affinity requirements. Avoid hard-coding CPU numbers: CPU hotplug, NUMA topology, queue count and irqbalance can change effective placement.

Pinned sources: [PCI MSI HOWTO, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/PCI/msi-howto.rst), [drivers/pci/msi/api.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/msi/api.c), [drivers/pci/msi/irqdomain.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/msi/irqdomain.c).

## 6. Affinity, latency and throughput

IRQ affinity is a performance policy, not just a counter-display setting.

- A high-throughput PCIe device may want queue N's MSI-X vector near the CPU that owns queue N.
- An audio controller may have one or a small number of period/completion IRQs; moving them to an overloaded CPU can increase wakeup jitter.
- A DMA engine and its memory may be NUMA-local to one CPU group; remote interrupt handling can add cache and interconnect traffic.
- IRQ affinity must be considered with CPU hotplug, scheduler placement, threaded IRQ priorities and irqbalance.

Useful read-only interfaces include:

~~~sh
cat /proc/interrupts
cat /proc/softirqs
cat /proc/irq/IRQ/smp_affinity_list
cat /proc/irq/IRQ/effective_affinity_list
~~~

Replace IRQ with the Linux IRQ number discovered from /proc/interrupts. Do not write affinity masks on a production system without understanding the platform and the effect on all users of that vector.

### Measuring a GPIO-to-userspace path

A 5 ms button-to-application delay is not automatically 5 ms of interrupt latency. The measured path can include:

1. Electrical input filtering/debounce and controller synchronization.
2. Interrupt-controller delivery and hardirq entry.
3. Primary handler and threaded-handler scheduling delay.
4. Input subsystem event publication.
5. Wakeup and scheduling of the userspace process.
6. Application work and any output GPIO or display update.

Capture irq_handler_entry/exit and sched_wakeup/sched_switch timestamps. If hardirq entry is prompt but the IRQ thread or application runs late, investigate scheduler contention and priorities rather than changing the interrupt controller.

Example trace command (requires trace-cmd and enabled tracepoints):

~~~sh
sudo trace-cmd record \
  -e irq:irq_handler_entry -e irq:irq_handler_exit \
  -e sched:sched_wakeup -e sched:sched_switch \
  -- ./gpio_button_test
trace-cmd report
~~~

For interrupt-disabled latency, inspect the irqsoff/preemptoff tracers where available. Correlate software trace timestamps with the scope/logic-analyzer event and the application output marker. A scope alone does not reveal which software stage consumed the time.

## 7. Safe teardown: the ordering contract

A frequent driver bug is freeing state while an IRQ thread, DMA callback, work item or firmware event can still access it.

A robust consumer teardown normally follows this sequence:

1. Publish a stopping state so new work knows shutdown has begun.
2. Stop the peripheral from generating new events: mask its interrupt source and stop DMA/doorbells as required by the hardware.
3. Flush posted MMIO writes with a documented readback when the bus/device requires it.
4. Acknowledge or quiesce pending device causes according to the hardware specification.
5. Call synchronize_irq() from sleepable context to wait for in-flight hardirq and threaded handlers. Do not hold a lock that the handler needs.
6. Stop/cancel any work or callbacks that the IRQ thread may have queued. Ensure no producer can queue new work after cancellation.
7. Unregister the subsystem interface and release the IRQ action/vector in the correct ownership order.
8. Only then free DMA buffers, descriptors and private state.

Important API distinctions:

- **disable_irq_nosync():** disables the Linux IRQ without waiting for already-running handlers. It can be used where waiting is impossible, but it is not a teardown barrier.
- **disable_irq():** disables and synchronizes. It can sleep when a threaded handler is involved. Calling it while holding a lock needed by the handler can deadlock.
- **synchronize_irq():** waits for in-flight handling but does not stop the device from asserting a new interrupt. Mask the device source first.
- **free_irq():** removes the action and waits for relevant handling to finish; use the same dev_id for a shared action. It must not be called from IRQ context.
- **devm_request_threaded_irq():** automates action release at devres teardown, but it does not automatically stop the peripheral or its DMA engine.

The core implementation is in [kernel/irq/manage.c](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/manage.c). In particular, disable_irq() calls synchronize_irq(); its documentation warns about deadlocking if the caller holds a resource needed by the handler.

### Audio/DMA example

A cyclic DMA period interrupt can race ALSA stream stop:

- The DMA engine may still own descriptors.
- A completion IRQ may be in flight.
- The callback may be about to call snd_pcm_period_elapsed().
- The PCM substream or runtime state may be freed after close.

Stop the hardware channel and prevent new completion events, terminate/synchronize the DMAengine channel using the provider/client contract, synchronize IRQ handling, cancel deferred work, then release PCM and DMA state. IRQ synchronization alone does not stop DMA writes.

## 8. Real-world source archaeology: GPIO IRQ teardown race

The merged GPIO fixes in [mainline merge 3852adbb0111](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a) are a useful interrupt-lifetime case study.

- [1f7d535465a5](https://github.com/torvalds/linux/commit/1f7d535465a5568187cbdfec3beb734bfb5e5015) removes shared GPIO proxies before freeing parent-controller IRQs. The proxy can hold an IRQ from the parent; freeing it in the wrong order races the proxy release path.
- [93552fdc4a40](https://github.com/torvalds/linux/commit/93552fdc4a400ed2742f57502c42439a4b7da293) moves character-device IRQ release earlier in chip removal and serializes release against teardown.
- [dceb3a75ee33](https://github.com/torvalds/linux/commit/dceb3a75ee3300d98ecc6d1bfd1b45ef14fb5a13) prevents a line-release path from freeing an IRQ a second time after chip removal.
- The series includes further fixes for event handling and resource lifetime; inspect the merge diff rather than treating one commit as the entire repair.

The commit messages describe reproducible double-free warnings and test-chip/gpio-sim reproductions. The engineering lesson is broader: an IRQ number can be unmapped and reused while a delayed release path still holds an old logical reference. Teardown must serialize users of the mapping and the action, not merely free the descriptor.

Another earlier merged irqchip fix, [65cac1217004](https://github.com/torvalds/linux/commit/65cac1217004da03c3d2418bd7a7fda038117809), fixed wired MSI descriptor cleanup and RISC-V IMSIC hardware retrigger reporting. This illustrates that MSI descriptor lifetime and controller retrigger semantics are separate correctness responsibilities.

## 9. Lab: build a threaded-IRQ consumer and exercise a state model

Lab directory: [lesson-17-interrupt-subsystem-lab](lesson-17-interrupt-subsystem-lab/README.md).

The lab contains:

- irq_consumer.c — an illustrative platform driver using platform_get_irq(), devm_request_threaded_irq(), IRQF_ONESHOT and synchronize_irq(). All register offsets/bits are fictional; this is a compile-only driver example.
- irq_model.c — deterministic userspace model of shared-line demultiplexing, oneshot masking, latched events, teardown and independent MSI-X vector state.
- irq-observe.sh — read-only snapshot of /proc/interrupts, /proc/softirqs and per-IRQ affinity files.
- Makefile — external-module build and userspace model checks.

Build and run:

~~~sh
make clean
make KDIR=/path/to/linux-headers modules
make KDIR=/path/to/linux-headers check
./irq-observe.sh
~~~

For the recorded validation, KDIR was /usr/src/linux-headers-6.12.107+deb13-amd64. The authoring host was Linux 6.18.64 x86-64 with GCC 14.2.0. The module was compiled with W=1, passed MODPOST/link, and its modinfo/readelf metadata was inspected. It was not loaded because the build headers do not match the running kernel. The userspace model passed six checks and six consecutive runs; the observer script passed sh -n and ran read-only.

Expected model output:

~~~text
PASS: shared IRQ returns IRQ_NONE when status is absent
PASS: top half masks source and wakes threaded handler
PASS: thread drains events latched during oneshot masking
PASS: teardown does not re-enable source and drains in-flight thread
PASS: four-vector MSI-X model keeps vector state independent
PASS: selected MSI-X vector drains its own events
SUMMARY: 0 failure(s)
~~~

The model is not the Linux generic IRQ core and does not exercise actual concurrency, an irqchip, irqdomain allocation, MSI writes, CPU affinity, real interrupt delivery or hardware. The module's fictitious register layout must never be used on a real board.

## 10. Debugging decision table

| Symptom | First checks | Likely classes of cause |
|---|---|---|
| Handler never runs | /proc/interrupts delta, firmware IRQ specifier, irqdomain mapping, controller mask, device mask, clocks/power | Wrong IRQ resource, domain not ready, source never asserted |
| IRQ count rises continuously | Device status/ACK, trigger type, polarity, level deassertion, mask/unmask ordering | Unacknowledged level source, wrong edge/level configuration, storm |
| Shared handler reports every IRQ handled | Read device-specific status and return IRQ_NONE when not owned | Shared-line demultiplexing bug |
| Hardirq is fast but app is slow | IRQ thread scheduling, sched_wakeup/sched_switch, CPU affinity, lock contention | Thread/application scheduling latency |
| MSI-X vectors all land on one CPU | pci_irq_get_affinity(), effective_affinity_list, irqbalance and vector allocation flags | Affinity not requested, topology/queue mapping mismatch |
| Crash during unbind | Device-source mask, DMA stop, synchronize_irq(), work cancellation, dev_id/action lifetime, vector free order | In-flight handler or double-free/use-after-free |
| Audio XRUN after resume | IRQ counts, clock state, controller status, DMA residue, PM reference ordering | Lost wakeup, stale status, IRQ/clock race, DMA not restarted |

## 11. Exercises

### Beginner
1. Explain why a GIC interrupt ID cannot be passed directly to request_threaded_irq() without Linux mapping.
2. Write a primary handler that safely returns IRQ_NONE for a shared interrupt.
3. Explain the difference between device-source masking and IRQF_ONESHOT.

### Intermediate
4. Trace the v7.4-rc5 path from request_threaded_irq() through __setup_irq() and from IRQ_WAKE_THREAD through __irq_wake_thread().
5. Design a 4-vector MSI-X mapping for four DMA queues. Explain how the driver handles allocation returning fewer than four vectors.
6. Use /proc/interrupts and tracepoints to separate handler duration from userspace wakeup latency.

### Advanced / Staff
7. A GPIO controller is removed while a userspace edge-event request is closing. Draw the reference/IRQ ownership timeline and identify where free_irq() could be called twice.
8. Design teardown for an audio controller with a threaded status IRQ, cyclic DMA, firmware IPC callbacks and runtime PM. Identify every producer and the synchronization barrier for it.
9. A PCIe function enters error recovery while MSI-X vectors are active. Explain which operations must be stopped, what must be restored after reset and how queue/vector ownership is re-established.
10. Propose a test matrix for IRQ storm, missing edge, shared line, CPU hotplug, suspend/resume and repeated bind/unbind.

## 12. Knowledge check

**Q1. Is hwirq always equal to virq?**  
No. An IRQ domain maps controller-specific hardware numbers into Linux virtual IRQ descriptors. The numbers can differ and can vary by controller/domain.

**Q2. Can a hard-IRQ primary handler take a mutex or perform a blocking I2C transaction?**  
No. It must remain atomic and short. Return IRQ_WAKE_THREAD and perform sleepable service in thread_fn, or defer to an appropriate workqueue.

**Q3. Does synchronize_irq() prevent the device from raising another interrupt?**  
No. It waits for in-flight handling. Mask/quiesce the device source first, then synchronize.

**Q4. Why must IRQ actions be released before pci_free_irq_vectors()?**  
The action is registered against the Linux IRQ obtained from the vector. Freeing the vector mapping first can leave an action referring to a descriptor that is being removed or reused.

**Q5. Does a 5 ms button-to-application measurement prove the hard IRQ took 5 ms?**  
No. It may include electrical debounce, interrupt delivery, threaded-handler scheduling, input event processing and userspace scheduling. Trace each boundary.

## 13. Upstream checkpoint — 2026-12-01 22:16 IST

The [official kernel.org index](https://www.kernel.org/) lists mainline **7.4-rc5**, stable **7.3.7**, LTS **6.18.66**, **6.12.120**, **6.6.163**, **6.1.193**, and **5.15.227 / 5.10.276 marked EOL**. The latest listed linux-next snapshot is **next-20261201**. The linux-next browse endpoint returned HTTP 403 in this research pass, so the snapshot's contents were not independently inspected.

The previous checkpoint's Linus mainline head was [19cc08c1a6a6](https://github.com/torvalds/linux/commit/19cc08c1a6a650f8e54c0461ff198be6448f425d). The current torvalds/linux master branch still points to that commit (2026-11-30 21:12:04 UTC); no newer mainline merge was visible after the previous checkpoint.

### 3–8 item briefing

1. **Mainline status:** no new merge since the previous checkpoint; current branch head remains 19cc08c1a6a6. Do not describe later proposals as merged.
2. **IRQ/GPIO fixes already merged into v7.4-rc5:** GPIO merge [3852adbb0111](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a), dated 2026-11-27 18:47 UTC, includes IRQ action/proxy teardown ordering, double-free and resource-lifetime fixes.
3. **IRQ-domain/MSI fixes already merged earlier:** [65cac1217004](https://github.com/torvalds/linux/commit/65cac1217004da03c3d2418bd7a7fda038117809), dated 2026-11-01, fixes a wired MSI descriptor leak and RISC-V IMSIC retrigger reporting.
4. **Proposed/review:** the [ACPI ARM64 static-table IRQ-domain deferral RFC v2](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html), posted 2026-11-30, proposes making IRQ mapping retryable when a GICv5 IWB domain is created after static ACPI devices. It is not merged functionality.
5. **linux-next:** kernel.org lists next-20261201. Direct browse was blocked (HTTP 403); no claim is made about its uninspected contents.
6. **AI-assisted engineering signal, proposed/review:** the [UVC quirk sorting v3 series](https://lore-kernel.gnuweeb.org/linux-media/20261201-uvc-sorted-v3-0-a68b2f3afb08%40chromium.org/) posted 2026-12-01 says an LLM helped derive a regular expression for a device-quirk group. This is one reviewed patch-series example, not enough evidence to claim a broad trend.

### Evidence-backed engineering observations

- **IRQ teardown is an ownership problem, not just an API call.** The GPIO series contains multiple fixes for action release, proxy removal, notifier ordering and double-free races. The mapping, action, open request and parent chip have different lifetimes.
- **The device must stop producing events before the software action is released.** synchronize_irq() drains handlers but does not mask a peripheral source. This distinction is critical for GPIO, DMA completion, SoundWire status and DSP doorbells.
- **MSI descriptor lifetime is separate from controller retrigger semantics.** The November 1 irqchip merge fixed both an MSI descriptor cleanup issue and RISC-V IMSIC retrigger reporting; both controller resource management and delivery semantics need independent tests.
- **Latency crosses IRQ and scheduler boundaries.** A fast primary handler does not guarantee a prompt threaded handler or userspace consumer. Measure irq_handler_entry/exit and sched_wakeup/sched_switch separately.

### Validation/provenance limits

- kernel.org release state and linux-next tag were read from the official index.
- Linus mainline branch head was checked through the torvalds/linux GitHub mirror; it still points to 19cc08c1a6a6.
- The linux-next browse endpoint returned HTTP 403. Direct git.kernel.org object access and the current tip/irq branch were unavailable.
- GPIO commit messages and diffs were inspected; the ACPI IRQ RFC remains proposed/review.
- Lab module built with W=1 against 6.12.107 headers on a 6.18.64 host and was not loaded. The userspace model passed six checks and six repeated runs. No actual IRQ, irqdomain, MSI-X, CPU-affinity, PREEMPT_RT, arm64 or hardware test was performed.

## References

- [Generic IRQ handling, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/genericirq.rst)
- [IRQ domain documentation, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/core-api/irq/irq-domain.rst)
- [PCI MSI HOWTO, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/PCI/msi-howto.rst)
- [include/linux/interrupt.h, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/interrupt.h)
- [kernel/irq/manage.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/manage.c)
- [kernel/irq/handle.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/handle.c)
- [kernel/irq/irqdomain.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/kernel/irq/irqdomain.c)
- [drivers/pci/msi/api.c, v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/pci/msi/api.c)
- [GPIO IRQ teardown fixes merge](https://github.com/torvalds/linux/commit/3852adbb01116275eadf41c67af5ef68abe9755a)
- [ACPI IRQ-domain deferral RFC v2](https://lkml.iu.edu/hypermail/linux/kernel/2611.3/16244.html)

## Next lesson

**Lesson 18 — Clocks, Resets, Regulators, Runtime PM, System Sleep and Device Power Sequencing.** This follows interrupt delivery and teardown into the resource/power dependencies that determine whether a device can safely generate interrupts, run DMA and recover across suspend/resume.
