CXX ?= c++
EMXX ?= $(if $(wildcard /opt/emsdk/upstream/emscripten/em++),/opt/emsdk/upstream/emscripten/em++,em++)
HOSTFLAGS := -O2 -Wall -Wextra -Wpedantic -std=c++17
MODEL := src/profile.cpp src/main.cpp
.PHONY: all native firmware web test serve sanitize

all: native web firmware
native: build/profile build/probe

build:
	mkdir -p build

build/profile: $(MODEL) src/profile.hpp | build
	$(CXX) $(HOSTFLAGS) $(MODEL) -o $@

build/probe: host/probe.cpp | build
	$(CXX) $(HOSTFLAGS) $< -lasound -o $@

# ENGINE is a directory containing engine.cpp and optionally engine.cmake.
ENGINE ?= $(if $(DSP_VM),engine/rack)
RACK ?= engine/rack/gain.rack
.PHONY: rack-package
rack-package: | build
	cmake -G Ninja -S "$(DSP_VM)" -B build/packer -DCMAKE_BUILD_TYPE=Release \
	    -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32
	cmake --build build/packer --target cli
	build/packer/cli pack "$(RACK)" build/rack.dvr
	python3 -c 'from pathlib import Path; print(",".join(map(str,Path("build/rack.dvr").read_bytes())))' >build/rack.inc

firmware: build/profile $(if $(filter-out engine/keys,$(ENGINE)),,build/keys.hpp) $(if $(DSP_VM),rack-package)
	python3 host/export.py $(if $(PROFILE),"$(PROFILE)")
	cmake -G Ninja -S firmware -B build/pico -DCMAKE_BUILD_TYPE=Release \
	    -DMM_ENGINE="$(abspath $(ENGINE))" -DMM_DSP_VM="$(abspath $(DSP_VM))"
	cmake --build build/pico

web: build/model.js
build/model.js: $(MODEL) src/profile.hpp | build
	$(EMXX) $(MODEL) -std=c++17 -Oz --no-entry -sMODULARIZE=1 -sEXPORT_NAME=UsbModel \
	  -sEXPORTED_FUNCTIONS=_profile -sEXPORTED_RUNTIME_METHODS=cwrap -sENVIRONMENT=web,node -sSINGLE_FILE=1 -o $@

serve: native web kit
	python3 host/server.py

build/unit: tests/unit.cpp src/profile.cpp src/profile.hpp src/audio.hpp src/command.hpp | build
	$(CXX) $(HOSTFLAGS) -Isrc tests/unit.cpp src/profile.cpp -o $@

build/drive_image.h: pico-drive/pack.py demo/start.html demo/README.TXT | build
	python3 $< $@ demo/start.html demo/README.TXT

build/disk-test: tests/disk.cpp tests/tusb.h pico-drive/disk.cpp build/drive_image.h | build
	$(CXX) $(HOSTFLAGS) -Itests -Ibuild tests/disk.cpp -o $@

test: native web build/unit build/disk-test build/studio-test
	build/studio-test
	build/disk-test
	build/unit
	node tests/parity.js
	python3 -m unittest discover -s tests

sanitize: build/keys.hpp | build
	$(CXX) $(HOSTFLAGS) -Isrc -g -O1 -fsanitize=address,undefined -no-pie -fno-omit-frame-pointer tests/unit.cpp src/profile.cpp -o build/unit-san
	build/unit-san
	$(CXX) $(DSP_FLAGS) -Isrc -g -O1 -fsanitize=address,undefined -no-pie -fno-omit-frame-pointer tests/studio.cpp $(DSP_SOURCES) -o build/studio-san
	build/studio-san

# Copy of the DSP-VM lab. Run its reference interpreter on the build host.
DSP_FLAGS := $(filter-out -std=c++17,$(HOSTFLAGS)) -std=c++20 -Idsp-vm/include -Ibuild -DDSP_FIXED=1 -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_CORE_ONLY=1 -ffp-contract=off
DSP_SOURCES := $(wildcard dsp-vm/src/*.cpp)
DSP_OBJECTS := $(patsubst dsp-vm/src/%.cpp,build/dsp-%.o,$(DSP_SOURCES))
DSP_HEADERS := $(wildcard dsp-vm/include/dsp/*)

build/sine.inc: dsp-vm/tools/table.py | build
	python3 $< $@ 1 16

build/dsp-%.o: dsp-vm/src/%.cpp $(DSP_HEADERS) build/sine.inc
	$(CXX) $(DSP_FLAGS) -c $< -o $@

build/patch: host/patch.cpp $(DSP_OBJECTS) $(DSP_HEADERS)
	$(CXX) $(DSP_FLAGS) $< $(DSP_OBJECTS) -o $@

build/keys.hpp: build/patch dsp-vm/examples/keys.rack dsp-vm/examples/ring.dsp
	build/patch >$@.tmp && mv $@.tmp $@

build/studio-test: tests/studio.cpp src/studio.hpp build/keys.hpp $(DSP_OBJECTS)
	$(CXX) $(DSP_FLAGS) -Isrc $< $(DSP_OBJECTS) -o $@

.PHONY: kit
kit:
	python3 host/kit.py
