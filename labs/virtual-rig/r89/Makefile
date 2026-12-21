OUT := ../build/r89
EMS ?= /opt/emsdk/upstream/emscripten
FLAGS := -std=c++17 -Wall -Wextra -Werror -DPATCHBAY_FIXED16=1 -fno-exceptions -fno-rtti \
         -I../../patchbay/include -I../r48 -I../build/r48 -I$(OUT)
SOURCES := rig.cpp ../../patchbay/src/engine.cpp
CORE := $(SOURCES) rig.hpp ../../patchbay/include/patchbay/engine.hpp ../r48/ownership.hpp \
        ../r48/instrument.hpp ../build/r48/tone.inc $(OUT)/score.inc Makefile
.PHONY: bundle pin verify record check arm sanitize browser clean

bundle: $(OUT)/Patch-views.html

pin:
	python3 -B inputs.py

../build/r48/tone.inc: ../r48/tone.py
	mkdir -p ../build/r48
	cd ../r48 && python3 -B tone.py

$(OUT)/score.inc: inputs.py pc.json | pin
	test -s $@

$(OUT)/native: $(CORE) native.cpp | pin
	$(CXX) $(FLAGS) -O2 $(SOURCES) native.cpp -o $@

$(OUT)/rig.wasm: $(CORE) interface.cpp | pin
	$(EMS)/em++ $(FLAGS) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 \
	    -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144 $(SOURCES) interface.cpp -o $@

$(OUT)/Patch-views.html: $(OUT)/rig.wasm index.html style.css host.mjs view.mjs ../web/three/sound.js ../web/three/sound.css bundle.py results/report.json $(wildcard ../../sequencer/web/fonts/*)
	python3 -B bundle.py

verify record: $(OUT)/native $(OUT)/rig.wasm
	node check.mjs $@

browser: bundle
	node browser.cjs

check: verify browser

sanitize: $(CORE) native.cpp | pin
	$(CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie $(SOURCES) native.cpp -o $(OUT)/sanitize
	$(OUT)/sanitize
	for n in 0 1 2 3; do $(OUT)/sanitize 32 $$n >/dev/null || exit 1; done

arm: $(CORE) firmware.cpp CMakeLists.txt | pin
	for board in pico2 pico; do \
	  cmake -G Ninja -B $(OUT)/$$board -DPICO_BOARD=$$board -DPICO_NO_PICOTOOL=1 -DCMAKE_BUILD_TYPE=MinSizeRel . && \
	  cmake --build $(OUT)/$$board -j2 && \
	  arm-none-eabi-size $(OUT)/$$board/patch_views.elf || exit 1; \
	done
	python3 -B memory.py

clean:
	rm -rf $(OUT)
