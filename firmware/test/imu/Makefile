# [AI-GENERATED: Claude Code]
# Suite for the integer complementary filter imu_fusion.c (ticket IMU-1T), host build only.
# The sim16 (avr-gcc/simavr, 16-bit int) half used by other suites is NOT included here: the vector set is ~5 MB of
# const data (far beyond the 8 KB RAM of the AVR stand-in) and avr-gcc is not installed on every machine.
# The spec fixes every arithmetic type (int32_t), so the host build with -Wconversion is the relevant check; the
# real-target gate (G3, MPLAB simulator) is still required.
#   make test                       test firmware/src/imu_fusion.c
#   make test IMPL_DIR=standin      prove the harness against the spec stand-in in standin/
#   make test SEED=5                different random vectors
ROOT := ../../..
include $(ROOT)/firmware/test/common.mk
IMPL_DIR ?= $(SRC_DIR)
SEED  ?= 1
IMPL_SRC := $(IMPL_DIR)/imu_fusion.c
IMPL_HDR := $(wildcard $(IMPL_DIR)/*.h)
.PHONY: test host selftest clean FORCE
test: selftest host
host: build/test_imu_host
	./build/test_imu_host
selftest:
	$(PY) imu_ref.py --selftest
build/vectors.h: gen_vectors.py imu_ref.py
	@mkdir -p build
	$(PY) gen_vectors.py --seed $(SEED) > $@
build/test_imu_host: build/vectors.h test_imu.c $(IMPL_SRC) $(IMPL_HDR) FORCE
	$(HOST_CC) -iquote build $(HOST_CFLAGS) -o $@ test_imu.c $(IMPL_SRC)
FORCE:
clean:
	rm -rf build
# [END AI-GENERATED]
