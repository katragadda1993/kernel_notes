CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -pedantic -std=c11
all: drm_model

drm_model: drm_model.c
	$(CC) $(CFLAGS) -o $@ $<
check: drm_model
	./drm_model
clean:
	rm -f drm_model
.PHONY: all check clean
