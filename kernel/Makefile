# Kernel module Makefile for Custom SoC Peripheral Driver
#
# Usage:
#   make                    - build against running kernel
#   make KDIR=/path/to/src  - build against specific kernel
#   make clean              - remove build artifacts

obj-m := custom_soc_drv.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

# Extra include path for shared headers
ccflags-y := -I$(src)/../include

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install
	depmod -a

load:
	sudo insmod custom_soc_drv.ko
	@echo "Driver loaded. Device node: /dev/csoc0"

unload:
	sudo rmmod custom_soc_drv
	@echo "Driver unloaded."

.PHONY: all clean install load unload
