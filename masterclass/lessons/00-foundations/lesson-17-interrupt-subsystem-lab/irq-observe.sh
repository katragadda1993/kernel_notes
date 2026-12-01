#!/bin/sh
# Read-only interrupt/affinity snapshot. Run as an ordinary user where permitted.
set -eu
printf '%s\n' '=== kernel ==='
uname -r
printf '%s\n' '=== /proc/interrupts ==='
cat /proc/interrupts
printf '%s\n' '=== /proc/softirqs ==='
cat /proc/softirqs
printf '%s\n' '=== IRQ affinity files ==='
for f in /proc/irq/[0-9]*/smp_affinity_list; do
    [ -r "$f" ] || continue
    printf '%s: ' "$f"
    cat "$f"
done
