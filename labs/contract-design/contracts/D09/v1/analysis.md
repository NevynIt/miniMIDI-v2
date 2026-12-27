# D09 · Lua execution evidence and qualification gap

Research cutoff 2026-12-27. Primary tree 02ef8fe5eff1ce802d3f761bc6118b2fbe1ca3a6. Followed 84 unique predecessor commits by git show from the [four approved inputs](handoff.json). Compared D04R bounds, D05 transfer retirement, D06 dispatch and D08 applied state against their exact headers and guides. D01–D03R supply lifetime and result types. D07 supplies object pinning. No provider changes.

## Decisions and conflicting evidence

The architecture in firmware/architecture 01, 02, 03, 05, 07 and 08, inventory 03/07 and history c2d6f01b, e67adad3, 3a51b721 places optional I11 in Interaction. Lua authoring on a computer and an optional qualified runtime are different deployments. Preserve one PB chain and at most one granted RR step per core per block. The following rows are prior evidence inspected, distinct from the [new probes](acceptance.md).

| Source | Observation and consequence |
|---|---|
| v1 [App.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp) and [mod_Lua.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Lua.cpp) | Early lua.PreInit creates one state and opens libraries so modules register methods. Keep explicit bindings. Remove boot dependence and unrestricted libraries from the baseline. |
| labs/lua-runtime docs/adr 0001–0006, src/runtime.cpp, console.cpp, pico/stack.hpp and docs/results.md | Live state, recovery, startup and source folders survive VM loss. A shared environment allowed deleting a method across three workspaces. Independent states cost 51777 vs 20471 bytes in that host case. Use disposable private states. A temporary C stack shared after cooperative unwind cannot serve as persistent stacks for asynchronously interrupted jobs. |
| R07 be022f0b play.cpp, afterglow.lua, error.lua and expected.csv | Prepared playback outlives Lua. The 32 KiB and 20000-instruction fixture limits do not prove response time. Preserve ordered accepted edits on later failure. Validate drafts privately before an indivisible swap. |
| R43 results/transcript.txt and README at e34a9a8d | CDC runaway while UART remained usable, explicit interruption, DTR reset and native recovery after heap release. Useful liveness example only. UART has no automatic disconnect. Keep independent control, explicit session loss and no VM-owned Panic path. |
| R118 1fb5464c author.hpp, HANDOFF and results/faults.txt | Lost acknowledgment required readback. Framing errors, duplicates, five detach points and 128 blocks without TX room motivate backpressure and no blind retry. Block 4000 in a 48-frame fixture is no fixed API boundary. |
| R129 b636c096 gesture.hpp, turns.lua and results/report.txt | Lua prepared movements and exited. Two 64-byte banks plus control state took 148 bytes. Stale writes, missing edges, clock gaps and disconnect preserve the old take. Runtime pickup and automation remain native. |
| Firmware/R260 66564b93 mapping.c and R261 22f87315 console261.c, header, evidence.txt and golden.csv | Keep bounded macro progress outside the interpreter. R261 uses a 128-instruction hook, eight resumptions and one pending action. Queued 123 resumes with applied 100. Other cases include LIMIT, MEMORY, DENIED, BUSY retry, locked execution, detach, full TX and stale feedback. Same note hash 2937560146 across ten outcomes. No hard execution claim. |
| R261 size evidence vs firmware/architecture 07 | R261 relocatable core and adapter text 62837/61889 bytes on M0+/M33. Step alone estimates 112/96 stack bytes. Peak requested live bytes in string failure 30307. Neither these nor the approximate 56 KiB Crossing attribution include every transitive resource. Link closure, stack and heap accounting are separate. |
| Firmware/R214 255a7591 scheduler.c and golden.csv, R282–284 integration, D06 checks | The 40 R214 rows contain three deferrals, three RR overruns and two deadline faults. A deferral preserves a turn. A late return can be reported only after it happens. R284's 96 met deadlines for a different workload do not qualify Lua. Require independent supervision. |

## Three candidate mechanisms

| Approach | What survives a turn | Admission decision |
|---|---|---|
| Stock coroutine and count hook | Lua frames and explicit continuations. A legal hook yield returns to the resumer. No arbitrary suspended native stack | Adopt for offline work. Parsing, a single opcode, binding, string operation, reallocation, emergency GC, error handling or close can exceed a time allowance. A timer flag checked by this same hook inherits the gap. |
| Restricted resumable interpreter | Explicit private continuation for every interruptible operation including native and collector microsteps | Possible only after bounding the longest indivisible segment, stack, allocations, metamethods and all bindings. Restrict or exclude unbounded operations. High implementation and compatibility cost. No new interpreter here. |
| Timer-interrupted native context for Lua alone | Private VM heap, persistent native stack and architectural context, even inside C/GC | Candidate for V06 only. Expiry must switch to the owner within a proven reserve, or defer to a proven nearby safe point. Never run timer-driven VM cleanup or unwind an arbitrary C call in an ISR. No general RTOS or preemption of other modules. |

A timer alarm is insufficient if interrupts are masked or a higher-priority handler monopolizes the core. Bound timer quantization, pending IRQ latency, nesting, critical sections, bus stalls, save/restore and dispatch. Save hardware and software register frames, correct stack pointer, exception return, privilege/control and interrupt state. Account for optional floating-point and lazy stacking on the actual M33 build. Verify M0+ separately. Include scheduler/IRQ stacks and guards, native recursion, Lua stack growth, allocator metadata, fragmentation, realloc overlap, scratch strings, GC debt and close handlers. Isolate libc state, allocation and device access. Suspension holding a shared allocator lock, port reservation, live buffer borrow or indispensable service is inadmissible. A private VM halfway through GC must remain untouched until its exact context resumes. No concurrent API calls into it.

At 150 MHz and 48 kHz one 32-frame period is 100000 cycles. A hypothetical 10000-cycle turn with 2500 cycles of entry, bounded expiry latency, save and return permits at most 7500 execution cycles. Include resume overhead and all helper closures. Do not spend D06 service and margin twice. A 128-instruction cap has no equivalent fixed cycle count. A synchronous D04R call may be made only under its own inclusive bound with enough remaining time, otherwise defer before starting or use a copied request. Budget each queue, CPU submission, completion and reply separately. Asynchronous latency may be indefinite. A pending action never blocks music.

## Primary comparisons and reuse

Accessed 2026-12-27. The [Lua 5.4 manual on C continuations](https://www.lua.org/manual/5.4/manual.html#4.5) and [hook rules](https://www.lua.org/manual/5.4/manual.html#lua_sethook) explain why a yielding C binding uses lua_yieldk, and why only yieldable line/count hook contexts with zero results support this technique. The [official debug source](https://www.lua.org/source/5.4/ldebug.c.html) illustrates VM dispatch. The online branch identifies 5.4.9. Checked the actual 5.4.8 archive in R261 separately, especially ldebug.c count dispatch, ldo.c yieldability and lmem.c emergency full collection on allocation failure. Stopping routine GC cannot remove that failure path. The probe links unmodified Lua 5.4.8 under the MIT license in R261/LUA-LICENSE.txt. No Lua source in the header.

The [FreeRTOS V11.2.0 Cortex-M33 port](https://raw.githubusercontent.com/FreeRTOS/FreeRTOS-Kernel/V11.2.0/portable/GCC/ARM_CM33_NTZ/non_secure/portasm.c) is an MIT-licensed comparison for PendSV, stack limits and conditional floating-point saves. Its task-switch machinery establishes neither board compatibility nor bounded preemption here. No port code imported. The miniMIDI scheduler stays cooperative.

## Inventory

Inspected the complete primary capability catalogue and package plan. Rows describe composition or another owner's responsibility. Only I11 directly needs Task. The probes exercise its interfaces with the clock, scheduler, attachment and edit contracts. No claim to run every package.

| Unit | Capabilities | Relationship to optional Lua |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Keep transformations and held releases native |
| P02 · Timed MIDI generators | M19, M35, M36 | Precompute generators and echo commitments |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Apply admitted mix settings independently |
| P04 · Modulation processors | M24, M25, M26 | Use ordered applied controls only |
| P05 · Musical transport and sync | M28, M29 | Native transport, Stop and jump |
| P06 · Sequencer and automation player | M30, M34, M37 | Publish validated scores and automation |
| P07 · MIDI history and record tap | M33 | Snapshot routed history before export |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Load prepared patches |
| P09 · FM and phase-modulation synth | M51 | Precompute operators |
| P10 · Additive, harmonic and formant synth | M52 | Prepare partial sets offline |
| P11 · Sample and GM playback | M56, M58 | Preload zones or request service |
| P12 · Drum instrument and kits | M57 | Prepare kit actions, own choke locally |
| P13 · Instrument rack and layered voice engine | M49, M59 | Validate layers and voice limits |
| P14 · Delay and modulated delay effects | M60, M62 | Bind history without VM aliases |
| P15 · Reverb and spatial return | M61 | Prepare return parameters |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Consume applied levels |
| P17 · Resample and PCM conversion | M65 | Convert in bounded native work |
| P18 · Audio analysis and test signals | M66 | Send copied measurements |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Separate interpreter, independent timing proof |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Expose only explicit native bindings |
| P21 · Audio capture and tape runtime | M78, M79 | Request capture, keep drain native |
| P22 · MIDI–CV/Gate mapping | M84 | Never delegate gate release |
| P23 · Network and MIDI Room coordinator | M90 | Transport validated requests and epochs |
| P24 · Stream and prefetch manager | M77 | Independent stream service |
| I01 · APC Key 25 surface | M39 | APC continues without scripts |
| I02 · P85 Wrap and generic piano surface | M40 | P85 retains native release ownership |
| I03 · Local panel and gesture surface | M41 | Panel offers controls and independent Panic |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Derive lamps from applied snapshots |
| I05 · HID/XY modulation surface | M43 | Normalize HID before mapping |
| I06 · Web/desktop/mobile session surface | M44 | Keep sessions and navigation distinct |
| I07 · LCD HAT surface | M45 | Render LCD without VM |
| I08 · OLED and text/status renderer | M46 | Preserve OLED recovery status |
| I09 · Control Learn and gesture macros | M48 | Prepare mappings, run pickup natively |
| I10 · Library browser and mMedia surface | M83 | Isolate audition from persistent selection |
| I11 · Lua runtime and programmable console | M72 | Private script continuation and command boundary |
| L01 · Patchbay and graph-control library | M13, M21 | Request wiring edits at owner cuts |
| L02 · Shared values and parameter library | M27 | Read copied registers and submit checked changes |
| L03 · Session and applied-state library | M38 | Match applied receipts before wake |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Commit inactive score revisions |
| L05 · Asset, program and instrument library | M71, M74 | Validate program tokens |
| L06 · VFS and object-store library | M73 | Asynchronous source folders |
| L07 · Media import and file codecs | M75, M76 | Import or convert offline |
| L08 · Project persistence, take management and recall | M80, M82 | Save validated images without live VM pointers |
| E01 · Bootstrap and recovery | M01 | Boot and recover without interpreter |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Provide owner scheduling and timer evidence |
| E03 · Early UI / BIOS | M07 | No BIOS recapture |
| E04 · Device and stack registry | M09 | Invalidate detached sessions |
| E05 · Stack and compute deployment | M10 | Distribute prepared artifacts |
| E06 · TDM and remote buffer exchange | M11 | No remote VM stack transfers |
| E07 · Diagnostics and minimal console | M12 | Native diagnostics and recovery |
| E08 · Numerical and native primitives | M67 | Qualify math helper closure |
| E09 · Performance and prepared-image manager | M08, M81 | Activate validated plans only |
| T01 · Configuration compiler and authoring | M85 | Compile authoring scripts to prepared data |
| T02 · Native compiler, packer and offline linker | M86 | Audit linked code and binding ABI |
| T03 · Resource and timing planner / deployment builder | M87 | Reserve CPU, stacks, IRQ and memory |
| T04 · Workbench, editor and simulator | M88 | Isolate workspace preview |
| T05 · Test, probe and conformance tools | M89 | Replay failure, expiry and continuity |

## Replay obligations

Across PC, browser, mobile, Pi Zero and both Pico families compare ordered applied actions, error recovery, disconnect, held notes, teardown and playback with the workspace omitted. Build-specific native backends require independent qualification. Host and WASM parity cannot establish IRQ timing. For unrestricted, Circuit Tracks and Rhythm profiles, preserve frame 31/32 crossings, launch cuts, automation order, held edits, probability decisions, repeated flips, choke and independent sustained voices. Keep old prepared state until the actual owner cut. A late script result cannot backdate a cue. V08 owns full local and compensated remote comparison. No profile-specific task branch.

V06 should test native reentry refusal, delayed timer delivery, masked intervals, deep C calls, allocator failure, collector and string work, corrupt or exhausted stack guards, reply loss and frozen teardown. Compare uninterrupted results and exact continuation state, PB output and missed deadlines over repeated expiries. Start offline. Require separately authorized measurements before live use. Omit the feature or keep isolated authoring if any bound is missing.
