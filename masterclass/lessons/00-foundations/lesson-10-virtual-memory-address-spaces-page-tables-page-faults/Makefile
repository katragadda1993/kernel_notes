CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all clean
all: vm_fault_lab

vm_fault_lab: vm_fault_lab.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f vm_fault_lab
