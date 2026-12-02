# Lesson 20 Lab — USB URB lifecycle and xHCI ring model

This lab contains a userspace C state-machine model for URB lifetime/anchor/kill/poison behavior, segmented transfer-ring wrap and cycle-bit ownership, and per-packet isochronous status. It also contains a compile-only USB interface-driver skeleton that reports active interface endpoints. The example uses a reserved VID/PID (ffff:0020), does not submit transfers and is not intended to bind real hardware.

## Build and run

~~~sh
make clean all check
sh usb-observe.sh
~~~

Optional sanitizer run:

~~~sh
gcc -O1 -g -Wall -Wextra -Werror -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer -o usb_model_san usb_model.c
ASAN_OPTIONS=detect_leaks=1 ./usb_model_san
~~~

Compile the module against an installed kernel build tree:

~~~sh
make KDIR=/path/to/kernel/headers module
modinfo lesson20_usb_probe.ko
make KDIR=/path/to/kernel/headers module-clean
~~~

The authoring environment used /usr/src/linux-headers-6.12.107+deb13-amd64. The running kernel was 6.18.64, so the module was not loaded.

## Expected model output

~~~text
PASS: normal completion releases HCD and anchor references (rc=0)
PASS: unlink is asynchronous until completion giveback (rc=0)
PASS: kill waits and blocks completion-time resubmit (rc=0)
PASS: poison rejects resubmit until explicit unpoison (rc=0)
PASS: transfer ring wraps and toggles cycle ownership (rc=0)
PASS: isochronous packet errors remain per-packet (rc=0)
SUMMARY: 0 failure(s)
~~~

The C program is not usbcore, an HCD or an xHCI emulator. It does not issue USB transactions, allocate DMA memory, access MMIO or program an IOMMU. The observer is read-only and reports when sysfs USB devices, debugfs usbmon or xHCI tracepoints are unavailable.
