# Sources

This experiment adapts Jill's [miniMIDI integration at 0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src). The `mm` module registry, CLI shorthand, startup sequence, configuration records and format grammar come from that work. The bounded field traversal follows `lua_pack/pack.cpp`, including low-bit-first field order. The new implementation replaces borrowed addresses and unchecked native casts. See the [repository license](../LICENSE).

[Lua 5.4.8](https://www.lua.org/ftp/lua-5.4.8.tar.gz) is included as the upstream source archive. See the MIT notice at the end of its src/lua.h. This is the Lua 5.4 series used by the original integration.

Duet uses the [sibling VM](../vm/NOTICE.md) on core 1. Its Lua instrument adapter forwards events to that rack and both USB MIDI outputs.
