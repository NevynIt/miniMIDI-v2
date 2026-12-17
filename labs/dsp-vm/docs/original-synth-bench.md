# What miniMIDI’s RP2040 generator timings establish

**Keep the compiled operators available to patches.** Only the formant times were close. The [commit that added both columns](https://github.com/NevynIt/miniMIDI/commit/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb) predates [the introduction of `exec_asm.cpp`](https://github.com/NevynIt/miniMIDI/commit/6a8cf7e9e96e58f3a0b970cc480279581ce9c34e). The figures cannot establish how fast an equivalent DSP program runs.

## V4, 16-bit fixed point

Jill’s [archived results](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp#L21-L101) give mean microseconds per millisecond of mono audio. Divide the scriptable time by the plain V4 time for each ratio. These are historical figures. No new board run was made.

| Generator | V4 (µs) | V4 scriptable (µs) | Ratio |
|---|---:|---:|---:|
| Noise | 26.89 | 45.18 | 1.68× |
| Square | 8.19 | 57.77 | 7.05× |
| Sawtooth | 8.29 | 26.62 | 3.21× |
| Sine lookup | 8.54 | 29.37 | 3.44× |
| Five-component formant | 104.25 | 102.46 | 0.98× |

The [V4 harness][test] times 30 calls to [`fillBuffer`][fill] with local interrupts disabled during each call. Each call samples and advances one generator 48,000 times. At [48 kHz][audio], the reported value is total elapsed microseconds divided by 30,000. It averages long fills. It gives no worst-case time for a 48-frame callback or uncertainty on the 1.79 µs formant difference.

The [build][build] sets `FPM_WIDTH=16` for [samples and phase][types]. [Startup][main] requests [144 MHz][clock]. The result comment records neither measured clock nor compiler optimization flags. The [test inputs][test] use a 440 Hz increment request for pitched waves and normalize both gains and frequency ratios for the [C++ formant loop][formant].

## What “scriptable” meant

- At `9350cb3b`, the [plain and scriptable templates][templates] shared the C++ generator. The [scriptable wrapper][hooks] optionally ran instructions before and after sampling and advancement. Its [program pointers started empty][empty]. The [committed test][test] constructs only plain waves and never installs a program. Substituting `*_wave_s` alone would test empty hooks. The exact scriptable run cannot be reconstructed from that test.
- At `0554c951`, the [later wrapper][wrapper] routes calls through `exec::context`. Its [default instructions][default] request a sample or advance from wave zero. The [test still constructs plain waves][pinned]. Verify phase progression before timing a port. In the [old executor][adv], `*w++` increments the local pointer and leaves the wave state unchanged.

## What to reuse and compare

The separate [`mod_Synth` wrapper][synth] forwards notes and presets to [`pico_synth_ex`][port]. Its voice handling is outside this benchmark. Jill’s [USB audio test][usb] supplies a useful stereo reference combining harmonic and inharmonic generators, gain, envelopes and RBJ filters. It triggers envelopes on a timer. The [current lab benchmark](results.md#dispatch-and-cost) covers mono gain on a desktop.

The [six-voice test](voice-bench.md) compares matched C++ templates, scripted voices and combinations using the current engine. It checks samples and final state. Repeat with [overlapping notes, sustain and voice stealing](../../../firmware/modules/reference_synth/README.md) on the target with interrupts and audio I/O active. Record worst block time, missed deadlines and memory at each voice count.

[test]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/mod_DSP.cpp#L102-L178
[fill]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/wave_root.h#L70-L78
[audio]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/hwConfig.h#L73-L86
[build]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/CMakeLists.txt#L6-L14
[types]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/types.h#L6-L25
[main]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/miniMIDI.cpp#L17-L24
[clock]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/hwConfig.h#L40-L42
[formant]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/wave_logic_builtin.h#L169-L194
[templates]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/wave_logic_builtin.h#L5-L35
[hooks]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/wave_script_wave.h#L20-L80
[empty]: https://github.com/NevynIt/miniMIDI/blob/9350cb3be71f7dd2e174706a4ac3aa83169bf3eb/src/dsp/wave_script_wave.h#L270-L274
[wrapper]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_script_wave.h#L15-L47
[default]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L16-L38
[pinned]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp#L145-L180
[adv]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L1154-L1194
[synth]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.cpp#L13-L39
[port]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Synth.h#L4-L18
[usb]: https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp#L34-L100
