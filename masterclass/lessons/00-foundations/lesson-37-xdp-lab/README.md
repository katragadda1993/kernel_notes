# Lesson 37 lab — XDP ownership and AF_XDP

Use disposable VM or veth namespace. Do not attach experimental programs to management NIC without console access.

## Discovery
```sh
uname -r
ip -details link show
ethtool -i eth0
ethtool -l eth0
ethtool -k eth0
bpftool feature probe
bpftool net
```
Replace eth0. Driver/kernel feature support differs.

## XDP tracepoints
```sh
sudo bpftrace -e 'tracepoint:xdp:* { @events[probe] = count(); }'
```
Fields/events vary; inspect tracefs if unavailable.

## Ownership model
```sh
cc -std=c11 -Wall -Wextra -Werror -O2 xdp_ownership_model.c -o xdp_ownership_model
./xdp_ownership_model
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer xdp_ownership_model.c -o xdp_ownership_model_san
ASAN_OPTIONS=detect_leaks=1 ./xdp_ownership_model_san
```
Expected: PASS: 7 XDP ownership/generation assertions. This is a software state model, not DMA validation.

## Optional veth experiment
Create disposable veth pair and namespaces; attach minimal XDP_PASS then XDP_DROP using tooling supported by installed iproute2/libbpf. Verify connectivity/counters; remove program and namespaces. Syntax varies; see `ip link help`.

## AF_XDP
Verify queue/device binding, XSKMAP match, UMEM bounds, SPSC ownership, copy/zero-copy selection and multi-buffer support. Do not infer zero-copy from successful bind.

## Failure experiments
Remove XSKMAP entry; exhaust FILL; test queue mismatch; compare generic/native mode; reset-under-load only on disposable system and verify descriptor drain.

## Validation record
GCC strict-warning C11 model built and passed seven assertions normally and under ASan/UBSan. No BPF object, XDP attach, AF_XDP socket, veth integration, physical NIC, DMA, multi-buffer or hardware-offload test was performed.
