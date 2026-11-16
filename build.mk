# Shared build settings for TaskMan, FLoad and FPulse
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Francis C Bullen
#
#   make                            MiNTLib (the toolchain's C library)
#   make LIBCMINI=/opt/libcmini     libcmini: much smaller programs
#   make CPU=-m68020-60             68020-68060
#   make CPU=-mcpu=5475             FireBee / ColdFire
#   make CROSS=m68k-atari-mintelf-  ELF toolchain; also drops unused code
#
# LIBCMINI is the folder libcmini was installed in ("make install
# PREFIX=..."), holding include/ and lib/.  Its 68020 and ColdFire
# libraries are picked from lib/m68020-60 and lib/m5475 to match CPU;
# set LIBSUB to override.

CROSS  ?= m68k-atari-mint-
CC      = $(CROSS)gcc
STRIP   = $(CROSS)strip
CPU    ?= -m68000
CFLAGS  = $(CPU) -Os -Wall -fomit-frame-pointer
LDFLAGS = $(CPU)
LIBS    = -lgem

# Only the ELF toolchain can drop unused functions inside an object file
ifneq ($(findstring mintelf,$(CROSS)),)
CFLAGS  += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections
endif

ifdef LIBCMINI
ifeq ($(CPU),-m68020-60)
LIBSUB ?= m68020-60
endif
ifeq ($(CPU),-mcpu=5475)
LIBSUB ?= m5475
endif
CMLIB    = $(LIBCMINI)/lib$(if $(LIBSUB),/$(LIBSUB))
CFLAGS  += -I$(LIBCMINI)/include
LDFLAGS += -nostdlib $(CMLIB)/crt0.o -L$(CMLIB)
LIBS    += -lcmini -lgcc -lcmini
endif
