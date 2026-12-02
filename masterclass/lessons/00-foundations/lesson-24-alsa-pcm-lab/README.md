# Lesson 24 lab — ALSA PCM ring, period and XRUN model

This is a deterministic C11 **userspace model** of selected PCM accounting rules. It is not an ALSA kernel driver, DMAengine implementation, sound-card emulator, or hardware test.

## Build and run

~~~sh
make clean all
make check
make sanitize
~~~

The model checks:
- frame-storage arithmetic for stereo S32_LE and packed S24_3LE;
- BCLK arithmetic for two TDM slot configurations;
- period/buffer geometry validation;
- monotonically tracked hardware/application positions and modulo ring pointer;
- period-boundary counting and wraparound;
- playback underrun and capture overrun detection;
- basic prepare/start/pause/resume/stop state transitions.

## Expected output

~~~text
PASS: stereo S32_LE uses eight bytes per frame
PASS: stereo packed S24_3LE uses six bytes per frame
PASS: 48 kHz stereo with 32-bit slots requires 3.072 MHz BCLK
PASS: 48 kHz stereo with 24-bit slots requires 2.304 MHz BCLK
PASS: valid playback ring geometry accepted
PASS: non-integral period geometry rejected
PASS: zero-sized period rejected
PASS: playback pointer and period count advance before ring end
PASS: hardware pointer wraps at buffer boundary and emits fourth period
PASS: pause and resume preserve a running stream state
PASS: stop transitions a prepared/running stream to stopped
PASS: playback hardware consuming beyond queued frames triggers XRUN
PASS: capture application consumes frames produced by hardware
PASS: capture producer overrunning unread ring data triggers XRUN
PASS: application cannot queue more than one ring of playback data
SUMMARY: 15 checks, 0 failure(s)
~~~

## Limits

The model intentionally uses monotonically increasing frame counters to make wraparound and XRUN arithmetic visible. Real ALSA also has a large boundary, appl_ptr/hw_ptr synchronization, timestamps, avail_min/start_threshold/stop_threshold, mmap semantics, DMA residue precision, and driver-specific pointer behavior. The model does not validate those kernel paths.

No physical audio device, ALSA PCM device, DMA controller, DSP firmware, codec, I2S/TDM clock, SoundWire/HDA link, runtime-PM transition, KUnit test, or full kernel build is exercised by this lab.
