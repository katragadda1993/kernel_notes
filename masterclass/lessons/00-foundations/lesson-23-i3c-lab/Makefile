CC ?= gcc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic

.PHONY: all test sanitize clean
all: i3c_model

i3c_model: i3c_model.c
	$(CC) $(CFLAGS) -o $@ $<

test: i3c_model
	./i3c_model

sanitize:
	$(CC) -O1 -g -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -o i3c_model_san i3c_model.c
	ASAN_OPTIONS=detect_leaks=1 ./i3c_model_san

clean:
	rm -f i3c_model i3c_model_san
