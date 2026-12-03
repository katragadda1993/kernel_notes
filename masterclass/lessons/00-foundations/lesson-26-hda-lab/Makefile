CC ?= gcc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic
all: hda_model
hda_model: hda_model.c
	$(CC) $(CFLAGS) -o $@ $<
check: hda_model
	./hda_model
clean:
	rm -f hda_model hda_model_san
.PHONY: all check clean
