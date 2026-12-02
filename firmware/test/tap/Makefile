# [AI-GENERATED: Claude Code]
# Suite for the software double-tap detector tap.c (ticket TAP-1T): host build + sim16 (16-bit int) build,
# each in two configurations: default TAP_* values, and non-default compile-time overrides (OVR).
#   make test                      test the real firmware/src implementation (needs avr-gcc + simavr for sim16)
#   make test IMPL_DIR=standin     prove the harness against the spec stand-in in standin/
#   make host IMPL_DIR=standin     host half only (no avr toolchain)
#   make test NHOST=8000           longer host random streams
ROOT := ../../..
include $(ROOT)/firmware/test/common.mk
IMPL_DIR ?= $(SRC_DIR)
SEED  ?= 1
NHOST ?= 4000
OVR_DEFS := -DTAP_THS=500 -DTAP_LIMIT=2 -DTAP_LATENCY=5 -DTAP_WINDOW=10
OVR_ARGS := --ths 500 --limit 2 --latency 5 --window 10
IMPL_SRC := $(IMPL_DIR)/tap.c
IMPL_HDR := $(wildcard $(IMPL_DIR)/*.h)
DEPS     := test_tap.c $(IMPL_SRC) $(IMPL_HDR) $(SIM16_SRC) $(SIM16_DIR)/sim16.h FORCE
.PHONY: test host sim16 selftest clean
test: selftest host sim16
host: build/test_tap_host build/test_tap_ovr_host
	./build/test_tap_host
	./build/test_tap_ovr_host
sim16: build/test_tap_avr.elf build/test_tap_ovr_avr.elf
	$(SIM16_RUN) build/test_tap_avr.elf 300
	$(SIM16_RUN) build/test_tap_ovr_avr.elf 300
selftest:
	$(PY) tap_ref.py --selftest
# generated vectors (default parameters and the override parameters)
build/def/vectors.h: gen_vectors.py tap_ref.py
	@mkdir -p build/def
	$(PY) gen_vectors.py --seed $(SEED) --nhost $(NHOST) > $@
build/ovr/vectors.h: gen_vectors.py tap_ref.py
	@mkdir -p build/ovr
	$(PY) gen_vectors.py --seed $(SEED) --nhost $(NHOST) $(OVR_ARGS) > $@
build/test_tap_host: build/def/vectors.h $(DEPS)
	$(HOST_CC) -iquote build/def $(HOST_CFLAGS) -o $@ test_tap.c $(IMPL_SRC) $(SIM16_SRC)
build/test_tap_ovr_host: build/ovr/vectors.h $(DEPS)
	$(HOST_CC) -iquote build/ovr $(HOST_CFLAGS) $(OVR_DEFS) -o $@ test_tap.c $(IMPL_SRC) $(SIM16_SRC)
build/test_tap_avr.elf: build/def/vectors.h $(DEPS)
	$(AVR_CC) -iquote build/def $(AVR_CFLAGS) -o $@ test_tap.c $(IMPL_SRC) $(SIM16_SRC)
build/test_tap_ovr_avr.elf: build/ovr/vectors.h $(DEPS)
	$(AVR_CC) -iquote build/ovr $(AVR_CFLAGS) $(OVR_DEFS) -o $@ test_tap.c $(IMPL_SRC) $(SIM16_SRC)
FORCE:
clean:
	rm -rf build
# [END AI-GENERATED]
