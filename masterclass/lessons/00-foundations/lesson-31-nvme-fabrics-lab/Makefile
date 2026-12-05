CC ?= gcc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic

all: nvme_model

nvme_model: nvme_model.c
	$(CC) $(CFLAGS) -o $@ $<

sanitize:
	$(CC) -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -o nvme_model_asan nvme_model.c
	ASAN_OPTIONS=detect_leaks=1 ./nvme_model_asan

clean:
	rm -f nvme_model nvme_model_asan

.PHONY: all sanitize clean
