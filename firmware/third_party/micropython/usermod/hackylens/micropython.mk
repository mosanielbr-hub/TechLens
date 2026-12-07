HACKYLENS_USERMOD_DIR := $(USERMOD_DIR)
# build_firmware.py runs this makefile from firmware/third_party/micropython.
# Keep the source path short and normalized enough for Windows qstr filenames.
HACKYLENS_SOURCE_DIR := ../../src

# The source remains in the feature module so the firmware architecture guard
# and normal SDK compilation own it. The embed generator only scans it for
# qstrs and MP_REGISTER_MODULE declarations.
SRC_USERMOD += $(HACKYLENS_SOURCE_DIR)/apps/micropython/micropython_bindings.c
CFLAGS_USERMOD += -I$(HACKYLENS_USERMOD_DIR)/../../../../include
CFLAGS_USERMOD += -I$(HACKYLENS_USERMOD_DIR)/../../../../../sdk/include
