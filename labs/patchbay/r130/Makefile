OUT := ../build-r130
LABS := $(OUT)/labs
APC := $(LABS)/apc-emulator
EMS ?= /opt/emsdk/upstream/emscripten
FLAGS := -Wall -Wextra -Werror -fno-exceptions -fno-rtti -I$(LABS)/audio-buffers/r120 -I$(LABS)/dsp-vm/r119 -I$(LABS)/patchbay/r117
LIVE := -std=c++20 $(FLAGS) -DAPC_LIVE_SAMPLES=1 -DPATCHBAY_FIXED16=1 -I$(OUT) -I$(APC)/performance -I$(APC)/build/r101 -I$(LABS)/patchbay/include -I$(LABS)/sequencer/include
SRC := $(LABS)/patchbay/src/engine.cpp $(addprefix $(LABS)/sequencer/src/,editor.cpp player.cpp transport.cpp record.cpp)
SAN := -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
HEADERS := rig.hpp reflections.hpp Makefile
.PHONY: all probe check
all: check
$(OUT)/.lanes: inputs.sh
	bash inputs.sh lanes
$(OUT)/.inputs: $(OUT)/.lanes score.py
	bash inputs.sh full
$(OUT)/probe: $(OUT)/.lanes $(HEADERS) probe.hpp probe.cpp
	$(CXX) -std=c++17 $(FLAGS) -O2 probe.cpp -o $@
probe: $(OUT)/probe
	$(OUT)/probe > $(OUT)/probe.csv
	cmp results/probe.csv $(OUT)/probe.csv
	cat $(OUT)/probe.csv
check: probe
