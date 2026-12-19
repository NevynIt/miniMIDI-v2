# Play the library on A

This is the R12 fixture for the assigned RP2040 bench. It is an SRAM image with a UID supplied and verified by Probe Hub. Do not copy the resulting UF2 onto a retail board. There is no flash installer, USB mass storage or permanent card index in this test. The browser and the two existing stand-alone DSP demos work independently.

## Build offline

From `labs/dsp-vm` with `PICO_SDK_PATH`, Arm GCC and the toolchain in the [sampler guide](../README.md) available, run

```sh
bash sampler/build.sh
for build in pico live
do
  usb=OFF
  if [ "$build" = live ]; then usb=ON; fi
  cmake -G Ninja -B "build-sampler/$build" -S sampler/pico \
    -DPICO_BOARD=pico -DR12_USB="$usb" -DCMAKE_BUILD_TYPE=Release
  cmake --build "build-sampler/$build" -j8
  arm-none-eabi-size "build-sampler/$build/r12.elf"
done
```

The timing and digital builds each have 56 PCM slots by default. Change `-DR12_PAGES=40` for the smaller live profile. The SDK's FatFs is configured read-only in the build tree. Its only SPI data commands are reads. CMD18 uses CMD12 to end the transfer. No write path, local audio outputs or microphone acquisition are present.

## Physical session

Only the current exclusive operator on verified A can run these commands. Follow the [shared bench checks](../../../environment/BENCH.md) including power, identity, handback and stop conditions. Get the current operator assignment separately. Do not access the card from another machine while playing. The host needs Probe Hub's Python dependencies, OpenOCD, Arm tools and ALSA on the bench machine.

The fixture guards the probe lock, original workbench image and heartbeat, PIO and amplifier pads, slot pins, UID, media identity and read-only build. Each invocation leaves the original flash intact, disables its UART bridge and verifies the idle handback. An unexpected image or changed medium requires fresh identification. Ctrl-C interrupts a run. A local `/tmp/minimidi-r12.stop` marker suppresses new requests and ends the interactive loop at its next check.

```sh
export R12_SLOT=A PYTHONDONTWRITEBYTECODE=1
python3 sampler/pico/rig.py baseline
python3 sampler/pico/inventory.py
python3 sampler/pico/survey.py
```

Inspect the private inventory in `build-sampler`. Prepare a set in mMedia with the originals on the computer before moving the card to A. Use **Open folder** at `miniMIDI` or `Samples` and preserve that tree. For a ready, verified card, keep it attached to A and use the read-only metadata route below. Load a matching downloaded set directly from a local path with

```sh
python3 sampler/pico/live.py /absolute/path/to/miniMIDI-set.mmi --play
```

Once ready, open **miniMIDI Sampler** as a stereo 48 kHz USB audio input. The USB host clocks playback. Send MIDI to the same device. Try sustain, Program Change, CC91 at 127 to enable Ember and CC74 for heat, CC71 for tone and CC7 for level. Program numbers in a set start at zero. A single bank preset uses its original bank and number. No MIDI thru is needed. Stop with Ctrl-C.

## Reproduce the study

Use private, zero-based entries from the inventory. No fixed paths or copyrighted samples ship here. The real two-instrument test expects a single-preset stereo piano at program 0 and a loose XML preset with sibling WAVs at program 1. Its probe notes are 60 and 75. For other libraries adjust the test notes, program order and expected layer counts or use `--play`.

```sh
# Substitute local inventory entries for the shell variables.
python3 sampler/pico/metadata.py "$SF2" "$PRESET"
python3 sampler/tests/card_index.py
python3 sampler/pico/live.py --compare --improvise --stress
python3 sampler/pico/live.py --replay --improvise
python3 sampler/pico/music.py > build-sampler/music.log
python3 sampler/pico/bursts.py > build-sampler/bursts.log
python3 sampler/tests/summary.py build-sampler/music.log
```

The metadata bridge reads XML, RIFF metadata and measured source fingerprints. The Python Playwright tests run mMedia's actual indexer on those bounded ranges. Set `MMEDIA` to the matching mMedia lab if needed. The SDK fixture validates the completed index again against every original. Keep all identifiers, relative paths and metadata in the ignored local build tree. USB tests use an anonymous temporary file for five seconds of the board's PCM and ten seconds per improvisation. They neither record from other devices nor play through speakers.

- `--compare` sends the same unannounced notes over USB at four source budgets. The seed belongs to the host. `--improvise` generates fresh isolated and overlapping notes after activation. `--stress` adds four passages with overlap. Use `R12_SEED` to replay an improvisation. `--replay` exercises five earlier overlapping passages. `--fast-verify` enables multi-block reads during file validation too.
- `bursts.py` alternates CMD17 and CMD18 with the same set. `tests/costs.py LOG 1 2` prints only page times in microseconds for two keys with CMD18. The anonymized sequence at `tests/page-us.txt` comes from this test. `bash sampler/check.sh build-sampler/bank2.mmi` replays that timing distribution in the host cache model.
- `split.py "$BANK"` inspects a fragmented GM bank and reads its bounded metadata. Run `tests/edges.py` with Playwright, then `pico/cross.py` for matching PCM at real boundaries. The additional `pico/suite.py` and `pico/band.py` tests require drum kit 128/0, organ 0/16 and piano 0/0. Paths here are relative to `sampler/`. `band.py` includes the whole directory of 87 regions in the measured test, including the boundary probes.
- `prepare.py` retains a known-cue comparison. It is not part of live instrument activation.

The timing command takes program index, key, key count, 64-frame block count, flags and PCM slot count. Flags 1, 2 and 4 request direct sectors, warm starts and Ember. Flag 8 runs the pedal/program test, 16 shortens read-ahead, 32 restricts the benchmark to a known cue, 64 runs the drum beat, 128 covers all starts, 256 limits the timing build to six layers and 512 adds 12 dB of headroom. Times are microseconds. A nonzero `gaps` means at least one layer lacked source data. `late` counts missed render deadlines independently. `steals` counts retired layers.
