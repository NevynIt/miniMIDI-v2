.PHONY: serve check assets legacy bundle check-hosted check-sound
EMS ?= /opt/emsdk/upstream/emscripten
export PATH := $(PATH):$(EMS)
DSP := ../dsp-vm
SEQ := ../sequencer
CORE := $(addprefix $(DSP)/src/,program.cpp native.cpp vm.cpp rack.cpp package.cpp)
RACKS := $(wildcard $(DSP)/examples/*.rack) $(DSP)/studio/glass.rack
SEQSRC := $(addprefix $(SEQ)/src/,editor.cpp player.cpp transport.cpp record.cpp lab.cpp) $(SEQ)/examples/grooves.cpp
FLAGS := -std=c++20 -O3 -ffp-contract=off -I$(DSP)/include -Ibuild/compiler -Ibuild -I../patchbay/studio -I$(SEQ)/pico -I../usb-descriptors/engine/duet/vm/src -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_NATIVE_CHAIN=1 -DDSP_CORE_ONLY=1 -DDSP_PHASE_BITS=32 -DDSP_FM_ROUND=1 -DDSP_FM_WEIGHT_BITS=15

assets: web/lib/audio.wasm web/lib/engine.js
	python3 tools/pages.py

bundle: assets
	python3 tools/bundle.py

.PHONY: rehearsal stack patch-views stage check-stage replay check-replay join check-join
stack:
	$(MAKE) -C r21 all

rehearsal:
	$(MAKE) -C r48 bundle

patch-views:
	$(MAKE) -C r89 bundle

.PHONY: crossing check-crossing
crossing:
	cd r164 && bash cross.sh wasm && python3 web/bundle.py
	mkdir -p build/r164
	cp r164/build/Crossing.html build/r164/

check-crossing:
	cd r164 && bash check.sh web && python3 web/bundle.py && node web/test.cjs

join:
	bash r145/build.sh
	node r145/prove.mjs | diff -u r145/results/fixture.json -
	python3 r145/bundle.py

check-join: join
	node r145/review.test.mjs
	node r145/browser.cjs

replay:
	bash r108/build.sh
	node r108/compare.mjs
	python3 r108/bundle.py

check-replay: replay
	bash r108/board.sh
	node r108/browser.cjs

stage:
	bash r116/engine.sh
	python3 r116/bundle.py

check-stage: stage
	bash r116/native/check.sh
	node r116/midi.test.mjs
	node r116/play.test.mjs | diff -u r116/results/play.json -
	node r116/browser.cjs

serve: assets stack rehearsal patch-views stage replay join crossing
	$(MAKE) -C r11 build
	node build/r11/hosted.mjs

check-sound: assets stack rehearsal patch-views stage replay join crossing
	$(MAKE) -C r11 build
	node tests/sound.cjs

check-hosted: assets stack rehearsal patch-views stage replay join crossing
	$(MAKE) -C r11 build
	cd build/r11 && node hosted-test.cjs
	cd r48 && node browser.cjs --hosted
	cd r89 && node browser.cjs --hosted
	node r116/browser.cjs --hosted
	node r108/browser.cjs --hosted
	node r145/browser.cjs --hosted

web/lib:
	mkdir -p $@

build/compiler/cli: Makefile $(CORE) $(DSP)/src/cli.cpp $(wildcard $(DSP)/include/dsp/*.hpp) $(DSP)/CMakeLists.txt
	cmake -G Ninja -S $(DSP) -B build/compiler -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16
	cmake --build build/compiler --target cli --parallel 4

build/bank.hpp web/lib/bank.js &: tools/instruments.py build/compiler/cli $(RACKS) | web/lib
	python3 tools/instruments.py

web/lib/audio.wasm: Makefile src/audio.cpp build/bank.hpp web/lib/bank.js $(CORE) ../patchbay/studio/mixer.hpp $(SEQ)/pico/kit.hpp ../usb-descriptors/engine/duet/vm/src/space.hpp | web/lib
	em++ $(FLAGS) $(CORE) src/audio.cpp --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sSTACK_SIZE=524288 -sINITIAL_MEMORY=16777216 -o $@

web/lib/engine.js: Makefile $(SEQSRC) $(wildcard $(SEQ)/include/mini/*.hpp $(SEQ)/include/mini/detail/*.hpp) | web/lib
	em++ -std=c++17 -I$(SEQ)/include -I$(SEQ)/examples $(SEQSRC) -O3 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createSequencer -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall -sALLOW_MEMORY_GROWTH=1 -o $@

check: assets
	node tests/audio.cjs
	node tests/rig.cjs
	xvfb-run -a node tests/background.cjs 2>build/background.log || { tail -20 build/background.log; exit 1; }

legacy:
	mkdir -p build
	node tests/router.cjs
	node tests/browser.cjs
	xvfb-run -a node tests/timing.cjs 2>build/chromium.log || { tail -20 build/chromium.log; exit 1; }
	xvfb-run -a node tests/timing.cjs --render 2>build/render.log || { tail -20 build/render.log; exit 1; }
