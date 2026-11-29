CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

all: memory_pressure_lab

memory_pressure_lab: memory_pressure_lab.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f memory_pressure_lab lesson11-cache-*

.PHONY: all clean
