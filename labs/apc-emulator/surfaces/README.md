# APC Surfaces

Use one APC Key 25 mk2 to play a small set. Its five scene buttons select five live pages. Shift + scene 2 swaps two editors for the same sequence. The device sees only MIDI. The music lives in the host, so replacing a page leaves the band running.

This is Jill's direct follow-up to R09, owned by `labs/apc-emulator` on the branch of the same name. The original controller remains independent. Virtual Rig integrated the six layouts in `labs/virtual-rig` at `92e526d`. See the [integration notes](INTEGRATION.md) for the page API and compatibility tests.

## Try it

For the [R68 comparison](../r68/README.md), open `build/APC-Chooser.html`. This entry point restores the five printed track roles. The original R31 and R66 shortcuts below still work in `APC-Surfaces.html` and `APC-Files.html`.

From any page hold **Shift** and tap **Track 8** for [Files and the R66 naming rehearsal](../r66/README.md). K1 moves the cursor, K8 stays on Main and the piano stays live. The second packed entry point, `build/APC-Files.html`, starts with Save As open.

In the Labs checkout run these commands from `labs/apc-emulator/`.

```sh
make surfaces
make serve
```

Open [the workbench](../web/surfaces.html) under `/minimidi/apc-emulator/surfaces.html` on the Labs host or open `build/APC-Surfaces.html` directly. The single file needs no server, network or installation. Everything starts locally, with no audible output until an explicit sound gesture. A reload discards this session.

1. Choose **Enable sound**, then **Play**. On **Patchbay**, tap **Keys / Pad** on row 1. Play **W R Y** together, then release them. Pluck and Pad now sound together. Keys also feed Record.
2. On **Steps**, tap **Lead**, hold **01** and play **I**. Hold **07** and play **Y**. Each key sets pitch and velocity without also firing a live note. A mouse alone can choose a pitch on the bottom two rows and tap an empty step.
3. Choose **Try Lanes in slot 2** while the set is playing. Select **T5–8** and add two Lead hits. Return to Steps. All four notes are there.
4. On **Patterns**, use **All 2**. The second row blinks amber until the next bar and then turns green. Mute Bass with the bottom-left pad.
5. On **Mixer**, set Kit to 50. Hold Shift and turn K5 to pan. On **Sends**, route Kit to Echo. Turn off Left and Right on Kit to isolate its echo. Reconnect both sides.
6. To record, choose a track in Steps and an empty slot in Patterns. With Keys → Record live, **Record** starts an overdub and starts playback if needed. Play and release some keys. Record again ends the take. Shift + Record removes the latest recorded group on the selected track and current slot. The written grid remains.

**Stop** rewinds. Play toggles start and stop. A cable cut can strand a held voice or pedal. Shift + Stop or **Panic** silences voices, flushes delays and suspends the patch. Shift + Play or **Resume** permits new input. Press Play again to restart. No automatic rewiring or implicit cleanup on a cable edit.

**Keyboard and touch.** Focus the APC. Z through I span 25 keys, Q is middle C, brackets change octave. Tab reaches controls, arrow keys move between pads and turn encoders, Space presses the focused control. Hold a step with one finger and play with another. Escape releases controls. The label switch hides the teaching overlay. The hardware legends are unchanged.

**K8 is Main** in every layout. On Steps and Lanes, hold Shift and turn K8 to change tempo. Relative encoder values above 64 move down. The extra gain for the physical speaker belonged to the temporary bench test only.

## The pages

| Scene | Pads, top to bottom | Track buttons and knobs |
|---|---|---|
| 1 · Patchbay | Five sources by eight sinks. Tap to latch. Dim is available, green live, yellow awaiting the engine, pulsing amber offline, blinking cyan a one-block delay. A brief red blink marks a rejected pad edit. | 1–2 select the source bank. 3 toggles the simulated Out. 4–8 inspect a row. Knobs adjust mixer levels, Shift pans. |
| 2 · Steps | Choose track, two rows of eight steps, two rows of pitches. White follows playback, amber indicates recorded input. Tap toggles a written gate. Shift + tap selects. | Track buttons choose the track. K1–4 change pitch, velocity, gate as a percentage of one step and chance. K5–7 adjust swing, transpose and selected step. K8 controls Main. Shift + K8 sets tempo. |
| 2 · Lanes | Four tracks by eight steps. Bottom pads select tracks 1–4 or 5–8, choose the first or second half and mute the four visible tracks. | Track buttons choose the recording target. K1–7 adjust strip levels. K8 controls Main. Shift + K8 sets tempo. |
| 3 · Patterns | Eight track columns and four pattern rows, Shift for rows 5–8. Bottom row mutes sequencer tracks. Slots 1 and 2 have starter material. Slots 3–8 start empty. | Track buttons launch scenes 1–8 across the band. Launch is immediate while stopped and quantized to the next bar during playback. Knobs set mixer levels. |
| 4 · Mixer | Four fader marks at 100, 75, 50 and 25. Bottom row mutes the strip, including its sends. The last three columns are two wet returns and Main. | Knobs trim 0–127, unity 100. Shift inverts level/pan mode. Track buttons 1–7 center individual pans, 8 latches pan. Center is 64. K8 always controls Main. |
| 5 · Sends | Left, Right, Echo, Room and mute. Echo can feed Room. A dash shows an unavailable return edge or master send. | Same controls as Mixer. Sequencer mute and mixer mute operate at different stages. |

The initial eight-track, two-scene music is original. Slots are per track. A plus on a chord indicates multiple written notes in that cell. Editing addresses the leading written note, deleting it reveals the next. Recorded MIDI rows are shown with a dot and left intact. The step layout displays the first 16 sixteenths. The demo uses one-bar patterns. It is an experiment in fast editing, with no save, full piano roll, insert editor or audio export UI.

## What runs

- [Two reusable scripts](../web/surfaces/controller.js) and [the page factories](../web/surfaces/pages.js) run without the DOM. The controller handles press ownership, relative encoders, page selection, transport and LED differences. Page-local choices never own the score or the patch.
- The [demo host](session.cpp) builds an in-process session around the stock [Patchbay Engine](../../patchbay/src/engine.cpp), [Sequencer v1](../../sequencer/include/mini/sequencer.hpp) and [fixed16 mixer](../../patchbay/studio/mixer.hpp). Four [Studio instrument voices](../../patchbay/src/studio.cpp), the [Sequencer kit](../../sequencer/pico/kit.hpp) and two [Duet wet processors](../../usb-descriptors/engine/duet/vm/src/space.hpp) supply sound. These are library calls. No running Studio, Virtual Rig or other process is involved. Sources are the versions in this branch, inherited from `395a49c`.
- MIDI goes through a 10 × 8 patch. Thru is a relay and its self-loop takes one Patchbay tick. Out is a simulated sink which starts absent. Connecting it only changes availability in the demo. Audio goes through the stock stereo matrix. Echo has a 160 ms delay. The demo final gain is 0.72. See the separate [R20 evidence](../hardware/README.md) for the real APC and audio path.
- The [WASM adapter](../web/surfaces/session.js) borrows stereo float buffers from the module. Each 64-frame block is 1.33 ms at 48 kHz. Sequencer playback preserves offsets inside blocks. Live keys enter the next block and recording sees the end of that block. The workbench queues 512-frame buffers about 32 ms ahead on the main thread and refreshes the UI at 30 Hz. Background throttling can cause gaps. This is a local audition clock. A rig host supplies its own time and audio scheduling.
- The [optional Web MIDI binding](../web/surfaces/midi.js) requests nothing on load. The port dialog requires explicit permission and separate keybed, panel and feedback choices. It sends a full LED redraw on connection. The on-screen APC then mirrors the selected hardware. The port dialog was tested with fake ports. R20 tested the physical APC with a USB bridge on C and the same surface code. Direct browser Web MIDI pairing and LED timing remain unverified. See [protocol differences](../PROTOCOL.md).

## Evidence and limits

```sh
make check-all
make check-surfaces RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web
node tests/rig-browser.cjs
make walkthrough
```

Use C++20, Python 3, Emscripten 3.1.64 (override `EMXX` for another path), Node 22 and Playwright 1.51 with Chromium 134. The optional walkthrough also uses FFmpeg with libx264 and AAC. `make check` continues to run just the standalone controller tests.

- [Native checks](../tests/surface.cpp) verify delivered messages, stereo pan and mute, wet-only delay, offline/online and delayed routes, gated edits, stale IDs, overdub and undo, quantized changes and silence after Panic. They also passed under AddressSanitizer and UndefinedBehaviorSanitizer on the Linux host.
- [Controller tests](../tests/surfaces.cjs) run the actual WASM, including two independent instances, redraws, alternate factories, input isolation and releases across a page change. [Chromium checks](../tests/surface-browser.cjs) exercise real virtual controls, simultaneous touch, focus loss, cancelled edits, offline audio buffers, port loss with in-memory MIDI and the hosted prefix with a stub index. Physical MIDI and physical timing remain unverified.
- [Bridge checks](../tests/bridge.cjs) run the stock Sequencer CLI. With `RIG_WEB` set, they also import that checkout's worker into Node with in-memory message ports. The optional [four-tab check](../tests/rig-browser.cjs) needs the running Virtual Rig on port 8106. It passed with its own scripts and again with this lab's scripts served to just the test browser. See the [integration notes](INTEGRATION.md).
- [Walkthrough](../tests/walkthrough.cjs) produces `build/APC-Surfaces.mp4`, 26 seconds. It drives the packaged page at 120 BPM. Instead of wall-clock callbacks it renders 3,840 frames per picture and captures the browser. It checks four Lead notes and zero drops. The soundtrack is the stereo engine render with 5 dB added for the clip. This is an offline demonstration, with captions and no physical output.
- Native host objects measured 77,576 bytes for Sequencer, 55,040 for Patchbay and 7,752 for the wet pair, before other storage and code. These are host ABI figures only. The generated engine script is about 93 kB with embedded WASM, the combined demo about 175 kB. No firmware image or claims about RP2350 deadline, internal SRAM, planned 8 MiB PSRAM, flash or SD performance follow from these tests.

## Design references

The controller is the mk2 identified in the [device records and Akai protocol notes](../PROTOCOL.md). GridPico's [physical frontend](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/frontends/apc/apc_physical.c) and [patch controls](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/patchbay-controls.md) informed pad orientation, latching, pending feedback and redraw. Its [chooser](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/frontends/apc/apc_chooser.c) uses a Shift and Sustain chord. Here the five scene buttons give direct page access and sustain stays musical. The R09 device retains the [GridPico MIT notice](../GRIDPICO-LICENSE).

Novation's [Circuit Tracks note and step views](https://userguides.novationmusic.com/hc/en-gb/articles/26207128061458-Using-Circuit-Tracks-Synths-MIDI-Tracks-and-Drums) inspired the 16-step split, pitch rows and playhead. The [mixer and performance controls](https://userguides.novationmusic.com/hc/en-gb/articles/26207162799506-Mixing-and-performing-on-your-Circuit-Tracks) informed paired levels, pan and mutes. The APC has a piano keyboard as well as a fifth pad row. It can select a track there and accept exact played notes on held steps. Lanes puts that extra space toward editing several drum tracks together.
