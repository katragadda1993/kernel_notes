# Lesson 31 lab — NVMe controller and command lifecycle model

This C11 userspace model demonstrates controller state transitions, command ownership, exactly-once completion, generation/epoch rejection after reset, namespace-range overflow checks, a simplified ANA path eligibility decision and reconnect security gates.

It is deliberately **not** an NVMe emulator. It does not implement NVMe commands, fabrics PDUs, PRP/SGL DMA, cryptography, a target, multipath or kernel APIs.

## Build and run

```sh
make clean all
./nvme_model
make sanitize
```

Expected final line from each execution:

```text
SUMMARY: 7 checks passed
```

The model's ANA numeric states are local test constants, not copied NVMe protocol encodings. The TLS/authentication helper only models policy gates; it performs no TLS or DH-HMAC-CHAP operation.

See [validation.log](validation.log) for the actual host execution. Hardware/kernel behavior remains unverified.
