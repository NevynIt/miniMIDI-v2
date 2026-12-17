# Six voices, one sound, four rendering paths

**[Design decision](adr/0016-synthesis-in-patches.md).** The instrument in this comparison uses one [allocator](adr/0015-instrument-voices.md) and one patch. Other instruments can [handle input differently](adr/0027-let-instruments-interpret-their-inputs.md). Keep the patch programmable. Make a few compiled generators available for frequently repeated work. Keep the [synth lab](../../synth-engine/BRIEF.md) as a source of tested operators and reference sounds. The experiment gives no performance reason to carry a second MIDI, preset and voice management system into the firmware.

The [historical comparison](original-synth-bench.md) measured wave templates before the opcode executor appeared. This [new test](../tests/voice_bench.cpp) compares equivalent C++ templates and DSP assembly using today's primitives. It measures the cost of the rendering choices, without claiming to time the original binary.

## Matched renders

Each voice plays a sine or a five-partial tone through the same linear ADSR and gain. All six feed a mono mix. Each row renders 64 frames at 48 kHz. Times are median microseconds per block across seven runs, with minimum and maximum run averages in brackets. Lower is faster.

| Platform | Profile | Partials | C++ | C++ → VM | 3 + 3 | VM |
|---|---|---:|---:|---:|---:|---:|
| PC | Fixed16 | 1 | 0.594 [0.574–0.607] | 0.831 [0.825–0.861] | 5.759 [5.751–5.768] | 10.741 [10.722–10.755] |
| PC | Fixed16 | 5 | 1.068 [1.068–1.070] | 1.340 [1.336–1.355] | 12.609 [12.559–12.729] | 23.796 [23.727–23.987] |
| PC | Float32 | 1 | 0.622 [0.596–0.628] | 0.869 [0.827–0.933] | 5.625 [5.611–5.648] | 10.405 [10.383–10.454] |
| PC | Float32 | 5 | 1.002 [0.958–1.043] | 1.234 [1.212–1.285] | 12.328 [12.313–12.516] | 23.464 [23.448–23.630] |
| PC | Fixed32 | 1 | 0.675 [0.659–0.695] | 0.820 [0.796–0.854] | 5.597 [5.589–5.610] | 10.446 [10.422–10.472] |
| PC | Fixed32 | 5 | 1.241 [1.239–1.247] | 1.364 [1.360–1.388] | 12.348 [12.319–12.488] | 23.486 [23.331–23.715] |
| PC | Float64 | 1 | 0.619 [0.597–0.639] | 0.848 [0.833–0.900] | 5.788 [5.674–5.817] | 10.643 [10.523–10.695] |
| PC | Float64 | 5 | 1.033 [1.011–1.095] | 1.298 [1.290–1.325] | 12.438 [12.395–12.522] | 23.756 [23.651–24.211] |
| Chromium | Fixed16 | 1 | 0.977 [0.928–1.025] | 1.074 [1.074–1.123] | 6.836 [6.787–7.227] | 12.451 [12.354–12.646] |
| Chromium | Fixed16 | 5 | 2.734 [2.734–2.783] | 2.783 [2.783–2.832] | 15.234 [15.186–15.381] | 27.734 [27.637–28.760] |
| Chromium | Float32 | 1 | 0.635 [0.635–0.684] | 0.830 [0.781–0.928] | 6.348 [6.299–6.641] | 11.816 [11.670–11.914] |
| Chromium | Float32 | 5 | 1.123 [0.977–1.172] | 1.270 [1.172–1.318] | 14.502 [14.209–15.039] | 27.686 [27.637–28.613] |
| Chromium | Fixed32 | 1 | 1.025 [0.977–1.025] | 1.074 [1.025–1.123] | 6.641 [6.592–7.178] | 12.158 [12.158–12.207] |
| Chromium | Fixed32 | 5 | 3.223 [3.125–4.639] | 3.271 [3.223–4.834] | 15.527 [15.430–19.336] | 27.832 [27.686–43.164] |
| Chromium | Float64 | 1 | 0.684 [0.635–0.684] | 0.781 [0.781–0.879] | 6.396 [6.348–7.080] | 12.549 [12.500–12.744] |
| Chromium | Float64 | 5 | 1.025 [0.977–2.832] | 1.172 [1.123–1.221] | 14.160 [14.111–21.436] | 27.246 [27.246–27.393] |

- **C++** runs the entire render as compiled code.
- **C++ → VM** has six compiled generators write directly to a VM mixer's inputs. The mixer uses COPY, five MIX instructions, GAIN and RET.
- **3 + 3** alternates compiled and scripted voices, feeding that mixer.
- **VM** runs six sample programs, including envelope arithmetic and NEXT, through the same mixer. The current API requires one block copy per scripted voice. All voices have independent phases.

The five-partial score averaged 8,287.39 VM instructions per block in the last path, 4,147.60 in the split case and 8 with compiled voices. Counting VM instructions omits all the work inside an operator. This fixture exercises a complete compiled voice as the unit of reuse. It leaves open how much a smaller ADSR or oscillator operator alone saves, and how best to preserve per-sample interleaving when a patch modulates another.

## One held note and five idle voices

| Platform | Profile | VM with 6 running | VM with 1 running |
|---|---|---:|---:|
| PC | Fixed16 | 23.349 [23.254–23.451] | 4.251 [4.241–4.258] |
| PC | Float32 | 23.109 [23.003–23.471] | 4.159 [4.141–4.166] |
| PC | Fixed32 | 23.131 [22.907–23.293] | 4.178 [4.166–4.190] |
| PC | Float64 | 23.362 [23.166–23.724] | 4.222 [4.204–4.235] |
| Chromium | Fixed16 | 27.100 [27.100–27.148] | 4.883 [4.883–4.932] |
| Chromium | Float32 | 26.465 [26.416–26.514] | 4.639 [4.639–4.688] |
| Chromium | Fixed32 | 27.148 [27.148–27.344] | 4.932 [4.932–4.980] |
| Chromium | Float64 | 26.904 [26.855–26.904] | 4.688 [4.687–4.736] |

The five unused voices never take a note. They advance phase under zero gain when scheduled. Skipping them preserves the tested output, but changes their phase at a possible future attack. Allow a voice to declare when its tail and any shared writes have finished. Keep free-running oscillators, modulation and feedback active when their state matters.

## Pico feasibility

Both standalone benchmark images **cross-compiled only**. There was no connected board. At 48 kHz, each 64-frame block lasts 1,333.33 µs. Spending a whole core on the five-partial VM case gives a budget of `clock × 64 / 48,000 / 8,287.39` clocks per VM instruction.

| Arm build | Clock used for estimate | Available clocks per VM instruction | Machine instructions before the opcode handler |
|---|---:|---:|---:|
| [RP2040](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf) Fixed16 | 133 MHz | 21.4 | 57 |
| [RP2350](https://www.raspberrypi.com/products/rp2350/) Float32 | 150 MHz | 24.1 | 39 |

With an optimistic one machine instruction per clock, even the common prefix exceeds the budget. This is a warning about this interpreter and score. It does not measure board time or establish that a compiled voice meets the deadline. Arm GCC 12.2.1 Release builds call `VM::step` from `VM::run`. In the disassembly of `step`, count the normal path through the opcode range check, excluding fault returns. The inclusive offsets are 0x00–0x1e and 0x30–0x80 on Cortex-M0+, 0x00–0x1a and 0x28–0x82 on Cortex-M33. They exclude the operator, return and outer loop.

Each current Arm VM object occupies 8,752 bytes including program metadata, before dynamic allocations. Six plus the mixer use 61,264 bytes plus code, tables, audio and other allocations. Share immutable program information across voices where possible. Retain private registers and histories. The benchmark includes an assembler and two reference/output arrays, so its image size and heap use are unsuitable as product estimates.

## What was measured

- Engine revision `8bdc5b0`. AMD Ryzen AI MAX+ 395, Linux, GCC 12.2, Emscripten 3.1.64, Chromium 134.0.6998.35. Release builds, contraction off, 32-bit phase, fixed CPU affinity to logical CPU 9 for each process tree. Pre-run load averages 1.40, 0.79 and 0.45 on 32 logical CPUs, no CPU quota.
- Two warm-ups per path, then seven trials in rotating order. Each trial starts fresh and renders 2,048 blocks (131,072 samples). The six pitches are MIDI 48, 55, 60, 64, 67 and 71. Attacks are staggered by one block and repeat every 128 blocks. Release starts 112 blocks after attack. The primary timed region includes event selection, hooks, synthesis, copying, mixing and conversion to mono float. Assembly, setup, comparisons and reporting are outside it.
- Every path must match every reference output sample exactly within its build. A separate check verifies final phase and envelope state, including staggered release counters. A silent or non-finite reference, fault or mismatch aborts the run. Fixed16, Fixed32, Float32 and Float64 passed on PC and Chromium. The Float32 native sanitizer run also passed.
- Separate Fixed16 profiles of the full fixture found the bulk of time in the interpreter. Native gprof sampled about 80% in [VM::step](../src/vm.cpp) and 9% in VM::run. Chromium's CPU profiler with named WASM functions attributed 1,896 of 2,264 samples to VM::run. This includes checks, operand access and actual arithmetic. It does not isolate dispatch alone.
- These are offline render costs. No device I/O, audio worklet scheduling, tracing, allocation decisions, mid-block MIDI, pedal changes or steals are timed. Measure maximum block time, underruns and memory with those features on the target before choosing a supported polyphony.

## Reproduce

From the DSP lab, with the [usual build tools](../README.md) plus Python Playwright and its Chromium installation, run the following. Substitute an available CPU for 9 or omit the affinity prefix.

```sh
tools/check.sh
tools/web.sh
for mode in FIXED16 FLOAT32 FIXED32 FLOAT64; do
  cmake --build build-$mode --target voice_bench
  cmake --build build-wasm-$mode --target voice_bench
done
for mode in FIXED16 FLOAT32 FIXED32 FLOAT64; do
  taskset -c 9 build-$mode/voice_bench
done
taskset -c 9 python3 tests/voice_browser.py FIXED16 FLOAT32 FIXED32 FLOAT64
```

With Pico SDK and the Arm compiler installed, build the optional images below. They use 128 blocks per trial to limit the two audio vectors to 64 KiB total. They print via SDK stdio and use the hardware timer. The commands only compile and inspect the files.

```sh
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
tools/pico.sh
for board in pico pico2; do
  cmake --build build-$board --target voice_probe
  arm-none-eabi-objdump -Cd build-$board/voice_probe.elf | grep -A70 '<dsp::VM::step()>:$'
  arm-none-eabi-readelf --debug-dump=info build-$board/voice_probe.elf | grep -A1 'DW_AT_name .*: VM$' | head
done
```
