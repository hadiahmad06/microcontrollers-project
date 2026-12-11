# [AI-GENERATED: Claude Code]
# Suite for mpu6050.c (ticket MPU-1T): fake MPU6050 + driver tests, host build and sim16 (16-bit int).
#   make test                       test the real firmware/src implementation
#   make test IMPL_DIR=standin      prove the harness against the spec stand-in in standin/
#   make build/test_mpu6050_host IMPL_DIR=standin && ./build/test_mpu6050_host   (host half only)
ROOT := ../../..
include $(ROOT)/firmware/test/common.mk
IMPL_DIR ?= $(SRC_DIR)
IMPL_SRC := $(IMPL_DIR)/mpu6050.c
IMPL_HDR := $(wildcard $(IMPL_DIR)/*.h)
TEST_SRC := test_mpu6050.c fake_mpu6050.c
TEST_HDR := fake_mpu6050.h
.PHONY: test host clean FORCE
test: build/test_mpu6050_host build/test_mpu6050_avr.elf
	@echo "== host (32-bit int) =="
	./build/test_mpu6050_host
	@echo "== sim16 (16-bit int, simavr) =="
	$(SIM16_RUN) build/test_mpu6050_avr.elf 120
	@echo "mpu6050 suite PASS"
# FORCE: IMPL_DIR may change between runs without any file getting newer.
# host half only (no avr-gcc/simavr): `make host`
host: build/test_mpu6050_host
	./build/test_mpu6050_host
	@echo "mpu6050 host PASS"

build/test_mpu6050_host: $(TEST_SRC) $(TEST_HDR) $(IMPL_SRC) $(IMPL_HDR) $(SIM16_SRC) $(SIM16_DIR)/sim16.h FORCE
	@mkdir -p build
	$(HOST_CC) $(HOST_CFLAGS) -o $@ $(TEST_SRC) $(IMPL_SRC) $(SIM16_SRC)
build/test_mpu6050_avr.elf: $(TEST_SRC) $(TEST_HDR) $(IMPL_SRC) $(IMPL_HDR) $(SIM16_SRC) $(SIM16_DIR)/sim16.h FORCE
	@mkdir -p build
	$(AVR_CC) $(AVR_CFLAGS) -o $@ $(TEST_SRC) $(IMPL_SRC) $(SIM16_SRC)
FORCE:
clean:
	rm -rf build
# [END AI-GENERATED]
