# miniMIDI · USB device lab

**[miniMIDI Studio](STUDIO.md)** · **[Pico RP2040 UF2](artifacts/miniMIDI-studio-pico.uf2)** · **[Pico 2 RP2350 UF2](artifacts/miniMIDI-studio-pico2.uf2)** · [Listen to all six sets with live CPU traces](https://nevynit.github.io/miniMIDI-v2/studio/Studio.html) · [Measurements](artifacts/studio-results.json)

[**Try the musical previews**](https://ai.dweomyr.it/minimidi/usb-descriptors/) · Choose **Enable sound**, then play a preview or interact with the instruments. **Mute sound** cuts the browser output and leaves your edits alone. [Audio sources and web checks](web/SOUND.md)

**[R122 · Line up the beat](https://ai.dweomyr.it/minimidi/usb-descriptors/?take=811#hub)** · Try 192 measured click and rim pairs from two Picos. [Wired results](r122/README.md) · [Two computers](r122/TWO-HOSTS.md) · [R143 rehearsal and kit](r143/README.md).

**[R112 · Eight bars, one hub](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub)** · Hear Delta answer the band and compare four measured USB loads. [Timing and recovery](r112/README.md) · [Player integration](r112/PLAYER.md) · [38 runs](r112/results/runs.csv).

**[R102 · One chord, 55 lights](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub)** · Scrub 1,152 measured MIDI events through the wired black hub. Compare lamp traffic and CPU time, or replay eight bars locally. [Physical results](r102/README.md) · [R112 timing recipe](r102/R112.md).

**[R127 · Two players, one pulse](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub)** · Swap stereo lanes and hear the return. Run 40 simulated seconds with and without USB clock feedback. [Models, two native clients and the R122 recipe](r127/README.md).

**[R96 · Pull the keys mid-note](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub)** · Reconnect a two-cable APC simulator or overflow its input queue. Watch which notes survive and how all 55 lamps return. [Alpha host adapter and offline results](r96/README.md).

**[R88 · Studio + Solo](https://ai.dweomyr.it/minimidi/usb-descriptors/#solo)** · [Pico UF2](artifacts/miniMIDI-Studio-Solo-pico.uf2) · [Pico 2 UF2](artifacts/miniMIDI-Studio-Solo-pico2.uf2) · [Build sizes and recovery](r88/README.md)

Try the WASM keyboard online. For the firmware preview, hold BOOTSEL while connecting USB and copy the matching UF2. Open **STUDIO → START.HTM**, connect, save your work and choose **Switch to Solo**. After reboot, open **SOLO → START.HTM** for four voices, one mono recording channel and serial Lua. Tested offline. Physical USB and reboot checks are pending.

**[R84 · Studio reconnect](https://ai.dweomyr.it/minimidi/usb-descriptors/#sessions)** · Inspect three control disconnects while Glass Tide plays on A. [All 166,416 stereo frames matched](r84/README.md).

**[R45 · A note’s round trip](https://ai.dweomyr.it/minimidi/usb-descriptors/#timing)** · [APC keys → C → Studio Zero → digital return](r45/README.md). Compare idle and busy pads, note by note.

**[WeAct Studio · R80](https://ai.dweomyr.it/minimidi/usb-descriptors/#weact)** · **[Download kit](artifacts/miniMIDI-WeAct-Studio.zip)** · [16 MiB WeAct RP2350B UF2](artifacts/miniMIDI-WeAct-Studio.uf2) · [Uploader](r80/upload.py) · [Play and update](r80/README.md) · [Offline tests and build](r80/RESULTS.md)

**[R79 · Swap gear mid-song](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub)** · [Six changing USB hub replays](r79/README.md). Plug in devices, open individual streams and watch buffers return as gear leaves. Offline simulation.

**[R50 · Try the WeAct USB role selector](https://ai.dweomyr.it/minimidi/usb-descriptors/#roles)** · [RP2350 measurements and fixture checklist](r50/README.md). Four MIDI cables, silent stereo, serial recovery and a read-only drive. Physical hub tests pending.

**[R29 · Afterglow on three boards](https://ai.dweomyr.it/minimidi/usb-descriptors/#concert)** · Scrub the [browser-free concert](r29/README.md). Two minutes, six voices, a controller swap and 5,760,000 matching samples.

**[Studio as an external USB synth · R19](r19/README.md)** · C drove a second RP2040-Zero through a powered hub. Both stereo takes matched the local render with 4–5 ms of delay.

**[R08 · Six covers, one sequencer](r08/README.md)** · Lua prepares the set and exits. Sequencer runs its notes and cues. **Take over** freezes automation while you play. **Follow cues** rejoins at the next change.

**No board?** Save [the offline Studio page](artifacts/miniMIDI-Studio.html), open it in desktop Chrome or Edge and choose **Enable sound → ▶ Simulate Pico**. Edit any cover, save an `.mms` and reopen it in the simulator or on a Pico. The [public gallery](https://nevynit.github.io/miniMIDI-v2/studio/) may carry an earlier build.

Hold **BOOTSEL** as you plug in a stock Pico with a USB data cable. Release it and copy the matching UF2 to the boot drive. Open **STUDIO → START.HTM** in desktop Chrome or Edge. **Connect Pico → miniMIDI Studio → Listen**. Choose your PC speakers under **Play through**, click **Test speakers** for a low note on the left and a higher one on the right, then launch **Afterglow**. The pink cover starts a band on the board. Edit the score, synth, effects, routes and Lua while sharing a single connection.

Studio uses 1,455,140 bytes of flash on Pico and 1,441,864 bytes on Pico 2. Both images were build-checked. The browser tests used WASM and virtual audio devices. Hardware results refer to the earlier Pico build. The earlier demos below remain available.

**[Ensemble](ENSEMBLE.md)** · **[Pico RP2040](artifacts/miniMIDI-ensemble-pico.uf2)** · **[Pico 2 RP2350](artifacts/miniMIDI-ensemble-pico2.uf2)** · [First Light · audio and CPU tour](https://nevynit.github.io/miniMIDI-v2/studio/First-Light.html) · [MP3](artifacts/first-light.mp3) · [CPU measurements](artifacts/ensemble-results.json)

Hold **BOOTSEL** while plugging in a stock Pico with a USB data cable. Release it and copy the matching UF2 to the boot drive. After reconnect, open **ENSEMBLE → START.HTM** in desktop Chrome or Edge. **Connect Pico → miniMIDI Duet → Listen → Play First Light**. Use separate headphones. Edit the running eight-track groove, rewire it or load your own Fixed16 instrument. The original Pico passed hardware tests. Pico 2 was build-checked.

[**Duet**](DUET.md) · [Flash the combined synth + Lua demo](artifacts/miniMIDI-duet.uf2) · [Hear the board](artifacts/duet.wav) · [Download sources](artifacts/miniMIDI-duet.zip)

[APC knob guide](artifacts/APC-keys.pdf) · [APC patchbay offline + live](https://nevynit.github.io/miniMIDI-v2/studio/apc.html) · [**Standalone USB synth + headset**](USB-HOST.md) · [Pico host](artifacts/miniMIDI-host-pico.uf2) · [Pico 2 host](artifacts/miniMIDI-host-pico2.uf2) · [Startup cue](artifacts/host-startup.wav)

A standalone RP2040 USB device, Linux test tools and an offline-capable profile editor. One multichannel device carries two stereo pairs in each direction. Choose **1–6 bidirectional MIDI ports** independently of audio. The default stays at four.

[Download the DSP-VM kit](artifacts/dsp-vm-pico.zip) · [Plug in an engine](HANDOFF.md) · [Six-port studio UF2](artifacts/miniMIDI-rp2040-six.uf2) · [Six-port profile](artifacts/six.json)

```text
 Linux / DAW                Pico core 0                 Pico core 1
 Playback 1–2, 3–4  ─────► USB audio OUT ─── queue ───► 64-frame blocks
                    ◄───── Rate feedback                 48 kHz clock
 Capture  1–2, 3–4  ◄───── USB audio IN  ◄── queue ──── Keys + effects
 MIDI cables 1–6    ◄────► Echo + selection ──────────► Six voices
 Serial console     ◄────► Controls and measurements
 Test volume        ◄───── START.HTM + instructions
```

[Listen to the Pico](artifacts/demo.wav) · [Studio measurements](docs/studio.md) · [Studio firmware](artifacts/miniMIDI-rp2040-studio.uf2) · [Recovery](#recovery) · [Brief](BRIEF.md)

**Six voices, Robot voice and reverb** used 9.67% of core 0 and 55.23% of core 1 on average across three minutes of USB duplex traffic. The slowest block took 900 µs. The [earlier USB baseline](docs/measurements.md) used a timed synthetic load and [different firmware](artifacts/miniMIDI-rp2040-4x4.uf2).

## Flash and play offline

[Six-port playable firmware](artifacts/miniMIDI-play.uf2) · [Reusable Pico drive](pico-drive/README.md) · [Starter ZIP](artifacts/pico-drive.zip)

Open **MINIMIDI → START.HTM** in desktop Chrome or Edge. Choose **Connect Pico**, select the serial port, then **Enable audio** and grant capture access. Use headphones or monitor USB capture 1–2 in your DAW. Play A–K or tap **Play a chord**. Disconnect other serial clients first. No lab server is required.

The page sends notes over CDC into the same queue as USB MIDI. The selected port still accepts real MIDI. The CPU meters report changes between status packets. The 2×2 studio build offers a test tone. External builds route notes into the supplied engine, whose outputs depend on the patch.

The 384 KiB read-only volume occupies 17,563 bytes in flash on the six-port build. All 768 sectors matched a USB readback on the RP2040. The offline browser test used a serial bridge to the physical board and recorded a four-note chord through ALSA. The desktop device chooser and audio permission dialogs remain manual checks.

## Try it

Run from `labs/usb-descriptors` in the [lab environment](../environment/README.md).

```sh
make native web kit
python3 host/server.py
```

Open [the workbench](http://127.0.0.1:8111/). Docker forwards the port to host loopback. A remote browser needs a private tunnel to the host’s port 8111. Use `--offline` to disable hardware commands. The workbench runs without an internet connection.

1. **Connect Pico → Start & listen.** Play the keys with A–K or hold **Hold six notes**. Press **Play voice sample** and switch between Effects and Dry. The keyboard and sample travel over USB. The monitor adds browser and network buffering.
2. **Using a DAW?** Enable individual switches and monitor directly in the DAW. USB MIDI cable 1 plays Keys on capture 1–2. Choose any other cable in the menu. Send mono speech to playback 3 and record processed capture 3 or dry capture 4. Leave the browser monitor off when the DAW owns the device.
3. **Stop signals** silences the patch and **Disconnect** releases the browser session. **Results** lets you hear the recorded hardware even offline.

- **Profile** edits the product, MIDI port count, port labels and channel count. Inspect endpoint addresses, raw bytes and resource estimates. Save and reopen a JSON profile or export the generated header. Changes take effect after building and flashing.
- **Live bench** connects to the Pico through the Linux host. Switch on individual tones and press **Record 2 seconds**. Solo channels or download the WAV. Loopback maps playback 1–4 straight to capture 1–4. A selected tone replaces that channel. MIDI echo is independent.
- **Run test** checks returned audio samples and MIDI bytes while showing per-core load. The optional artificial load occupies 900 µs per 64-frame block. Disconnect stops the signals. Closing a tab alone can leave a test mode active.
- **Results** opens saved hardware measurements and tone recordings even with no board connected.

The Pico boots silent. Leave monitoring off during the automated loopback test. Its digital test pattern uses the full PCM range. Close other audio applications and disconnect the workbench before running CLI tests.

## Build and flash

Use C++20 for DSP and firmware, C++17 for the descriptor model, GNU Make, libasound2-dev, ALSA utilities, Python 3.11, CMake/Ninja, Arm GNU, Pico SDK 2.1.1 with TinyUSB, picotool 2.1.1, OpenOCD and Emscripten 3.1.64. Set `PICO_SDK_PATH`. The Makefile finds the lab’s Emscripten installation or uses `em++` on PATH. Only the Linux host tools require ALSA.

```sh
make test sanitize
make firmware
# To rebuild with saved names or a different channel count
make firmware PROFILE=artifacts/duo.json
make firmware PROFILE=artifacts/six.json
# To return to the tested default profile
make firmware
```

The same portable C++ model generates `build/profile.h`, `build/profile.json` and the browser export. `build/profile 4 "My device" Keys Pads Bass Lights` prints a custom profile. Use `build/profile --midi 6` for six bidirectional cables. Give ports distinct names. Each label and the product name accept 1–31 printable ASCII characters. Profiles saved before the port selector open with four cables. The 2×2 variant is available for comparison. The 6×6 model exposes the limiting budget and refuses firmware export.

**Earlier single-Pico procedure.** The helper and paths below assume the original rig. On the [current bench](../environment/BENCH.md#earlier-test-scripts) `3-1` is the probe. Do not use this deployment recipe there. Check the physical target, probe, ports and SWD before any flash. The helper is deliberately specific to the lab’s RP2040 target and debug probe. It checks probe identity and target flash ID, uses a generic 03h boot stage, and verifies the UF2 with picotool. It never writes the probe.

```sh
python3 host/deploy.py build/pico/mm_usb.uf2
python3 host/console.py status
python3 host/verify.py
```

The workbench can compare device and configuration bytes with Linux and show actual MIDI port names. The CLI equivalent on this bench is `build/profile --compare /sys/bus/usb/devices/3-1/descriptors`. String descriptors are a separate check. This is a lab identity, with no production VID/PID assignment.

## MIDI and DSP-VM on hardware

The [current six-port studio](artifacts/six-studio.json) passed a separate reset and duplex check. The [six-count sweep](artifacts/ports.json) checked USB descriptors and Linux port names, then exercised duplex audio and MIDI on all cables. All 17,472 messages returned in order and 1,264,656 frames matched. An [earlier five-port trial](artifacts/ports-warning.json) flagged a 2,001 µs USB callback gap with no data mismatch. To repeat the entire sweep on the dedicated bench run `python3 host/ports.py --flash`. It flashes six times and leaves the six-port studio installed.

[The handoff](HANDOFF.md) includes prebuilt engine images, an adapter for an external DSP-VM build and timed MIDI and WAV tests. Run `make kit` to bundle the lab sources, examples, tested images and results into `artifacts/dsp-vm-pico.zip`. Rebuilding a custom image leaves the bundled reference binaries intact.

## Replay the measurements

The studio demo uses the default 4×4 profile. To repeat the measured workload run `python3 host/studio.py --seconds 8 --combined 180`. The recording, preview and data go to `build/studio-results`. The following commands replay the separate USB baseline.

```sh
python3 host/capture.py --output build/tones.wav
python3 host/run.py --seconds 10 --period 48 --periods 32 --depth 3
python3 host/run.py --seconds 1800 --period 48 --periods 32 --depth 3 --load1 900 \
  --trace build/endurance.trace > build/endurance.json
python3 host/bench.py workloads
python3 host/bench.py latency
python3 host/bench.py loads
python3 host/run.py --seconds 120 --period 48 --periods 32 --depth 2 --load1 900 > build/low-latency.json
python3 host/verify.py --reset
python3 host/report.py
```

The runner exits 1 on a failed check, including a callback gap above 1.8 ms. Inspect the JSON for timing warnings and data errors separately. The overload sweep deliberately approaches failures. Each series stops at the first failed check. The reset test interrupts capture on the target, checks re-enumeration, verifies silence and replays duplex audio and MIDI. The report goes to `build/report`. The saved bench evidence in `artifacts/` stays intact. The optional browser tests use the lab’s Playwright environment with the server running.

```sh
/opt/browser-venv/bin/python tests/check_browser.py
# With exclusive access and the default profile
/opt/browser-venv/bin/python tests/check_browser.py --live
```

### Console shortcuts

`python3 host/console.py "tones 5" "tone 3 880" "echo 1" status` enables tones on channels 1 and 3, sets channel 3 to 880 Hz and enables MIDI echo. `python3 host/console.py quiet` silences tones and disables echo, loopback and artificial work.

| CDC line | Effect |
|---|---|
| `patch M C` | On 4×4, add 1 for Keys, 2 for Robot voice and 4 for reverb. C selects an available MIDI cable (1–6). Try `patch 7 1`. |
| `status` / `clear` | Read a JSON snapshot / reset measurement counters |
| `engine 0` / `engine 1` | On external engine builds, stop or arm all MIDI ports and the audio callback. |
| `tones M` | Channel bit mask, 0 for none and 15 for all four |
| `tone C HZ` | Pitch on a 1-based channel, 20–20000 Hz |
| `loop 0` / `loop 1` | Disable / enable bit-perfect digital loopback |
| `echo 0` / `echo 1` | Disable / enable same-cable MIDI echo |
| `depth N` | Set both queue priming thresholds in ms while stopped, 2–12 |
| `load A B S` | Extra µs on core 0 per ms and core 1 per block. S=1 divides core 0 work into ten slices. Expires after 15 seconds unless renewed. |

## Recovery

These steps apply only to the original single-Pico rig. See the [current setup](../environment/BENCH.md) for the three YDs.

1. Stop other bench sessions. Confirm the probe on 3-2 and the target on 3-1. The target’s serial is `5044187858B16B0C`. The probe serial is different.
2. Run `python3 host/deploy.py --reset`. It triggers a watchdog reset of both cores over SWD. A plain OpenOCD `reset run` left a spin lock held in testing. For a target that cannot enumerate, use `python3 host/deploy.py --recover artifacts/miniMIDI-rp2040-studio.uf2` after confirming the wiring. The helper looks up the RP2040 ROM’s USB boot routine through SWD. OpenOCD 0.12.0 could debug this board but did not recognize flash ID `0x184068`.
3. If necessary, manually enter BOOTSEL on the target and use the same helper. It selects the target’s current USB address and checks the flash ID before loading. Run `python3 host/verify.py` after recovery with the matching profile built.

## Implementation and limits

- [Signal timing, resource calculations and provenance](docs/design.md) explain the port of Jill’s original work, the feedback loop and the stream restart fix.
- The lab uses real fixed-point DSP, local buffers and an offline read-only demo drive. The timed artificial load remains available separately. Production integration, physical converters and TDM remain separate work.
- The hardware results apply to the tested Linux host and Pico. USB conformance, macOS and Windows support are unverified. Browser control requires the local Linux service. Firmware flashing remains an explicit host operation.
