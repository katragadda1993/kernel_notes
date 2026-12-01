#!/bin/sh
# Read-only runtime-PM and wakeup observer. No sysfs writes are performed.
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 /sys/bus/platform/devices/DEVICE" >&2
    exit 2
fi

DEV=$1
[ -d "$DEV" ] || { echo "not a device directory: $DEV" >&2; exit 1; }

show_file() {
    name=$1
    path="$DEV/power/$name"
    if [ -r "$path" ]; then
        printf '%-24s ' "$name"
        cat "$path"
    else
        printf '%-24s %s\n' "$name" "<unavailable>"
    fi
}

printf 'device: %s\n' "$DEV"
for item in control runtime_status runtime_active_time runtime_suspended_time \
            autosuspend_delay runtime_usage runtime_active_kids wakeup \
            wakeup_count; do
    show_file "$item"
done

if [ -r "$DEV/driver" ]; then
    printf 'driver: %s\n' "$(readlink "$DEV/driver" 2>/dev/null || true)"
fi
