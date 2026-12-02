#!/bin/sh
# Read-only USB topology and usbmon availability observer.
set -eu
printf '%s\n' '== USB devices (sysfs) =='
if [ -d /sys/bus/usb/devices ]; then
    found=0
    for d in /sys/bus/usb/devices/*; do
        [ -e "$d" ] || continue
        found=1
        [ -r "$d/idVendor" ] || continue
        vendor=$(cat "$d/idVendor" 2>/dev/null || true)
        product=$(cat "$d/idProduct" 2>/dev/null || true)
        speed=$(cat "$d/speed" 2>/dev/null || true)
        bus=$(cat "$d/busnum" 2>/dev/null || true)
        dev=$(cat "$d/devnum" 2>/dev/null || true)
        printf '%s VID:PID=%s:%s speed=%s Mbit/s bus=%s dev=%s\n' \
            "$(basename "$d")" "$vendor" "$product" "$speed" "$bus" "$dev"
    done
    [ "$found" -eq 1 ] || echo 'No USB sysfs entries visible.'
else
    echo '/sys/bus/usb/devices is unavailable.'
fi
printf '%s\n' '== usbmon =='
if [ -d /sys/kernel/debug/usb/usbmon ]; then
    ls -1 /sys/kernel/debug/usb/usbmon 2>/dev/null || true
    echo 'To capture (requires suitable permissions): cat /sys/kernel/debug/usb/usbmon/0u'
else
    echo 'debugfs usbmon is not mounted/exposed; no capture attempted.'
fi
printf '%s\n' '== xHCI tracepoints =='
if [ -d /sys/kernel/tracing/events/xhci-hcd ]; then
    ls -1 /sys/kernel/tracing/events/xhci-hcd 2>/dev/null | head -40
else
    echo 'xHCI trace event directory unavailable.'
fi
