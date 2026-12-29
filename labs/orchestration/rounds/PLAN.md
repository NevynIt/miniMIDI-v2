# miniMIDI experiments

Read the [operating instructions](README.md) and [RP2350 target](TARGET.md) for all rounds. Follow any branch. Each start needs Jill’s authority, directly or through her coordinator. S is a focused check, M a feature or bench trial, L a larger integration or investigation. **Requires** lists mandatory results. **Helpful** explains optional reuse and never blocks a start. Physical access, fitted equipment and today's audio window are separate conditions.

Jill can start independent rounds in parallel through the coordinator or directly with the labs. Use `python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py choices` for current options and `choices --after R13` to preview a move. See the [dependency map](MAP.md) for all branches.

Jill approved [R37–R63](R32-B7.html) and delegated their starts to the coordinator. R64–R66 track the [early offline portions](R32-B6.md#what-can-run-before-the-rp2350-is-ready) of the starter synth, save recovery and pad editor. R67 tests TDM handoffs. R68 redesigns the APC interface. R69 and R70 separate the offline work in R43 and R62 from their hardware checks. R71 and R72 cover the offline and physical parts of Jill’s rotating logic analyser study. Up to four independent owners may run alongside one dedicated standalone PiZero owner. Each listed hardware resource is exclusive for the entire claim. `bench` includes the YDs, probe and connected hubs. `rp2350` is separate until installed, then one owner takes both. `offline` uses no hardware. Jill released the old rig for teardown on 21 December 2026 before R49 and R50. Check [rebuild status](../../environment/BENCH.md) before hardware use. Build toward one firmware, publish each result on its live lab page and record evidence and handback. Assigned firmware may be replaced without a backup. Keep a reboot watchdog and remote serial BOOTSEL on unprobed boards.

R86–R94 are offline comparisons for Jill’s design discussion. Use completed fixtures, a silent digital sink and the existing lab pages. Keep all speakers and microphone capture off. Record evidence, alternatives and limitations for review before R32. Adoption is Jill’s decision.

Jill authorized the [wired R9 concert and checks](R9-NIGHT.md) for 21–22 December 2026. Start with one peripheral at a time in R95 while R96–R98 run offline. Use the concert order and time reserves for R99–R142. R142 prepares higher octaves in mMedia for a matched hardware polyphony test in R139 and R140. R141 is an optional rehearsal of live audio overdubs using simulated storage boards. R138 and R140 compare one file API on the PiZero microSD and Alpha’s USB stick. R137–R139 test an independent USB RP2040-PiZero with its own microSD. R134–R136 bring the USB SoundFont and Decent Sampler library to the keyboard and OLED. R132 and R133 test a library of native instruments that exceeds the space available for playing them. Jill added a one-cable web studio, dual read-only volumes, a physical quartet and the Alpha–Charlie bridge. R131 is gated on a specific retest. Keep R110 for the final install and R111 for unchanged verification. Evidence here can inform R49–R63 without closing their different requirements or resuming R50.

R156–R171 use the [shared requirements](../../../docs/one-minimidi.md) and [build record](../../../docs/build-record.md). R171 compares the nine builds. R32 remains the separately authorized final physical trial. Keep its brief last when adding rounds and regenerate the dependency map.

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

## R37 | audio-buffers | M | Rehearse three TDM senders on separate wires

Helpful R02 for timing and R29 for real traffic.

Resources bench

Use separate wires to reconstruct one 16-channel lane with A, B and C sending and listening. Version the map, give channel 0 one writer per interval and compare numbered payloads and held audio against a reference. Start with the R02 captures and R23/R29 traffic. Keep each YD on its own physical wire throughout. Record phase, load, loss and rejoin. Supply a trace R38 and R48 can replay.

## R38 | probe-hub | M | Measure pin release during faults, resets and clock loss

Requires R37

Resources bench

Capture actual output enables separately at every transition including wrap. Stop clocks, starve DMA, halt a core, reset and replay a stale grant. Require independent release and a measured positive gap on the exact circuit. Qualify external gating if needed. Give Jill and the R39 owner the worst measured gap, uncertainty and exact wiring. If the margin is missing or inconclusive, leave the wires separate and identify the limit.

## R67 | audio-buffers | M | Acknowledge TDM ownership changes and stop on loss of sync

Requires R38

Resources bench

Jill’s follow-up to R38. Reuse R37’s 16-channel schedule and R38’s output-enable captures. Simulate first, then test on the existing three YDs with GP4, GP5 and GP6 kept separate. Preserve the dedicated transport as the control.

Iterate within this claim. Turn each failure into a regression test, try alternative designs and repeat the fault cases. Choose how to achieve reliable operation. Continue through ordinary setbacks until repeated runs support the design or further progress genuinely requires different equipment, wiring or a decision from Jill. Show the remaining limit and the next useful test if blocked.

Require a positive acknowledgement from each affected board, including outgoing and incoming writers, for the same map version and future switch frame. Test a lost final commit. Have the old owner give up its slot before the new owner can drive it. Lost messages may leave a slot quiet. They must never authorize two writers.

Compare periodic numbered sync with a fresh check at every frame before enabling output. Show how an unaligned board recognizes the correct frame even after a late start. On missing, stale or invalid sync, release to high impedance and require fresh alignment and permission before rejoining. Test a stopped clock, queued data, hung CPU, late DMA, reset, delayed or missing acknowledgements and lost sync immediately after an ACK. Repeat frame 32768 bit 133. Capture actual output enables, wrong and overlapping writers, release bounds, guard time, recovery, audio gaps and bandwidth cost. Publish a replay and any counterexample.

R67 used separate wires throughout. See R39 for Jill’s later decision on the physical trial.

## R71 | audio-buffers | S | Prepare the rotating YD logic analyser offline

Requires R67

Resources offline

First part of Jill’s single investigation with R72. Prepare a PIO/DMA capture and decoder for one YD observing the other two on the [existing wires](../../probe-hub/docs/bench-wires.csv). Rotate the observer through C, B and A. Keep A as the only clock source, even when observing. Build the RP2040 test image and validate the decoder offline with known gaps, overlaps, missing samples and the R38/R67 fault cases. Label synthetic data and separate-clock replays. Give R72 a runnable test and a way to detect inconclusive captures.

## R72 | audio-buffers | M | Rotate the logic analyser across the three YDs

Requires R71

Resources bench

Run Jill’s experiment on the existing harness. Keep GP4, GP5 and GP6 separate. Observe A ↔ B from C, A ↔ C from B and B ↔ C from A. For each pair sample both senders and GP8/9 clocks together on one observer. Keep the observer off the data outputs. Exercise handoffs in both directions and across frame wrap.

Start with the known missed-sync failure and compare R67’s exact-frame check. Vary patterns, guard times and load. Include late starts, lost votes or commit, clock stalls, DMA starvation, halt, reset and rejoin. Repeat, investigate counterexamples and improve the test through ordinary setbacks. Try a way to distinguish release from a retained level, such as a known final bit against a weak opposite bias. Explain what the pin levels and local enable records can establish independently.

Publish replayable traces, measured sampling rate, dropped samples, worst gaps and uncertainty per direction, payload cost and any remaining blockers for R39. Use the existing wiring first. If more evidence needs jumpers, give Jill a minimal pin map and explain the additional measurement. R39 records the subsequent decision.

## R39 | audio-buffers | L | Share one TDM data wire across three YDs after three high-impedance checks

Requires R38 R67 R72

Resources bench

Jill accepts residual risk for a bounded experiment on the existing YDs using RP2040 specifications and the R67/R72 results. This replaces the earlier interlock and analogue timing prerequisites for R39 alone. Use the existing [D0 connection](../../probe-hub/docs/bench-wires.csv) between all three YD GP4 pins. A supplies the clocks and takes a transmit turn. Keep GP5 and GP6 separate from GP4. No wiring changes.

Verify high impedance outside each board’s turn three ways before shared transmission. Save the evidence for A, B and C.

1. Review the actual firmware and PIO direction changes against the [RP2040 datasheet](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf). Check startup, guard intervals, wrap, stalls, lost permission, shutdown and restart. Waits that can stall a handoff must leave the pin released.
2. Measure output enables with each writer isolated in turn. Compare [PIO DBG_PADOE](https://github.com/raspberrypi/pico-sdk/blob/master/src/rp2040/hardware_regs/include/hardware/regs/pio.h#L385), [OETOPAD](https://github.com/raspberrypi/pico-sdk/blob/master/src/rp2040/hardware_regs/include/hardware/regs/io_bank0.h#L728) and [pad controls](https://github.com/raspberrypi/pico-sdk/blob/master/src/rp2040/hardware_regs/include/hardware/regs/pads_bank0.h#L317) with the intended slots. Check overrides, pulls and release before any pin changes function.
3. With all drivers released, have another YD apply a weak pull in each direction in turn. Check the settled level on all boards after each writer releases both a high and a low. Remove test pulls. This checks static release. Record remaining uncertainty about switching time.

After these checks pass, start with short, widely spaced turns, then run all three senders on D0. Keep one writer at a time, fresh numbered sync every frame, positive agreement from all affected boards and a gap across wrap. Each board must receive both other patterns. Exercise reassignment, a missing writer and a clean rejoin without another data wire for grants. Save traces, payload cost and errors. Stop driving on suspected overlap or failed release, investigate on separate lanes and retest. Keep deliberate conflict cases on separate lanes. Restore the dedicated-lane silent idle and release the bench. Report the limits of this trial separately from qualification of future stacks.

## R81 | audio-buffers | M | Group PCM16 by writer and tighten the three TDM handoffs

Requires R39

Resources bench

Jill requested a direct follow-up on the existing YDs. At 48 kHz and 256 bits per frame, keep A’s numbered sync together with A’s audio. Put a gap only between different writers, including wrap. Compare 32, 16, 8 and 4 blank bits. Report whole PCM16 channels, any padding, exact bit positions and errors.

Start on separate lanes. For bounded shared trials use only existing D0 after repeating R39 direction, isolated enable and two-way weak-pull checks. Keep GP5 and GP6 separate, A clocking, unanimous grants and finite turns. Stop on suspected overlap or failed release, investigate on separate lanes and retest. Check every received pattern and output assignment, including wrap. Distinguish digital results from electrical margin. Publish replayable evidence and verify silent release.

Jill extended R81 after the first short sweeps. Exercise sustained loads and, if clean, push to 2, 1 and 0 blank bits. Establish each change on separate lanes before considering shared use. Check actual spacing across wrap and report any evidence that limits the next step.

## R40 | stack-boot | L | Update YD B over probe UART and prove rollback

Resources bench

Use B as target, C as witness. Verify SWD rescue, actual flash layout, two recoverable versions, compatible image and authorization. Bootstrap a resident updater once. Transfer through the probe UART without target USB data. Check verified activation and automatic rollback after interrupted transfers and failed boots. Hand R41 and R42 the identical indexed image, compatible target checks, witness transcript and recovery recipe. Distinguish the small trial from a full release.

## R41 | stack-boot | M | Send the same update over I²C

Requires R40

Resources bench

A transfers R40’s 4 KiB control to B over GP2/3. Check rejection by other peers, restarts, bounded retries, no accidental activation and rollback without a USB or SWD rescue. Repeat with a [Studio-sized application](STANDALONE.md#firmware-size-for-updates) targeting 1,455,140 raw bytes. Verify all bytes, late interruption, working boot and rollback. Hand the candidate, layout and timings to R42, R44 and R53.

## R42 | audio-buffers | M | Transfer firmware over TDM using dedicated lanes

Requires R40 R37

Resources bench

Use dedicated data wires first for image chunks and receipts. Keep system traffic separate. Recover from lost, duplicate or corrupted chunks and clock loss. Independent of R39. Use R40’s control and witness, then transfer a [Studio-sized application](STANDALONE.md#firmware-size-for-updates) over TDM, reusing R41’s full image if available. Verify all bytes, late interruption, working boot and rollback with the witness. Record time, missed frames and recovery for R44.

## R69 | lua-runtime | S | Rehearse the three Lua consoles and settings offline

Requires R07 R47

Resources offline

Prepare the offline part of R43. Use the [prior port evidence](R32-B3.md#lua-from-a-plain-terminal) to check the Pico adapter's UART indexing and pin assignments. Correct conflicts and build the shared adapter for both targets. Rehearse USB CDC and two UARTs with simulated streams, private state, interleaved commands, partial writes and reconnects. Replay a recording setting from R47 and verify the applied value. Give R43 a reproducible transcript and the remaining physical checks.

## R43 | lua-runtime | M | Test independent Lua shells over USB and both UARTs

Helpful R69 for the offline adapter checks and transcript.

Resources bench

Start offline. Check USB CDC plus two UARTs, default Lua expressions, private state, native recovery and clean reconnect. Correct the adapter indexing and pin conflicts. Verify physically where test pins are available. Finish the three-link check on A in R56. Rehearse the applied recording setting and retain a serial Lua transcript for Studio, R44 and R56. Check the [prior port evidence](R32-B3.md#lua-from-a-plain-terminal).

## R73 | stack-boot | M | Transfer the Studio-sized sampler to YD B over UART

Requires R40 R41

Resources bench

Jill requested an independent UART measurement before R44. Use the same [full-size application](STANDALONE.md#firmware-size-for-updates) and layout as R41. Verify all bytes, a late interruption, working boot and rollback without target USB or SWD rescue. Report timings and retries for R44. Its Lua integration remains separate.

## R44 | stack-boot | L | Run all three updates from Lua and test recovery

Requires R43 R40 R41 R42 R73

Resources bench

From Lua request a target, image and transport. Allow explicit activation at the local terminal. Run the same [full-size application](STANDALONE.md#firmware-size-for-updates) over UART, I²C and TDM. This includes repeating R40’s UART test at Studio scale. For each transport verify all bytes, late interruption, working boot and failed-boot rollback without target USB or SWD. Check an intentional Lua data write and verify ordinary use leaves saved data alone. Compare time, flash and RAM costs. Separate USB-free target updating from fully computer-free operation. Record the explicit terminal commands and results for R53 and R63. Keep stock autosave off.

## R45 | usb-descriptors | M | Time real APC notes to Studio Zero’s digital audio return

Helpful R19 for digital return and R20 for controller traces.

Resources bench

Use [the Q19 procedure](R32-B5.md#two-candidates-for-the-plan) and R19/R20. Route actual APC key input through C to Studio Zero. Measure the input packet to the first nonzero PCM at C with pad feedback idle and busy. Pair releases and count gaps. Separate replay from player trials and exclude mechanical key travel. Save the phrase for the new rig.

## R46 | mmedia | M | Build a portable song, sample, instrument and script pack

Helpful R12 for sample indexes and R08 for the song structure.

Resources offline

Bundle redistributable originals, index, script, song, kit and fixed program numbers. Move the folder and detect a stale same-size sample. Use a second name for the recall check and provide a project-relative manifest with reproducible verification for R47, R54, R55 and R61. Keep personal samples private.

## R47 | sequencer | M | Test clock, transport, both recording starts and Keep 8

Requires R46

Resources offline

Define commands and applied state before panel bindings. Verify boot waits for Play, chosen clock policy, remote control, bar changes and Keep 8. Supply a timed replay for R61. Run the integrated hardware check in R63. Use [Jill’s transport decisions](R32-B6.md). Start with internal tempo and clock transmission off. Test opt-in remote commands, Play with an intentional rest, First note at beat one exactly once, same-frame chords and independently routed recording. Hand Studio a settings and readback trace.

## R48 | virtual-rig | M | Rehearse lost frames, stale routes and held notes in WASM

Requires R37

Resources offline

Replay grants and lost frames in WASM. Add equal notes from two PCs, stale paths and missing releases. Save audio and ownership expectations. Compare physical traces later in R63. Simulation cannot certify electrical safety. Include replay of the R37 schedule, explicit Panic and digital output comparisons for R63.

## R82 | dsp-vm | M | Measure Soft Keys and Duo on one YD

Requires R64

Helpful R76 for the combined Studio workload.

Resources bench

Use one verified powered YD on the [reduced bench](../../environment/BENCH.md), preferably A. Replay the R64 digital scores and compare Soft Keys with Duo at matched gain and with the compact table. Check PCM, loud chords and unison, pedal release, note stealing and silence. Measure 32- and 64-frame render deadlines at 48 kHz, peak time, misses and sustainable voices. Compare flash, shared and per-voice RAM and stack or heap peaks with the link estimates. Give R55 a reproducible baseline and explain any limits. No external audio or storage needed.

## R83 | sequencer | M | Compare NIGHT 8 timing on a YD with the R47 replay

Requires R47

Helpful R46 for the reference PCM and R82 for a light render path.

Resources bench

Replay the timestamped R47 fixtures on a verified powered YD, using a local digital sink. Compare ordered events, frame positions and counts with the native and WASM results. Exercise Play with its rest, First note with simultaneous attacks, clock and remote transport, a bar launch and Keep 8. Check deadlines and identify the first discrepancy. Distinguish injected events, board execution and any PCM comparison. Hand R63 the trace and observed limits.

## R84 | usb-descriptors | M | Check live Studio settings and playback through a disconnect on A

Requires R08 R43 R47

Helpful R83 for measured transport timing and R45 for controller traffic.

Resources bench

Use A’s native PC USB connection and R43’s Lua readback with R47’s settings trace. Change recording mode from Studio, check the applied value and revision, busy response and storage status. During digital playback drop and reopen the control session, recover a lost reply by reading back and measure continuity. Compare with the same change from an available APC bridge or a labelled replay. Report real USB, host assistance and simulated inputs separately. Leave saved settings and media unchanged. Hand R63 the reproducible sequence.

## R85 | apc-emulator | M | Try Files and page changes on the real APC without an OLED

Requires R66 R68

Helpful R20 for the bridge, R45 for the last APC route and R78 for the set.

Resources bench

Verify a live APC route on the [reduced bench](../../environment/BENCH.md) before relying on C’s earlier inventory. Compare R68’s page chooser and the R66 Files shortcut from each page, both release orders, all 40 pads, name preview, cancel and collisions using a disposable RAM directory. Hold key 71 and sustain through changes. Count missed releases, unintended launches and feedback gaps. Verify pad feedback with the camera procedure. Distinguish physical input, replay and any on-screen name preview. If the APC is unavailable record the missing connection. Carry physical display readability and incremental OLED timing to R61.

## R86 | lua-runtime | M | Swap Lua surfaces while the music keeps playing

Requires R07 R43

Helpful R69 for console replay and R68 for gestures.

Resources offline

Reuse Atlas and the existing Lua runtime. Swap two surfaces with direct gesture bindings, opt-in bounded callbacks and feedback from applied state. Compare no script, dormant and live Lua under identical MIDI and digital audio load. Report jitter, worst block, misses, GC pauses and memory. Run a runaway page through held notes, release and Panic. Demonstrate isolation, recovery and correct feedback after switching. Share the replay and separate host figures from board estimates.

## R87 | patchbay | M | Play a stock board from a MIDI keyboard with no setup

Requires R06 R64 R79

Helpful R75 for route changes and R77 for note ownership.

Resources offline

Model a stock board with any USB MIDI keyboard, an external synth and a muted or playable local synth. Operate headlessly with no PC or APC. Compare channel-preserving default fanout with explicit saved routes, including a deliberately empty setup. Try two sources, hotplug in either order, held notes, sustain, disconnect, mute and reconnect. Count echoes, duplicate attacks and stuck notes. Show which defaults were applied and why. Use simulated ports and a digital sink.

## R88 | usb-descriptors | M | Fit a selectable one-synth USB profile beside Studio

Requires R08 R43 R80

Helpful R19 for digital capture and R84 for recovery.

Resources offline

Build a selectable minimal computer synth profile with one MIDI destination, mono USB recording of synthesized sound, a read-only drive containing START.HTM and a serial Lua console. Compare matched builds with full Studio, including net linked flash, RAM, endpoints, selection and recovery costs for stock RP2040 and RP2350. Exercise descriptors, MIDI to digital PCM, readback, disconnect and return to Studio offline. Label host simulation, compile checks and outstanding device tests separately. Preserve the recovery path.

## R89 | virtual-rig | M | Change the patchbay view without changing the music

Requires R10 R11

Helpful R06 for transactions and R75 for MIDI and audio fixtures.

Resources offline

Use one real MIDI graph and one real digital audio graph. Show several stable views with native left and right banks, bundles and partial connection state. Start with five synths, add one and change views with a held note and running audio. Check identities, routing, events and PCM before and after navigation. Demonstrate one deliberate edit reflected across views, including a partially patched bundle. Quantify any unintended graph changes.

## R90 | mmedia | M | Carry an instrument and its editors in one folder

Requires R46

Helpful R34 for external pages, R68 for APC layouts and R76 for digital examples.

Resources offline

Use a redistributable instrument with sounds, DSP, Lua, presets, an APC layout and an optional rich local page on a simulated SD volume. Show a tiny flash fallback and the same saved parameter state from each editor. Move the folder, omit the page, corrupt an asset and test version or relative-path errors. Measure storage, linked fallback cost and load cost. Share the minimal folder, state example and verification commands. Use finished fixtures with no personal libraries.

## R91 | object-store | M | Save a complete performance and restore just the song

Requires R46 R65

Helpful R47 for the playing state and R90 for an optional instrument example.

Resources offline

Use disposable file-backed media. Snapshot a whole performance including song, routing, instrument, controls and effects. Restore yesterday’s song onto a different synth while preserving unrelated state. Preview dependencies, remaps and conflicts, then compare full and selective restore. Demonstrate cancellation, missing assets and interrupted writes. Keep explicit save and boot selection independent. Use a completed R46 fixture without waiting on the instrument folder experiment.

## R92 | sequencer | M | Recover a phrase from a routed MIDI Memory input

Requires R24 R47

Helpful R06 for live route changes and R83 for timestamped replay.

Resources offline

Offer an optional MIDI destination named Memory. Record only events explicitly patched there. Compare two sources, an unpatched control and a mid-phrase route change. Exercise bounded history wrap, held notes, pedal and disconnect. Recover and replay an editable phrase with timing preserved. Report memory limits, retention, boundary handling and proof that unrelated traffic was never stored. Use synthetic MIDI only.

## R93 | lua-runtime | M | Compare a routing snapshot with an ordered Lua macro

Requires R06 R07 R43

Helpful R86 for surface callbacks, R75 for route fixtures and R84 for concurrent readback.

Resources offline

Perform the same routing change two ways. Capture the current patch as Lua, then record the ordered edits that got there. Replay each from a simulated pad during a held note. Change a route concurrently from a second Studio-style surface. Compare intermediate and final graphs, applied revisions, feedback, conflict handling and note releases. Demonstrate a failed edit and recovery. Use the existing finished fixtures if a new experiment is unavailable.

## R94 | apc-emulator | M | Control one instrument from three independent surfaces

Requires R68 R78

Helpful R85 for observed page behavior, R86 for Lua bindings and R90 for a sample package.

Resources offline

After the R85 owner has verified bench release, use a separate experiment directory and leave the design drafts intact. Operate one instrument through the APC, a P-85 keyboard wrapper and a browser. Share applied state while keeping navigation, page choice and focus local. Test simultaneous edits, stale feedback, reconnect, held notes and sustain through view changes. Show a reproducible three-surface replay and the unresolved design choices. Use simulated controls and digital rendering only.

## R74 | probe-hub | M | Build and rehearse the four-port probe offline

Resources offline

Prepare R49’s spare-probe profile alongside the existing three-port profile. Build it for the Zero and check the proposed pin groups, resource fit, four simultaneous UART streams and one selected debugger with simulated targets. Rehearse RP2040 and RP2350 targets on different ports, replacement, stale requests and deselection. Publish the connector view, reproducible tests and remaining physical checks for R49. Keep every device and the running probe service untouched.

## R95 | probe-hub | M | Check each fitted R9 peripheral separately, speaker first

Requires R74

Helpful R01 for level checks and R45 for USB enumeration.

Resources bench rp2350

Follow [R9 tonight](R9-NIGHT.md) and current BENCH.md. First recover the service inventory and release state. Before any integration, test the actual peripherals individually. Start with zero output then a short, low, timed musical phrase through Alpha GP18/19/20, immediate mute. Check the two GP21 mic slots separately, no feedback. Then OLED, one very dim moving pixel, SD SPI1 identification and known-sector reread, PIO host with black hub, Bravo and USB sound card by interface, APC if present. Verify each fitted service path and shared bus at the level possible without competing writers. Give first results promptly via notes. Diagnose issues and keep testing independent paths. Save wider bus stress for the dedicated trials.

Supply a dated handoff.json and readable table with each path, test, observation, pass/fail/absent/unknown, installed IDs and recovery. Include host_power, sd_pins, audio_clocks, speaker_permission and any uncertainty. Distinguish electrical assumptions, actual responses and inferred wiring. Verify silence, normal recovery and probe idle before handback.

## R96 | usb-descriptors | M | Give APC Live a session-aware host on Alpha

Requires R79

Helpful R45 for the real APC exchange and R85 for controller replay.

Resources offline

Provide labs/usb-descriptors/r96/host.hpp and a narrow integration against APC Live at 7abeff1 per [R9 tonight](R9-NIGHT.md). Core 0 calls begin(powerCleared), poll() and sendLamp(session, packet). Reserve GP16/17 and USB DMA7. Keep native recovery and USB guest traffic independent. Exercise the black hub topology with Bravo and an audio interface, with or without the mk2. Check both MIDI cables, stale detach, full queue, backpressure and lamp repaint. Publish per-origin sessions outside the queue and ordered event fields for Patchbay and APC. Include an explicit simulator path, never count replay as physical input. Hand off a linked build and timing budget.

## R97 | audio-buffers | M | Make the one speaker a bounded mono output

Requires R02

Helpful R20 for the earlier speaker limit.

Resources offline

Supply a portable fold48(stereo, mono, ceiling) and a build-tested WeAct adapter for [R9 tonight](R9-NIGHT.md). Core 1 hands over 48 stereo PCM16 frames after effects. Average in 32 bits, limit and duplicate mono into both slots at 48 kHz on PIO2 GP18/19/20. GP22 stays open. Avoid USB DMA7. Expose arm, ready, push48, panic and stats. Latch Panic independently before any queue or DMA wait, mute first, discard both banks and clear stalled PIO. Test startup, full queue, starvation, stalled DMA and fresh rearm from zero only on Play. Distinguish intended zeros from starvation.

## R98 | mmedia | M | Make a small original NIGHT 8 sample bank

Requires R46

Helpful R78 for the set and R90 for asset portability.

Resources offline

Produce the [R9 tonight](R9-NIGHT.md) MMB1 bank and embedded subset from licensed original assets. Match APC Live kit.lua and the four drum strengths. Include Reed attacks and an SD-only Halo sound. Export checksums, decoder vectors, adversarial examples, canonical PCM, reproducible build and attribution. Measure actual sizes and provide a ready-to-stage folder for Object Store. Keep the 120 BPM performance separate from sample tuning.

## R99 | dsp-vm | M | Layer the sampled Reed attack over a living voice

Requires R98 R76

Helpful R94 for Reed and Ember, R82 for complexity limits.

Resources offline

Build labs/dsp-vm/r99/player.hpp against [R9 tonight](R9-NIGHT.md). Consume validated immutable MMB1 spans, strike at the actual event offset and mix up to four voices into the right dry strip before effects. Layer a velocity-sensitive Reed attack with a sustained, expressive synth, add a distinct Halo answer and all eight drum roles. Preserve tuning, pedal, separate ownership, voice stealing, detach and Panic. Demonstrate a rich patch and a cheaper fallback. Test 32/64/96/127 hits, overlapping D4, missing IDs and simultaneous synth/FX. Hand off bind, strike, mix, detach, panic, memory and CPU estimates plus reference PCM for Alpha.

## R100 | patchbay | M | Keep the backing band playing when the keyboard leaves

Requires R77 R87

Helpful R96 for sessions and R99 for sample ownership.

Resources offline

Replay APC Live at 7abeff1 with keyed session counters and offer a small adapter or patch for its owner. Sustain live D4 over sequenced D4, switch Voice focus, queue a scene, change page, disconnect APC, guest and PC separately, overflow the input queue, reconnect and replay old events. Retire only the lost source including its pedal, held gestures and samples. Keep the sequence and other voices alive with a clean repaint. Compare Shift + Stop, which must silence all including buffered samples until fresh Play. Include a blocked DMA case and a Record attempt after Panic. See [R9 tonight](R9-NIGHT.md).

## R101 | apc-emulator | L | Build one portable APC Live instrument before adding extras

Requires R96 R97 R94

Helpful R100 for session loss, R99 for sampler hooks and R85 for physical gestures.

Resources offline

Own the first linked WeAct integration at [R9 tonight](R9-NIGHT.md). Start from APC Live performance at 7abeff1. Reuse its real controls, eight strips, patchbay, mixer, LEDs, kit, clip ownership and effects. Bind the pinned host and speaker adapters. Boot stopped with native recovery even if the host is disabled or absent. Make local instruments immediately playable by deliberate input, with usable volume control, independent Panic, safe rearm and a bounded test score that can run without a PC. Keep the player's real mk2 path and the explicit simulator distinct. Account for R95 faults in every boot profile. A disabled local I²S path must leave GP18–21 released, including initialization and mute. Verify releases, factory state, normal compile, linker headroom and watchdog. Hand the physical owners a reproducible test build, event injection point and recipe, with host and speaker independently selectable.

## R102 | usb-descriptors | M | Send a simulated performance through the real black hub

Requires R95 R96

Helpful R101 for the first integrated candidate, R85 and R45 for earlier hardware exchanges.

Resources bench rp2350

Follow [R9 tonight](R9-NIGHT.md) and R95. On the existing black hub log the real topology, available endpoint resources and mount/LED traffic. Use the actual APC when attached. Also use Bravo as an identified two-cable USB MIDI test device replaying qualified APC packets through Alpha's PIO host, with a test identity distinct from production. Check pad lights returned, key/pedal versus panel, four drum velocities, dropped or stale packets, detach mid-chord and rejoin without replugging cables. Exercise software detach if physical detach is unavailable. Use in-engine injection only as a labelled fallback. Keep the audio card and stick present. Inventory all branches including any cascaded hub, addressing, endpoints and timing. Leave storage at enumeration only in this round. Separate USB simulator, real APC enumeration, real presses and injected cases. Leave Bravo inert unless deliberately commanded for a test, with no autonomous notes. Pin the replay and timing baseline for R112, then hand off recovery and release.

## R103 | object-store | M | Load the concert bank from Alpha’s real microSD

Requires R95 R98 R13

Helpful R12 for sampler parsing and R91 for recoverable explicit saves.

Resources bench rp2350

Follow [R9 tonight](R9-NIGHT.md) and R95. Confirm card response, identity, capacity, volume health and free space. Jill permits adding material. Stage R98 in a unique miniMIDI directory, one writer, no overwrite. Sync, reread sizes and CRC, publish the manifest last, remount read-only. Report the exact path and supply labs/object-store/r103/preload.hpp with a persistent SRAM arena, deadline, status, CRC and bank. Bound and validate the whole load while muted before USB polling starts. Measure worst reads and cold load, prove Halo from the card against reference PCM. Exercise missing, truncated, corrupt and late reads on fixtures. Keep existing files intact. Hand back read-only, silent and reflashable.

## R104 | stack-boot | M | Let compute-only Delta compose the next bar

Requires R95 R41

Helpful R44 for recovery and R23 for peer loss.

Resources bench rp2350

Build and exercise an actual P3-resident-compatible Delta worker and a reusable Alpha GP2/3 client per [R9 tonight](R9-NIGHT.md). Alpha requests an answer from held pitches, velocity, epoch and next bar. Delta computes up to four timed Halo notes. Reply with boot generation, epoch, absolute bar, request ID and CRC. Show two inputs produce different answers. Bound polling outside rendering. Test duplicate, late and lost replies, corruption and a Delta restart. Accept once before the bar or leave Alpha's original phrase intact. Cancel on scene change, Stop and Panic. Delta never drives TDM. Use the P3 application checker and installer, prove app → loader ID → reboot → app, preserve the resident loader and leave the worker installed. Supply a pinned client, example and timeout measurements.

## R105 | apc-emulator | L | Put the first playable concert on the panel

Requires R95 R101

Helpful R102 for real USB traffic, R98 R99 R103 for samples, R104 for harmony, R106 for rehearsal and R113 for status.

Resources bench rp2350

Use [R9 tonight](R9-NIGHT.md). Establish an early known playable build with recovery. On unresolved hardware branches compile out the corresponding drivers even during startup. Give the player a working native USB MIDI and digital audio path if the hub or speaker is unavailable. Prioritize a verified single-speaker path, real APC Live controls and expressed synth over extras. Mix four-strength drums and layered Reed with FX. Add finished samples, SD and Delta clients that pass their checks. Give Bravo's USB replay a turn if present. Play a bounded rehearsal and exercise live keys if available. Measure deadline, release, clipping and Panic on Alpha. Confirm stopped boot without service commands and explicit musical start. Include a practical hand-play card and an exact build that can be installed again. Leave it silent and installed. Identify any missing paths for R110.

## R106 | sequencer | M | Record and play an eight-bar concert rehearsal

Requires R83 R47

Helpful R92 for routed history and R85 for MIDI gestures.

Resources offline

Provide portable rehearsal.hpp and a deterministic score through the same APC Live Panel event handler. Follow [R9 tonight](R9-NIGHT.md). At 120 BPM record D4–F4–A4–C5 into a spare Reed clip over the kit, release Record, prove a single loop, sweep tone and cue a break. Stop Kit and Bass with explicit Clip Stop in bar four. Queue their return in bar six. Verify attacks, ownership and tails at frames 384000, 576000 and Stop at 768000, then independent Panic. Keep original event offsets with stable sequence order. Hand off fixture, expected events, clip contents and manual actions. Do not write a saved set.

## R107 | lua-runtime | M | Turn Afterglow into a second playable scene set

Requires R07 R86

Helpful R93 for ordered edits and R106 for the reference arrangement.

Resources offline

Adapt Afterglow to APC Live factory clips at 120 BPM per [R9 tonight](R9-NIGHT.md). Generate afterglow.hpp with scene, track, step, key and velocity rows, drum layers, a contrasting answer and a held-Reed transition that preserves the backing band. Include exported constant data, expected attacks, a hand-play recipe and a repeatable exporter. Check a blank clip continues and an explicit Clip Stop breaks. Keep the stock song selectable. Playback requires neither a PC nor a Lua runtime.

## R108 | virtual-rig | M | Compare the real player with a repeatable digital rehearsal

Requires R101 R106

Helpful R48 for lost releases, R99 for sampled PCM and R104 for worker faults.

Resources offline

Pin the actual R101 player and R106 events. Compare native and WASM using 48-frame blocks, matching exact event frames, ordering, lamps, owner masks, per-bar bank ID, limited mono CRC and peak. Report first divergence. Include a diagnostic 64-frame run, retaining the original timestamps. Exercise full and fallback sounds, lost USB sessions, a late answer, stale notes, queue pressure and Panic. Preserve a minimal replay for the two bare USB boards tomorrow. Send actionable findings and checks to the integrator per [R9 tonight](R9-NIGHT.md).

## R109 | audio-buffers | M | Check the three fixed audio lanes on the rebuilt stack

Requires R95 R02 R97 R120

Helpful R104 for the worker and R105 for the known playable build.

Resources bench rp2350

Time permitting before the final install, test GP8/9 clocks from Alpha and unique tagged patterns on GP4 A, GP5 C and GP6 B as wired. Measure loss, ordering, skew and recovery with simultaneous GP2/3 activity. D stays a listener and compute worker. Use its compatible P3 application route only if needed. No shared writers. Compare with R02, distinguish receive evidence by board, keep the amp muted and preserve normal P3 updates. Reinstall any displaced tested concert or worker builds before release and verify the handback. Follow [R9 tonight](R9-NIGHT.md).

## R110 | apc-emulator | L | Install the best verified standalone performance for travel

Requires R95 R94

Helpful R101 R105 for the player, R96 R97 R100 R102 for input and output, R98 R99 R103 for samples, R104 for Delta, R106 R107 R108 for music, R112 for USB sound card audio, R113 for the display and R121 R122 R123 R124 R133 for the proven expansion paths and R134 R135 R136 for live USB instruments.

Resources bench rp2350

Final integration after the coordinator reviews the completed handoffs. Follow [R9 tonight](R9-NIGHT.md). Select the best working player, preserve the earlier playable build as a fallback and bypass failed optional branches explicitly. Never install the old preview unchanged. Include the real mk2 mapping, session-aware Panic, the proven audio output, layered instruments, a verified sample source labelled by medium, local fallback, scenes and a real computed Delta answer wherever verified. Prioritize the tested R136 selector and playable USB library. Include verified prepared presets from R140 if available. Offer on-device preparation only if proven in the integrated build. Keep startup and ordinary browsing read-only. Give Jill the exact browse, select, ready, play and return gestures for each working format. Recheck real notes, long releases and switching after a restart. If a separate R136 pass ran out of time, test the pinned R134 and R135 inputs directly during integration where feasible. State which combinations were proved on the installed build. Prefer verified R112 playback while local I²S is disabled. Stay below the repeated clean mixed load. Use R133 only if the combined build passes, with explicit selection and a built-in voice on startup. Verify the integrated image on Alpha, with and without each optional input, including a deliberate unassisted start and safe stop. Provide one release with exact images, hashes, sources, recovery and a short player card. Leave the selected build installed, silent, reflashable and ready for R111. Report omissions without claiming R32.

## R111 | probe-hub | M | Check the installed travel build without replacing it

Requires R110

Helpful R95 for the original inventory, R108 for independent references and R136 for both USB sampler formats.

Resources bench rp2350

Test what was left installed, with no experiment firmware. Follow [R9 tonight](R9-NIGHT.md). Verify identities, power-on or reset mode, no PC commands or clock dependency for the player, deliberate Play, kit velocities, held Reed, scene change, separate Delta answer, USB instrument source, volume, Panic, fresh restart and final silence. Follow the player card on the unchanged build. For each installed sampler format, browse on the OLED, play a short and a sustained note at two velocities, change sounds and check release. Identify any missing format, control or proof. Distinguish a real APC, Bravo replay and injection. Distinguish a reset with PC power from a real power-only cold boot. Check recovery and idle without altering builds. Provide Jill a one-page field checklist and results including unknowns and exact installed versions. Release before departure. Keep the panel frozen thereafter.

## R112 | usb-descriptors | M | Measure the USB sound card beside MIDI traffic

Requires R95 R102

Helpful R19 for digital returns, R45 for simultaneous MIDI and R103 for verified USB reads.

Resources bench rp2350

Use the USB sound card on Alpha’s PIO host as the candidate audio path while the local I²S pins stay released. Recheck the hub and profiles from R131. Repeat the R102 performance with MIDI alone, stereo output, mono input and full duplex where supported. The jacks are empty. Start with digital silence. Test the actual eight bars, separate left and right, and Delta’s reply at the USB endpoint. Verify input and output packet counts against elapsed frames with sustained traffic and repeated stream restarts. Check packet timing, drift, drops, underruns, MIDI latency, missed notes and lamps, CPU, PIO and DMA headroom across repeated passes. Exercise Panic under load, stream close, restart, a missing card and recovery without replugging. If a mode fails, isolate the first failing layer, try a bounded alternative and retain each working direction.

Push the same hub to its first repeatable limit. With the verified R103 stick, measure single devices, pairs, then stereo out plus mono in, Bravo MIDI and 55 lamp updates, and sustained read-only sample traffic together. Include the storage-only 2 KiB case with completed byte counts and timings for R140. Increase sequential and scattered read bursts and then MIDI and lamp rates separately. Recheck the last clean step and first failure. Measure delivered bytes, matching data, p95 and worst note delay, missing releases, 1 ms misses and recovery. Slow or suspend reads first and prove the music and Panic still work. Separate discovery, resource exhaustion and transfer failures. See [the load test](R9-NIGHT.md#one-hub-under-load).

Follow [R9 tonight](R9-NIGHT.md) for sound and capture limits. Keep input private and out of playback. Separate USB transfers from evidence at the analog jacks. Supply APC a pinned example for R110 with its timing budget, a silent startup and a clean fallback to native USB. Reinstate any displaced playable build and verify release.

## R113 | probe-hub | S | Show the player what is ready without a laptop

Requires R95

Helpful R85 for page feedback and R101 for status fields.

Resources offline

Provide an optional small nonblocking Alpha status module based on the R95 OLED result, with bank source, APC state, scene, tempo, Delta status, level and a conspicuous Panic state. Use GP36/37 only for the display. Bench-test the timing model offline with absent or stuck display, a bounded refresh budget and no dependency on the strip. Give APC a standalone header, screenshot from a simulator and a drop-in example per [R9 tonight](R9-NIGHT.md). Keep pixel initialization out of display setup and clear. The R96 host uses PIO0 SM0–2.

## R114 | object-store | M | Expose two independent read-only drives on Alpha

Requires R34 R88

Helpful R91 for consistent snapshots and R103 for card information.

Resources offline

Build and link a drop-in for Live's pico-drive disk.cpp. Jill chose one native USB mass-storage interface with two simultaneous logical units. Unit 0 is an intentional flash FAT image containing START.HTM, recovery and a miniature playable fallback. Unit 1 passes through the entire SD card read-only to her trusted computer. Expose neither raw program flash nor unrelated host storage. Use a disposable sector image, distinguish a missing card from a simulated volume and prove the real TinyUSB maximum-LUN wire reply is 1. Check both volumes' capacities, arbitrary and partial reads, write protection and failed mutations, eject independence, disconnect, asynchronous reset and stale completions. Preserve serial recovery, MIDI and immediate Panic during slow reads. Provide an actual build, memory budget and hardware recipe for R121, with no concurrent filesystem writer.

## R115 | mmedia | L | Carry a playable offline studio on the card

Requires R90 R98

Helpful R09 for the controller, R08 for Studio and R94 for shared state.

Resources offline

Prepare a versioned miniMIDI directory with START.HTM, the actual mMedia editor, the actual APC Live simulator and a musical sample/instrument example. Reuse the current applications and inline their needed assets, code and engines for direct file opening. Open offline in a fresh browser, play an original sampled chord, change its envelope, trigger kit pads, switch between browser playback and an explicit Alpha destination, then stop. Offer a local permission fallback for connected editing. Test browser-only sound digitally and label board simulations. Include build tags visible only in this pack, byte counts, checksums, license, cold timings and a reproducible manifest for R121. Keep the flash launch guide independent of drive letters.

## R116 | virtual-rig | L | Play locally, follow Alpha or edit from one browser

Requires R89 R94

Helpful R115 for card delivery, R117 for routing and R118 for control messages.

Resources offline

Build a reusable browser view with three explicit destinations. Play the real local engine, operate Alpha's existing panel with returned lamps, or inspect a different instrument without stealing the physical player's focus. One active sound source, explicit audio opt-in, source-specific releases when switching or closing. Use the actual APC Live surface and keep the eight strips. Show where the instrument and effect run, committed values, board health, latency and unavailable choices. Compare two clients changing one knob under sustain, refresh on a stale edit and recover the same session after reconnect. Provide a packaged page with a real device adapter and independent transport fixture. Keep simulation visibly distinct and expose musical controls only.

## R117 | patchbay | M | Move instruments and effects while a chord rings

Requires R75 R77 R28

Helpful R100 for session retirement and R119 for worker costs.

Resources offline

Offer a portable placement and patching contract for the browser and the four boards. A dry Reed and master always stay playable. Bring up Bravo's separate voice, Charlie's return and Delta's answer independently. Try dry, doubled and spacious mixes over one held phrase. Stage edits against a graph revision and actual boot generations. Apply on the agreed future block only after every needed worker acknowledges. Reject a missing reply, over-budget graph, stale edit or feedback route cleanly. Test L/R straight, crossed, split and isolated routes, plus same-pitch notes with different owners. Hand off deterministic routing vectors, compact messages and applied-state feedback for the integration.

## R118 | lua-runtime | M | Give the browser a live musical console over Alpha USB

Requires R43 R86 R93

Helpful R94 for focus and R117 for graph edits.

Resources offline

Offer a small bounded control adapter for the native Alpha link alongside MIDI and storage, reusing the existing console and Lua tools. Discover the stack, read an instrument, set one parameter, request an effect placement, apply a 32-cell phrase at a boundary and report actual acceptance or rejection. Keep the musical command subset separate from maintenance and direct hardware access. Compare explicit Lua authoring with precompiled commands. Test malformed, partial, duplicate, stale and disconnected sessions while the clock runs. Preserve recovery commands and Panic, avoid automatic saves and show a useful minimum without a Lua runtime. Provide a tested client, target adapter, transcripts, timing and memory costs.

## R119 | dsp-vm | M | Give Bravo a voice and Charlie a room

Requires R22 R28

Helpful R99 for Alpha's sample layer, R117 for routing and R104 for answers.

Resources offline

Prepare real RP2040 workers with measured or conservative resource limits. Bravo adds a velocity-sensitive oscillator or octave layer. Charlie processes a stereo send with a finite echo, independent return gain and a bounded tail. Alpha mixes its existing dry sound and accepts only valid returns. Use the R9 fixed lanes, independent mute, latency alignment, sequence and generation checks. Give Audio Buffers a narrow worker callback and placement data. Compare isolated stems against the full mix, drop each worker, recover at a boundary and show how the sound changes. Cross-link target builds. Separate timing estimates from board measurements.

If time allows, try mMedia’s missing tail. Use the same R98 hit from flash and the longer bank at equal tuning and velocity. Send just the sample difference through Charlie. Compare the reconstructed hit against the long original before effects. Drop the return and retain the local attack. Keep this optional extension separate from the primary echo fixture. An alternative is to let Charlie reverse a quarter-second slice of one rendered hit, ending immediately before frame 576000. Verify the returning downbeat stays put.

## R120 | audio-buffers | L | Prepare one inter-board transport for the rack and the bridge

Requires R02 R37 R81

Helpful R97 for resource allocations, R119 for workers and R127 for USB.

Resources offline

Pin a transport that R109, R122 and R123 can all run without changing wiring. Alpha is sole GP8/9 clock source. GP4 sends A, GP5 C, GP6 B, Delta listens. Publish the exact 48 kHz frame, 48-frame block, slot pairs, timing, sequence, generation and loss policy early. Separate dry send, peer returns, bidirectional bridge channels and MIDI control. Work within PIO, instruction, IRQ, DMA and SRAM headroom beside Alpha's local output and host. Build for RP2040 and RP2350. Prove with tagged signed stereo impulses, a quiet forbidden channel, a late block, resets, drift and a wet dropout. Provide linked panel fixtures and explicit CPU, RAM and deadline thresholds.

## R121 | object-store | L | Open the actual SD studio through Alpha’s two read-only drives

Requires R95 R114 R115

Helpful R103 for verified card identity and R116 for connected playback.

Resources bench rp2350

Follow [R9 tonight](R9-NIGHT.md). Confirm R95 and R103 media results. Jill authorizes this entire card read-only on the trusted lab computer. Stage only new licensed examples on the identified card while detached from MSC, sync, reread and close the writer before export. Prove simultaneous flash and whole-card volumes under one native identity, stable labels, independent ejection and consistent sectors with the card mounted locally read-only. Verify write rejection on disposable media and unchanged source on the real device. Open mMedia and APC from the delivered SD files in a browser. Demonstrate a sampled phrase and one edit, local rendering versus explicit Alpha sound, copy traffic during MIDI, recovery after a failed read and flash-only startup. Compare delivery hashes. With SD removed, use the labelled synthetic second volume. If R103 provides a verified stick, also try a curated demo image from that store under simultaneous host reads and native PC traffic. Keep the whole stick private. Label each medium and report missing SD evidence. Never publish card data. Leave a reproducible stand-alone handoff for the player.

## R122 | usb-descriptors | L | Exchange stereo and MIDI through Alpha and Charlie

Requires R95 R109 R127

Helpful R143 for the offline preparation, R117 for the routing matrix and R125 for the canon.

Resources bench rp2350

Use the two physical native USB connections on Jill's one lab computer per [R9 tonight](R9-NIGHT.md). Two independent clients each open exactly one board. No software bridge. Send distinguishable same-pitch notes and releases both ways, then opposite-direction signed L/R digital markers. Verify straight, swapped, split, isolated and full duplex on the actual stack. Run simultaneous music with a bounded drift test. Measure median, p99 and maximum delay, dropouts, frame counts, cross-talk, echo, FIFO high water and clock correction. Stop one client mid-note and keep the peer playing. Distinguish two USB links on one computer from independent host clocks, USB MIDI from UART and USB audio from captured TDM. Try a click sent as audio and a simultaneous MIDI-triggered rim on separate channels. Measure their relative onset and label client buffering and instrument delay. Export a ready two-computer recipe and leave the known player available.

## R123 | stack-boot | L | Run a browser-directed quartet on the physical boards

Requires R95 R104 R109 R117 R119

Helpful R144 for the offline preparation, R116 R118 for control and R126 for the answer.

Resources bench rp2350

Exercise the published worker and routing adapters together. Connect only through Alpha for musical control. Trigger dry Reed, add Bravo's harmony or octave, send Charlie a stereo echo and solicit a real new answer from Delta. Solo returns and inspect each board's independent workload and generation. Change the allocation and an effect while a note is held, reject a stale revision and lose one worker without losing dry sound. Require positive acknowledgements and bounded deadlines. Close the browser while music continues. Capture a per-board trace and an integrated build with rollback to dry performance. Preserve Delta P3, test the next update path and hand back per [R9 tonight](R9-NIGHT.md). Distinguish browser edits from scripted control and each real return from a local substitute.

## R124 | virtual-rig | M | Join the stage from a browser and walk away while it plays

Requires R95 R105 R116

Helpful R145 for the offline preparation, R118 for the session, R121 for SD delivery and R123 for real worker placement.

Resources bench rp2350

Use the strongest tested player through Alpha's actual native musical USB endpoints. Prefer the files provided by the panel. In a real browser, play the same kit and phrase first through local rendering, then through Alpha. Verify the destination by returned state and signal evidence. Change a parameter from each controller, reconcile a stale edit, change focus without changing a route, close under pedal and rejoin without duplicate notes, clock restart or stale lamps. Check a full hardware placement if available. Compare the delivered build and a local copy. No service endpoints in the browser. Preserve the active player and disclose any simulated transport or missing permission. Use [R9 tonight](R9-NIGHT.md).

## R125 | sequencer | M | Play back the hesitation and trade stereo answers

Requires R92 R106

Helpful R107 for clips and R104 for harmonic replies.

Resources offline

Against the eight-bar control, delay one F4 attack by a known amount while remaining in the same recorded cell. Recover both the played offset and the quantized clip from a deliberate Memory patch. Let each answer the other over the break. Supply a two-bar stereo canon for the Alpha and Charlie test with distinct signed L/R markers, expected silence and channel matrix. Preserve original event frames. Export the phrase as an editable portable take. Include accepted Delta notes and intentional misses in the score. Try replaying the accepted answer alone in an empty clip, mute the worker, change one pitch and audition through an embedded voice. Keep a proposed Shift + Record gesture experimental. Include one live held-chord variant so Delta answers an actual chord after the original keys have been released.

## R126 | stack-boot | M | Have Delta answer the gaps it hears

Requires R104

Helpful R106 for the score, R120 for passive receiving and R125 for the altered phrase.

Resources offline

Let Delta analyse eight half-beat energy bins over digital dry music and suggest two soft Halo answers for the quietest gaps. Keep MIDI identical but suppress one dry hit. Verify the answer follows the sound. Compare passive fixed-lane receive with Alpha sending envelopes over GP2/3. Test missing clock, late replies, duplicate generations and reboot. For a blind test, have Bravo omit a privately chosen accent. Charlie returns just one delayed reflection per remaining accent. Give Delta only that return and compare its answer with Bravo’s choice after Stop. Label any envelope-assisted or simulated result. Give R123 a small optional worker and a P3-compatible offline-checked build. Keep the proven note-based worker available.

## R127 | usb-descriptors | M | Prepare two native USB clients and a measured bridge

Requires R19 R79 R88

Helpful R120 for the wire format and R117 for routing.

Resources offline

Link device images and independent client programs for R122. Start with bidirectional musical MIDI, then stereo playback and record endpoints. Match native USB clocks to the actual inter-board stream. Separate PCs by source and session. Verify no local USB echo, correct left/right markers, release handling and a quiet forbidden output. Simulate opposing clock errors, including ±100 and ±300 ppm, and track buffer occupancy, corrections and discontinuities. Publish descriptor, endpoint, DMA, RAM and timing costs. Supply explicit commands using two native USB nodes on one host and a separate two-computer recipe.

## R128 | dsp-vm | M | Let a drum change the colour of a held chord

Requires R27 R99

Helpful R125 for dynamics and R126 for analysis.

Resources offline

Use the digital kit signal to animate a sustained Reed or Glass voice. Compare a kick-driven filter envelope with an upper-partial recipe derived from a hat. Preserve note ownership and the attack, limit modulation, match levels and verify no new trigger when the drum arrives. Show how a pad, a browser control and a Delta-generated summary can drive the same bounded parameters. Report worst-case time, peak, memory and a hand-play recipe. Give the player a switchable preset and retain a cheap dry voice.

## R129 | lua-runtime | M | Teach the band a gesture, then close the laptop

Requires R93 R107

Helpful R118 for revisioned edits and R125 for the feel of a take.

Resources offline

Record a two-bar tone and send gesture independently of the played notes. Replay it on a second phrase, reverse or halve the curve, take back one knob manually, then close the browser under sustain. Compare an interrupted draft with the previous committed loop. Preserve the actual last applied values and the unaffected voice. Give the player a small bounded clip, local transport example, trace and optional generated header.

## R130 | patchbay | M | Play only the reflections of a chord

Requires R117

Helpful R119 for Charlie's echo and R125 for the break.

Resources offline

From a synchronized mono Reed stem put dry on left and the same dry plus a bounded echo on right. Subtract the aligned channels before gain in a wider accumulator. Demand nonzero inputs and an exact null on bypass, then isolate the delayed wet tap. Drop a frame, switch generation and verify the difference mutes without disturbing Main. Repeat with a harmonized reflection in the bar-five break. Supply a preset and check that can also run in R123 on fixed lanes. Try Virtual Rig’s second mix with backing plus Halo on the left and backing minus Halo on the right, at levels with headroom. Recover Halo in stereo and show it vanishes in the mono average. Delay one channel a frame to reveal an alignment error.

## R131 | probe-hub | S | Recheck the affected paths after a wiring change

Requires R95

Resources bench rp2350

Manual gate. Wait for Jill's explicit wiring handback or a specific new, agreed diagnostic, with the panel available again. Check the latest R95 evidence for GP19, SD and hub data. Repeat each affected check separately. Confirm all card pins by label before use. Verify released pad and safe clock states before driving audio, then bounded digital silence and a quiet musical test only within the current audio window. Confirm the attached hub and each interface independently. Report the exact changed observation, clear only passing paths, preserve any already-installed player and recheck all update routes and idle. See [R9 tonight](R9-NIGHT.md).

## R132 | dsp-vm | L | Play a library of native instruments larger than the live pool

Requires R17 R18 R35 R36 R90 R91 R99

Helpful R76 for cache pressure and R101 for a playable concert scene.

Resources offline

Build a real Object Store catalogue of precompiled RP2350 Arm instruments on disposable file-backed media. Reuse the R90 folder and R91 object or snapshot paths, and R35’s 64 × 1 KiB pool. Include at least two musically distinct native programs with shared code or tables. Demonstrate fetching code absent from the player, resolving dependencies, relocating it into SRAM and switching programs without relinking the firmware. Count unique executable bytes and distinct programs separately from presets. Exercise a working set larger than the pool, eviction and a cold return. Measure the index and peak staging memory as the catalogue grows.

Play a sustained chord while preparing the next sound. Preserve the old voices and releases, switch new attacks at a safe block or beat, then switch back. Keep reads, linking and reclamation outside rendering. Try a slow read, missing dependency, damaged or wrong-target module, no room with voices pinned, cancellation and Panic. A failed request must retain playable music. Use only locally built, explicitly trusted modules with known digests, ABI and target. Native code has firmware privileges. Compare digital output with the fixed reference and report cold and warm latency, memory, swaps, gaps and 48-frame deadline misses. Separate host tests, Arm emulation and cross-builds. Pin a small reproducible pack, reader, Alpha build and player instructions for R133. Follow [R9 tonight](R9-NIGHT.md).

## R133 | dsp-vm | M | Change native instruments on Alpha during a performance

Requires R95 R105 R132

Helpful R103 for the verified USB store, R102 for MIDI replay and R112 for measured hub limits.

Resources bench rp2350

Follow [R9 tonight](R9-NIGHT.md) after exclusive release. Run R132 on Alpha with the trusted pack as separate stored objects. Jill authorizes one new folder for the R132 pack on the verified R103 USB stick. Follow the [single-writer and reread procedure](R9-NIGHT.md#browse-more-instruments-than-fit-in-ram), preserve every existing file and close the writer before playing. Prefer the actual USB reader. Use a read-only flash store as an independent comparison or fallback. A prelinked voice, a preset flip and a host-fed simulation cannot demonstrate external loading. Verify package bytes against the independent build manifest before activation. Keep the executable test opt-in, with a built-in fallback, Panic and a proven recovery route.

With one unchanged player, hold an old chord, select a new instrument during the piece, play new notes and let both tails finish. Force eviction and return to the first sound. Time real fetch, linking, activation and the first correct sample separately. Repeat with the strongest proven R112 combination, then simulate late or missing media and verify uninterrupted fallback. Report the first failing load, missed deadlines, late notes, peak SRAM, safe polyphony and whether preloading was needed. Distinguish flash and USB results and hand a conservative, optional mode to R110. Keep the travel install independent.

## R134 | mmedia | L | Turn a USB library into playable SoundFont and Decent Sampler presets

Requires R12 R14 R46 R76

Helpful R98 for compact fallback and R113 for display limits.

Resources offline

Build a small portable C++ reader for Alpha using the [USB sampler plan](R9-NIGHT.md#play-the-usb-library). Reuse R12 indexing and the existing sampler. Walk a large file-backed library incrementally, read the selected SF2 preset or loose .dspreset plus its relative WAVs, and prepare playable regions without a browser or a conversion of the whole library. Keep memory bounded by the selection. Support long names, nested folders, repeated names and fragmented reads. Validate formats, boundaries, source changes and missing assets. Report unsupported features per preset.

Test both formats with short hits, long tails, velocity layers and multi-region sustains. Compare region choices, pitch, loops, pedal and releases against the reference. Exercise the measured 34 ms per 2 KiB case and longer delays. Provide a small original loose preset and WAVs as a fallback fixture. Pin the reader, reference tests, memory and timing, build commands and a minimal Alpha example early for APC. Offline fixtures only.

## R135 | apc-emulator | M | Browse and play USB instruments from the APC and OLED

Requires R94 R105 R113

Helpful R12 R76 for playable voices and R107 for other scene controls.

Resources offline

Give APC Live a playable file and preset browser with R113’s nonblocking OLED and the [USB sampler plan](R9-NIGHT.md#play-the-usb-library). Use completed fixtures of both formats. Rehearse a deep folder, long and duplicate names, many presets, Bank and Program, scrolling, cancel, busy, ready, error, retry and return to built-in sounds. Distinguish highlighted from sounding, preserve the current instrument until the new selection is ready, and keep the keyboard, note releases, sustain and Panic working throughout. Test an absent OLED and slow storage. Supply a cross-build, simulated display, MIDI replay, compact reader adapter and exact gestures for R136 and R110. Keep the existing transport and pages usable.

## R136 | apc-emulator | L | Play both sample formats live from the real USB stick

Requires R95 R105 R134 R135

Helpful R103 for the verified drive and reader, R102 for Bravo and R112 for hub capacity.

Resources bench rp2350

Follow [the USB sampler plan](R9-NIGHT.md#play-the-usb-library). After exclusive release use Alpha to discover Jill’s original library on the R103 stick. Check beyond the first three SoundFonts. Prefer her complete Decent Sampler presets. Only if none is present, Jill allows a separate unused folder containing the original R134 example. Preserve all originals and identify any substitute. Use the actual USB files on Alpha, with the PC out of the loading and rendering path.

Browse, select and play both formats on one build. Verify the OLED and live MIDI path, short and long samples, simple and complex instruments, real sample provenance and safe switching under sustain. Compare preload to sustained reads beyond the resident window. Try the R112 sound card alongside MIDI and loading where feasible. If it limits playback, isolate the bottleneck and prove the strongest playable mode digitally. Hand R110 the pinned build, live controls, limits and recovery. Keep private sounds out of published artifacts and return the panel silent.

## R137 | stack-boot | M | Prove remote reflashing and read the PiZero card while Jill is present

Requires R88 R95

Helpful R13 for card access, R14 for bounded streaming and R33 for recovery practice.

Resources pizero

Jill installed Probe Hub Bench Link 1.0 on the separate Waveshare RP2040-PiZero with its preloaded card. First verify id and ping, enter BOOTSEL over serial, reflash and verify a recovery image on that same USB path and confirm the same full board UID. Report this immediately. Then get a quick read-only card response, filesystem listing and real sample bytes. Report separately as soon as the card responds. Use the [standalone board wiring](R9-NIGHT.md#standalone-rp2040-pizero). Preserve USB serial id, ping, reboot, bootsel and watchdog, including on slow or missing media.

After those proofs provide a reproducible RP2040 UF2 with a built-in voice over USB MIDI and digital USB audio or a bounded digital render. Keep card access outside the audio loop. Hand Object Store the build, digest, card commands, reader interface and verified update route. Leave silent, reflashable and released. Keep R9 and Delta builds separate.

## R138 | object-store | L | Use a shared file API to read and save on PiZero microSD

Requires R137

Helpful R13 for latency traces, R65 for saves, R103 for the USB implementation and R134 for the sampler interface.

Resources pizero

After the [standalone PiZero](R9-NIGHT.md#standalone-rp2040-pizero) handback verify the R137 application, port and full UID. Prove the SD half of [the storage comparison](R9-NIGHT.md#one-file-api-for-sd-and-usb). Build one portable file service, adapter for the sampler and repeatable benchmark that R140 can use unchanged. Test both backends offline, then measure on the actual PiZero. Publish a pinned API, fixture generator, tests and sanitized timings early for R139 and R140. Keep the built-in voice and USB serial BOOTSEL with watchdog working.

Jill permits Object Store to save as much test data as needed in a new, uniquely named folder on this card. Check free space and minimize flash wear. Preserve all existing files. Start with read-only measurements and verify a real 24-bit sample. Test explicit save, sync, close, remount read-only and verify every test byte. Record problems without attempting repairs. Return the board silent and reflashable with the serial client closed. Record the private identity and exact build in the ledger.

## R139 | mmedia | L | Play sampled instruments over one USB cable and measure PiZero SD polyphony

Requires R138 R134 R142

Helpful R14 for the streaming baseline and R136 for comparison with the panel.

Resources pizero

After a verified R138 release, use its shared file API and the live R134 reader on the PiZero’s card. Keep playback read-only and preserve USB serial recovery and the watchdog. Select actual SoundFont and Decent Sampler instruments where available. Play short hits and long sustained notes via USB MIDI, measure digital output, read stalls and voice limits, switch instruments, release all notes and check the built-in fallback. Separate demonstrated formats and actual USB audio from simulations and local renders. Leave a silent, remotely recoverable image. Give Jill the image, first-note steps and limits. Keep the panel release independent.

Run [the matched polyphony test](R9-NIGHT.md#prepared-samples-on-both-boards) on the real PiZero. Implement the explicit R142 `Prepare` action in miniMIDI on the RP2040. Read from microSD and convert on the PiZero into a fresh folder on the same card with Jill’s permission. Verify against the reference after reopening read-only, then play those files. Supply the firmware, command or gesture and measured flash, peak RAM and preparation time. Report the highest clean voice count and first failure for PCM24, straight PCM16 and pitch-prepared PCM16 from the card. Include measured refill stalls and a usable preset.

## R140 | object-store | L | Compare file operations and sustained sampler polyphony on Alpha USB and PiZero SD

Requires R103 R138 R142

Helpful R112 for mixed hub load, R134 for the sampler, R136 for instrument selection and R139 for PiZero playback.

Resources bench rp2350

Follow [the storage comparison](R9-NIGHT.md#one-file-api-for-sd-and-usb). With exclusive R9 access after release, run the same R138 client, fixture, traces and conformance tests on the identified R103 stick via Alpha’s black hub. Switch only the storage provider and board setup. Check real library access first. Jill authorizes Object Store to save as much test data as needed in a new, uniquely named folder on the stick. Check free space and minimize flash wear. Preserve existing files, including all earlier demo folders. R140 has no PiZero access.

Compare the two measured paths side by side, including save and remount verification, per-operation results, stalls, stream headroom, RAM, any differences and what the player should do about them. Share the reusable interface, a reproducible report and sanitized results on the Object Store page. Use targeted USB addressing, keep Alpha SD and local audio disabled and leave the working player intact, silent and released.

Also run [the matched polyphony test](R9-NIGHT.md#prepared-samples-on-both-boards) with Alpha actually rendering the same R142 bank and score from the USB stick. Integrate the same miniMIDI `Prepare` action on the RP2350. Have Alpha read the source from the stick and convert it into a fresh folder on that stick with Jill’s permission. Verify against the reference on read-only remount and play those files. Supply the firmware, command or gesture and measured flash, peak RAM and preparation time. Check independent voices under MIDI and lamp traffic. Keep these results separate from storage throughput and compare with R139 when available.

## R141 | sequencer | M | Turn a live performance into tape and play the next instrument

Requires R15 R25 R120

Helpful R117 for resource changes, R107 for a performance, R138 and R140 for timing traces when available.

Resources offline

Low priority. Use miniMIDI’s own live digital render, R15’s tape engine and the existing transport. Record a phrase, loop its actual stereo audio and free the original instruments. Spend that capacity on a different live instrument, overdub and repeat with a third sound. Prove playback still matches when the original score and voices are unloaded. Let the player hear the layers, undo the last pass and stop safely. See [the tape rehearsal](R9-NIGHT.md#live-audio-overdubs).

Simulate one storage board and then distribute playback and recording across two or more boards. Bound RAM and queues. Show alignment, resource reuse, peak levels, stalls and what happens to the last good loop on failure. Use disposable simulated media only and publish a playable, opt-in example on the Sequencer page.

## R142 | mmedia | L | Prepare higher octaves so long samples keep playing

Requires R134

Helpful R112 for USB burst timing, R138 for the shared source and R136 for player limits when complete.

Resources offline

Implement sample preparation inside miniMIDI as well as in mMedia. Start with [R134’s Dusk comparison](https://ai.dweomyr.it/minimidi/mmedia/#r134). Make anti-aliased copies at higher pitches, like mipmaps, and map each key to a suitable copy. Let the player compare the same phrase and download a separate playable bank or preset folder. Preserve the originals. Make the firmware path usable without a browser.

Deliver a portable streaming C++ converter and an explicit `Prepare` example that can read a selected instrument and write its playable copies through bounded file callbacks. Pin the code and a test vector early for R139 and R140. Exercise it natively and link it for RP2040 and RP2350, measuring the extra flash and RAM against matching builds without preparation. Compare the outputs with mMedia. Follow [the on-device checks](R9-NIGHT.md#prepare-on-minimidi).

Follow [the pitch comparison](R9-NIGHT.md#prepare-higher-octaves). Reopen the result through the existing reader and measure bytes added, sustained read rate, missed audio, usable voices and sound quality. Separate savings from pitch preparation and changes to rate, bit depth or channels. Publish the interactive example and reproducible results with original fixtures. Pin a bank, generation command, checksums and a chord sweep for [both physical players](R9-NIGHT.md#prepared-samples-on-both-boards). Include the PCM24 source, its straight PCM16 equivalent and pitch-prepared PCM16. Try a roughly threefold storage budget. No board time or writes to Jill’s media.

## R143 | usb-descriptors | M | Prepare the two USB clients and board builds for R122

Requires R120 R127

Resources offline

Offline phase of R122 only. Build and exercise the paired Alpha and Charlie endpoints and separate test clients using the released transport fixtures. Cover the two-way markers, faults and drift checks. Hand off pinned binaries, commands and remaining assumptions for R122. The R109 measurements and exclusive physical claim come separately.

## R144 | stack-boot | M | Prepare the quartet and allocation controls for R123

Requires R104 R117 R119 R120

Resources offline

Offline phase of R123 only. Build the quartet endpoints and browser control path, rehearse a change under sustain and loss of one worker, and stage the dry fallback. Hand off pinned binaries, commands and remaining assumptions for R123. Preserve Delta’s resident update route. The R109 measurements and exclusive physical claim come separately.

## R145 | virtual-rig | M | Prepare a browser performance session for R124

Requires R110 R111 R116

Resources offline

Offline phase of R124 only. Rehearse browser join, destination changes, close under pedal and rejoin against the actual R110 rev 6 protocol using a simulated endpoint. Stage an interactive client and repeatable browser checks for the separate exclusive hardware pass. Identify unsupported operations.

## R146 | mmedia | L | Perform from a single Waveshare RP2040-PiZero with the full USB profile and selectable board roles

Requires R88 R120 R139

Helpful R08 for Studio, R104 for worker control, R110 for player behaviour, R121 for two volumes, R134 for the instrument reader and R142 for sample preparation.

Resources pizero

Jill wants one installed, remotely recoverable build. Start from the R139 PiZero and merge the full R88 Studio device functions, including stereo USB audio both ways with feedback, the paired MIDI cables, serial Lua and read-only mass storage with a local Studio page. Include read-only access to the inserted SD on Jill's trusted computer alongside the flash volume, and let MIDI play real SD samples into USB audio while mounted. Preserve the built-in instrument, playable sampler, patching, sequencer, effects, Panic and explicit settings. Test the full device profile under simultaneous traffic. Reuse the PIO USB host path for external musical gear where feasible. Report endpoint, CPU, buffer and pin limits.

Provide runtime base or follower selection with I²C discovery/control, synchronized TDM and local I²S. Implement working engines and a documented Waveshare pin map checked against the schematic and active SD, USB and recovery pins. Release outputs until explicitly selected and peers agree. Rehearse both directions, clock loss and fallback, showing any resource conflicts in the UI. Distinguish linked, simulated, internally looped and physically connected paths. This standalone board has no confirmed external bus peers.

Load optional engines, voices, cache pages, display/workspace, routing and transport buffers on demand. Share memory between mutually exclusive users. Size at activation, release on exit, keep allocation off real-time callbacks and refuse an over-budget change without losing the previous playable state. Compare linker maps, runtime free memory and stack peaks before and after against Play139. Exercise repeated loads, mode changes, memory pressure and recovery. No silent reduction to Solo. Stage incrementally, finish with the strongest verified integrated image and identify gaps.

Use the standalone procedure in [R9 tonight](R9-NIGHT.md#standalone-rp2040-pizero) on 3-3 only. Read-only card, watchdog, targeted BOOTSEL and verified serial recovery throughout. Verify the actual installed UF2, run host digital captures and MIDI/MSC checks, leave silent. Deliver the UF2 and concise play/role guide under /mnt/data, record the digest, evidence and final release. Play139 stays archived separately.

## R49 | probe-hub | L | Qualify four matching ports on a spare probe

Helpful R74 for the candidate profile, connector view and simulated tests.

Resources spare-probe rp2350

Try TX, RX, SWCLK, SWDIO on GP0–3, 4–7, 9–12 and 26–29, plus ground per cable. Prove four serial flows and one selected debugger, mixed family detection and stale-write rejection. Use the spare four-port probe with verified test connections. Preserve the original three-port probe. Final rotation with all targets belongs to R52. Hand the verified pin order, connector orientation and limitations to R52.

## R50 | usb-descriptors | L | Test WeAct native USB, PIO host, jumper and recovery

Helpful R33 and R36 for serial recovery and USB-only tests.

Resources rp2350

An open jumper selects the full native USB device plus PIO host. Follow the [fixed red hub plan](../../environment/BENCH.md#red-hub-on-as-right-hand-usb-c-socket). Verify its protected 5 V branch, startup, power loss and CDC recovery. Check hub and peripheral budgets before attachment. Verify APC on a suitable rated path and distinguish the tested routes. A grounded jumper requests native host with PIO parked. Check CC and power before connecting. Test watchdog override and recovery. Start with the isolated USB-only RP2350, R33/R36 recovery and native device evidence. Test the GP27 adapter and both roles when Jill provides the separate wiring. Verify the hub route after the rebuild. Report unfinished physical checks separately with the hookup needed for R52.

## R51 | usb-descriptors | M | Swap roles on a separate rig. Native host, PIO MIDI and serial

Requires R50

Resources rp2350

Follow [the separate Q20 trial](R32-B5.md#two-candidates-for-the-plan). Build and service both roles, then on a dedicated fixture verify power, pull-up and recovery. Exercise PIO USB serial Lua and MIDI with native hosting. Interrupt each path and check note releases. Report driver changes, supported transfer types and limits. This alternative leaves R52 independent.

## R52 | probe-hub | L | Commission the breadboard rig, peripherals and four probe ports

Requires R49 R50

Resources bench rp2350

Verify power, connectors, A’s local peripherals, service and Panic conductors, and rotation of A, B, C and a compute Zero through the four ports. Keep SWD released for a UART-only Zero. Jill released the original rig on 21 December 2026. Await her confirmation of the actual new wiring. Use the [Wired R9f proposal](../../environment/BENCH.md#wired-r9f-proposal-for-the-rebuild) for the white SYB-46, red C and blue B probe minis, and green DAC mini. B and C labels changed from R9e. Verify P1 B, P2 A, P3 D UART only and P4 C against live identities. Check the rear 5 V inlet, total load and separate switched hub branch on 121, with individual returns 090 and 123 on the same negative bar. Include A’s local SD, OLED, LEDs, mic and speaker. Follow the [configuration guide](../../environment/BENCH.md#what-stays-connected). Jill plans to fit stereo line out on GP22. It remains optional for R52. When fitted, verify the shared local clocks, channel order and separate output mutes. Hand back a verified inventory, recovery and idle procedure.

## R53 | stack-boot | L | Discover, silence and update a compute Zero without USB

Requires R52 R41 R44

Resources bench rp2350

Prove discovery, true local and shared Panic, independent service IRQ, one clock and fresh grants. After USB provisioning, transfer a [full-size compute application](STANDALONE.md#firmware-size-for-updates) built for the measured Zero layout over I²C. Prove recovery from late interruption and failed boot without USB or SWD. Require R42 for a TDM repeat with the same image. Report recovery without a computer, including boot and failed update traces, for the remaining new-bench work.

## R54 | object-store | M | Load and save SD performances, test boot choice and recovery

Requires R52 R46

Helpful R65 for the disposable file tests.

Resources bench rp2350

List, read and stream a test pack during a transactional song save. Inject interruption. Reopen the previous revision byte for byte. Reject stale media and leave original libraries intact. Local work can precede peer services. Use designated test media only. Rehearse save failure, explicit Save As, separate boot selection and a late card with disposable files first. Save the [whole performance](R32-B6.md#interview-round-6). Hand over repeatable files and recovery cases.

## R76 | dsp-vm | M | Switch between the starter synth and sampled instruments offline

Requires R12 R46 R64

Resources offline

Prepare R55 with the real shared C++ engine in native and WASM builds. Play R64 Soft Keys alongside shareable SoundFont and Decent Sampler instruments, using R46’s portable pack where applicable. Switch sounds under sustained notes, bound preload and recover from a missing sample or unavailable card. Compare output, voice use and memory. Publish a playable comparison and a repeatable input for R55. Leave physical streaming and timing for that round.

## R55 | dsp-vm | M | Play SoundFont and Decent Sampler alongside the starter synth

Requires R54 R46

Helpful R64 for the starter synth comparison, R76 for the combined replay and R82 for measured YD costs.

Resources bench rp2350

Use the shared sampler to play a real SoundFont and Decent Sampler instrument. Check changes under sustained notes, missing samples, bounded preload, effect cost and fallback to built-ins. Include the [starter sine comparison](R32-B6.md#what-can-run-before-the-rp2350-is-ready), per-voice and linked costs, pressure and release tests. Hand off a gentle default that can run with no card.

## R56 | lua-runtime | L | Control the rig and run real SD scripts from Lua

Requires R43 R54 R55 R53

Resources bench rp2350

List real files, select an instrument, run a card script, edit effects and routes. Block USB output while both UARTs change state. Confirm native playback, prompt recovery and Panic. Reconnect through a peer with a clean session. Include immediate expressions, independent shells, deliberate data writes, applied state, and a plain terminal walkthrough for the guide.

## R79 | usb-descriptors | M | Discover a changing USB rig and allocate streams offline

Requires R19 R34

Resources offline

Prepare R57 by replaying saved descriptors and simulated hub changes through the shared USB code. Show how a different mix of MIDI cables, audio directions and storage becomes selectable. Treat only the APC control surface specially. Compare the resources used at discovery, activation and release. Exercise identical devices, changed port order, a full budget and unplugging one active device while another plays. Publish an interactive inventory and traces that R57 can compare with hardware. Report modeled costs separately. R50 stays on hold.

## R57 | usb-descriptors | M | Discover arbitrary USB devices and open streams on demand

Requires R50 R52

Helpful R79 for descriptor replays and resource accounting.

Resources bench rp2350

Run native USB device plus PIO host under real hub load. Enumerate actual MIDI cables and audio directions. Measure idle and active resources, reboot and hot-plug behaviour. Route APC feedback to one host. Only the APC panel is special. Activate routes on demand, leaving active outputs stable. Test arbitrary devices and save inventory and resource traces.

## R58 | usb-descriptors | L | Compare USB audio paths and run two audio devices together

Requires R57

Resources bench rp2350

Compare native and PIO hosting, separately testing input and output and then C’s stereo stream with an audio interface. Record drift and unsupported modes. Preserve MIDI, local audio and the computer path if PIO playback fails. Repeat the R45 phrase where possible and report the supported profiles and measured limits for R63.

## R59 | usb-descriptors | L | Bridge MIDI and audio between two computers

Requires R53 R57

Resources bench rp2350

First use A and B as native devices over proven TDM. Test both directions, then full duplex. Repeat ten minutes on independent PCs under hub load with an APC reconnect. Count lost releases, echoes, sample gaps and buffer drift. PIO audio is separate. Keep two physical computers distinct from a replay on one machine. Supply a digital trace and hookup for the guide.

## R75 | patchbay | M | Rehearse USB and TDM route changes in the patchbay

Requires R06 R37 R48

Resources offline

Use the actual patchbay with the R48 replay to prepare R60. Switch a held note between simulated USB and TDM paths while a second source plays the same pitch. Inject stale copies and delayed releases. Check note ownership, gain and continuity when grouping route, effect and mixer edits. Compare native and WASM results, publish a playable demonstration and hand R60 the replay and expected events. Keep physical qualification in R60.

## R77 | patchbay | M | Keep note releases in order during route changes

Requires R75

Resources offline

Reproduce the stuck C4 in R75’s overtaken case. Keep each source’s delayed release and later pedal event in order across USB and TDM without delaying an independent player. Distinguish late, duplicate and truly lost events. Test bounded queues, disconnect and Panic against the original R75 cases. Measure added latency and memory. Publish a playable before and after comparison, native and WASM evidence and a regression replay for R60.

## R60 | patchbay | M | Switch between USB and TDM without doubling notes

Requires R53 R57 R37

Helpful R75 for the patchbay replay and R77 for the delayed release regression.

Resources bench rp2350

Route C over USB and TDM. Switch a held note between paths and inject a delayed duplicate. Preserve legitimate unisons, release each note once, and keep the mix gain stable. Check grouped route, effect and mixer edits. Check independent source ownership and the [first-sound routing rules](R32-B6.md#answers-19-to-27). Supply transitions and expected results to R61.

## R68 | apc-emulator | M | Redesign APC page selection and controls across pages

Requires R31 R66

Helpful R20 for the two real MIDI cable roles and R47 for transport behavior.

Resources offline

Brainstorm and prototype a consistent APC Key 25 mk2 interface in the emulator. Free the vertical Scene buttons beside Stop for their labelled roles. Compare Jill’s Shift + Sustain idea for a page chooser on all 40 pads with at least one Shift shortcut that stays on the panel. Show the current page, available destinations, selection, cancel and return. Test access to all 40 positions without having to implement 40 pages.

Use the printed legends wherever possible. Show how the same controls, colors and feedback work across the six R31 layouts, Files and naming, the R61 drum groups and future instrument and effect pages. Keep everyday actions predictable, including transport, Panic and Main. Make the choices usable with the APC alone and show what an optional OLED adds.

Replay Shift on cable 1 and Sustain on cable 0 from the same APC. Try both press and release orders, timing skew, a pedal already down, held notes, another MIDI source and either port disappearing. Check for stuck notes, lost sustain, accidental launches and leaked pad releases. Publish a playable comparison on the live page, a recommended control map with tradeoffs for Jill, and replay cases for R61. Use local simulation throughout.

## R78 | apc-emulator | M | Play and recall a sampled set on the virtual APC

Requires R46 R47 R65 R68 R76

Resources offline

Rehearse R61 from the virtual panel. Connect R68’s controls to the shared R76 instruments and R46 kit. Play all eight drum blocks at four velocities, split the keyboard, change pages under sustain and launch on the R47 transport. Name a set, save explicitly to simulated storage and reload it following R65. Check sound, held notes, feedback and restored settings. Publish a playable walkthrough and a repeatable sequence for the physical APC and OLED check in R61.

## R61 | apc-emulator | L | Play, edit, name and recall a set from the APC and OLED

Requires R60 R47 R55 R68

Helpful R66 for the keypad and Files replay, R78 for the sampled performance rehearsal and R85 for pad feedback without a display.

Resources bench rp2350

Test drum velocity groups, split notes, Files, mixer, instrument and effect pages, timed launches and panel feedback. On the drumkit page, use the top row to select eight kits. Arrange the remaining 32 pads in eight 2×2 instrument blocks, four across and two down. Use color to distinguish neighboring blocks. Give every block the same four velocity positions. Change pages under sustain. Move a song folder and recall its sounds. Replay the R68 control map and verify its gestures on the real APC. Use the [approved keypad and recording modes](R32-B6.md). Check OLED responsiveness, cancellation, collisions, explicit named SD save, separate boot choice, and Studio settings via serial Lua. Supply a tested control card.

Repeat the Files sequence with the physical OLED. Verify readable names by camera and measure service gaps during incremental updates against the display-free baseline.

## R70 | dsp-vm | S | Model compute and codec capacity on the existing data lines

Requires R22 R37 R38

Helpful R28 for placement and resource accounting.

Resources offline

Prepare the early model for R62 from completed results and the [fixed board design](STANDALONE.md#full-stacks-at-48-khz). Compare one to five compute Zeros and full stacks of Processing, Audio or mixed modules. Show discovery, power, clock loading, control overhead, guard time and simultaneous stream limits separately. Use ranges for unmeasured costs. Rehearse selecting active codecs, exceeding capacity and releasing a slot before reuse while keeping other routes playing. Publish the model, assumptions and repeatable cases for R62. Physical qualification stays with the later rounds.

## R62 | dsp-vm | L | Measure scaling from one to five compute Zeros

Requires R53

Helpful R70 for the early capacity model and selection cases.

Resources bench rp2350

Build a resource model early. Test each available count with R22’s score. Verify bus loading, traffic, memory, power, deadlines, loss and rejoin. Require R39 and renewed electrical checks for shared lines. Mark unbuilt configurations as models. Publish the capacity table for R63 and distinguish real worker counts from projections.

Model Jill’s [full stack cases](STANDALONE.md#full-stacks-at-48-khz) with the existing hardware and data lines. Compare 16 Processing modules, 16 Audio modules and a mixed stack. Report discovery, power and simultaneous stream limits separately, including what remains unmeasured.

Keep all discovered codecs selectable. Allocate audio slots only to the subset the user activates. At capacity, explain the limit and let the user swap one active codec for an idle one without unplugging anything. Verify that inactive codecs release the bus, the old writer releases its slot before reuse and unrelated routes keep playing. Report any interruption or hardware limit.

## R63 | usb-descriptors | L | Qualify one release across both chips and optional hardware

Requires R44 R56 R58 R59 R60 R62 R61 R48

Helpful R83 for transport timing and R84 for settings readback during playback.

Resources bench rp2350

Integrate throughout. Compare the shared build on bare and expanded boards, native and WASM traces, storage, scripting, playback, resets, measured limits and recovery. Confirm firmware size and a viable future update path on actual flash. Repeat the [update and rollback tests](STANDALONE.md#firmware-size-for-updates) using the actual release image on each supported peer-update target. Rehearse the full guide before R32. Repeat the early control, sound and failure tests on the integrated build. Hand R32 the candidate revisions, measured capacity and outstanding hardware limitations.

## R64 | dsp-vm | S | Compare the two starter sine instruments offline

Requires R16

Resources offline

Run the [early comparison for R55](R32-B6.md#what-can-run-before-the-rp2350-is-ready). Compare the velocity-sensitive sine in duo.rack with a shared 256-point table. Price total and incremental linked size, shared and per-voice RAM, release tails, loud chords and timing. Distinguish target builds from host timing. Hand off a gentle card-free default, a digital reference and a repeatable comparison for later hardware tests.

## R65 | object-store | S | Rehearse Save As and boot selection on disposable files

Requires R46

Resources offline

Use a private working copy of the R46 pack and [the agreed save rules](R32-B6.md#interview-round-6). Rehearse named saves, replacement, interrupted writes, missing storage and a separate boot choice. Verify the prior performance survives, failed edits remain recoverable and ordinary use never autosaves. Give R54 reproducible cases for its later physical SD test.

## R66 | apc-emulator | S | Try Files and the 40-pad keyboard in the emulator

Requires R31

Resources offline

Use the [approved keypad](R32-B6.md#proposed-controls-to-try) with a simulated directory and OLED. Test the Files shortcut from each page, both release orders, all pads, JAZZ 90, Cancel, duplicate names and separate confirmation. Hold key 71 across the switch and check that editing never triggers a scene. Supply the replay to R61. Physical pad and OLED checks remain separate.

## R80 | usb-descriptors | L | Give Jill a playable WeAct RP2350B Studio with USB serial and UART updates

Requires R08

Helpful R33 R43 R73 for recovery, independent consoles and the UART transfer.

Resources offline

Jill has the WeAct in hand. Give her a single installable UF2 with the six Studio performances, MIDI, audio, browser controls and Lua. Retain normal USB device mode. Provide deliberate reboot and ROM BOOTSEL requests plus actual firmware upload, verification and activation independently via USB CDC and the reserved UART0 (GP32 TX, GP33 RX, confirm the board mapping). Include the uploader, exact instructions and a simple musical test. Exercise interrupted, invalid and successful installs, recovery and playback offline. Preserve remote recovery and a watchdog. State physical checks outstanding. Deliver files directly to Jill. No board access or R50 resumption. This preview is independent of the final release.

## R147 | apc-emulator | M | Route MIDI channels in the Linux travel player

Requires R101 R105

Resources offline

Build a separate Linux travel update using the existing player. Preserve channels and System events through decoding, map channel 1 to slot 1 and channel 10 to drums, keep APC control separate. Support editable channel mapping and instrument selection on a constrained player. Verify simultaneous keys and pads, note releases, existing demo and ARM cross-builds. Report available slots and limitations. Use the shared channel and voice decisions 10–11 in orchestration/docs/adr.

## R148 | dsp-vm | M | Configure instrument loading and voice sharing

Requires R64

Resources offline

Implement a portable allocation component and executable tests for the sixteen instrument slots. Start with one loaded, drums at ten. Support single and multi modes, refusal on insufficient memory, fixed limits, shared stealing and guaranteed minima with borrowing. Verify late releases, merged notes, pedal and allocation refusal. Hand off a reusable header with example and constraints. See performance decisions 10–11.

## R149 | mmedia | M | Split keys and pads on the Waveshare travel firmware

Requires R146

Resources offline

Produce a separate candidate UF2 from the staged Studio146 release with musical channel 1 and channel 10 split to keys and drums on one external cable. Preserve velocity, APC control protocol, Studio, SD and recovery. Share channel handling with Linux where possible. Verify offline build, binary identity, RAM and functional traces. State limits and leave the installed release untouched.

## R150 | apc-emulator | S | Keep APC key gestures with the travel channel split

Requires R147

Resources offline

Correct the R147 regression. Give the APC keybed its original focused routing and step editor where needed, preserve the normal channel split on other keyboards, check the Pico bridge still sends notes to its musical cable, and verify ARM builds and offline tests before packaging.

## R151 | patchbay | S | Verify the two external channel maps and MIDI Thru

Requires R87

Resources offline

Supply a shared portable C++ mapping component to implement performance decision 10 including many-to-many input and output channel assignment, channel-neutral internal streams, the separate System connection and transparent Thru. Test the MPK use case, active-channel indications, overlapping notes and clock isolation. Document integration boundaries.

## R152 | apc-emulator | M | Build the P85 Wrap keyboard lab and shared key lights

Requires R94

Resources offline

Jill requested a dedicated piano workbench. Compare a playable split under a command layer with a shorter controller, verify release order and zero through three pedals, then test model profile recall and strip feedback on and off. Share the musical engine with Pocket and show the pad palette on the recent APC keybeds. Keep real USB and physical strip validation separate.

## R153 | p85-wrap | S | Play the piano through pedal gestures and recall a controller profile

Requires R94

Resources offline

First incremental dedicated P85 Wrap panel. Verify the 88-key command map, a short keyboard with no pedals, controller profile recall, correct release order and optional virtual lights. Coordinator integrates into Pocket and the authenticated lab page.

## R154 | android | S | Verify standalone Pocket and APC on Android

Requires R153

Resources offline

The Android owner uses branch labs/android at /workspace/labs/android. Start from 551788e under labs/apc-emulator/pocket. Verify the signed build, touch APC, key lights, P85 Wrap and sample playback without a controller. Distinguish emulator results from phone, USB and screen-off behaviour. Record evidence and hand back through this ledger.

## R155 | p85-wrap | L | Complete the P85 Wrap performance interface

Requires R153

Resources offline

**Owner and outcome.** Jill wants a musician to play and configure miniMIDI from the piano alone. The dedicated p85-wrap owner has the full remaining interface, including its playable Labs experience, through completion. Deliver incrementally under this one round. The owner chooses the experiments, order, design and tests. Scale selection is one increment. No further assignment per feature is needed.

**Reference.** Jill’s original `/mnt/data/P85-wrap-manual.pdf` defines the 88-key layout, modifiers, combinations, values and musical behaviour. `/mnt/data/miniMIDI-P85.html` illustrates the experience and includes proposals beyond the chart. R153 on labs/p85-wrap (2ecfc42), the integrated Pocket player (551788e), R152 browser evidence and R94 shared-state work are available to reuse. This brief supersedes the first-increment limits in BRIEF.md.

**What a player can do.** Play both hands and keep the two middle octaves musical while editing. Select a half, store and recall the 24 presets, route to local sounds, drums or external MIDI, and control channel, bank, program, pitch and scale. Perform with and record the four arpeggiator patterns and five drum patterns, use the GM drum layout, and control click, tempo, meter and accents. Follow the chart for tap, hold, combined and reset actions. Changes must affect what plays or what leaves the MIDI port. A label alone counts as unfinished.

**Portability.** Support configurable 88-key and shorter controllers with zero through three pedals. Recall profiles by USB identity where available and provide a practical alternative where it is unavailable. Keep the instrument usable without lights. Optional strip feedback should communicate the current key functions and musical state. Keyboard, pedal and controller changes must release cleanly.

**Completion.** A musician can try the interface on a dedicated Labs page with the shared player, using simulated controls or a connected controller. Give a brief guide and reproducible evidence covering the chart, adapted profiles, musical results and integration. Identify the tested revision and reusable deliverables for Pocket and Android. Keep simulated strip and MIDI results distinct from real-device evidence. Work in the owner's checkout, respecting sibling ownership. Record any missing behaviour or integration blocker in a resumable hold. Leave physical validation for authorized hardware access.

## R156 | p85-wrap | L | Take the complete P85 performance surface onto the portable player

Requires R155

Resources offline

Read PARITY.md in the primary rounds folder. Own the portable P85 behaviour for the nine builds. Deliver the latest complete chart and controller profiles as a reusable implementation that also runs without a browser. Compare its gestures, patterns, timing, note releases, live mirroring and optional strip feedback against c687c5a. Include small keyboards and zero to three pedals. Hand the common player an executable interface with evidence and a resource budget.

## R157 | apc-emulator | L | Share the current APC controls and feedback on every player

Requires R152 R150

Resources offline

Read primary PARITY.md. Deliver the common portable APC surface using the current panel and real and simulated APC protocol. Preserve the playable pages, step view, pads, knobs, navigation, layers, key colours and feedback from applied state. Demonstrate page changes, disconnect and control from a second surface without losing the performance. Give the common player the same controller behaviour for a physical device or a screen. Include automatic playhead page following from PARITY.md in the portable player and current web APC views.

## R158 | patchbay | L | Discover and patch physical and simulated devices through the same graph

Requires R151

Resources offline

Read primary PARITY.md. Own shared discovery, capability reporting and routing for multiple MIDI, audio and storage endpoints. Deliver reusable code and tests with live adapter examples, saved routes, reconnection, defaults, channel maps, system messages, loop prevention, effects, and clean release. Make both simulated and attached endpoints individually usable through the same interfaces. Preserve the approved channel-neutral merge semantics.

## R159 | dsp-vm | L | Run native and VM instruments and effects from one dynamic rack

Requires R148

Resources offline

Read primary PARITY.md. Deliver shared executable native and VM instruments and effects, including FM and mixed chains. Reuse the existing engines. Demonstrate runtime load, swap, voice configuration, admission, recovery and meaningful render comparisons with small RAM, desktop and WebAssembly. Preserve releases and sounding parts. Expose measured resource demand and clear refusal reasons for integration.

## R160 | sequencer | L | Sequence, record, loop and overdub a portable performance

Requires R141

Resources offline

Read primary PARITY.md. Own reusable timing, sequence, audio tape and overdub support. Play a recorded loop after freeing the original instrument, play another instrument, overdub and recover. Demonstrate transport, sync, persistence, constrained buffers, storage streaming, end-of-loop continuity and clean failure. Hand the common player the tested implementation. Expose the applied transport position for shared sequencer page following in PARITY.md.

## R161 | object-store | L | Load the same project and samples from any available storage

Requires R140 R142

Resources offline

Read primary PARITY.md. Own portable project and asset storage, sampler and streaming integration. Reuse portable files, prepared samples, SoundFont and Decent Sampler work. Demonstrate real imports, short and long samples, persistence, media loss and recovery on file and simulated block backends. Provide redistributable fixtures, project exchange and bounded working sets for the common player.

## R162 | probe-hub | L | Play and navigate from the Waveshare LCD HAT

Requires R146 R147

Resources offline

Read primary PARITY.md. Own the HAT display, buttons and joystick as a shared surface with real drivers for Waveshare RP2040-PiZero, Linux Pi Zero and Zero 2 W. Verify physical pin mapping, SD and USB coexistence and SPI, I²S and TDM conflicts. Demonstrate useful status, navigation and performance actions in simulation with display captures and input replay. Keep headless operation available. Deliver buildable adapters and supported wiring guidance.

## R163 | stack-boot | L | Make the four RP boards host and discover external gear

Requires R158

Resources offline

Read primary PARITY.md. Own deployable RP I/O adapters and board profiles across Waveshare RP2040-PiZero, WeAct RP2350B, RP2040-Zero and YD-RP2040. Integrate USB host, hub, device, MIDI, audio, storage and available board buses with the common discovery graph. Verify resource allocation, conflicts, fallback transports, hotplug and update paths in builds and simulation. Document physical prerequisites for each profile.

## R164 | virtual-rig | L | Assemble one portable miniMIDI player and reference performance

Requires R156 R157 R158 R159 R160 R161

Resources offline

Read primary PARITY.md. Own common integration. Deliver one working portable runtime consuming all six handoffs, including a saved reference project and deterministic input replay usable by every target owner. Resolve real interface mismatches. Verify native, WebAssembly and constrained RP builds. Show full musical behaviour, resource admission and failure recovery. Publish the exact common revision and runnable reuse instructions in the handoff. Pin the requirements, project and replay baseline from docs/one-minimidi.md for the release record. Include the four-row sequencer page-follow test from PARITY.md in the common replay.

## R165 | mmedia | L | Ship Waveshare RP2040-PiZero with the common player and HAT

Requires R149 R162 R163 R164

Resources offline

Read primary PARITY.md. Deliver the integrated Waveshare RP2040-PiZero UF2 with the full common performance, native USB profile and host options, microSD, bus roles, display and controls. Exercise the common suite, HAT present and absent, storage and recovery. Report linked RAM and flash, remaining headroom and runtime constraints.

## R166 | stack-boot | L | Ship WeAct RP2350B, RP2040-Zero and YD-RP2040 builds

Requires R163 R164

Resources offline

Read primary PARITY.md. Deliver three independently verified standalone firmware artifacts from the same player and board profiles. Test each through the common performance, host and device paths, resource and recovery cases. Respect actual memory and board differences, including optional PSRAM and unpopulated peripherals. Keep each release and its evidence distinct.

## R167 | virtual-rig | L | Play the shared performance across the WebSocket MIDI Room

Requires R164 R11

Resources offline

Read primary PARITY.md. Integrate into the real WebSocket MIDI Room. Show separate clients playing through the same controls, physical or simulated adapters, shared performance state and local navigation. Exercise reconnect, feedback, local permission boundaries, audio and storage access and the common replay. Deliver the usable room and repeatable browser evidence.

## R168 | usb-descriptors | L | Bring the shared player and surfaces to miniMIDI Studio

Requires R164 R08

Resources offline

Read primary PARITY.md. Integrate into miniMIDI Studio for browser-only and connected operation. Preserve project editing, load and save, live device selection and existing Studio workflows. Verify the common replay in WASM and against the connected protocol with simulated devices. Ship the working application and offline bundle.

## R169 | apc-emulator | L | Ship the same headless performance on Linux Zero and Zero 2 W

Requires R162 R164

Resources offline

Read primary PARITY.md. Deliver matching installable Linux builds for the original ARMv6 Pi Zero and Pi Zero 2 W with native discovery, storage, audio, controllers and optional HAT. Preserve travel startup, network recovery and headless controls. Run both architecture builds under emulation, compare the common performance and provide separate install and rollback instructions without altering any live Pi.

## R170 | android | L | Ship native Android with the full portable performance

Requires R164 R154

Resources offline

Read primary PARITY.md. Deliver a signed ARM64 APK with the latest P85 and APC, native audio engine, standalone touchscreen playing, USB and virtual endpoints, device storage and sample access. Exercise the common performance, WebView compatibility, lifecycle and screen-off controller use. Include emulator evidence and separate physical-device limitations.

## R171 | patchbay | L | Verify the nine releases against one performance

Requires R165 R166 R167 R168 R169 R170

Resources offline

Read primary PARITY.md. Independently validate the nine target artifacts, common project interchange, controls, discovery, recovery, resource reports and musical results. Resolve integration discrepancies with their owners through the ledger. Produce one navigable release index with runnable artifacts, checksums, source revisions, evidence and honest per-target limits. Use docs/build-record.md to compare all nine rows against the same six reference checks and list stale or missing results explicitly. Hold unresolved parity failures for correction. Verify automatic sequencer page following across all relevant surfaces as specified in PARITY.md.

## R172 | android | L | Consolidate Pocket and Crossing into one Android app

Requires R154 R170

Resources offline

Jill redirected this same claim to one Android release. Use Crossing R170 as the shared player, project format and Android service. Bring Pocket’s useful controls and in-progress fixes into that app. Keep the old packages as references. Maintain only one engine, session and APK line. No parallel Pocket release. Protect existing installs and saved work. Explain which installation updates in place and how to move any supported files. Keep the other platforms unchanged.

Keep quick play, chords and backing, accessible track mixing and sample playing alongside Crossing’s APC, P85, routing, native and VM parts, tape and project workflows. Use the same state and controls across views. Record any Pocket capability that still differs, including WAV compatibility, at the first usable checkpoint. Use the primary docs/one-minimidi.md checks 1–6, with focused tests of changed paths and project compatibility. Keep the playing session and MIDI alive through screen lock, background and activity recreation, with an explicit service stop. Mute only changes audible output. Exercise an edited sequence, changed preset and controls across these transitions. Distinguish process death from returning to a live session.

Keep the existing APC. Provide optional meaningful labels with visible dial values and motion, pad sweeps with reliable release, and APC-only landscape fullscreen with an exit. Make sequence copy and paste direct with clear source and destination. Make Mixer changes understandable and audible, keep essential controls accessible from the pads view and clarify file actions and macros. Include a short accessible offline manual with worked examples. Prefer small fixes and existing controls. No cosmetic redesign, extra features or other platform rollouts.

Hand back a locally signed ARM64 APK, manual, tested revision, focused muted checks and remaining gaps. No physical devices, push or external publication. Stop at a usable checkpoint and report any outstanding requests to Jill before further work.

## R173 | android | L | Bring Pocket instruments, drums and songs into one Android release

Requires R172

Resources offline

Jill directly requests a single Crossing successor with Pocket playing power, the full kit, instruments, songs, grid and session fixes. Remove arbitrary mobile performance caps. Preserve installs and saves, run muted software checks against [One miniMIDI](../../../docs/one-minimidi.md) and deliver the signed APK and linked PDF locally. Android only.

## R174 | android | S | Edit drum levels, stop service and load built-ins from Files and APC

Requires R173

Resources offline

Jill directly requests per-drum relative levels, accessible background service shutdown and built-in songs and instruments in Files for APC testing.

## R175 | android | S | Balance mobile drums and bundle full General MIDI SoundFont

Requires R174

Resources offline

Jill requests amplitude and power checks, phone kick correction and a bundled General MIDI SF2.

## R176 | android | S | Restore current song and mix instrument choices in Files

Requires R175

Resources offline

Jill requests restart continuity, mixed Files presets and scene, chain and length instructions.

## R177 | stack-boot | L | Run a headless Waveshare RP2350-USB-C with the red hub

Requires R166 R176

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Own the dedicated board. Deliver the standalone board firmware, concurrent USB paths, reserved SD pins, status LED and guide described in the Waveshare section. Start immediately on existing player interfaces. R184 integrates the shared 1.5 handoff.

## R178 | virtual-rig | L | Extract the portable Crossing 1.5 player and replay

Requires R171 R176

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Make the Android improvements reusable across native, WASM and constrained targets. Deliver one pinned implementation, compatible projects, assets, controls, resource profiles and executable parity fixtures. Expose bounded external storage hooks. Coordinate through the ledger with R179.

## R179 | mmedia | L | Prepare constrained media and writable takes for Crossing 1.5

Requires R165 R166 R176

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Provide reusable external GM/sample storage, project and tape support within RP budgets. Test SD and USB-backed paths with simulated I/O, including one-second print plus overdub, failed writes and restart without rebuilding. Hand off a compatible pack and adapters to R178, R183 and R184.

## R180 | apc-emulator | L | Refresh Linux Zero and Zero 2 W from Android 1.5

Requires R169 R178

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Ship both Linux packages with common controls and content, headless APC and HAT workflows, service continuity, restart and QEMU checks.

## R181 | usb-descriptors | L | Refresh Studio from Android 1.5

Requires R168 R178

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Deliver the standalone Studio and connected views, testing browser play, touch, Files and exchange with the new reference.

## R182 | virtual-rig | L | Refresh WebSocket MIDI Room from Android 1.5

Requires R167 R178

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Deliver the room with two browser clients. Include live tape operations, local views, permission boundaries, reconnect, shared edits and recovery.

## R183 | mmedia | L | Refresh the four existing RP releases from Android 1.5

Requires R178 R179

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Deliver standalone UF2s for Waveshare RP2040-PiZero with isolated HAT option, WeAct RP2350B, RP2040-Zero and YD-RP2040. Preserve target recovery and role differences. Verify writable takes, restart and content at actual target budgets. Never target Delta.

## R184 | stack-boot | L | Finish the Waveshare headless Crossing 1.5 release

Requires R177 R178 R179

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Deliver the single updated Waveshare RP2350-USB-C UF2 with the common player, media, LED and APC workflows. Recheck the entire headless board brief, including concurrent USB and effective performance limits.

## R185 | patchbay | L | Compare ten Crossing 1.5 targets with the Android reference

Requires R180 R181 R182 R183 R184

Resources offline

Read primary [Crossing 1.5](CROSSING-15.md). Independently verify all nine updated targets against Android R176, including the new board. Provide a navigable offline index, downloads, evidence, compatibility, remaining gaps and a release decision.

## R186 | apc-emulator | L | Recover the Linux Zero image and boot straight into headless play

Requires R180

Resources offline

Jill reports power but no Wi-Fi or Waveshare LCD on the 22 December card. Investigate the original /mnt/data/miniMIDI-Zero-IT.img.xz and /mnt/data/zero-work without touching physical devices or exposing private data. Separate demonstrated faults from hypotheses. Deliver one user-flashable tested .img.xz with checksum, build recipe and short first-boot and fault guide. Target Pi Zero 2 W first, also original Zero W and non-W Zero ARMv6 with compatible userspace. Verify boot firmware, kernels, DTBs, root and first-boot expansion, service enablement and dependencies, radio firmware and Italy region. Boot independent of network, display and USB availability. Provide early visible progress and accessible diagnostic evidence. Support the actual Waveshare 1.3 inch ST7789 240x240 HAT and controls on fitted boards.

Start a passwordless 2.4 GHz miniMIDI hotspot on W models by default without a saved network or internet. Supply DHCP and a working local browser player at a stable address. Keep privileged administration, credentials, SSH and arbitrary execution off the open network. Preserve protected setup and existing useful functions where safe. Non-W must play standalone with HAT and document connectivity options. No personal secrets or keys in the image.

Use the current Linux R180 packages as starting point. Audit and carry over applicable latest Android and RP2350 fixes through labs/android 121a2e1 and labs/stack-boot/keys d929ff4 and any newer changes. Include APC mk2 panel binding, Pages at start, feedback pacing, keyboard coexistence and audio fixes. Verify the shared docs/one-minimidi.md checks 1–6, restart, APC and audio without a browser. Check the actual final extracted image and boot under emulation where feasible, including repeat boots and offline setup. Clearly distinguish mocks, image inspection and physical unknowns. Keep prior files intact, commit locally and stage under /mnt/data/R186 with evidence and release notes. No pushes, hardware, additional agents or other target rebuilds. Record receipt and handoff, close done or hold and stop.

## R187 | object-store | L | Preserve both SD Pack trees

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Inventory paths, naming, slots, capacities, firmware variants, .ncm, .ncg and samples. Independently count projects, banks and PCM parameters, separate Mac metadata. Deliver safe desktop Pack reader and fresh-tree writer, hashes, byte round trips for all files and targeted sample replacement with unrelated data preserved.

## R188 | sequencer | L | Read and edit Tracks sessions

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Review and reuse circuit-tracks-tools and NCS spec after checking license. Test 31 × 160780 and nonzero alleged padding. Map sequence fields and uncertainties. Implement desktop reader and writer, all-file byte replay plus targeted musical edits and diff evidence.

## R189 | mmedia | L | Read and edit Rhythm sessions

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Test 16 × 169092, proposed shared 740-byte prefix and 2600-byte pattern against both corpora. Investigate slots, flips, timing, patterns and Grid FX references. Deliver independent desktop reader and writer, lossless replay and targeted edits or documented unknowns.

## R190 | dsp-vm | L | Map Tracks patch banks

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Test 340-byte presets at 512-byte strides, short tails and sparse banks. Preserve gaps, verify every bank and targeted edits. Map voice parameters, macros and uncertainties for synth work.

## R191 | virtual-rig | L | Prove native Pack edits and audition a pattern

Requires R187 R188 R189 R190

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Integrate all adapters. Browser open and audition one real pattern from each local Pack early. Save fresh native trees, reparse and compare edits and all unrelated bytes. Show evidence and unresolved fields. Provide a one-change fixture and diff tool for later device or Components comparisons.

## R192 | sequencer | L | Play both profiles on the shared sequencer

Requires R188 R189

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Implement constrained Tracks and Rhythm profiles, imported pattern editing, scenes, chains, automation, microtiming, probability, gate, velocity, direction and transport. Compare timestamped traces with documented expectations and any available device traces. Preserve unrestricted mode.

## R193 | mmedia | L | Play native samples and prepare portable kits

Requires R187 R189

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Implement slot flips, pitch, start, length, envelopes, reverse, loops, slices, choke, filtering, distortion, recording and fresh saves. Compare streaming and preload. Preserve SF2, Decent and prepared kits. Demonstrate rendering to native slots with loss preview.

## R194 | dsp-vm | L | Render representative Tracks patches

Requires R190

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Reuse native and VM synthesis. Cover oscillator, filter, envelopes, LFO, mod matrix, macros and voice behaviour progressively. Offer audition and parameter coverage with reproducible renders and optional recording comparisons.

## R195 | apc-emulator | L | Use Circuit as controller and sequencer

Requires R187

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Use both official programmer guides. Map USB and DIN, notes, CC, NRPN, SysEx, programs, projects, clock ownership, feedback and actual LED limits. Demonstrate simulated bidirectional control and external sequence ownership through existing surfaces, no echo or stuck notes. Provide opt-in physical test instructions only.

## R196 | patchbay | L | Compare mixer and effect behaviour

Requires R188 R189

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Reuse level, pan, delay, reverb, sidechain and Grid FX processors. Test automation and bypass, impulses, semantics and resource costs. Distinguish inferred mappings from audible equivalence.

## R197 | object-store | L | Exchange projects across all six directions

Requires R191 R192 R193 R194 R196

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Build conversion between each pair of Tracks, Rhythm and miniMIDI both ways. Preserve original bytes and assets. Preview unsupported data and offer rendering or explicit simplification. Exercise Night Train, Glass Tide, Night Ferry and NIGHT 8 where available. Show native return diffs.

## R198 | usb-descriptors | L | Play and edit in three Studio modes

Requires R195 R197

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Integrate a local Studio demo with virtual Tracks and Rhythm surfaces and unrestricted miniMIDI. Demonstrate native open, play, edit, fresh save and return via conversion. Expose controller adapter with simulator and explicit opt-in device workflow. Include clear loss preview and manual. Deliver the Circuit browser listening test for both full ZIPs per CIRCUIT.md.

## R199 | virtual-rig | L | Audit interoperability and publish a local review index

Requires R198

Resources offline

Read primary [Circuit programme](CIRCUIT.md). Independently replay all Packs and six paths. Test malformed media, transport, 32-frame deadlines and resource bounds. Deliver local index, working examples, compatibility matrix and minimal future hardware exchange protocol. Separate device proof from hypotheses. Verify all 47 projects in the browser listening test and publish the hosted Labs showcase per Circuit Web demos. No push.

## R200 | usb-descriptors | M | Correct Circuit Studio sample retriggers

Requires R199

Resources offline

Fix R198 hosted Studio and portable build. Both profiles use one voice per sample track. Next hit cuts the previous tail at the exact trigger, including flips, repeated loops and microsteps. Keep other tracks and synth polyphony independent. Prove with overlapping long samples and rerender both official ZIPs, report audible approximation limits. Label supported imports including both ZIPs, show loading and clear errors. Follow [shared behaviour](../../../docs/one-minimidi.md) and Circuit Web demos. Verify visible controls in muted browser with real local official archives, preserve existing formats, report URL, revision and replay evidence. No hardware or push.

## R201 | virtual-rig | M | Clarify Circuit showcase imports

Requires R199

Resources offline

Update hosted R199 and R191. Show accepted inputs beside each demo link and local picker, single versus multiple ZIPs, preset vs project, unsupported formats and loading. Keep R199 Tracks preset ZIP and CPB working, explain Rhythm. Link hosted Studio for latest retrigger fix. Follow [shared behaviour](../../../docs/one-minimidi.md) and Circuit Web demos. Verify visible controls in muted browser with real local official archives, preserve existing formats, report URL, revision and replay evidence. No hardware or push.

## R202 | mmedia | M | Open original Circuit ZIPs in Recorder

Requires R199

Resources offline

Add both original Circuit ZIP formats to R193 sample selection alongside current WAV and folder inputs. Clearly label choices, progress and errors. Follow [shared behaviour](../../../docs/one-minimidi.md) and Circuit Web demos. Verify visible controls in muted browser with real local official archives, preserve existing formats, report URL, revision and replay evidence. No hardware or push.

## R203 | apc-emulator | M | Open original Circuit ZIPs in Circuit Duet

Requires R199

Resources offline

Add both original Circuit ZIP formats to R195 alongside existing files/folders. Clearly label choices, progress and errors. Provide refreshed portable companion for Studio owner. Follow [shared behaviour](../../../docs/one-minimidi.md) and Circuit Web demos. Verify visible controls in muted browser with real local official archives, preserve existing formats, report URL, revision and replay evidence. No hardware or push.

## R204 | probe-hub | M | FW-T05 — Freeze the minimal experiment contract and deterministic test runner

Resources offline

[FW-T05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Versioned C headers and fixture format, fake 32-frame clock, module-call harness, golden trace comparator, result/footprint template.

Acceptance · A dummy PB, RR and callable entry build independently on native PC; synthetic clock, event window and negative fixture reproduce; consumers can import headers without the full player.

## R205 | stack-boot | M | FW-E01 — Start a minimal bootstrap without a musical engine

Requires R204

Helpful R212

Resources offline

[FW-E01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable boot state machine, fake ROM/HAL, board capability and serial commissioning fixture, stock cross-builds where applicable.

Acceptance · Cold/unconfigured/invalid-plan cases reach explicit recoverable state; no SD-dependent bootstrap circularity; demonstrate no full player dependency.

## R206 | sequencer | S | FW-E02-CLOCK — Prove the absolute audio-frame/block clock

Requires R204

Resources offline

[FW-E02-CLOCK](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e02-clock) · [Reuse, hosted demo and handoff](FIRMWARE.md). 32-frame clock and deterministic tick source; epoch and start-frame fixture.

Acceptance · Exactly 32 frames per tick, stable epoch, wrap/long-run and independent tempo cases; no wall-clock sleeps in tests.

## R207 | audio-buffers | M | FW-E02-MEM — Prove arena, circular windows and publication semantics

Requires R204

Resources offline

[FW-E02-MEM](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e02-mem) · [Reuse, hosted demo and handoff](FIRMWARE.md). Arena/view implementation, 64-byte PCM allocation, history/current/future fixture and publication API.

Acceptance · Wrap and recycle only the intended future cell; writable history preserved; multiple read views and exclusive writer publication tested; no global barrier.

## R208 | dsp-vm | S | FW-E08 — Qualify shared numerical primitives

Requires R204

Resources offline

[FW-E08](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e08) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable fixed-point/float helpers, saturation/rounding and table fixtures, ARM object audit.

Acceptance · Boundary vectors agree with reference under declared numeric profile; record helper imports and SRAM code/data; no mandatory shared rack.

## R209 | usb-descriptors | M | FW-HAL-COMM — Validate one bidirectional communication-stream contract

Requires R204

Resources offline

[FW-HAL-COMM](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-hal-comm) · [Reuse, hosted demo and handoff](FIRMWARE.md). Fake/native USB MIDI and CDC or UART adapters, distinct MIDI window and byte RX/TX queue fixtures.

Acceptance · Preserve MIDI order and port identity without mandatory event timestamps; byte framing, bounded capacity/BUSY, disconnect and response buffers; no Lua parser in HAL.

## R210 | probe-hub | M | FW-HAL-CONTROL — Normalize physical/virtual control inputs

Requires R204

Resources offline

[FW-HAL-CONTROL](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-hal-control) · [Reuse, hosted demo and handoff](FIRMWARE.md). Button/encoder/axis/contact and gate/CV fixture adapters, event and value schema.

Acceptance · Relative and absolute reports, edges, release/disconnect, ordering and calibrated-value metadata preserved; no musical mapping in HAL.

## R211 | apc-emulator | M | FW-HAL-PIXEL — Unify pixel surfaces without musical feedback logic

Requires R204

Resources offline

[FW-HAL-PIXEL](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-hal-pixel) · [Reuse, hosted demo and handoff](FIRMWARE.md). Packed monochrome, RGB565 and RGB pixel views; simulated OLED, strip/matrix and LCD sink.

Acceptance · Golden frames and geometry/stride/format conversion; independent instances; APC lamp protocol stays MIDI rather than pixels.

## R212 | stack-boot | M | FW-T01 — Compile a small declarative board and performance description

Requires R204

Resources offline

[FW-T01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Versioned schemas, parser, fixture descriptors for generic RP2040/RP2350, errors and canonical output.

Acceptance · Valid minimal profiles round-trip; reject unknown resources, invalid sizes and unsupported schema; no linker or device necessary.

## R213 | dsp-vm | M | FW-T02 — Generate and package one actual native module

Requires R204

Helpful R208

Resources offline

[FW-T02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t02) · [Reuse, hosted demo and handoff](FIRMWARE.md). Reproducible C/C++ builds for M0+/M33, section/relocation/import metadata, manifest packer and test objects.

Acceptance · Code, rodata, data and BSS plus imports/lifecycle represented; target variants distinct; one package independent of memory profile; reject malformed/unsupported object.

## R214 | virtual-rig | M | FW-E02 — Prove the cooperative per-core scheduler

Requires R207 R206

Helpful R215 R218

Resources offline

[FW-E02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e02) · [Reuse, hosted demo and handoff](FIRMWARE.md). PB order, per-core RR cursor, inclusive-call budgets, synthetic elapsed-time source, overrun and missed-deadline traces.

Acceptance · All active PB jobs once per 32 frames; one bounded RR turn/core/block; returning PB overrun defers RR without cursor loss; true deadline miss distinct; no same-instance concurrent dispatch.

## R215 | object-store | M | FW-E02-ASYNC — Prove bounded request/completion and ownership

Requires R207

Helpful R206

Resources offline

[FW-E02-ASYNC](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e02-async) · [Reuse, hosted demo and handoff](FIRMWARE.md). Fixed-capacity queue, request token, ready-range publication and deterministic delayed worker.

Acceptance · ACCEPTED/BUSY/ERROR bounded; queue-full and cancellation/retirement tested; no waits or stale completion on reuse; result remains unavailable until published.

## R216 | stack-boot | M | FW-E03 — Prove BIOS boot-only interaction and handoff

Requires R205 R210 R211

Helpful R218 R255

Resources offline

[FW-E03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e03) · [Reuse, hosted demo and handoff](FIRMWARE.md). Minimal BIOS state machine with fake control/OLED/RGB/serial adapters and ownership transition.

Acceptance · Boot state/menu works before complex UI; handoff stops BIOS jobs and releases its working allocation; no automatic reacquire after boot.

## R217 | stack-boot | M | FW-E04 — Discover stable endpoints and stack identities

Requires R204 R209

Helpful R205 R218

Resources offline

[FW-E04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e04) · [Reuse, hosted demo and handoff](FIRMWARE.md). Capability registry and synthetic device/board tree with attach/detach events.

Acceptance · Duplicate VID/PID separated by path/generation; spacer holes not termination; reconnect lifecycle; bounded update/lookup.

## R218 | probe-hub | S | FW-E07 — Prove nonblocking diagnostics and console transport

Requires R204 R209

Helpful R214

Resources offline

[FW-E07](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e07) · [Reuse, hosted demo and handoff](FIRMWARE.md). Bounded trace ring, counters, sink adapter, command/result queue.

Acceptance · Full log queue returns bounded status; overrun/underrun/IRQ counters recorded; console detach no effect on PB; no blocking printing.

## R219 | audio-buffers | M | FW-HAL-AUDIO — Validate the 32-frame audio endpoint contract

Requires R207 R206

Resources offline

[FW-HAL-AUDIO](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-hal-audio) · [Reuse, hosted demo and handoff](FIRMWARE.md). PCM16 mono source/sink adapter, stereo channel pair, synthetic DMA/readiness model.

Acceptance · Bit-exact digital ramp/impulse over ring wrap; lead, underrun and independent channel ownership explicit; no device calls in PB.

## R220 | apc-emulator | S | FW-I03 — Build one reusable local-panel gesture module

Requires R210

Helpful R223 R224 R240 R211

Resources offline

[FW-I03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i03) · [Reuse, hosted demo and handoff](FIRMWARE.md). RR action/gesture interpreter with fake controls and dummy action sink.

Acceptance · Tap/hold/encoder/modifier traces correct, bounded work per turn, no hardware registers or full UI required.

## R221 | apc-emulator | M | FW-I04 — Project musical state to light surfaces

Requires R211 R209

Helpful R256 R257 R226 R240

Resources offline

[FW-I04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i04) · [Reuse, hosted demo and handoff](FIRMWARE.md). Reusable Key Lights, palette and LED feedback renderer.

Acceptance · Golden 8x8/strip and independent key geometry; APC-specific output remains MIDI via adapter; no action interpretation required.

## R222 | probe-hub | S | FW-I08 — Render bounded OLED/text status

Requires R211

Helpful R218 R240 R220 R216

Resources offline

[FW-I08](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i08) · [Reuse, hosted demo and handoff](FIRMWARE.md). Monochrome text/status renderer and font/packing fixture.

Acceptance · 128x64 golden frames, page/change coalescing, independent view; verify bounded update and main UI distinct from BIOS.

## R223 | patchbay | M | FW-L01 — Publish a live Patchbay binding revision

Requires R207 R206

Helpful R214 R217 R225 R226

Resources offline

[FW-L01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Callable graph/binding API and block-snapshot fixture, prevalidated alternatives.

Acceptance · One source fanout with independent views/no copy; edits coherent at next eligible block; incompatible/invalid order rejected; no synthetic releases on cable edit; mix/merge separate.

## R224 | dsp-vm | M | FW-L02 — Publish a bounded shared parameter bank

Requires R207

Helpful R208 R227

Resources offline

[FW-L02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l02) · [Reuse, hosted demo and handoff](FIRMWARE.md). Typed values/units, writer order and snapshot implementation.

Acceptance · Bounded set/get, coherent revision, range checks and remote-ready fixture; no mandatory DSP register lookup per sample.

## R225 | dsp-vm | M | FW-P01 — Transform MIDI windows without owning the Patchbay

Requires R207 R209

Helpful R223 R224

Resources offline

[FW-P01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Bounded merge/split/transpose/scale/harmony/CC and note-state entry.

Acceptance · Golden ordered events, maximum event/fanout bounds, Note On zero/release, explicit overflow; no timestamp requirement on HAL messages.

## R226 | patchbay | M | FW-P03 — Mix audio blocks as an ordinary processing module

Requires R207 R208

Helpful R223 R224 R219

Resources offline

[FW-P03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p03) · [Reuse, hosted demo and handoff](FIRMWARE.md). Multi-input/output mono PCM mixer, gain/pan/ramp/meter helpers.

Acceptance · Known tones, saturation, mute vs processing, wet/dry and maximum channel count; no graph editing in mixer.

## R227 | dsp-vm | M | FW-P04 — Process modulation using the same buffer ABI

Requires R207 R208

Helpful R224 R228 R225

Resources offline

[FW-P04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p04) · [Reuse, hosted demo and handoff](FIRMWARE.md). LFO/pulse/envelope/follower/curve/slew kernels.

Acceptance · Known phase and rate, deterministic control and audio-rate output, bounded parameters and reset; optional MIDI mapping tested with stub.

## R228 | sequencer | M | FW-P05 — Map musical transport onto the absolute block clock

Requires R206

Helpful R209 R237 R240

Resources offline

[FW-P05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Tempo/meter/beat state, Start/Stop/Continue/seek and external-clock conversion fixture.

Acceptance · Exact frame/tick reference, clock loss and jump semantics; independent audio timeline preserved; max input events declared.

## R229 | dsp-vm | M | FW-P08 — Build the independent reference synth

Requires R207 R208

Helpful R213 R252 R224

Resources offline

[FW-P08](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p08) · [Reuse, hosted demo and handoff](FIRMWARE.md). Reusable oscillator/envelope/filter kernels and standalone PB module with local voice state.

Acceptance · 32 samples/call, note/release, maximum voices/events and boundary vectors; no rack/storage/UI; report code/state and compile target fixture.

## R230 | dsp-vm | M | FW-P17 — Prove PCM conversion and resampling primitives

Requires R208 R207

Helpful R219

Resources offline

[FW-P17](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p17) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable PCM16/24 conversion, bounded ratio/interpolation library and PB entry.

Acceptance · Golden format, phase, pitch/rate and edge tests; max source frames per 32 output frames; no source file dependency.

## R231 | probe-hub | M | FW-P18 — Separate PB metering from bounded analysis work

Requires R207 R208

Helpful R218 R226 R211

Resources offline

[FW-P18](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p18) · [Reuse, hosted demo and handoff](FIRMWARE.md). PB test-source/meter and RR incremental analysis fixture.

Acceptance · Impulse/sweep/peak/RMS golden vectors; FFT/window analysis if selected runs in bounded chunks; no unbounded PB spectrum.

## R232 | sequencer | M | FW-P21 — Capture and replay a bounded SRAM tape loop

Requires R207 R206

Helpful R269 R226 R273 R228

Resources offline

[FW-P21](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p21) · [Reuse, hosted demo and handoff](FIRMWARE.md). PB capture/loop/overdub processor with memory-backed take interface.

Acceptance · Exact capture/play/overdub and undo boundary; wrap and underflow; no disk wait; disk-backed mode tested later with P24.

## R233 | dsp-vm | M | FW-P22 — Map MIDI to normalized CV/gate and back

Requires R210 R209 R207

Helpful R225 R228

Resources offline

[FW-P22](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p22) · [Reuse, hosted demo and handoff](FIRMWARE.md). Musical pitch/gate/clock mapping module, calibrated adapter fixture.

Acceptance · 1 V/octave logical mapping, gate/trigger/release and range fixtures; no claim of electrical calibration until separate hardware test.

## R234 | dsp-vm | M | FW-T02-LINK — Link immutable and mutable-binding native images offline

Requires R213

Helpful R207 R212

Resources offline

[FW-T02-LINK](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t02-link) · [Reuse, hosted demo and handoff](FIRMWARE.md). Offline linker/packer for explicit copy/zero/bind records, direct/context profiles, small cyclic imports and SRAM port table.

Acceptance · Relocations and Thumb addresses verified against ELF; same package at two placements; cyclic symbols link; initialization order checked separately; mutable port change needs no relink.

## R235 | probe-hub | M | FW-Q06 — Qualify one physical panel adapter without a musical UI

Requires R210 R211

Helpful R220 R259 R222 R216

Resources bench

[FW-Q06](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q06) · [Reuse, hosted demo and handoff](FIRMWARE.md). Follow final four scope in FIRMWARE.md. Physical button/encoder and selected OLED/RGB/LCD adapter test, normalized events and pixel captures.

Acceptance · Known input gestures and pixel frames match virtual fixture; record electrical/pin conflicts and refresh/IRQ cost; no claim for unfitted variants.

## R236 | stack-boot | M | FW-E02-LOAD — Load and initialize a prepared image

Requires R207 R234

Helpful R205 R214

Resources offline

[FW-E02-LOAD](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e02-load) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable loader executing explicit copy/zero/bind/init/connect/start plan; actual target byte fixture via emulation.

Acceptance · Two placements, writable state, BSS zero, shared imports and context lifecycle correct; wrong ABI/overlap rejected; no runtime linker or dependency solver.

## R237 | audio-buffers | M | FW-E06 — Replicate shared windows over a virtual TDM link

Requires R207 R206 R219

Helpful R217 R218

Resources offline

[FW-E06](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e06) · [Reuse, hosted demo and handoff](FIRMWARE.md). Typed remote-buffer codec, slot/channel/epoch mapping and virtual wire.

Acceptance · Correct local receive windows and future lead under injected skew/late data; no remote pointer or mandatory global barrier; timed MIDI/values/audio traces.

## R238 | object-store | M | FW-HAL-STORAGE — Validate an asynchronous storage and transfer HAL

Requires R215

Helpful R207

Resources offline

[FW-HAL-STORAGE](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-hal-storage) · [Reuse, hosted demo and handoff](FIRMWARE.md). Memory/file backend with injected stall, read/write/copy/stream completions, SRAM/PSRAM/flash model.

Acceptance · Exact bytes and ranges, READY separate from requested, bounded submit/step, errors, write drain and simulated removal; no storage wait in PB.

## R239 | apc-emulator | M | FW-I05 — Map normalized HID to musical controls

Requires R210 R224

Helpful R227 R260

Resources offline

[FW-I05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Mouse/touchpad/keyboard/gamepad to values/MIDI mapper.

Acceptance · Relative/absolute axes, scaling/dead zone/center/release, bounded updates; smoothing separate or bounded; no HID descriptor parsing in musical layer.

## R240 | virtual-rig | M | FW-L03 — Prove applied-state and action dispatch independent of UI

Requires R204 R215

Helpful R223 R224

Resources offline

[FW-L03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l03) · [Reuse, hosted demo and handoff](FIRMWARE.md). Action registry, request/result/revision interface, stub action providers.

Acceptance · Two clients get actual applied state; stale/duplicate request behavior explicit; reconnect does not replay; bounded dispatch or queued work.

## R241 | mmedia | M | FW-L07 — Prepare media using bounded/offline parsers

Requires R204 R230

Helpful R264 R262

Resources offline

[FW-L07](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l07) · [Reuse, hosted demo and handoff](FIRMWARE.md). SF2/loose DS metadata subset, WAV/PCM and MIDI file codecs, prepared asset/event outputs.

Acceptance · Golden and malformed files, explicit unsupported format reporting; incremental steps or offline-only parser; no PB parsing.

## R242 | sequencer | M | FW-P02 — Generate timed MIDI independently of a song

Requires R207 R206 R228

Helpful R225 R224

Resources offline

[FW-P02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p02) · [Reuse, hosted demo and handoff](FIRMWARE.md). Arp, autonomous generator and delayed repeats using bounded pending-event state.

Acceptance · Known held chord, tempo/clock input, idle autonomous output, releases and queue maximum; no need for sequencer editor.

## R243 | sequencer | M | FW-P06 — Play prepared score/automation windows only

Requires R207 R228

Helpful R262 R269 R248

Resources offline

[FW-P06](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p06) · [Reuse, hosted demo and handoff](FIRMWARE.md). Bounded PB sequencer player, cue/window and metronome fixture.

Acceptance · Golden looping/jump/scene/action traces, maximum events/block; no file parse or edit on PB; explicit invalid/empty window behavior.

## R244 | sequencer | M | FW-P07 — Capture retrospective MIDI history independently

Requires R207 R228

Helpful R262 R273

Resources offline

[FW-P07](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p07) · [Reuse, hosted demo and handoff](FIRMWARE.md). Circular history and opening-state/Keep 8 extraction fixture.

Acceptance · Wrap, variable bars, held state, capture/replay; bounded PB writes and extraction outside playback.

## R245 | dsp-vm | M | FW-P09 — Build the native FM voice as an independent provider

Requires R208 R229

Helpful R252 R227 R263

Resources offline

[FW-P09](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p09) · [Reuse, hosted demo and handoff](FIRMWARE.md). Two-operator and selected six-operator FM/PM kernel variants, SRAM table/state and test vectors.

Acceptance · Phase/envelope/reference output, max voices/algorithms, actual ARM instruction trace and object sizes; no rack dependency.

## R246 | dsp-vm | M | FW-P10 — Build bounded additive/formant synthesis

Requires R208 R229

Helpful R227 R263

Resources offline

[FW-P10](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p10) · [Reuse, hosted demo and handoff](FIRMWARE.md). Partial-count-limited generator, harmonic/formant profiles and test vectors.

Acceptance · Spectral and phase fixtures, bound maximum partials/voices and report memory/time estimate; no unbounded spectral work.

## R247 | dsp-vm | M | FW-P11 — Play prepared SRAM samples without storage

Requires R230 R207 R208

Helpful R269 R263 R241 R249

Resources offline

[FW-P11](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p11) · [Reuse, hosted demo and handoff](FIRMWARE.md). Sample/GM-zone player, bounded voice slots and prepared memory-bank fixture.

Acceptance · Root/pitch/layers/loops/releases and missing-ready range; no FS or prefetch dependency for preloaded mode; streaming remains separate.

## R248 | dsp-vm | M | FW-P12 — Build one bounded drum/kit processor

Requires R229 R230

Helpful R247 R263 R243

Resources offline

[FW-P12](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p12) · [Reuse, hosted demo and handoff](FIRMWARE.md). GM percussion mapping and sampled/synthetic hit provider.

Acceptance · Choke, trim, note mapping, repeatable seeds and max simultaneous hits; memory-backed kit, no storage/UI.

## R249 | dsp-vm | M | FW-P13 — Share voices and layers through an explicit provider interface

Requires R229 R207

Helpful R245 R247 R248 R226 R263

Resources offline

[FW-P13](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p13) · [Reuse, hosted demo and handoff](FIRMWARE.md). Optional instrument rack, voice allocation/steal and layering interface with dummy and one real provider.

Acceptance · Shared code/multiple state instances, release/tails, bounded voices and activation; standalone P08 still works without P13.

## R250 | dsp-vm | M | FW-P14 — Prove bounded delay and modulated delay family

Requires R207 R208 R230

Helpful R227 R224

Resources offline

[FW-P14](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p14) · [Reuse, hosted demo and handoff](FIRMWARE.md). Delay ring/taps, feedback/interpolation and chorus/flanger variants.

Acceptance · Impulse, feedback wrap/tails, delay-time changes and max history; baseline PB accesses internal SRAM only.

## R251 | dsp-vm | M | FW-P16 — Prove amplitude, nonlinear and dynamics processing

Requires R208 R227

Helpful R226 R224

Resources offline

[FW-P16](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p16) · [Reuse, hosted demo and handoff](FIRMWARE.md). Tremolo/ring/waveshaping/drive and representative dynamics kernel fixtures.

Acceptance · Known transfer curves, attack/release/limit bounds, saturation and silence; measure selected algorithms separately.

## R252 | dsp-vm | L | FW-T02-AUDIT — Audit bounded generated machine-code paths in an emulator

Requires R234

Helpful R208

Resources offline

[FW-T02-AUDIT](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t02-audit) · [Reuse, hosted demo and handoff](FIRMWARE.md). Target ARM instruction/memory trace, loop/call/workload bound checker, offline instruction cap, browser-compatible path and report schema.

Acceptance · Known bounded test accepted, unbounded loop/recursion/unknown target/flash PB reference rejected or unqualified; instruction counts reproducible; separate measured max from justified cycle bound; verify emulator target coverage.

## R253 | stack-boot | M | FW-T03 — Allocate memory and physical resources offline

Requires R212 R234

Helpful R217 R207

Resources offline

[FW-T03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t03) · [Reuse, hosted demo and handoff](FIRMWARE.md). Profile/resource allocator, dependency closure and per-node deployment-plan builder.

Acceptance · Detect memory overlap, GPIO/PIO/DMA and missing-provider conflicts; distinct memory profiles from same package; emit explicit placements; no device-side planner.

## R254 | stack-boot | M | FW-E05 — Prepare SWD deployment to three flashless workers without live hardware

Requires R236 R217 R205

Helpful R237 R255

Resources offline

[FW-E05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Controller/worker commissioning state machine, virtual SWD adapter, per-node load/start plan fixture.

Acceptance · Halt/reset, copy/zero/init/start three simulated workers; failed worker stays invalid; unaffected node isolation; SWD not runtime data plane.

## R255 | stack-boot | M | FW-E09 — Prove performance selection as an explicit lifecycle

Requires R236 R214

Helpful R205 R264 R263 R216

Resources offline

[FW-E09](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-e09) · [Reuse, hosted demo and handoff](FIRMWARE.md). Callable select/stop/load/init/ready/start manager, memory-backed installed plan catalog.

Acceptance · Switch two prepared plans without runtime linking; wrong/missing plan produces explicit result; stopped transition and epoch correct; code not overwritten live.

## R256 | apc-emulator | M | FW-I01 — Drive the APC surface through typed actions

Requires R209 R240

Helpful R223 R224 R243 R221 R217

Resources offline

[FW-I01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable APC key/panel interpreter and feedback projection, virtual device trace.

Acceptance · Separate key/panel cables, 40 pads/knobs/modifiers, bounded dispatch, applied feedback; no direct synth call; physical device optional.

## R257 | p85-wrap | M | FW-I02 — Port P85 Wrap to the same action/buffer contracts

Requires R209 R240

Helpful R225 R242 R243 R248 R221 R263

Resources offline

[FW-I02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i02) · [Reuse, hosted demo and handoff](FIRMWARE.md). Keyboard/pedal gesture and profile interpreter with existing command chart and fake action sink.

Acceptance · 25–88 key traces, playable middle, split and pedal commands, preset/arp/drum actions; scoped releases and preserved intended behavior.

## R258 | virtual-rig | M | FW-I06 — Expose one applied session to remote/local views

Requires R240 R209

Helpful R268 R263 R273 R274

Resources offline

[FW-I06](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i06) · [Reuse, hosted demo and handoff](FIRMWARE.md). Portable remote surface adapter and two virtual views.

Acceptance · Independent navigation, same applied state and ordered intents, reconnect no replay, bounded polling; transport can be stubbed.

## R259 | probe-hub | M | FW-I07 — Use the LCD HAT as a portable interaction surface

Requires R210 R211 R240

Helpful R220 R243 R262 R263

Resources offline

[FW-I07](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i07) · [Reuse, hosted demo and handoff](FIRMWARE.md). RGB565 controller/renderer and button/stick action fixture.

Acceptance · 240x240 golden frames, navigation/step gestures and action feedback; no SPI/GPIO in module; hardware adapter separate.

## R260 | lua-runtime | M | FW-I09 — Learn and replay bounded control mappings/macros

Requires R224 R240 R210

Helpful R273 R261 R227

Resources offline

[FW-I09](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i09) · [Reuse, hosted demo and handoff](FIRMWARE.md). Typed mapping/learn and ordered macro service with fixture actions.

Acceptance · Learn, range/takeover, recall and bounded step; macro action order and applied feedback explicit; no Lua needed for fixed mapping.

## R261 | lua-runtime | L | FW-I11 — Prove bounded Lua console slices and native bindings

Requires R209 R215 R240

Helpful R223 R224 R264 R218 R252

Resources offline

[FW-I11](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i11) · [Reuse, hosted demo and handoff](FIRMWARE.md). Optional interpreter library, RX/TX adapter, cooperative slice/GC/heap/binding policy and unload fixture.

Acceptance · Infinite loop/large allocation/slow native call handled by bounded step or rejected outside performance; BUSY and completion; interpreter unload leaves prepared music running; if no defensible bound report offline-only.

## R262 | sequencer | M | FW-L04 — Edit and prepare sequencer data without blocking playback

Requires R243 R215

Helpful R244 R264 R241 R269

Resources offline

[FW-L04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l04) · [Reuse, hosted demo and handoff](FIRMWARE.md). Score/scene/pattern and recording/edit/undo library, future-window producer.

Acceptance · Edit revision while player reads old valid window; sorted events and explicit cue semantics; bounded callable/continuation; record/export exact event data.

## R263 | mmedia | M | FW-L05 — Select prepared assets and instruments by stable identity

Requires R204 R241

Helpful R264 R269 R247 R255

Resources offline

[FW-L05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Catalog/program API with fixture sample bank and prepared module IDs.

Acceptance · Candidate vs active selection, missing asset, generation and readiness; bounded requests and no dependency on full instrument rack.

## R264 | object-store | M | FW-L06 — Prove portable VFS/object handles

Requires R238

Helpful R218

Resources offline

[FW-L06](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l06) · [Reuse, hosted demo and handoff](FIRMWARE.md). Callable open/read/write/range/replace wrappers using async storage backend.

Acceptance · Handle generation and lifetime, full queue, missing media, range and completion fixtures; no synchronous file operation in a PB caller.

## R265 | dsp-vm | M | FW-P15 — Prove one bounded reverb return

Requires R208 R250

Helpful R226 R223 R224

Resources offline

[FW-P15](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p15) · [Reuse, hosted demo and handoff](FIRMWARE.md). Reusable reverb kernel and prepared SRAM state/return interface.

Acceptance · Impulse/decay, retained tails, bounded work and memory; shared return independent of graph editor.

## R266 | dsp-vm | M | FW-P19 — Qualify optional VM/MSP execution, not a mandatory interpreter

Requires R252 R208

Helpful R225 R267

Resources offline

[FW-P19](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p19) · [Reuse, hosted demo and handoff](FIRMWARE.md). Restricted bytecode validator and bounded interpreter fixture with mixed event inputs.

Acceptance · Instruction/event/state caps, reject unbounded bytecode; parity vs native where feasible; admit PB only with justified bound, otherwise mark unsupported/offline.

## R267 | dsp-vm | M | FW-P20 — Compile a custom mixed-I/O native module

Requires R234 R252 R207

Helpful R236 R225 R227

Resources offline

[FW-P20](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p20) · [Reuse, hosted demo and handoff](FIRMWARE.md). Extension SDK example with MIDI, PCM, values and optional bounded request call.

Acceptance · Actual linked target bytes, two placements/contexts, mixed input/output golden trace and call-closure audit; browser compilation path or explicit backend gap.

## R268 | virtual-rig | M | FW-P23 — Coordinate a network session as a bounded service

Requires R240 R209

Helpful R217 R218 R273

Resources offline

[FW-P23](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p23) · [Reuse, hosted demo and handoff](FIRMWARE.md). Local fake-peer transport adapter and ordered action/reconnect RR state machine.

Acceptance · Delay/drop/duplicate/reconnect fixture, independent local audio, bounded step and queue; no network needed for local player.

## R269 | object-store | M | FW-P24 — Prove autonomous prefetch and drain as a bounded service

Requires R215 R238

Helpful R264 R214

Resources offline

[FW-P24](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-p24) · [Reuse, hosted demo and handoff](FIRMWARE.md). Stream state machine, watermarks and planned SRAM staging; generic memory source plus named-file adapter fixture.

Acceptance · Injected 0–40 ms and longer stalls, wrap, seek, bounded service steps, defined underflow, measured queue/lead requirements; no block wait; RR deferral model.

## R270 | virtual-rig | M | FW-T03-TIME — Validate temporal admission offline

Requires R253 R252 R214

Helpful R271 R275 R269

Resources offline

[FW-T03-TIME](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t03-time) · [Reuse, hosted demo and handoff](FIRMWARE.md). Per-core budget and service-interval validator, timing-profile schema, strict/unqualified report.

Acceptance · Accept synthetic bounded 32-frame profile; reject oversubscription, unbounded callees, invalid memory path, missing interference bound and insufficient service lead; no synthetic result claimed physical.

## R271 | probe-hub | M | FW-Q01 — Calibrate instruction-path cost in internal SRAM

Requires R252

Helpful R208 R218

Resources bench rp2350

[FW-Q01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q01) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Physical microbenchmark harness and target timing profile with opcode/path costs, clock and placement record.

Acceptance · Compare actual linked instruction counts and elapsed cycles for ALU/branch/load-store/helpers and worst bounded workload; record observed maxima/assumptions, no WCET proof from samples alone.

## R272 | mmedia | M | FW-I10 — Browse and audition prepared library assets

Requires R263 R240

Helpful R247 R241 R273 R222 R258

Resources offline

[FW-I10](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-i10) · [Reuse, hosted demo and handoff](FIRMWARE.md). mMedia UI/controller using catalog and action interface.

Acceptance · Search/page/candidate selection, missing asset, cancel and applied state; audition with compatible stub or P11; bounded target UI step.

## R273 | object-store | M | FW-L08 — Persist project state and take references transactionally

Requires R264 R240

Helpful R262 R263 R232 R269 R255

Resources offline

[FW-L08](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-l08) · [Reuse, hosted demo and handoff](FIRMWARE.md). Versioned serialization and asynchronous save/recall service.

Acceptance · Round-trip snapshots/asset refs, incomplete writes and prior committed take recovery, no blocking caller; restore prepared state separately.

## R274 | virtual-rig | L | FW-T04 — Demonstrate the browser Workbench with one editable prepared graph

Requires R270 R236 R212

Helpful R229 R209 R219

Resources offline

[FW-T04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-t04) · [Reuse, hosted demo and handoff](FIRMWARE.md). Self-contained UI using real portable runner and planner/tool interfaces; module/profile editor, trace and plan export.

Acceptance · Edit one route and per-core budget, reject invalid plan, export reproducible image/plan; run offline, compare native/WASM fixture; label emulator and timing evidence correctly.

## R275 | audio-buffers | M | FW-Q02 — Measure SRAM-bank, other-core, IRQ and DMA interference

Requires R271 R207

Helpful R214 R218

Resources bench rp2350

[FW-Q02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q02) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Controlled traffic generator, bank/priority/placement matrix and conservative allowance candidates.

Acceptance · Same PB workload under idle and declared worst traffic combinations; report residual jitter/misses and safe tested envelope; flash/PSRAM paths as separate comparison, not PB admission.

## R276 | usb-descriptors | M | FW-Q03 — Qualify USB device service deadlines on Core 0

Requires R209 R271

Helpful R219 R275 R218

Resources bench rp2350

[FW-Q03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q03) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Representative composite device (4 bidirectional MIDI, CDC, MSC; separately selected audio variant), IRQ/task service traces.

Acceptance · Enumerate and exchange bounded streams, detach/reattach, active MSC/CDC stress; if audio selected test isochronous lead separately; record actual CPU/service cost with digital PB sink.

## R277 | usb-descriptors | M | FW-Q04 — Qualify native/PIO USB host under competing traffic

Requires R209 R219 R271

Helpful R275 R276

Resources bench

[FW-Q04](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q04) · [Reuse, hosted demo and handoff](FIRMWARE.md). Follow final four scope in FIRMWARE.md. Host/hub service adapter and trace of selected MIDI/audio/bulk devices.

Acceptance · Actual fitted role/CC/VBUS verified; enumeration/reconnect, bulk stalls, MIDI ordering and optional duplex audio timing; document tested combinations only.

## R278 | audio-buffers | M | FW-Q05 — Qualify one physical audio endpoint and its deadlines

Requires R219 R271

Helpful R275 R237

Resources bench

[FW-Q05](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q05) · [Reuse, hosted demo and handoff](FIRMWARE.md). Follow final four scope in FIRMWARE.md. I2S/codec or selected physical digital PCM adapter, clock/slot/DMA trace.

Acceptance · Digital loopback/marker and channel alignment, exact block lead and measured service cost; TLV320AIC3101 only if fitted/assigned; no speaker/mic requirement.

## R279 | object-store | M | FW-Q07 — Measure real storage latency and required SRAM ready windows

Requires R269 R238

Helpful R275 R264

Resources pizero

[FW-Q07](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q07) · [Reuse, hosted demo and handoff](FIRMWARE.md). Follow final four scope in FIRMWARE.md. SD/USB storage trace, optional fitted PSRAM transfer trace, read/write/prefetch profile.

Acceptance · Report service latency distribution/max, simultaneous read/write and stalls, buffer lead and underrun outcomes; no PSRAM hardware claim if absent; compare synthetic stall fixture.

## R280 | audio-buffers | M | FW-Q08 — Qualify physical TDM buffer exchange across two nodes

Requires R237 R271

Helpful R275 R278

Resources bench rp2350

[FW-Q08](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q08) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Actual TDM lane/clock/IRQ/DMA driver trace and local window mapping profile.

Acceptance · Digital PCM/MIDI/value markers preserve intended frame and ordering; lead and mixed traffic measured; lost/late events diagnosed; no remote shared pointer.

Priority physical acceptance from Jill · Use Alpha RP2350 as controller and Charlie RP2040 as SRAM synth worker. Reuse R37/R42 transport and R281 loading evidence where applicable. After loading, release debugger control. Send timestamped MIDI notes, velocity, note-offs and Panic over one TDM slot and return rendered PCM over a different slot. No worker control, streaming or diagnostics via USB, SWD, UART or another bus during the run. Capture on Alpha. Compare against a deterministic local synth reference including retrigger, silence after release and sustained operation. Report duration, frame latency and variation, dropouts, CPU and SRAM use. Show worker map, vector table, handlers, code, constants, sample data and DMA sources in SRAM with no flash dependence. Distinguish probe-assisted load from Alpha-initiated load and report any missing proof. Marker loopback alone is partial. Publish a playable captured trace with mute.

Compare TDM synth loading and replacement against full SWD load. See [worker loading comparison](FIRMWARE.md#worker-loading-comparison-for-r281-and-r280).

## R281 | stack-boot | M | FW-Q09 — Qualify SWD boot of a flashless worker

Requires R254 R236 R205

Helpful R280 R275

Resources bench rp2350

[FW-Q09](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-q09) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Measured controller-to-worker halt/load/verify/start procedure and reusable driver fixture.

Acceptance · First prove one worker, then three if fitted/assigned; correct SRAM image, start/ready, failed worker isolation; actual wiring/boot and update route recorded.

Compare full SWD loading and an SRAM receiver with UART payload. Hand off the same receiver to R280. See [worker loading comparison](FIRMWARE.md#worker-loading-comparison-for-r281-and-r280).

## R282 | virtual-rig | M | FW-G01 — Validate one representative local performance slice, not the complete firmware

Requires R214 R236 R255 R274 R229 R223 R220 R269 R209 R219 R210 R211 R238

Helpful R224 R218

Resources offline

[FW-G01](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-g01) · [Reuse, hosted demo and handoff](FIRMWARE.md). Small prepared graph with fake MIDI input, reference synth, editable binding, panel feedback and staged asset, real portable runner.

Acceptance · End-to-end deterministic 32-frame output and block-boundary patch, one RR prefetch step and bounded callable; synthetic overrun defers RR; swap prepared plan; all five HAL contracts used; independently reusable packages unchanged.

## R283 | virtual-rig | M | FW-G02 — Validate the same contract across simulated independent nodes

Requires R282 R237 R254 R225 R226

Helpful R280 R281 R243

Resources offline

[FW-G02](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-g02) · [Reuse, hosted demo and handoff](FIRMWARE.md). Two/three-node prepared plans and virtual TDM/SWD transport with independent clocks/arenas.

Acceptance · Compare local and remote digital traces at declared lead; one affected worker reload; no cross-processor pointer, no global barrier; no full product/UI required.

## R284 | probe-hub | M | FW-G03 — Qualify one selected physical reference schedule with concurrent HAL work

Requires R282 R271 R275 R276

Helpful R277 R278 R279 R280 R281

Resources bench rp2350

[FW-G03](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#fw-g03) · [Reuse, hosted demo and handoff](FIRMWARE.md). RAM-only per FIRMWARE.md. Pinned linked image, actual timing report, digital output trace, core/IRQ/DMA profile and negative admission examples.

Acceptance · Measure worst declared voice/event load, PB and RR/IRQ/service interference, forced returning overrun and fault trace; strict admission only with justified upper bounds, otherwise unqualified; no claim of universal firmware timing.

## R285 | contract-architect | L | CD-D01-draft — Draft and research: Shared Memory & Circular Buffers

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D01/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R286 | planner-reviewer | M | CD-D01-planner-1 — Planner review 1: Shared Memory & Circular Buffers

Requires R285

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D01/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R287 | runtime-reviewer | M | CD-D01-runtime-1 — Runtime review 1: Shared Memory & Circular Buffers

Requires R285

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D01/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R288 | contract-architect | M | CD-D01-refine — Refine after both first reviews: Shared Memory & Circular Buffers

Requires R286 R287

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D01/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R289 | planner-reviewer | S | CD-D01-planner-2 — Planner review 2: Shared Memory & Circular Buffers

Requires R288

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D01/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R290 | runtime-reviewer | S | CD-D01-runtime-2 — Runtime review 2: Shared Memory & Circular Buffers

Requires R288

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D01/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R291 | contract-architect | M | CD-D01-final — Finalize and publish: Shared Memory & Circular Buffers

Requires R289 R290

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D01/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R292 | contract-architect | L | CD-D02-draft — Draft and research: MIDI Events & Communication Streams

Requires R291

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D02/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R293 | planner-reviewer | M | CD-D02-planner-1 — Planner review 1: MIDI Events & Communication Streams

Requires R292

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D02/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R294 | runtime-reviewer | M | CD-D02-runtime-1 — Runtime review 1: MIDI Events & Communication Streams

Requires R292

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D02/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R295 | contract-architect | M | CD-D02-refine — Refine after both first reviews: MIDI Events & Communication Streams

Requires R293 R294

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D02/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R296 | planner-reviewer | S | CD-D02-planner-2 — Planner review 2: MIDI Events & Communication Streams

Requires R295

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D02/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R297 | runtime-reviewer | S | CD-D02-runtime-2 — Runtime review 2: MIDI Events & Communication Streams

Requires R295

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D02/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R298 | contract-architect | M | CD-D02-final — Finalize and publish: MIDI Events & Communication Streams

Requires R296 R297

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D02/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R299 | contract-architect | L | CD-D03-draft — Draft and research: Processing ABI, Instances & Voices

Requires R298 R291

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D03/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R300 | planner-reviewer | M | CD-D03-planner-1 — Planner review 1: Processing ABI, Instances & Voices

Requires R299

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D03/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R301 | runtime-reviewer | M | CD-D03-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices

Requires R299

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D03/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R302 | contract-architect | M | CD-D03-refine — Refine after both first reviews: Processing ABI, Instances & Voices

Requires R300 R301

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D03/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R303 | planner-reviewer | S | CD-D03-planner-2 — Planner review 2: Processing ABI, Instances & Voices

Requires R302

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D03/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R304 | runtime-reviewer | S | CD-D03-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices

Requires R302

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D03/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R305 | contract-architect | M | CD-D03-final — Finalize and publish: Processing ABI, Instances & Voices

Requires R303 R304

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D03/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R306 | contract-architect | L | CD-D04-draft — Draft and research: Callable Libraries

Requires R305 R291

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D04/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R307 | planner-reviewer | M | CD-D04-planner-1 — Planner review 1: Callable Libraries

Requires R306

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D04/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R308 | runtime-reviewer | M | CD-D04-runtime-1 — Runtime review 1: Callable Libraries

Requires R306

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D04/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R309 | contract-architect | M | CD-D04-refine — Refine after both first reviews: Callable Libraries

Requires R307 R308

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D04/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R310 | planner-reviewer | S | CD-D04-planner-2 — Planner review 2: Callable Libraries

Requires R309

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D04/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R311 | runtime-reviewer | S | CD-D04-runtime-2 — Runtime review 2: Callable Libraries

Requires R309

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D04/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R312 | contract-architect | M | CD-D04-final — Finalize and publish: Callable Libraries

Requires R310 R311

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D04/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R313 | contract-architect | L | CD-D05-draft — Draft and research: HAL, DMA & Asynchronous Operations

Requires R312 R291

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D05/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R314 | planner-reviewer | M | CD-D05-planner-1 — Planner review 1: HAL, DMA & Asynchronous Operations

Requires R313

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D05/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R315 | runtime-reviewer | M | CD-D05-runtime-1 — Runtime review 1: HAL, DMA & Asynchronous Operations

Requires R313

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D05/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R316 | contract-architect | M | CD-D05-refine — Refine after both first reviews: HAL, DMA & Asynchronous Operations

Requires R314 R315

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D05/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R317 | planner-reviewer | S | CD-D05-planner-2 — Planner review 2: HAL, DMA & Asynchronous Operations

Requires R316

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D05/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R318 | runtime-reviewer | S | CD-D05-runtime-2 — Runtime review 2: HAL, DMA & Asynchronous Operations

Requires R316

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D05/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R319 | contract-architect | M | CD-D05-final — Finalize and publish: HAL, DMA & Asynchronous Operations

Requires R317 R318

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D05/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R320 | contract-architect | L | CD-D06-draft — Draft and research: Scheduler, Core Allocation & Timing

Requires R319 R305 R312

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D06/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R321 | planner-reviewer | M | CD-D06-planner-1 — Planner review 1: Scheduler, Core Allocation & Timing

Requires R320

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D06/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R322 | runtime-reviewer | M | CD-D06-runtime-1 — Runtime review 1: Scheduler, Core Allocation & Timing

Requires R320

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D06/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R323 | contract-architect | M | CD-D06-refine — Refine after both first reviews: Scheduler, Core Allocation & Timing

Requires R321 R322

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D06/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R324 | planner-reviewer | S | CD-D06-planner-2 — Planner review 2: Scheduler, Core Allocation & Timing

Requires R323

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D06/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R325 | runtime-reviewer | S | CD-D06-runtime-2 — Runtime review 2: Scheduler, Core Allocation & Timing

Requires R323

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D06/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R326 | contract-architect | M | CD-D06-final — Finalize and publish: Scheduler, Core Allocation & Timing

Requires R324 R325

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D06/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R327 | contract-architect | L | CD-D07-draft — Draft and research: Streaming & Storage

Requires R326 R319

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D07/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R328 | planner-reviewer | M | CD-D07-planner-1 — Planner review 1: Streaming & Storage

Requires R327

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D07/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R329 | runtime-reviewer | M | CD-D07-runtime-1 — Runtime review 1: Streaming & Storage

Requires R327

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D07/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R330 | contract-architect | M | CD-D07-refine — Refine after both first reviews: Streaming & Storage

Requires R328 R329

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D07/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R331 | planner-reviewer | S | CD-D07-planner-2 — Planner review 2: Streaming & Storage

Requires R330

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D07/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R332 | runtime-reviewer | S | CD-D07-runtime-2 — Runtime review 2: Streaming & Storage

Requires R330

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D07/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R333 | contract-architect | M | CD-D07-final — Finalize and publish: Streaming & Storage

Requires R331 R332

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D07/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R334 | contract-architect | L | CD-D08-draft — Draft and research: Interaction & Shared State

Requires R333 R298 R312 R326

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D08/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R335 | planner-reviewer | M | CD-D08-planner-1 — Planner review 1: Interaction & Shared State

Requires R334

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D08/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R336 | runtime-reviewer | M | CD-D08-runtime-1 — Runtime review 1: Interaction & Shared State

Requires R334

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D08/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R337 | contract-architect | M | CD-D08-refine — Refine after both first reviews: Interaction & Shared State

Requires R335 R336

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D08/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R338 | planner-reviewer | S | CD-D08-planner-2 — Planner review 2: Interaction & Shared State

Requires R337

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D08/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R339 | runtime-reviewer | S | CD-D08-runtime-2 — Runtime review 2: Interaction & Shared State

Requires R337

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D08/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R340 | contract-architect | M | CD-D08-final — Finalize and publish: Interaction & Shared State

Requires R338 R339

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D08/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R341 | contract-architect | L | CD-D09-draft — Draft and research: Preemptible Lua Runtime

Requires R340 R312 R319 R326

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D09/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R342 | planner-reviewer | M | CD-D09-planner-1 — Planner review 1: Preemptible Lua Runtime

Requires R341

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D09/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R343 | runtime-reviewer | M | CD-D09-runtime-1 — Runtime review 1: Preemptible Lua Runtime

Requires R341

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D09/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R344 | contract-architect | M | CD-D09-refine — Refine after both first reviews: Preemptible Lua Runtime

Requires R342 R343

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D09/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R345 | planner-reviewer | S | CD-D09-planner-2 — Planner review 2: Preemptible Lua Runtime

Requires R344

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D09/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R346 | runtime-reviewer | S | CD-D09-runtime-2 — Runtime review 2: Preemptible Lua Runtime

Requires R344

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D09/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R347 | contract-architect | M | CD-D09-final — Finalize and publish: Preemptible Lua Runtime

Requires R345 R346

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D09/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R348 | contract-architect | L | CD-D10-draft — Draft and research: Native Linking & Module Packaging

Requires R347 R305 R312 R326

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D10/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R349 | planner-reviewer | M | CD-D10-planner-1 — Planner review 1: Native Linking & Module Packaging

Requires R348

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D10/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R350 | runtime-reviewer | M | CD-D10-runtime-1 — Runtime review 1: Native Linking & Module Packaging

Requires R348

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D10/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R351 | contract-architect | M | CD-D10-refine — Refine after both first reviews: Native Linking & Module Packaging

Requires R349 R350

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D10/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R352 | planner-reviewer | S | CD-D10-planner-2 — Planner review 2: Native Linking & Module Packaging

Requires R351

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D10/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R353 | runtime-reviewer | S | CD-D10-runtime-2 — Runtime review 2: Native Linking & Module Packaging

Requires R351

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D10/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R354 | contract-architect | M | CD-D10-final — Finalize and publish: Native Linking & Module Packaging

Requires R352 R353

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D10/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R355 | contract-architect | L | CD-D11-draft — Draft and research: Browser Configuration & Validation

Requires R354 R326 R333 R340

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D11/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R356 | planner-reviewer | M | CD-D11-planner-1 — Planner review 1: Browser Configuration & Validation

Requires R355

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D11/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R357 | runtime-reviewer | M | CD-D11-runtime-1 — Runtime review 1: Browser Configuration & Validation

Requires R355

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D11/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R358 | contract-architect | M | CD-D11-refine — Refine after both first reviews: Browser Configuration & Validation

Requires R356 R357

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D11/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R359 | planner-reviewer | S | CD-D11-planner-2 — Planner review 2: Browser Configuration & Validation

Requires R358

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D11/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R360 | runtime-reviewer | S | CD-D11-runtime-2 — Runtime review 2: Browser Configuration & Validation

Requires R358

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D11/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R361 | contract-architect | M | CD-D11-final — Finalize and publish: Browser Configuration & Validation

Requires R359 R360

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D11/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R362 | contract-architect | L | CD-D12-draft — Draft and research: Distributed Processing & Deployment

Requires R361 R319 R326 R354

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation.

Deliver under labs/contract-design/contracts/D12/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R363 | planner-reviewer | M | CD-D12-planner-1 — Planner review 1: Distributed Processing & Deployment

Requires R362

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Propose deletions or a smaller equivalent contract first. Do not read the sibling review before submitting. Provide specific edits and use cases; no code implementation.

Deliver under labs/contract-design/contracts/D12/reviews/planner-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R364 | runtime-reviewer | M | CD-D12-runtime-1 — Runtime review 1: Distributed Processing & Deployment

Requires R362

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting.

Deliver under labs/contract-design/contracts/D12/reviews/runtime-1: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R365 | contract-architect | M | CD-D12-refine — Refine after both first reviews: Distributed Processing & Deployment

Requires R363 R364

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently. No implementation.

Deliver under labs/contract-design/contracts/D12/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R366 | planner-reviewer | S | CD-D12-planner-2 — Planner review 2: Distributed Processing & Deployment

Requires R365

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D12/reviews/planner-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R367 | runtime-reviewer | S | CD-D12-runtime-2 — Runtime review 2: Distributed Processing & Deployment

Requires R365

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting.

Deliver under labs/contract-design/contracts/D12/reviews/runtime-2: review.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R368 | contract-architect | M | CD-D12-final — Finalize and publish: Distributed Processing & Deployment

Requires R366 R367

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware.

Deliver under labs/contract-design/contracts/D12/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R369 | audio-buffers | M | CD-V01 — Direct shared windows without mandatory leases

Requires R368 R291 R326

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Compare ordinary pointer/index arithmetic with the R207 lease prototype using the original writable-history semantics. Show same-core ordered read/write, independent cursors, clear-on-recycle, planned cross-core/DMA publication. Reuse original v1/v2 fixtures, verify golden traces, compare copies/atomics, code size and linked helper cost. Use host/native/WASM and target builds. No bench access in this round.

Deliver under labs/contract-design/experiments/V01: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R370 | dsp-vm | M | CD-V02 — One native voice kernel, multiple contexts

Requires R368 R298 R305 R354

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Implement a representative monophonic kernel and run it with one, three and a larger admitted number of distinct voice states using one copy of code/tables; compare individual PB dispatch and a batched Voice Manager. Match expected release/steal and PCM, report actual code, per-voice state and instruction counts, include call overhead. Reuse R213/R229/R249; do not extrapolate cycle guarantees from counts.

Deliver under labs/contract-design/experiments/V02: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R371 | sequencer | M | CD-V03 — One MIDI window across the processing chain

Requires R368 R291 R298 R305 R369 R370

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Adapt a minimal sequencer, split/merge and voice adapter to the agreed format. Exercise full window, order, retrigger/releases, fanout, bounded capacity and overflow without arbitrary per-module message caps. Demonstrate no conversion between compatible providers; compare original traces. Publish small adapters and golden fixtures, not a complete player.

Deliver under labs/contract-design/experiments/V03: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R372 | object-store | M | CD-V04 — Whole-range asynchronous DMA streaming

Requires R368 R291 R312 R319 R333 R369

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Replace the R269 per-cell copying model with a bounded submit of a useful batch/range (e.g. 2 KiB) and separate HAL completion using an actual target DMA adapter build where supported. The PC/WASM backend must model independent progress, not fake 19 RR calls. Report CPU submissions, bytes per completion, buffer occupancy, service cadence, sustained read/drain and injected stalls. Reuse R215/R238/R269. Cross-build and audit the adapter; physical DMA timing belongs to V07 under assignment. No claim of physical SD/DMA timing from simulation.

Deliver under labs/contract-design/experiments/V04: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R373 | object-store | M | CD-V05 — SD SPI versus native SD 4-bit

Requires R368 R319 R333 R372

Resources bench

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

On separately authorized, positively identified compatible hardware, compare SPI clock settings and native 4-bit SD over PIO/DMA or suitable native controller. Confirm six signals, wiring, card speed and existing connector/pin constraints; use safe verified fixtures, read-only first. Measure sustained multi-sector bandwidth, CPU occupancy, latency tails and refill behavior; distinguish card pauses from bus transfer time. No wiring changes, writes or flash without explicit permission. If no compatible fixture, deliver offline review/build and hold physical acceptance. Coordinator may choose the actual supported reservation before registration.

Deliver under labs/contract-design/experiments/V05: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R374 | lua-runtime | M | CD-V06 — Suspend and resume Lua only

Requires R368 R312 R326 R340 R347

Resources bench rp2350

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Implement the smallest D09 prototype with private state/stack and asynchronous command boundary. Compare count-hook vs elapsed-time preemption, resume continuity across native calls/GC/long work and verify PB deadlines. Begin with offline replay, target build and fault injection; physical preemption, IRQ/context/stack measurements only on assigned equipment. No general RTOS, no preemption of other modules. Keep offline Lua fallback; hold strict claims if unsafe or unbounded.

Deliver under labs/contract-design/experiments/V06: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R375 | audio-buffers | M | CD-V07 — Two-core scheduling and SRAM/DMA placement

Requires R368 R291 R319 R326 R333 R361 R369 R372

Resources bench rp2350

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Use a small composition with real PB jobs and actual DMA range transfers. Compare same/different bank placement and priorities, measure PB, IRQ, total transfer completion and end-to-end service cadence under bounded traffic. Include returning overrun deferral and safe fault detection; use linked ELF maps and real clock/profile. Reuse R271/R275/R284 (never broken pilots). Verify sustained streaming on the assigned memory path, not unapproved media; report observed maxima and remaining WCET assumptions separately.

Deliver under labs/contract-design/experiments/V07: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R376 | virtual-rig | M | CD-V08 — Minimal composition using finalized contracts

Requires R368 R291 R298 R305 R312 R319 R326 R333 R340 R354 R361 R369 R370 R371 R372

Helpful R373 R374 R375

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Compose a small PC/WASM slice: shared windows, MIDI source, one voice kernel with multiple contexts, callable routing, RR interaction, asynchronous prefetch and prepared offline plan. Add a second virtual node with explicit lead and optional prepared deployment. Verify exact trace parity, simple manifests, no unnecessary copies, no dropped admitted PB jobs, clear faults and clean teardown. Optional V05/V06/V07 evidence can inform a later physical deployment; never gate the offline slice on missing hardware or Lua. No full firmware/release.

Deliver under labs/contract-design/experiments/V08: README.md, CHECKS.md and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R377 | contract-architect | L | API-D01-draft — Draft and research: Shared Memory & Circular Buffers

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client. Cover both Circuit profiles per PLAN.md.

Deliver under labs/contract-design/contracts/D01/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R378 | planner-reviewer | M | API-D01-planner-1 — Planner review 1: Shared Memory & Circular Buffers

Requires R377

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Test whether a developer can use it without guessing. Do not read the sibling review before submitting. Provide specific edits and use cases; no edits to provider code. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D01/reviews/planner-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R379 | runtime-reviewer | M | API-D01-runtime-1 — Runtime review 1: Shared Memory & Circular Buffers

Requires R377

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D01/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R380 | contract-architect | M | API-D01-refine — Refine after both first reviews: Shared Memory & Circular Buffers

Requires R378 R379

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently.  Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D01/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R381 | planner-reviewer | S | API-D01-planner-2 — Planner review 2: Shared Memory & Circular Buffers

Requires R380

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D01/reviews/planner-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R382 | runtime-reviewer | S | API-D01-runtime-2 — Runtime review 2: Shared Memory & Circular Buffers

Requires R380

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D01/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R383 | contract-architect | M | API-D01-final — Finalize and publish: Shared Memory & Circular Buffers

Requires R381 R382

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D01/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R469 | contract-architect | M | API-D01-listen — Playable publication for Shared Memory & Circular Buffers

Requires R383

Resources offline

D01 publication only. Create the playable edition of the approved D01 page under contracts/D01/listen, using the immutable D01-final input. Copy contract.hpp and examples.cpp byte-for-byte, preserve documentation, embedded sources, relative downloads, and all linked supporting documents. Add an audible rhythmic loop using the actual approved Track and Pcm C++ compiled to WASM. Show two readers with adjustable delay and an audible history change. Include Play, Stop, Mute, synchronized position, no autoplay, conservative gain. Embed WASM and JS in index.html for offline use. Provide downloadable listen.cpp and build instructions. Verify real nonzero PCM, mute, stop, interaction and mobile layout in Chromium. Stage on the existing /workspace/labs/apc-emulator/labs/apc-emulator/web/contracts/D01/ host at port 8103, keep return link. Record evidence in PLAYBACK.md. handoff outcome approved. No API changes, no new review cycle.

## R384 | contract-architect | L | API-D02-draft — Draft and research: MIDI Events & Communication Streams

Requires R383 R469

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client. Cover both Circuit profiles per PLAN.md.

Deliver under labs/contract-design/contracts/D02/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R385 | planner-reviewer | M | API-D02-planner-1 — Planner review 1: MIDI Events & Communication Streams

Requires R384

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Test whether a developer can use it without guessing. Do not read the sibling review before submitting. Provide specific edits and use cases; no edits to provider code. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D02/reviews/planner-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R386 | runtime-reviewer | M | API-D02-runtime-1 — Runtime review 1: MIDI Events & Communication Streams

Requires R384

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D02/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R387 | contract-architect | M | API-D02-refine — Refine after both first reviews: MIDI Events & Communication Streams

Requires R385 R386

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently.  Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D02/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R388 | planner-reviewer | S | API-D02-planner-2 — Planner review 2: MIDI Events & Communication Streams

Requires R387

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D02/reviews/planner-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R389 | runtime-reviewer | S | API-D02-runtime-2 — Runtime review 2: MIDI Events & Communication Streams

Requires R387

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D02/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R390 | contract-architect | M | API-D02-final — Finalize and publish: MIDI Events & Communication Streams

Requires R388 R389

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D02/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R391 | contract-architect | L | API-D03-draft — Draft and research: Processing ABI, Instances & Voices

Requires R390 R383

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client. Cover both Circuit profiles per PLAN.md.

Deliver under labs/contract-design/contracts/D03/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R392 | planner-reviewer | M | API-D03-planner-1 — Planner review 1: Processing ABI, Instances & Voices

Requires R391

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Test whether a developer can use it without guessing. Do not read the sibling review before submitting. Provide specific edits and use cases; no edits to provider code. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D03/reviews/planner-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R393 | runtime-reviewer | M | API-D03-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices

Requires R391

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D03/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R394 | contract-architect | M | API-D03-refine — Refine after both first reviews: Processing ABI, Instances & Voices

Requires R392 R393

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently.  Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D03/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R395 | planner-reviewer | S | API-D03-planner-2 — Planner review 2: Processing ABI, Instances & Voices

Requires R394

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D03/reviews/planner-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R396 | runtime-reviewer | S | API-D03-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices

Requires R394

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D03/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R397 | contract-architect | M | API-D03-final — Finalize and publish: Processing ABI, Instances & Voices

Requires R395 R396

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware. Apply PLAN.md Circuit compatibility to both profiles without changing approved semantics. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D03/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R398 | contract-architect | L | API-D04-draft — Draft and research: Callable Libraries

Requires R397 R383

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read the current architecture and all applicable existing experiments, source and traces. Identify every relevant use case across the 57 units, review prior assumptions and contradictions, and make a focused external research comparison using credible primary sources where accessible. Record the use-case coverage, citations, revision/license and limitations; miniMIDI decisions take precedence. Propose the simplest header, annotated examples, rationale and explicit exclusions. No production implementation. Apply PLAN.md Circuit compatibility to both profiles without changing approved semantics. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D04/v1: contract.hpp, README.md, analysis.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R399 | planner-reviewer | M | API-D04-planner-1 — Planner review 1: Callable Libraries

Requires R398

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the exact pinned draft and research. Challenge variant count, field count, configuration/dependency burden, uniformity across providers and offline admission. Test whether a developer can use it without guessing. Do not read the sibling review before submitting. Provide specific edits and use cases; no edits to provider code. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D04/reviews/planner-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R400 | runtime-reviewer | M | API-D04-runtime-1 — Runtime review 1: Callable Libraries

Requires R398

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Independently review the same pinned draft and research. Challenge calls, instructions, memory, copies, indirection, waiting, synchronization, IRQ/DMA and transitive workload. Prefer direct simple paths. Propose deletions and concrete cheaper alternatives with evidence or clearly labeled estimates. Do not read the sibling review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D04/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R401 | contract-architect | M | API-D04-refine — Refine after both first reviews: Callable Libraries

Requires R399 R400

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Read both pinned first reviews. Resolve every material issue, explicitly trade off planner simplicity vs runtime overhead, remove unnecessary elements, and publish revised header, examples and a response to each point. Do not re-open established architecture silently.  Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D04/v2: contract.hpp, README.md, responses.md, examples.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R402 | planner-reviewer | S | API-D04-planner-2 — Planner review 2: Callable Libraries

Requires R401

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the exact refined version independently, including prior response; check addressed planner issues, uniformity, actual use cases and no newly introduced variants. Give approve or block for material issues. Minor editorial advice is not a block. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D04/reviews/planner-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R403 | runtime-reviewer | S | API-D04-runtime-2 — Runtime review 2: Callable Libraries

Requires R401

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Review the same refined version independently; check addressed runtime issues, actual work per entry, placement, synchronization and bounded response assumptions. Give approve or block for material issues. Do not read the sibling second review before submitting. Follow USABILITY.md. Write and run an independent client.cpp using the header before inspecting examples. Report actual results or a concrete missing API.

Deliver under labs/contract-design/contracts/D04/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R404 | contract-architect | M | API-D04-final — Finalize and publish: Callable Libraries

Requires R402 R403

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and the matching rounds.json entry.

Consume both second reviews. Finalize only after both approve; resolve editorial comments without materially changing the reviewed API or semantics. If a substantial issue remains or final change needs another review, stop for Jill rather than silently freezing. Publish final C++ header, explanations, examples, decisions, compile checks and visual documentation. Pin all handoffs. No production firmware. Follow USABILITY.md. Provide a usable typed C++17 header and compile, link and run a musical consumer with success and failure checks. Keep reusable behavior out of the client.

Deliver under labs/contract-design/contracts/D04/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html and handoff.json. Follow the accepted predecessor pins and stage-specific gate. Do not start a later stage yourself. Physical work, if applicable, needs separate equipment authorization.

## R405 | contract-architect | L | API-D05-draft — Draft and research: HAL, DMA & Asynchronous Operations

Requires R488 R383

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D05/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R406 | planner-reviewer | M | API-D05-planner-1 — Planner review 1: HAL, DMA & Asynchronous Operations

Requires R405

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D05/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R407 | runtime-reviewer | M | API-D05-runtime-1 — Runtime review 1: HAL, DMA & Asynchronous Operations

Requires R405

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D05/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R408 | contract-architect | M | API-D05-refine — Refine after both first reviews: HAL, DMA & Asynchronous Operations

Requires R406 R407 R489

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D05/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R409 | planner-reviewer | S | API-D05-planner-2 — Planner review 2: HAL, DMA & Asynchronous Operations

Requires R408

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D05/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R410 | runtime-reviewer | S | API-D05-runtime-2 — Runtime review 2: HAL, DMA & Asynchronous Operations

Requires R408

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D05/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R411 | contract-architect | M | API-D05-final — Finalize and publish: HAL, DMA & Asynchronous Operations

Requires R409 R410 R490

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D05/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R412 | contract-architect | L | API-D06-draft — Draft and research: Scheduler, Core Allocation & Timing

Requires R411 R479 R488

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D06/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R413 | planner-reviewer | M | API-D06-planner-1 — Planner review 1: Scheduler, Core Allocation & Timing

Requires R412

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D06/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R414 | runtime-reviewer | M | API-D06-runtime-1 — Runtime review 1: Scheduler, Core Allocation & Timing

Requires R412

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D06/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R415 | contract-architect | M | API-D06-refine — Refine after both first reviews: Scheduler, Core Allocation & Timing

Requires R413 R414 R491

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D06/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R416 | planner-reviewer | S | API-D06-planner-2 — Planner review 2: Scheduler, Core Allocation & Timing

Requires R415

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D06/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R417 | runtime-reviewer | S | API-D06-runtime-2 — Runtime review 2: Scheduler, Core Allocation & Timing

Requires R415

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D06/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R418 | contract-architect | M | API-D06-final — Finalize and publish: Scheduler, Core Allocation & Timing

Requires R416 R417 R492

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D06/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R419 | contract-architect | L | API-D07-draft — Draft and research: Streaming & Storage

Requires R418 R411

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D07/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R420 | planner-reviewer | M | API-D07-planner-1 — Planner review 1: Streaming & Storage

Requires R419

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D07/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R421 | runtime-reviewer | M | API-D07-runtime-1 — Runtime review 1: Streaming & Storage

Requires R419

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D07/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R422 | contract-architect | M | API-D07-refine — Refine after both first reviews: Streaming & Storage

Requires R420 R421 R493

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D07/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R423 | planner-reviewer | S | API-D07-planner-2 — Planner review 2: Streaming & Storage

Requires R422

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D07/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R424 | runtime-reviewer | S | API-D07-runtime-2 — Runtime review 2: Streaming & Storage

Requires R422

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D07/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R425 | contract-architect | M | API-D07-final — Finalize and publish: Streaming & Storage

Requires R423 R424 R494

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D07/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R426 | contract-architect | L | API-D08-draft — Draft and research: Interaction & Shared State

Requires R425 R390 R488 R418

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D08/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R427 | planner-reviewer | M | API-D08-planner-1 — Planner review 1: Interaction & Shared State

Requires R426

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D08/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R428 | runtime-reviewer | M | API-D08-runtime-1 — Runtime review 1: Interaction & Shared State

Requires R426

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D08/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R429 | contract-architect | M | API-D08-refine — Refine after both first reviews: Interaction & Shared State

Requires R427 R428 R495

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D08/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R430 | planner-reviewer | S | API-D08-planner-2 — Planner review 2: Interaction & Shared State

Requires R429

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D08/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R431 | runtime-reviewer | S | API-D08-runtime-2 — Runtime review 2: Interaction & Shared State

Requires R429

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D08/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R432 | contract-architect | M | API-D08-final — Finalize and publish: Interaction & Shared State

Requires R430 R431 R496

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D08/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R433 | contract-architect | L | API-D09-draft — Draft and research: Preemptible Lua Runtime

Requires R432 R488 R411 R418

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D09/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R434 | planner-reviewer | M | API-D09-planner-1 — Planner review 1: Preemptible Lua Runtime

Requires R433

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D09/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R435 | runtime-reviewer | M | API-D09-runtime-1 — Runtime review 1: Preemptible Lua Runtime

Requires R433

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D09/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R436 | contract-architect | M | API-D09-refine — Refine after both first reviews: Preemptible Lua Runtime

Requires R434 R435 R497

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D09/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R437 | planner-reviewer | S | API-D09-planner-2 — Planner review 2: Preemptible Lua Runtime

Requires R436

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D09/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R438 | runtime-reviewer | S | API-D09-runtime-2 — Runtime review 2: Preemptible Lua Runtime

Requires R436

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D09/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R439 | contract-architect | M | API-D09-final — Finalize and publish: Preemptible Lua Runtime

Requires R437 R438 R498

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D09/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R440 | contract-architect | L | API-D10-draft — Draft and research: Native Linking & Module Packaging

Requires R439 R479 R488 R418

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D10/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R441 | planner-reviewer | M | API-D10-planner-1 — Planner review 1: Native Linking & Module Packaging

Requires R440

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D10/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R442 | runtime-reviewer | M | API-D10-runtime-1 — Runtime review 1: Native Linking & Module Packaging

Requires R440

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D10/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R443 | contract-architect | M | API-D10-refine — Refine after both first reviews: Native Linking & Module Packaging

Requires R441 R442 R499

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D10/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R444 | planner-reviewer | S | API-D10-planner-2 — Planner review 2: Native Linking & Module Packaging

Requires R443

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D10/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R445 | runtime-reviewer | S | API-D10-runtime-2 — Runtime review 2: Native Linking & Module Packaging

Requires R443

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D10/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R446 | contract-architect | M | API-D10-final — Finalize and publish: Native Linking & Module Packaging

Requires R444 R445 R500

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D10/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R447 | contract-architect | L | API-D11-draft — Draft and research: Browser Configuration & Validation

Requires R446 R418 R425 R432

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D11/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R448 | planner-reviewer | M | API-D11-planner-1 — Planner review 1: Browser Configuration & Validation

Requires R447

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D11/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R449 | runtime-reviewer | M | API-D11-runtime-1 — Runtime review 1: Browser Configuration & Validation

Requires R447

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D11/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R450 | contract-architect | M | API-D11-refine — Refine after both first reviews: Browser Configuration & Validation

Requires R448 R449 R501

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D11/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R451 | planner-reviewer | S | API-D11-planner-2 — Planner review 2: Browser Configuration & Validation

Requires R450

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D11/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R452 | runtime-reviewer | S | API-D11-runtime-2 — Runtime review 2: Browser Configuration & Validation

Requires R450

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D11/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R453 | contract-architect | M | API-D11-final — Finalize and publish: Browser Configuration & Validation

Requires R451 R452 R502

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D11/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R454 | contract-architect | L | API-D12-draft — Draft and research: Distributed Processing & Deployment

Requires R453 R411 R418 R446

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations.

Deliver under labs/contract-design/contracts/D12/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R455 | planner-reviewer | M | API-D12-planner-1 — Planner review 1: Distributed Processing & Deployment

Requires R454

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D12/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R456 | runtime-reviewer | M | API-D12-runtime-1 — Runtime review 1: Distributed Processing & Deployment

Requires R454

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D12/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R457 | contract-architect | M | API-D12-refine — Refine after both first reviews: Distributed Processing & Deployment

Requires R455 R456 R503

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D12/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R458 | planner-reviewer | S | API-D12-planner-2 — Planner review 2: Distributed Processing & Deployment

Requires R457

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D12/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R459 | runtime-reviewer | S | API-D12-runtime-2 — Runtime review 2: Distributed Processing & Deployment

Requires R457

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D12/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R460 | contract-architect | M | API-D12-final — Finalize and publish: Distributed Processing & Deployment

Requires R458 R459 R504

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D12/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R461 | audio-buffers | M | API-V01 — Direct shared windows without mandatory leases

Requires R460 R383 R418

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Compare ordinary pointer/index arithmetic with the R207 lease prototype using the original writable-history semantics. Show same-core ordered read/write, independent cursors, clear-on-recycle, planned cross-core/DMA publication. Reuse original v1/v2 fixtures, verify golden traces, compare copies/atomics, code size and linked helper cost. Use host/native/WASM and target builds. No bench access in this round.

Deliver under labs/contract-design/experiments/V01: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R462 | dsp-vm | M | API-V02 — One native voice kernel, multiple contexts

Requires R460 R390 R479 R446

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Implement a representative monophonic kernel and run it with one, three and a larger admitted number of distinct voice states using one copy of code/tables; compare individual PB dispatch and a batched Voice Manager. Match expected release/steal and PCM, report actual code, per-voice state and instruction counts, include call overhead. Reuse R213/R229/R249; do not extrapolate cycle guarantees from counts. Replay D03 inventory audit and check coverage independently.

Deliver under labs/contract-design/experiments/V02: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R463 | sequencer | M | API-V03 — One MIDI window across the processing chain

Requires R460 R383 R390 R479 R461 R462

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Adapt a minimal sequencer, split/merge and voice adapter to the agreed format. Exercise full window, order, retrigger/releases, fanout, bounded capacity and overflow without arbitrary per-module message caps. Demonstrate no conversion between compatible providers; compare original traces. Publish small adapters and golden fixtures, not a complete player.

Deliver under labs/contract-design/experiments/V03: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R464 | object-store | M | API-V04 — Whole-range asynchronous DMA streaming

Requires R460 R383 R488 R411 R425 R461

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Replace the R269 per-cell copying model with a bounded submit of a useful batch/range (e.g. 2 KiB) and separate HAL completion using an actual target DMA adapter build where supported. The PC/WASM backend must model independent progress, not fake 19 RR calls. Report CPU submissions, bytes per completion, buffer occupancy, service cadence, sustained read/drain and injected stalls. Reuse R215/R238/R269. Cross-build and audit the adapter; physical DMA timing belongs to V07 under assignment. No claim of physical SD/DMA timing from simulation.

Deliver under labs/contract-design/experiments/V04: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R465 | object-store | M | API-V05 — SD SPI versus native SD 4-bit

Requires R460 R411 R425 R464

Resources bench

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

On separately authorized, positively identified compatible hardware, compare SPI clock settings and native 4-bit SD over PIO/DMA or suitable native controller. Confirm six signals, wiring, card speed and existing connector/pin constraints; use safe verified fixtures, read-only first. Measure sustained multi-sector bandwidth, CPU occupancy, latency tails and refill behavior; distinguish card pauses from bus transfer time. No wiring changes, writes or flash without explicit permission. If no compatible fixture, deliver offline review/build and hold physical acceptance. Coordinator may choose the actual supported reservation before registration.

Deliver under labs/contract-design/experiments/V05: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R466 | lua-runtime | M | API-V06 — Suspend and resume Lua only

Requires R460 R488 R418 R432 R439

Resources bench rp2350

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Implement the smallest D09 prototype with private state/stack and asynchronous command boundary. Compare count-hook vs elapsed-time preemption, resume continuity across native calls/GC/long work and verify PB deadlines. Begin with offline replay, target build and fault injection; physical preemption, IRQ/context/stack measurements only on assigned equipment. No general RTOS, no preemption of other modules. Keep offline Lua fallback; hold strict claims if unsafe or unbounded.

Deliver under labs/contract-design/experiments/V06: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R467 | audio-buffers | M | API-V07 — Two-core scheduling and SRAM/DMA placement

Requires R460 R383 R411 R418 R425 R453 R461 R464

Resources bench rp2350

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Use a small composition with real PB jobs and actual DMA range transfers. Compare same/different bank placement and priorities, measure PB, IRQ, total transfer completion and end-to-end service cadence under bounded traffic. Include returning overrun deferral and safe fault detection; use linked ELF maps and real clock/profile. Reuse R271/R275/R284 (never broken pilots). Verify sustained streaming on the assigned memory path, not unapproved media; report observed maxima and remaining WCET assumptions separately.

Deliver under labs/contract-design/experiments/V07: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R468 | virtual-rig | M | API-V08 — Minimal composition using finalized contracts

Requires R460 R383 R390 R479 R488 R411 R418 R425 R432 R446 R453 R461 R462 R463 R464

Helpful R465 R466 R467

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Compose a small PC/WASM slice: shared windows, MIDI source, one voice kernel with multiple contexts, callable routing, RR interaction, asynchronous prefetch and prepared offline plan. Add a second virtual node with explicit lead and optional prepared deployment. Verify exact trace parity, simple manifests, no unnecessary copies, no dropped admitted PB jobs, clear faults and clean teardown. Optional V05/V06/V07 evidence can inform a later physical deployment; never gate the offline slice on missing hardware or Lua. No full firmware/release. Run the required Circuit replay in PLAN.md V08.

Deliver under labs/contract-design/experiments/V08: README.md, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R470 | contract-architect | L | API-D03-audit — Processing inventory and generality audit

Requires R383 R390 R397 R404

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Start with every processing unit and capability per PLAN.md D03 coverage audit. Record reusable patterns, concrete gaps, and separation boundaries for D03 and downstream D04. Run focused diagnostic probes. Preserve approved files.

Deliver under labs/contract-design/contracts/D03/audit: analysis.md, coverage.csv, probe.cpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R471 | contract-architect | L | API-D03R-draft — Draft and research: Processing ABI, Instances & Voices

Requires R390 R383 R470 R397

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations. Use audit. Separate reusable lifecycle and voice management from concrete processors. Preserve musical behavior in consumer libraries.

Deliver under labs/contract-design/contracts/D03R/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R472 | planner-reviewer | M | API-D03R-planner-1 — Planner review 1: Processing ABI, Instances & Voices

Requires R471

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D03R/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R473 | runtime-reviewer | M | API-D03R-runtime-1 — Runtime review 1: Processing ABI, Instances & Voices

Requires R471

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D03R/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R474 | consumer-engineer | L | API-D03R-consumer-1 — Independent consumer 1 for D03

Requires R471

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D03R/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R475 | contract-architect | M | API-D03R-refine — Refine after both first reviews: Processing ABI, Instances & Voices

Requires R472 R473 R474

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D03R/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R476 | planner-reviewer | S | API-D03R-planner-2 — Planner review 2: Processing ABI, Instances & Voices

Requires R475

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D03R/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R477 | runtime-reviewer | S | API-D03R-runtime-2 — Runtime review 2: Processing ABI, Instances & Voices

Requires R475

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D03R/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R478 | consumer-engineer | L | API-D03R-consumer-2 — Independent consumer 2 for D03

Requires R475

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D03R/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R479 | contract-architect | M | API-D03R-final — Finalize and publish: Processing ABI, Instances & Voices

Requires R476 R477 R478

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D03R/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp, coverage.csv and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R480 | contract-architect | L | API-D04R-draft — Draft and research: Callable Libraries

Requires R479 R383 R470 R404

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Research per WORKFLOW and PLAN. Design reusable C++17 operations only. Document five tests, inventory and costs. No demo implementations. Redesign synchronous and asynchronous conventions around arbitrary third-party operations with declarative planner evidence. Remove application dependencies. Reconcile revised D03.

Deliver under labs/contract-design/contracts/D04R/v1: contract.hpp, README.md, analysis.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R481 | planner-reviewer | M | API-D04R-planner-1 — Planner review 1: Callable Libraries

Requires R480

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D04R/reviews/planner-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R482 | runtime-reviewer | M | API-D04R-runtime-1 — Runtime review 1: Callable Libraries

Requires R480

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D04R/reviews/runtime-1: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R483 | consumer-engineer | L | API-D04R-consumer-1 — Independent consumer 1 for D04

Requires R480

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D04R/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R484 | contract-architect | M | API-D04R-refine — Refine after both first reviews: Callable Libraries

Requires R481 R482 R483

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Resolve both reviews and independent consumer findings. Apply five tests. Keep use-specific implementations separate. Reject specialized requests with reasons.

Deliver under labs/contract-design/contracts/D04R/v2: contract.hpp, README.md, responses.md, acceptance.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R485 | planner-reviewer | S | API-D04R-planner-2 — Planner review 2: Callable Libraries

Requires R484

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent planner review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D04R/reviews/planner-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R486 | runtime-reviewer | S | API-D04R-runtime-2 — Runtime review 2: Callable Libraries

Requires R484

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independent runtime review against all five tests per WORKFLOW. Run your own minimal conformance probe. Check generality and real costs. No example development.

Deliver under labs/contract-design/contracts/D04R/reviews/runtime-2: review.md, client.cpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R487 | consumer-engineer | L | API-D04R-consumer-2 — Independent consumer 2 for D04

Requires R484

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D04R/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R488 | contract-architect | M | API-D04R-final — Finalize and publish: Callable Libraries

Requires R485 R486 R487

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

After three approvals assemble exact reviewed header and Consumer Engineer examples, libraries and playback sources. Publish per TEMPLATE. Include five-test decisions and coverage.

Deliver under labs/contract-design/contracts/D04R/final: contract.hpp, README.md, examples.cpp, DECISIONS.md, CHECKS.md, index.html, acceptance.md, support.hpp and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R489 | consumer-engineer | L | API-D05-consumer-1 — Independent consumer 1 for D05

Requires R405

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D05/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R490 | consumer-engineer | L | API-D05-consumer-2 — Independent consumer 2 for D05

Requires R408

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D05/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R491 | consumer-engineer | L | API-D06-consumer-1 — Independent consumer 1 for D06

Requires R412

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D06/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R492 | consumer-engineer | L | API-D06-consumer-2 — Independent consumer 2 for D06

Requires R415

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D06/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R493 | consumer-engineer | L | API-D07-consumer-1 — Independent consumer 1 for D07

Requires R419

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D07/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R494 | consumer-engineer | L | API-D07-consumer-2 — Independent consumer 2 for D07

Requires R422

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D07/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R495 | consumer-engineer | L | API-D08-consumer-1 — Independent consumer 1 for D08

Requires R426

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D08/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R496 | consumer-engineer | L | API-D08-consumer-2 — Independent consumer 2 for D08

Requires R429

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D08/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R497 | consumer-engineer | L | API-D09-consumer-1 — Independent consumer 1 for D09

Requires R433

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D09/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R498 | consumer-engineer | L | API-D09-consumer-2 — Independent consumer 2 for D09

Requires R436

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D09/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R499 | consumer-engineer | L | API-D10-consumer-1 — Independent consumer 1 for D10

Requires R440

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D10/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R500 | consumer-engineer | L | API-D10-consumer-2 — Independent consumer 2 for D10

Requires R443

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D10/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R501 | consumer-engineer | L | API-D11-consumer-1 — Independent consumer 1 for D11

Requires R447

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D11/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R502 | consumer-engineer | L | API-D11-consumer-2 — Independent consumer 2 for D11

Requires R450

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D11/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R503 | consumer-engineer | L | API-D12-consumer-1 — Independent consumer 1 for D12

Requires R454

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D12/consumers/1: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R504 | consumer-engineer | L | API-D12-consumer-2 — Independent consumer 2 for D12

Requires R457

Resources offline

Read the [campaign](../../contract-design/README.md), [workflow](../../contract-design/WORKFLOW.md), [plan](../../contract-design/PLAN.md) and matching rounds.json entry.

Independently exercise the pinned public interface per USABILITY. Own separate libraries, examples and demo sources. Include an unprompted use and negative case. Request only generalized missing capabilities with distinct beneficiaries. No contract edits. Pass two provides publication-ready example and playback assets.

Deliver under labs/contract-design/contracts/D12/consumers/2: review.md, examples.cpp, support.hpp, CHECKS.md and handoff.json. Follow evidence gates. Separate authorization required for hardware.

## R505 | cpp-architect | L | CPP-L01 — Integrated named headers, provenance and CMake package

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Import twelve approved headers from primary accepted final pins. Record exact provenance. Named includes, umbrella, CMake install/export and archive, runnable starter. Test isolation and no semantic drift. Own library, tests, CMake and README.

## R506 | cpp-editor | L | CPP-L02 — Editorial style guide, terminology policy and review checklist

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Create STYLE.md, editorial checklist and terminology rules per plan with attributed sources and worked technical edits. Define shared glossary schema in documentation/glossary/README.md including context, aliases, preview, references, related APIs and examples.

## R507 | cpp-docs | L | CPP-L03 — API extraction, documentation model and coverage tooling

Requires R505

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Build reusable API extraction and coverage tooling for all headers with Doxygen XML and independent Clang AST inventory. Expose a common machine-readable model for L07, qualified stable IDs, dependencies, template and member coverage. Document missing prose as inventory until pilot enforcement.

## R508 | cpp-consumer | L | CPP-L04 — Independent migration of existing compiled examples

Requires R505

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Migrate approved consumer examples to named includes, preserve attribution and test native and WASM. Provide reusable build harness and downloadable source inputs for the pilot. Keep application support separate.

## R509 | cpp-reviewer | L | CPP-L05 — Initial bibliography, credits registry and license inventory

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Create REFERENCES.md, CREDITS.md and structured registry covering plan bibliography, prior work, internal and external references, URLs, reuse, dates and licensing. Provide generator and checks for site reuse.

## R510 | cpp-editor | L | CPP-L06 — Shared glossary, context resolution and preview data

Requires R505 R506

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Populate the glossary per L02 from existing glossaries and library. Cover pilot terms, ambiguous contexts, simple definitions and cross-links. Test glossary integrity.

## R511 | cpp-docs | L | CPP-L07 — Documentation website, navigation, search and interactive previews

Requires R507 R510 R509

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Build reusable responsive static site generator with search, accessible glossary previews, credit registry, navigation, stable links and source downloads. Use /minimidi/cpp/ with relative assets. Mark incomplete sections honestly. Reserve windows demo at ./demo/ and document integration path.

## R512 | cpp-reviewer | L | CPP-L08 — Integrated library regression checks against approved evidence

Requires R505 R508

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Reproduce V01–04 and V08 against integrated headers in scratch using accepted sources and names. Report exact parity, limitations and commands. No hardware.

## R513 | cpp-docs | L | CPP-L09 — Complete Windows API documentation and class pages

Requires R511

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Complete windows.hpp API documentation, rich comments, class pages, small checked snippets, tutorial, dependency diagrams, constraints and examples. Enforce complete pilot coverage. Link L10 demo at ./demo/.

## R514 | cpp-consumer | L | CPP-L10 — Interactive history, lookahead and delay examples

Requires R508

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Create a standalone polished interactive Windows pilot in examples/windows-demo with build script taking output directory for static demo/. Actual compiled C++ WASM history, lookahead and audible delay, live controls, reset, invalid configurations, memory, downloads, mobile, mute, keyboard and Labs return.

## R515 | cpp-editor | L | CPP-L11 — Mandatory editorial pass over the complete pilot

Requires R513 R514 R512

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Edit every pilot text including public comments, demos, credits and glossary per STYLE. Preserve semantics and executable tokens. Record exact changes, questions and technical verification checklist. Rebuild generated documentation from edited sources.

## R516 | cpp-reviewer | L | CPP-L12 — Technical validation, accessibility and independent usability review

Requires R515

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Independently verify semantic fidelity, five tests, coverage, source and credits, downloadable starter, responsive accessibility, glossary previews and audible browser behavior against exact edited inputs. Record blockers.

## R518 | cpp-docs | L | CPP-P01 — Declaration ownership

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Repair the generator first. Scope returns and parameters to the owning declaration, including nested types and overloads. Deleted operations have no result. Audit the entire rendered inventory. Add failing-before regression fixtures and rendered assertions for Track and unrelated declarations. Regenerate the site. Own extraction, renderer and tests. Teach future maintainers the failure in documentation/API.md.

## R519 | cpp-author | L | CPP-P02 — Independent narrative

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Independent human guide author. Write original publication-ready narrative for the whole pilot, especially Track, Pcm, Ticket, setup, tutorial, class introductions and advanced transfers. No generator prose as a substitute. Start with a musician and a concrete task. Use checked snippets. Own documentation/guides/ only. Supply reusable author training with before/after examples, a page map, integration instructions and evidence.

## R520 | cpp-consumer | L | CPP-P03 — Musical instructions

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Rewrite every consumer-facing instruction and status in the interactive demo and example guides. Explain what to listen for, how to manipulate blocks, and how the melody differs from the inspector. Preserve behavior. Update consumer tests and record a reusable demo-writing checklist. Own examples/ only. Build to temporary directory.

## R521 | cpp-editor | L | CPP-P04 — Glossary and editorial training

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Rework the entire glossary and preview language for first-time readers. Audit existing editorial failures, replace the sentence-only checklist with a worked guide to developmental editing, structure, terms in context and cold reading. Own STYLE.md and documentation/glossary/ only. Preserve citations and semantics and test glossary.

## R522 | cpp-docs | L | CPP-P05 — Rendered guide integration

Requires R518 R519 R520 R521

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Assemble full rewrite with the independent guide as the default class experience and generated reference clearly separate. Rework remaining published content including navigation, API explanations, home, downloads, credits introductions and inline comments. No hidden or combined method returns. Preserve credits, precise restrictions and actual compiled behavior. Regenerate downloads and demo. Test visible pages, technical parity and browser behavior.

## R523 | cpp-editor | L | CPP-P06 — Developmental editing

Requires R522

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Independent developmental and line edit on the complete rendered candidate. Apply revised STYLE to all prose including the new author work, audit terms and reading order, record before/after examples and semantic checks. Regenerate and test the complete site, no executable changes.

## R524 | cpp-reader | L | CPP-P07 — Unassisted reader

Requires R523

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Fresh reader test using only rendered material. Coordinator captures unassisted answers and evidence.

## R525 | cpp-auditor | L | CPP-P08 — Independent release audit

Requires R523 R524

Resources offline

Read [recovery](../../minimidi-cpp/RECOVERY.md). Fresh independent technical and comprehension audit. Grade unassisted reader answers against source and compile reader snippets. Require usable instructions with evidence for every essential task. Check page-by-page clarity, per-member returns, downloads, glossary, attribution, accessibility, prior regressions, semantic equivalence and exact revision. Record reusable reviewer training and tests. Report any material gap as a hold. No rewriting the candidate.

## R517 | coordinator | L | CPP-L13 — Local pilot publication and acceptance checkpoint

Requires R525

Resources offline

Read [plan](../../minimidi-cpp/PLAN.md) and [workflow](../../minimidi-cpp/WORKFLOW.md). Verify owner signoff, publish accepted pilot locally and link from Labs. Record results and stop for Jill.

## R526 | cpp-reader | L | CPP-A01 — Cold reading baseline

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Identify unsupported inferences in published instructions from rendered text only.

## R527 | cpp-editor | L | CPP-A02 — Instruction audit and reusable editorial training

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Audit all authored pilot surfaces, code comments, UI messages, demo, glossary, captions, setup, downloads and reference including direct links. Own STYLE.md and evidence/A02.md only. Record representative quotes, locations, consequences, dispositions and page coverage. Teach this skill with worked counterexamples. Do not change site yet.

## R528 | cpp-docs | L | CPP-A03 — Visual judgment and teaching aids

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Inspect current pilot at phone and desktop sizes. Choose where a diagram, small interactive example, existing demonstration or just words best resolve a specific confusion. Provide a visual decision log with rejected alternatives and reusable lessons. Implement justified improvements, integrating only via documentation/windows.py, documentation/visuals/ and web/site.css or web/site.js. No duplicate playground. If an interaction models the API, use actual C++ or verified traces. Test in private build. Leave generated index to A04.

## R529 | cpp-author | L | CPP-A04 — Rewrite instructions and assemble

Requires R526 R527 R528

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Apply cold-reader and editor findings across all pilot prose including reference, glossary, demos, help and downloads. Explain the null pointer and assertion in context, owner/worker, reuse, cancellation, and inspector state. Address every material issue with a source-backed disposition. Integrate visual work. Preserve API, regenerate assets, test the entire candidate.

## R530 | cpp-editor | L | CPP-A05 — Read the assembled pages and edit

Requires R529

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Perform the independent editorial pass. Read actual rendered pages at direct links and in context. Verify dispositions, visual relevance and behavior. Edit any remaining gaps, regenerate all affected assets and replay tests. Provide precise before/after evidence and hand off unchanged executable semantics.

## R531 | cpp-reader | L | CPP-A06 — Fresh reader comparison

Requires R530

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Use new independent sessions for unassisted tasks and for critique of instructions. No answers or earlier context.

## R534 | cpp-author | L | CPP-A09 — Correct Ticket and Track guidance

Requires R531

Resources offline

Resolve both blockers in evidence/A07.md. Explain idle, pending and accepted failure at the direct Ticket link. Clarify shared slots and future declarations on the class page and search links. Preserve signatures and behavior. Regenerate and replay including tests/a07.py. Document diagnostic reasoning for future authors.

## R535 | cpp-reader | L | CPP-A10 — Read corrected pages independently

Requires R534

Resources offline

Two new unassisted readings of the corrected rendered text, including the direct Ticket passage and class headings.

## R532 | cpp-auditor | L | CPP-A07 — Independent review of clarity and behavior

Requires R535

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Compare both reader reports against actual rendered pages and the source. Compile reader examples, check direct-link warnings, visual accuracy and usefulness, accessible controls, phone layout, executable and download parity and regression suites. Hold on any material defect. Record reusable review advice.

## R533 | coordinator | L | CPP-A08 — Local review checkpoint

Requires R532

Resources offline

Read [instruction and visual review](../../minimidi-cpp/WORKFLOW.md). Verify local site, record open issues, stop watcher and pause for Jill.

## R536 | cpp-author | L | CPP-B01 — Purpose before examples

Resources offline

Draft review/introduction.md for windows.hpp from source and consumers. Explain purpose, boundaries, main constructs, relationships, invariants, user choices and why use it. Plain connected prose, no tutorial or code needed to understand it. Distinguish storage track vs music track, timeline vs memory. Propose reading order.

## R537 | cpp-architect | L | CPP-B02 — Audit implicit decisions

Resources offline

Create review/choices.md. Inventory assumptions with source locations, evidence from experiments and consumers, alternatives and cost. Distinguish established requirements from policy. Include arithmetic, storage constraints, clearing, transfer ownership. Map dependencies for two design discussions.

## R538 | cpp-consumer | L | CPP-B03 — Arithmetic profiles and v1

Resources offline

Use /reference/miniMIDI read-only. Trace actual v1 arithmetic defines with pins and credit. In review/arithmetic/ only run reproducible isolated C++ probes for whole-build signed 16-bit fixed point vs float32, explicit accumulation and saturation choices. Compare code complexity, storage, numerical outcomes, generated sizes and available offline targets. Flag ABI/config mismatches and limits on timing claims. No production edits. Include README.md.

## R539 | cpp-auditor | L | CPP-B04 — Movement and coherent releases

Resources offline

In review/migration.md independently challenge API and costs. Trace callers, test absolute advance vs delta advance and seek semantics including overflow, reverse, overlap and pending transfers. Propose breaking-change register, migration checks and immutable consistent full header, example, doc and package snapshots with rollback, keeping historical contracts intact. No release yet. Place optional probes in review/migration/.

## R540 | cpp-editor | L | CPP-B05 — Independent editorial review

Requires R536 R537 R538 R539

Resources offline

Edit review/introduction.md for comprehension before examples. Cross-check all review findings, highlight contradictions and distinguish open choices. Write review/discussion.md with short evidence-linked options in ordinary language and two staged decision conversations. Preserve semantics.

Required revisions to B01 before approval. Open with the general purpose of fixed-memory timeline storage for audio and events, then name and relate the constructs and boundaries. Remove the pluck and echo narrative from the introduction. Put examples after the overview. Correct the misleading remaining-slots sentence. History equals Slots minus one current slot minus Future. Verify eight slots with two ahead leaves five behind. Supersede B01 reading order in B05 and check against the actual header.

## R541 | coordinator | L | CPP-B06 — Grill with Docs decision checkpoint

Requires R540

Resources offline

Verify the preparation and pause for Jill. Discuss responsibilities and numeric policy first, then dependent movement, storage and migration decisions. Record confirmed terms and decisions as they settle. No API or publication changes during preparation.

## R542 | cfg-designer | L | CFG-C01 — Hardware Designer and user journey

Resources offline

Read [Configurator](../../../configurator/README.md). Own the future Hardware Designer. Prepare a concise musician-first journey and first usable milestone in evidence/C01.md. Include entry and skip paths, saved profiles, changing setups from SD without a browser, locking existing wiring and reconnecting. Identify the minimum questions before implementation. No UI or schema yet.

## R543 | cfg-platform | L | CFG-C02 — Hardware feasibility and independent checks

Resources offline

Read [Configurator](../../../configurator/README.md). In evidence/C02.md trace real profile sources and existing tests for Pico, RP2350, multi-processor TDM and a virtual target. Challenge proposed hardware and firmware boundaries, including SD bootstrap pins, clocks and deferred PIO/DMA choices. Supply checkable conflict, save/reload and virtual cases with citations.

## R544 | cfg-storage | L | CFG-C03 — SD setup library and recovery

Resources offline

Read [Configurator](../../../configurator/README.md). In evidence/C03.md trace existing storage, bootstrap and linking evidence. Compare flash-only, hundreds of SD setups, self-contained versus referenced combinations, RAM load, restart, optional flash replacement across processors. Include compatibility, verification, missing media, loss of power, recovery and preserving songs. Explain what is demonstrated vs proposed. No hardware or writing images.

## R545 | cfg-review | L | CFG-C04 — Independent workflow review

Requires R542 R543 R544

Resources offline

Read [Configurator](../../../configurator/README.md). In evidence/C04.md independently challenge C01–03 against sources and walk through a device changing roles from SD and back. Check the first milestone, failure cases and unresolved assumptions. Give a short staged voice agenda, starting with one user decision. No policy decisions for Jill.

## R546 | coordinator | L | CFG-C05 — Voice discussion checkpoint

Requires R545

Resources offline

Read [Configurator](../../../configurator/README.md). Verify the preparation and stop the watcher. Grill with Docs, one spoken question at a time. Stop for Jill before any implementation.

## R547 | cfg-platform | L | CFG-H01 — Profile and design examples

Requires R546

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Define versioned YAML profiles and design with a minimal Pico and OLED pair, constraints, validation and shared reader. Keep incomplete drafts distinct from malformed input.

## R548 | cfg-designer | L | CFG-H02 — First usable editor

Requires R547

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Build the mobile and desktop application. Select target, add OLED, edit YAML with preview, edit blocks and preserve invalid drafts. Own the application shell.

## R549 | cfg-storage | L | CFG-H03 — Catalogue and portable files

Requires R547

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Build the standard ZIP and import/export adapter. Cover Pico, Pico 2, OLED, SD and DAC with sources. Preserve edits and report profile version changes.

## R550 | cfg-review | L | CFG-H04 — Independent fixtures

Requires R547

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Prepare independent external YAML, malformed, missing profile, older revision and fresh session cases. Keep expected outcomes independent of the UI.

## R551 | coordinator | L | CFG-H05 — Catalogue demo checkpoint

Requires R548 R549 R550

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Integrate and replay both directions in the local Labs mount, including independent fixtures, links, downloads and mobile reopening. Record gaps before connections.

## R552 | cfg-platform | L | CFG-H06 — Connection feasibility

Requires R551

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Validate grouped signals, visible I²C addresses, shared buses, native and supported PIO alternatives and TDM clock ownership. Separate fixed and deferred costs.

## R553 | cfg-designer | L | CFG-H07 — Bus and wiring editor

Requires R551

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Build expandable buses, endpoint roles, manual wiring, locks and suggestions that need acceptance. Use agreed fixtures until the checker is integrated.

## R554 | cfg-review | L | CFG-H08 — Independent wiring replay

Requires R552 R553

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Exercise the integrated second demo on desktop and phone. Check GP6 conflict, rejection and acceptance, saved drafts, a virtual target and two-board TDM.

## R555 | cfg-storage | L | CFG-H09 — Reusable assemblies

Requires R554

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Persist nested groups, exposed ports, internal wiring, locks and progress. Validate hidden conflicts with the shared checker and detect cycles.

## R556 | cfg-designer | L | CFG-H10 — Assembly checklist

Requires R554

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Build group and port controls, trace and filter wires, track progress independently of locks and show pending firmware decisions.

## R557 | cfg-review | L | CFG-H11 — Independent end-to-end replay

Requires R555 R556

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Run the third demo from a clean session using files produced outside the UI. Verify hidden conflicts, saved progress, handoff and earlier demos. Report remaining risks.

## R558 | coordinator | L | CFG-H12 — Offline milestone review

Requires R557

Resources offline

Read [Hardware Designer plan](../../../configurator/PLAN.md). Verify the integrated local Labs result and reproducible evidence, report limitations and pause for Jill. No physical deployment.

## R559 | cfg-platform | L | CFG-H13 — Bus validation and routing

Requires R558

Resources offline

Own web/model/ and new model tests. Implement model contract, native Pico I2C alternatives including grouped proposals on both controllers, SDIO, two-port codec, mux path validation including cycles, ancestor address conflicts, isolated siblings and physical pin/resource sharing. Document API early. Preserve existing editable YAML.

## R560 | cfg-storage | L | CFG-H14 — Board catalogue and example designs

Requires R558

Resources offline

Own profiles, example YAML, catalogue, ZIP, designs, sources and catalogue tests. Deliver a rich standard library including complete exposed Pico/Pico2 I2C pin options (source official pinouts), PIO SDIO route(s) with sources, TLV codec, I2C switch and EEPROM, miniMIDI Base variants and as many documented modules as feasible. Cite hardware evidence, avoid invented pins. Provide runnable conflict-free design files for alternative I2C, SDIO, isolated duplicate addresses and miniMIDI Base with Audio codec, and others if feasible. Include a coverage table and limits. Use real model from cfg-platform in temporary overlay for tests. Own updates to old hardcoded profile assertions in Node tests.

## R561 | cfg-designer | L | CFG-H15 — Mobile selection and bus workflow

Requires R558

Resources offline

Own UI JS/CSS/HTML only, plus new browser tests. Make active YAML context obvious both ways particularly mobile. Show selected instance and shared profile name, highlighted block, jump to editor and back, sticky context on small screens. Add easy reference design picker loading manifest and safe replace. Support user-selected I2C alternatives, mux branches, SDIO, multiport codec in wiring, trace and handoff. Preserve earlier tests, no silent changes. Test in temporary combined overlay from cfg-platform and cfg-storage.

## R562 | cfg-review | L | CFG-H16 — Independent expanded hardware replay

Requires R559 R560 R561

Resources offline

Independent tests only. Use actual UI on mobile and desktop, verify selection and editing, multiple I2C options, SDIO, mux isolation vs conflicts and codec both ports, reference reload and prior demos. Report product defects.

## R563 | coordinator | L | CFG-H17 — Catalogue integration and release

Requires R562

Resources offline

Verify integrated evidence, fix regressions, replay local Labs route and hand off to Jill.

## R564 | cfg-platform | L | CFG-H18 — Flexible PIO and shared TDM

Requires R563

Resources offline

Validate GPIO groups, separate clock and data, keep fixed board constraints and test sharing.

## R565 | cfg-storage | L | CFG-H19 — Board catalogue

Requires R563

Resources offline

Describe board internals, component inventory and connector nets from checked-in board sources.

## R566 | cfg-designer | L | CFG-H20 — Stack composer

Requires R563

Resources offline

Build editable miniMIDI v2 setups from Base and expansion choices with deterministic connection plans.

## R567 | coordinator | L | CFG-H21 — Integration and replay

Requires R564 R565 R566

Resources offline

Connect composer and catalogue, test assembly and flexible routing, verify local delivery.

## R568 | coordinator | L | CFG-H22 — Connected diagrams and portable hardware designs

Requires R567

Resources offline

Implement Jill’s two interactive port views in Hardware Designer, retain named connections across folds, account for processor GPIOs and export standalone YAML for firmware planning. Replay on desktop and phone and publish on the existing authenticated Labs route. No hardware access.

## R569 | coordinator | L | CFG-H23 — USB ports and conditional hardware routing

Requires R568

Resources offline

Add USB Device and Host components, fixed and jumper-dependent paths, both diagrams and portable YAML. Document Firmware Designer requirements. Replay the Processing A3 and Base cases on desktop and phone and publish on the existing Labs route. Offline only. See [shared behaviour](../../../docs/one-minimidi.md).

## R570 | coordinator | L | CFG-H24 — Trace mux branches and show Compute processors

Requires R569

Resources offline

Show the actual I²C chain in Wiring and the four processors per Compute board in both port views. Simplify the starting choices with editable examples and keep technical details available. Verify the large design in private, desktop and touch, then update the existing Labs site. No inference service, hardware or push.

## R571 | coordinator | L | CFG-H25 — Compact workspace and Compute debug paths

Requires R570

Resources offline

Remove starter prompts, the Pico walkthrough and duplicate navigation. Open Hardware Designer with all sections collapsed and offer complete reference projects by board family. Include Compute SWD, reset and TDM paths in the diagrams and portable handoff. Replay the supplied stack privately on desktop and phone, then update the existing Labs site. Browser only. No hardware access or push. See [shared behaviour](../../../docs/one-minimidi.md).

## R572 | cfg-designer | L | CFG-F01 — Factory discovery and specialized profiles

Requires R571

Resources offline

Trace accepted decisions on factory discovery, optimized builds, firmware versus rack, targets, USB modes and channel persistence. Walk a musician through changing boards and swapping setups on the same hardware. Ground the trade-offs in evidence and identify only unresolved product choices. Write [evidence/F01.md](../../../configurator/evidence/F01.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R573 | cfg-platform | L | CFG-F02 — Independent hardware input audit

Requires R571

Resources offline

Exercise the offline reader on the reference catalogue, a private stack and adverse inputs. Check which facts survive without the editor, including processor, pin, TDM, USB and review data. Separate data gaps from firmware choices. Give reproducible public cases without private files. Write [evidence/F02.md](../../../configurator/evidence/F02.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R574 | cfg-engine | L | CFG-F03 — Engine timing and resource feasibility

Requires R571

Resources offline

Recover Labs evidence for engine time, shared tracks, numeric policy, clock, TDM, memory and per-processor scheduling. Show a worked resource check and an impossible case. Distinguish measured results, models and choices for the RP boards and portable core. Write [evidence/F03.md](../../../configurator/evidence/F03.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R575 | cfg-storage | L | CFG-F04 — Boot, modules and recovery

Requires R571

Resources offline

Trace the installed catalogue, dynamic modules and services, storage adapters, boot and recovery evidence. Test the assumptions behind SD changes, flash-only startup, compatibility checks, partial failure and recovery across processors. Include portable targets and concrete replay cases. Write [evidence/F04.md](../../../configurator/evidence/F04.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R576 | cfg-review | L | CFG-F05 — Independent challenge before the interview

Requires R572 R573 R574 R575

Resources offline

Independently verify F01 through F04 against the decisions, source and public replays. Challenge at least one failure case and both factory and specialized use. Report errors with corrections and which questions genuinely need Jill. Check portable targets and evidence limits. Write [evidence/F05.md](../../../configurator/evidence/F05.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R577 | coordinator | L | CFG-F06 — Firmware Designer discussion checkpoint

Requires R576

Resources offline

Verify and integrate F01 through F05. Record evidence, settled terms, open decisions with alternatives and dependencies, and a voice agenda for Jill. Stop the watchdog and pause before Grill with Docs. Leave implementation, deployment and architecture decisions for later. Write [evidence/F06.md](../../../configurator/evidence/F06.md) in English. See [shared behaviour](../../../docs/one-minimidi.md). Offline preparation only. No product code, hardware, publication or push.

## R578 | cfg-designer | L | CFG-H26 — Recognize installed PCB and stack paths

Requires R577

Resources offline

Count factory routes as connected across diagrams, checklist, YAML and firmware handoff. Replay the stock pair, a custom extension, a changed endpoint and a manual Pico. Never infer a successful test. Record the tested revision, affected targets, replay and limits in [evidence/H26.md](../../../configurator/evidence/H26.md). See [shared behaviour](../../../docs/one-minimidi.md). Offline only. No hardware or push.

## R579 | cfg-platform | L | CFG-H27 — Declare the Wired R9 verification design

Requires R577

Resources offline

Build a reusable browser reference for the WeAct primary, its display and Charlie with declared TDM wiring. Check the real endpoints, pin inventory and save/reopen. Keep user-built jumpers manual. Record the tested revision, affected targets, replay and limits in [evidence/H27.md](../../../configurator/evidence/H27.md). See [shared behaviour](../../../docs/one-minimidi.md). Offline only. No hardware or push.

## R580 | cfg-engine | L | CFG-H28 — Bounded diagnostic for the wired pair

Requires R577

Resources offline

Build a temporary target diagnostic for declared OLED and two-board TDM tests on Alpha and Charlie. Limit the probe to declared routes, silent data and bounded checks. Compile for both targets offline. Record the tested revision, affected targets, replay and limits in [evidence/H28.md](../../../configurator/evidence/H28.md). See [shared behaviour](../../../docs/one-minimidi.md). Offline only. No hardware or push.

## R581 | coordinator | L | CFG-H29 — Check the connected bench and implement hardware verification

Requires R577

Resources bench rp2350

Reserve Wired R9 exclusively. Rediscover assigned targets, check the declared OLED and A/C TDM where accessible and hand back silently. Implement project-bound verification in the browser, including local serial and offline evidence. Distinguish observation, function and user confirmation. Record the tested revision, affected targets, replay and limits in [evidence/H29.md](../../../configurator/evidence/H29.md). See [shared behaviour](../../../docs/one-minimidi.md). No push. Preserve Probe Hub and Delta.

## R582 | cfg-review | L | CFG-H30 — Independently replay hardware checks

Requires R578 R579 R580 R581

Resources offline

Check integrated desktop and mobile wiring, declared checks, rejection of stale evidence and limits of physical evidence. Replay a negative case independently. Record the tested revision, affected targets, replay and limits in [evidence/H30.md](../../../configurator/evidence/H30.md). See [shared behaviour](../../../docs/one-minimidi.md). Offline only. No hardware or push.

## R583 | coordinator | L | CFG-H31 — Release Hardware Designer verification

Requires R582

Resources offline

Integrate and replay the checks, verify the hosted origin, carry forward expansion policies for the later Firmware Designer discussion and stop before the interview. Record the tested revision, affected targets, replay and limits in [evidence/H31.md](../../../configurator/evidence/H31.md). See [shared behaviour](../../../docs/one-minimidi.md). Offline only. No hardware or push.

## R32 | usb-descriptors | L | Play the whole rig from the APC without a computer

Requires R11 R14 R15 R17 R19 R20 R21 R22 R23 R25 R26 R27 R28 R29 R30 R31 R33 R34 R35 R36 R39 R45 R51 R63 R64 R65 R66 R69 R70 R74 R75 R76 R77 R78 R79 R80 R81 R82 R83 R84 R85 R86 R87 R88 R89 R90 R91 R92 R93 R94 R95 R96 R97 R98 R99 R100 R101 R102 R103 R104 R105 R106 R107 R108 R109 R110 R111 R112 R113 R114 R115 R116 R117 R118 R119 R120 R121 R122 R123 R124 R125 R126 R127 R128 R129 R130 R131 R132 R133 R134 R135 R136 R137 R138 R139 R140 R141 R142 R143 R144 R145 R146 R171 R185

Resources bench rp2350

Keep R32 last. All twelve owners reviewed the plan and Jill completed the [interview](STANDALONE.md#review-record). Settle any outstanding measured limits with Jill before the final field trial.

Use the candidate qualified by the preceding experiments for [final acceptance and deployment](STANDALONE.md). Install one release built for each identified target. Verify standalone cold start, APC performance and recovery with and without expansion hardware. With the selector open, A runs the full native USB device and hosts the powered hub over PIO. Grounding the selector requests native host. Deliver the tested player guide and document limits. Hold any missing essential evidence.

Confirm the [Lua workflow](R32-B3.md#lua-from-a-plain-terminal) from a plain terminal as a release check. The preceding experiments establish the physical serial paths, SD scripts and independent Panic behaviour.
