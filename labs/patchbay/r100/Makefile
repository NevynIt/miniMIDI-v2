OUT := ../build-r100
LABS := $(OUT)/labs
PLAIN := $(LABS)/apc-emulator
LIVE := $(OUT)/live/labs/apc-emulator
SRC := ../src/engine.cpp $(addprefix $(LABS)/sequencer/src/,editor.cpp player.cpp transport.cpp record.cpp)
FLAGS := -std=c++20 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -DPATCHBAY_FIXED16=1 -I. -I../include -I$(PLAIN)/build/r101 -I$(LABS)/sequencer/include
BASIC := $(FLAGS) -I$(PLAIN)/performance -I$(PLAIN)/r101
SAMPLE := $(FLAGS) -DAPC_LIVE_SAMPLES=1 -I$(LIVE)/performance -I$(LIVE)/r101
EMS ?= /opt/emsdk/upstream/emscripten
.PHONY: baseline all
all: check
$(OUT)/.inputs: inputs.sh
	bash inputs.sh
baseline: $(OUT)/.inputs
	$(CXX) $(BASIC) -O2 baseline.cpp $(SRC) -o $(OUT)/base
	$(OUT)/base > $(OUT)/baseline.txt
	$(CXX) $(SAMPLE) -O2 baseline.cpp $(SRC) -o $(OUT)/original
	$(OUT)/original >> $(OUT)/baseline.txt
	cat $(OUT)/baseline.txt
.PHONY: integration
PATCH := $(OUT)/.patched
$(PATCH): $(OUT)/.inputs sessions.hpp r101.patch
	for dest in $(PLAIN) $(LIVE); do \
		mkdir -p $$dest/checked; \
		cp sessions.hpp $$dest/r101/test.cpp $$dest/checked; \
		(cd $$dest && patch --silent -o checked/player.hpp r101/player.hpp) < r101.patch || exit 1; \
	done
	touch $@
integration: $(PATCH)
	$(CXX) $(SAMPLE) -O2 $(LIVE)/checked/test.cpp $(SRC) -o $(OUT)/upstream
	$(OUT)/upstream > $(OUT)/upstream.txt
	cat $(OUT)/upstream.txt
	cmp $(OUT)/upstream.txt $(LIVE)/r101/results/test.txt
.PHONY: cases
# $(PATCH) depends on the pinned sequencer extraction. Its sources do not
# exist when make first reads the dependency graph on a clean checkout.
DEPS := $(PATCH) rig.hpp stress.inc ../src/engine.cpp ../include/patchbay/engine.hpp Makefile
$(OUT)/sampled: cases.cpp $(DEPS)
	$(CXX) $(SAMPLE) -O2 cases.cpp $(SRC) -o $@
$(OUT)/plain: cases.cpp $(DEPS)
	$(CXX) $(BASIC) -O2 cases.cpp $(SRC) -o $@
cases: $(OUT)/sampled $(OUT)/plain
	$(OUT)/sampled > $(OUT)/sampled.csv
	$(OUT)/plain > $(OUT)/plain.csv
	cmp $(OUT)/sampled.csv $(OUT)/plain.csv
	cat $(OUT)/sampled.csv
.PHONY: core sanitize
core: baseline integration cases
	cmp results/sessions.csv $(OUT)/sampled.csv
	cmp results/baseline.txt $(OUT)/baseline.txt
SAN := -O1 -g -fsanitize=address,undefined -no-pie -fno-sanitize-recover=all
sanitize: $(PATCH)
	$(CXX) $(SAMPLE) $(SAN) cases.cpp $(SRC) -o $(OUT)/sampled-san
	$(OUT)/sampled-san > $(OUT)/san1.csv
	$(CXX) $(BASIC) $(SAN) cases.cpp $(SRC) -o $(OUT)/plain-san
	$(OUT)/plain-san > $(OUT)/san2.csv
	cmp results/sessions.csv $(OUT)/san1.csv
	cmp results/sessions.csv $(OUT)/san2.csv
	$(CXX) $(SAMPLE) $(SAN) score.cpp $(SRC) -o $(OUT)/score-san
	for t in 0 1 2 3 4 5; do $(OUT)/score-san $$t >/dev/null || exit 1; done
.PHONY: link
link:
	bash link.sh
	cmp results/links.csv $(OUT)/link/links.csv
.PHONY: objects arm
objects: $(PATCH)
	bash arm.sh $(SAMPLE)
arm: objects
	cmp results/arm.csv $(OUT)/arm.csv
$(OUT)/score: score.cpp $(DEPS)
	$(CXX) $(SAMPLE) -O2 score.cpp $(SRC) -o $@
$(OUT)/score.wasm: score.cpp $(DEPS)
	$(EMS)/em++ $(SAMPLE) -DNDEBUG -O3 -mbulk-memory --no-entry -sSTANDALONE_WASM -sFILESYSTEM=0 \
		-sSTACK_SIZE=393216 -sINITIAL_MEMORY=2097152 score.cpp $(SRC) -o $@
.PHONY: scores
scores: $(OUT)/score $(OUT)/score.wasm
.PHONY: replay check page browser publish
replay: scores
	node verify.mjs
	cmp results/takes.csv $(OUT)/results/takes.csv
	cmp results/events.csv $(OUT)/results/events.csv
check: core replay arm
page: replay
	python3 -B bundle.py
browser: page
	node browser.cjs
publish: page
	mkdir -p ../web/r100 ../dist/r100
	cp $(OUT)/Still-playing.html ../web/r100/index.html
	cp $(OUT)/Still-playing.html ../dist/r100/.index.tmp
	mv ../dist/r100/.index.tmp ../dist/r100/index.html
	cp ../web/index.html ../web/style.css ../web/app.js ../web/sound.js ../web/sound.css ../dist/
	python3 -B ../tools/standalone.py
