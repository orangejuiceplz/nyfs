# SPDX-License-Identifier: GPL-2.0
#
# Makefile — NyFS kernel module out-of-tree build
#
# Usage:
#   make              — build nyfs.ko against running kernel
#   make clean        — clean build artifacts
#   make KDIR=/path   — build against a specific kernel source tree
#

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

default:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install

.PHONY: default clean install
