# Makefile for use with Android's kernel/build system

CAMERA_M := $(CURDIR)
KERNEL_ROOT ?= $(KERNEL_SRC)
KBUILD_OPTIONS += CAMERA_KERNEL_ROOT=$(CAMERA_M)
KBUILD_OPTIONS += KERNEL_ROOT=$(KERNEL_ROOT)
KBUILD_OPTIONS += MODNAME=camera
KBUILD_OPTIONS += CONFIG_ARCH_KONA=y

all: modules

modules dtbs:
	$(MAKE) -C $(KERNEL_SRC) M=$(CAMERA_M) modules $(KBUILD_OPTIONS)

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(CAMERA_M) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(CAMERA_M) clean
