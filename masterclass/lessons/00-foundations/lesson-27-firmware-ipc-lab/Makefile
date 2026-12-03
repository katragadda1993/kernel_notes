CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -pedantic -std=c11
.PHONY: all sanitize clean
all: ipc_model
ipc_model: ipc_model.c
	$(CC) $(CFLAGS) $< -o $@
sanitize:
	$(CC) -O1 -g -Wall -Wextra -Werror -pedantic -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer ipc_model.c -o ipc_model_san
	./ipc_model_san
clean:
	rm -f ipc_model ipc_model_san
