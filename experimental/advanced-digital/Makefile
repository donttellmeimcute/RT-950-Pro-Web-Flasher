# SPDX-License-Identifier: GPL-3.0-or-later
# Native qualification and waveform fixtures for the ARM DMA tests.
RF ?= third_party/radiofoundry
CORE := $(RF)/core
CC ?= cc
CFLAGS += -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -I$(CORE) -I$(RF)/hal -I$(RF)/drivers \
 -DCONFIG_AIR=1 -DCONFIG_DMR=1 -DCONFIG_DMR_TRUNK=1 -DCONFIG_DMR_TRUNK_TX=0 \
 -DCONFIG_NXDN=1 -DCONFIG_NXDN_SCRAMBLER=0 -DCONFIG_P25=1 -DCONFIG_P25_TRUNK=1 -DCONFIG_P25_PHASE2=1 \
 -DAIR_SOFTMODEM_NXDN_RX=1
FEC := $(wildcard $(CORE)/fec/*.c)
NXDN := $(CORE)/nxdn/nxdn_frame.c $(CORE)/nxdn/nxdn_rx.c $(CORE)/nxdn/nxdn_call.c
P25 := $(CORE)/p25/p25_unit.c $(CORE)/p25/p25_rx.c $(CORE)/p25/p25_call.c \
       $(CORE)/p25/p25_tsbk.c $(CORE)/p25/p25_follow.c $(wildcard $(CORE)/p25/p25p2*.c)
T3 := $(CORE)/dmr/trunk/t3_pdu.c $(CORE)/dmr/trunk/t3_sys.c $(CORE)/dmr/trunk/t3_plan.c \
      $(CORE)/dmr/trunk/t3_ms.c $(CORE)/dmr/call/dmr_lc.c $(CORE)/dmr/fec/dmrCach.c \
      $(CORE)/dmr/fec/dmrFec.c $(CORE)/dmr/fec/dmrSoftComb.c
AIR := $(CORE)/air/air_framer.c $(CORE)/air/air_softmodem.c $(CORE)/air/air_softmodem_tx.c
SOURCES := advanced_digital.c test_advanced_digital.c $(NXDN) $(P25) $(T3) $(AIR) $(FEC) $(CORE)/dmr/ambe/ambeFec.c
.PHONY: test clean
test: test_advanced_digital test_vectors
	./test_advanced_digital
test_advanced_digital: $(SOURCES) advanced_digital.h
	$(CC) $(CFLAGS) -UNDEBUG -o $@ $(SOURCES) -lm
clean:
	rm -f test_advanced_digital test_vectors

test_vectors: $(filter-out test_advanced_digital.c,$(SOURCES)) test_vectors.c advanced_digital.h
	$(CC) $(CFLAGS) -I$(RF)/tests/host -UNDEBUG -o $@ $(filter %.c,$^) -lm
