# Manually started experiments

Read the [operating instructions](README.md) and [RP2350 target](TARGET.md) for all rounds. Follow any branch. Each round needs its own start request. S is a focused check, M a feature or bench trial, L a larger integration or investigation. **Requires** lists mandatory results. **Helpful** explains optional reuse and never blocks a start. Physical access, fitted equipment and today's audio window are separate conditions.

Jill can start independent rounds in parallel through the coordinator or directly with the labs. Use `python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py choices` for current options and `choices --after R13` to preview a move. See the [dependency map](MAP.md) for all branches.

## R01 | probe-hub | M | Hear each speaker through both microphones

Helpful R26 for waveforms and clipping traces.

Follow the [acoustic trial](../../environment/BENCH.md#acoustic-trial). Use B's existing meter, then A's mic with silent amp data. Start each speaker separately near silence. Record short test bursts locally through both mics as the level rises slowly. Stop at the first suspected distortion or earlier warning. Listen back and compare the last clean step with the suspect one. Never feed a live mic to a speaker. Report all four paths, uncertainty, missed frames, a conservative working level for each speaker and verified silence. A clean run up to the test ceiling is a valid result.

## R02 | audio-buffers | L | Play one phrase around three physical boards

Helpful R01 for local monitoring later, R26 for a tap at each hop.

Start from [Probe Hub's transport trials](../../probe-hub/docs/quiet-bench-results.md). A schedules stamped notes, B renders a real synth, C applies an unmistakable echo, A receives the wet PCM and sends USB capture to the computer. Use a short deterministic score and fixed routing first. Compare dry, bypass and processed captures to a local render, measure note-to-sample delay, late releases, overruns and worst service time. Keep both speakers off for this digital reference. Leave reusable traces for the simulator.

## R03 | sequencer | S | Make the jump itself playable

Helpful R26 for an independent event trace.

Jump from bar 2 to 9 over a program change, a release, a fade and a route edit. Only events actually due at the landing point and afterwards run. No chase, inferred release, replay or reset. Preserve previously handed-off work under the [stop agreement](../docs/adr/0002-stop-at-handoff.md). Test landing exactly on a cue, between cues, backward jumps and repeated jumps. Compare traces with straight playback and show how explicit Panic clears held sound. Document the audible difference.

## R04 | sequencer | M | Put program, route and automation cues on the score

Requires R03

Helpful R24 for a captured gesture to turn into a cue.

Add editable timed actions for instrument and effect selection, route groups and continuous parameters alongside notes, CC and tempo. Use test destinations first. Specify stable ordering for simultaneous cues, distinguish MIDI Program Change from a direct slot selection and round-trip the score. Demonstrate a switch at a downbeat, a pan fade and a jump over both. Publish a small timestamped fixture for the next owners.

## R05 | dsp-vm | M | Let one curve play several controls

Requires R04

Helpful R02 for measured transport offsets, R26 for signal inspection.

Use the [buffer model](../BUFFERS.md). Bind one named control to synth colour, echo feedback and pan with independent scaling. Compare a persistent cell, a per-frame window and interpolated timed changes. Demonstrate knob takeover and an LFO in execution order. On a simulated second board deliver timestamped updates to local memory. Verify offsets across block sizes, competing writers and skipped changes. Publish the bindings and trace.

## R06 | patchbay | M | Change the wiring on a beat

Requires R04

Helpful R02 for physical return timing, R05 for continuous control alongside route edits.

Consume the score fixture. Change a group of cables together, switch an effect and leave an unrelated part playing. Compare a held chord, a pending destination and a ringing Return. Cable edits create no messages. Demonstrate intentional missing releases, feedback and explicit Panic/Resume with a silent sink. Report the exact tick at which each change took effect.

## R07 | lua-runtime | M | Let the setup script finish

Requires R04 R05 R06

Helpful R12 for selecting a native sampler from Lua.

Give Lua bindings to select installed instruments and effects, bind controls, wire ports, load a sequencer file and start. Convert [Afterglow](../../usb-descriptors/studio/afterglow.lua) into finite setup plus a score. End the script, verify the next two passes with no Lua polling, and exercise an interactive edit afterwards. Supply a runnable project, error case and expected event trace.

## R08 | usb-descriptors | L | Give every Studio performance one lifecycle

Requires R07

Helpful R09 for an onscreen controller, R18 for live installation.

Integrate the handoffs into [Studio](../../usb-descriptors/STUDIO.md). Convert all six covers to Lua setup, sequencer playback, shared automation and explicit actions. Keep the same editors and project format where compatible. Play, modify, save and reopen each. Compare the simulated and board paths, including autonomous playback after controller disconnect. State which combinations fit and what remains unmeasured.

## R09 | apc-emulator | M | Embed an APC Key 25 anywhere

Helpful R19 for hardware MIDI traces from C.

New browser module. Start with GridPico web/apc, api/browser-midi.md and its MIT notice. Render the keybed, 40 pads, knobs, buttons, modifiers and transport. Provide independent MIDI output and feedback input APIs preserving port IDs. Exercise two isolated instances, multi-touch, keyboard, releases on focus loss and repeatable LED messages. Supply a standalone HTML example without Studio, a server or a physical device. Document deviations from the connected model.

## R10 | virtual-rig | M | Patch separate browser tabs together

Helpful R09 for a playable source and LED sink.

New browser module. Review GridPico connections and api/local-router.md. Connect three independent pages with named MIDI ports, discovery, cable editing, ordered timestamps, trace and disconnect cleanup using a same-origin SharedWorker. Use a test controller if R09 is absent. Replay notes and feedback through a sequencer and synth, then close and reconnect a tab mid-chord. Report jitter and the behaviour of background tabs. Keep audio rendering local.

## R11 | virtual-rig | M | Extend the same ports beyond one browser

Requires R10

Helpful R09 for a second control surface, R19 for hardware endpoint traces.

Add WebSocket and Web MIDI adapters. Test a separate browser client, injected delay, loop prevention, reconnects and a controller that disappears. Compare delivery with R10. Show two surfaces editing one running session and reflecting the applied value. Keep the bridge limited to musical ports, independent of probe control. Document what requires a server.

## R12 | dsp-vm | M | Play a SoundFont and a Decent Sampler preset as instruments

Helpful R13 for real storage traces, R16 for native render costs.

Use the [sampler study](SAMPLER.md). In the browser index an original SF2 and a loose Decent Sampler preset with WAVs. Save small sidecars only. Demonstrate that the unchanged files serve a native C++ voice through random reads in WASM. Test key and velocity layers, tuning, loops, release, invalid offsets and a changed file. Compare region choices and reference audio. Report index size, avoided copies, unsupported formats and SRAM budget for RP2350 with optional PSRAM. Synthetic fixtures suffice without a physical card.

## R13 | object-store | M | Find out how many simultaneous reads the card sustains

Helpful R26 for correlating audio starvation with card stalls.

Jill is replacing the locked card and may preload libraries. Rediscover A's card and check identity, status, filesystem and files read-only. Use existing SF2/WAV byte ranges or prepared fixtures. Measure sequential and interleaved reads, small random seeks, stalls and read-ahead under load. Report latency percentiles, maximum, buffer occupancy and underruns for one, two, four and eight streams at different pitch ratios. Hand off a replayable latency trace. Preserve every library. No erase, formatting, repair or write benchmark on the loaded card.

## R14 | dsp-vm | L | Play a palette larger than RAM from SD

Requires R12 R13

Helpful R05 for automating the player, R15 for comparative read-ahead, R28 for memory placement.

Open the original library via R12's index on A and replay the R13 workload. Verify every source before use. Cache attacks, loop windows and read-ahead in RAM, stream tails directly from the original files. Exercise chords, repeated notes, transposition, velocity layers and program changes through a VM effect. Compare internal SRAM alone with the planned 8 MiB PSRAM cache. Use a bank larger than both. Report physical RP2040 limits separately from modelled or measured RP2350 results, startup delay and first underrun.

## R15 | audio-buffers | L | Turn SD into a tape machine

Requires R13

Helpful R02 for loopback measurements, R05 for feedback curves.

Use a new, bounded scratch file on suitable test media with verified free space. Never write into a library or use raw sectors on Jill's populated card. Stream a 30-second stereo echo and a five-minute circular loop with simultaneous reading and writing. Try overdub, feedback, reverse and a second moving head. Compare internal RAM, an 8 MiB PSRAM ring and SD, labelling simulations. Measure long stalls, corruption, wrap discontinuities and starvation. Publish the access assumptions a DSP effect can rely on.

## R16 | dsp-vm | M | Price the VM, native kernels and memory placement

Helpful R02 for realistic transport load, R26 for comparing signals.

Use the same patch, score, precision and clock. Vary program data placement and interpreter placement separately, then compare accelerated chains and a compiled C++ kernel. Verify actual placement from the linker map. Compare samples, voice count, peak render time, SRAM, stack and flash. Report any cases that cannot be isolated. Identify which part of the patch would benefit from native loading. Prioritize RP2350 Cortex-M33. Separate hot SRAM from PSRAM data and measure shared-bus contention. Retain the RP2040 reference.

## R17 | dsp-vm | L | Load a native instrument from the card

Requires R13 R16

Helpful R12 for a native voice to package, R18 for controlled activation.

Compile off-board for the exact target. Load an experimental module from SD into executable SRAM. Start with a fixed slot, a context pointer for buffers and state, and a versioned table for host routines. Inspect relocations, static data and compiler helper calls. Try a second module using a helper, then evaluate movable code. Swap modules without reflashing. Compare results and timings to R16. Document the failure and recovery path on a disposable setup, including what happens if the module hangs. Native code has firmware privileges. Identify the target ISA and ABI in each module and test rejecting a wrong-target build. Keep the module separate from sound libraries. Use the RP2350 Arm profile first.

## R18 | dsp-vm | L | Edit a running instrument or effect

Helpful R04 for scheduled switching, R16 for spare CPU and RAM estimates.

Use [Studio's current loader](../../usb-descriptors/studio/loader.hpp). Show board, slot, active image, source match and draft in Instrument Editor and Effects Editor. Compile in the browser, stage in spare RAM, validate, activate on a chosen boundary and revert. Leave an invalid draft inactive. Compare new-notes-only replacement, compatible state transfer and a short crossfade. Measure held notes, effect tails, RAM peak and actual gaps. Report which strategies fit.

## R19 | usb-descriptors | M | Play the second Zero as an external synth

Helpful R02 for a direct TDM comparison, R01 for listening tests.

Use C's powered hub and the downstream Studio device, keeping the debug probe distinct. Verify its existing USB identity and capabilities. Send a known MIDI phrase, capture the audio return, and compare delay and dropouts with a local render. Try real APC input with a player if available. Separate output-only LED evidence from received gestures. Report what works during concurrent hub traffic.

## R20 | probe-hub | M | Compare virtual and physical APC feedback

Requires R09

Helpful R19 for APC input coverage, R10 for replay across browser pages.

Replay matching pad messages to the browser module and C's APC. Use the [camera procedure](../../environment/WEBCAM.md#verify-a-visible-output) for steady positions, colours and clearing. Capture operator-assisted incoming key, knob and button MIDI separately if available. Compare traces and identify uncertain observations. Preserve portable message fixtures without images.

## R21 | virtual-rig | L | Rehearse the physical stack in WASM

Requires R02 R10

Helpful R09 for controller emulation, R20 for observed LEDs, R23 for recorded fault traces.

Run independent A, B and C engines with explicit PCM links, a shared frame timeline and configurable queue delays. Replay R02, compare event order, waveforms and timing, then inject loss, a slow board and a restart. Show OLED, strip and pad outputs alongside counters. Distinguish model timing from hardware measurements. Offer a distinct RP2350 plus PSRAM resource profile alongside the current physical harness.

## R22 | dsp-vm | L | Spread one instrument over several boards

Requires R02

Helpful R05 for shared modulation, R16 for per-voice cost, R28 for placement.

Distribute voices of one instrument, compare with a single-board render and measure skew, peak voices and cost of mixing. Test sustain, unison attacks, shared modulation, stealing and a disappearing peer. Verify note ownership on release and describe the audible limits.

## R23 | stack-boot | M | Lose an effect and keep playing

Requires R02

Helpful R06 for dry-route fallback, R28 for return resource checks.

While the phrase runs, simulate and then test a controlled loss of C. Observe lane release, try a dry route, reassign on a fresh epoch and restore the effect at a boundary. Repeat with a lost synth in simulation. Capture actual gap, lost notes and recovery choices. Keep output silent during resets. Do not silently restore skipped score events.

## R24 | sequencer | M | Keep the last eight bars

Helpful R03 for contrasting jumps with replay, R05 for a knob trace.

Capture played notes, control moves, program selections and wiring actions in a bounded rolling history. Recover the previous eight bars as an editable take after the fact. Preserve timing, held notes and source identity. Compare replay from an explicitly saved starting configuration with a live jump that skips earlier cues. Show overflow and missing history.

## R25 | sequencer | M | Render a take away from the rig

Requires R24

Helpful R12 for alternative sampled voices, R08 for complete projects.

Replay the captured score and explicit starting project through native C++ and WASM, export stems, then change one program and render faster than real time where possible. Compare event frames and numerical differences. Identify nondeterministic inputs and keep this offline facility separate from live transport.

## R26 | probe-hub | M | Inspect any signal along a route

Capture a bounded window from a selected audio link, shared control or MIDI port. Compare dry and processed samples, RMS, peaks, clipping, spectrum and matching events in the browser. Measure the effect of capture on deadlines. Use synthetic data for retained fixtures and keep live mic data private.

## R27 | dsp-vm | M | Play one instrument with another

Requires R05

Helpful R01 for a physical source, R12 for a sampled destination.

Feed a drum envelope into a synth filter and a bass envelope into reverb. Compare an oscillator-rate connection with block-rate modulation. During an open audio window try a mic-driven arp with a held pitch, otherwise replay a synthetic rhythm. Trace what each consumer reads and let a player change the mapping while it runs.

## R28 | stack-boot | M | Show why a patch fits

Helpful R13 for SD limits, R16 for measured memory costs, R18 for replacement overhead.

Use measured or clearly labelled simulated CPU, RAM, bus, DMA and channel costs. Place a new reverb where it fits, explain a failed allocation and suggest an alternative board. Verify the estimate against the running rig where available. Leave the final creative choice with the player. Budget the full RP2350 design, distinguish fitted PSRAM capacity from internal SRAM and test a missing external chip.

## R29 | usb-descriptors | L | Play one complete concert without a browser

Requires R02 R08 R18

Helpful R11 for multiple surfaces, R14 for a played palette, R23 for recovery, R24 for capturing a take.

Load one project on the stack, play A → B → C → A, apply a live edit, capture the performance, disconnect and rejoin from another controller. Check that the music and cues continue. Run a bounded endurance trial with counters, visual checks and silent outputs outside the audio window. Agree the duration in the start request for a multi-hour soak. Report actual elapsed time and faults, restore the bench and stop.

## R30 | probe-hub | M | Recheck the four acoustic paths in a quiet room

Requires R01

Use the [acoustic trial](../../environment/BENCH.md#acoustic-trial) with a fresh assignment and open window. Measure the quiet floor on both mics and investigate the silent startup transient. Compare mic levels for both sources. Test A's near-2 kHz warning and C's near-4 kHz warning with 1 kHz and a nearby tone. Advance one speaker at a time in reviewed steps only while clean, up to the preset conservative ceiling. Stop on the first warning. Keep responses private and the card untouched. Report limits, uncertainty and verified silent handback. Leave R02 for its own request.

## R31 | apc-emulator | M | Switch APC surface pages while playing

Requires R09

Completed 19 December 2026 on Jill's direct assignment. The browser APC Key 25 mk2 switches among Patchbay, Steps, Lanes, Patterns, Mixer and Sends without interrupting playback. Tests with in-memory MIDI ports verified edits, transport and LED feedback from applied state across Virtual Rig tabs. Entering C4 on step 2 changed the score, and deleting it in Sequencer cleared the Lanes LED. See `labs/apc-emulator` at `aca9299` for `labs/apc-emulator/surfaces/INTEGRATION.md` and `labs/virtual-rig` at `92e526d` for the integrated rig. Physical USB and LED checks belong to R20.

## R33 | dsp-vm | M | Compare a real USB-only RP2350 with the RP2040

Helpful R22 for the single-board FM voice reference, R02 for digital timing.

Commission only the assigned, isolated RP2350. Jill authorizes overwriting its original firmware without backing it up or restoring it. Prove a return to ROM BOOTSEL by USB serial before committing the benchmark to flash. Start from a reversible RAM trial, verify the reappearing board and keep a tested recovery command and a bounded fallback even if an experiment stalls. Every installed image must retain remote recovery. Jill cannot press a button. No host-only image, GPIO peripherals, audio output, shared rig, probe or user media.

Repeat a fixed workload from the RP2040 evidence on the physical Cortex-M33 with internal memory. Match patch, precision, frame count and deadlines, document clocks and build options, verify digital results and compare sustainable voices, worst block time, misses and memory. Distinguish workload differences, measured performance and projected PSRAM. Leave a verified, silent USB serial image that can return to BOOTSEL, with reproducible commands and evidence for R16.

## R34 | object-store | L | Serve Studio from external storage and measure the flash saved

Helpful R13 for read timing, R19 for hub topology, R08 for the Studio assets.

Compare the same useful [Studio page](../../usb-descriptors/STUDIO.md) embedded in firmware and served from an external file. Use the existing read-only START.HTM experience where possible. Measure linked flash saved net of drivers and fallback, peak RAM, first load and stalls while MIDI runs. Verify page bytes and a real interaction offline in a browser. Replace the page without rebuilding firmware. Exercise missing, corrupt and removed media. Keep MIDI operational. Document which port is USB host, how a computer reads the page, and what works with the computer disconnected.

Use the newly added USB drive on the powered hub in an exclusive silent session. Identify the physical hub path, device, LUN, capacity and filesystem read-only before any write. Only that confirmed drive is disposable. Prefer a separate miniMIDI directory with verified local assets, example projects and a manifest. Never modify Studio's drive, the SD card, sound libraries or other devices. Preserve a single filesystem writer. If the physical route is unavailable, exercise a file-backed model and report the missing physical check as a hold.

## R35 | dsp-vm | L | Share native instrument pieces in a 64-page SRAM pool

Requires R17

Helpful R16 for the measured SRAM interpreter and program comparison, R28 for the unified budget.

Jill's direct continuation of R17. Can one pool of 64 × 1 KiB pages hold native instruments, their declared dependencies and a loadable VM? Allow multi-page components. Try sharing tables and code across FM voices including a six-operator block. Resolve dependencies during setup, compact a fragmented pool there, and keep the render path free of allocation and relocation. Check relocation, state, swaps, missing components and capacity failures against the original digital render. Measure Arm sizes and distinguish offline simulation from hardware. Hand the assumptions and costs to the unified firmware discussion.

## R36 | dsp-vm | M | Time the shared instrument pool on a physical RP2350

Requires R35

Helpful R16 for bus contention, R17 and R33 for the isolated board and recovery.

Jill requested physical timing for R35. Use only the isolated USB-only RP2350 on 3-3. Verify identity and serial recovery, use RAM trials with a bounded watchdog and hand back silent recoverable CDC. Measure setup loading, fragmentation, compaction, rebinding, first block and sustained native and VM playback against the digital references, with and without competing reads. Separate real M33 internal-memory timings from simulated SD, emulation and any PSRAM model. Hand the costs and limits to the firmware review.

## R32 | usb-descriptors | L | Play the whole rig from the APC without a computer

Requires R11 R14 R15 R17 R19 R20 R21 R22 R23 R25 R26 R27 R28 R29 R30 R31 R33 R34 R35 R36

Keep R32 last. Once all prerequisites are complete, including R35’s follow-up to R17, the coordinator brings all active lab owners to agreement on one firmware proposal. The coordinator then interviews Jill in the coordinator chat to review the proposal and resolve significant choices. Track agreement, questions and Jill’s decisions in the [review record](STANDALONE.md#review-record).

During the discussion, propose additional rounds wherever an experiment could change the firmware design. Review those proposals with Jill during the interview. Give the agreed rounds fresh IDs, run them one at a time and use their results to revise the design before claiming R32.

Follow the [standalone rig brief](STANDALONE.md). Start with a USB-only RP2350. Boot without a computer, discover instruments through a powered hub and use the APC Key 25 to select, layer and play them. Test optional USB audio and read-only USB storage under load. Preserve a playable MIDI path when extras disappear. Build, test and deploy the selected image on Jill's identified board. Verify a standalone cold start and an actual performance, supply the controls and recovery guide, and record any missing physical evidence as a hold.

Include [Jill’s Lua console](R32-B3.md#lua-from-a-plain-terminal) in the unified release. Verify live control over USB serial, both UARTs where available, browsing actual storage and running a selected script from SD while native playback and Panic remain responsive. Document how to reach the console in each USB role.
