CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check clean
all: dma_model

dma_model: dma_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: dma_model
	@set -e; for i in 1 2 3 4 5 6; do ./dma_model > run-$$i.log; grep -q '^PASS:' run-$$i.log; done
	@echo "PASS: six consecutive runs"

clean:
	rm -f dma_model run-*.log
