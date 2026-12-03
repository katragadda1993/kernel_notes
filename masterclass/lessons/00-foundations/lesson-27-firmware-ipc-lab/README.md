# Lesson 27 lab — firmware IPC protocol and lifecycle model

This is a host-side C11 state model, not a remoteproc/RPMsg/mailbox emulator.

## Build and run
```sh
make
./ipc_model
make sanitize
```

The model checks:
- protocol magic/version/type/declared-length validation;
- request sequence and boot-epoch matching;
- stale and duplicate response rejection after remote restart;
- boot/power-reference accounting and balanced shutdown;
- checked bounds and malformed message rejection.

Expected output: PASS lines for each named check followed by a zero-failure summary. Use the actual output from your run; this repository entry does not claim a run until a validation log is recorded.

No physical DSP, remoteproc firmware, virtio vring, RPMsg endpoint, mailbox, IOMMU or audio hardware is emulated. See the parent lesson for the full architecture, commands, debugging and hardware validation matrix.
