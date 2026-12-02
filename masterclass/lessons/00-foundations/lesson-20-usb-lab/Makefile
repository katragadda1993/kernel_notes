CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all check clean module module-clean
all: usb_model

usb_model: usb_model.c
	$(CC) $(CFLAGS) -o $@ $<

check: usb_model
	./usb_model

clean:
	rm -f usb_model usb_model_san

obj-m += lesson20_usb_probe.o

KDIR ?= /lib/modules/$(shell uname -r)/build
module:
	$(MAKE) -C $(KDIR) M=$(CURDIR) W=1 modules

module-clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
