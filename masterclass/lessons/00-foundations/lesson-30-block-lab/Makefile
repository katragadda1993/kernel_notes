CC ?= cc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic
all: blk_model
blk_model: blk_model.c
	$(CC) $(CFLAGS) -o $@ $<
sanitize:
	$(CC) -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -o blk_model_san blk_model.c
	ASAN_OPTIONS=detect_leaks=1 ./blk_model_san
clean:
	rm -f blk_model blk_model_san
.PHONY: all sanitize clean
