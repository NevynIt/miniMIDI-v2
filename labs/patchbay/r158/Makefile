OUT ?= $(if $(wildcard inputs/tables.cpp),build,../build-r158)
FLAGS = -Wall -Wextra -Werror -fno-exceptions -fno-rtti
C17 = -std=c++17 $(FLAGS)
SAN = -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
HEADERS = adapters.hpp graph.hpp maps.hpp project.hpp
.PHONY: check sanitize
$(OUT):
	mkdir -p $@
$(OUT)/%: %.cpp $(HEADERS) Makefile | $(OUT)
	$(CXX) $(C17) -O2 $< -o $@
check: $(OUT)/maps_test $(OUT)/tests $(OUT)/example
	$(OUT)/maps_test
	$(OUT)/tests
	$(OUT)/example
sanitize: | $(OUT)
	$(CXX) $(C17) $(SAN) tests.cpp -o $(OUT)/tests-san
	$(OUT)/tests-san

# The staged handoff includes these exact generated inputs under inputs/.
INPUTS ?= $(if $(wildcard inputs/tables.cpp),inputs,$(OUT)/inputs)
USB = $(INPUTS)/usb-descriptors
FIXED = -std=c++20 $(FLAGS) -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DMM_STUDIO=1 -DMM_DUET=1 \
 -I$(INPUTS) -I$(USB) -I$(USB)/build/r79 -I$(INPUTS)/dsp-vm/r64 -I$(USB)/ensemble/dsp-vm/include
SRC = performance.cpp $(INPUTS)/tables.cpp
EMS ?= /opt/emsdk/upstream/emscripten
$(OUT)/inputs/tables.cpp: inputs.py | $(OUT)
	+python3 -B inputs.py $(OUT)/inputs
$(OUT)/performance: $(SRC) $(HEADERS) usb.hpp Makefile | $(OUT)
	$(CXX) $(FIXED) -O2 $(SRC) -o $@
$(OUT)/performance.js: $(SRC) $(HEADERS) usb.hpp Makefile | $(OUT)
	$(EMS)/em++ $(FIXED) -O2 -UNDEBUG -sENVIRONMENT=node -sWASM_ASYNC_COMPILATION=0 -sFILESYSTEM=0 $(SRC) -o $@
.PHONY: replay wasm verify
replay: $(OUT)/performance
	$(OUT)/performance > $(OUT)/replay.txt
	cat $(OUT)/replay.txt
wasm: replay $(OUT)/performance.js
	node $(OUT)/performance.js > $(OUT)/wasm.txt
	cmp $(OUT)/replay.txt $(OUT)/wasm.txt
verify: check replay $(OUT)/concert
	cmp results/replay.txt $(OUT)/replay.txt
	$(OUT)/concert > $(OUT)/concert.txt
	cmp results/concert.txt $(OUT)/concert.txt

R159 ?= $(if $(wildcard inputs/runtime/engine.cpp),inputs/runtime,/mnt/data/miniMIDI-parity/R159/runtime)
$(OUT)/engine.o: $(R159)/engine.cpp | $(OUT)
	$(CXX) $(FLAGS) -std=c++20 -O2 -c $< -o $@
$(OUT)/concert: concert.cpp $(HEADERS) rack_adapter.hpp $(OUT)/engine.o Makefile
	$(CXX) $(C17) -O2 -I$(R159) concert.cpp $(OUT)/engine.o -o $@
.PHONY: concert
concert: $(OUT)/concert
	$(OUT)/concert

.PHONY: arm full-sanitize
arm: | $(OUT)
	@set -e; arm-none-eabi-g++ -dumpfullversion; for cpu in cortex-m0plus cortex-m33; do \
	 obj="$(OUT)/$$cpu"; \
	 arm-none-eabi-g++ $(C17) -mcpu=$$cpu -mthumb -mfloat-abi=soft -ffreestanding -Os -fstack-usage -c footprint.cpp -o $$obj.o; \
	 arm-none-eabi-size $$obj.o; \
	 arm-none-eabi-nm -S --radix=d $$obj.o | grep -E ' (buffers|patchbay|section|staged|decoder)$$'; \
	 sort -t "$$(printf '\t')" -k2nr $$obj.su | head -3; \
	done
full-sanitize: sanitize $(SRC)
	$(CXX) $(FIXED) $(SAN) $(SRC) -o $(OUT)/performance-san
	$(OUT)/performance-san
	$(CXX) $(FLAGS) -std=c++20 $(SAN) -c $(R159)/engine.cpp -o $(OUT)/engine-san.o
	$(CXX) $(C17) $(SAN) -I$(R159) concert.cpp $(OUT)/engine-san.o -o $(OUT)/concert-san
	$(OUT)/concert-san
