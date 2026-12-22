CXX ?= c++
EMXX ?= $(if $(wildcard /opt/emsdk/upstream/emscripten/em++),/opt/emsdk/upstream/emscripten/em++,em++)
EMCMAKE ?= $(if $(findstring /,$(EMXX)),$(dir $(EMXX))emcmake,emcmake)
HOSTFLAGS := -O2 -Wall -Wextra -Wpedantic -std=c++17
MODEL := src/profile.cpp src/main.cpp
.PHONY: all native firmware web test serve sanitize

all: native web firmware
native: build/profile build/probe

build:
	mkdir -p build

build/profile: $(MODEL) src/profile.hpp src/full_speed.hpp | build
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

.PHONY: web-pages
web-pages:
	python3 -B host/pages.py

HUB := usb-host/inventory.hpp usb-host/router.hpp usb-host/audio.hpp usb-host/patchbay.hpp src/full_speed.hpp
REPLAY := r79/traffic.hpp r79/fixtures.hpp build/r79/captures.inc $(HUB)
build/r79:
	mkdir -p $@

build/r79/captures.inc: r79/fixtures.py build/profile ../probe-hub/docs/results/native.log ../object-store/r34/discovery.txt | build/r79
	python3 $< >$@.tmp && mv $@.tmp $@

build/r127/r120/adapter.hpp: r127/pin.sh | build
	bash r127/pin.sh

build/r102/timings.inc: r102/results/timings.json r102/analyze.py | build
	mkdir -p build/r102
	python3 -B r102/analyze.py --header $@.tmp && mv $@.tmp $@

build/model.js: r102/web.cpp r102/phrase.hpp build/r102/timings.inc r127/web.cpp r127/bridge.hpp r127/model.hpp build/r127/r120/adapter.hpp $(MODEL) src/profile.hpp r79/replay.cpp $(REPLAY) r96/host.hpp r96/fixture.hpp r96/replay.cpp | build
	$(EMXX) $(MODEL) r79/replay.cpp r96/replay.cpp r102/web.cpp r127/web.cpp -Ibuild/r102 -Ibuild/r127/r120 -Ibuild/r79 -std=c++20 -Oz --no-entry -sMODULARIZE=1 -sEXPORT_NAME=UsbModel \
	  -sEXPORTED_FUNCTIONS=_profile,_hubRun,_r96Replay,_r102Trace,_r127Run,_r127Play -sEXPORTED_RUNTIME_METHODS=cwrap,HEAP16 -sENVIRONMENT=web,node -sSINGLE_FILE=1 -o build/model-new.js
	mv build/model-new.js $@

build/r79/replay: r79/replay.cpp $(REPLAY)
	$(CXX) $(filter-out -std=c++17,$(HOSTFLAGS)) -std=c++20 -Ibuild/r79 $< -o $@

build/r79/test: r79/test.cpp $(REPLAY)
	$(CXX) -O2 -Wall -Wextra -Wpedantic -std=c++20 -Ibuild/r79 $< -o $@

build/r79/target.o: r79/target.cpp $(HUB) | build/r79
	arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -mfloat-abi=softfp -std=c++20 -Os -fno-exceptions \
	  -fno-rtti -fstack-usage -Wall -Wextra -Werror -c $< -o $@

.PHONY: test-hub hub-target
test-hub: build/r79/replay build/r79/test web
	build/r79/test
	node r79/compare.cjs

hub-target: build/r79/target.o
	arm-none-eabi-size $<

serve: native web kit studio-pack
	python3 host/server.py

build/unit: tests/unit.cpp src/profile.cpp src/profile.hpp src/full_speed.hpp src/audio.hpp src/command.hpp | build
	$(CXX) $(HOSTFLAGS) -Isrc tests/unit.cpp src/profile.cpp -o $@

build/drive_image.h: pico-drive/pack.py demo/start.html demo/README.TXT | build
	python3 $< $@ demo/start.html demo/README.TXT

build/disk-test: tests/disk.cpp tests/tusb.h pico-drive/disk.cpp build/drive_image.h | build
	$(CXX) $(HOSTFLAGS) -Itests -Ibuild tests/disk.cpp -o $@

test: native web test-hub build/unit build/disk-test build/studio-test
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

.PHONY: duet
duet: build/profile duet-pack
	python3 host/export.py artifacts/duet.json
	cp engine/duet/duet.rack build/RACK.TXT
	cp artifacts/apc.html build/APC.HTM
	cmake -G Ninja -S firmware -B build/duet -DCMAKE_BUILD_TYPE=Release -DMM_ENGINE="$(abspath engine/duet)" -DMM_DUET=ON
	cmake --build build/duet --parallel 6
	arm-none-eabi-size build/duet/mm_usb.elf

.PHONY: duet-pack
duet-pack: | build
	cmake -G Ninja -S engine/duet/vm -B build/duet-pack -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16
	cmake --build build/duet-pack --target cli
	build/duet-pack/cli pack engine/duet/duet.rack build/duet.dvr
	python3 -c 'from pathlib import Path; print(",".join(map(str,Path("build/duet.dvr").read_bytes())))' >build/duet.inc

.PHONY: duet-kit
duet-kit: duet midi-host
	cp build/duet/mm_usb.uf2 artifacts/miniMIDI-duet.uf2
	python3 host/duet_kit.py

.PHONY: midi-host
midi-host: duet-pack
	@set -e; for board in pico pico2; do \
	  cmake -G Ninja -S usb-host -B build/host-$$board -DPICO_BOARD=$$board -DCMAKE_BUILD_TYPE=Release; \
	  cmake --build build/host-$$board --parallel 6; \
	  cp build/host-$$board/midi_host.uf2 artifacts/miniMIDI-host-$$board.uf2; \
	done

.PHONY: test-host
test-host: test-host-audio | build
	$(CXX) -std=c++20 -Wall -Wextra -pedantic usb-host/test.cpp -o build/test-host
	build/test-host
	$(CXX) -std=c++20 -Wall -Wextra -pedantic usb-host/test_apc.cpp -o build/test-apc
	build/test-apc

.PHONY: test-host-audio
test-host-audio: duet-pack
	cmake -G Ninja -S engine/duet/vm -B build/host-vm -DCMAKE_BUILD_TYPE=Release -DDSP_CORE_ONLY=ON -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DCMAKE_CXX_FLAGS=-DMM_DUET=1
	cmake --build build/host-vm --parallel 6
	mkdir -p build/host-test
	printf '#define MM_CHANNELS 2\n#define MM_MIDI_PORTS 2\n' >build/host-test/profile.h
	$(CXX) -std=c++20 -O2 -Wall -Wextra -Ibuild/host-test -Ibuild/host-vm -Ibuild -Isrc -Iengine/duet/vm/include \
	  -DMM_DUET=1 -DDSP_CORE_ONLY=1 -DDSP_FIXED=1 -DDSP_NATIVE_CHAIN=1 -DDSP_PHASE_BITS=32 -DDSP_PRECISION=16 \
	  usb-host/test_audio.cpp engine/duet/engine.cpp build/host-vm/libdsp.a -o build/test-audio
	build/test-audio

.PHONY: apc-preview
apc-preview: | build
	$(EMXX) -std=c++20 -Oz usb-host/preview.cpp --no-entry -sEXPORTED_FUNCTIONS=_edit -sSINGLE_FILE=1 -sENVIRONMENT=web -sWASM_ASYNC_COMPILATION=0 -o build/apc.js
	python3 -c 'from pathlib import Path as P; P("artifacts/apc.html").write_text(P("usb-host/preview.html").read_text().replace("/*WASM*/",P("build/apc.js").read_text()))'
	python3 -B host/pages.py

.PHONY: ensemble ensemble-pack
ensemble-pack: build/profile
	cmake -G Ninja -S ensemble/dsp-vm -B build/ensemble-pack -DCMAKE_BUILD_TYPE=Release -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16
	cmake --build build/ensemble-pack --target cli --parallel 6
	python3 ensemble/pack.py
	python3 host/export.py artifacts/duet.json

ENSEMBLE_BOARDS ?= pico pico2
ensemble: ensemble-pack
	@set -e; for board in $(ENSEMBLE_BOARDS); do \
	  cmake -G Ninja -S firmware -B build/ensemble-$$board -DPICO_BOARD=$$board -DCMAKE_BUILD_TYPE=Release \
	    -DMM_ENGINE="$(abspath engine/duet)" -DMM_DUET=ON -DMM_ENSEMBLE=ON; \
	  cmake --build build/ensemble-$$board --parallel 6; \
	  arm-none-eabi-size build/ensemble-$$board/mm_usb.elf; \
	  test $$(stat -c %s build/ensemble-$$board/mm_usb.bin) -le 2097152; \
	  cp build/ensemble-$$board/mm_usb.uf2 artifacts/miniMIDI-ensemble-$$board.uf2; \
	  picotool info artifacts/miniMIDI-ensemble-$$board.uf2; \
	done

.PHONY: test-ensemble
test-ensemble: ensemble-pack
	$(CXX) -std=c++20 -O2 -Wall -Wextra -ffp-contract=off -Ibuild/ensemble-pack -Ibuild/ensemble -Ibuild -Isrc -Iengine/duet \
	  -Iensemble -Iensemble/dsp-vm/include -Iensemble/patchbay/include -Iensemble/sequencer/include -Iensemble/sequencer/examples \
	  -DMM_ENSEMBLE=1 -DMM_DUET=1 -DDSP_FIXED=1 -DDSP_NATIVE_CHAIN=1 -DDSP_PHASE_BITS=32 -DDSP_PRECISION=16 \
	  tests/ensemble.cpp engine/duet/engine.cpp ensemble/band.cpp ensemble/patchbay/src/engine.cpp \
	  ensemble/sequencer/src/*.cpp ensemble/sequencer/examples/grooves.cpp build/ensemble-pack/libdsp.a -o build/test-ensemble
	build/test-ensemble

.PHONY: studio studio-pack studio-page
studio-pack: ensemble-pack
	EMCMAKE="$(EMCMAKE)" python3 studio/pack.py
	python3 host/export.py build/studio/profile.json

studio-page: studio-pack
	python3 studio/standalone.py
	python3 -B host/pages.py

STUDIO_BOARDS ?= pico pico2
studio: studio-page
	@set -e; for board in $(STUDIO_BOARDS); do \
	  cmake -G Ninja -S firmware -B build/studio-$$board -DPICO_BOARD=$$board -DCMAKE_BUILD_TYPE=Release \
	    -DMM_ENGINE="$(abspath studio)" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON; \
	  cmake --build build/studio-$$board --parallel 6; \
	  arm-none-eabi-size build/studio-$$board/mm_usb.elf; \
	  test $$(stat -c %s build/studio-$$board/mm_usb.bin) -le 2031616; \
	  cp build/studio-$$board/mm_usb.uf2 artifacts/miniMIDI-studio-$$board.uf2; \
	  picotool info artifacts/miniMIDI-studio-$$board.uf2; \
	done

.PHONY: test-studio
test-studio: studio-pack
	cmake -G Ninja -S ensemble/dsp-vm -B build/studio-host -DCMAKE_BUILD_TYPE=Release -DDSP_CORE_ONLY=ON \
	  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 "-DCMAKE_CXX_FLAGS=-DMM_STUDIO=1 -DMM_DUET=1"
	cmake --build build/studio-host --target dsp --parallel 6
	$(CXX) -std=c++20 -O2 -Wall -Wextra -ffp-contract=off -Ibuild/studio-host -Ibuild/studio -Ibuild -Isrc -Iengine/duet \
	  -Istudio -Istudio/parts -Iensemble -Iensemble/dsp-vm/include -Iensemble/patchbay/include -Iensemble/sequencer/include \
	  -Iensemble/sequencer/examples -DMM_ENSEMBLE=1 -DMM_DUET=1 -DMM_STUDIO=1 -DDSP_CORE_ONLY=1 \
	  -DDSP_FIXED=1 -DDSP_NATIVE_CHAIN=1 -DDSP_PHASE_BITS=32 -DDSP_PRECISION=16 \
	  tests/integrated.cpp studio/engine.cpp studio/band.cpp ensemble/patchbay/src/engine.cpp \
	  ensemble/sequencer/src/*.cpp ensemble/sequencer/examples/grooves.cpp build/studio-host/libdsp.a -o build/test-integrated
	build/test-integrated
