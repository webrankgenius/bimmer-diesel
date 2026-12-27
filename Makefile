# SPDX-License-Identifier: MPL-2.0
# Bimmer Diesel Monitor. Native application based on NBTFoundry/template.
SHELL := /bin/bash
.DEFAULT_GOAL := test
APP := bimmer-diesel
APP_VERSION ?= 0.3.0
APP_SEQ ?= 4
APP_KEY ?=
PUBLIC_KEY ?= release/developer-public.pem
BUILD_DIR := build
OBJ_DIR := $(BUILD_DIR)/obj
NBT_SDK_DIR ?= ../sdk
NBT_MGR_DIR ?= ../manager
NBT_SDK_BUILD_DIR := $(abspath $(BUILD_DIR))/sdk
PYTHON ?= python3
ZIG ?= zig
CXX ?= c++
include $(NBT_SDK_DIR)/nbt-sdk.mk

APP_SRC := $(sort $(wildcard src/*.cpp))
APP_INC := $(NBT_SDK_INC) $(NBT_SDK_UI_INC) -Isrc
APP_CXXFLAGS := -std=c++11 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti $(CXXFLAGS)
PORTABLE := src/model.cpp src/fuel.cpp src/fuel_input.cpp src/telemetry.cpp src/draw.cpp src/demo.cpp src/dashboard.cpp src/economy.cpp
HEADERS := $(wildcard src/*.hpp) src/font.inc release/icon.inc
TEST_FLAGS := $(APP_CXXFLAGS) -Isrc $(NBT_SDK_INC) -D_DARWIN_C_SOURCE -g -O1 -fno-omit-frame-pointer
DIAG_FILES := $(addprefix $(NBT_SDK_ROOT)/src/,clock.cpp diag_channel.cpp readers/diag_wire.cpp)
LAUNCH_FILES := $(DIAG_FILES) $(addprefix $(NBT_SDK_ROOT)/src/,lifecycle.cpp lifecycle_common.cpp log.cpp parse.cpp settings.cpp \
    bridge.cpp back_gesture.cpp car_data.cpp readers/controller_input.cpp readers/controller_wire.cpp \
    readers/gamepad_input.cpp readers/gamepad_wire.cpp readers/bridge_hold.cpp) $(NBT_SDK_ROOT)/ui/nav.cpp $(NBT_SDK_ROOT)/ui/frame.cpp
DEAD_STRIP := $(if $(filter Darwin,$(shell uname -s)),-Xlinker -dead_strip,-Xlinker --gc-sections)
TESTS := $(BUILD_DIR)/core-test $(BUILD_DIR)/bridge-test $(BUILD_DIR)/launch-test
NATIVE_APP := $(BUILD_DIR)/nbt-$(APP)-native
NATIVE_COMPILE = $(NBT_QNX_CXX) $(NBT_QNX_CXXFLAGS) $(NBT_QNX_SDK_INC) $(APP_INC) $(APP_CXXFLAGS)
NATIVE_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/native/%.o,$(APP_SRC))
PACKAGE := $(BUILD_DIR)/$(APP)-$(APP_VERSION).nbt
.PHONY: all test test-ubsan test-asan preview gallery check-preview native native-check \
        package verify notice notice-check vm-test host check-static-init
all: test native-check preview check-preview

$(BUILD_DIR):
	@mkdir -p $@

$(BUILD_DIR)/core-test: tests/core.cpp tests/fuel.cpp $(PORTABLE) src/decoder.cpp src/preferences.cpp src/fuel_store.cpp $(HEADERS) $(OBJ_DIR)/tests.stamp | $(BUILD_DIR)
	$(CXX) $(TEST_FLAGS) $(filter %.cpp,$^) -o $@

$(BUILD_DIR)/bridge-test: tests/bridge.cpp src/model.cpp src/fuel_input.cpp src/decoder.cpp src/reader.cpp $(DIAG_FILES) $(HEADERS) $(OBJ_DIR)/tests.stamp | $(BUILD_DIR)
	$(CXX) $(TEST_FLAGS) -pthread $(filter %.cpp,$^) -o $@

$(BUILD_DIR)/launch-test: $(APP_SRC) $(LAUNCH_FILES) $(HEADERS) tests/offscreen/nbt/ui/window.hpp $(OBJ_DIR)/tests.stamp | $(BUILD_DIR)
	$(CXX) -Itests/offscreen $(TEST_FLAGS) $(NBT_SDK_UI_INC) -I$(NBT_SDK_ROOT)/third_party/EGL-Registry/api \
		-ffunction-sections $(DEAD_STRIP) -pthread $(filter %.cpp,$^) -o $@

test: $(TESTS)
	UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(BUILD_DIR)/core-test
	UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(BUILD_DIR)/bridge-test
	UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(PYTHON) tests/launch.py

test-ubsan:
	+$(MAKE) CXXFLAGS="$(CXXFLAGS) -fsanitize=undefined,bounds" test

test-asan:
	+$(MAKE) CXXFLAGS="$(CXXFLAGS) -fsanitize=address,undefined" test

# Optional Linux / X11 rendering using the complete SDK.
host: $(NBT_SDK_UI_HOST_LIBS)
	$(CXX) $(APP_INC) $(APP_CXXFLAGS) $(APP_SRC) $^ $(LDFLAGS) $(NBT_SDK_HOST_LDLIBS) -o $(BUILD_DIR)/nbt-$(APP)-host

$(BUILD_DIR)/frames: tools/frames.cpp $(PORTABLE) $(HEADERS) | $(BUILD_DIR)
	$(CXX) $(APP_CXXFLAGS) -Isrc $(filter %.cpp,$^) -o $@

gallery: $(BUILD_DIR)/frames
	$(PYTHON) tools/gallery.py

$(BUILD_DIR)/preview.wasm: $(PORTABLE) preview/wasm.cpp $(HEADERS) | $(BUILD_DIR)
	ZIG_LOCAL_CACHE_DIR="$(abspath $(BUILD_DIR))/zig-local" ZIG_GLOBAL_CACHE_DIR="$(abspath $(BUILD_DIR))/zig-global" \
	$(ZIG) c++ -target wasm32-freestanding -O3 -std=c++11 -nostdlib -ffreestanding -fno-exceptions \
	    -fno-rtti -fno-builtin -fno-math-errno -Wl,--no-entry -Wl,--strip-all -Isrc $(filter %.cpp,$^) -o $@

preview/Bimmer-Diesel.html: $(BUILD_DIR)/preview.wasm preview/index.in.html tools/pack_preview.py
	$(PYTHON) tools/pack_preview.py

preview: preview/Bimmer-Diesel.html

check-preview: preview $(BUILD_DIR)/frames
	node tests/preview.js
	node tests/browser.js

$(OBJ_DIR)/native/%.o: %.cpp $(OBJ_DIR)/native.stamp
	@mkdir -p $(dir $@)
	$(NATIVE_COMPILE) -MMD -MP -c $< -o $@

$(NATIVE_APP)-unstripped: $(NATIVE_OBJS) $(NBT_SDK_UI_QNX_LIBS)
	$(call nbt_qnx_link,$@,$(filter %.o %.a,$^),$(NBT_SDK_QNX_LDLIBS))

$(NATIVE_APP): $(NATIVE_APP)-unstripped
	$(NBT_LLVM_BIN)/llvm-strip -o $@ $<

native: $(NATIVE_APP)
CAR_SYSROOT ?=
native-check: native
	$(PYTHON) tools/check_native.py "$(NBT_TOOLCHAIN)" $(NATIVE_APP) $(NATIVE_OBJS)
	@if test -d "$(CAR_SYSROOT)"; then \
		$(PYTHON) $(NBT_SDK_ROOT)/tools/check_qnx_imports.py --sysroot "$(CAR_SYSROOT)" \
			--readelf $(NBT_MOD_READELF) $(NATIVE_APP)-unstripped; \
	else echo "No physical vehicle sysroot supplied. Checked SDK imports only."; fi

check-static-init: native-check

# Requires a separately licensed QNX VM matching the SDK documentation.
vm-test: native-check
	@mkdir -p $(BUILD_DIR)/vm
	cp $(NATIVE_APP) $(BUILD_DIR)/vm/nbt-$(APP)
	QEMU_RUN_SECS=60 $(NBT_SDK_VM_RUN) \
		-c "NBT_LAUNCH=check NBT_DATA_DIR=/dev/shmem nbt-$(APP) &" -c "waitfor /none 10" \
		-c "slay -s TERM nbt-$(APP)" -c "waitfor /none 2" \
		-x 'ready, 1280x480' $(BUILD_DIR)/vm/nbt-$(APP)

package: native-check notice-check
	@test -f "$(APP_KEY)" || { echo "Set APP_KEY to the private RSA-3072 signing key path"; exit 1; }
	@test -f "$(NBT_MGR_DIR)/tools/package.py" || { echo "Check NBT_MGR_DIR"; exit 1; }
	@set -e; temp=$$(mktemp -d $(BUILD_DIR)/sign.XXXXXX); \
		$(PYTHON) $(NBT_MGR_DIR)/tools/package.py @release/package.args --version "$(APP_VERSION)" \
			--sequence "$(APP_SEQ)" --key "$(APP_KEY)" --output $$temp/signed.nbt $(NATIVE_APP); \
		$(PYTHON) tools/verify.py $$temp/signed.nbt "$(PUBLIC_KEY)" $(NATIVE_APP); \
		mv $$temp/signed.nbt $(PACKAGE); rmdir $$temp

verify:
	$(PYTHON) tools/verify.py $(PACKAGE) "$(PUBLIC_KEY)" $(NATIVE_APP)

notice:
	NBT_SDK_DIR=$(NBT_SDK_ROOT) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(PYTHON) tools/make_notice.py

ifneq ($(filter notice,$(MAKECMDGOALS)),)
notice-check: notice
endif
notice-check:
	NBT_SDK_DIR=$(NBT_SDK_ROOT) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(PYTHON) tools/make_notice.py --check

-include $(NATIVE_OBJS:.o=.d)
$(call nbt_stamp,$(OBJ_DIR)/native.stamp,$(NATIVE_COMPILE),,$(NBT_TOOLCHAIN)/VERSION)
$(call nbt_stamp,$(OBJ_DIR)/tests.stamp,$(TEST_FLAGS),$(CXX))
