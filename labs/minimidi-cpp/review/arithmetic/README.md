# When should a mixer limit the sound?

Mix three contributions of +0.75, +0.75 and −0.75 in that order.
If you let the sum reach 1.5, the last voice brings it back to 0.75.
If you clip the running sum to 1, the last voice leaves just 0.25.
Changing to float alone cannot recover the lost peak.

For a new four-voice mixer that needs cancellation, keep the wider sum
until output. To reproduce a chain that clips after each addition, keep
that order and test it explicitly. These are isolated experiments. The
pilot's [Pcm::add](../../include/minimidi/windows.hpp) still widens two
signed 16-bit integers to a 32-bit sum and clips on each call. It does
no gain multiplication. Neither probe replaces that contract.

## Replay the comparison

From labs/minimidi-cpp/review/arithmetic on the offline Linux checkout run

```sh
source /tmp/minimidi-cpp/env
source /opt/emsdk/emsdk_env.sh
python3 replay.py
```

The script builds in a temporary child directory and removes it on exit.
It needs Python 3, GCC, Clang, GNU size, Arm GNU tools with libgcc,
Emscripten and Node. Look for the final line confirming numerical,
configuration and mixed-object checks. On failure check the compiler
versions in the run record `evidence/B03.md` and the failing
fixture before changing any expected result. The script prints sizes.
A compiler update can change those without changing the samples.

## What v1 actually selected

Credit to NevynIt (also recorded as nevynit) for
[miniMIDI v1 at 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src).
The following paths are relative to that commit, read locally from
/reference/miniMIDI. The probes are new code. No v1 sources were copied.

1. **Build and tables.** src/CMakeLists.txt lines 5–16, 50–64 and 142 set
   FPM_WIDTH to 16, pass it to dsp/genTables.py and define it for the
   target. src/dsp/genTables.py lines 33–54 construct an integer type
   from the width. The checked-in src/dsp/Tables_DSP.h line 36 names
   int16_t. Width 32 would request an integer table. The float table
   example at lines 65–68 is commented out.
2. **DSP units.** src/dsp/types.h lines 6–34 default to 16 and give
   signed SampleDescr and StateDescr a starting bit of 0. Phase is
   unsigned with starting bit −16. Coefficients start at −13. Level
   starts at −15. The separate flp_t alias is float. The closing
   assertion compares table and sample sizes only. WAVE_BUFFER_BITS
   sets a length exponent (10), independent of sample width.
3. **Arithmetic.** src/dsp/exec_asm.cpp lines 743–756 multiply samples
   by levels. src/dsp/fpm.h lines 56–60 and 81–109, 125–133 define a
   Q15 descriptor, shifts, conversion and widened multiplication.
   A named Q15 type does not establish a normalized sample convention
   throughout v1. The conversion shifts and casts without an explicit
   saturating clamp. Also check lines 9–18 and 37 before trusting
   frac_bits. The call passes sign_bits and start_bit in the opposite
   order to the declaration. Use the actual starting bit when tracing
   scale. This review makes no correction to v1.
4. **Audio transport.** src/hwConfig.h lines 217–232 set SAMPLE_TYPE
   to int16_t, alias sample_t, derive BITS_PER_SAMPLE and separately
   set SAMPLE_MIN, SAMPLE_MAX and SAMPLE_ZERO. At 48 kHz a 1 ms mono
   buffer holds 48 samples or 96 bytes. src/mod_USB_Audio.cpp lines
   283 and 336 use the width for stereo byte counts. src/mod_DSP.cpp
   line 125 uses sizeof(sample_t) for file writes. Changing the DSP
   width alone leaves those interfaces behind.

## Two choices for every build

The driver and kernel compile together with one sample format and one
output policy. Each input has four mono blocks of 32 frames and four
gains. Each output has 32 frames. There is no per-sample format dispatch.

| Choice | Signed fixed point (Q15) | Float32 (F32) |
|---|---|---|
| Sample and gain | signed 16-bit integer divided by 32,768 | binary32, finite inputs on the same grid |
| Product and sum | signed 64-bit integer in units of 2⁻³⁰ | binary32 multiply and add in source order |
| Store | round to nearest, ties away from zero, then clamp to −32768…32767 | clamp to −1…+1, retain float |
| Block / eight slots | 64 / 512 bytes | 128 / 1,024 bytes |
| Four blocks + gains + output | 328 bytes | 656 bytes |

The positive Q15 endpoint is 1 − 2⁻¹⁵. Two products of −1 times −1
already reach 2³¹ raw units. Four can reach 2³². Widen before multiplying
and keep enough space for the rounding bias. Signed division handles
negative ties without a negative shift. Float removes those scale and
rounding steps. It still rounds each operation. The tests disable fused
multiply-add and fast math. No policy for nonfinite input, denormals or
device conversion is inferred.

FINAL performs four products, four additions from zero and one store
decision per frame. EACH makes four store decisions and feeds each
saved sample into the next addition. Q15 must restore that sample to
product scale. Float needs no rescaling. These are source operations.
Optimization can remove or combine them. Storage above excludes stack,
alignment outside these structures, code and device buffers.

## Read the nine checks

[check.cpp](check.cpp) repeats each vector across all 32 frames.
[expected.txt](expected.txt) records exact output in units of 2⁻³⁰
for these inputs. Divide by 32,768 to get the table's units of one Q15
sample increment. The float output remains unquantized to the Q15 grid.

| Contributions or case | Q15 final | Q15 each | F32 final | F32 each |
|---|---:|---:|---:|---:|
| Half increment | 1 | 1 | 0.5 | 0.5 |
| Negative half | −1 | −1 | −0.5 | −0.5 |
| Four quarters of an increment | 1 | 0 | 1 | 1 |
| Four positive full scales | 32767 | 32767 | 32768 | 32768 |
| Four times −0.75 | −32768 | −32768 | −32768 | −32768 |
| +0.75, +0.75, −0.75 | 24576 | 8191 | 24576 | 8192 |
| +0.75, −0.75, +0.75 | 24576 | 24576 | 24576 | 24576 |
| Large opposite products around 1 raw unit | 0 | 0 | 0 | 0 |
| Same pair around 16383 raw units | 0 | 0 | 0.5 | 0.5 |

In the last two rows the outer products are ±32767² in raw product
units. The exact residual is the middle term. Binary32 loses the single
unit during addition and rounds 16383 to a residual of 16384. Q15 FINAL
retains the exact sum until the final rounding drops both residuals.
Equal outputs can hide different intermediate errors.

## Generated sizes in bytes

| Build | x86-64 object | WASM code / file | M0+ object / linked | M33 object / linked |
|---|---:|---:|---:|---:|
| Q15 FINAL | 178 | 179 / 379 | 204 / 296 | 156 / 156 |
| Q15 EACH | 187 | 187 / 386 | 208 / 300 | 192 / 192 |
| F32 FINAL | 152 | 152 / 352 | 120 / 2100 | 104 / 104 |
| F32 EACH | 152 | 154 / 353 | 120 / 2100 | 104 / 104 |

All builds use C++17 and -Os. GNU size reports text including read-only
sections. The Arm links use the kernel entry and libgcc without startup.
M0+ soft float pulls in addition, multiplication and comparison helpers.
Q15 pulls in long multiplication. Existing firmware might already share
those helpers. M33 uses the single-precision hardware floating-point
calling convention. WASM reports the code section payload and total
standalone module including its wrapper. The numerical driver runs in
a separate Node build. Compare within each column only. None of these
sizes measures cycles, latency, stack high-water marks or deadline margin.

## Before another agent compares a build

- Pin the source and verify each definition reaches both the generator
  and every translation unit. Regenerate tables in an isolated build
  when their width changes. Equal byte widths cannot prove equal units.
- Agree on sample representation, gain scale, saturation point, layout,
  calling convention and wire format before exchanging buffers. A C
  pointer can link while the callee reads twice the intended stride.
  Here the exported symbol encodes both choices. replay.py requires a
  link failure for a wrong format and for a wrong policy. It also checks
  missing and conflicting defines. This guard covers only this probe.
- Keep the same input order, reverse two voices and compare cancellation
  before choosing a policy. Report object and linked sizes together.
  A claim of faster processing needs measurements on the intended device with
  representative routing and load. This offline review ends at code
  generation for Arm.
