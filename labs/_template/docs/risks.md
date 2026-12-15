# Open risks and debt

| ID | Item | Required evidence or action |
| --- | --- | --- |
| T01 | Emscripten 3.1.64 pin, flags and ES-module packaging unverified here | Build with exact SDK; fix reproducibly; record any deliberate pin change |
| T02 | Browser delivery/lifecycle/UI and native/WASM parity not executed | Real-browser smoke plus UI/error/import/export checks; Node parity separately |
| T03 | Pico SDK/compiler not selected or cross-built | Pin versions, run link probe, record resource measurements; hardware remains separate |
| T04 | Raw C++/C ABI requires valid buffer lifetimes and no partial overlap | Keep explicit caller contract; add validated handles before accepting untrusted pointer-bearing input |
| T05 | Starter temporary browser buffers are not a live-audio architecture | Synth agent must preallocate for a real-time adapter; keep offline reference path |
| T06 | Only a small scaffold test suite, not a completed experiment | Add algorithm-specific independent-reference, boundary, failure and performance tests |
| T07 | Linux native preparation only; other platforms unverified | Validate platform setup and record exact support; do not claim Windows/macOS passes |

No shared runtime or library dependency on sibling labs is introduced. Close items with evidence, not by deleting the limitation from the README.
