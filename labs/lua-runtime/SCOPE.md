# Lua on a playing instrument

Working scope for the [Lua runtime and binary packing brief](BRIEF.md). The design interview is complete. Hardware access remains deferred. See the [glossary](GLOSSARY.md) and the [design decisions](docs/adr/).

**Design priority.** Use Lua to configure, test, experiment with and diagnose miniMIDI. Leave ordinary playback to the instrument after Lua exits. Spend flash where it saves scarce RAM or processor time. Make the costs of keeping Lua active visible. Allow musically strange settings and interactions, including results that vary from take to take.

## Scope review

| Lens | What makes this experiment convincing |
|---|---|
| Real-time engineering | Measure transitions as well as steady use. Try a patch that only fits once startup Lua releases its memory. While playing it, request another shell. Check the fate of held notes, settings and the console. |
| Raw evidence | Start with Jill's original sources, exact incoming bytes per port, accepted edits, applied values, allocator requests, linker maps, block timestamps, MIDI events and recorded samples. Include the failing input and its timing. |
| Methods and tools | Replay identical input through native C++ and WebAssembly. Use a counting Lua allocator, allocation failure injection, Arm linker maps, timed service and audio loops, ASan/UBSan, Playwright and independent Python byte fixtures. |
| Independent checks | Compare against the same instrument built without Lua. Allocate and use the recovered RAM for voices or a delay line. Check held notes and releases, sample continuity, settings read back from modules, and exact packed bytes in both directions. |

### What Jill's code reveals

- [UART](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_UART.cpp#L13-L44) and [USB CDC](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_CDC.cpp#L23-L43) have separate prompts. Both send commands to the same Lua environment. Keep the useful console conventions and test interference explicitly.
- [App startup](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp#L90-L159) attempts [`boot.lua`](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Lua.cpp#L41-L47) before USB and synth initialization. Exercise configuration before the target module is running, and make boot failures visible.
- [File reads](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_SD.cpp#L399-L425) use the SD card. The [USB storage callbacks](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MSC.cpp#L37-L86) refuse host access while the firmware has it mounted. The original console handlers show interactive evaluation. The source review found no established serial upload format for whole scripts.
- [The format notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/lua_pack/pack.h#L7-L38) describe a 32-bit pointer. [The encoder](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/lua_pack/pack.cpp#L652-L658) uses the machine's pointer width. The original [Lua build](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/lua/luaconf.h#L122-L150) also uses 32-bit numbers. Test whether values survive the Lua interface as well as the byte conversion.

## Rewritten experiment prompt

Complete the entire [brief](BRIEF.md) under the [lab guidance](../AGENTS.md). Build on Jill's integration and packing work, retain attribution and explain replacements. Use upstream Lua and the same portable C++ implementation on PC and in a browser. Keep the lab independently runnable. Keep Lua out of per-sample processing.

Demonstrate one continuous performance with the following steps.

1. **Configure and release.** From a startup script, configure a route, an instrument and a control mapping. Generate and pack a wavetable using the idea in [Jill's notes](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/todo.md#L126-L147). Install it, release Lua, play the instrument and operate the mapping. Account for every retained byte, including the samples that now belong to the instrument.
2. **Control while playing.** Run USB serial and two UART consoles together with independent input, globals, history, output and errors. Discover bindings, edit a sound and recall a scene. Observe the applied value in the workbench. Measure the cost of each open shell and what closing it releases.
3. **Provoke interference.** Stall a reader, flood output, interrupt a runaway script, fail an allocation, disconnect during a command and try concurrent edits. Track what the other players hear and which commands actually took effect. Replay a recorded interaction with one changed command. Use controlled inputs for regression checks and allow free experimentation in live use. Measure the incremental cost of diagnostics.
4. **Exchange real bytes.** Reuse the record across native and browser runs and a representative serial exchange. Exercise named fields, repetition, fixed and field-dependent arrays, nested structures, strings and bitfields. Specify width, byte and bit order, bounds and numerical precision. Check expected bytes independently, including malformed, truncated and out-of-range data. Never persist host addresses.

Build an interactive workbench that runs these scenarios, exposes the shell and module state, shows formats alongside bytes, and saves reproducible examples. Make the same behaviours testable without the browser.

### Measurements and choices

Compare builds with Lua removed and available but dormant, then measure startup, one-shot scripts, one and three open shells, background scripts and return to dormancy. Measure optional features separately, including any cost while disabled. Repeat open, fail and close cycles. Record flash, fixed RAM, stack and heap peaks, largest usable allocation, playable capacity, time to first prompt and teardown cost. Separate transport and instrument costs from Lua's incremental cost.

Time the longest gap in USB and MIDI service, including parsing, native calls, garbage collection, output and shutdown. Record worst command latency for another shell, MIDI loss and jitter, missed audio deadlines and actual discontinuities at 48 kHz with 64-frame blocks. Compare equal work delivered in bursts and short turns. State workload, duration, observed limits and measurement overhead. Label host simulation, target builds and physical observations separately. Follow the [shared bench rules](../environment/USB.md).

Prototype each choice an experiment can settle. Start by comparing independent Lua states with isolated environments sharing a state under the same workload and memory limit. Compare scheduling, allocation and reclamation strategies against the same musical and failure tests. Recommend and implement the option supported by the evidence. Bring product trade-offs and preferences that measurement cannot resolve to Jill. Record agreed decisions before independent execution.

## Agreed scope · Round 1

| Decision | Operator expectation |
|---|---|
| 1. Music takes priority | [Reserve no Lua heap](docs/adr/0002-recovery-without-a-lua-heap.md). If a new shell cannot fit, keep playing and report the refusal through a small native recovery console. |
| 2. Quiet shells | A quiet shell keeps its private state by default. Exit or confirmed disconnection releases it. Offer an optional inactivity timeout, particularly for UART. Silence alone gives no evidence of disconnection. |
| 3. Playable startup | [Restore a saved configuration without Lua](docs/adr/0003-boot-without-lua.md). An optional `boot.lua` can customize startup. A missing or broken script must leave a playable instrument. |
| 4. Local operators | USB and UART consoles have equal authority over the [instrument's settings](docs/adr/0001-instrument-owns-live-configuration.md). Shell workspaces are private. Expose deliberate, bounded module operations and allow restrictions to be added later. |
| 5. Compatibility | Preserve `mm`, `?expression` and useful format syntax. Replace unsafe pointer interfaces, resolve format ambiguities explicitly and show migrations with examples. The original help spells the binding table `mM`, but the code creates `mm`. |
| 6. Hardware evidence | The resource investigation requires measurements on a physical Pico. Use RP2040 as the constrained case. Proceed independently with PC and WASM. Report the board investigation as open until a separately authorized, exclusive bench run supplies the evidence. |

## Agreed scope · Round 2

| Decision | Operator expectation |
|---|---|
| 7. Recovery console | Start each console in a small native interface. Show resource use and open shells, enter and leave Lua, interrupt a script or terminate another shell even if a new Lua state cannot fit. |
| 8. Background scripts | Normal playback must work after Lua exits. Any Lua activity that survives closing a shell requires explicit opt-in. See decision 13. |
| 9. Concurrent edits | Keep ordinary edits inexpensive. Avoid continuous conflict tracking and change subscriptions. See decisions 15 and 17. |
| 10. Boot and save | Factory defaults → valid saved configuration → optional staged startup changes → validate and apply → release unused Lua memory → play. Discard a failed script's pending changes. Save settings and script separately and explicitly. |
| 11. UART roles | Each UART can be assigned explicitly to a console or a binary device protocol. Demonstrate using the packer on a dedicated UART while another console controls the instrument. |
| 12. Physical validation | **Wait for Jill to assign the bench explicitly.** Once assigned, exercise a real USB serial console alongside audio and MIDI with both hardware UARTs in internal loopback. Keep replies out of the input stream. Test external peers if available and report external wiring separately. |

## Agreed scope · Round 3

| Decision | Operator expectation |
|---|---|
| 13. Execution modes | Use `run setup.lua` for one-shot execution with automatic cleanup, `lua` for an interactive shell and `start test.lua` for an explicitly requested background script. Show active work and let the operator stop it. |
| 14. Musical data | Generate 1,024 signed 16-bit samples, pack the 2,048-byte waveform, install it, close Lua and play it. Demonstrate the same separation for tuning tables, velocity curves, settings and musical patterns. |
| 15. Live consequences | [Apply live edits directly](docs/adr/0004-apply-live-edits-as-they-arrive.md). The last applied value wins. A subsequent error leaves completed edits in place. |
| 16. Artistic freedom | Allow extreme modulation, competing controls, unusual waveforms, arbitrary binary messages and intentional load tests. Preserve memory integrity and an independent way to interrupt execution. |
| 17. Diagnostics | Use on-demand snapshots, simple counters and optional tracing on the Pico. Allocate trace storage only on request. Put graphs, history, comparisons and replay on the computer. |
| 18. Module access | Combine musical controls with direct module calls, raw MIDI messages, named buffer access, configuration records and UART bytes. Keep exposed data accessible without requiring host addresses. |

## Agreed scope · Round 4

| Decision | Operator expectation |
|---|---|
| 19. Execution location | Run Lua on a computer and install the packed result on a device with no live interpreter, or run the source directly on miniMIDI. |
| 20. Script transfer | A plain terminal supports multiline input, upload, run, show and delete. The browser adds an editor. |
| 21. Sources | An [independent provider](docs/adr/0005-source-folders.md) supplies folders such as `/sd` and `/flash`. Media, allocation and device drivers belong to a separate experiment. |
| 22. Binary experiments | Edit raw bytes, decode at chosen offsets and reinterpret through other formats within buffer bounds. |
| 23. Boot effects | Keep staged settings reversible. Actual outgoing MIDI and UART messages take effect when sent and cannot be recalled. |
| 24. Notes | Exit leaves played notes alone. A native `panic` releases them independently of Lua. |
