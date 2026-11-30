CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check clean
all: dmaengine_provider_model

dmaengine_provider_model: dmaengine_provider_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: dmaengine_provider_model
	./dmaengine_provider_model

clean:
	rm -f dmaengine_provider_model
