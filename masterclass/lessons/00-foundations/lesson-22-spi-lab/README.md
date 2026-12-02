# Lesson 22 SPI lab

This lab contains three deliberately separate pieces:

1. spi_model.c — a deterministic userspace model for SPI mode decoding, byte-per-word storage, FIFO/DMA selection, message CS boundaries, SPI-MEM size adjustment and DMA mapping-device pairing.
2. spi_client_demo.c — a compile-only example SPI peripheral driver with a fictional compatible string and ID register.
3. spi-observe.sh — a read-only observer for /sys/bus/spi/devices; it never issues transfers or changes sysfs.

## Build and run

~~~
make clean all check
make sanitize
make module KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64
modinfo ./spi_client_demo.ko
readelf -h ./spi_client_demo.ko
sh -n ./spi-observe.sh
./spi-observe.sh
~~~

Expected C model summary:

~~~
PASS: SPI mode 0: CPOL=0, CPHA=0, sample on rising leading edge
PASS: SPI mode 3: CPOL=1, CPHA=1, sample on rising trailing edge
PASS: 4-bit words occupy one byte each in memory (5 bytes = 5 words)
PASS: 16-bit words use two storage bytes (10 bytes = 5 words)
PASS: large transfer selects DMA after FIFO capacity is exceeded
PASS: reject a transfer whose byte length is not whole storage words
PASS: message keeps CS across ordinary segments, toggles once, and honors final keep-CS
PASS: SPI-MEM data length is bounded by transfer and message header limits
PASS: DMA mapping and unmapping use the same per-channel DMA device
PASS: mismatched DMA mapping device is detected
SUMMARY: 0 failure(s)
~~~

## Validation boundaries

The model is not a kernel SPI core, controller emulator, electrical bus simulator or flash emulator. It does not drive SCK/CS/MOSI/MISO, exercise actual FIFO packing, map DMA, use an IOMMU or validate a real target's protocol.

The example kernel module's example,lesson22-spi-sensor compatible and ID register are fictional. Build/inspect only. Do not load it or bind it to hardware without replacing the identifiers, register protocol, timing and power requirements with a documented device specification.
