# TaskMan for SpriNTtoMac - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see ../LICENSE)
#
#   make            TASKMAN.PRG, for a 68030
#   make test       runs test/run.py on the simulated Atari
#   make clean
#
# It is a SpIDE project, built with spcc and spasm from the spasm project beside this repository (SPASM to change that).
# The TaskMan for all other machines is in the folder above, and has nothing to do with this one.

SPASM  ?= ../../spasm
PYTHON ?= python3
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib
SRC     = $(wildcard *.C *.H *.FRM *.IMG) TASKMAN.PRJ
STACK   = 32768

# another processor, and another place:  make SPIDE_CPU=68000 SPIDE=/some/where/NAME.PRG
SPIDE_CPU = 68030
SPIDE     = TASKMAN.PRG

all: $(SPIDE)

$(SPIDE): $(SRC) $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@$(MAKE) -s -C $(SPASM) tools library
	@mkdir -p build
	@cp $(SRC) build/
	cd build && $(BIN)/spform "-L$(LIB)" TASKMAN.PRJ
	cd build && $(BIN)/spcc -m$(SPIDE_CPU) @BUILD.RSP
	$(BIN)/spasm -quiet -nosym -DSTACK=$(STACK) -Ftos -tos-flags=7 -o $@ build/BUILD.S
	@ls -l $@

test: all
	EMU_CPU=68030 $(PYTHON) -W ignore test/run.py "$(abspath $(SPASM))" TASKMAN.PRG

clean:
	rm -rf build TASKMAN.PRG

.PHONY: all test clean
