# Lesson 25 lab — SoundWire bandwidth, lane and bank-state model

This is a deterministic C11 userspace model of selected SoundWire invariants. It is **not** a MIPI SoundWire controller emulator, wire-level simulator, bus conformance test or proof of any physical Master/Peripheral behavior.

## Build and run

Requirements: GCC or Clang with C11 support and a POSIX shell.

~~~sh
make clean all check
make sanitize
gcc -O0 -Wall -Wextra -Werror -pedantic -std=c11 \
    -fanalyzer -c soundwire_model.c -o soundwire_model.analyzer.o
~~~

Expected final line:

~~~text
SUMMARY: 14 checks, 0 failure(s)
~~~

## What is modeled

- Raw PCM payload arithmetic with overflow checks.
- Lane 0 and secondary-lane capacity selection.
- Multi-link prepare where a later link fails after an earlier link may already have switched banks.
- Rollback of all software bandwidth reservations and new lane assignments.
- Preservation of per-link curr_bank/next_bank after a modeled hardware switch.
- Successful multi-link prepare/deprepare.
- Aggregate bandwidth accounting for concurrent streams.
- Capacity rejection and invalid state transitions.

## Why the bank-state test matters

The November 12, 2026 SoundWire multi-link bandwidth rollback review explains that a failure can happen after a bank has already switched. Restoring a stale snapshot of curr_bank/next_bank would make software disagree with hardware. The model deliberately restores software reservations while retaining the bank state observed after the switch.

## Model limitations

The model uses synthetic capacities and simplified lane selection. It does not implement the SoundWire frame/column allocator, register programming, PING/DEVID enumeration, bus timing, CRC/parity, clock-stop, IRQs, DSP IPC, DMAengine, IOMMU, runtime PM or actual multi-link synchronization. The real v7.4-rc5 generic allocator has substantially more constraints and per-port transport calculations.

No physical controller, codec, amplifier, microphone, DSP or SoC was accessed. No kernel module, KUnit suite or full kernel build was run.

See the parent [Lesson 25](../lesson-25-soundwire-architecture-enumeration-streams-bandwidth-bank-switching-audio.md) for source walkthrough and debugging exercises.
