CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -pedantic -std=c11
.PHONY: all run sanitize clean
all: vfs_model
vfs_model: vfs_model.c
	$(CC) $(CFLAGS) $< -o $@
run: vfs_model
	./vfs_model
sanitize:
	$(CC) -O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer vfs_model.c -o vfs_model_san
	ASAN_OPTIONS=detect_leaks=1 ./vfs_model_san
clean:
	rm -f vfs_model vfs_model_san
