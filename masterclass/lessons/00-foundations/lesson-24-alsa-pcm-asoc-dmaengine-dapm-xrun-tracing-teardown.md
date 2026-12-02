# Lesson 24 — ALSA PCM and ASoC Audio Pipeline: PCM Lifecycle, DAI Links, DMAengine PCM, DAPM, Clocking, XRUNs, Tracing and Teardown

**Track:** Linux audio, media and SoC driver engineering  
**Estimated study time:** 90–120 minutes  
**Source baseline:** Linux **v7.4-rc5**  
**Prerequisites:** Lessons 14–15 (DMA API/DMAengine), 16–18 (platform drivers, IRQs and power), 20 (USB audio transfer lifetime), 21–23 (I2C/SPI/I3C peripheral buses)

> This lesson is about the Linux audio subsystem and its driver contracts. A successful PCM open or a successful DMA submission does not prove that the codec is powered, the DAI clocks are correct, the DSP route exists, or samples reach the physical pins.

## 1. Learning objectives

By the end of this lesson, you should be able to:

1. Distinguish ALSA core, PCM, ASoC card, CPU DAI, codec DAI, component, platform/PCM DMA and machine-driver responsibilities.
2. Trace a userspace PCM stream from open and hw_params through prepare, trigger, DMA cyclic submission, period completion, pointer reporting, XRUN and close.
3. Explain the ALSA PCM state machine and the difference between frames, samples, channels, periods, buffer size, appl_ptr and hw_ptr.
4. Calculate frame bytes, sample data rate, BCLK and period/buffer latency without confusing significant sample bits with the physical storage container or TDM slot width.
5. Explain how ASoC DAI links connect CPU and codec DAIs, and how a machine driver describes board-level clocking and routing.
6. Read the generic DMAengine PCM implementation, including slave configuration, cyclic descriptors, callbacks, residue-based pointers and synchronous stop.
7. Explain DAPM widgets, routes, stream events and why an apparently configured PCM can still be silent when a power path is not connected.
8. Distinguish a direct PCM-to-DAI path from DPCM front-end/back-end routing through a DSP.
9. Diagnose playback underrun, capture overrun, wrong channel mapping, clock mismatch, DMA residue errors, stale DSP resources and teardown races.
10. Build a reproducible validation plan using ALSA utilities, procfs/debugfs, tracepoints, dynamic debug, KUnit, sanitizers and hardware loopback.

## 2. Why ALSA and ASoC are separate layers

ALSA provides the common Linux sound-card, control, PCM, timer and userspace interfaces. ASoC builds on ALSA for embedded systems where the audio path is distributed across SoC CPU interfaces, external codecs, amplifiers, DSPs, clocks, regulators and board wiring.

The separation exists because these pieces have different ownership and reuse boundaries:

- The **CPU DAI** represents an SoC digital audio interface such as I2S, TDM, PDM or a platform-specific audio port.
- The **codec DAI** represents the codec's digital audio interface and its supported formats, rates, channel counts and clocking.
- The **codec component** exposes codec controls, registers, widgets, routes and power events.
- The **PCM/platform component** moves audio samples between system memory and a peripheral FIFO, commonly through DMAengine.
- The **machine/card driver** describes how the particular board connects CPU DAIs, codecs, amplifiers, jacks, clocks and regulators.
- The **DSP component** may provide front-end PCMs, back-end DAIs, topology, firmware IPC and dynamic routing.

This modularity allows a CPU DAI driver to be reused with several codecs and a codec driver to be reused across multiple SoCs. The machine description supplies the board-specific facts.

Useful documentation:
- [ASoC overview — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/sound/soc/overview.rst)
- [ASoC DAPM — v7.4-rc5](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/sound/soc/dapm.rst)
- [ASoC machine driver documentation — v7.4-rc5](https://github.com/torvalds/linux/tree/v7.4-rc5/Documentation/sound/soc)
- [ALSA driver API — current documentation](https://docs.kernel.org/sound/kernel-api/alsa-driver-api.html)

## 3. Architecture and data flow

### 3.1 Playback path

~~~text
Userspace application (aplay / PipeWire / PulseAudio / custom ALSA client)
             |
             | write(), mmap + appl_ptr, poll(), ioctls
             v
        ALSA PCM core
             |
             | hw_params / prepare / trigger / pointer / period elapsed
             v
        ASoC PCM runtime
             |
       +-----+-------------------------------+
       |                                     |
       v                                     v
 CPU DAI ops                           PCM/platform component
 set_fmt / sysclk / tdm_slot           DMAengine PCM
       |                                     |
       v                                     v
 I2S/TDM controller FIFO <--- DMA cyclic descriptors
       |
       | BCLK / LRCLK / SDOUT
       v
 Codec DAI -> DAC -> mixer/PGA -> analog output
       ^
       |
 DAPM graph controls codec/board power widgets and routes
~~~

Capture follows the reverse data direction: analog input, ADC, codec DAI, CPU DAI receive FIFO, DMA to the PCM ring and userspace consumption.

### 3.2 What each layer owns

| Layer | Main responsibility | Typical source/API |
|---|---|---|
| ALSA PCM core | State, constraints, buffer accounting, userspace ABI, poll/wakeup | sound/core/pcm_native.c, pcm_lib.c |
| ASoC core | Card, runtime, DAI links, component sequencing | sound/soc/soc-core.c, soc-pcm.c |
| CPU DAI | Serial interface format, slots, clocks, FIFO-side programming | snd_soc_dai_ops |
| Codec DAI/component | Codec interface, controls, routes and power events | codec driver + snd_soc_component_driver |
| Machine/card | Board topology, CPU/codec pairing, clocks and jack wiring | snd_soc_card, snd_soc_dai_link |
| PCM DMA component | Buffer, cyclic DMA, period callback and pointer | sound/core/pcm_dmaengine.c; sound/soc/soc-generic-dmaengine-pcm.c |
| DMA provider | Hardware descriptor ring, IRQ, residue and termination | DMAengine provider driver |
| DSP/firmware | Processing graph, firmware IPC, routing and DSP-owned resources | SOF/vendor DSP subsystem |

Do not collapse these layers into one driver merely because one silicon block contains both a serial port and a DMA engine. Follow the actual device and subsystem ownership model.

## 4. ALSA PCM concepts and units

### 4.1 Sample, channel, frame and period

- A **sample** is one channel's value at one sampling instant.
- A **frame** contains one sample for every active channel at the same sampling instant.
- A **period** is a contiguous group of frames after which the PCM core is notified.
- The **buffer** is a ring containing one or more periods.
- **appl_ptr** is the application-side position; **hw_ptr** is the hardware-side position. ALSA uses a large boundary for pointer accounting so wraparound can be distinguished from a small backward movement.

Never use the words sample, frame and byte interchangeably.

### 4.1.1 PCM state machine

The ALSA core exposes states through snd_pcm_state_t. A simplified lifecycle is:

| State | Meaning |
|---|---|
| OPEN | Substream opened; hardware parameters are not yet committed |
| SETUP | hw_params has configured the runtime |
| PREPARED | prepare completed and the stream can be triggered |
| RUNNING | the stream is active |
| PAUSED | the stream is paused when the driver supports pause |
| DRAINING | playback is completing queued frames |
| XRUN | playback underrun or capture overrun occurred |
| SUSPENDED | stream is suspended |
| DISCONNECTED | the underlying device/card is no longer available |

The exact legal transitions depend on the command and current state. hw_free releases the configured hardware resources and returns the runtime to an unconfigured state. The userspace lab uses a deliberately smaller SETUP/PREPARED/RUNNING/PAUSED/XRUN/STOPPED model; its STOPPED label is not an ALSA enum state.

### 4.2 Format storage and physical width

For interleaved PCM:

- frame_bytes = channels × physical_sample_width_bytes
- byte_rate = sample_rate × frame_bytes
- period_bytes = period_frames × frame_bytes
- buffer_bytes = buffer_frames × frame_bytes
- period_time = period_frames / sample_rate
- buffer_time = buffer_frames / sample_rate

Examples for 48 kHz stereo:

| Format/layout | Physical storage per channel | Frame bytes | Data rate |
|---|---:|---:|---:|
| S16_LE | 2 bytes | 4 | 192,000 B/s |
| S24_LE in a 32-bit container | 4 bytes | 8 | 384,000 B/s |
| S24_3LE packed | 3 bytes | 6 | 288,000 B/s |
| S32_LE | 4 bytes | 8 | 384,000 B/s |

The number of significant bits is not necessarily the storage width. S24_LE normally occupies a 32-bit physical container; S24_3LE is packed into three bytes. This affects DMA bus width, alignment, FIFO packing and buffer arithmetic.

### 4.3 Period and buffer latency example

Assume:
- rate = 48,000 frames/s
- channels = 2
- format = S32_LE
- period = 256 frames
- buffer = 1,024 frames

Then:
- frame bytes = 2 × 4 = 8
- period bytes = 256 × 8 = 2,048 bytes
- buffer bytes = 1,024 × 8 = 8,192 bytes
- period time = 256 / 48,000 = 5.333 ms
- buffer time = 1,024 / 48,000 = 21.333 ms
- stream data rate = 48,000 × 8 = 384,000 bytes/s

A period interrupt every 5.333 ms is the arithmetic expectation for this geometry. It is not a measured IRQ latency or proof that the controller generates precisely that cadence.

### 4.4 BCLK is derived from slots, not blindly from channels

For conventional synchronous I2S/TDM:

**BCLK = sample_rate × TDM_slots × slot_width_bits**

At 48 kHz:
- stereo, two 32-bit slots: 48,000 × 2 × 32 = 3.072 MHz
- eight 32-bit slots: 48,000 × 8 × 32 = 12.288 MHz
- stereo, two 24-bit slots: 48,000 × 2 × 24 = 2.304 MHz

A 24-bit sample carried in a 32-bit slot still consumes a 32-bit serial slot. The codec and CPU DAI must agree on slot count, slot width, masks, bit-clock/frame-clock polarity and master/slave ownership. MCLK is board/codec-specific; do not assume one universal MCLK multiple.

## 5. PCM lifecycle and call-path walkthrough

### 5.1 Open and hardware constraints

The PCM device is opened by an ALSA client. The driver's open callback can:
- request or associate a DMA channel;
- set the initial snd_pcm_hardware limits;
- install constraints for supported rates, formats, channels and period/buffer geometry;
- acquire a runtime-PM reference if hardware access is needed.

The constraints are a contract. Do not advertise combinations that the DAI, codec, DMA provider or board cannot actually support.

### 5.2 hw_params

The application negotiates access mode, format, channels, rate, period and buffer. The ALSA core refines the parameter space, then calls the PCM/ASoC hardware-parameter path.

For DMAengine PCM:
1. Convert ALSA hw_params into a DMA slave configuration.
2. Select DMA_MEM_TO_DEV for playback and DMA_DEV_TO_MEM for capture.
3. Set the FIFO DMA address, bus width and burst length from DAI DMA data.
4. Configure the DMA channel.
5. Allocate or validate the PCM DMA buffer and period geometry.
6. Configure CPU DAI and codec DAI for the agreed rate/format/slots.
7. If any stage fails, unwind only the resources successfully acquired by this substream.

The v7.4-rc5 generic helper provides:
- snd_hwparams_to_dma_slave_config()
- snd_dmaengine_pcm_set_config_from_dai_data()
- snd_dmaengine_pcm_prepare_slave_config()

The DAI DMA data describes the peripheral FIFO address, address width, maxburst, channel name, FIFO size and optional packing behavior. A FIFO register address is a DMA slave address; it is not a CPU virtual pointer.

### 5.3 Prepare

Prepare resets the stream-side state and programs hardware for a fresh run:
- clear stale FIFO/error status;
- reset or prime the DMA/descriptor state as required;
- program thresholds and watermarks;
- configure the DAI/codec state;
- establish the initial hardware pointer and period accounting.

A driver must not silently retain stale DMA descriptors or a previous stream's ASRC pair/context across repeated hw_params, hw_free and prepare operations.

### 5.4 Trigger START

The ALSA trigger path is latency-sensitive and commonly atomic. Avoid sleeping operations in a trigger callback.

The generic DMAengine PCM helper prepares a cyclic descriptor over the PCM buffer with the configured period size, attaches a callback, submits it and calls dma_async_issue_pending(). The controller begins transferring between memory and the peripheral FIFO.

For playback, memory is the source and the peripheral FIFO is the destination. For capture, the peripheral FIFO is the source and memory is the destination.

### 5.5 Period completion

The DMA callback advances its software period position and calls snd_pcm_period_elapsed(). The PCM core updates the runtime state, checks available frames and XRUN conditions, samples timestamps as configured, wakes blocked userspace and may invoke the driver's pointer callback.

If multiple periods elapsed before the callback, the driver still reports the elapsed progress correctly; do not manufacture multiple notifications for one callback unless the hardware/provider contract requires them.

### 5.6 Pointer and residue

The generic DMAengine pointer implementation asks dmaengine_tx_status() for the cookie's status and residue. When residue is meaningful, it calculates the transferred position from buffer size minus residue and converts bytes to frames.

Important caveats:
- DMA_RESIDUE_GRANULARITY_DESCRIPTOR may be too coarse for a precise running PCM pointer.
- Some providers report residue only at period or descriptor boundaries.
- The generic ASoC DMAengine component checks channel residue capability and can fall back to period counting.
- A stale cookie, incorrect buffer size or wrong residue unit can make the pointer jump, freeze or wrap incorrectly.

A pointer callback must report a position in frames within the PCM buffer range, or the defined XRUN indication. Do not return a byte count as a frame count.

### 5.7 STOP, sync_stop, hw_free and close

The trigger STOP path can request asynchronous DMA termination. That does not by itself prove all callbacks have stopped or that the DMA engine no longer references the buffer.

The synchronous stop phase must quiesce the DMA channel before the buffer, callback parameter or substream-private state is freed. Then:
- release the DMA channel if owned by this runtime;
- disable the DAI stream;
- release codec/DAI and DSP resources;
- drop runtime-PM references;
- clear pointers and ownership state;
- permit the next open to start from a clean state.

## 6. ASoC DAI links and machine-driver configuration

A typical card declares:
- a CPU DAI component;
- one or more codec DAI components;
- an optional platform/PCM component;
- link-level format and clocking policy;
- board-specific initialization and DAPM routes.

The simple-card driver is a useful source-reading example because it parses firmware descriptions and registers an ASoC card. It is not a universal replacement for a machine driver when the board needs custom clocks, GPIOs, jacks, DSP routing or sequencing.

Important APIs:
- devm_snd_soc_register_card()
- snd_soc_register_component()
- snd_soc_dai_set_fmt()
- snd_soc_dai_set_sysclk()
- snd_soc_dai_set_tdm_slot()
- snd_soc_dai_set_pll()
- snd_soc_component_set_sysclk() where the component API is appropriate

Do not call every clock API from every layer. Determine whether the CPU DAI, codec DAI, clock provider or machine driver owns the clock configuration.

### 6.1 DAI format and mastership

The DAI format encodes protocol (I2S, left-justified, DSP_A/DSP_B, etc.), clock inversion and bit/frame clock mastership. Both endpoints must agree. A valid sample rate with incorrect BCLK/LRCLK polarity or mastership can yield silence, noise or shifted channels.

### 6.2 DAPM

DAPM models power dependencies as a graph:
- widgets: supplies, clocks, AIFs, DACs, ADCs, mixers, PGAs, pins;
- routes: signal connectivity;
- stream events: PCM/DAI stream start/stop;
- controls: mixer switches and mux selections that change active paths.

A PCM can reach RUNNING while the desired analog route is disconnected or a required supply/clock widget remains off. DAPM is not just a mixer-volume API; it is a power-state engine driven by the active signal graph.

Inspect:
- widget definitions;
- route arrays;
- event callbacks;
- stream names that must match the DAI/codec stream names;
- board pin switches and endpoint routes.

## 7. DSP and DPCM integration

A DSP-backed SoC may expose front-end PCMs to userspace and route them dynamically to back-end DAIs. DPCM uses front-end/back-end links and DAPM routing so the same PCM can be sent to different hardware endpoints.

Example:
- FE PCM0 -> DSP processing graph -> BE I2S0 -> headset codec
- FE PCM1 -> DSP processing graph -> BE TDM1 -> amplifier
- FE PCM2 -> DSP processing graph -> BE PDM/DMIC capture

The DSP may own format conversion, resampling, mixing, beamforming or keyword detection. The Linux PCM ring and the DSP's internal buffers are distinct ownership domains. Firmware IPC configures routes/controls; DMA/shared-memory transports samples. Do not assume that an RPMsg or mailbox message itself carries the PCM sample stream.

Debug both sides:
- ALSA FE/BE runtime state;
- DAPM path;
- DMA descriptor and FIFO state;
- DSP firmware boot/IPC state;
- topology/control values;
- firmware logs and shared-memory ownership.

## 8. Concurrency, lifetime and error handling

### 8.1 Buffer access versus hw_params/hw_free

The ALSA core must prevent runtime parameters and channel/buffer metadata from changing while another thread accesses the PCM buffer. The v7.4-rc5 ALSA fixes include an explicit buffer-access gate around read/write paths to avoid a race where hw_params changes runtime channel information while another operation still uses the previous layout.

### 8.2 Linked PCM streams and lock ordering

Linked substreams can be prepared or controlled as a group. Acquiring one substream's buffer mutex and then another's in opposite order on another CPU can create an ABBA deadlock. Lock order must be consistent across the entire linked group.

### 8.3 DMA callback lifetime

The callback parameter commonly points to the PCM substream. Therefore:
- do not free the substream-private state while a callback can still run;
- asynchronous termination must be followed by the appropriate synchronization before freeing callback state or buffers;
- do not release a DMA channel twice;
- handle partial hw_params failures and repeated hw_params calls;
- do not assume a successful descriptor submission means the peripheral has started clocking.

### 8.4 DSP resource ownership

ASRC/EASRC pairs, DSP contexts and DMA channels are owned resources. A second hw_params call can replace configuration while the old resource remains allocated. A failed hw_params followed by hw_free must not release another stream's resource. Track explicit ownership and make cleanup idempotent.

### 8.5 Common failure modes

| Symptom | Likely area to inspect |
|---|---|
| PCM opens but no sound | DAPM route, codec mute, DAI stream name, clock/power, DSP route |
| Noise or shifted channels | DAI format, BCLK/LRCLK polarity, slot masks, slot width, bit delay |
| Immediate playback XRUN | Start threshold, appl_ptr, DMA not started, FIFO empty, wrong period/buffer geometry |
| Capture overrun | DMA not draining FIFO, IRQ/callback starvation, application scheduling, too-small buffer |
| Pointer jumps or freezes | DMA residue granularity, stale cookie, wrong residue interpretation, missing callback |
| Works at 16-bit but not 24/32-bit | Physical width, FIFO packing, DMA bus width, burst and alignment |
| Repeated hw_params crashes | ASRC pair/context leak, stale pointer, double release, partial-failure cleanup |
| Stop/unbind hangs | Asynchronous DMA not synchronized, callback waiting on a lock held by teardown |
| Audio fails after suspend | Clock/PLL/power-domain restore order, DMA context, DSP firmware/IPC restart |
| One channel is silent | TDM slot mask, channel map, codec routing, DSP topology |

## 9. Practical debugging workflow

Start with discovery and negotiated parameters:

~~~sh
cat /proc/asound/cards
cat /proc/asound/pcm
aplay -l
arecord -l
amixer -c 0 contents
aplay -D hw:0,0 -f S32_LE -r 48000 -c 2 -v test.wav
arecord -D hw:0,0 -f S32_LE -r 48000 -c 2 -d 5 capture.wav
~~~

Use the actual card/device identifiers and formats reported by the target. Do not assume card 0 or S32_LE is supported.

Inspect a running PCM:

~~~sh
cat /proc/asound/card0/pcm0p/sub0/status
cat /proc/asound/card0/pcm0p/sub0/hw_params
cat /proc/asound/card0/pcm0p/sub0/sw_params
~~~

If available on the target, inspect ASoC/DAPM debugfs state:

~~~sh
find /sys/kernel/debug/asoc -maxdepth 3 -type f
~~~

Check tracing support rather than assuming event names:

~~~sh
grep -E '^(snd|asoc|dma|irq):' /sys/kernel/tracing/available_events
~~~

A function-graph trace can follow PCM trigger, DMA submission and callback paths. Use a short, filtered trace because high-rate period callbacks can generate large logs. Dynamic debug can be enabled for the relevant sound/DMA source files if those call sites use dynamic-debug macros.

For a real board, capture BCLK, LRCLK, SDATA and MCLK with a scope or logic analyzer. A userspace XRUN message alone cannot distinguish a bad clock from a DMA starvation or DSP route failure.

## 10. Source walkthrough — pinned to Linux v7.4-rc5

Read these exact source files in order:

1. [PCM ioctl/state handling: sound/core/pcm_native.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/core/pcm_native.c)
2. [PCM buffer and period handling: sound/core/pcm_lib.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/core/pcm_lib.c)
3. [PCM callback contract: include/sound/pcm.h](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/pcm.h)
4. [DMAengine PCM helpers: sound/core/pcm_dmaengine.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/core/pcm_dmaengine.c)
5. [ASoC PCM/DAI orchestration: sound/soc/soc-pcm.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/soc-pcm.c)
6. [ASoC core/card/component registration: sound/soc/soc-core.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/soc-core.c)
7. [DAPM graph and power events: sound/soc/soc-dapm.c](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/soc-dapm.c)
8. [Generic ASoC DMAengine PCM component](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/soc-generic-dmaengine-pcm.c)
9. [Simple-card machine driver](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/soc/generic/simple-card.c)
10. [ASoC public structures and APIs](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/soc.h)

### Key implementation observations

- The PCM core owns userspace state and pointer accounting; the controller driver owns hardware-specific FIFO and DMA behavior.
- The DMAengine PCM callback advances its period position and calls snd_pcm_period_elapsed().
- The generic pointer path uses dmaengine_tx_status() and residue when the provider reports useful progress.
- The ASoC generic DMAengine component checks residue granularity and can fall back to period counting.
- DAPM computes power from the active signal graph and controls; it is separate from DMA buffer movement.
- The simple-card driver parses firmware descriptions and registers a card; complex boards may require a dedicated machine driver.

## 11. Source archaeology: why recent fixes matter

These are **merged mainline baseline changes already present in the v7.4-rc5 source baseline**, not new merges from this lesson run.

### A. PCM linked-substream ABBA deadlock

[Commit bedefcbb8a08](https://github.com/torvalds/linux/commit/bedefcbb8a0827e2758d6fc4a0601756eba7c248)

The previous sequence could lock substream A and then B on one CPU while another CPU locked B and then A. The fix takes the buffer mutex for each member in a consistent group traversal. Engineering interpretation: group operations need a documented lock hierarchy, not just individually correct mutex use.

### B. PCM buffer access versus hw_params/hw_free

[Commit 943f1b0dff8a](https://github.com/torvalds/linux/commit/943f1b0dff8afb8e88dae7cd011e3f0fa765675a)

Read/write and related ioctls now take the buffer-access gate so runtime channel/buffer metadata cannot be changed concurrently underneath the access. The commit message describes a possible out-of-bounds access when runtime channel information changes while an operation uses the old allocation layout.

### C. FSL ASRC/EASRC memory and ownership fixes

[Series merge/commit 1c22a4053995](https://github.com/torvalds/linux/commit/1c22a4053995fa8786540a934f2191fa517ac1e5)  
[Maintainer review thread](https://lore-kernel.gnuweeb.org/linux-sound/20261116093751.138455-1-stefan.ghetu%40nxp.com/T/)

The series addresses an output FIFO drain that could write beyond the buffer, stale ASRC pair/context entries after repeated hw_params, incorrect release after failed hw_params, leaked/double-released DMA channels and multiple compress tasks sharing a single resource set. The maintainer thread says the author validated on i.MX8MP and i.MX8QM; this is submitter-reported hardware validation, not a result of this lesson's lab.

### D. SOF mixer enum bounds

[Commit 3092b9e481fe](https://github.com/torvalds/linux/commit/3092b9e481fedc413bf7acda9edc04b0bd8cb28a)  
[Review thread](https://lkml.iu.edu/hypermail/linux/kernel/2611.2/08773.html)

The SOF control path now rejects enum indexes beyond the last item before forwarding the value to DSP IPC. This is an important boundary rule: userspace control values must be validated before becoming firmware commands.

### E. USB-audio playback URB list race

[Commit 5a6fcabe156e](https://github.com/torvalds/linux/commit/5a6fcabe156e91c6ef2435a74f2d16e6dd39f7c7)

A second endpoint-state check prevents an URB from being added to the ready list after the endpoint has stopped. The commit explicitly describes the longer-term need for more consistent endpoint-state transitions. This connects the Lesson 20 USB-audio path to the PCM lifecycle studied here.

## 12. Exercises

### Beginner

1. Calculate frame bytes, period bytes, buffer bytes, data rate and BCLK for 48 kHz, six channels, S24_LE in 32-bit TDM slots, 48 frames per period and 480 frames per buffer.
2. Draw the playback path from ALSA write() to the codec DAC. Label every layer and ownership boundary.
3. Explain why 24 significant bits can still require a 32-bit DMA container.
4. Explain the difference between a period interrupt and a full-buffer wrap.

### Intermediate

1. Trace snd_pcm_period_elapsed() and identify how the PCM core obtains the hardware pointer.
2. Inspect the generic DMAengine PCM trigger and pointer callbacks. Explain what changes when residue granularity is descriptor-level.
3. Write a Device Tree/simple-card description for a CPU DAI and codec DAI using the binding schema. Validate it with dt-schema when available.
4. Add a fault-injection case to the lab for a DMA prepare failure and prove that no channel/resource is released twice.

### Advanced / senior-staff

1. A 48 kHz stereo stream works in S16_LE but has noise in S24_LE. Build a source-and-scope debug plan covering physical width, TDM slot width, FIFO packing, DMA bus width, burst, BCLK and codec word length.
2. A DSP stream XRUNs only after runtime suspend. Design a trace plan correlating PCM state, DAPM, clock/regulator state, DMA residue, IRQ timestamps and firmware IPC.
3. Two linked PCM substreams deadlock during concurrent PREPARE and hw_free. Draw the lock graph, identify the lifetime gate and propose a lock-order proof.
4. Repeated hw_params followed by failed BE configuration leaks an ASRC context. Design idempotent ownership-aware cleanup and tests for every partial-failure point.
5. Design a multi-DAI audio architecture with a low-latency headset path, multi-channel TDM amplifier, DMIC capture and DSP front ends. Explain clock ownership, DMA channel allocation, DAPM power dependencies, interconnect bandwidth, runtime PM and firmware recovery.

## 13. Knowledge check

1. Does a successful DMA descriptor submission prove the codec is unmuted? **No.** Check DAPM, codec controls, clock/power and board routing.
2. Does ALSA period size mean bytes? **No.** ALSA hardware parameters express period size in frames; helper APIs convert to bytes using runtime geometry.
3. Is BCLK always sample_rate × channels × significant_bits? **No.** Use TDM slot count and slot width.
4. Can a DMA callback free its own PCM buffer? **No.** The PCM runtime and buffer must remain alive until DMA/callback activity is synchronized.
5. Is a period callback the same as a hardware IRQ? **Not necessarily.** It is a PCM notification; the provider may deliver completion through IRQ, tasklet or another mechanism.
6. Does a PCM RUNNING state guarantee an active analog route? **No.** Inspect DAPM and codec/board state.
7. Why validate SOF enum values before IPC? **To prevent invalid userspace indexes from becoming firmware control commands.**
8. Why must hw_free after failed hw_params be safe? **ALSA invokes cleanup after partial configuration failure; the driver must release only resources it owns.**

## 14. References

- [Linux v7.4-rc5 ALSA PCM core](https://github.com/torvalds/linux/tree/v7.4-rc5/sound/core)
- [Linux v7.4-rc5 ASoC subsystem](https://github.com/torvalds/linux/tree/v7.4-rc5/sound/soc)
- [ALSA driver API](https://docs.kernel.org/sound/kernel-api/alsa-driver-api.html)
- [ALSA PCM interface documentation](https://docs.kernel.org/sound/kernel-api/alsa-driver-api.html)
- [ASoC overview](https://docs.kernel.org/sound/soc/overview.html)
- [ASoC DAPM documentation](https://docs.kernel.org/sound/soc/dapm.html)
- [DMAengine API](https://docs.kernel.org/driver-api/dmaengine/client.html)
- [ALSA project utilities](https://www.alsa-project.org/wiki/ALSA_Utilities) 
- [Kernel sound mailing list](https://lore.kernel.org/linux-sound/)

## 15. Lab

Companion lab: [Lesson 24 PCM ring/period/XRUN model](lesson-24-alsa-pcm-lab/README.md).

Build with make clean all check and run the sanitizer target with make sanitize. The model validates arithmetic and selected state/accounting behavior only. See the committed validation log for the exact host, compiler, test count and unverified hardware/kernel items.
