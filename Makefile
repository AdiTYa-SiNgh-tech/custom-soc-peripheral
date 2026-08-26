# Top-level Makefile for Custom SoC Peripheral Project
#
# Usage:
#   make all       - build kernel module + userspace
#   make kernel    - build kernel module only
#   make userspace - build userspace only
#   make clean     - clean everything
#   make load      - load kernel module
#   make test      - run test suite

.PHONY: all kernel userspace clean load unload test

all: kernel userspace

kernel:
	$(MAKE) -C kernel

userspace:
	$(MAKE) -C userspace

clean:
	$(MAKE) -C kernel clean
	$(MAKE) -C userspace clean

load:
	$(MAKE) -C kernel load

unload:
	$(MAKE) -C kernel unload

test: load
	$(MAKE) -C userspace run
