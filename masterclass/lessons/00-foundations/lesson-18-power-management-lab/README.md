# Lesson 18 Lab — Runtime PM and Power-Sequence Model

This lab pairs a deterministic userspace model with a compile-only external platform-driver example.

## Files

- power_sequence_model.c — models supplier references, regulator/clock/reset order, runtime-PM usage references, autosuspend, DMA activity, system wake and injected resume failures. It is an educational state model, not the Linux PM core.
- lesson18_pm_demo.c — example platform driver using optional clock/regulator/reset handles, runtime PM and DEFINE_RUNTIME_DEV_PM_OPS(). Its compatible string and hardware semantics are fictional. Never bind it to a real board.
- runtime_pm_observer.sh — read-only observer for runtime-PM and wakeup sysfs attributes.
- Makefile — builds the userspace model and external module.
- validation.log — exact environment, commands, observed validation and unverified items.

## Build

Use a kernel-header tree that matches the target you intend to load into. In the authoring run the host was Linux 6.18.64 but the available headers were 6.12.107, so the module was compiled and inspected but deliberately not loaded.

~~~sh
make KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 all
~~~

## Run the model

~~~sh
./power_sequence_model
# or
make KDIR=/usr/src/linux-headers-6.12.107+deb13-amd64 check
~~~

Expected final lines:

~~~text
PASS: system suspend powers device off but retains independent wake IRQ
PASS: system resume restores supplier and device before disarming wake IRQ
SUMMARY: 0 failure(s)
~~~

## Observe a real device (read-only)

~~~sh
./runtime_pm_observer.sh /sys/bus/platform/devices/DEVICE
~~~

Replace DEVICE with an existing device directory. The script reads available attributes and does not write power/control, force suspend, change wakeup state or touch hardware registers.

## Compile-only module

The module is built by make all. It uses a deliberately fictional OF compatible. Do not add that compatible to a real Device Tree and do not load the module on hardware. Its purpose is to inspect runtime-PM/clock/regulator/reset API usage and compile it against a known header tree.

## Safety

Do not experiment with regulator voltage, reset, power-domain or clock sysfs/debugfs controls on production hardware. Use a disposable VM for PM-core experiments and a documented development board for hardware sequencing. Keep the board schematic, binding, datasheet and firmware contract beside the test plan.
