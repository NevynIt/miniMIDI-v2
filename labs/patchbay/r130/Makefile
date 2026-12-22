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
$(OUT)/native: $(OUT)/.inputs $(HEADERS) render.cpp
	$(CXX) $(LIVE) -O2 render.cpp $(SRC) -o $@
$(OUT)/reflections.wasm: $(OUT)/.inputs $(HEADERS) render.cpp
	$(EMS)/em++ $(LIVE) -DNDEBUG -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 \
		-sSTACK_SIZE=524288 -sINITIAL_MEMORY=2097152 render.cpp $(SRC) -o $@
.PHONY: builds
builds: $(OUT)/native $(OUT)/reflections.wasm
.PHONY: replay objects arm sanitize
replay: builds
	node verify.mjs
	for name in takes signals trace; do cmp results/$$name.csv $(OUT)/results/$$name.csv || exit 1; done
	cmp results/score.csv $(OUT)/score.csv
objects: $(OUT)/.lanes
	bash arm.sh $(FLAGS)
arm: objects
	cmp results/arm.csv $(OUT)/arm.csv
check: replay arm
sanitize: $(OUT)/.inputs
	$(CXX) -std=c++17 $(FLAGS) $(SAN) probe.cpp -o $(OUT)/probe-san
	$(OUT)/probe-san > $(OUT)/san.csv
	cmp results/probe.csv $(OUT)/san.csv
	$(CXX) $(LIVE) $(SAN) render.cpp $(SRC) -o $(OUT)/live-san
	for t in 0 1 2 3; do test ! -e /tmp/minimidi-watch-20261219/STOP && $(OUT)/live-san $$t >/dev/null || exit 1; done
.PHONY: page browser publish
page: replay
	python3 -B bundle.py
browser: page
	node browser.cjs
publish: page
	mkdir -p ../web/r130 ../dist/r130
	cp $(OUT)/Reflections.html ../web/r130/index.html
	cp $(OUT)/Reflections.html ../dist/r130/.index.tmp
	mv ../dist/r130/.index.tmp ../dist/r130/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py
