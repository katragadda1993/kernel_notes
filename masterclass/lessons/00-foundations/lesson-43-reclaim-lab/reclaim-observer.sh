#!/bin/sh
# Read-only VM/reclaim observer. No sysctl writes and no pressure generation.
set -eu
delay="${1:-5}"
case "$delay" in ''|*[!0-9]*) echo "usage: $0 [delay-seconds 1..60]" >&2; exit 2;; esac
[ "$delay" -ge 1 ] && [ "$delay" -le 60 ] || { echo "delay must be 1..60" >&2; exit 2; }
tmp1=$(mktemp)
tmp2=$(mktemp)
trap 'rm -f "$tmp1" "$tmp2"' EXIT HUP INT TERM
snapshot() {
  awk '/^(pgscan_kswapd|pgscan_direct|pgsteal_kswapd|pgsteal_direct|workingset_refault_anon|workingset_refault_file|allocstall|compact_stall|compact_success|compact_fail) / {print $1, $2}' /proc/vmstat
}
echo "=== snapshot: before ==="
grep -E '^(MemAvailable|SwapFree|Dirty|Writeback):' /proc/meminfo || true
snapshot > "$tmp1"
cat "$tmp1"
echo "=== memory PSI ==="
cat /proc/pressure/memory 2>/dev/null || echo "memory PSI unavailable"
sleep "$delay"
echo "=== snapshot: after ==="
grep -E '^(MemAvailable|SwapFree|Dirty|Writeback):' /proc/meminfo || true
snapshot > "$tmp2"
cat "$tmp2"
echo "=== counter deltas ==="
awk 'NR==FNR {before[$1]=$2; next} {printf "%s: %d\n", $1, $2-before[$1]}' "$tmp1" "$tmp2"
