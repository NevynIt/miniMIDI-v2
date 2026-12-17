# Reproduce the FM comparison

This standalone experiment generates assembly for three six-operator FM routings and compares the lab’s VM output and persistent register state with a compiled routine. [Measurements and limitations](../../docs/fm-pico.md) include a separate experimental extension for dispatch overhead.

## Host

From the DSP-VM lab directory, build this target independently from the shipping workbench.

```sh
cmake -S tests/fm -B build-fm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-fm --target fm_compare cli
ctest --test-dir build-fm -R fm_parity --output-on-failure
build-fm/fm_compare build-fm
```

Open `build-fm/fm5.dsp`, `fm1.dsp` or `fm32.dsp` in a Fixed16 workbench with 32-bit phase. Each plays a continuous, fixed test tone. The first 21 registers match the fields in `registers.txt`. Each operator has a phase, a step and a level, followed by three feedback fields for the algorithm. The script also uses six scratch registers. The C++ test relocates the group to register 8 and checks sentinel words on both sides.

## Compare the grouped call

Add `-DFM_GROUP=ON -DDSP_FM_WEIGHT_BITS=24 -DDSP_FM_ROUND=OFF` to the CMake configure command for a three-instruction NATIVE, WRITE, RET test with the same arithmetic as the long script. Repeat with `-DFM_GROUP=ON -DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=ON` for the USB settings. Use separate build directories for each case. Use the same flags for the host and Arm builds. The generator expands the fm6 fields at R8 and preloads their initial values directly. This keeps setup instructions outside the measured interval.

## RP2040 parity test

With the Pico SDK path and Arm toolchain configured, build a RAM-only test using the host compiler above.

```sh
cmake -S tests/fm -B build-fm-pico -G Ninja -DFM_PICO=ON -DPICO_BOARD=pico \
  -DFM_CLI="$PWD/build-fm/dsp/cli" -DCMAKE_BUILD_TYPE=Release
cmake --build build-fm-pico --target fm_compare
arm-none-eabi-size build-fm-pico/fm_compare.elf
```

The program exposes a `results` array over SWD. Word 0 becomes `0x1234abcd` on completion. Word 1 gives the block count. The three rows at word 4 have seven words each, in order of algorithm ID, pass flag, total interpreter microseconds, total C++ microseconds, mismatch count, checksum and VM instruction count per block. The test allows the timer to run with the second core halted. Keep the target and debug probe roles separate as described in the [bench instructions](../../../environment/USB.md).

## Real USB audio

Use the USB descriptor lab’s six-port kit and the external engine in this directory. The supplied CMake fragment builds an SRAM-only engine with 32-bit phase, 15-bit weight, packed deltas and truncation by default. From the extracted kit root, set `FM` to the absolute path of this directory and run the following to enable rounding.

```sh
make native
make firmware ENGINE="$FM" PROFILE=artifacts/six.json
cmake -S firmware -B build/pico -DFM_BITS=15 -DFM_ROUND=ON -DFM_PACKED=ON
cmake --build build/pico
python3 "$FM/score.py" build/piece.json
```

On an assigned bench, load the RAM image using the RP2040 bootloader. The SDK reports an all-E serial number for this RAM build. The flash identity returns on a cold reboot. Use the updated USB kit’s RAM mode to recognise the temporary identity. With the engine running, use the unmodified host audio test.

```sh
python3 host/engine.py --events build/piece.json --seconds 60 --lane 3 --expect 1 2 3
```

One MIDI port controls one voice. CC20 selects 5, 1 or 32. CC74 controls modulation depth. Each 64-frame block receives note and control events before rendering. Output 1 and 2 carry the same synth mix. Output 3 and 4 carry the corresponding dry inputs. The instrument is a controlled load for measuring the kernels. This direct engine measures the arithmetic alone. For the main workbench and an actual programmable rack, use the [USB handoff](../../pico/usb/README.md).
