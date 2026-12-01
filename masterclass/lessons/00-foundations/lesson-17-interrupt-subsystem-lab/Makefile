obj-m += lesson17_irq_demo.o
lesson17_irq_demo-y := irq_consumer.o

KDIR ?= /lib/modules/$(shell uname -r)/build

.PHONY: all check clean module
all: module irq_model

module:
	$(MAKE) -C $(KDIR) M=$(CURDIR) W=1 modules

irq_model: irq_model.c
	$(CC) -O2 -g -Wall -Wextra -Werror -std=c11 -o $@ $<

check: all
	./irq_model

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
	rm -f irq_model
