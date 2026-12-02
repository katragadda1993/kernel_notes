CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check sanitize clean
all: pcm_model

pcm_model: pcm_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: pcm_model
	./pcm_model

sanitize:
	$(CC) -O1 -g -Wall -Wextra -Werror -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer -o pcm_model_san pcm_model.c
	ASAN_OPTIONS=detect_leaks=1 ./pcm_model_san

clean:
	rm -f pcm_model pcm_model_san
