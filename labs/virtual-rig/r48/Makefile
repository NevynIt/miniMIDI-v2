OUT := ../build/r48
EMS ?= /opt/emsdk/upstream/emscripten
FLAGS := -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -I$(OUT)/src -I$(OUT)/r37 -I$(OUT)/r37/results -I$(OUT)
CORE := replay.cpp ownership.hpp instrument.hpp $(OUT)/tone.inc inputs.json Makefile
ARM := arm-none-eabi-g++ $(FLAGS) -mthumb -Os -fstack-usage -ffunction-sections -fdata-sections
.PHONY: bundle check arm sanitize test pin fixtures verify record browser

bundle: $(OUT)/Rehearsal.html

pin:
	python3 -B inputs.py

fixtures:
	python3 -B inputs.py --logs

$(OUT)/tone.inc: tone.py | pin
	python3 -B tone.py

$(OUT)/native: $(CORE) | pin
	$(CXX) $(FLAGS) -O2 -DNATIVE_REPLAY replay.cpp -o $@

$(OUT)/rig.wasm: $(CORE) | pin
	$(EMS)/em++ $(FLAGS) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM=1 -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144 replay.cpp -o $@

$(OUT)/Rehearsal.html: $(OUT)/rig.wasm index.html style.css trace.mjs view.mjs ../web/three/sound.js ../web/three/sound.css ../web/pcm.js bundle.py $(wildcard ../../sequencer/web/fonts/*)
	python3 -B bundle.py

arm: $(CORE) fit.cpp | pin
	$(ARM) -mcpu=cortex-m0plus -mfloat-abi=soft -c replay.cpp -o $(OUT)/rp2040.o
	$(ARM) -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=softfp -c replay.cpp -o $(OUT)/rp2350.o
	$(ARM) -mcpu=cortex-m0plus -mfloat-abi=soft -c fit.cpp -o $(OUT)/rp2040-receiver.o
	$(ARM) -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=softfp -c fit.cpp -o $(OUT)/rp2350-receiver.o
	arm-none-eabi-size $(OUT)/rp*.o

test: $(OUT)/native $(OUT)/rig.wasm unit.cpp | fixtures
	$(CXX) $(FLAGS) -O2 unit.cpp -o $(OUT)/unit
	$(OUT)/unit
	node verify.mjs
	python3 -B compare.py verify

record: test
	python3 -B compare.py record

verify: test
	python3 -B compare.py check

browser: bundle
	node browser.cjs

check: verify browser

sanitize: $(CORE) | pin
	$(CXX) $(FLAGS) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -DNATIVE_REPLAY replay.cpp -o $(OUT)/sanitized
	for i in 0 1 2 3 4 5 6 7 8; do $(OUT)/sanitized $$i 7500 7500 >/dev/null || exit 1; done
	$(OUT)/sanitized 6 2260 2400 >/dev/null
