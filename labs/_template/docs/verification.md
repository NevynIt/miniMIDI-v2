# Verification record

## Starter preparation — 2026-12-15

These results apply only to the generic `_template` sources prepared here, not to the synth or any copied/modified lab. The initializer replaces this record with a fresh pending record in the destination.

Environment: Linux x86-64 container; GCC 14.2.0; CMake 3.31.6; Node 22.16.0. Exact local commands below were run from the template directory (or with the equivalent absolute helper path). No hardware was connected.

| Check | Result |
| --- | --- |
| `python3 tools/lab.py native` | Passed: Release configure/build and CTest 1/1 |
| `python3 tools/lab.py sanitize` | Passed: Debug ASan/UBSan configure/build and CTest 1/1 |
| Native fixture/test runner | Passed: 14 vectors, error/no-write/in-place block cases, exhaustive 65,536-value unity sweep |
| `./build/native/lab_example` | Ran; output `-2000 0 2000 32767` |
| `./build/native/lab_benchmark` | Ran; 20,000 blocks of 128 samples; checksum 10066663. Host-only sanity check, not a target performance conclusion |
| `node --check` on the source `.mjs` files | Passed syntax checks only; not WASM or browser execution |
| Python helper syntax | Passed `python3 -m py_compile tools/lab.py` |
| `python3 labs/tools/test_new_lab.py` (repository root) | Passed: temporary-tree preview/copy, brief/handoff preservation, fresh evidence, collision/path refusal and new-lab creation |
| Copied standalone project | Native configure/build and CTest passed in a temporary directory outside the repository |
| WASM compilation | Not run: Emscripten unavailable in this container |
| `python3 tools/lab.py parity` | Not run: no WASM build |
| Real browser smoke and UI checks | Not run: no WASM build |
| Pico compile/link probe | Not run: target SDK/toolchain not configured |
| Physical hardware tests | Not run |

The first native build exposed a missing namespace closing brace in the newly written example; it was corrected before the successful runs. No benchmark thresholds or test coverage percentage have been established. The Emscripten pin is a reproducible candidate, not an already tested compatibility claim.

## Next validation pass

Record checkout/commit, operating system, compiler/SDK/Node/browser versions, exact commands, exit codes, test counts and artifacts. Run the WASM build, native/WASM comparison and a real-browser pass. Exercise load failures, process/error/reset, exported-scenario reimport and repeated client lifecycle. Browser tests may be automated with a separately pinned runner; the included smoke function can run directly from the workbench. Record Pico checks separately. After copying, rerun these gates in the destination before recording experiment evidence.
