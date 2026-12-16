# Starter checks

Historical preparation record for starter 0.1.0, dated 2026-12-15; not rerun by the guidance revision and not evidence for any experiment.

Recorded environment: Linux x86-64, GCC 14.2.0, CMake 3.31.6, Node 22.16.0.

| Check | Recorded result |
| --- | --- |
| `python3 tools/lab.py native` | Release build and CTest passed |
| `python3 tools/lab.py sanitize` | ASan/UBSan build and CTest passed |
| C++ tests | 14 fixtures, block/error cases and unity sweep passed |
| Native example and benchmark | Ran; host-only, not Pico measurements |
| JS/Python syntax and initializer tests | Passed |
| Copy outside the repository | Native build and tests passed |
| WASM build, parity, browser, Pico and hardware | Not run |

Guidance revision, 2026-12-16: Python syntax and focused helper checks passed. Temporary fixtures confirmed copying/preservation, fresh status and collision/path refusal. Mock tools confirmed that a different active Emscripten version is accepted while missing SDKs and build failures still report errors. These were helper checks, not a C++/WASM/browser/Pico build.

Keep useful results as the experiment develops; a short README summary can replace this file. Test the actual feature set, fix important failures, and distinguish runs from assumptions. These checks are available tools, not a mandatory ordered gate before feature work. The initializer resets this record when copying.
