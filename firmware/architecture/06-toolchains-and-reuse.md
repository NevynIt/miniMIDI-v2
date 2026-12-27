# 06 · Source languages, toolchains and existing systems

[Overview](README.md) · [Previous: deployment](05-build-and-deployment.md) · [Next: evidence and validation](07-evidence-and-validation.md) · [Annotated sources](sources.md)

## Reuse the frontend; standardize the module boundary

miniMIDI should not require musicians to write assembly, nor bind its runtime architecture to one language. The stable boundary is the native package, its resources and its C-callable ABI. Different frontends can produce that package.

```mermaid
flowchart TB
  C[C / C++ source] --> CC[Target compiler]
  F[Faust source + libraries] --> FC[Faust code generator]
  FC --> CC
  A[Existing miniMIDI DSP assembly] --> AC[Native backend preserving instruction semantics]
  P[Other frontends: Cmajor or supported Pd graphs] --> AD[Code-generation adapter]
  AD --> CC
  CC --> ELF[ELF objects and diagnostic symbols]
  AC --> ELF
  ELF --> PK[Module packer: sections, interfaces and requirements]
  PK --> MP[Reusable architecture-specific package]
  MP --> PL[Performance linker and planner]
  PL --> HW[Per-processor images]
  FC --> WP[WASM preview backend]
  WP --> TEST[Browser rehearsal and comparison]
```

This is a target workflow, not an assertion that all arrows are already implemented. In particular, the existing DSP assembler does not become an optimizing native compiler merely because it can already produce bytecode. Its native backend must implement the chosen instructions' arithmetic and state semantics and be checked against the existing interpreter/reference.

### C and C++

C/C++ is the first reference frontend because the engine and prior native experiments already use it. A small freestanding adapter exposes lifecycle functions and resource declarations. It should support both direct resource symbols and context fields without forcing the author's DSP logic to know the device's arena size.

Standard compiler optimization remains valuable: inlining, constant propagation, loop fusion and register allocation can remove work that a per-instruction VM cannot. The final linked code must nevertheless be inspected for unexpected helper calls, stack use, duplicated tables and runtime-library imports. The native ABI described in [chapter 03](03-native-modules-and-linking.md) is deliberately narrower than “any C++ program”.

### Faust

[Faust](sources.md#d-faust) is the leading DSP-language candidate. Its compiler can generate C/C++ and WebAssembly, and its libraries cover oscillators, filters, envelopes, delays and other synthesis/effect building blocks. [FaustWasm](sources.md#d-faustwasm) provides a browser/Node integration; the [Web IDE](sources.md#d-faust-ide) is a useful authoring precedent.

For miniMIDI, add an architecture adapter that binds generated processing, parameters, state and tables to the module ABI. Audit initialization, allocation, numerical format and library calls. A FaustWasm audio preview is not automatically an ARM cross-compiler. Arbitrary library algorithms are not guaranteed to fit a 2 KiB unit or run efficiently on an M0+; generated fixed-point suitability must be tested rather than assumed. The objective is reuse of appropriate algorithms, not loading the entire ecosystem into each MCU.

Illustrative Faust source:

```faust
import("stdfaust.lib");
freq = hslider("Frequency", 440, 20, 20000, 1);
gain = hslider("Gain", 0.2, 0, 1, 0.01);
process = os.osc(freq) * gain;
```

The miniMIDI wrapper, not this source alone, would establish buffer bindings, parameter ownership and target arithmetic.

### Cmajor and Heavy / Pure Data

[Cmajor](sources.md#d-cmajor) is another purpose-built audio language with C++/WebAssembly generation paths. It is an alternative frontend worth evaluating for event/audio behavior and readable source. Its fit for the small freestanding targets, emitted dependencies and package size still needs a prototype. Its licensing is dual GPLv3/commercial; do not describe it simply as an unrestricted permissive library.

[Heavy, maintained as hvcc](sources.md#d-hvcc), compiles a supported subset of Pure Data graphs into C/C++. It provides a visual-authoring option, not compatibility with every arbitrary Pd external or patch. A miniMIDI adapter would still need to bind generated state, events and audio to the same module contract.

These choices are independent of whether the runtime is direct-linked or context-linked. A frontend can be supported progressively; all frontends do not have to ship before the native-module architecture becomes useful.

## OWL: the closest audio deployment precedent

[Rebel Technology's OwlProgram](sources.md#d-owl) supports native audio programs authored through several languages/frameworks, including C++, Faust and Pure Data. Its build/deployment workflow demonstrates the usefulness of compiling musical programs away from the target and loading native results into an embedded audio environment. [OpenWare's Faust guide](sources.md#d-openware) describes its integration and online/offline workflows.

Reuse the separation of authoring, generated DSP, platform wrapper and deployment. Do not equate an online compiler service with compilation entirely inside the browser, or assume its target memory model/ABI matches RP2040/RP2350. OwlProgram is a GPL-licensed codebase: source reuse requires checking the exact files and retained notices.

OWL is also a reminder to separate **algorithm portability** from **device packaging**. The same Faust program may be useful across platforms while its audio adapter, UI bindings, loader format and hardware assumptions differ.

## Dynamic linking and loader references

The goal is not to import a desktop dynamic linker or an RTOS. Existing systems show which mechanisms can be kept small and which complexity can remain offline.

| Reference | What to study | Boundary for miniMIDI |
|---|---|---|
| [MicroPython native modules](sources.md#l-micropython) | Offline ELF-object processing, compact packages and an explicit exported function table | Its `.mpy` runtime and supported sections are not our full engine-module contract |
| [Zephyr LLEXT](sources.md#l-zephyr) | Architecture-specific ELF relocation, loading and export handling | It is a Zephyr subsystem, not a requirement to adopt Zephyr |
| [udynlink](sources.md#l-udynlink) | Small Cortex-M-oriented linking design and position-independent data | Experimental project; its stated compiler/language limitations must be checked |
| [Contiki dynamic loader](sources.md#l-contiki) | Longstanding embedded ELF loading and symbol-resolution patterns | Historical design reference, not a validated RP2350 drop-in |
| [miniMIDI R17 / R35 / R36](sources.md#r-native-pool) | Existing package inspection, address fixups, shared dependencies and execution tests | Extend the supported sections/ABI; do not assume the prototype handles arbitrary C++ |
| [PicoCalc UF2 loader](sources.md#l-uf2loader) | Loading a complete application from media into RAM | Full-application loading, not fine-grained module linking |

### MicroPython's useful pattern

MicroPython's `mpy_ld.py` turns object files into native `.mpy` files, while `mp_fun_table` exposes a deliberate set of firmware services. `nativeglue.h` and `dynruntime.h` connect that table to module authors. This is a strong precedent for a small published ABI instead of exposing an entire firmware symbol table.

Its documented native-module restrictions include unsupported initialized data sections and other target-specific limitations. miniMIDI needs its own explicit `.data`/`.bss` and lifecycle contract; reusing the pattern is not the same as adopting the format unchanged. [Documentation and source entry points](sources.md#l-micropython).

### Why Zephyr and udynlink are still useful

LLEXT documents an architecture-dependent ELF extension system, including loading, linking and unloading. The useful material is its treatment of relocation and build/runtime contracts. The new miniMIDI baseline instead prepares a fixed performance layout offline, so it need not carry all runtime flexibility that an extension subsystem offers. [LLEXT](sources.md#l-zephyr).

udynlink explicitly describes itself as experimental, with a GCC-focused and primarily C-tested implementation. It is valuable for examining compact Cortex-M mechanics, but it does not establish support for all the C++ state, initialization or compiler versions our engine modules may need. [udynlink](sources.md#l-udynlink).

## Compiling inside the browser

There are two distinct compilation tasks:

1. Compile an algorithm to **WASM** for the browser to execute.
2. Run a compiler **inside WASM** that emits machine code for an MCU target.

They are not interchangeable. [wasm-clang](sources.md#t-browser-compilers) and [LLVM-WASI](sources.md#t-browser-compilers) are relevant precedents for running compiler tools in a WebAssembly environment. A miniMIDI distribution still needs deliberately selected ARM/RISC-V backends, target headers, compiler support libraries, linker scripts, packer and test fixtures. Their browser download/startup cost should be measured and cached separately from runtime module size.

Keep the compiler version, target options and generated artifacts reproducible. Heavy compilation can run in a web worker so the UI remains usable. A native computer build using the same inputs is a valid parallel workflow; no runtime firmware interface should depend on which host produced the image.

The browser also runs the planner, symbol resolver, section allocator, flash deployment builder and static capability checks. These are preparation tools, not code that must accompany every instrument onto a coprocessor.

## Native Linux and WebAssembly loading

Linux can use platform shared objects for a reference runtime, but each build still matches the processor and OS ABI. A Linux `.so` is not the same compact binary as an M33 package. The conceptual module interface, resources and test fixtures can remain common.

[Emscripten main/side modules](sources.md#t-emscripten) provide a WebAssembly dynamic-linking route. WebAssembly executable code and callable function references are not ordinary bytes in linear memory; an ARM-style “copy bytes and jump to their address” loader cannot simply be reused. A browser backend can instantiate WASM modules and bind their imports/context, or use a statically linked reference for an initial rehearsal implementation. State which method a test actually exercises.

The design therefore has a shared **logical module system** with target-specific executable loading mechanics. This does not weaken the portable engine contract; it prevents the contract from accidentally depending on one processor's address model.

## Preview, emulation and numerical equivalence

Use complementary test paths:

```mermaid
flowchart LR
  S[Same algorithm and configured inputs] --> W[WASM functional preview]
  S --> N[Native host reference]
  S --> A[Actual ARM binary in CPU emulator]
  S --> H[Physical target with real HAL]
  W --> C[Compare samples, state and event timing]
  N --> C
  A --> C
  H --> C
```

[rp2040js](sources.md#t-emulators) is relevant for RP2040 browser emulation. [Unicorn](sources.md#t-emulators) has already been used by miniMIDI's ARM tests; [unicorn.js](sources.md#t-emulators) is a browser-port reference. Do not assume a JavaScript port supports exactly the same CPU/features as the current Python fixture without checking it.

A WASM build tests the algorithm and adapter. Executing the actual MCU binary tests code generation, relocation and relevant CPU semantics. A physical board tests real clocks, DMA, cache behavior, peripherals and deadline margins. None substitutes for all the others.

Numerical equality is a **best-effort goal**. For fixed-point paths, define width, saturation, rounding, overflow behavior, table contents and random seeds and retain byte-exact fixtures where available. For floating-point paths, record precision, fused operations, mathematical implementations and denormal behavior, then choose useful tolerances. Matching source text alone is not proof of bit identity.

Event frame positions, ordering, source rate and block scheduling must also match before a sample comparison means anything. Compare the digital engine output before browser/OS resampling or analog conversion. No universal cross-platform bit-perfect requirement is imposed on every future module.

Target-code validation is also a build deliverable. A restricted generated module must have bounded loops, workload, calls and memory access; inspect final linked machine code and use compatible ARM emulation to count executed instructions and exercise paths with an offline execution cap. Calibrate cycle bounds on actual hardware with simultaneous DMA/IRQ/other-core traffic. Do not equate emulator instructions with cycles or finite observed maxima with a proven WCET. Every frontend (C/C++, Faust or another selected generator) must satisfy the same [timing admission contract](08-module-execution-and-timing.md); the toolchain rejects or marks unqualified unsupported cases rather than inserting per-sample runtime metering.

## Reuse and licensing ledger

Keep a per-package record of original project, source revision, compiler version, generated-code provenance and applicable notices. The compiler's license, its support runtime, the DSP source libraries and the architecture wrapper can have different terms. Faust's [FAQ](sources.md#d-faust-license) explicitly distinguishes the compiler from the generated program; that is not permission to discard licenses on input algorithms or wrapper code.

For any copied code, inspect the license in the pinned source tree rather than relying on a short label in this survey. No third-party implementation is vendored by this documentation change. Selection of a reference system does not yet select it as a shipped dependency.

## Recommended incremental path

Begin with the existing C++ kernels and the shared memory/ABI contract. Demonstrate one direct-linked and one context-linked module, including a real writable state section, on M0+ and M33. Then add a larger engine component and a cyclic import test. Introduce a Faust adapter after the package boundary is demonstrated, followed by additional frontends as useful.

Preserve the current VM as a reference and optional module rather than making it a mandatory execution layer. This makes the work incremental without discarding useful algorithms, tests or browser interfaces already developed.
