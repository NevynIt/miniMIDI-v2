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
all: core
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
DEPS := $(PATCH) rig.hpp stress.inc $(SRC) Makefile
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
