.PHONY: serve standalone surfaces check check-surfaces check-traces check-all walkthrough

EMXX ?= /opt/emsdk/upstream/emscripten/em++
SESSION = surfaces/session.cpp
SCORING = $(addprefix ../sequencer/src/,editor.cpp player.cpp transport.cpp record.cpp)
STOCK = ../patchbay/src/engine.cpp ../patchbay/src/studio.cpp $(SCORING)
INCLUDE = ../patchbay/include ../patchbay/studio ../sequencer/include ../sequencer/pico \
          ../usb-descriptors/engine/duet/vm/src ../dsp-vm/include
HEADERS = $(foreach dir,$(INCLUDE),$(wildcard $(dir)/*.hpp $(dir)/*/*.hpp)) \
          ../sequencer/include/mini/detail/state.hpp ../sequencer/src/internal.hpp
FLAGS = -std=c++20 -O2 -Ibuild $(addprefix -I,$(INCLUDE)) -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
ENGINE = web/surfaces/stock.js

# The R09 device and monitor also work without a compiler or sibling modules.
serve: $(if $(and $(wildcard ../sequencer/src/editor.cpp),$(shell command -v $(EMXX))),$(ENGINE))
	python3 -m http.server 8103 --bind 0.0.0.0 --directory web

standalone:
	python3 standalone.py

check: standalone
	node tests/browser.cjs

$(ENGINE): $(SESSION) $(STOCK) $(HEADERS) build/sine.inc
	$(EMXX) $(FLAGS) $(SESSION) $(STOCK) --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createSurfaceEngine \
		-sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web,node -sSTACK_SIZE=524288 \
		-sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP32,HEAPF32 -o $@

build/sine.inc: ../dsp-vm/tools/table.py
	mkdir -p build
	python3 $< $@ 1 16

surfaces: $(ENGINE)
	python3 surfaces/pack.py

walkthrough: surfaces
	node tests/walkthrough.cjs

build/surface-test: tests/surface.cpp $(SESSION) $(STOCK) $(HEADERS) build/sine.inc
	$(CXX) $(FLAGS) $< $(STOCK) -o $@

build/score-cli: ../sequencer/src/lab.cpp ../sequencer/examples/grooves.cpp \
                  ../sequencer/examples/grooves.hpp ../sequencer/examples/delta.hpp $(SCORING) $(HEADERS)
	mkdir -p build
	$(CXX) $(FLAGS) -I../sequencer/examples $< ../sequencer/examples/grooves.cpp $(SCORING) -o $@

check-surfaces: surfaces build/surface-test build/score-cli
	./build/surface-test
	node tests/surfaces.cjs
	node tests/bridge.cjs "$(RIG_WEB)"
	node tests/surface-browser.cjs

# These programs only run offline. No devices, operator permissions or recordings.
check-traces: $(ENGINE)
	node hardware/browser.cjs
	node hardware/walk.cjs
	node hardware/walk.cjs --clear
	python3 hardware/check.py

check-all: check check-surfaces check-traces
