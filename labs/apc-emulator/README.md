# APC Key 25 mk2 for the browser

[APC Live · C++ simulator and USB](https://ai.dweomyr.it/minimidi/apc-emulator/standard/usb/) · [Pico RP2040 UF2](artifacts/APC-Standard-pico.uf2) · [Pico 2 RP2350 UF2](artifacts/APC-Standard-pico2.uf2) · [R590 results and builds](../../configurator/evidence/native-cycle/apc.md)

Choose **Enable sound → Hold chord** and turn off one register in row 2. Try Play B and choose the function in the last row. Use **Connect APC** for a real Key 25 mk2. To run on a stock Pico, hold BOOTSEL while connecting it and copy the matching UF2 to the mounted drive. This replaces the existing firmware. Choose **Connect Pico** in the browser. The chip generates PCM and lights. The computer bridges the two USB devices and plays the stream.

[Direct USB Host for Pico](artifacts/APC-Host-pico.uf2) · [Direct USB Host for Pico 2](artifacts/APC-Host-pico2.uf2) · [Connection guide and source archive](usb-host/README.md)

These separate host builds run without a browser. Use powered host equipment for the APC. Shift + Stop All toggles Classic and Standard. The controller has no speaker. Use the Device builds above to hear the internal synths. USB Host passed builds and software tests. The physical board tests used the Device images and simulator events.

**R157 · [Play APC Live duet](https://ai.dweomyr.it/minimidi/apc-emulator/shared/)** · [Portable controller and R164 handoff](r157/README.md). The four-row Steps page follows playback. Two independent pages share one performance. Switch scenes, edit a part and disconnect either controller while playing.

**[Play APC Live](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/)** · [Play the four drum velocities](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#pads) · [Try octave and velocity brightness](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#brightness) · [Try note colours](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#notes) · [Try drum colours](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/?v=13#kit) · [Offline web player](https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/APC-Live.html) · [Controls and setup](performance/README.md)

**R136 · [USB library on Alpha](https://ai.dweomyr.it/minimidi/apc-emulator/r135/#r136)** · [Play card and measured limits](r136/README.md) · [WeAct UF2](artifacts/APC-Live-R136-weact_r80.uf2). Alpha browsed and played original SoundFont and Decent Sampler instruments directly from USB. The web rehearsal uses the separate R135 examples.

**R135 · [Play the instrument library](https://ai.dweomyr.it/minimidi/apc-emulator/r135/)** · [OLED play card, build and R136 adapter](r135/README.md) · [MIDI replay](web/r135/replay.json). Hold Reed, load Halo and try a fresh note over the ringing chord. Browse 384 presets or play the Pocket kit. The browser and WeAct builds use lab fixtures. This round ran offline.

**R105 · [Alpha play card and lab results](https://ai.dweomyr.it/minimidi/apc-emulator/r101/#r105)** · [Installed digital UF2](artifacts/APC-Live-R105-weact_r80.uf2) · [Rebuild and evidence](r105/README.md). Native stereo on WeAct with a four-note reply from the installed Halo104 worker. Use R105 for the R95 profile. The original R101 missed the deadline on Alpha.

**R101 · [Eight bars on Alpha](https://ai.dweomyr.it/minimidi/apc-emulator/r101/)** · [R95-gated WeAct UF2](artifacts/APC-Live-R101-weact_r80.uf2) · [Build, checks and operator card](r101/README.md). Choose **Enable sound**, then **Rehearse 16 s**. Compare the flash kit and Reed with **Synth only**. The browser runs the same 48-frame C++ player. This image was verified offline. R9 local I²S, SD and the PIO host stay disabled.

Earlier standalone firmware previews, **keep off R9** · [WeAct RP2350B](artifacts/APC-Live-weact_r80.uf2) · [Pico 2](artifacts/APC-Live-pico2.uf2) · [Pico](artifacts/APC-Live-pico.uf2). Cross-compiled and checked offline. The replacement hardware has not been commissioned.

**R85 · [Try Files under sustain](https://ai.dweomyr.it/minimidi/apc-emulator/r85.html)** · [Silent controller results](r85/README.md) · [R61 replay](web/r85/replay.json). Compare three shortcuts and try a name collision in RAM.

Open [the MIDI monitor](web/index.html) directly, or open [two independent controllers](example.html) side by side. Keep the files together. Both examples work offline. To take just **one HTML file**, run `make standalone` here and open `build/APC-Key-25.html`. Its **Get component** button saves the reusable script.

Hold **Q E T** for a C major chord. The monitor shows raw bytes, newest first. Release the keys, clear the LEDs and send `96 00 15` to light the bottom-left pad green. **Test corners** plays the [ten-second comparison](fixtures/corners.json). The controller component itself still sends MIDI only.

Sound defaults to off. **Enable sound** and **Mute sound** save `on` or `off` under `minimidi.sound` in localStorage. Labs on the same origin share this choice across tabs. With sound enabled, a new page waits for your first interaction. Muting cuts held and queued notes immediately. If storage is blocked, the toggle still works for the current page.

[Two controllers](https://ai.dweomyr.it/minimidi/apc-emulator/pair.html) and the monitor use a local keyboard and short pentatonic pad tones. Files under sustain follows the simulator’s accepted notes, pedal and drum hits. File commands and LED tests stay silent. The stock surfaces, chooser, Night 8 and [three views of Reed](https://ai.dweomyr.it/minimidi/apc-emulator/r94/) play the actual 48 kHz render. Reed’s Run replay plays the joined samples at their original speed while the visual guide advances slowly.

## Play miniMIDI with APC Surfaces

**[Play Night 8 on the virtual APC](https://ai.dweomyr.it/minimidi/apc-emulator/set.html)**. Enable sound and try **Hear all 32**, split the keys, launch a break and save your own version. [R78](r78/README.md) runs the shared sampler, transport and a simulated FAT16 card. Run `make sampled` to take `build/APC-Night-8.html` offline. The page includes a printable control card and [R61 replay](web/set/r61.json).

**[Compare the R68 page shortcuts](https://ai.dweomyr.it/minimidi/apc-emulator/map.html?build=r68-2)** on the same virtual APC. Try Shift + Sustain, then Shift + Select while holding a note under sustain. The [control map and replay instructions](r68/README.md) cover the ten destinations, the drum blocks, the 40-position test and the recommendation for R61. Run `make surfaces` to take `build/APC-Chooser.html` offline.

**[Files & naming](https://ai.dweomyr.it/minimidi/apc-emulator/surfaces.html#files)** opens the [R66 rehearsal](r66/README.md). Type JAZZ 90 on the pads and check the simulated OLED. OK previews. A separate track button confirms. The directory resets on reload. Download the [synthetic R61 replay](web/surfaces/r66.json) or open `build/APC-Files.html` after `make surfaces`.

The [separate surfaces workbench](surfaces/README.md) connects this controller to the stock Patchbay, Sequencer and mixer. Use `make surfaces` to create `build/APC-Surfaces.html`. Choose **Enable sound**, press **Play**, then change pages with the five scene buttons. Shift + scene 2 swaps Steps and Lanes during playback. [Write a page or integrate a host](surfaces/INTEGRATION.md).

## Physical APC comparison

The [R20 results](hardware/README.md) cover all 40 pad positions, two MIDI cables, the six layouts and a separate, attended speaker and recording trial. For portable pad feedback, use palette Note On with color zero to clear. **K8** now adjusts Main on every page. **Shift + K8** changes tempo in Steps and Lanes. Run `make check-traces` to compare the saved measurements offline.

## Embed

Copy [apc-key-25.js](web/apc-key-25.js) beside an HTML file. The classic script defines a custom element with its own styles. There are no imports or other required files.

```html
<script src="./apc-key-25.js"></script>
<apc-key-25 id="keys"></apc-key-25>
<script>
  const device = document.querySelector("#keys")
  device.ports = { keybed: "left.keys", panel: "left.panel", feedback: "left.lights" }
  device.addEventListener("midioutput", ({ detail }) => {
    console.log(detail.portId, detail.cable, detail.bytes, detail.time)
  })
  device.receive("left.lights", [0x96, 0, 0x15])
</script>
```

| Member | Contract |
| --- | --- |
| `ports` | Defaults to `{keybed: 0, panel: 1, feedback: 1}`. Assign all three IDs together. Use nonempty strings or nonnegative safe integers. The two output IDs must differ. Changing them first releases held controls through the old IDs. Changing feedback clears the old lights. |
| `midioutput` | Listen on the element. Synchronous, non-bubbling events carry frozen `detail` with the original `portId`, logical `cable` (0 or 1), a three-byte array and `time` in milliseconds from `performance.timeOrigin + performance.now()`. This timestamps browser dispatch. |
| `receive(portId, bytes)` | Immediate LED input. Accepts an array or Uint8Array of complete triplets, one supported RGB SysEx or an enabled clock message. Returns true on success. A wrong ID (including type) or malformed batch returns false without changing LEDs. Feedback emits no output. |
| `led(note)`, `clearLeds()` | Inspect a frozen light description or null when off. Clear also cancels all animations. Rewriting an identical light keeps its phase. |
| `velocity`, `octave` | Set key attack velocity from 1 through 127, default 96. Read the current octave offset. The octave buttons change it locally. |
| `externalClock` | False uses a 120 BPM preview. Set true and supply MIDI Clock to step the lights. See [message details](PROTOCOL.md). |
| `releaseAll()` | End outstanding presses once. Removal also clears the LEDs and detaches document and window listeners. |

Click or Tab into a controller to play it. Only the focused instance takes keyboard shortcuts. The embedding host chooses initial focus. Key legends use physical US key positions. Hold Shift with other controls. Tab reaches the panel, arrows navigate pads or turn knobs, and Space or Enter operates a focused button. Drag knobs vertically or click for one forward step. Hold both octave controls to reset, including via **[** and **]**. Escape releases all held controls. Losing focus, hiding the page and cancelling a touch also retire held inputs. A note keeps its original pitch through transposition. Two fingers or a finger and a shortcut on one control share a single press until the last release.

## Reproduce R09

Run inside `labs/apc-emulator/`. Python 3 builds the optional single file and serves the demo. Only tests need Node.js and Playwright with Chromium. The Labs image provides them. On another machine use `npm install --no-save --package-lock=false playwright@1.51.0` and `npx playwright install chromium` first.

```sh
make check
make serve
```

`make serve` exposes only [web/](web/) on `0.0.0.0:8103` for the host at `/minimidi/apc-emulator/`. Its wrapper supplies the Labs link. The [existing Studio example](../usb-descriptors/artifacts/apc.html) stays separate.

For all web previews run `make standalone surfaces sampled` and `node tests/preview.cjs` with the lab host running. Set `APC_LIVE_URL` to the lab origin with a trailing slash to exercise a specific host. The test samples Web Audio in muted Chromium and checks reloads, cross-tab toggles, blocked storage, immediate disconnection, the Reed checksum and both ways back to the menu. It also runs the repository gallery link transforms on the seven pages in temporary storage.

[Browser checks](tests/browser.cjs) passed on Linux with Node 22.24.0, Playwright 1.51.0 and Chromium 134.0.6998.35. They cover all controls, four concurrent browser touch points across two devices, custom port identities, cancellation, focus and removal, offline download, exact MIDI fixtures, malformed input, all 128 palette indices and 16 RGB behaviors. The checks use real browser input with CDP touch injection, simulated lifecycle events and a local proxy stub for the index link. The page and assets also matched over the container network. The authenticated public edge was not exercised.

The R09 measurement is browser-only. No board, audio, memory profile or physical timing is simulated. The example log keeps 128 events. [Protocol, evidence and limitations](PROTOCOL.md) describe what still needs comparison.

Adapted from [NevynIt's GridPico Web APC](https://github.com/NevynIt/gridpico/tree/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/web/apc) under the [MIT notice](GRIDPICO-LICENSE), included in the script as well.

### Key lights

In [APC Live](web/live/index.html), Alpha and the Library, open 32 steps and select Reed. D is yellow in every octave. Choose Kit to follow the current drum roles instead. MIDI, Guest and USB follow their respective connections, with stripes for layers. Unmapped and out-of-range keys stay dark. Lights never emit MIDI. Earlier experiments use the routing or split where available and pitch colours otherwise. Run tests/key-lights.py with Playwright against the running workbench.

[P85 Wrap](web/p85-wrap/index.html) is a first incremental panel shared with [Pocket](web/pocket/index.html). Its dedicated lab owns the gesture layer. The strip is a visual preview only.
