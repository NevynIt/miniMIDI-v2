# DSP-VM on a Pico · start here

```text
1–6 MIDI ports ───┐
48 kHz PCM16 ─────┴─► Pico core 0 ─► core 1 · your engine ─► USB capture ─► return.wav
                       USB + CDC     64 frames / 1,333 µs      counters ─► result.json
```

**Fastest test** · Flash [engine-keys.uf2](artifacts/engine-keys.uf2) to an RP2040 Pico. Use the target’s BOOTSEL drive or the dedicated lab helper below. Run from this directory on Linux with Python 3.11, ALSA utilities, and access to the board’s sound card and CDC serial device. Close the web monitor and DAW first.

```sh
python3 host/engine.py --test keys
```

Listen to `build/engine/return.wav` and check `build/engine/result.json`. This plays two chords across all six ports. Capture 1–2 carries Keys. Playback 3 feeds Robot voice and reverb on capture 3. Capture 4 carries the dry reference. The test checks both chords, release, sidebands, channel routing, event counts and timing. It ends in quiet mode.

## Three ready images

All three use [six ports and 4×4 audio](artifacts/six.json). Each runs the same [engine interface](src/engine.hpp). Match the image to the command.

| Firmware in `artifacts/` | Run `python3 host/engine.py` with | What to hear |
|---|---|---|
| `engine-keys.uf2` | `--test keys` | Fixed16 six-voice synth plus effects |
| `engine-reference.uf2` | `--test reference --port 6` | CC 7 controls input 1. Notes gate an 880 Hz test tone on output 2 |
| `engine-rack.uf2` | `--test rack` | Actual DSP-VM interpreter. CC 74 gates input 1 to stereo |

For manual testing, start with `python3 host/console.py "engine 1" clear`, use the USB MIDI ports and multichannel audio in your DAW, then run `python3 host/console.py status quiet`. The web bench also has **Start engine** and per-core meters. Disconnect it before scripted tests. All images boot silent.

## Plug in your update

Use Pico SDK 2.1.1 with TinyUSB, Arm GNU, picotool 2.1.1, a native C++20 compiler, Make, CMake 3.20+ and Ninja. Set `PICO_SDK_PATH`. Each command below builds `build/pico/mm_usb.uf2`. Flash it after building.

**Current DSP-VM source** · Point at the full DSP-VM lab containing its CMake project. The kit builds both its native package compiler and Arm runtime from that directory, without modifying it. Use a matching Fixed16 rack. Omit `RACK` for the supplied gain test.

```sh
make firmware PROFILE=artifacts/six.json DSP_VM=/path/to/labs/dsp-vm
make firmware PROFILE=artifacts/six.json DSP_VM=/path/to/labs/dsp-vm RACK=/path/to/new.rack
```

The [adapter](engine/rack/engine.cpp) passes port, channel, note on/off and CC to Rack. Notes with zero velocity release. A reset sends Panic at the next block. Parameters and delay history may persist in a rack until a reboot. The RP2040 linker keeps the VM and USB hot paths in RAM and package loading in flash. Large patches may exceed RAM or compute time. This adapter targets the lab’s Rack API and Fixed16 with 32-bit phase.

**Any C++ synth or DSP** · Copy [engine/reference](engine/reference). Replace `init`, `reset` and `process` in `engine.cpp`. Add sources or libraries to `mm_usb` in the optional `engine.cmake`. Remove the example’s copy-to-RAM setting for builds too large for SRAM.

```sh
cp -r engine/reference engine/mine
make firmware ENGINE=engine/mine PROFILE=artifacts/six.json
```

Core 1 calls `init` once on a 32 KiB stack and `reset` on arm, quiet or queue overflow. Each block has 64 interleaved frames, 2 or 4 lanes, silence for unavailable input and zeroed output. Return false on a processing fault to mute until re-armed. Keep allocation, locks and logging out of the callback. Core 0 queues up to 128 USB-MIDI packets. Each block receives up to 16 in order with a 1-based port, CIN and three bytes. Use CIN to interpret short messages. Events apply at block boundaries. Overflow counts as a drop and invalidates queued notes.

## Drive it

```sh
# Six-port MIDI sequence, no audio input. Require signal on capture 1 and 2.
python3 host/engine.py --events engine/chord.json --silence --expect 1 2 --out build/chords

# 48 kHz PCM16 speech on playback 3 plus the built-in MIDI pattern on port 2.
python3 host/engine.py --wav artifacts/phrase.wav --lane 3 --port 2 --seconds 5 --out build/speech
```

Edit [chord.json](engine/chord.json) for arbitrary channel messages, for example `{"ms":100,"port":2,"bytes":[144,60,96]}`. Use sorted times, 1-based ports and decimal bytes. An empty list skips MIDI. Host timing uses Linux scheduling and amidi, with no sample-accurate timestamp guarantee. WAV lanes start at `--lane`, with truncation or zero padding to `--seconds`. The recording includes one extra second total for startup and tail.

A failing check exits nonzero. Inspect per-lane peaks and RMS, MIDI counts, CPU averages and peaks, `maxProcessUs`, `maxBlockUs`, misses, queue errors and drops. The measured interval starts after duplex priming and ends before teardown. For custom patches the default checks cover transport and timing. Use `--expect` to require audio on specific outputs and inspect the WAV for musical correctness.

## Bench and profiles

The deployment and recovery commands here describe the earlier single-Pico setup. See the [current bench](../environment/BENCH.md#earlier-test-scripts) before any hardware work.

- Save JSON in the [workbench](http://127.0.0.1:8111/) or run `make native` and `build/profile --midi 3 >build/three.json`. Pass the path as `PROFILE`. Native USB verification also needs libasound2-dev. See [lab instructions](README.md) for running the web app.
- On the dedicated Linux bench only, `python3 host/deploy.py build/pico/mm_usb.uf2` checks the target and debug probe before flashing. The target is 3-1, serial `5044187858B16B0C`. Leave the probe on 3-2 untouched. On another Pico use its BOOTSEL drive.
- After building the matching profile, `make native` and `python3 host/verify.py` verify descriptors, silence, clock, loopback and every MIDI cable. Mute speakers during the full-scale test. On the dedicated bench `--reset` also interrupts capture. Restore the browser instrument with [the six-port studio image](artifacts/miniMIDI-rp2040-six.uf2).
- Rebuild the three examples with `ENGINE=engine/keys`, `ENGINE=engine/reference` or `DSP_VM=/path/to/labs/dsp-vm`. The [bundled DSP snapshot](dsp-vm/NOTICE.md) supports the specialized Keys path. The interpreter build takes the full external lab.

## Measured on RP2040 at 125 MHz

| Short USB duplex run | Core 0 avg | Core 1 avg | Worst block | Result |
|---|---:|---:|---:|---|
| [Signal test](artifacts/reference.json) | 9.56% | 6.43% | 86 µs | Pass |
| [Two six-note chords + effects](artifacts/keys.json) | 9.60% | 35.93% | 806 µs | Pass |
| [Interpreted gain rack](artifacts/rack.json) | 9.94% | 55.23% | 806 µs | Pass |
| [Interpreted keys.rack, single notes](artifacts/interpreted-keys.json) | 9.85% | 74.70% | 3,908 µs | Overload |

The last run reached 100% on the audio core and missed 537 deadlines. It includes silence, so the average hides overload while playing. Use the specialized Keys build for live playing. These are short functional checks. The [longer studio run](docs/studio.md) uses sustained chords and different firmware.
