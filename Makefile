# TaskMan, FLoad, FPulse and Fprio for MultiTOS / FreeMiNT / MagiC
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Francis C Bullen
# Needs the m68k-atari-mint cross toolchain (gcc + gemlib) and
# libcmini (or MiNTLib).  Options are described in build.mk.
#
#   make                         build all four (68000: ST/STE/TT/Falcon)
#   make taskman                 build TaskMan only
#   make fload                   build FLoad only (in FLOAD/)
#   make fpulse                  build FPulse only (in FPULSE/)
#   make fprio                   build Fprio only (in FPRIO/)
#   make LIBCMINI=/opt/libcmini  libcmini not in ../libcmini (beside TASKMAN)
#   make LIBCMINI=               build with MiNTLib instead of libcmini
#   make CPU=-m68020-60
#   make CPU=-mcpu=5475          (FireBee / ColdFire)

include build.mk

all: taskman fload fpulse fprio

taskman: taskman.app
fload: FLOAD/fload.app
fpulse: FPULSE/fpulse.app
fprio: FPRIO/fprio.app

taskman.app: taskman.c rxsdk.c rexxst.h magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ taskman.c rxsdk.c $(LIBS)
	$(STRIP) $@

FLOAD/fload.app: FLOAD/fload.c magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

FPULSE/fpulse.app: FPULSE/fpulse.c magsamp.h build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

FPRIO/fprio.app: FPRIO/fprio.c build.mk
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LIBS)
	$(STRIP) $@

# TaskMan and FPulse for SpriNTtoMac and SpriNTtoDOS, beside the usual ones:  make host OUT=/some/folder
OUT ?= host
host:
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -DHOST_KERNEL $(LDFLAGS) -o $(OUT)/taskman.app taskman.c rxsdk.c $(LIBS)
	$(CC) $(CFLAGS) -DHOST_KERNEL $(LDFLAGS) -o $(OUT)/fpulse.app FPULSE/fpulse.c $(LIBS)
	$(STRIP) $(OUT)/taskman.app $(OUT)/fpulse.app

clean:
	rm -f taskman.app FLOAD/fload.app FPULSE/fpulse.app FPRIO/fprio.app

.PHONY: all host taskman fload fpulse fprio clean
