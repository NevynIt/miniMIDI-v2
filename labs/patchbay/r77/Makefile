OUT := ../build-r77
IN := ../build-r75
BASE := $(OUT)/base
R75 := 10cc08607de48bff67017e72e5bd9d96bbb3f3f3
FLAGS := -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -DPATCHBAY_FIXED16=1 -I../include -I$(IN) -I$(IN)/build/r48
SRC := ../src/engine.cpp ../r75/bridge.cpp order.cpp runner.cpp
DEP := $(SRC) order.hpp ../r75/slot.hpp ../r75/bridge.hpp ../include/patchbay/engine.hpp ../r06/group.hpp Makefile
ORIGINAL := $(BASE)/src/engine.cpp $(BASE)/r75/bridge.cpp $(BASE)/r75/runner.cpp
EMS ?= /opt/emsdk/upstream/emscripten
WASM := $(EMS)/em++ $(FLAGS) -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 -sSTACK_SIZE=65536 -sINITIAL_MEMORY=262144
SAN := -O1 -g -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all
.PHONY: inputs repro test check record arm sanitize page publish browser
inputs:
	mkdir -p $(BASE)
	git -C ../../.. archive $(R75):labs/patchbay r75 r06/group.hpp src/engine.cpp include/patchbay/engine.hpp | tar -xC $(BASE)
	$(MAKE) -C ../r75 inputs
	cmp $(BASE)/r75/replay.json $(IN)/replay.json
	cmp $(BASE)/r75/results/events.csv ../r75/results/events.csv

$(OUT)/old: Makefile | inputs
	$(CXX) -I$(BASE)/include $(FLAGS) -O2 -DNATIVE $(ORIGINAL) -o $@
$(OUT)/old.wasm: Makefile | inputs
	$(WASM) $(ORIGINAL) -o $@
$(OUT)/new: $(DEP) | inputs
	$(CXX) $(FLAGS) -O2 -DNATIVE $(SRC) -o $@
$(OUT)/new.wasm: $(DEP) | inputs
	$(WASM) $(SRC) -o $@

repro: $(OUT)/old $(OUT)/new
	cd .. && python3 -B r77/regression.py build-r77/old --minimal --before
	cd .. && python3 -B r77/regression.py build-r77/new --minimal
	cd .. && python3 -B r77/regression.py build-r77/new

test: repro $(OUT)/old.wasm $(OUT)/new.wasm
	$(CXX) $(FLAGS) -O2 $(filter-out runner.cpp,$(SRC)) unit.cpp -o $(OUT)/unit
	$(OUT)/unit
	python3 -B verify.py

check: test
	cmp replay.json $(OUT)/replay.json
	diff -ru results $(OUT)/results
	$(MAKE) -C ../r75 check

record: test
	cp $(OUT)/results/* results/
	cp $(OUT)/replay.json .

arm: inputs
	python3 -B arm.py
	cmp memory.csv $(OUT)/memory.csv

sanitize: $(OUT)/old $(OUT)/old.wasm $(OUT)/new.wasm
	$(CXX) $(FLAGS) $(SAN) -DNATIVE $(SRC) -o $(OUT)/sanitized
	python3 -B verify.py sanitized
	$(CXX) $(FLAGS) $(SAN) $(filter-out runner.cpp,$(SRC)) unit.cpp -o $(OUT)/unit-san
	$(OUT)/unit-san

page: $(OUT)/old.wasm $(OUT)/new.wasm
	python3 -B scores.py
	cmp replay.json $(OUT)/replay.json
	python3 -B bundle.py

browser: page
	node browser.cjs

publish: page
	mkdir -p ../web/r77 ../dist/r77
	cp $(OUT)/Release.html ../web/r77/index.html
	cp $(OUT)/Release.html ../dist/r77/.index.tmp
	mv ../dist/r77/.index.tmp ../dist/r77/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py
