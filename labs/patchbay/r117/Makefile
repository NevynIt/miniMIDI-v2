OUT := ../build-r117
LABS := $(OUT)/labs
APC := $(LABS)/apc-emulator
LINK := -I$(LABS)/audio-buffers/r120
EMS ?= /opt/emsdk/upstream/emscripten
FLAGS := -Wall -Wextra -Werror -fno-exceptions -fno-rtti -DPATCHBAY_FIXED16 -I../include
SDK := -std=c++17 $(FLAGS) $(LINK)
LIVE := -std=c++20 $(FLAGS) -I$(APC)/performance -I$(APC)/build/live -I$(LABS)/sequencer/include
BAY := ../src/engine.cpp
SEQ := $(addprefix $(LABS)/sequencer/src/,editor.cpp player.cpp transport.cpp record.cpp)
SRC := $(BAY) $(SEQ) demo.cpp
DEPS := rack.hpp mix.hpp ../include/patchbay/engine.hpp $(BAY) $(OUT)/.inputs Makefile
SAN := -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
.PHONY: all unit test record check sanitize arm timing page publish browser
all: check
$(OUT)/.inputs: inputs.sh
	bash inputs.sh
unit: $(DEPS) lanes.hpp unit.cpp transport.cpp worker.hpp workers.cpp
	$(CXX) $(SDK) -O2 unit.cpp $(BAY) -o $(OUT)/unit
	$(OUT)/unit
	$(CXX) $(SDK) -O2 transport.cpp -o $(OUT)/transport
	$(OUT)/transport
	$(CXX) $(SDK) -O2 workers.cpp -o $(OUT)/workers
	mkdir -p $(OUT)/results
	$(OUT)/workers > $(OUT)/results/packets.csv
$(OUT)/native: $(DEPS) demo.cpp
	$(CXX) $(LIVE) -O2 $(SRC) -o $@
$(OUT)/quartet.wasm: $(DEPS) demo.cpp
	$(EMS)/em++ $(LIVE) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 \
	 -sSTACK_SIZE=131072 -sINITIAL_MEMORY=1048576 $(SRC) -o $@
test: unit $(OUT)/native $(OUT)/quartet.wasm
	node verify.mjs
check: test
	diff -ru results $(OUT)/results
record: test
	mkdir -p results
	cp $(OUT)/results/* results/
sanitize: $(DEPS) demo.cpp
	$(CXX) $(SDK) $(SAN) unit.cpp $(BAY) -o $(OUT)/assurance
	$(OUT)/assurance
	$(CXX) $(SDK) $(SAN) transport.cpp -o $(OUT)/transport-san
	$(OUT)/transport-san
	$(CXX) $(SDK) $(SAN) workers.cpp -o $(OUT)/workers-san
	$(OUT)/workers-san >/dev/null
	$(CXX) $(LIVE) $(SAN) $(SRC) -o $(OUT)/native-san
	for t in 0 1 2; do $(OUT)/native-san $$t >/dev/null || exit 1; done
arm: $(DEPS) target.cpp
	bash arm.sh
	cmp arm.csv $(OUT)/arm.csv
timing: $(OUT)/native
	$(OUT)/native --timing > $(OUT)/host.csv
	cat $(OUT)/host.csv
page: $(OUT)/quartet.wasm $(OUT)/native
	python3 -B bundle.py
browser: page
	node browser.cjs
publish: page
	mkdir -p ../web/r117 ../dist/r117
	cp $(OUT)/Quartet.html ../web/r117/index.html
	cp $(OUT)/Quartet.html ../dist/r117/.index.tmp
	mv ../dist/r117/.index.tmp ../dist/r117/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py
