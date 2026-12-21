OUT := ../build/r21
EMS ?= /opt/emsdk/upstream/emscripten
AB := ../../audio-buffers/src
REC := ../../stack-boot/r23
FONTS := $(wildcard ../../sequencer/web/fonts/*)
FLAGS := -std=c++17 -I$(AB) -I$(REC) -I$(OUT) -Wall -Wextra -Werror
HEADERS := peer.hpp $(AB)/engine.hpp $(AB)/wire.hpp $(AB)/music.hpp $(REC)/recovery.hpp $(OUT)/phrase.hpp
.PHONY: all pins check arm sanitize
all: $(OUT)/Stack.html

$(OUT)/phrase.hpp $(OUT)/inputs.json &: pins
	python3 fixtures.py
$(OUT)/peer.wasm: peer.cpp $(HEADERS)
	$(EMS)/em++ $(FLAGS) -O3 -fno-exceptions -fno-rtti --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144 $< -o $@

$(OUT)/native: native.cpp $(HEADERS)
	$(CXX) $(FLAGS) -O2 $< -o $@

$(OUT)/reference: $(AB)/render.cpp $(HEADERS)
	$(CXX) $(FLAGS) -O2 $< -o $@

$(OUT)/Stack.html: $(FONTS) ../../../LICENSE ../../apc-emulator/web/apc-key-25.js ../web/three/phrase.js ../web/three/ports.js ../web/three/sound.js ../web/three/sound.css ../web/pcm.js bundle.py page.html panel.css model.mjs view.mjs $(OUT)/peer.wasm $(OUT)/inputs.json
	python3 bundle.py

arm: $(HEADERS)
	arm-none-eabi-g++ $(FLAGS) -mthumb -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=softfp -fno-exceptions -fno-rtti -Os -c peer.cpp -o $(OUT)/m33.o
	arm-none-eabi-g++ $(FLAGS) -mthumb -mcpu=cortex-m0plus -mfloat-abi=soft -fno-exceptions -fno-rtti -Os -c peer.cpp -o $(OUT)/m0.o
	arm-none-eabi-size $(OUT)/m33.o $(OUT)/m0.o

sanitize: $(HEADERS)
	$(CXX) $(FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie native.cpp -o $(OUT)/sanitized
	$(OUT)/sanitized 2 3 0 0 0 0 0 >/dev/null
	$(OUT)/sanitized 1 1 0 0 0 0 0 >/dev/null
	$(OUT)/sanitized 3 4 1 1800 1800 1800 0 >/dev/null

check: all $(OUT)/native $(OUT)/reference
	node verify.mjs
	cmp results/cases.csv $(OUT)/cases.csv
	cmp results/events.csv $(OUT)/events.csv
	node browser.cjs
