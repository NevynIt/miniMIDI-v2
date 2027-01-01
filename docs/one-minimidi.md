# One miniMIDI experience

Start a song in Studio, play it from an APC on a phone, then take it to a Pi with a piano. **The song, wiring and meaning of each control travel with you.** The screen layout, available connections and number of voices can change. If a part cannot play, you can see why and decide what to free or reconnect.

[Design principles](design-principles.md) guide future products, platform choices and the browser-to-hardware workflow.

This is the shared product baseline for all builds. It describes intended behaviour. A [build record](#build-record) says what a particular release has demonstrated. The [experiment ledger](../labs/orchestration/rounds/README.md) tracks work in progress.

[Shared requirements](#shared-requirements) · [Platform differences](#platform-differences) · [Reference performance](#reference-performance) · [Preparing a release](#preparing-a-release) · [Build record](#build-record)

## Shared requirements

Use these stable names in briefs, tests and release notes. Keep the behaviour here and link to it from individual ports. A simulator and a physical controller exercise the same musical actions.

| Area | What the player can rely on |
|---|---|
| **Start and sound** | Play a built-in sound locally without a controller, sample library or remote computer. Start quietly. Recalling a project never starts transport or recording on its own. Labs pages share the **Enable sound** and **Mute sound** preference, respect browser activation rules and link the top-left miniMIDI mark back to Labs. |
| **Discovery** | See each available MIDI, audio and storage endpoint separately, including simulated ones. Distinguish a controller's musical ports from its panel protocol. Keep saved assignments across reconnection. Show missing or ambiguous matches and let the player resolve them. Adding gear leaves a working output alone. |
| **Routing** | Patch MIDI and audio independently. Map any of 16 channels per external MIDI cable to one or more internal cables and back out. Expose a separate System connection for clock and transport. Offer channel-preserving MIDI Thru. Merged internal events retain order and timing, with no hidden channel or sender. Keep paths separate when the distinction matters. Stereo uses two mono audio paths. |
| **Slots and voices** | Default channel 1 to slot 1 through channel 16 to slot 16, with drums in slot 10. A saved setup wins. Start a fresh setup with only slot 1 loaded. Offer single-instrument switching and explicit activation of several slots. Keep assignments when sounds unload. Support fixed, shared and hybrid polyphony. A late note-off must leave a replacement voice playing. |
| **Instruments and effects** | Use native and virtual-machine instruments, MIDI and audio effects, mixed chains, returns and samplers in one performance. Activate sounds at runtime. Installing a program leaves the current choice alone. Replacing a sound retains compatible connections and effects attached to the slot. |
| **Surfaces** | The APC, P85 Wrap, local display, browser and programmable controls operate on the same applied musical state. Feedback reflects what actually changed. Navigation stays local. Opening another view does not repatch the rig, restart playback or take focus away from the other player. |
| **APC** | Keep the same gestures, page meanings, instrument banks, pad feedback and transport on hardware and on screen. Show the 16 slots in two banks of eight. Display key lights in the relevant instrument, note or drum colour, including layered assignments and the 32-step editor. Unmapped keys stay dark. Playing works without an added strip. |
| **P85 Wrap** | Recall configurable profiles for 25–88 keys and zero to three pedals. Use USB identity where available and a selectable, remembered profile otherwise. Preserve the chart's two playable middle octaves on the 88-key layout, hand selection, 24 presets, routing, bank and program, scale, transpose, four arpeggiator patterns, five drum loops, click, meter and accents. Keep controls usable with or without strip feedback. |
| **Sequence and tape** | Preserve note timing, velocity, releases and controller changes through recording, editing and playback. Follow the [playing page](#sequencer-page-follow). Record the rendered performance as audio, free the original instrument, loop the audio, play another instrument and overdub it. |
| **Projects and samples** | Exchange the same versioned project and relative asset references between builds. Preserve parts, instruments, effects, mix, routes, patterns, recordings and settings. Support SoundFont and Decent Sampler libraries, prepared samples, short hits and long streams. Keep original media intact. **Save As** and **Use at boot** are separate choices. Missing assets remain identifiable and recoverable. |
| **Release and recovery** | Pair held notes, pedals and edits with their original actions through navigation, remapping and disconnect. Release only what can be distinguished before a merge. Provide Panic and a clean return to play. A failed load, disconnected device or unavailable output must leave unrelated music usable. |

### Sequencer page follow

During playback, show the page containing the **applied playhead**. In the APC Steps view, time runs down four rows. Step 4 lights the last row of beat 1. Step 5 shows steps 5–8, lights the first row and selects beat 2. At 8 → 9 advance again. Follow loop wrap, seeks and transport jumps using each view's actual window size.

Keep a fully visible 32-step pattern in place. Change only the time window. Preserve the view, selected part and the original target of a held edit. Allow free browsing while stopped. Every surface observing the same transport should agree on the playing step even when it shows a different number of rows.

### Capacity and compatibility

Use a shared portable player and project format. Put differences in the adapters for I/O, storage, display, permissions and timing. Load active resources on demand. Support the same musical operations wherever the resources are available.

For example, a small board may have room for the piano or the kit alone. Keep both assignments. If enabling the kit would exceed memory, report the shortfall, keep the piano playing and let the player choose what to unload. After freeing room, retry without reflashing or rebuilding the project.

Distinguish a measured capacity limit from a missing peripheral, denied permission, unsupported transport or unfinished implementation. Keep the saved work intact in all cases. Document any conversion or migration. Never silently substitute a different sound or discard an unsupported part on save.

For a [general-purpose firmware profile](../configurator/docs/adr/0021-expansion-capabilities.md), replay the same rack with an additional supported board. An Audio board should add external channels that the player can map like USB channels. A second Compute board should offer the same instrument and effect choices as the first, with more capacity and unchanged bank positions. Compare the displayed options across the hardware controls and browser. Record the measured limits for the selected build.

## Platform differences

All nine targets share the requirements above. These checks cover what differs. Record each build separately, including siblings that use the same source.

| Target | Additional checks |
|---|---|
| Waveshare RP2040-PiZero | microSD, USB roles, board buses, HAT attached and absent, recovery |
| WeAct RP2350B | Internal RAM first, optional PSRAM only when available, USB and recovery |
| RP2040-Zero | Standalone board profile, constrained memory, USB role and recovery |
| YD-RP2040 | Its own pin map, storage and clock configuration, USB and recovery |
| MIDI Room | Real WebSocket session between independent clients, reconnect, local sound and permission boundaries |
| miniMIDI Studio | Browser-only WASM and connected operation, editing and project exchange |
| Linux Pi Zero | ARMv6 build, native device discovery, headless startup and HAT |
| Linux Pi Zero 2 W | Matching Linux controls, headless and network recovery, optional HAT |
| Android native | Standalone touch and native sound, MIDI and storage access, lifecycle and screen-off controller playing |

The Waveshare 1.3-inch LCD HAT uses a 240 × 240 display, joystick and three buttons. Keep the same actions on supported hosts. Verify header mapping and conflicts with SD, USB and audio buses per board. A drawing of the screen verifies layout only.

## Reference performance

Keep a small redistributable project, its assets and timestamped actions together. Pin the player, surface, project format and replay revisions. Use the same input and expected results across builds. Extend the replay when a shared behaviour changes.

| Check | Action | Evidence |
|---|---|---|
| 1 · Start | Open with no peripherals. Enable sound and play a built-in part. Edit a sequence and preset, then mute and unmute during playback. Attach a keyboard and APC or their simulated counterparts. | Quiet start, audible signal in the digital output, distinct ports and unchanged existing routes. Mute silences output while transport advances and edits survive. |
| 2 · Play | Activate the kit. Send channel 1 keys and channel 10 pads. Play both halves of a piano split. Change one patch from another surface. | Correct destinations, matching feedback and independent navigation. Check layered key colours and a controller with no pedals. |
| 3 · Follow | Run steps 4 → 5 and 8 → 9, jump, wrap and stop. Hold an edit across a boundary. Repeat in the 32-step view. | Correct page, active row, beat and edit target. Stopped browsing works. |
| 4 · Render | Combine native and VM parts and effects, a sequenced phrase, a short hit and a streamed sample. Record a loop, unload its source and overdub a second sound. | Compare events, rendered audio, loop boundaries and playback after freeing the original voices. |
| 5 · Recover | Request more capacity than available, retry after freeing resources, unplug during held notes, reconnect and use Panic. | Clear refusal, intact existing parts, no stranded notes, silent release and successful next note. |
| 6 · Exchange | Save, restart and load the same project on a different target. Try missing media, restore it, then round-trip the edit. | Same routes, assignments, settings, musical events and recordings. A missing resource is visible. Boot choice remains independent. |

Compare deterministic events exactly. For audio, state the sample rate, channel layout, comparison method and justified tolerance. Measure latency and sustained polyphony on real hardware before claiming them. A simulated endpoint can validate routing without proving its physical driver.

For the [APC C++ player](../configurator/evidence/native-cycle/apc.md), hold a chord and remove one register. The others keep their phase. Switch A → B, change a route and return to A. On an empty slot enable Kit. Compare MIDI 60–67 with the same catalogue instrument at matching gain. Tap and release with and without CC64, repeat a key under sustain, then lift the pedal. The second hit must restart and unrelated panel changes must preserve the tail. In Steps check 4 → 5, 8 → 9 and wrap with an edit held across the boundary. Keep its original slot, step and velocity. Compare the same gestures in the browser simulator and on the Pico using PCM, destination notes and panel feedback. Record physical USB enumeration and visible LEDs separately from digital replay.

## Android 1.5 carryover

Use [Crossing 1.5](../labs/orchestration/rounds/CROSSING-15.md) as the next release reference. Keep one musical implementation. Match the behaviour through the controls available on each target. Report any gaps against the following additions to the six checks.

- **Start and recover (1, 5)**. Mute preserves playback, MIDI and edits. Leaving a screen preserves the session. Reopen the last recoverable song stopped, including its mix and selected sounds. Distinguish ending playback, ending the service where applicable, and resetting the song. Document unsaved or unfinished takes.
- **Play and follow (2, 3)**. Try chords, backing, built-in songs and mixed instrument choices from Files and APC. Check pad and key sweeps, dial feedback, labels, fullscreen and Grid on touch surfaces, plus copy, paste, mixer, macros and a short manual. Edit scenes A–E, lengths 1–32 and chains of up to eight entries. Check AEA with 8/16-step boundaries, AAEEA across restart and four-row page following.
- **Render and exchange (4, 6)**. Verify the kit, per-drum trims and balance, programs and effects, resource-based voice admission, continuous takes and portable reopen. Exercise the 128 GM presets and eight kits with the same bank internally or on storage. Distinguish unavailable assets from substitutions, preserve original files and test an Android project round trip.

## Preparing a release

1. **When a change is agreed**, update this document and its replay expectation together. Identify the affected controls, data and adapters. A platform experiment can stay local until the behaviour is adopted.
2. **Before building**, choose one common source revision or a manifest of pinned component revisions. Record the project format, fixture versions and previous known-good release. Ask each target owner to build against that baseline. A fix to shared behaviour belongs upstream.
3. **For each target**, prepare its runnable package and repeat the reference performance. Record the actual result, limits and evidence. If a common component changes, rebuild and retest every affected package or carry the discrepancy forward explicitly.
4. **Before calling the set aligned**, compare all nine entries, including a project transfer between unlike platforms. List gaps with their impact, owner and next check. A missing or stale result stays visible. Publish the release index with the packages when authorized.

For a focused experiment, record which shared requirement changed and which builds need to pick it up. The next coordinated release uses that list. These steps do not authorize a new round, deployment or device access.

## Build record

Use one [release checklist](build-record.md) per coordinated set. A build proves compilation and packaging. Report a simulator, emulator and physical run separately. Record what actually ran, with the artifact and evidence from that revision. If a test cannot run, say why and what remains unknown.

The [glossary](../labs/orchestration/GLOSSARY.md) and [design decisions](../labs/orchestration/docs/adr/) explain the vocabulary and rationale, including [channel mapping](../labs/orchestration/docs/adr/0010-map-midi-channels-at-the-boundary.md) and [voice sharing](../labs/orchestration/docs/adr/0011-configure-voice-sharing.md). The [current integration plan](../labs/orchestration/rounds/PARITY.md) assigns work and points to the source revisions. Keep temporary paths, owner assignments and test results there or in the release record.
