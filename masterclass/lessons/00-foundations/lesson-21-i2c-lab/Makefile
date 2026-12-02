CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check clean
all: i2c_model

i2c_model: i2c_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: i2c_model
	./i2c_model

clean:
	rm -f i2c_model i2c_model_san
