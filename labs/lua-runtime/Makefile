JOBS ?= 6
EMS ?= /opt/emsdk/upstream/emscripten
PLAYWRIGHT_PYTHON ?= /opt/browser-venv/bin/python
export PATH := $(PATH):$(EMS)
.PHONY: all native test web check clean sanitize serve bench pico baseline
all: native web
native:
	cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build -j $(JOBS)
baseline:
	cmake -S . -B build-off -G Ninja -DCMAKE_BUILD_TYPE=Release -DMM_LUA=OFF
	cmake --build build-off -j $(JOBS)
test: native
	ctest --test-dir build --output-on-failure
	python3 tests/ports.py
web:
	emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build-web -j $(JOBS)
	emcmake cmake -S tide -B build-web/tide -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build-web/tide --target tide_web -j $(JOBS)
	if test -f build-r69/wasm/CMakeCache.txt; then cmake --build build-r69/wasm --target rehearsal -j $(JOBS); fi
	if test -f build-r86/wasm/CMakeCache.txt; then cmake --build build-r86/wasm --target surfaces -j $(JOBS); fi
	if test -f build-r93/wasm/CMakeCache.txt; then cmake --build build-r93/wasm --target recall -j $(JOBS); fi
	python3 tools/web.py
serve: web
	python3 -m http.server 8108 --directory dist
check: test web
	node tests/parity.cjs
	python3 tests/golden.py
	$(PLAYWRIGHT_PYTHON) tests/browser.py
sanitize:
	cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMM_SAN=ON
	cmake --build build-san -j $(JOBS)
	build-san/tests
bench: native baseline
	build/benchmark
	python3 tools/measure.py
	build-off/cadence
	build/cadence
pico:
	bash tools/pico.sh
clean:
	rm -rf build build-web build-off build-san build-pico build-pico-off build-tide build-tide-pico build-tide-pico2 dist

.PHONY: tide tide-check
tide:
	cmake -G Ninja -S tide -B build-tide -DCMAKE_BUILD_TYPE=Release
	cmake --build build-tide -j $(JOBS)
	bash tide/boards.sh
	build-tide/render
	python3 tide/audio.py
tide-check: tide
	$(PLAYWRIGHT_PYTHON) ensemble/test.py
	$(PLAYWRIGHT_PYTHON) tide/browser.py

.PHONY: r69
r69:
	bash r69/check.sh
	bash r69/boards.sh
	$(MAKE) web

# Offline by design. Only the assigned bench runner may open serial ports.
.PHONY: r43
r43:
	bash r69/check.sh
	bash r43/build.sh
	python3 r43/check.py
	$(MAKE) web

.PHONY: r86 r86-bench
r86:
	bash r86/check.sh
	$(MAKE) web
r86-bench:
	bash r86/build.sh
	bash r86/bench.sh
	python3 r86/analyze.py

.PHONY: r93 r93-sanitize
r93:
	bash r93/check.sh
	$(MAKE) web
r93-sanitize:
	bash r93/prepare.sh
	cmake -G Ninja -B build-r93/san -DCMAKE_BUILD_TYPE=Debug -DMM_SAN=ON -DMM_R93=ON -DMM_R69=ON -DMM_R86=ON
	cmake --build build-r93/san --target recall -j $(JOBS)
	ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 build-r93/san/recall > build-r93/san.csv
	cmp build-r93/san.csv r93/results/trace.csv

.PHONY: r118 r118-check r118-link
r118:
	bash r118/build.sh
	bash r118/web.sh
	node r118/parity.mjs
	$(MAKE) web
r118-check: r118
	bash r118/faults.sh
	bash r118/bench.sh
	bash r118/arm.sh
	$(PLAYWRIGHT_PYTHON) r118/browser.py
r118-link:
	bash r118/link.sh

.PHONY: r107 r107-check r107-link
r107:
	bash r107/check.sh
	bash r107/web.sh
	node r107/parity.mjs
	python3 r107/package.py
r107-check: r107
	bash r107/sanitize.sh
	$(PLAYWRIGHT_PYTHON) r107/browser.py
r107-link:
	bash r107/link.sh --console

.PHONY: r129 r129-check r129-link
r129:
	bash r129/build.sh
	cmp r129/results/trace.csv build-r129/trace.csv
	cmp r129/results/report.txt build-r129/report.txt
	bash r129/web.sh
	node r129/parity.mjs
	python3 r129/package.py
r129-check: r129
	bash r129/sanitize.sh
	$(PLAYWRIGHT_PYTHON) r129/close.py
	$(PLAYWRIGHT_PYTHON) r129/browser.py
r129-link:
	bash r129/link.sh --console
