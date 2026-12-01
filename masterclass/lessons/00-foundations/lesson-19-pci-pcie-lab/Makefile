CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check clean
all: pci_sysfs_inspect pci_model

pci_sysfs_inspect: pci_sysfs_inspect.c
	$(CC) $(CFLAGS) -o $@ $<

pci_model: pci_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: all
	./pci_model
	./pci_sysfs_inspect 4

clean:
	rm -f pci_sysfs_inspect pci_model
