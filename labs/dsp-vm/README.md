# miniMIDI DSP-VM Lab

**[R159 portable rack](r159/README.md)** · Hold a native chord, switch to a VM voice and keep the old release. [C++ example](r159/example.cpp) · [Measured limits](r159/results/check.txt)

**[Open the DSP demos](https://ai.dweomyr.it/minimidi/dsp-vm/demos.html)** · [Listen to Undertow](https://ai.dweomyr.it/minimidi/dsp-vm/undertow.html) · [See the SD streaming limit](https://ai.dweomyr.it/minimidi/dsp-vm/streaming.html)

**[Try Pulse Reed](https://ai.dweomyr.it/minimidi/dsp-vm/pulse.html)** · Hold D minor and tap **K** or **H**. Let the kit change the tone without attacking another note. [R128 measurements](r128/README.md) · [Player preset](r128/HANDOFF.md).

**[Play Atlas](https://ai.dweomyr.it/minimidi/dsp-vm/atlas.html)** · Hold D minor, try Neon Brass and fill the pool. Release the chord and fill again to evict Felt Organ. [Compare 16 and 32 KiB reads](https://ai.dweomyr.it/minimidi/dsp-vm/atlas.html#alpha) · [R132 library](r132/README.md) · [R133 hardware results](r133/README.md) · [Player handoff](r133/HANDOFF.md).

**[Try Octave & Echo](https://ai.dweomyr.it/minimidi/dsp-vm/octave.html)** · Play the D minor chord, drop both returns, then try dropping both inputs. [Offline R9 results](r119/README.md) · [Worker callbacks and placement](r119/HANDOFF.md).

**[Play Reed Room](https://ai.dweomyr.it/minimidi/dsp-vm/reed.html)** · Hold **S F H** and strike the eight pads. Switch the simulated bank to flash while a chord rings. [APC Live integration and PCM checks](r99/README.md).

Sound starts off on your first visit. Choose **Enable sound**, then play a preview, a score or a key. Labs on the same site remember your choice and sync open tabs. **Mute sound** cuts browser output immediately. Pages never start playback on their own. If browser storage is blocked, the toggle still works on the current page. Recording and WAV export keep their original levels. Select the miniMIDI logo to return to the Labs index.

Try [One sweep, three controls](https://ai.dweomyr.it/minimidi/dsp-vm/sweep.html). Play **Score**, then **Add knob**. A short phrase follows the plotted colour, feedback and pan. The other views stretch tiny timing differences or compare the final settings after a jump.

In Undertow, press **Listen**, then **Show five edits** and **Listen** again. The cursor follows the same samples you can save as WAV.

The FM charts play the reference score at the selected voice count. Missed deadlines stay on the charts. Streaming uses the test cues with public Night Shift sounds. The opcode guide turns the before and after values into notes. Studio’s Pulse controls chord brightness through CC74. Runaway previews a repaired copy while the editor keeps the fault.

**[Play Night Shift](https://ai.dweomyr.it/minimidi/dsp-vm/night.html)** · Hold **Space**, play **S** on Soft Keys, then **2 · D** for Reed and **3 · H** for Halo. Try **Remove Chime.wav** while they ring. [R76 comparison and R55 replay](r76/README.md).

**[Share the bus](https://ai.dweomyr.it/minimidi/dsp-vm/capacity.html)** · Choose **A16 → A01** to trade places on the first stereo pair. [R70 assumptions and R62 replay](r70/README.md).

**[Play Soft Keys](https://ai.dweomyr.it/minimidi/dsp-vm/starter.html)** · Try **Two players → Listen**, then compare **8 × A4** on the shared sine and Duo ×8. [R64 costs and digital reference](r64/README.md) · [R55 replay](r64/HANDOFF.md).

**[Try the YD comparison](https://ai.dweomyr.it/minimidi/dsp-vm/starter.html#yd)** · Switch between 32 and 64 frames, then tap a timing bar to load its phrase. Eight Soft Keys voices peaked at 408 µs out of 667 µs on RP2040. [R82 measurements and R55 handoff](r82/README.md).

**[Make room for the VM](https://ai.dweomyr.it/minimidi/dsp-vm/pool.html)** · Try **Load VM → Compact → Load VM**. [R35 Arm replay and Studio budget](r35/README.md) · [R36 physical timings](r36/README.md) · [Compare on the chart](https://ai.dweomyr.it/minimidi/dsp-vm/pool.html#timing).

**[Glass to Wire](https://ai.dweomyr.it/minimidi/dsp-vm/native.html)** · Press **Listen → Load B → Swap to Wire**. Move **Wire bite**, then switch back. [R17 measurements and recovery](r17/README.md)

**[Change a sound mid-chord](https://ai.dweomyr.it/minimidi/dsp-vm/live-edits.html)** · Press **Listen → Stage both → Activate → Revert**. Play the four held chords below the editors to hear the gap. [R18 measurements and unified Studio handoff](r18/README.md)

**[Play the sampler](https://ai.dweomyr.it/minimidi/dsp-vm/sampler.html)** · [SoundFont and Decent Sampler](sampler/README.md) · [SD and USB measurements](sampler/RESULTS.md)

Try **Glass Bells** at velocity **79**, then **80**. Play the same key with **A** or tap **Play a phrase**. The C++ instrument selects a different WAV for the second strike.

**[R27 · Undertow](r27/README.md)** · Play Glass from the drum hits, feed the bass envelope to reverb and [follow five live edits](r27/results/patches.csv).

**[R22 · One FM instrument across three boards](spread/README.md)** · 48 voices on the RP2040 rig. Compare the single-board render, a missing player and the cost of checking each return.

**[R16 · One FM sound, five ways to play it](r16/README.md)** · 1 to 39 voices on one M33. [When flash stalls](r16/results/matrix.csv) · [Placement and native loading](r16/HANDOFF.md)

**[R33 · One RP2350, 36 FM voices](r33/README.md)** · See how much time 30 voices leave for other work and how to [return to BOOTSEL over USB](r33/RECOVERY.md).

**[R05 · One sweep, three controls](r05/README.md)** · Follow one Glasshouse curve through Glass, Echo and pan. [Bindings](r05/bindings.json) · [Timestamped trace](r05/results/trace.csv)

## Glass Tide · take over a six-voice FM performance

**[Play in your browser](https://nevynit.github.io/miniMIDI-v2/dsp-vm/tide.html)** · **[Download Pico · RP2040](artifacts/dsp-vm-tide-pico-rp2040.uf2)** · **[Download Pico 2 · RP2350](artifacts/dsp-vm-tide-pico2-rp2350.uf2)**

Choose **Play here**. Listen for a D major chord turning minor. Hold **A** to take over, then switch Major / Minor. Only the middle note moves.

For the board, hold **BOOTSEL** while connecting with a USB data cable. Copy the matching UF2 to the mounted drive to replace the firmware. The eight-bar score starts on USB connection. Monitor **miniMIDI Glass Tide** as a stereo 48 kHz input and disable MIDI thru. Open **MINIMIDI → START.HTM** to play. The browser can close while the board plays.

[Controls, assembly and tests](docs/glass-tide.md) · [Ensemble integration](ensemble/HANDOFF.md) · Rebuild both with `tools/boards.sh --tide`. Both targets passed build and drive checks. The browser and native renders matched sample for sample. Physical Glass Tide tests remain open.

## Explore Harmony

**[Play Harmony](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html?patch=harmony)** · [Sing a bass line](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html?patch=vocal) · [MIDI assembly](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html#midi) · [Tests and timings](docs/midi.md)

Hold **A** on your computer keyboard. C4 becomes D4, F♯4 and A4. Move **Minor** past 63 to change just the third. Click a note under the trace to find the instruction that played it.

## Put Harmony on a board

**[Download Pico · RP2040](artifacts/dsp-vm-pico-rp2040.uf2)** · **[Download Pico 2 · RP2350](artifacts/dsp-vm-pico2-rp2350.uf2)**

1. Hold **BOOTSEL** while connecting the stock board with a USB data cable. Copy the matching UF2 to the mounted drive. This replaces the existing firmware.
2. After restart, monitor **miniMIDI Harmony** as a stereo USB input at 48 kHz. Disable MIDI thru. Send C4 to its MIDI port or open **START.HTM** on the MINIMIDI drive in a browser with Web MIDI.
3. Listen for a chord and record the three returned notes. Sweep CC1 and release C4. The chimes ring out.

Rebuild both images from this directory with `tools/boards.sh`. It uses CMake, Ninja, a host C++20 compiler, Python 3, Arm GCC, the Pico SDK (`PICO_SDK_PATH`, default `/opt/pico-sdk`), picotool and the sibling USB descriptor lab. The script runs the [USB host test](tests/usb_harmony.cpp) and prints each UF2 target. Both images passed the build and target checks.

**[Real RP2040 results](docs/midi.md#harmony-on-the-rp2040)** · Running from SRAM, Harmony returned all 170 expected messages with zero missed audio deadlines in five takes. Four simultaneous keys generating ten attacks exceeded the time budget. Flash timing and physical Pico 2 tests remain open.

## Explore the workbench

[Studio](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html) runs audio programs, MIDI processors and mixed instruments in the same C++ VM. [Seven performances](docs/midi.md#play-the-seven-programs) show named inputs and outputs, a second keyboard, voice assignment, modulation and effects. The [patch bench](https://nevynit.github.io/miniMIDI-v2/dsp-vm/) edits one program with a separate one-block capture.

| Studio | Try this |
|---|---|
| Trace MIDI | In Harmony, add an attack breakpoint on 62 and select Debug. Press A. Review trace enables Back. Return to live restores the stop. |
| Play together | Open [Strum](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html?patch=strum). Hold a chord on keys and tap hits on a second controller. Listen plays a recorded example. |
| Listen | Open [Glass & Wire](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html?patch=duet) and press Listen. Scrub the six-voice chords on channel 1 and four-voice melody on channel 2. |
| Play | Open Glass ensemble. Connect MIDI, or press Play chord. Use Voices to change the limit, channel, input port and allocation policy. |
| Trace | Arm and play. Capture while listening, or Pause to stop the whole rack. Click an instruction, then Run to stop. Scrub or zoom a block to see the same registers and shared cells at every frame. |
| Explain | Open Orbit × Beacon. Break on writes to B2[0]. Find the last writer, then step across the write. Change Beacon R12 with Edit & fork and listen to both runs. |
| Wire | Combine packages in Library. In Streaming filter, choose a WAV or mic. In Twin pluck, CC71 controls 50 ms to 10 seconds. |

[Write a first patch](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html#assembly) · [Build a two-voice instrument](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html#instruments) · [Studio guide](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html#studio) · [Runtime and verification](docs/studio.md)

**[Hear Prism](https://nevynit.github.io/miniMIDI-v2/dsp-vm/guide.html#native)** · [Play the rack](https://nevynit.github.io/miniMIDI-v2/dsp-vm/studio.html?patch=prism) · [Duo bell](https://nevynit.github.io/miniMIDI-v2/dsp-vm/?patch=duobell) · [RP2040 timings](docs/prism.md) · [USB handoff](pico/usb/README.md)

[Pico experiment · Six FM voices on one DSP core](docs/fm-pico.md) · [Build the tests](tests/fm/README.md)

## Run

The web build generates the [demo gallery](http://localhost:8101/demos.html), instruments and interactive measurements together. It uses the checked-in traces for R05, R14, R16, R22 and R33. Undertow runs the R27 engine in WebAssembly. The R18 live editors compile and stage programs with the Studio loader in WebAssembly. Glass to Wire builds the R08 Studio worker with both the R18 edit path and R17 instrument slots. Keep Git revision `68a258cb8d29` available locally. Rebuilding needs neither hardware nor sample libraries.

From `labs/dsp-vm` with CMake, Ninja, Python 3, a C++20 compiler and Emscripten on PATH or in `/opt/emsdk`:

```sh
tools/web.sh
python3 -m http.server 8101 --bind 0.0.0.0 --directory dist
```

Run `node tests/demos.cjs http://localhost:8101/` against that server. In the Labs container use the server's container IP when the proxy is bound there. For a local preview of the public gallery, use `node tests/demos.cjs http://localhost:8000/dsp-vm/ ../`. Playwright checks every gallery link, the timing controls, muted playback and the five-edit WAV at phone and desktop widths.

Use `0.0.0.0` inside the Labs container and `127.0.0.1` for local development outside Docker. If the [host proxy](../environment/README.md#workbench-access) already serves `dist/`, run only `tools/web.sh` and check the updated page.

For a hosted build, serve the whole `dist/` directory, including `assets-<hash>/`. The HTML links to one build of the JavaScript, worklets, WASM, styles and examples together. Revalidate HTML on navigation. Versioned assets can be cached across visits.

Check the served pages with `node tests/sound.cjs http://localhost:8101/`. For a nested gallery preview use `node tests/sound.cjs http://localhost:8000/dsp-vm/ ../`. Chromium stays muted while checking the actual playback gates, rendered samples and menu links.

Open [the workbench](http://localhost:8101) or its [interactive guide](http://localhost:8101/guide.html). The workbench runs locally. No server-side DSP, Patchbay, Lua interpreter or board is required. Use localhost or HTTPS for the audio worklet and device permissions. Choose **Enable sound** and **Play** for live audio. Use headphones at low volume before monitoring a microphone. **Stop** releases the input.

| Try | What to do |
|---|---|
| Play | Start **Twin pluck**, change Pitch, then Attack again. Try **Glass keys** for indexed interpolation or **Twin voices** for two calls to one scripted oscillator with different register ranges. |
| Process | Select **Tape echo** and the demo beat. Try a WAV loop or microphone. Compare dry/wet, bypass, waveform and spectrum. Record downloads stereo PCM16, capped at 60 seconds. |
| Route | Select **Stereo low-pass**. Open MIDI surface and move CC74. Cutoff is R12. Change its CC in the declaration, Apply and test the new mapping. Try **Ducking** with stereo input, **Robot voice** or **Overdrive**. |
| Inspect | Pick an instruction in Assembly, then open **Hex**. Mint marks the opcode. Follow a branch by clicking its target PC, or open **Full file** to inspect the exact .dvm bytes. The mnemonic links to a runnable example in the guide. |
| Look up syntax | The [declaration reference](http://localhost:8101/guide.html#declarations) explains every field. Click a placeholder such as [phase](http://localhost:8101/guide.html#arg-phase) in any opcode to see accepted [operands](http://localhost:8101/guide.html#operands), an example and a common mistake. |
| Learn | In the [opcode guide](http://localhost:8101/guide.html#op-next), type a mnemonic or byte like `1D`. Step NEXT, then compare SAMPLE and ADV. Switch precision to see how rounding changes the result. |
| Debug | Play **Find the click**. Click `lit phase, 0` and set a breakpoint. Step to see the reset. Remove that instruction, Apply with Keep state, then Test edit on capture. Compare the captured and edited outputs. |
| Recover | Run **Runaway loop**. Inspect the flagged instruction and change `jmp loop` to `jnz x, loop`. Apply to restore processing. |
| Compare | Compare profiles assembles the active source in four separate WASM builds and measures channel 0 against Float64. The one-second renders use the demo, test tone, WAV or silence. Live microphone samples stay in the capture path. |

**Apply** or Ctrl/⌘ Enter validates a draft before replacing the playing program. Keep state transfers compatible named registers and writable buffers. Setup still runs on a replacement and can overwrite these values. Restart clears state. Changing numeric profiles stops playback. Program changes can cause audible discontinuities.

**Capture** freezes one live block including the input, pre-block registers, indirect selections, writable buffer history and lifecycle event. Controls are already in the register snapshot. **Rewind**, **Step** and **Run** operate on a separate VM. Without playback, Debug block uses a generated preview. Test edit compares a compatible active program against a capture at the same precision and channel layout. The signal-flow sketch follows the first frame after attack, up to 2,048 instructions. It groups operations and may omit later branches and feedback.

**Save as** offers editable draft source, compiled active program and a JSON session. The session includes the draft, active source, control values, selected mix, a frozen block and debugger position. It can contain microphone audio. It excludes device permissions and the full WAV input. Reopen with the same build and phase width. Session snapshots use host memory layout. Share .dsp or .dvm for portable exchange.

## PC and testing

```sh
tools/check.sh
build-FLOAT32/cli assemble examples/lowpass.dsp build-FLOAT32/filter.dvm
build-FLOAT32/cli disasm build-FLOAT32/filter.dvm
build-FLOAT32/cli render build-FLOAT32/filter.dvm build-FLOAT32/filter.wav 74 40
build-FLOAT32/bench
build-FIXED16/cli trace examples/harmony.rack 0 -1
build-FIXED16/midi_bench     # compare native, VM and split programs
python3 tools/render_check.py
node tests/guide.mjs         # requires tools/web.sh
node tests/studio.mjs        # use --measure for the checkpoint experiment
node tests/msp.mjs           # byte, PC, sample and occurrence parity with native C++
node tests/parity.mjs        # requires tools/web.sh and tools/check.sh
python3 tests/msp.py         # simulated MIDI receivers, breakpoint and trace edits
python3 tests/studio.py      # requires running server and Playwright Chromium
python3 tests/tutorial.py    # interactive lessons and editor links on mobile
python3 tests/phone.py       # cached assets, interrupted startup and first touch
python3 tests/browser.py     # requires running server and Playwright Chromium
```

CLI renders two seconds at 48 kHz with 220 Hz input for effects and optional CC number/value. The same program can be downloaded from the browser. The browser test uses simulated devices. In the shared lab environment run it with `/opt/browser-venv/bin/python`.

For one custom build, including the independent phase switch:

```sh
cmake -S . -B build-local -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DDSP_ARITHMETIC=FIXED -DDSP_PRECISION=16 -DDSP_PHASE_BITS=32 -DDSP_SANITIZE=ON
cmake --build build-local
ctest --test-dir build-local --output-on-failure
```

Use FIXED with 16 or 32, FLOAT with 32 or 64. Phase accepts 16 or 32 independently. The scripts default to 32-bit phase and accept `DSP_PHASE_BITS=16` in the environment. The sanitizer option is for native GCC/Clang.

## Integration

- [Trace and multi-patch design](docs/trace-scope.md) · [Instrument proposal](../../docs/firmware-research/10-voice-events.md) · [Six-voice benchmark](docs/voice-bench.md)
- [Guide design notes and references](docs/guide-inspiration.md) · [Assembly quick reference](web/reference.txt) · [Example patches](examples/) · [VM interface](include/dsp/vm.hpp) · [Instruction definitions](include/dsp/ops.inc)
- [Machine, bounds and format](docs/machine.md) · [Decisions](docs/adr/) · [Measurements and limitations](docs/results.md) · [Original work](NOTICE.md)
- [Scope](SCOPE.md) · [Glossary](GLOSSARY.md) · [Original brief](BRIEF.md)

For a compile-only board check, run `tools/pico.sh` after the native matrix with the same phase width and an installed Pico SDK. It embeds the host-assembled pluck and compiled six-voice ensemble in separate Fixed16 Pico and Float32 Pico 2 Arm probes. The separate [USB engine](pico/usb/README.md) runs an embedded rack on RP2040 and cross-builds for RP2350. TDM and multi-board timing remain open.
