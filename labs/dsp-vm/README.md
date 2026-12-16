# miniMIDI DSP Lab

**Write assembly → hear the C++ render → capture a block → step through it → test your edit.**

## Run

From `labs/dsp-vm` with CMake, Ninja, Python 3, a C++20 compiler and Emscripten on PATH or in `/opt/emsdk`:

```sh
tools/web.sh
python3 -m http.server 8101 --bind 127.0.0.1 --directory dist
```

Open [the workbench](http://localhost:8101) or its [interactive guide](http://localhost:8101/guide.html). The workbench runs locally. No server-side DSP, MIDI router, Lua interpreter or board is required. Use localhost or HTTPS for the audio worklet and device permissions. **Play** enables audio. Use headphones at low volume before monitoring a microphone. **Stop** releases the input.

| Try | What to do |
|---|---|
| Play | Start **Twin pluck**, change Pitch, then Attack again. Try **Glass keys** for indexed interpolation or **Twin voices** for two calls to one scripted oscillator with different register ranges. |
| Process | Select **Tape echo** and the demo beat. Try a WAV loop or microphone. Compare dry/wet, bypass, waveform and spectrum. Record downloads stereo PCM16, capped at 60 seconds. |
| Route | Select **Stereo low-pass**. Open MIDI surface and move CC74. Cutoff is R12. Change its CC in the declaration, Apply and test the new mapping. Try **Ducking** with stereo input, **Robot voice** or **Overdrive**. |
| Inspect | Pick an instruction in Assembly, then open **Hex**. Mint marks the opcode. Follow a branch by clicking its target PC, or open **Full file** to inspect the exact .dvm bytes. The mnemonic links to a runnable example in the guide. |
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
python3 tools/render_check.py
node tests/guide.mjs         # requires tools/web.sh
node tests/parity.mjs        # requires tools/web.sh and tools/check.sh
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

- [Guide design notes and references](docs/guide-inspiration.md) · [Assembly quick reference](web/reference.txt) · [Example patches](examples/) · [VM interface](include/dsp/vm.hpp) · [Instruction definitions](include/dsp/ops.inc)
- [Machine, bounds and format](docs/machine.md) · [Decisions](docs/adr/) · [Measurements and limitations](docs/results.md) · [Original work](NOTICE.md)
- [Scope](SCOPE.md) · [Glossary](GLOSSARY.md) · [Original brief](BRIEF.md)

For a compile-only board check, run `tools/pico.sh` after the native matrix with the same phase width and an installed Pico SDK. It embeds the host-assembled pluck in a Fixed16 Pico and a Float32 Pico 2 Arm probe. Nothing is flashed. A board run, audio drivers, transport, full MIDI routing and multi-board timing remain separate.
