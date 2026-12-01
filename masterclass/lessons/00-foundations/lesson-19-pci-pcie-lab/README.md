# Lesson 19 lab — read-only PCI inspection

## Files

- pci_sysfs_inspect.c: reads /sys/bus/pci/devices, selected attributes, resource metadata and configuration space using O_RDONLY/pread(). It does not write config space or map BARs.
- pci_model.c: deterministic model for BDF validation, BAR mask arithmetic, MPS path limits and PCIe Gen3 throughput.
- Makefile: strict-warning build and checks.
- validation.log: actual output captured in the authoring container.

## Build and run

~~~bash
make clean all check
./pci_sysfs_inspect 16
./pci_model
~~~

Compiler flags: -O2 -g -Wall -Wextra -Werror -std=c11.

The observer needs read access to /sys/bus/pci/devices. Some systems restrict configuration-space reads or expose only 64 bytes; the program reports what it can read and does not infer a missing PCIe capability from an unavailable extended read.

## Safety

This lab is intentionally read-only. It does not:
- write all ones to BARs to size them;
- write command, MSI/MSI-X, AER, reset or link-control registers;
- bind/unbind drivers;
- mmap BAR resources;
- reset or retrain a link;
- enable bus mastering or initiate DMA.

Run on a non-production test system if you extend it. Do not add config-space writes without device-specific documentation and an explicit recovery plan.
