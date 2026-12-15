# Agent guidance for miniMIDI Labs

## Mission and scope

Complete or reimplement one experiment as a small, independently useful engineering project. Read this file, `labs/README.md`, and your lab's `BRIEF.md` before changing anything. Treat the brief's goals as proposed lab requirements and its source section as historical evidence; do not confuse either with a verified implementation.

Own only `labs/<assigned-lab>/`. Do not modify sibling labs, these shared files, firmware, hardware, root build configuration, or repository-wide workflows without a separate explicit assignment. Work on a dedicated branch/worktree. Do not start other agents, merge another agent's work, or integrate your result into the product automatically.

## Begin with evidence, then a small vertical slice

1. Read the actual legacy source at the pinned revision. Create a short legacy audit identifying implemented behavior, stubs, defects, dependencies, licenses, and unverified claims. A filename or an earlier summary is not a substitute for reading the code. Record inaccessible references as such.
2. Define scope, public API, observable semantics, resource limits, and measurable acceptance criteria. Record what you retain, simplify, replace, or intentionally omit. Do not silently change the original idea or promise every possible feature.
3. Implement one feature through the complete path: C++ core -> native automated test -> WASM build -> interactive web control -> inspectable result. Then expand. Avoid spending the entire project building scaffolding.
4. Test failure cases and boundaries as seriously as examples that work. A completed experiment must explain its limitations and conclusions, not merely display a successful demo.

## Portable C++ core

- Default to C++20 and CMake, with target-local settings and explicitly recorded toolchain versions. Validate the selected language features with native, Emscripten, and intended Pico toolchains. A justified alternative standard is acceptable if documented.
- Keep algorithms independent of Pico SDK headers, TinyUSB, the DOM, JavaScript, an application singleton, wall-clock time, filesystem paths, and operating-system services. Put adapters at the edges. Inject time, I/O, storage, randomness, and callbacks where relevant.
- The same core sources must run natively and in WASM. Platform optimizations need a portable reference path and equivalence tests; do not maintain unrelated implementations for each platform.
- Define fixed-width storage and serialized formats explicitly. Do not serialize native structs, C++ bitfields, host pointers, `size_t`, or ABI padding. Use validated IDs/offsets at persistent and browser boundaries. Do not assume the desktop pointer width equals the Pico's.
- Separate control/setup work from real-time work. The bounded processing profile must avoid allocation, blocking I/O, logging formatting, unbounded iteration, and contended locks on its hot path. Setup-time allocation and convenient host tooling are allowed when their limits are documented.
- Document ownership, lifetimes, reentrancy, thread assumptions, capacity exhaustion, and error reporting. Do not claim multicore safety just because a single-thread simulation works. Prefer simple explicit contracts to speculative abstractions.
- Project-owned implementation is C++. Existing upstream C dependencies, such as Lua, may remain C; isolate them, pin revisions, and preserve licenses. Python may support reference fixtures or development scripts, not replace the required portable core.

## Native and WASM verification

Provide one-command native configure/build/test instructions, CTest integration, reproducible benchmarks, and exact tool versions. Use warnings and appropriate native sanitizers. Include boundary tests, malformed-input tests, deterministic seeded/property tests where valuable, and an independent reference model where correctness is numerical or format-related. A generator and parser sharing the same bug are not an independent oracle.

Run shared fixtures through native and WASM builds. Require identical bytes/events for deterministic integer and serialization behavior; define tolerances and reasons for floating-point differences. Exercise the actual browser binding as well as the library, including loading, repeated reset/dispose, failure reporting, and at least one successful and one failing scenario in a real browser. Headless WASM execution alone is not browser verification.

Record every command, environment, seed, result, and relevant artifact in `docs/verification.md`. Clearly separate tests run, tests merely written, tests blocked by the environment, and future hardware checks. Never fabricate a pass, benchmark, coverage percentage, or Pico timing estimate. State what a benchmark measures and whether its number is host, browser, simulated, or physical-device evidence.

## Interactive workbench

The web app is an exploration and debugging instrument, not a marketing demo. Provide sensible defaults, editable inputs, run/pause/step/reset where applicable, actual internal-state views, visible errors, and scenario export/import for reproducible failures. Render data obtained from C++, not invented intermediate states. Show the library/build version and limits in use.

Prefer clear HTML/SVG/canvas views, timelines, tables, and diagrams over long explanations. Images may complement precise technical views, but cannot substitute for observable execution. Keep UI code and test fixtures separate from the core.

Use a small explicit WASM bridge with documented buffer ownership and lifetime. Transfer blocks instead of per-sample browser calls. Preserve 64-bit values without silently rounding them through JavaScript numbers. After memory growth, refresh any affected views rather than retaining stale buffer references.

The baseline workbench must run without hardware, accounts, a backend, or browser device permissions. Prefer a single-threaded build initially. Optional threads, shared memory, audio worklets, Web MIDI, or WebUSB must have documented hosting/browser requirements and a deterministic fallback. Provide the exact build and local serving commands; do not claim deployment unless performed. Audible demos start muted and require an explicit user action.

## Independence and dependencies

Do not wait for another lab to finish. Use a minimal local interface, deterministic fixture, or clearly labeled test double. Do not quietly copy a sibling implementation or introduce circular dependencies. Before reuse, agree a versioned contract and preserve a standalone test path. Keep dependency revisions and license notices reproducible; do not silently fetch an unpinned latest version during configuration.

No common service, shared runtime, or diagnostics framework is a prerequisite. Request shared changes separately instead of broadening your write scope.

## Suggested layout and required documentation

Create folders when they contain useful work, not empty placeholders:

```text
labs/<lab>/
  BRIEF.md                 # starting assignment; annotate justified scope changes
  README.md                # actual status and runnable commands
  CMakeLists.txt           # standalone project, no firmware build dependency
  include/                 # public API
  src/                     # portable implementation
  tests/fixtures/          # reusable positive, negative, and replay cases
  benchmarks/
  examples/                # small headless/native usage
  web/                     # browser UI and browser tests
  platform/wasm/           # binding only
  platform/pico/           # compile-check/example when available
  docs/legacy-audit.md
  docs/architecture.md     # semantics, API, formats, decisions, diagrams
  docs/verification.md     # reproducible evidence, including native/WASM parity
  docs/pico-port.md        # dependencies, resource budgets, target gaps
  docs/risks.md            # open defects, assumptions, debt, and deferred work
```

A small lab may combine documentation files if all topics remain easy to find. Keep generated binaries and build trees out of source control unless explicitly required as small fixtures. Do not add a root workflow without agreement; provide locally runnable scripts first.

## Pico readiness and completion

Target RP2040 portability first, and document RP2350 considerations separately; do not depend on capabilities available only on the latter without declaring a distinct profile. The library or embedded-facing loader/output must not need a browser, host OS, or desktop address space. Document RAM, stack, heap, code-size observations, worst-case work bounds, configuration knobs, and adapters still needed. Cross-build the embedded-facing slice when a suitable SDK/toolchain is available and record the precise board/target and flags. Mark unavailable checks as pending.

Shared completion requirements:

- A documented C++ API and behavior contract, with tested error paths and resource limits.
- Native automated tests and benchmarks with reproducible commands and evidence.
- A working WASM workbench exercising the same core, shared fixtures, and browser binding tests.
- A legacy audit and a reasoned conclusion: reuse, redesign, keep as a reference, or retire.
- Pico porting notes and honest separation of compile evidence from hardware evidence.
- An up-to-date risk/debt register and an integration handoff describing inputs, outputs, ownership, assumptions, and remaining validation.

Use separate evidence labels: **native tested / WASM tested / Pico cross-built / hardware verified**. Do not mark the whole project complete when a required item is blocked; deliver useful partial work with precise outstanding items. Hardware verification is a later gate unless explicitly included in the assignment.

## Toolchain reference starting points

Consult and record the versions actually used; these links are guidance, not pinned dependency versions:

- [Emscripten: building CMake and other projects](https://emscripten.org/docs/compiling/Building-Projects.html)
- [Emscripten: C++/JavaScript interaction](https://emscripten.org/docs/porting/connecting_cpp_and_javascript/Interacting-with-code.html)
- [Emscripten: optional WASM audio worklets](https://emscripten.org/docs/api_reference/wasm_audio_worklets.html)
