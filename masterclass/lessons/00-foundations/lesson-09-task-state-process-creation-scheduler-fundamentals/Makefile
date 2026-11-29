CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror

all: fork_sched_lab

fork_sched_lab: fork_sched_lab.c
	$(CC) $(CFLAGS) -pthread -o $@ $<

clean:
	rm -f fork_sched_lab

.PHONY: all clean
