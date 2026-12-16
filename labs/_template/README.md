# Portable C++ lab starter

Optional C++20/CMake scaffolding: a gain example, native tests, shared WASM fixtures, browser workbench and an optional Pico link probe. **Use it to develop the full experiment, not as a separate validation exercise.** Adapt tools, names and layout as needed.

```text
include/ + src/   portable C++
tests/            checks and fixtures
web/              interactive workbench
platform/         WASM binding and optional Pico adapter
examples/         native usage
benchmarks/       measurements
tools/ + docs/    commands and reference notes
```

Copy from the repository root; the helper preserves briefs and refuses other collisions:

```sh
python3 labs/tools/new_lab.py synth-engine --apply
```

From the resulting lab directory, with Python 3.9+, CMake 3.25+, Ninja and a C++20 compiler:

```sh
python3 tools/lab.py native             # build + CTest
python3 tools/lab.py wasm               # activate an emsdk first
python3 tools/lab.py serve --port 8000   # serve build/wasm/web
```

Open `http://127.0.0.1:8000/`. The web UI calls C++ through WASM and includes scenario import/export and smoke tests. It contains no synth or audio playback yet. Replace the sample with the experiment; there is no required implementation sequence.

Available helpers: `doctor`, `sanitize`, `parity`, and `pico`. Use them when relevant. `parity` runs WASM under Node, not in a browser. `pico` needs an installed SDK via `PICO_SDK_PATH` and an ARM compiler; it only builds a link probe. Missing hardware tooling need not block the experiment.

`toolchains.json` records starting references, not mandatory versions. Use a suitable installed Emscripten SDK, activate its environment (`EMSDK` and `emcc`), and record the versions that work. The WASM preset expects the usual emsdk directory layout; adapt it when needed.

The [gain API notes](docs/architecture.md) describe only the example. [Recorded checks](docs/verification.md) are not verification of a copied or modified experiment. Keep a concise README covering usage, recovered functionality, important changes, useful test results and Pico limitations; further reports are optional.
