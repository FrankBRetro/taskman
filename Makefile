# TaskMan, FLoad and FPulse for MultiTOS / FreeMiNT / MagiC
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Francis C Bullen
# Needs the m68k-atari-mint cross toolchain (gcc + MiNTLib + gemlib),
# and optionally libcmini.  Options are described in build.mk.
#
#   make                         build all three (68000: ST/STE/TT/Falcon)
#   make taskman                 build TaskMan only
#   make fload                   build FLoad only (in FLOAD/)
#   make fpulse                  build FPulse only (in FPULSE/)
#   make LIBCMINI=/opt/libcmini  smaller programs, built with libcmini
#   make CPU=-m68020-60
#   make CPU=-mcpu=5475          (FireBee / ColdFire)

include build.mk

all: taskman fload fpulse

taskman: taskman.app
fload: FLOAD/fload.app
fpulse: FPULSE/fpulse.app

taskman.app: taskman.c magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

FLOAD/fload.app: FLOAD/fload.c magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

FPULSE/fpulse.app: FPULSE/fpulse.c magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

clean:
	rm -f taskman.app FLOAD/fload.app FPULSE/fpulse.app

.PHONY: all taskman fload fpulse clean
