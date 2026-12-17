# Prism · assembly and compiled operators

[Studio instrument](../examples/prism.rack) · [Single-patch FM pair](../examples/duobell.dsp) · [USB integration](../pico/usb/README.md) · [Rebuild the benchmarks](../tests/fm/README.md)

The RP2040 bench used 125 MHz, 48 kHz, signed 16-bit samples and 32-bit phase. One DSP core has 1,333⅓ µs for 64 samples. All images ran in SRAM. These are measurements from this lab only. The Pico 2 USB engine builds for RP2350 Arm. Its hardware timings are still open.

## One voice with identical arithmetic

The assembly expands every operator using phase arithmetic, INTERP, levels, feedback history and mixing. The grouped version runs NATIVE, WRITE and RET for each sample in the ordinary VM. The direct reference calls the C++ routine inside a loop. All three use a 256-point sine with 24-bit interpolation weights and truncation. No USB, MIDI, voice allocation, filters or gain envelopes are running during this comparison.

Each time is a mean over 24 blocks of 64 samples. All samples and persistent registers at block boundaries matched the reference. The host checks also matched for 65,536 samples per routing.

| FM routing | Full assembly | Grouped NATIVE | Direct C++ | Assembly / NATIVE | Assembly / C++ |
|---|---:|---:|---:|---:|---:|
| 1 | 5,267.25 µs | 578.33 µs | 215.79 µs | 9.11× | 24.41× |
| 5 | 5,180.79 µs | 584.96 µs | 227.71 µs | 8.86× | 22.75× |
| 32 | 4,921.17 µs | 608.54 µs | 239.17 µs | 8.09× | 20.58× |

For FM5 the VM executes 3,074 instructions per block in assembly and 192 with the group call. That translates to 80.95, 9.14 and 3.56 µs per sample for the three paths respectively. The C++ column uses the direct reference measurement paired with the full assembly test. These are elapsed times including loop and output costs. The two VM columns include preparation and scheduling.

With the USB build's **15-bit weights and rounding** the single grouped FM5 voice averaged 478.46 µs. Direct C++ took 105.88 µs. At this setting each compiled algorithm still matched its corresponding C++ reference. Changing precision can change the audio.

## The full instrument under USB load

```asm
.group bell auto fm6
.group tone auto pole
.group env auto vca
sample:
  native fm5, x, bell
  native pole, x, tone
  native vca, x, env
  write 0, x
  ret
```

The excerpt shows the sample hook. The [complete patch](../examples/prism.rack) sets the levels and pitch, publishes an LFO in B2, reads note and velocity from B3, slews gain on attack and release, and mixes each voice into B1 in postblock. A master part controls volume. The three compiled calls can be reordered, replaced or removed in assembly.

A two-voice, 12-second USB score with 72 MIDI events ran once on the ordinary path and again with the grouped calls resolved at load time. The difference is in the scheduler. Both runs already use compiled FM, filter and VCA algorithms.

| Measured rack | Worst block | Missed deadlines |
|---|---:|---:|
| Prism · ordinary dispatch | 2,365 µs | 4,893 |
| Prism · resolved calls | 786 µs | 0 |
| Prism · resolved calls, 60 seconds, 360 events | 788 µs | 0 / 45,172 |
| Three voices · four-second stress test | 1,071 µs | 0 |
| Four voices · same stress test | 1,361 µs | 6 |

The stress test used six simultaneous held notes from different ports with oldest-voice stealing. Prism defaults to two voices for headroom. The [earlier six-voice test](fm-pico.md) used a specialized FM5 mixer with dedicated C++ controls and no per-voice filter. Its voice count does not predict the cost of this rack.

## How to mix components

- Allocate with `.group bell auto fm6`. Operators 1 through 6 each have a phase, step and level. The last three words are feedback, last and prior. `bell.op2.level` lands at base + 5. The assembler emits the numeric base, preserving field names as flat register metadata. Every voice owns its group. Disassembly expands it into named .index and .state fields.
- Swap fm5 for fm1 or fm32 to change routing. Use fm2 with its own six-register group to build individual pairs. The [routing reference](https://github.com/google/music-synthesizer-for-android/blob/master/app/src/main/jni/fm_core.cc#L29-L75) describes the operator connections. This patch supplies its own tuning, feedback scaling and dynamics.
- Use pole with memory and amount, or vca with gain, target, rise and fall. Both process the destination in place. The VM charges 50, 49, 46, 16, 5 and 6 work units for fm1, fm5, fm32, fm2, pole and vca respectively. The debugger sees every phase and history write in one step.
- A live fixed-point rack can resolve a sequence of one to four grouped calls on X followed by WRITE from X and RET. Every active sample hook must qualify. The scheduler checks the remaining work budget and event boundaries before running the remaining frames in voice order. Ordinary execution handles the rest. Debug stepping remains instruction by instruction. Tests compare output, state, steps and charge with the interpreter, including events inside a block.
