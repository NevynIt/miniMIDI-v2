# Ensemble · First Light

**[Pico RP2040](artifacts/miniMIDI-ensemble-pico.uf2)** · **[Pico 2 RP2350](artifacts/miniMIDI-ensemble-pico2.uf2)** · [Audio and CPU tour](artifacts/First-Light.html) · [MP3](artifacts/first-light.mp3) · [Measured load](artifacts/ensemble-results.json)

## Play in a minute

1. Hold **BOOTSEL** while connecting a stock board with a USB data cable. Release it and copy **one** matching UF2 to the boot drive. This replaces the installed firmware. The board reconnects as **miniMIDI Duet**, with an **ENSEMBLE** read-only drive.
2. Open **START.HTM** from the drive in desktop Chrome or Edge. Click **Connect Pico**, choose **miniMIDI Duet**, then **Listen**. Allow capture and choose the Pico input and separate headphones. Start at low volume. You can also monitor the stereo recording input in a DAW at 48 kHz. Disable MIDI thru and avoid returning the monitor to the Pico.
3. Press **Play First Light**. Hear the kit, FM instruments and Lua sweep. Hit **Lift** or **Fill** for the next bar. Playing First Light replaces the current sequence and routes. A power cycle restores the factory programs.

| Open | Try it on the Pico |
| --- | --- |
| **SYNTH.HTM** | Select Reed → Ice bells → Load draft → Compile → Install in RAM. Hold **A D G** for three voices. Edit the assembly, recompile and compare the checksum. Enable Harmony and hold **A** while sweeping Minor to move just the third. |
| **SEQ.HTM** | Add a kick on step 3. Shape a hit, overdub a phrase, undo a take or chain scenes. Eight tracks share 256 rows, three slots per track and 16 recording passes. |
| **PATCH.HTM** | Try **Echo answers**. Hear dry synths on the left and the wet return on the right. Route track 7 to USB B to record its chord notes externally. Play computer audio into the Pico to use its echo, reverb or drive. |
| **LUA.HTM** | Stop all, then play **Tide**. Change the step from 152 to 110 and try a console snippet. Watch the board's Lua heap. |
| **APC.HTM** | Optional separate controller preview and live Web MIDI page. See KNOBS.PDF for relative encoder assignments. |

Use the navigation inside one tab to keep the serial connection and audio monitor. Each entry opens the same offline shell at a different editor. Keep BUILD.JS alongside the HTML if copying files. The browser assembles source, sends edits and can monitor USB capture. The **Pico** runs the score, Lua, MIDI insert, Patchbay, two Prism voices, three Reed voices, kit, mixer and effects. All audio DSP uses Fixed16. The sequencer keeps playing after the serial port closes. Closing the editor releases its held notes and ends serial Lua and browser monitoring. Use a DAW to keep listening.

**Changes live in RAM.** Save assembly drafts to your computer. Installing a patch stops the score and Lua, silences the output briefly, then validates and swaps the target on the board. A rejected image leaves the previous program installed. The three slots support bounded native sample chains and a MIDI insert. Use trusted demo programs. Arbitrary code can still exceed the board's execution or memory budget. [Limits and serial protocol](ensemble/INTEGRATION.md)

## Original Pico at 125 MHz

The 15-second stereo duplex run captured 48 kHz audio, played silence into the board, requested live status and score data four times per second, switched scenes and changed reverb to echo. All five synth voices were observed together. The board reported **zero** missed blocks, late USB transfers, buffer errors, MIDI drops, routing errors and engine faults across 11,251 blocks. Neither output clipped.

| Measured | Busy | Spare |
| --- | ---: | ---: |
| Core 0 · USB, timing, MIDI, Lua | 15.89% average | 84.11% average |
| Core 1 · Fixed16 audio | 65.47% average | 34.53% average |
| Slowest audio block | 1,286 µs | **47 µs** of 1,333 µs |

Check the slowest block and misses before adding work. New patches, dense MIDI bursts and other USB hosts can change the margin. The two cores have separate budgets. MIDI attack bursts are spread over adjacent audio blocks, at most two synth attacks or program changes per block. Connect a MIDI reader before routing to USB so its endpoint can drain.

The original Pico image occupies **1,207,708 bytes**. The Pico 2 Arm build occupies **1,192,364 bytes**. Both fit in 2 MiB. The larger UF2 download includes transport padding. Both embedded FAT12 images matched the 3,840 sectors read back from the original Pico. Only RP2040 was physically tested.

## Reproduce

From this lab directory, use C++20, Python 3.11, CMake, Ninja, Arm GCC, picotool and Pico SDK 2.1.1 with TinyUSB. Everything needed from the other labs is included.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
make ensemble
make test-ensemble
python3 tests/read_ensemble.py
python3 host/ensemble_kit.py
```

The two images land in `artifacts/`. The last two commands extract the offline pages into `build/ensemble-site/` and create `build/Ensemble-source.zip`. In the full checkout, `make serve` runs the workbench on port 8111. Open `ensemble/START.HTM` there over HTTPS or localhost. Directly opening the drive works without any server.

### Hardware checks

Use a freshly booted, idle Ensemble board. Tests replace volatile edits. The two bench commands marked below target the authorized lab RP2040 and its debug probe. Linux needs ALSA utilities, PyUSB, Playwright Chromium and FFmpeg for the recording tour.

```sh
python3 tests/read_ensemble.py --bench  # lab board, read and compare the entire MSC drive
python3 tests/midi_ensemble.py
python3 host/check_fx.py
python3 host/ensemble.py
python3 tests/check_ensemble.py
python3 host/ensemble_tour.py
python3 host/verify.py --reset         # full checkout, lab probe, reset during capture
```

The offline Chromium test bridges Web Serial to the real CDC port and feeds the monitor a one-second ALSA recording from the same Pico. It exercises step editing, routing, three held notes, all nine uploads, failed checksum recovery, Tide and narrow screens. Browser permission dialogs, the physical headphone output and an APC controller remain manual checks. The separate raw MIDI test closes the real serial port mid-note and verifies both cables, Harmony, transport continuity, overdub and undo. The tour in `artifacts/First-Light.html` replays a recorded take with quarter-second CPU readings and editor screenshots.


## Five performances

With all four sibling lab builds available, run `python3 host/showcase.py /workspace/labs` after creating the source ZIP. Run `python3 tests/check_showcase.py` with Playwright to check the extracted package offline. Open **START.html** in the extracted `build/miniMIDI-Showcase.zip` to audition the hardware take and the four desktop renders. Each performance has a pair of board downloads and a copy of the drive editor. Only Ensemble has been physically tested in this integration session.
