OUT := ../build-r87
USB := $(OUT)/usb-descriptors
FLAGS := -std=c++20 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections \
 -DPATCHBAY_FIXED16=1 -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 \
 -DDSP_NATIVE_CHAIN=1 -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 -DMM_STUDIO=1 -DMM_DUET=1 \
 -I$(OUT)/include -I$(OUT) -I$(USB) -I$(USB)/build/r79 -I$(OUT)/dsp-vm/r64 -I$(USB)/ensemble/dsp-vm/include
SRC := ../src/engine.cpp stock.cpp $(OUT)/tables.cpp
DEP := stock.hpp stock.cpp ../include/patchbay/engine.hpp ../src/engine.cpp Makefile $(OUT)/.inputs
EMS ?= /opt/emsdk/upstream/emscripten
SAN := -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
.PHONY: inputs test check record arm sanitize page publish browser
inputs: $(OUT)/.inputs
$(OUT)/.inputs: inputs.py ../include/patchbay/engine.hpp
	python3 -B inputs.py
	touch $@
$(OUT)/native: $(DEP) runner.cpp
	$(CXX) $(FLAGS) -O2 -DNATIVE $(SRC) runner.cpp -o $@
$(OUT)/stock.wasm: $(DEP) runner.cpp
	$(EMS)/em++ $(FLAGS) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 \
	 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144 $(SRC) runner.cpp -o $@
test: $(OUT)/native $(OUT)/stock.wasm
	$(CXX) $(FLAGS) -O2 $(SRC) unit.cpp -o $(OUT)/unit
	$(OUT)/unit
	python3 -B verify.py
arm: $(DEP) target.cpp overlay.py spans.py studio.sh
	bash studio.sh
	cmp arm.csv $(OUT)/arm.csv
check: test
	diff -ru results $(OUT)/results
	cmp replay.json $(OUT)/replay.json
record: test
	cp $(OUT)/results/* results/
	cp $(OUT)/replay.json .
sanitize: $(OUT)/stock.wasm
	$(CXX) $(FLAGS) $(SAN) -DNATIVE $(SRC) runner.cpp -o $(OUT)/sanitized
	python3 -B verify.py sanitized
	$(CXX) $(FLAGS) $(SAN) $(SRC) unit.cpp -o $(OUT)/unit-san
	$(OUT)/unit-san
page: $(OUT)/stock.wasm
	python3 -B bundle.py
browser: page
	node browser.cjs
publish: page
	mkdir -p ../web/r87 ../dist/r87
	cp $(OUT)/FirstKeys.html ../web/r87/index.html
	cp $(OUT)/FirstKeys.html ../dist/r87/.index.tmp
	mv ../dist/r87/.index.tmp ../dist/r87/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py
