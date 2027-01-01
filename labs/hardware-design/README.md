# Hardware Design Lab

[Board finder on Labs](https://ai.dweomyr.it/minimidi/configurator/hardware-design/) · [Assignment](BRIEF.md) · [Design principles](../../docs/design-principles.md) · [Board research](../../docs/board-survey.md)

Hardware Designer hosts this guide through its [existing authenticated route](../../configurator/HOST.md). **Board guide** opens a new tab to preserve edits. The lab has no separate port.

## Guided setup

[Build from loose parts](BREADBOARD.md) covers 50 breadboard, perfboard and plug-in options, the Zero socket carriers, evidence and printable exports.

Open the [setup wizard](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html) or start with [Pico 2 and sequencer](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?items=pico2-1&goals=synth,seq). The Board Finder also opens the wizard with selected products, quantities, assembly method and goals.

1. Pick musical goals and optional ports or controls. Each suggestion covers the requested features on paper. Read the hardware notes before buying. The estimate counts priced products once, with kit contents listed underneath. It excludes later edits, unpriced items and accessories.
2. Keep the generated hardware or review it in Hardware Designer. **Use in wizard** returns an edited portable copy to the originating tab. Changing the primary profile requires a fresh board selection. Changing goals or hardware regenerates the design.
3. Pick controllers, sound choices, simultaneous registers, effects, MIDI tools and tempo. A bridge sends the original notes to a MIDI output. The sequencer and MIDI tools feed the registers. The mixer combines active registers before the selected inserts.
4. Play the [live instrument](#live-instrument) and record a song. Use **Firmware check** to run the generated rack in WebAssembly and test individual notes. Open the editable project in Firmware Designer or download YAML. The local test build uses the existing USB serial MM2 receiver on a stock Pico or Pico 2. A controller mapping can be exercised with synthetic notes while its physical USB connection, LEDs, audio hardware and distributed processing still require separate drivers or integration work.

The [wizard](../../configurator/web/hardware-design/wizard.mjs) uses the same product catalogue, matcher, hardware writer and reader as the finder. Add a product with its sourced routes and update the survey, product records and model tests together. The [compiler frame](../apc-emulator/web/standard/designer/wizard-engine.mjs) reads RackModel types and accepts compatible surface outputs, note-driven generators and single-input audio or MIDI effects. New port layouts need a wiring rule in that frame. Both paths use the existing BlockPlan and Firmware Designer compiler. On unsupported processors only the musical rack transfers, using a labelled RP2350 reference for simulation. Keep the hardware YAML separately.

## Board Live

[Install a resident loader](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html#loader) from Goals. Select the Waveshare RP2040-PiZero for hub and microSD support, or the native USB profile for RP2040-Zero and Pico. The wizard and Firmware Designer both load the linked rack over USB for the current session. A performance UF2 sets the startup instrument.

[Check the RP2040-PiZero](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?items=pi2040-1&goals=synth,bridge,seq,monitor,host,pc,usb,sd,stream,expand#piCheck) from the Board step. The [PiZero guide](ws34641/PiZero.md) covers the optional RAM check, SD read, hub and keyboard detection, performance firmware and current verification limits. J1 connects the computer and J2 hosts the hub.

[Connect the board](https://ai.dweomyr.it/minimidi/configurator/hardware-design/board.html) for a browser audio monitor, virtual controllers and USB cable routing. Both the RP2040-PiZero and [RP2350-USB-C](ws34641/README.md) use the linked rack and planner settings from Firmware Designer. Choose **Build performance firmware** in the wizard or **Download performance UF2** in Firmware Designer. Check each board’s connector map before installation.

## Live instrument

Choose **Play** on a catalogue card or wiring sheet to keep the board, mounting and headers. **Try & build** opens the same playground. Firmware Designer compiles the chosen C++ group once per plan. The simulator calls its MM2 entry point in WebAssembly and Web Audio plays its 32-frame Q15 blocks at 48 kHz. Opening another controller leaves the running group intact.

| Try this | Steps | Expected result |
|---|---|---|
| [A silent MIDI bridge](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=26&play=1) | Open **Web Tracks player**, tap inside it to enable sound, then open **MPK mini mk3** or **Circuit Tracks**. Play the keys or load a project and press Play. | The player makes the sound. Closing it leaves the bridge silent. |
| [A hardware destination](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=26&play=1) | Choose **Connect Web MIDI**, select the Circuit Tracks output and use a controller tab or select a keyboard input. | MIDI leaves the browser on the selected output. Leave the input from an echoing destination off. |
| [Two APCs and other inputs](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=25&surfaces=mpkMini3,midiKeys,circuitTracks&mpkKit=1&play=1) | Open **APC Key 25** twice, then MPK and Circuit Tracks. Connect a keyboard to Generic USB MIDI. | Both APCs operate the same panel and receive the same MIDI LEDs. Each tab owns its held keys. The rack shares the configured sounds and voice limits across sources. |
| [Standalone Web Tracks](https://ai.dweomyr.it/minimidi/configurator/hardware-design/webtracks/) | Open a project or start playing directly. | The original groovebox runs its own synthesis, effects, sequencer and pack tools independently of Firmware Designer. |

All controller tabs exchange MIDI over [Virtual Rig](../virtual-rig/web/three/). The wizard creates a private connection for each window. Timing, health checks and connection status belong to the transport. No tab sends audio, project objects, button actions, register state or firmware to another instrument. Tab links use SharedWorker or a dedicated worker with BroadcastChannel. Keep tabs in the same browser and origin. A frozen tab can time out. Reopen it from the wizard. Web MIDI needs a supporting browser, a secure context and explicit permission. The wizard offers it for USB host plans.

### Choosing programs during performance

In **Music** use **Choose instruments per layer** for up to four lists. Focus a layer in Play A or Play B Voices and choose a program with Solo or Layer. For a shared list, follow the example below. [SD samplers](ws34641/PiZero.md#choose-sounds-and-samples) include WAV keys, WAV loop and a streaming WAV one-shot. Each layer can use a separate file.

Try [three sounds and two inserts](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=33&sounds=sound.piano,sound.flute,sound.organ&effects=drive,room&play=1&view=a). In **Music**, select the sounds to compile and set **Simultaneous sound registers** to the maximum number you want to hear together. The wizard offers one to four registers, up to the number of melodic choices. It defaults to two when possible. Only the first starts active. The MPK pad split keeps Kit on a separate path.

* Choose **Solo** and tap Flute to replace Piano. Choose **Layer** and tap Piano to hear both. Tap a lit sound to release its register. When full, the rack keeps the current sounds until you release one.
* Choose **Single** and tap an insert to use it alone. Choose **Chain** to toggle several in the order set in Music. Tap a lit effect to bypass it. A single chosen effect starts enabled. Multiple choices start dry.
* In **Wizard rack**, Play A puts programs on rows two and three, Solo and Layer on row four and inserts on row five. Use the bank arrows for more than 16 programs. In Play B use **Voices** and **Audio FX**. The detached APC uses the same MIDI and LED path.

The [register code](../apc-emulator/web/standard/designer/registers.js) runs in the generated MM2 C++ group. It receives pad events with the APC1 view or direct touch commands. The [panel adapter](../apc-emulator/web/standard/designer/register-panel.js) reads back the accepted choices and lamps. Changing programs clears only the affected register's state. All program code must fit the linked group. The planner budgets for simultaneous registers and all inserts, including those initially off.

The project YAML stores startup settings, choice pages and switches. Live gestures last for the session. Previously saved fixed layers retain their routing. Regenerate in the wizard and save a separate project to use the register layout.

### What the firmware does

* [The project generator](../apc-emulator/web/standard/designer/rack-project.js) generates the same C++ for the WebAssembly simulation and native test build. The addressed input command packs the cable, MIDI status and key or controller into the command word. The value carries the last data byte. Channel filtering and routing run in that project. Ordinary single-input sound projects retain the original MM2 key interface.
* For a direct first MIDI output with supported sources, MM2 returns an individual message in the command result. This preserves channels, note velocities and CCs. Direct Web MIDI also supports polyphonic and channel pressure, program changes, pitch bend, song position, clock, start, continue and stop. No SysEx permission is requested. Overlapping sources sharing a pitch and channel release it on the last key-up. All Notes Off and All Sound Off release the sending source's keys. Other graphs expose the first MM2 velocity window on channel 1. That window cannot represent every original packet.
* **Circuit Tracks** opens the original Web Tracks sequencer as a silent MIDI source. **Web Tracks player** listens to notes and macro CCs and produces sound locally. They are separate roles so incoming notes cannot loop back. Linked workspaces use RAM. See the [source revision, license, mapping and limitations](../../configurator/web/hardware-design/webtracks/UPSTREAM.md).
* The MPK panel reuses the 25-key keybed with eight pads in two banks, adjustable velocity and eight CC controls. Choose receive channels and the Kit split in **Music**. Try the [Akai keyboard and pad split](https://support.akaipro.com/en/support/solutions/articles/69000863197-mpk-mini-mk3-how-to-play-both-pads-and-keys-at-the-same-time-in-mpc-beats) on channels 1 and 10. **Route pads to Kit** creates two input nodes and a Kit destination. The reference MPK uses CC 1–8 on channel 1. Check the actual preset before connecting. The MicroFreak and generic profiles also accept channel MIDI. Use **Firmware Designer → Firmware → Build → Rack → MIDI controls** for source-specific parameters, layer programs and insert switches.
* The [APC panel](../apc-emulator/web/apc-key-25.js) emits the original keybed and panel MIDI. The compiled APC1 project owns the sequencer and Standard controls. The generated group handles the wizard program and insert pads and their LEDs. In **Wizard rack**, APC1 acts as a separate controller feeding MIDI Out 1 notes 36–75 into the generated group. Opening two APC windows mirrors one APC1 instance. The WS34641 performance build links APC1 and the rack together. Other targets can use the separate APC browser instrument.
* **Show instrument controls** opens the previous performance UI. Try [32 steps](https://ai.dweomyr.it/minimidi/configurator/hardware-design/wizard.html?bench=50&play=1&view=32), Play A/B, Assign, MIDI, Audio, Files and System. **Change APC firmware** opens the C++ editor. Reload a trusted APC1 WASM build into the same panel. **Editor → rack** keeps the wizard sound path. **APC Live** plays the separate Standard instrument with its own 48 shared voices. A generated synth has a four-note limit per generator. Memory and timing figures are estimates.
* On other builds the extended controls use the Standard Reed, Pulse and Chapel examples. Record or edit steps and export the song before leaving. A MIDI processor without a synth can use the separate APC monitor to audition its output. A pure bridge is silent. **Panic** stops local playback and releases active outputs. **Run compiled test** performs a separate short replay. Use **Music** to change the exported rack.

The USB serial MM2 test image, browser adapters and a production board have different responsibilities. A successful browser session does not establish physical USB host operation, signal routing, TDM timing, board polyphony under load or latency. Use an actual board driver and a separate bench assignment for those checks.

## From an idea to a rack

Try [Pocket sequencer](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=hat), [Wired TDM](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=tdm) or [Ten modules](https://ai.dweomyr.it/minimidi/configurator/hardware-design/?build=bank). Choose features, add up to two product types, then choose a quantity for small modules. Perfboard and carrier options record an assembly preference. Subtotals omit unpriced items. A sensor alone needs a controller.

The [matcher](../../configurator/web/hardware-design/match.mjs) intersects requested features, offers complementary pairs and lists gaps. Features include software opportunities. USB audio to an external DAC requires host service. USB audio to a computer requires device service. A hub does not add a second computer-facing connection. A pair can cover a wish list while its interconnect is still unassigned.

The [exporter](../../configurator/web/hardware-design/design.mjs) loads the current standard library, adds embedded commercial profiles and calls the existing portable snapshot writer. The same bytes feed the download and either editor. The sender checks the child window, origin and random token. Only the token enters the URL. The new Hardware Designer tab runs the normal file reader and opens the GPIO inventory. The original project stays in its own tab.

Physical components, signals, locks, USB assignments and processor identities live in the regular model. The snapshot includes the relevant GPIO subset for each processor. A profile can omit unrelated signals. The original choices and open work in `extensions.boardGuide` are historical notes. Editing the connections in Hardware Designer updates the real model independently. A lock records the documented wiring assumption. The operator must still confirm fit and function. User additions to the standard library are unnecessary.

The firmware reader recomputes the snapshot and propagates review findings. The saved firmware project retains the full hardware YAML. Firmware Designer currently needs an RP2040 or RP2350 primary. Processor family matches provide planning budgets only. The local browser rack and the native test image do not implement distributed playback or all peripheral drivers. Use the actual target definition and flash layout before considering an image. ESP32, Nordic, Teensy and Linux profiles are useful in Hardware Designer.

The existing [R9](../../configurator/web/designs/wired-r9.yaml) and [breadboard](../../firmware/breadboard-builds.md#tdm-and-memory) TDM maps are the only automatic pair assignments. The primary checkout's configurator ADRs 0008, 0017–0021 and 0024–0026 separate physical wiring, firmware allocation and rack placement. See the [transport contract](../../docs/firmware-research/08-tdm-peer-transport.md) for shared and segmented systems. Do not extrapolate R9 writer roles to XIAO or Zero banks. No selection drives a device or grants a slot.

## Build and replay

Use Python Markdown 3.11.5, Node 22, esbuild 0.28.2 and Playwright Chromium. From the repository root run

```sh
python3 labs/hardware-design/publish.py
node labs/hardware-design/bundle-stage.mjs
node labs/hardware-design/guide-check.mjs
(cd configurator && node --test tests/*.test.mjs)
DESIGNER_ORIGIN=http://127.0.0.1:8115 node labs/hardware-design/guide-browser.cjs
DESIGNER_ORIGIN=http://127.0.0.1:8115 node labs/hardware-design/wizard-browser.cjs
DESIGNER_ORIGIN=http://127.0.0.1:8115 node labs/hardware-design/stage-browser.cjs
node labs/hardware-design/apc-stage-browser.cjs
node labs/hardware-design/registers-browser.cjs
node labs/hardware-design/web-midi-browser.cjs
node labs/hardware-design/controller-pages.cjs
DEDICATED=1 node labs/hardware-design/controller-pages.cjs
```

Update product records in [publish.py](publish.py) along with the survey. The script refreshes HTML, CSV and the catalogue module from the English documents and [template](research.html). Serve the complete [web directory](../../configurator/web/) with its library and references. The browser test uses the two running lab origins on 8115 and 8103. Set the first URL to the host's lab interface when loopback is unavailable.

If processor IDs change, regenerate the Firmware Designer reader with the same model. The primary checkout supplies the existing reader entry point and build script. On this branch, using esbuild 0.28.2, the equivalent command from the repository root is

```sh
(cd configurator && esbuild --sourcefile=firmware-reader.mjs --bundle --platform=browser \
  --format=esm --external:node:* --minify \
  --outfile=../labs/apc-emulator/web/standard/designer/hardware.js \
  < /workspace/miniMIDI-v2/configurator/firmware-reader.mjs)
```

Run bundle-stage.mjs after changing the APC runtime, the MM2 adapter or the Virtual Rig router. Ship stage-standard.mjs, stage-registers.mjs, rig, controllers and webtracks including the complete pack and license. Deploy the guide directory, the Hardware Designer entry link and receiver in app.mjs, its hardware model and the corresponding Firmware Designer bundle together. Include designer/wizard-engine.html, wizard-engine.mjs, registers.js, register-panel.js and workshop.js in the APC service. Preserve the existing primary checkout's Firmware Designer button and handler. The 8103 service serves the APC lab checkout. Compare its served bundle to the generated file. An older reader can refuse a valid new board as a stale snapshot.

## Replay record · 1 January 2027

- The [register replay](registers-browser.cjs) rebuilt the Waveshare RP2350-USB-C rack at 108 BPM with eleven melodic choices, two registers, a separate MPK Kit and Room. Firmware Designer linked a 55,564-byte RP2350 group. The browser exercised Play A and B without recompiling. A second rack produced six distinct PCM results for Piano, Flute, both, Drive, Room and both inserts together. Releasing the last register produced silence. The test also covered a detached APC, the one-register limit and three viewport widths. Set `REGISTER_OUT` to an existing directory to save YAML and screenshots.
- The live instrument replay exercised all 50 direct links, touch gestures, strip, drum and step edits, audio capture, mute, focus loss and song reload. The APC replay exercised register routing and polyphony and rebuilt the C++ controller at 137 BPM. It retained the same panel, refused an invalid replacement and checked a silent bridge and five widths.
- Chromium exercised Web MIDI using isolated software ports. Two APC tabs shared LED feedback and held notes alongside a keyboard. The MPK and Web Tracks tabs fed the same running rack. The bridge delivered notes, CC, channel and poly pressure, pitch bend, program, song position and transport messages to the simulated Web MIDI output. The Web Tracks player received a channel 2 note and a macro, while the bridge analyser remained silent. Standalone Web Tracks loaded 16 projects, 128 patches and 64 samples. The original three-page Virtual Rig router test also passed against the shipped files.

- 45 commercial entries and 27 selectable features. The [model replay](guide-check.mjs) passed 895 cases including single boards, supported combinations, repeated modules, GPIO assertions and rejection of altered processor data.
- The [browser replay](guide-browser.cjs) passed at 320, 390, 768 and 1280 pixels on the live service origins. It checked the ESP32-S3 GPIO inventory and planner boundary, a fresh Hardware Designer session, both handoff paths and a WebAssembly rack replay. The saved firmware project retained the HAT profile and GPIOs. The existing Pico and Compute handoff regression passed on both portable versions.
- The configurator suite passed 73 tests with the private stack fixture skipped because HARDWARE_REPLAY was unset. The public route redirected to Labs sign-in. Authenticated proxy navigation was outside the local replay.
- The [wizard replay](wizard-browser.cjs) planned 64 sounds, 14 surfaces, 7 effects and 6 MIDI tools individually on Pico 2. The edited hardware, Piano and Flute choices, APC Mk2, P85 Wrap, Room and 112 BPM sequencer survived reopening and saving in Firmware Designer. WebAssembly produced audio and a MIDI-only bridge returned the selected note. The RP2350 and RP2040 test images were 133,632 and 72,192 bytes. The browser test checked UF2 headers and family IDs. It also checked the HAT subtotal and GPIO, module counts, R9 selection, ESP32-S3 rack-only transfer and responsive widths.
- No physical checks, device changes, orders or external design transfers. The scope was the hosted commercial finder, wizard and designer interoperability. R596 remains on hold.
