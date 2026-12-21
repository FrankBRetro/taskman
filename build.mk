# Shared build settings for TaskMan, FLoad and FPulse
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Francis C Bullen
#
#   make                            libcmini, from ../libcmini (default)
#   make LIBCMINI=/opt/libcmini     libcmini installed somewhere else
#   make LIBCMINI=                  MiNTLib (the toolchain's C library)
#   make CPU=-m68020-60             68020-68060
#   make CPU=-mcpu=5475             FireBee / ColdFire
#   make CROSS=m68k-atari-mintelf-  ELF toolchain; also drops unused code
#
# libcmini (https://github.com/freemint/libcmini) is a small C library;
# the programs need about a quarter of the memory they do with MiNTLib.
# LIBCMINI is the folder it was installed in, holding include/ and lib/;
# by default "libcmini" next to this folder (with this folder at
# ~/work/vibe/TASKMAN, that is ~/work/vibe/libcmini).  Its 68020 and
# ColdFire libraries are picked from lib/m68020-60 and lib/m5475 to
# match CPU; set LIBSUB to override.  If libcmini is not found there,
# the build falls back to MiNTLib with a warning.

# this file's folder (TASKMAN), whichever Makefile includes it
TOPDIR := $(dir $(lastword $(MAKEFILE_LIST)))

CROSS  ?= m68k-atari-mint-
CC      = $(CROSS)gcc
STRIP   = $(CROSS)strip
CPU    ?= -m68000
CFLAGS  = $(CPU) -Os -Wall -fomit-frame-pointer
LDFLAGS = $(CPU)
LIBS    = -lgem
LIBCMINI ?= $(abspath $(TOPDIR)../libcmini)

# Only the ELF toolchain can drop unused functions inside an object file
ifneq ($(findstring mintelf,$(CROSS)),)
CFLAGS  += -ffunction-sections -fdata-sections
LDFLAGS += -Wl,--gc-sections
endif

ifneq ($(LIBCMINI),)
ifeq ($(wildcard $(LIBCMINI)/lib/crt0.o $(LIBCMINI)/lib/libcmini.a),)
$(warning libcmini not found in $(LIBCMINI); building with MiNTLib instead)
override LIBCMINI :=
endif
endif

ifneq ($(LIBCMINI),)
ifeq ($(CPU),-m68020-60)
LIBSUB ?= m68020-60
endif
ifeq ($(CPU),-mcpu=5475)
LIBSUB ?= m5475
endif
CMLIB    = $(LIBCMINI)/lib$(if $(LIBSUB),/$(LIBSUB))
# libcmini's 68020-60 library has no crt0.o of its own: its 68000 one
# (plain 68000 start-up code) serves
CRT0    := $(firstword $(wildcard $(CMLIB)/crt0.o) $(LIBCMINI)/lib/crt0.o)
CFLAGS  += -I$(LIBCMINI)/include
LDFLAGS += -nostdlib $(CRT0) -L$(CMLIB)
LIBS    += -lcmini -lgcc -lcmini
endif
