CXX ?= g++
EMS ?= /opt/emsdk/upstream/emscripten
export PATH := $(PATH):$(EMS)
CXXFLAGS := -Iinclude -std=c++17 -Wall -Wextra -Wpedantic -O2
CORE := src/editor.cpp src/player.cpp src/transport.cpp src/record.cpp
HEADERS := $(wildcard include/mini/*.hpp include/mini/detail/*.hpp src/*.hpp examples/*.hpp)
.PHONY: all test check sanitize native web serve pico bench
all: native web
build:
	mkdir -p build
build/check: $(CORE) tests/check.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@
test: build/check
	./build/check
sanitize: | build
	$(CXX) $(CXXFLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) tests/check.cpp -o build/sanitize
	./build/sanitize

ADAPTER := $(CORE) src/lab.cpp examples/grooves.cpp
PROJECT := studio/project.hpp r04/project.hpp r04/desktop.hpp
native: build/replay build/check
build/replay: $(ADAPTER) $(HEADERS) $(PROJECT) examples/grooves.hpp | build
	$(CXX) $(CXXFLAGS) -Iexamples $(ADAPTER) -o $@
build/engine.js: $(ADAPTER) $(HEADERS) $(PROJECT) examples/grooves.hpp | build
	em++ $(CXXFLAGS) -Iexamples $(ADAPTER) -O3 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createSequencer -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall -sSTACK_SIZE=524288 -sALLOW_MEMORY_GROWTH=1 -o $@
web: build/engine.js rehearsal demo-pages $(if $(wildcard build/r47/player.js),r47-bundle) $(if $(wildcard build/r83/metrics.json),r83-bundle) $(if $(wildcard build/r92/memory.js),r92-bundle) $(if $(wildcard build/r106/r105/live.js),r106-bundle) $(if $(wildcard build/r125/answer.js),r125-bundle) $(if $(wildcard build/r141/reel.js),r141-bundle)
	python3 tools/web.py
# Refresh existing browser builds without touching firmware or native tools.
.PHONY: demo-pages refresh-web sound-check
demo-pages: build/engine.js
	python3 tests/jump.py --build
	python3 r04/page.py --build
	$(if $(wildcard build/r24/player.js),python3 r24/page.py --build)
	$(if $(wildcard build/r25/print.wasm),python3 r25/page.py --build)
refresh-web: demo-pages $(if $(wildcard build/r106/r105/live.js),r106-bundle) $(if $(wildcard build/r125/answer.js),r125-bundle) $(if $(wildcard build/r141/reel.js),r141-bundle)
	python3 r47/page.py --build
	python3 r83/page.py --build
	python3 r92/page.py --build
	python3 tools/board.py --rehearsal
	python3 tools/web.py
sound-check: refresh-web
	$(PY_BROWSER) tests/sound.py
serve: web
	python3 -m http.server 8110 --bind 0.0.0.0 --directory dist

pico:
	bash tools/pico.sh

LUA_DIR := build/lua-5.4.8/src
build/lua-5.4.8/src/liblua.a: ../lua-runtime/vendor/lua-5.4.8.tar.gz | build
	tar -xzf $< -C build
	$(MAKE) -C $(LUA_DIR) liblua.a
.PHONY: neighbours parity browser
neighbours: $(LUA_DIR)/liblua.a
	cmake -S ../dsp-vm -B build/prism -DCMAKE_BUILD_TYPE=Release
	cmake --build build/prism --target dsp --parallel 4
	$(CXX) $(CXXFLAGS) -std=c++20 -ffp-contract=off -I../dsp-vm/include -Ibuild/prism -I$(LUA_DIR) -DDSP_FIXED=0 -DDSP_NATIVE_CHAIN=1 -DDSP_PHASE_BITS=32 -DDSP_PRECISION=32 $(CORE) examples/jam.cpp build/prism/libdsp.a $< -lm -o build/jam
	./build/jam
	sha256sum build/prism.f32
parity: build/replay build/engine.js
	node tests/parity.cjs
PY_BROWSER ?= $(if $(wildcard /opt/browser-venv/bin/python),/opt/browser-venv/bin/python,python3)
.PHONY: jump jump-trace jump-listen
jump-trace: build/replay build/engine.js
	node tests/jump.cjs
jump: test jump-trace
	$(PY_BROWSER) tests/jump.py
jump-listen: jump
	ffmpeg -loglevel error -y -i build/r03/straight.wav -i build/r03/exact.wav \
	  -filter_complex "[0:a]atrim=start=14,asetpts=PTS-STARTPTS[a];[a][1:a]concat=n=2:v=0:a=1,volume=4dB" \
	  -codec:a libmp3lame -b:a 160k build/r03/two-landings.mp3
browser: web
	$(PY_BROWSER) tests/browser.py
check: test parity jump browser night-train score-page
	python3 tools/check_uf2.py
build/bench: $(CORE) tests/bench.cpp examples/grooves.cpp examples/grooves.hpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -Iexamples $(filter %.cpp,$^) -o $@
bench: build/bench
	./build/bench

# Override SCORE_ROOT with the integrator's read-only reduced C++ snapshot.
SCORE_ROOT ?= .
.PHONY: score-test
score-test: | build
	$(CXX) -O2 -Wall -Wextra -Wpedantic -std=c++17 -I$(SCORE_ROOT)/include -I$(SCORE_ROOT)/examples tests/score.cpp $(addprefix $(SCORE_ROOT)/,$(CORE)) $(SCORE_ROOT)/examples/grooves.cpp -o build/score
	./build/score
.PHONY: score-page
score-page: score-test
	$(PY_BROWSER) tests/score_page.py $(SCORE_SHELL)

USB_LAB := ../usb-descriptors
AUDIO_FLAGS := -std=c++20 -ffp-contract=off -Ipico -Iexamples -Iensemble -Ibuild/voice/build -I$(USB_LAB)/src -I$(USB_LAB)/dsp-vm/include -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_CORE_ONLY=1
.PHONY: performance sound
sound: | build
	python3 tools/sound.py
performance: sound
	$(CXX) $(CXXFLAGS) $(AUDIO_FLAGS) $(CORE) examples/grooves.cpp tests/performance.cpp $(USB_LAB)/dsp-vm/src/native.cpp -o build/performance
	./build/performance

.PHONY: night-train
night-train: performance rehearsal
	python3 tools/board.py
	$(PY_BROWSER) tests/night_train.py
	node tests/rehearse.cjs
	$(PY_BROWSER) tests/rehearse.py

.PHONY: rehearsal
build/train.wasm: $(CORE) examples/grooves.cpp examples/train.cpp $(HEADERS) $(wildcard pico/*.hpp) ensemble/editor.hpp $(USB_LAB)/src/studio.hpp $(USB_LAB)/src/audio.hpp $(USB_LAB)/dsp-vm/examples/keys.rack $(USB_LAB)/dsp-vm/src/native.cpp | sound
	em++ $(CXXFLAGS) $(AUDIO_FLAGS) $(filter %.cpp,$^) -O3 --no-entry -sSTANDALONE_WASM=1 -sEXPORTED_FUNCTIONS=_start_train,_request_train,_render_train -o $@
rehearsal: build/train.wasm
	python3 tools/board.py --rehearsal

# R04 uses text-only destinations. No dependency on an audio engine or hardware.
.PHONY: cues cues-sanitize
build/r04:
	mkdir -p $@
build/r04/check: $(CORE) r04/check.cpp $(HEADERS) $(PROJECT) | build/r04
	$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@
cues: build/r04/check
	./build/r04/check
cues-sanitize: | build/r04
	$(CXX) $(CXXFLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) r04/check.cpp -o build/r04/sanitize
	./build/r04/sanitize

.PHONY: r04 r04-trace r04-arm
r04-trace: cues build/replay build/engine.js
	node r04/check.cjs
r04: r04-trace
	$(PY_BROWSER) r04/page.py
r04-arm:
	bash r04/arm.sh

# R24 · retrospective capture. Memory destinations only.
.PHONY: r24 r24-trace r24-sanitize r24-arm
build/r24:
	mkdir -p $@
build/r24/inputs.hpp: r24/prepare.py r04/fixtures/switch.sqc r24/fixtures/sweep.csv | build/r24
	python3 r24/prepare.py
R24_CORE := $(CORE) r24/engine.cpp r24/rack.hpp $(HEADERS) $(PROJECT) build/r24/inputs.hpp
build/r24/run: $(R24_CORE)
	$(CXX) $(CXXFLAGS) -Ibuild/r24 $(filter %.cpp,$^) -o $@
build/r24/player.js: $(R24_CORE)
	em++ $(CXXFLAGS) -Ibuild/r24 $(filter %.cpp,$^) -O3 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createHistory -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall -sSTACK_SIZE=524288 -sALLOW_MEMORY_GROWTH=1 -o $@
build/r24/check: $(CORE) r24/check.cpp $(HEADERS) | build/r24
	$(CXX) $(CXXFLAGS) $(filter %.cpp,$^) -o $@
r24-trace: build/r24/run build/r24/player.js build/r24/check build/replay build/engine.js
	./build/r24/check
	node r24/check.cjs
r24: r24-trace
	$(PY_BROWSER) r24/page.py
r24-sanitize: build/r24/inputs.hpp
	$(CXX) $(CXXFLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) r24/check.cpp -o build/r24/sanitize
	./build/r24/sanitize
	$(CXX) $(CXXFLAGS) -Ibuild/r24 -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) r24/engine.cpp -o build/r24/sanitize-run
	R24_RUN=build/r24/sanitize-run node r24/check.cjs
r24-arm:
	bash r24/arm.sh

# R25 · Offline Afterimage print. No transport loop, browser server or audio output.
.PHONY: r25 r25-trace r25-sanitize r25-pack
build/r25/score.hpp: r25/prepare.py r24/fixtures/start.json r24/fixtures/take.csv r24/fixtures/trace.csv
	python3 r25/prepare.py
R25_INPUT := r25/render.cpp r25/sound.hpp build/r25/score.hpp r24/rack.hpp $(HEADERS)
R25_FLAGS := $(CXXFLAGS) -O3 -ffp-contract=off -fno-fast-math -Ibuild/r25 -Ir24
build/r25/print: $(R25_INPUT)
	$(CXX) $(R25_FLAGS) $< -o $@
build/r25/print.wasm: $(R25_INPUT)
	em++ $(R25_FLAGS) $< --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 \
	  -sEXPORTED_FUNCTIONS=_start_print,_print_block,_print_trace,_print_rows,_print_bytes -o $@
r25-trace: build/r25/print build/r25/print.wasm
	node r25/check.cjs
r25: r25-trace
	$(PY_BROWSER) r25/page.py
r25-pack: r25
	python3 r25/package.py
r25-sanitize: build/r25/score.hpp
	$(CXX) $(R25_FLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer r25/render.cpp -o build/r25/sanitize
	build/r25/sanitize 0 48 > /dev/null
	build/r25/sanitize 1 127 > /dev/null

# R47 · one headless player with a host-only command and presentation adapter.
.PHONY: r47 r47-trace r47-page r47-arm r47-sanitize r47-settings
build/r47/score.hpp: r47/prepare.mjs
	node r47/prepare.mjs
R47_SRC := r47/driver.cpp $(CORE) r47/night.hpp build/r47/score.hpp $(HEADERS) $(PROJECT)
build/r47/run: $(R47_SRC)
	$(CXX) $(CXXFLAGS) -Ibuild/r47 $(filter %.cpp,$^) -o $@
build/r47/player.js: $(R47_SRC)
	em++ $(CXXFLAGS) -Ibuild/r47 $(filter %.cpp,$^) -O3 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createNight -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall -sSTACK_SIZE=524288 -sALLOW_MEMORY_GROWTH=1 -o $@
build/r47/console: r47/console.cpp $(CORE) $(HEADERS) $(PROJECT) $(LUA_DIR)/liblua.a r47/night.hpp build/r47/score.hpp
	$(CXX) $(CXXFLAGS) -Ibuild/r47 -I$(LUA_DIR) $(filter %.cpp,$^) $(LUA_DIR)/liblua.a -lm -o $@
r47-settings: build/r47/console
	build/r47/console >build/r47/settings.jsonl
r47-trace: build/r47/run build/r47/player.js r47-settings
	node r47/check.mjs
r47-page: r47-trace build/engine.js
	$(PY_BROWSER) r47/page.py
	python3 tools/web.py
.PHONY: r47-bundle
r47-bundle: build/r47/player.js
	python3 r47/page.py --build
r47: r47-page r47-arm
r47-arm: build/r47/score.hpp
	bash r47/arm.sh
r47-sanitize: build/r47/player.js r47-settings
	$(CXX) $(CXXFLAGS) -Ibuild/r47 -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(CORE) r47/driver.cpp -o build/r47/asan
	R47_RUN=build/r47/asan node r47/check.mjs

# R83 compares saved SRAM captures. No flash, serial or probe actions.
.PHONY: r83 r83-trace r83-bundle
r83-trace:
	bash r83/build.sh
	node r83/reference.mjs
	python3 -B r83/evidence.py
	node r83/sampler.mjs
r83-bundle:
	python3 r83/page.py --build
r83: r83-trace build/engine.js
	$(PY_BROWSER) r83/page.py
	python3 r47/page.py --build
	python3 tools/web.py

# R92 replays synthetic short messages with the pinned R06 Patchbay.
.PHONY: r92 r92-trace r92-arm r92-sanitize r92-bundle
build/r92/pinned: r92/pin.py | build
	python3 $<
	touch $@
R92_FLAGS := -Ir92 -Ibuild/r92/include -DPATCHBAY_FIXED16=1
R92_CORE := $(CORE) build/r92/src/engine.cpp
R92_DEPS := $(HEADERS) $(CORE) r92/score.hpp r92/relay.hpp build/r92/pinned
build/r92/run: $(R92_DEPS) r92/driver.cpp
	$(CXX) $(CXXFLAGS) $(R92_FLAGS) $(R92_CORE) r92/driver.cpp -o $@
build/r92/check: $(R92_DEPS) r92/check.cpp
	$(CXX) $(CXXFLAGS) $(R92_FLAGS) $(R92_CORE) r92/check.cpp -o $@
build/r92/memory.js: $(R92_DEPS) r92/driver.cpp
	em++ $(CXXFLAGS) $(R92_FLAGS) $(R92_CORE) r92/driver.cpp -O3 --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createMemory -sFILESYSTEM=0 -sSINGLE_FILE=1 -sENVIRONMENT=web,node -sEXPORTED_RUNTIME_METHODS=ccall -sSTACK_SIZE=524288 -o $@
build/r92/firmware-test: $(R92_DEPS) r92/firmware.cpp
	$(CXX) $(CXXFLAGS) $(R92_FLAGS) $(R92_CORE) r92/firmware.cpp -o $@
r92-trace: build/r92/check build/r92/run build/r92/memory.js build/r92/firmware-test
	./build/r92/firmware-test
	./build/r92/check
	node r92/check.cjs
r92-arm: build/r92/pinned
	bash r92/arm.sh
r92-sanitize: build/r92/pinned build/r92/memory.js
	$(CXX) $(CXXFLAGS) $(R92_FLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(R92_CORE) r92/check.cpp -o build/r92/sanitize
	./build/r92/sanitize
	$(CXX) $(CXXFLAGS) $(R92_FLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer $(R92_CORE) r92/driver.cpp -o build/r92/sanitize-run
	R92_RUN=build/r92/sanitize-run node r92/check.cjs
r92-bundle: build/r92/memory.js
	python3 r92/page.py --build
r92: r92-trace r92-arm build/engine.js
	$(PY_BROWSER) r92/page.py
	python3 tools/web.py

# R106 · Two bars clear. Pinned Live player, no hardware or sound devices.
.PHONY: r106-trace r106-sanitize
r106-trace:
	bash r106/build.sh
	node r106/check.cjs
	bash r106/portable.sh
r106-sanitize:
	bash r106/build.sh sanitize
	node r106/check.cjs --sanitize

.PHONY: r106 r106-bundle
r106-bundle:
	python3 r106/page.py --install
r106: r106-trace build/engine.js
	python3 r106/page.py
	$(PY_BROWSER) r106/test_page.py
	python3 r106/page.py --install
	python3 tools/web.py

.PHONY: r125 r125-trace r125-sanitize r125-bundle
r125-trace:
	bash r125/canon.sh
	bash r125/build.sh
	node r125/check.cjs --chords
r125-sanitize: r125-trace
	bash r125/build.sh sanitize
	node r125/check.cjs --sanitize
r125-bundle: build/r125/canon/0-A.out
	python3 r125/page.py --install
build/r125/canon/0-A.out: r125/canon.hpp r125/canon.sh r125/check_canon.py
	bash r125/canon.sh
r125: r125-trace build/engine.js
	python3 r125/page.py
	$(PY_BROWSER) r125/test_page.py
	python3 r125/page.py --install
	python3 tools/web.py

.PHONY: r141 r141-trace r141-sanitize r141-bundle
r141-trace: build/r25/score.hpp
	bash r141/build.sh
r141-sanitize: build/r25/score.hpp
	bash r141/build.sh sanitize
r141-bundle:
	python3 r141/page.py --install
r141: r141-trace build/engine.js
	python3 r141/page.py
	$(PY_BROWSER) r141/test_page.py
	python3 r141/page.py --install
	python3 tools/web.py

.PHONY: r192
r192: build/engine.js
	bash r192/build.sh
	python3 r192/bundle.py
	$(PY_BROWSER) r192/browser.py
	python3 tools/web.py
