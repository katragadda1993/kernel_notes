CC ?= gcc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic
all: net_model
net_model: net_model.c
	$(CC) $(CFLAGS) $< -o $@
check: net_model
	./net_model
clean:
	rm -f net_model net_model_san
.PHONY: all check clean
