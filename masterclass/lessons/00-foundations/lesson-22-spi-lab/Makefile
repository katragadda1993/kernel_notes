CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11
KDIR ?= /usr/src/linux-headers-6.12.107+deb13-amd64

.PHONY: all check sanitize module clean
all: spi_model

spi_model: spi_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: spi_model
	./spi_model

sanitize:
	$(CC) -O1 -g -Wall -Wextra -Werror -std=c11 -fsanitize=address,undefined -fno-omit-frame-pointer -o spi_model_san spi_model.c
	ASAN_OPTIONS=detect_leaks=1 ./spi_model_san

module:
	$(MAKE) -C $(KDIR) M=$(CURDIR) W=1 modules

clean:
	rm -f spi_model spi_model_san *.o *.ko *.mod *.mod.c Module.symvers modules.order
	rm -rf .tmp_versions

obj-m += spi_client_demo.o
