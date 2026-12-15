# Lua control runtime and binary packing lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/lua-runtime/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Develop a portable C++ integration layer around Lua, with inspectable bindings, explicit resource limits, and reliable binary packing/unpacking. Explore a control/configuration environment, not per-sample audio processing. Upstream Lua may remain C; rewriting the language interpreter in C++ is not the task.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [mod_Lua.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Lua.cpp) and [mod_Lua.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Lua.h): runtime lifecycle and module registration starting points.
- [pack.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/lua_pack/pack.h) and [pack.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/lua_pack/pack.cpp): named fields, arrays, nested structures and bitfield-oriented binary packing work. The old format includes 32-bit size/pointer assumptions that need explicit redesign for portability.
- [App.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp): early Lua initialization and later module startup. This lab must remove dependence on the application singleton.

## Scope and boundaries

Provide create/reset/dispose, script execution, captured output/errors, deterministic mock host services, explicit binding registration and a versioned API. Pin Lua and document its numeric/build configuration. Test multiple independent states and recovery after errors.

Implement memory accounting and execution limits appropriate to the exposed operations. Instruction hooks alone do not bound a blocking native callback or all resource use: bound host calls separately and document the trust model. Disable filesystem/process/network access in the default workbench. Do not label the result a hardened hostile-code sandbox without evidence.

Specify packing types, byte order, numeric ranges, string rules, array lengths and field references independently of the host ABI. Reject malformed or oversized formats and buffers. Do not expose arbitrary host pointers as portable packed values; use an explicit handle format where a reference is needed. Treat old pointer-bearing formats as unsupported or provide a deliberately isolated migration tool.

No dependency on physical UART/USB, the full configuration compiler, a synth, or the parser lab. Mock bindings are sufficient. Keep the runtime in the control plane; any future real-time interaction should use a bounded command interface.

## First working slice

Run a script that calls one deterministic mock binding and packs a small named record, then unpacks it. Verify bytes and results natively and through a WASM console. Include syntax errors, a bounded infinite loop and an oversized allocation test before adding broader APIs.

## Web workbench

Provide a console/editor, output and error panels, binding inspector, memory/work counters and reset. Add a format editor, input object, hex bytes and unpacked result. Export script, mock inputs, format, seed and limits as a replay case. Preserve 64-bit integers across the browser bridge without implicit precision loss.

## Acceptance checks

- Lifecycle and repeated execution/reset/dispose without leaking runtime or binding state.
- Lua errors, host-binding errors, instruction exhaustion, allocator failure and bounded host operations.
- Independent runtime instances and deterministic scripts using injected time/randomness.
- Packing golden vectors, signed limits, exact large integers, nested structures, field-dependent lengths, bitfields and truncated data.
- Unsupported pointer formats, invalid references, extreme lengths and malformed syntax rejected predictably.
- Native/WASM parity under the same Lua numeric configuration; documented tolerance only where floating-point results require it.
- Clear cleanup and usable state after failures, with sanitizer and memory-accounting evidence.

## Pico handoff and completion

Document interpreter/library configuration, heap budgets, stack use, garbage-collection policy, callback lifetime/ownership and modules deliberately omitted. Preserve upstream license notices. Supply a minimal embedded integration example and a plan for servicing control work without entering the audio hot path. Apply the shared completion requirements and distinguish bounded trusted-script execution from a security guarantee.
