# Lua runtime and binary packing

**[RP2350 target and planned 8 MiB PSRAM](../orchestration/rounds/TARGET.md)** · Configure VM or native instruments from the same setup script. Select indexed libraries by identity and preset. Playback must survive script completion.

**Goal:** complete Jill's Lua control environment and structured binary-packing work so it can configure and interact with modules from PC and browser consoles. Follow [shared guidance](../AGENTS.md).

## Original work

Read [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src): `mod_Lua.cpp/.h`, `lua_pack/pack.cpp/.h`, `cli_impl.cpp`, module bindings and `App.cpp`. [todo.md](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md) describes startup scripting and configuration ideas. Recover the existing field/array/nested-structure packing logic and examine its pointer-width assumptions.

## Full experiment

Develop runtime lifecycle, module registration and bindings, script execution/startup, interactive consoles, output/errors, resource management and a usable pack/unpack API. Complete structured fields, arrays, nested values, bitfields and field-dependent lengths, with explicit portable formats. Host addresses must not become persistent packed data.

Use upstream Lua and reuse Jill's integration code where sound; the task is not to rewrite Lua itself. Provide representative modules and configuration interactions without waiting for physical UART/USB or sibling labs. Keep control scripting separate from per-sample audio processing, and expose only deliberate host capabilities with sensible execution/memory limits.

The web app should run scripts, inspect bindings and runtime state, explore packing formats and bytes, and replay useful examples beyond a single mock call. Support the console workflows the original integration was meant to enable.

Test scripts, binding errors, lifecycle/resource handling and packing behavior across native/WASM. Explain the recovered API, important changes and Pico memory/integration needs. Deliver a useful scripting environment and packing toolkit, not just an embedded interpreter that prints a string.
