# FPulse for MultiTOS / FreeMiNT / MagiC (can also be built from the TASKMAN folder: make fpulse)
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Francis C Bullen
# Needs the m68k-atari-mint cross toolchain (gcc + gemlib) and
# libcmini (or MiNTLib).  Options are described in ../build.mk.
#
#   make                         68000 build (ST/STE/TT/Falcon)
#   make LIBCMINI=/opt/libcmini  libcmini not beside TASKMAN
#   make LIBCMINI=               build with MiNTLib instead of libcmini
#   make CPU=-m68020-60
#   make CPU=-mcpu=5475          (FireBee / ColdFire)

include ../build.mk

fpulse.app: fpulse.c ../magsamp.h ../build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

clean:
	rm -f fpulse.app
