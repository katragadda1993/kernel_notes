CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -pedantic -std=c11

.PHONY: all check sanitize clean
all: soundwire_model

soundwire_model: soundwire_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: soundwire_model
	./soundwire_model

sanitize:
	$(CC) -O1 -g -Wall -Wextra -Werror -pedantic -std=c11 \
		-fsanitize=address,undefined -fno-omit-frame-pointer \
		-o soundwire_model_san soundwire_model.c
	ASAN_OPTIONS=detect_leaks=1 ./soundwire_model_san

clean:
	rm -f soundwire_model soundwire_model_san soundwire_model.analyzer.o
