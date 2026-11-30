# Lesson 16 lab — illustrative platform driver

This lab is an external kernel module used to compile-check platform-driver APIs. The compatible string, ACPI HID and register layout are fictional. It is **not** a hardware driver and must not be loaded or bound to real hardware.

## Contents

- lesson16_platform.c — OF/ACPI match tables, optional clock/reset acquisition, managed enable/disable actions, managed platform MMIO mapping, optional IRQ lookup and a placeholder read-only ID register.
- example.dts — a schematic Device Tree node with placeholder addresses and provider specifiers.
- Makefile — external-module Kbuild target.
- validation.log — the exact recorded compile and inspection summary.

## Build

The recorded environment had GCC 14.2.0, host Linux 6.18.64 and installed 6.12.107+deb13-amd64 headers.

~~~sh
cd lesson-16-platform-driver-lab
make -C /usr/src/linux-headers-6.12.107+deb13-amd64 M="$PWD" W=1 modules
modinfo ./lesson16_platform.ko
readelf -h ./lesson16_platform.ko
~~~

Expected checks:
- Kbuild compile, MODPOST and link complete with W=1 and no warning in the captured output.
- modinfo reports an OF alias for example,lesson16-platform-demo and an ACPI alias for EXM0001.
- readelf reports ELF64, x86-64 and ET_REL (relocatable).

## Safety and limits

- Do not run insmod: the module vermagic is for 6.12.107 headers, while the host is 6.18.64. The firmware identifiers are also fictional.
- The code only demonstrates compile-time API use. No probe, MMIO read, clock/reset operation, IRQ request, runtime-PM transition, DMA or hardware behavior was exercised.
- The DTS snippet is schematic. Its address/size cells and provider phandles must be replaced by real platform values and checked against a real YAML binding. dtc and dt-schema validation were not available in the recorded environment.
- Sparse was unavailable. No v7.4-rc5 full kernel build or arm64 cross-build was performed.
