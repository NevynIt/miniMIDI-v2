# Sources

This experiment adapts Jill's [miniMIDI integration at 0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src). The `mm` module registry, CLI shorthand, startup sequence, configuration records and format grammar come from that work. The bounded field traversal follows `lua_pack/pack.cpp`, including low-bit-first field order. The new implementation replaces borrowed addresses and unchecked native casts. See the [repository license](../../LICENSE).

[Lua 5.4.8](https://www.lua.org/ftp/lua-5.4.8.tar.gz) is included as the upstream source archive. See the MIT notice at the end of its src/lua.h. This is the Lua 5.4 series used by the original integration.

The [DSP sources and patches](vendor/dsp/) are a snapshot of the miniMIDI DSP VM lab worktree on 17 December 2026, including local updates after 8bdc5b0. See the bundled [credits](vendor/dsp/NOTICE.md) and [license](vendor/dsp/LICENSE). The local VM header exposes its existing reset function so a panic can clear the effect history without allocating a new VM. No sibling checkout is needed.

The RP2040 probe adapts the miniMIDI USB descriptors lab's TinyUSB composite device, generated profile, audio/MIDI queues, diagnostics and example disk from its local worktree on 17 December 2026. Changes here connect the serial interface to the Lua lab, add UART stimulus and counters, and route the native synthesizer to the audio core. The [repository license](../../LICENSE) applies. The Pico SDK and TinyUSB come from the build environment.
