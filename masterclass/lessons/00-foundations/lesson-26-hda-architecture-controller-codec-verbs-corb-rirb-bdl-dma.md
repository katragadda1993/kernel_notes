# Lesson 26 — Intel HD Audio (HDA): Controller, Codec Verbs, CORB/RIRB, BDL, DMA and Power

**Source baseline:** Linux v7.4-rc5, pinned links throughout. **Level:** intermediate to advanced. **Duration:** 90–120 minutes. **Path:** audio/SoC engineering, DMA, IRQ, PM and driver lifecycle.

## Learning objectives

- Separate the HDA link, controller, codec command path, PCM sample path and board topology.
- Explain codec discovery, codec address (CAD), node ID (NID), verbs, CORB submission and RIRB completion.
- Explain stream descriptors, stream tags, SDnFMT, Buffer Descriptor Lists (BDLs) and position reporting.
- Trace ALSA PCM setup through DMA to the HDA link and codec converter.
- Debug no-codec, no-response, silence, noise, XRUN, unsolicited-response and resume failures.
- Design DMA, IRQ, runtime-PM and teardown ownership correctly.

## 1. Motivation and documented architecture

Intel High Definition Audio replaced the older AC'97 host/codec programming model with a more capable digital audio link and controller/codec architecture. The HDA specification defines a host controller, one or more codecs, codec functions/nodes, verb-based control, stream descriptors and DMA buffer descriptor lists.

The controller owns link transport, command/response rings and stream DMA engines. A codec exposes a graph of widgets/nodes (pins, converters, mixers, selectors, amplifiers and power widgets). The board's pin configuration and codec topology determine whether an analog route exists.

**Engineering interpretation:** an ALSA PCM state of RUNNING does not prove sound. The stream descriptor, DMA engine, link stream tag, codec converter, widget power, pin control, amplifier and external supply must all agree.

## 2. Distinct control and sample paths

    Playback application / ALSA PCM
             |
             v
    ALSA PCM + HDA codec integration
             |
       +-----+----------------------------+
       |                                  |
       v                                  v
    CONTROL PATH                      SAMPLE PATH
    codec verb                        system RAM
       |                                  |
       v                                  v
    CORB DMA ring                     BDL entries
       |                                  |
       v                                  v
    HDA link                         HDA stream DMA
       |                                  |
       v                                  v
    codec response                   HDA link stream/tag
       |                                  |
       v                                  v
    RIRB DMA ring                    codec converter
                                          |
                                          v
                                     pin / amplifier

CORB/RIRB carry codec commands and responses; they are not PCM buffers. BDL describes PCM DMA segments; it is not the command ring. A stream tag associates a controller stream with a codec converter. Codec verbs configure nodes, power and routing; they do not transport samples.

## 3. Controller and codec discovery

The HDA controller is commonly a PCI function on PC systems. PCI probe enables the function, requests/maps BAR resources, configures DMA, initializes the HDA bus, allocates CORB/RIRB memory, initializes stream descriptors, requests interrupts and starts codec discovery. SoC HDA-like controllers may instead be platform devices; do not assume every controller is PCI.

A codec address (CAD) identifies a codec on the link. Codec node IDs (NIDs) identify nodes within that codec. Linux reads vendor/device/revision information and matches codec drivers by IDs and quirks. CAD, NID, stream tag, ALSA substream number and PCI BDF are different namespaces.

Pinned source:
- [HDA public definitions](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/hdaudio.h)
- [HDA bus and codec core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_bus.c)
- [HDA controller core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_controller.c)
- [HDA stream core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_stream.c)
- [PCI HDA controller glue](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/pci/hda/hda_intel.c)
- [HDA driver tree](https://github.com/torvalds/linux/tree/v7.4-rc5/sound/pci/hda)

## 4. Codec verbs, CORB and RIRB

A codec verb is a command addressed to a codec and NID, with an opcode and payload defined by the HDA command format. Codec drivers choose the verb and payload for power, pin, amplifier, selector and converter configuration.

**CORB — Command Output Ring Buffer**
1. CPU writes a command DWORD into a DMA-visible ring entry.
2. CPU updates the CORB write pointer after the entry is ready.
3. Controller fetches the command and sends it over the link.
4. CORB read pointer indicates controller consumption.
5. Ring wrap, pointer reset and ownership rules prevent overwriting entries still owned by hardware.

**RIRB — Response Input Ring Buffer**
1. Controller writes response data and metadata into DMA-visible entries.
2. Controller advances its write pointer and signals an interrupt or polling path.
3. Driver consumes all pending entries, distinguishes solicited responses from unsolicited events and routes them.
4. A solicited response wakes the matching command waiter; unsolicited events are dispatched through the codec event path.
5. Software advances its consumer pointer and handles overrun/error conditions.

These rings are shared between CPU and device. DMA allocation/mapping, pointer ownership, ordering and interrupt synchronization matter. A verb timeout may mean codec absent, link stalled, ring not running, wrong pointer state, lost interrupt, rejected command or response-routing failure.

Source walkthrough:
- [CORB/RIRB implementation](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_controller.c)
- [Bus command/response interfaces](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_bus.c)
- [Register definitions](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/hdaudio.h)

Synchronous verb callers wait for a matching response and must handle timeout. Unsolicited responses are asynchronous codec-originated events such as jack/presence notifications. Delayed event work must not dereference a codec after codec/controller teardown.

## 5. Stream descriptors, tags and SDnFMT

A playback stream descriptor reads system memory and sends samples onto the link. A capture descriptor receives link samples and writes memory. A descriptor has control/status, stream format, cyclic buffer length, BDL base and position registers (exact offsets and names are controller/spec-defined).

The stream tag is a nonzero link stream identifier programmed consistently in the controller descriptor and codec converter. It is not an ALSA substream number, CAD or NID. A mismatch can leave DMA running while the converter receives no samples.

SDnFMT encodes the stream base rate, multiplier/divisor, sample-size code and channel count according to HDA format definitions. Use the Linux HDA macros/helpers and specification tables; never shift ALSA format enums into the register. The codec converter format must match the controller stream format.

Example: 48 kHz, stereo, 24 significant bits stored in 32-bit containers:
- Physical frame bytes = 2 channels × 4 bytes = 8 bytes.
- Data rate = 48,000 × 8 = 384,000 bytes/s.
- 256-frame period = 2,048 bytes and 5.333 ms.
- 1,024-frame ring = 8,192 bytes and 21.333 ms.
- Significant precision (24) differs from physical container width (32). Check link format and DMA memory representation separately.

## 6. BDL and DMA ownership

A BDL is a table of entries describing DMA address, byte length and interrupt-on-completion control. The stream descriptor receives the BDL base and cyclic buffer length before start.

A robust driver must:
- Set/verify the DMA mask before allocating.
- Allocate BDL and PCM memory with the DMA API appropriate to lifetime/coherency.
- Respect the HDA BDL base alignment requirement (128-byte aligned).
- Ensure every address and length is reachable by the device and does not overflow the DMA mask.
- Publish descriptor contents before hardware consumes them, using correct DMA ordering and MMIO accessors/readback.
- Keep PCM buffer and BDL alive until hardware can no longer fetch them.
- Handle IOC cadence, position wrap, FIFO delay and position/residue granularity.
- Never assume one BDL entry equals one ALSA period.

**Failure example:** freeing the BDL immediately after clearing RUN is unsafe if the stream engine has not reached the documented stopped/idle condition. Quiesce the stream, wait for hardware, synchronize IRQ/work and only then release DMA memory.

## 7. Playback and capture call paths

Conceptual playback:
1. ALSA hw_params validates rate/channels/format and configures the PCM DMA buffer.
2. Allocate a stream descriptor and stream tag.
3. Build BDL entries and set BDL base/cyclic buffer length.
4. Program SDnFMT and controller stream tag.
5. Configure codec converter stream/channel ID and format via verbs.
6. Configure codec power, mute, selector and pin route.
7. Ensure link/controller ready and clear stale status.
8. Start stream descriptor and enable relevant interrupts.
9. Interrupt handler acknowledges status and reports period progress to ALSA.
10. On STOP/XRUN, stop DMA, wait for idle, synchronize IRQ/work, clear converter stream ID as needed, release tag, then free BDL/PCM memory.

Capture reverses sample direction but retains the same lifetime rules. Exact ordering is controller-specific; inspect the controller glue and hardware specification.

## 8. IRQs, position and XRUNs

HDA interrupts may report stream completion, controller/global status, codec response availability and unsolicited events. The handler must identify/acknowledge the source, avoid sleeping in hard IRQ context and defer mutex/verb operations.

Debug in this order:
1. Is PCI/platform function enabled and BAR mapped?
2. Is controller interrupt enabled and delivered?
3. Does RIRB write pointer advance after a codec command?
4. Does stream RUN remain set?
5. Does LPIB/position buffer advance?
6. Are BDL IOC bits and interrupt masks configured?
7. Does codec converter have the same tag and format?
8. Are DAPM/pin/mute/amplifier routes active?

XRUN may be scheduling latency, lost interrupt, period geometry, pointer math, FIFO underrun/overrun, link stall or DMA ordering. Combine ALSA status, logs and tracepoints; one register is not a root cause.

## 9. Runtime PM and reset

Do not gate controller clocks/power while verb processing, unsolicited-response work or PCM streams can touch registers. Suspend should block new activity, stop or preserve streams according to supported retention, drain/disable ring processing, synchronize IRQ/work, save/restore state where required and coordinate codec power/wakeup policy.

A codec may retain power while the controller loses context, or vice versa. Reinitialize rings and re-sync codec state only according to the controller's documented reset/retention behavior. A successful resume callback does not prove hardware context was retained.

## 10. Debugging playbook

| Symptom | Evidence | Likely areas |
|---|---|---|
| No codec detected | presence bits, link reset, RIRB responses | clock/reset, CORB/RIRB, codec power, firmware routing |
| Codec detected, no playback | RUN, LPIB, BDL, tag, converter verbs | DMA, tag mismatch, route/mute |
| Playback then XRUN | PCM status, period timestamps, IRQ cadence | IOC, latency, FIFO, pointer accounting |
| Noise only at S24/S32 | SDnFMT, container width, channel count | packing, converter format, slot mismatch |
| Jack detection missing | unsolicited enable, RIRB event bit | event routing, IRQ, codec worker lifetime |
| Resume silence | ring pointers, stream tag, clocks, codec power | lost context, stale ring, incomplete re-sync |
| Unload hangs/crashes | RUN/idle, IRQ/work synchronization | freeing BDL/rings/codec before quiescence |

Tools: lspci -nnvv (read-only), /proc/interrupts, dmesg, /proc/asound, aplay -l, arecord -l, alsamixer, amixer, dynamic debug and available HDA/ALSA tracepoints. Review privacy before sharing alsa-info output.

## 11. Common failure modes and concurrency review

- Treating verb completion as PCM DMA completion.
- Confusing CAD, NID, stream tag and ALSA substream ID.
- Incorrect SDnFMT/container width.
- BDL alignment/address/length errors.
- Incorrect CORB/RIRB pointer ownership or ordering.
- Losing unsolicited events during synchronous verb processing.
- Releasing stream tag/BDL before controller idle.
- Gating clocks while threaded IRQ/work still accesses registers.
- Reusing stale codec state after controller reset.
- Advertising unsupported PCM constraints.

Review verb serialization; ring producer/consumer indices; IRQ versus command waiter; unsolicited work versus codec unregister; PCM trigger versus hw_free; stream allocation versus concurrent substreams; runtime PM versus register access; and controller remove versus every callback.

## 12. Source archaeology

- include/sound/hdaudio.h: register/format structures.
- sound/hda/hdac_controller.c: controller/ring mechanics.
- sound/hda/hdac_bus.c: bus, codec and command interfaces.
- sound/hda/hdac_stream.c: stream allocation and BDL handling.
- sound/pci/hda/hda_intel.c: PCI controller integration and PM.
- sound/pci/hda/: codec-specific and generic HDA drivers.

Generic HDA bus/stream code shares controller-independent behavior. PCI glue handles host resources, interrupts and PM; codec drivers handle vendor-specific topology. Put quirks at the narrowest layer that owns the behavior.

## 13. Runnable lab

The companion C11 userspace model validates bounded CORB/RIRB ring producer-consumer behavior and simplified BDL alignment/range rules. It is not a controller emulator.

    cd lesson-26-hda-lab
    make clean all check

Expected output:
    PASS: CORB full ring rejects overwrite
    PASS: CORB producer/consumer wrap and drain
    PASS: RIRB response consumption
    PASS: aligned BDL table base accepted
    PASS: misaligned BDL table base rejected
    PASS: BDL buffer address-length overflow rejected
    PASS: zero-length BDL entry rejected
    SUMMARY: 8 checks passed (educational model only)

Sanitizer build:
    gcc -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer hda_model.c -o hda_model_san
    ASAN_OPTIONS=detect_leaks=1 ./hda_model_san

## 14. Exercises

**Beginner**
1. Draw control and sample paths; label CORB, RIRB, BDL and stream tag.
2. Calculate frame bytes, period bytes and duration for 48 kHz, 6-channel, 24-bit samples in 32-bit containers.
3. Explain why codec enumeration can succeed while playback is silent.

**Intermediate**
4. Decode SDnFMT using v7.4-rc5 definitions; document rate, multiplier/divisor, sample-size code and channels.
5. Trace a synchronous verb from caller through CORB to RIRB and timeout.
6. Explain BDL IOC cadence versus ALSA periods and why it is controller-specific.

**Advanced**
7. Design error unwind when converter setup succeeds but stream start fails.
8. Prove no IRQ or unsolicited worker can access a freed codec during remove.
9. Diagnose LPIB advancing with silence; separate DMA, tag, converter, DAPM and analog causes.
10. Design suspend/resume when controller loses ring/stream context but must preserve jack wake detection.

## 15. Knowledge check

- Codec command ring? CORB.
- Codec response ring? RIRB.
- PCM DMA segment table? BDL.
- Controller/converter association? Stream tag.
- Does RUNNING prove audible output? No.
- When can BDL be freed? After hardware is quiesced and IRQ/work/callback references are synchronized.

## References

- [Linux v7.4-rc5 HDA public header](https://github.com/torvalds/linux/blob/v7.4-rc5/include/sound/hdaudio.h)
- [HDA controller core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_controller.c)
- [HDA bus core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_bus.c)
- [HDA stream core](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/hda/hdac_stream.c)
- [PCI HDA controller](https://github.com/torvalds/linux/blob/v7.4-rc5/sound/pci/hda/hda_intel.c)
- [ALSA driver API documentation](https://docs.kernel.org/sound/kernel-api/index.html)

**Validation boundary:** the userspace model validates selected ring and BDL invariants only. It does not prove HDA register correctness, real DMA ordering, codec compatibility, physical audio or runtime-PM behavior.
