# [AI-GENERATED: Claude Code]
# Suite for the gravity-aligned gesture frame frame.c (CONTRACTS C8), host build only (as the imu suite).
#   make test            physical checks on the Python twin (tools/frame_ref.py), then C vs Python bit-exact
#   make test SEED=5     other random vectors
ROOT := ../../..
include $(ROOT)/firmware/test/common.mk
SEED ?= 1
SRCS := test_frame.c $(SRC_DIR)/frame.c $(SRC_DIR)/imu_fusion.c $(SRC_DIR)/features.c
.PHONY: test glue clean FORCE
test: build/test_frame_host glue
	./build/test_frame_host
# gesture.c with the frame path on (default) and in the bring-up build: compile check only (-Werror)
glue:
	$(HOST_CC) $(HOST_CFLAGS) -fsyntax-only $(SRC_DIR)/gesture.c
	$(HOST_CC) $(HOST_CFLAGS) -DGESTURE_BRINGUP_SAMPLES=1 -fsyntax-only $(SRC_DIR)/gesture.c
build/vectors.h: gen_vectors.py $(ROOT)/tools/frame_ref.py $(ROOT)/firmware/test/imu/imu_ref.py
	@mkdir -p build
	$(PY) gen_vectors.py --seed $(SEED) > $@
build/test_frame_host: build/vectors.h $(SRCS) FORCE
	$(HOST_CC) -iquote build $(HOST_CFLAGS) -o $@ $(SRCS)
FORCE:
clean:
	rm -rf build
# [END AI-GENERATED]
