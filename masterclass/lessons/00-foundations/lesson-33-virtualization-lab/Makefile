CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -pedantic -std=c11
.PHONY: all check clean
all: virtualization_model
virtualization_model: virtualization_model.c
	$(CC) $(CFLAGS) $< -o $@
check: virtualization_model
	./virtualization_model
clean:
	rm -f virtualization_model
