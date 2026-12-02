#!/bin/sh
# Read-only SPI topology observer. It does not issue transfers or modify sysfs.
set -eu

if [ ! -d /sys/bus/spi/devices ]; then
    echo "SPI sysfs bus is unavailable"
    exit 0
fi

printf '%s\n' "SPI devices:"
found=0
for dev in /sys/bus/spi/devices/*; do
    [ -e "$dev" ] || continue
    found=1
    printf '  %s\n' "\${dev##*/}"
    if [ -r "$dev/modalias" ]; then
        printf '    modalias: %s\n' "$(cat "$dev/modalias")"
    fi
    if [ -L "$dev/driver" ]; then
        printf '    driver: %s\n' "$(basename "$(readlink -f "$dev/driver")")"
    else
        printf '%s\n' "    driver: (unbound)"
    fi
    for attr in max_speed_hz bits_per_word mode; do
        if [ -r "$dev/$attr" ]; then
            printf '    %s: %s\n' "$attr" "$(cat "$dev/$attr")"
        fi
    done
done
[ "$found" -eq 1 ] || echo "  (no SPI child devices visible)"

printf '%s\n' "SPI controller drivers:"
if [ -d /sys/bus/spi/drivers ]; then
    for drv in /sys/bus/spi/drivers/*; do
        [ -e "$drv" ] || continue
        printf '  %s\n' "\${drv##*/}"
    done
fi

printf '%s\n' "Observer complete (read-only)."
