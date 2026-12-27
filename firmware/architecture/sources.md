# Source register and further reading

[Architecture overview](README.md) · [Research interpretation](06-toolchains-and-reuse.md) · [Evidence boundaries](07-evidence-and-validation.md)

This register distinguishes **project requirements**, **internal implementation evidence** and **external technical references**. External documentation was reviewed for this architecture baseline on 26 December 2026. URLs containing `latest`, `main` or `master` may evolve; pin source/tool versions when adopting an implementation. No third-party code is imported merely by linking to it here.

Internal v2 links use the reviewed snapshot `f27b454c4caa476c75c3afefbd4c97003e65ae07`; the earlier v1 inspection uses `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`. These snapshots are evidence, not a requirement that future work use stale code.

## Requirements and supplied evidence

<a id="u-decisions"></a>
### U-DECISIONS · Architecture discussion with Jill

The design requirements come from the miniMIDI v2 architecture discussion culminating on 26 December 2026: browser-side planning; native packages independent of memory profiles; direct/context linking; shared arenas; asynchronous services; stable performance bindings; SWD-controlled flashless workers; no mandatory native-code sandbox; numerical equality as best effort. The discussion is not a public technical source. Its final decisions are recorded in [the overview](README.md#architectural-decisions), rather than using earlier exploratory proposals as requirements.

<a id="u-crossing"></a>
### U-CROSSING · Crossing 1.5 footprint

[Preserved supplied report](evidence/crossing-1.5-footprint.md). Source: Jill's pasted agent report, not an independently repeated analysis by this documentation change. Supports the reported asset/software split and approximate linked sizes, not a measured future kernel/module budget.

## miniMIDI repository evidence

<a id="r-original"></a>
### R-ORIGINAL · Earlier shared buffers

- [v1 `mod_DSP.h`](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h): track/slot/sample storage and relative indexing.
- [v1 `mod_USB_Audio.cpp`](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp): separate read/write cursors and channel packing.
- [v2 analysis of the original designs](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/docs/original-buffers.md): connects the code with the earlier PowerPoint/Excel design material. References to those design files here are through that analysis, not a new inspection of every original slide/cell.

<a id="r-rings"></a>
### R-RINGS · History/current/future windows

[Audio Buffers ADR 0002](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0002-preconfigure-track-windows.md). Defines power-of-two tracks, PCM16/48 kHz, 32-frame intervals and recycling of the far-future region. Its four historical sizes and three-future-slot example are not mandatory capacities for every new Memory Profile.

<a id="r-writable-rings"></a>
### R-WRITABLE-RINGS · Deliberately shared and editable history

[Audio Buffers ADR 0004](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0004-writable-circular-tracks.md). Supports overwrite versus explicit accumulation, shared-history edits and preserving prepared future audio. It does not imply a snapshot for every reader.

<a id="r-cooperative"></a>
### R-COOPERATIVE · Read visibility and cooperation

[Audio Buffers ADR 0005](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0005-cooperative-playback.md). Explains independent consumers, actual copy/fetch time, and the difference between intentional shared edits and an undefined C++ data race.

<a id="r-clock"></a>
### R-CLOCK · Shared audio frame count

[Audio Buffers ADR 0006](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0006-count-tdm-frames.md). TDM frame sync, common start, local track rotation and the distinction between audio time and sequencer time.

<a id="r-wire-slots"></a>
### R-WIRE-SLOTS · In-flight intervals and receiver timing

[Audio Buffers ADR 0011](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0011-keep-wire-slot-numbers.md) and [ADR 0013](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/audio-buffers/docs/adr/0013-use-two-slots-for-r02.md). Preserve wire interval identity; distinguish the current in-flight interval from completed input and scheduled output. Measured/proposed leads differ by fixture.

<a id="r-order"></a>
### R-ORDER · Local execution and named resources

- [DSP-VM ADR 0010](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/docs/adr/0010-single-core-patch-execution.md): local ordering, shared writes and phase sequencing.
- [ADR 0017](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/docs/adr/0017-device-buffer-map.md): device storage/window properties.
- [ADR 0019](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/docs/adr/0019-link-named-buffers-at-installation.md): private/instrument/shared names, placement and lifetime.

The new trusted native architecture does not automatically inherit every runtime validation requirement of the old VM.

<a id="r-r16"></a>
### R16 · Native execution and flash contention

[Report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r16/README.md), [placement matrix](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r16/results/matrix.csv), [PSRAM analytical model](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r16/results/psram.csv). Physical RP2350 experiment, but the PSRAM CSV uses assumed rates. Its complete-job maxima are not individual memory-access latencies.

<a id="r-native-r17"></a>
### R17 · Small native modules on RP2350

[Report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r17/README.md), [ABI](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r17/abi.hpp), [loader](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r17/loader.hpp), [linker script](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r17/voice.ld), [build flags](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r17/modules.sh). Includes 2 KiB slots, physical loading and a restricted/stateless guest model; extend it deliberately for general engine state.

<a id="r-native-pool"></a>
### R35 / R36 · Shared dependencies, fixups and pool movement

[R35 report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r35/README.md), [offline packer](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r35/pack.py), [pool implementation](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r35/pool.hpp), [R36 physical report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r36/README.md). The packer explicitly handles a constrained relocation set; the 1 KiB page experiment is not the final 2 KiB allocation contract.

<a id="r-native-later"></a>
### R132 / R159 · Program libraries and functional parity

[R132 Atlas](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r132/README.md), [pack/ABI](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r132/PACK.md), [object sizes](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r132/results/objects.csv); [R159 rack](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r159/README.md), [check record](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/r159/results/check.txt). Useful loader/shared-resource and digital equivalence evidence; observe their explicit physical-versus-emulated boundaries.

<a id="r-storage"></a>
### R138 and sampler studies · Real storage work

[R138 report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/object-store/r138/README.md), [file API contract](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/object-store/r138/API.md), [sampler R14](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/dsp-vm/sampler/r14/README.md). Read-ahead, stalls, source formats and consumption must be budgeted separately. R138's PiZero name refers to an RP2040 board.

<a id="r-sequencer"></a>
### R160 and module measurements

[R160 score/tape](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/sequencer/r160/README.md), [R158 ARM section report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/patchbay/r158/results/arm.txt), [R164 SDK link report](https://github.com/NevynIt/miniMIDI-v2/blob/f27b454c4caa476c75c3afefbd4c97003e65ae07/labs/virtual-rig/r164/results/sdk.txt). Historical fixture sizes, not independent future-module budgets. The newer supplied Crossing report remains separately attributed.

## Hardware and transport references

<a id="h-rp2040"></a>
### H-RP2040

[Raspberry Pi RP2040 product documentation](https://www.raspberrypi.com/products/rp2040/) and [datasheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf). Primary source for Cortex-M0+, internal SRAM, XIP and debug capabilities. It does not imply RP2350-style native writable PSRAM mapping.

<a id="h-rp2350"></a>
### H-RP2350

[Raspberry Pi RP2350 product documentation](https://www.raspberrypi.com/products/rp2350/) and [datasheet](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf). See the memory map, XIP/QMI and debug chapters for SRAM banks, memory-mapped external memory, instruction fetch and SWD. A shared physical resource or address window is not a real-time throughput guarantee.

<a id="h-sdk"></a>
### H-SDK

[Pico SDK hardware APIs](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html). QMI, XIP cache, DMA and PSRAM initialization/configuration interfaces. Pin a supported SDK release before selecting functions; no minimum SDK version is frozen by this document.

<a id="h-flash"></a>
### H-FLASH

[Pico SDK high-level APIs](https://www.raspberrypi.com/documentation/pico-sdk/high_level.html) and [hardware APIs](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html). Read the flash execution/programming constraints and `flash_safe_execute` guidance. Correctness requires considering all flash users, not only the call site initiating a write.

<a id="h-uf2"></a>
### H-UF2

[Microsoft UF2 specification and tools](https://github.com/microsoft/uf2). Describes addressed blocks and target family information. It does not guarantee that an arbitrary board's boot flash, electrical design or update policy is compatible with one image.

<a id="h-webserial"></a>
### H-WEBSERIAL

[MDN Web Serial API](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API). Browser availability, secure-context and permission requirements. A static documentation viewer is not automatically a hardware-enabled deployment application.

<a id="h-psram-benchmark"></a>
### H-PSRAM-BENCHMARK

[RP2350 `bench_xip.c` benchmark by eightycc](https://gist.github.com/eightycc/478033e458a2fd6b7da95a5c4c082679). External, author-published benchmark source for sequential transfers and XIP/cache paths on a Feather RP2350. Useful for reproducing experiments; not miniMIDI hardware evidence, not a bound for random accesses, and no earlier chat throughput figure is adopted as a specification here.

## ELF, compiler and browser-toolchain references

<a id="t-elf"></a>
### T-ELF · Generic ABI

[Xinuos gABI: ELF header](https://gabi.xinuos.com/elf/02-eheader.html), [sections](https://gabi.xinuos.com/elf/03-sheader.html), [symbol table](https://gabi.xinuos.com/elf/05-symtab.html), [relocation](https://gabi.xinuos.com/elf/06-reloc.html), [program headers](https://gabi.xinuos.com/elf/07-pheader.html). Authoritative distinctions between object-file sections, executable loading segments and typed relocation records.

<a id="t-arm-elf"></a>
### T-ARM-ELF · Arm-specific relocation rules

[Arm ELF ABI specification (`aaelf32`)](https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst). Consult the actual relocation formulas, Thumb handling and instruction encodings. Do not implement relocation by scanning for words that merely resemble addresses.

<a id="t-ld"></a>
### T-LD · GNU linker

[GNU ld options](https://sourceware.org/binutils/docs/ld/Options.html). Reference for relocatable linking (`-r`), retention of relocations (`--emit-relocs`) and section/link controls. Retaining records does not automatically make a linked firmware position-independent.

<a id="t-gcc"></a>
### T-GCC · Freestanding and C++ options

[GCC C++ dialect options](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html) and [code-generation options](https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html). Check the precise meaning of exception, RTTI, local-static, PIC and unwind options against the chosen toolchain. Compiler flags complement, rather than replace, the packer's section/import audit.

<a id="t-browser-compilers"></a>
### T-BROWSER-COMPILERS

[binji/wasm-clang](https://github.com/binji/wasm-clang) and [msorvig/llvm-wasi](https://github.com/msorvig/llvm-wasi). Demonstrations/build approaches for compiler tools hosted in WebAssembly/WASI. They do not, on their own, deliver miniMIDI's ARM/RISC-V sysroot, native package format or target validation.

<a id="t-emscripten"></a>
### T-EMSCRIPTEN

[Emscripten dynamic linking](https://emscripten.org/docs/compiling/Dynamic-Linking.html). Main/side-module concepts and linking tradeoffs. Check the current toolchain's supported details; use this as a browser backend reference rather than treating WASM memory as executable ARM RAM.

<a id="t-emulators"></a>
### T-EMULATORS

[rp2040js](https://github.com/wokwi/rp2040js), [Unicorn](https://github.com/unicorn-engine/unicorn), [unicorn.js](https://github.com/AlexAltea/unicorn.js). Different scopes and versions; validate the required CPU model, instruction coverage and device model. CPU execution tests are not physical deadline measurements. Review each project's license before embedding its implementation.

## Dynamic loader implementations

<a id="l-micropython"></a>
### L-MICROPYTHON

[Native module documentation](https://docs.micropython.org/en/latest/develop/natmod.html), [`mpy_ld.py`](https://github.com/micropython/micropython/blob/master/tools/mpy_ld.py), [`nativeglue.h`](https://github.com/micropython/micropython/blob/master/py/nativeglue.h), [`dynruntime.h`](https://github.com/micropython/micropython/blob/master/py/dynruntime.h). The fixed exported API and offline package construction are the relevant patterns. Its supported sections and architecture restrictions are narrower than the proposed miniMIDI engine-module contract.

<a id="l-zephyr"></a>
### L-ZEPHYR

[Zephyr LLEXT overview](https://docs.zephyrproject.org/latest/services/llext/) and [shell-loader sample](https://docs.zephyrproject.org/latest/samples/subsys/llext/shell_loader/README.html). Practical architecture-specific ELF extension loading. A source of design and relocation lessons, not a decision to introduce an RTOS.

<a id="l-udynlink"></a>
### L-UDYNLINK

[bogdanm/udynlink](https://github.com/bogdanm/udynlink). Experimental Cortex-M dynamic linking with explicit compiler/language constraints. Its README and license describe the reuse boundary; test before adapting it to general C++ engine modules.

<a id="l-contiki"></a>
### L-CONTIKI

[Contiki dynamic-loader documentation](https://github.com/contiki-os/contiki/wiki/The-dynamic-loader). Historical embedded loading reference. Useful background, not evidence of a current miniMIDI-compatible implementation.

<a id="l-uf2loader"></a>
### L-UF2LOADER

[madcock/uf2loader](https://github.com/madcock/uf2loader). SD/application-loading reference for PicoCalc-related RP targets. Loading a complete application and resolving fine-grained native-module imports are different tasks.

## DSP languages and audio deployment

<a id="d-faust"></a>
### D-FAUST

[Faust project](https://faust.grame.fr/), [language/compiler introduction](https://faustdoc.grame.fr/manual/introduction/), [library documentation](https://faustlibraries.grame.fr/), [library sources](https://github.com/grame-cncm/faustlibraries). Reusable DSP algorithms and code generation; generated target efficiency and memory fit still need measurement.

<a id="d-faustwasm"></a>
### D-FAUSTWASM

[grame-cncm/faustwasm](https://github.com/grame-cncm/faustwasm). Browser/Node compiler and audio integration. Distinguish generating WASM audio code from running an ARM cross-compiler in the browser.

<a id="d-faust-ide"></a>
### D-FAUST-IDE

[Faust Web IDE](https://faustide.grame.fr/). Interactive authoring and listening reference. An interface example, not the miniMIDI deployment application.

<a id="d-faust-license"></a>
### D-FAUST-LICENSE

[Faust FAQ](https://faustdoc.grame.fr/manual/faq/). Explains compiler versus generated-code licensing. Check the licenses of selected libraries, architecture files and support code independently.

<a id="d-cmajor"></a>
### D-CMAJOR

[Cmajor getting started](https://cmajor.dev/docs/GettingStarted) and [licensing](https://cmajor.dev/docs/Licence). Audio-language and generation alternative; GPLv3/commercial licensing. Small-MCU freestanding integration remains an evaluation item.

<a id="d-hvcc"></a>
### D-HVCC

[Wasted Audio hvcc](https://github.com/Wasted-Audio/hvcc) and [documentation](https://wasted-audio.github.io/hvcc/). Supported Pure Data graphs to C/C++; inspect supported objects, runtime output and the relevant licenses before porting.

<a id="d-owl"></a>
### D-OWL

[Rebel Technology OwlProgram](https://github.com/RebelTechnology/OwlProgram). Embedded native audio program framework with multiple authoring paths. Study its wrappers and deployment model; its board/ABI assumptions are not miniMIDI's.

<a id="d-openware"></a>
### D-OPENWARE

[OpenWare Faust integration](https://www.openwarelab.org/Faust/). Concrete Faust-to-embedded-audio workflow. An online compilation service is not proof of entirely client-side compilation.

## How to cite new evidence

Add a source pin, exact artifact/build flags, target, workload, measurement method and boundary. State whether a result is physical, emulated, host-only or analytical. Prefer the original code, specification or measurement over an earlier conversational summary. Keep numerical claims close to their source and do not silently replace measured maxima with estimated hardware limits.
