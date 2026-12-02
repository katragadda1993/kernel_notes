#!/bin/sh
# Read-only I3C sysfs observer. Does not bind, unbind, reset, or write sysfs.
set -eu

if [ ! -d /sys/bus/i3c ]; then
    echo "I3C sysfs bus is not exposed on this system."
    exit 0
fi

echo "I3C devices:"
if [ -d /sys/bus/i3c/devices ]; then
    find /sys/bus/i3c/devices -mindepth 1 -maxdepth 2 -type l -o -type f 2>/dev/null | sort
    for f in /sys/bus/i3c/devices/*/modalias /sys/bus/i3c/devices/*/pid \
             /sys/bus/i3c/devices/*/dynamic_address /sys/bus/i3c/devices/*/bcr \
             /sys/bus/i3c/devices/*/dcr; do
        if [ -r "$f" ]; then
            printf '%s: ' "$f"
            cat "$f"
        fi
    done
fi

echo "I3C drivers:"
if [ -d /sys/bus/i3c/drivers ]; then
    find /sys/bus/i3c/drivers -mindepth 1 -maxdepth 1 -type d -printf '%f\n' 2>/dev/null | sort
fi
