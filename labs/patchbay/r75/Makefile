OUT := ../build-r75
FLAGS := -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -DPATCHBAY_FIXED16=1 -I../include -I$(OUT) -I$(OUT)/build/r48
SRC := ../src/engine.cpp bridge.cpp runner.cpp
DEP := $(SRC) slot.hpp bridge.hpp ../include/patchbay/engine.hpp ../r06/group.hpp inputs.py Makefile
ARM := arm-none-eabi-g++ $(FLAGS) -mthumb -Os -fstack-usage -ffunction-sections -fdata-sections
EMS ?= /opt/emsdk/upstream/emscripten
.PHONY: inputs test check arm sanitize record page publish browser
inputs:
	python3 -B inputs.py

$(OUT)/native: $(DEP) | inputs
	$(CXX) $(FLAGS) -DNATIVE -O2 $(SRC) -o $@

$(OUT)/unison.wasm: $(DEP) | inputs
	$(EMS)/em++ $(FLAGS) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144 $(SRC) -o $@

test: $(OUT)/native $(OUT)/unison.wasm
	$(CXX) $(FLAGS) -O2 ../src/engine.cpp bridge.cpp unit.cpp -o $(OUT)/unit
	$(OUT)/unit
	python3 -B verify.py

check: test
	diff -ru results $(OUT)/results
	cmp replay.json $(OUT)/replay.json
	cd .. && bash r06/check.sh

record: test
	cp $(OUT)/results/* results/
	cp $(OUT)/replay.json .

sanitize: $(OUT)/unison.wasm | inputs
	$(CXX) $(FLAGS) -DNATIVE -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all $(SRC) -o $(OUT)/sanitized
	python3 -B verify.py sanitized
	$(CXX) $(FLAGS) -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all ../src/engine.cpp bridge.cpp unit.cpp -o $(OUT)/unit-sanitized
	$(OUT)/unit-sanitized

arm: inputs
	for cpu in rp2350 rp2040; do \
	  if [ "$$cpu" = rp2350 ]; then isa="-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=softfp"; else isa="-mcpu=cortex-m0plus -mfloat-abi=soft"; fi; \
	  for file in ../src/engine.cpp bridge.cpp footprint.cpp; do \
	    $(ARM) $$isa -c $$file -o "$(OUT)/$$cpu-$$(basename $$file .cpp).o" || exit 1; \
	  done; \
	  arm-none-eabi-size $(OUT)/$$cpu-*.o; \
	done

page: $(OUT)/unison.wasm
	cmp replay.json $(OUT)/replay.json
	python3 -B bundle.py

publish: page
	mkdir -p ../web/r75 ../dist/r75
	cp $(OUT)/Unison.html ../web/r75/index.html
	cp $(OUT)/Unison.html ../dist/r75/.index.tmp
	mv ../dist/r75/.index.tmp ../dist/r75/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py

browser: page
	node browser.cjs
