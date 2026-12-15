# Portable C++ lab starter

Version **0.1.0**. A small end-to-end scaffold, not an experiment implementation or a shared runtime. Copy it into one lab and keep that lab independently buildable. The integer gain example is deliberately disposable; it does not prescribe the synth's sample format, API or architecture.

**Evidence:** native Release and ASan/UBSan tests passed during preparation. WASM compilation, native/WASM parity, real-browser execution and Pico cross-building remain **pending**. See [docs/verification.md](docs/verification.md). The first synth agent should validate/fix these paths before developing the experiment.

## Layout

```text
include/lab/         public C++ API (rename for the experiment)
src/                 portable implementation
platform/wasm/       thin C ABI bridge
platform/pico/       optional SDK compile/link probe
examples/            headless native consumer
benchmarks/          host-only benchmark
tests/unit/          C++ tests; no third-party test framework
tests/fixtures/      hand-reviewed vectors shared with WASM
web/                 plain HTML/ES modules, workbench and smoke tests
tools/               local build/test/serve helpers
docs/                audit, architecture, verification, risks, porting
```

## Native quick start

Run commands **from this directory** (or invoke `tools/lab.py` by its path). Requires Python 3.9+, CMake 3.25+, Ninja and a C++20 compiler. The runner is initially oriented to Linux/macOS; Windows tool activation needs independent validation.

```sh
python3 tools/lab.py doctor
python3 tools/lab.py native
python3 tools/lab.py sanitize
./build/native/lab_example
./build/native/lab_benchmark
```

The native task configures, builds and runs CTest. The sanitizer task uses a separate build directory and requires native GCC/Clang. Direct equivalents are `cmake --preset native`, `cmake --build --preset native`, and `ctest --preset native`. Test checks remain active in Release builds.

## WASM and browser

`toolchains.json` pins the initial Emscripten candidate to **3.1.64**, not to `latest`. Activate that SDK before building. With an already installed emsdk checkout, the usual setup is:

```sh
# In your external emsdk checkout; not part of this repository:
./emsdk install 3.1.64
./emsdk activate 3.1.64
. ./emsdk_env.sh
# Return to this lab directory:
python3 tools/lab.py wasm
python3 tools/lab.py parity
python3 tools/lab.py serve --port 8000
```

Open `http://127.0.0.1:8000/`. The build produces `build/wasm/web/lab.mjs` and `lab.wasm` and copies the UI and fixtures alongside them. **Serve the build output**, not `web/`, and do not open it using `file://`. No npm packages, CDN, backend, device permissions or cross-origin-isolation headers are required by the intended single-threaded baseline. This hosting path remains to be verified in a real browser.

The workbench processes a complete sample block using C++, shows results/errors, imports/exports scenarios, resets the example, and has a **Run browser smoke tests** button. That button exercises actual WASM fixtures, block/error handling, and repeated create/dispose. Its callable test is `web/tests/smoke.mjs`; a browser runner can observe `document.body.dataset.smoke`. Also manually check process/reset/import/export and network/console errors. There is intentionally no audio playback in the generic starter.

`parity` compares native and Node-hosted WASM results against the same vectors. It is **not** a browser test. The next agent should record a browser name/version, actual test output and a screenshot or automated test artifact. The Node reference version is 22.16.0. Change tool pins explicitly and repeat verification rather than silently accepting a different SDK.

## Optional Pico probe

With an externally installed Pico SDK at a recorded exact revision and an ARM toolchain, set `PICO_SDK_PATH`, then run `python3 tools/lab.py pico`. It builds an RP2040/Pico ELF link probe only. It does not flash hardware, exercise timing, or implement an audio driver. PC/WASM tasks do not require the SDK. See [docs/pico-port.md](docs/pico-port.md).

## Instantiate an existing brief

From the repository root:

```sh
python3 labs/tools/new_lab.py synth-engine          # preview only
python3 labs/tools/new_lab.py synth-engine --apply  # explicit copy
```

The initializer preserves an existing `BRIEF.md`, does not copy build/cache files, and refuses other file collisions. It does not modify the source template. The copied verification record is reset to **not run**; template evidence never establishes that an experiment is verified. For the selected first assignment, read `labs/synth-engine/START_HERE.md` before copying. Do not seed all twelve labs automatically.

## Working agreements

Read `AGENTS.md`, the experiment's existing brief, and the parent labs guidance. Keep the starter generic and replace the sample algorithm as the lab grows. No sibling lab, root build or firmware change is required. Code dependencies: the C++ standard library only; build/adaptation tools are external. No legacy or third-party algorithm code was copied into the sample. This scaffold makes no new license grant; follow the repository's licensing policy before redistribution.

Official tool references: [CMake presets](https://cmake.org/cmake/help/v3.25/manual/cmake-presets.7.html), [Emscripten CMake builds](https://emscripten.org/docs/compiling/Building-Projects.html), [modularized output](https://emscripten.org/docs/compiling/Modularized-Output.html), [emsdk 3.1.64](https://github.com/emscripten-core/emsdk/releases/tag/3.1.64), [Pico SDK](https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html).
