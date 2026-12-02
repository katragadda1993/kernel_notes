# Lesson 21 Lab — I2C combined transfers, return semantics and fault handling

This deterministic userspace C model demonstrates a two-message register read with repeated START, positive short-count handling, adapter quirks and common I2C fault codes.

## Build and run

~~~sh
make clean all check
~~~

Optional sanitizers:

~~~sh
gcc -O1 -g -Wall -Wextra -Werror -std=c11 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -o i2c_model_san i2c_model.c
./i2c_model_san
~~~

## Expected output

~~~text
PASS: register read uses two messages and repeated START
PASS: address NACK maps to -ENXIO
PASS: arbitration loss maps to -EAGAIN (core may retry)
PASS: controller timeout maps to -ETIMEDOUT
PASS: short positive message count is rejected as -EIO by client helper
PASS: unsupported 10-bit addressing rejected before I/O
PASS: adapter message-count quirk enforced
SUMMARY: 0 failure(s)
~~~

The model uses a synthetic target at address 0x1a and synthetic returned byte 0x5a. These are fixtures, not hardware observations.

## What it demonstrates

- A register read is two messages in one transfer.
- Repeated START separates register-index write from read phase.
- i2c_transfer() returns a message count; a positive short count is not success.
- Address NACK, arbitration loss and timeout use distinct negative errno.
- Unsupported 10-bit addressing and adapter message-count constraints are rejected before simulated I/O.

## Limitations

This is not Linux i2c-core, a controller driver, SMBus implementation or bus electrical emulator. It does not touch SDA/SCL, MMIO, IRQs, DMA, IOMMU, runtime PM or a physical peripheral. No hardware behavior is claimed.

## Optional target-board investigation (not run here)

On a controlled development system, identify adapter and bound client. Use a logic analyzer to correlate I2C tracepoint with START/repeated-START/STOP and ACK/NACK. Do not run address scans or raw i2c-dev writes on a production PMIC, codec, EEPROM or camera bus without a device-specific safety plan.
