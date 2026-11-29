CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

all: numa_policy_probe

numa_policy_probe: numa_policy_probe.c
	$(CC) $(CFLAGS) -o $@ $<

check: numa_policy_probe
	./numa_policy_probe 8
	python3 -m py_compile memory_topology.py dma_constraint_model.py
	python3 dma_constraint_model.py

clean:
	rm -f numa_policy_probe *.pyc
	rm -rf __pycache__

.PHONY: all check clean
