# Lesson 26 HDA lab

A C11 userspace model for selected HDA ownership invariants. It models bounded CORB/RIRB producer-consumer rings and simplified BDL table-base alignment plus buffer address/length range checks. It is not an HDA controller emulator and does not access PCI/MMIO/DMA hardware.

## Build and run

    make clean all check

Expected: seven named PASS lines and a summary of eight checks. Run ASan/UBSan using the command in the lesson.

Files:
- hda_model.c — ring and BDL validation model.
- Makefile — strict C11 build.

No physical codec, CORB/RIRB engine, PCM stream, DMA, interrupt or power test is performed.
