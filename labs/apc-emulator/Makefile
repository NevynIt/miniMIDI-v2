.PHONY: serve standalone surfaces check check-surfaces check-traces check-all walkthrough

EMXX ?= /opt/emsdk/upstream/emscripten/em++
SESSION = surfaces/session.cpp
FILES = r66/sim.cpp r66/files.hpp r66/oled.hpp r66/ram.hpp
MAP = r68/bridge.cpp r68/picker.hpp r68/drums.hpp
SCORING = $(addprefix ../sequencer/src/,editor.cpp player.cpp transport.cpp record.cpp)
STOCK = ../patchbay/src/engine.cpp ../patchbay/src/studio.cpp $(SCORING)
INCLUDE = ../patchbay/include ../patchbay/studio ../sequencer/include ../sequencer/pico \
          ../usb-descriptors/engine/duet/vm/src ../dsp-vm/include
HEADERS = $(foreach dir,$(INCLUDE),$(wildcard $(dir)/*.hpp $(dir)/*/*.hpp)) \
          ../sequencer/include/mini/detail/state.hpp ../sequencer/src/internal.hpp
FLAGS = -std=c++20 -O2 -Ibuild $(addprefix -I,$(INCLUDE)) -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
ENGINE = web/surfaces/stock.js
# Ship the chooser and its WASM exports as one cache entry. Earlier R31/R66
# workbenches have already shipped incompatible code at surfaces/stock.js.
CHOOSER = web/map/chooser-r68.js
CHOOSER_SOURCES = $(ENGINE) web/surfaces/session.js web/surfaces/files.js web/surfaces/pages.js \
                  web/map/views.js web/map/desk.js web/surfaces/markings.js web/file-pads.js web/map/play.js

# The R09 device and monitor also work without a compiler or sibling modules.
serve: $(if $(wildcard $(EMXX)),web/set/night-r78.js) $(if $(and $(wildcard ../sequencer/src/editor.cpp),$(shell command -v $(EMXX))),$(CHOOSER))
	python3 -m http.server 8103 --bind 0.0.0.0 --directory web

include r85/browser.mk
include performance/live.mk
.PHONY: shared
shared:
	EMXX="$(EMXX)" bash r157/build.sh web
ifneq (,$(wildcard $(EMXX)))
serve: shared
endif

standalone:
	python3 standalone.py

check: standalone
	node tests/browser.cjs

$(ENGINE): $(SESSION) $(FILES) $(MAP) $(STOCK) $(HEADERS) build/sine.inc
	$(EMXX) $(FLAGS) $(SESSION) r66/sim.cpp r68/bridge.cpp $(STOCK) --no-entry -sMODULARIZE=1 -sEXPORT_NAME=createSurfaceEngine \
		-sSINGLE_FILE=1 -sFILESYSTEM=0 -sENVIRONMENT=web,node -sSTACK_SIZE=524288 \
		-sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAP32,HEAPF32,HEAPU8 -o $@

build/sine.inc: ../dsp-vm/tools/table.py
	mkdir -p build
	python3 $< $@ 1 16

$(CHOOSER): $(CHOOSER_SOURCES) Makefile
	cat $(CHOOSER_SOURCES) > $@.tmp && mv $@.tmp $@

surfaces: $(CHOOSER)
	python3 surfaces/pack.py

walkthrough: surfaces
	node tests/walkthrough.cjs

build/surface-test: tests/surface.cpp $(SESSION) $(MAP) $(STOCK) $(HEADERS) build/sine.inc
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

check-all: check-file-pads check-sampled check check-surfaces check-traces check-files check-map

.PHONY: check-files files-arm
ARM_CXX ?= arm-none-eabi-g++
FILES_FLAGS = -std=c++17 -Wall -Wextra -Werror
build/r66/native: r66/native.cpp $(FILES)
	mkdir -p build/r66
	$(CXX) $(FILES_FLAGS) -O1 -g -fsanitize=address,undefined -no-pie $< -o $@

build/r66/%.o: $(FILES)
	mkdir -p build/r66
	$(ARM_CXX) $(FILES_FLAGS) -Os -mcpu=$* -mthumb -fno-exceptions -fno-rtti \
		-fno-threadsafe-statics -c $< -o $@

files-arm: build/r66/cortex-m0plus.o build/r66/cortex-m33.o
	arm-none-eabi-size $^

check-files: surfaces build/r66/native
	node r66/test.cjs
	node r66/replay.cjs
	node r66/browser.cjs

.PHONY: map-arm check-map
MAP_UNITS = $(SESSION) r66/sim.cpp r68/bridge.cpp $(STOCK)
MAP_FLAGS = $(filter-out -O2,$(FLAGS)) -Os -mthumb -fno-exceptions -fno-rtti -fno-threadsafe-statics
build/r68/%.o: $(MAP_UNITS) $(MAP) $(FILES) $(HEADERS) build/sine.inc
	mkdir -p build/r68/$*
	set -e; for src in $(MAP_UNITS); do \
		$(ARM_CXX) $(MAP_FLAGS) -mcpu=$* -c "$$src" -o "build/r68/$*/$$(basename "$$src").o"; \
	done
	arm-none-eabi-ld -r -Map=$@.map $(foreach f,$(MAP_UNITS),build/r68/$*/$(notdir $(f)).o) -o $@

map-arm: build/r68/cortex-m33.o build/r68/cortex-m0plus.o
	arm-none-eabi-size $^ build/r68/cortex-m*/bridge.cpp.o

build/r68/native: r68/native.cpp $(MAP) $(FILES)
	mkdir -p build/r68
	$(CXX) $(FILES_FLAGS) -O1 -g -fsanitize=address,undefined -no-pie $< -o $@

check-map: surfaces build/r68/native
	node r68/test.cjs
	node r68/replay.cjs
	node r68/browser.cjs

# One R78 performance owner. Only prepare.sh reads the pinned sibling commits.
.PHONY: sampled check-sampled sampled-arm
NIGHT_SOURCES = r78/band.hpp r78/panel.hpp r78/engine.cpp r78/build.sh r68/picker.hpp r66/files.hpp r66/oled.hpp
NIGHT_APP = web/set/night-r78.js
build/r78/prepared: r78/prepare.sh r78/settings.patch r78/assets.py
	bash r78/prepare.sh

build/r78/engine.js: build/r78/prepared $(NIGHT_SOURCES)
	bash r78/build.sh wasm

build/r78/native: build/r78/prepared $(NIGHT_SOURCES) r78/native.cpp
	bash r78/build.sh native

$(NIGHT_APP): build/r78/engine.js web/preview.js web/set.html web/set/look.css web/set/session.js web/set/card.js \
			  web/surfaces/markings.js web/file-pads.js web/file-pads.css web/set/play.js web/set/r61.json r78/pack.py GRIDPICO-LICENSE r78/FatFs-LICENSE
	python3 r78/pack.py

sampled: $(NIGHT_APP)
	@test -f build/APC-Night-8.html || python3 r78/pack.py

sampled-arm: build/r78/prepared
	bash r78/build.sh arm

check-sampled: sampled build/r78/native
	node r78/check.cjs
	node r78/replay.cjs
	node r78/browser.cjs

.PHONY: check-file-pads
check-file-pads: surfaces sampled
	node tests/file-pads.cjs

.PHONY: r101-web
r101-web:
	bash r101/web.sh
ifneq (,$(wildcard $(EMXX)))
serve: r101-web
endif
