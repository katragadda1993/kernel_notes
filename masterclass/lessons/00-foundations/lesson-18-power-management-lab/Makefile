ifneq ($(KERNELRELEASE),)
obj-m += lesson18_pm_demo.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
CC ?= gcc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11

.PHONY: all model module check clean
all: model module

model: power_sequence_model

power_sequence_model: power_sequence_model.c
	$(CC) $(CFLAGS) -o $@ $<

module:
	$(MAKE) -C $(KDIR) M=$(PWD) W=1 modules

check: power_sequence_model
	./power_sequence_model

clean:
	rm -f power_sequence_model *.o *.ko *.mod *.mod.c *.symvers modules.order Module.symvers
	rm -rf .tmp_versions
endif
