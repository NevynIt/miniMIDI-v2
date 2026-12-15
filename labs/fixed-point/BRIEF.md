# Fixed-point arithmetic lab

**Status:** Brief only; no lab implementation or verification yet.  
**Owned directory:** `labs/fixed-point/`  
**Shared requirements:** [../AGENTS.md](../AGENTS.md)

## Objective

Recover the useful numerical ideas behind the old DSP code as a small, correct, portable C++ library. Make precision, rounding, range, and overflow observable before optimizing for the Pico. Compatibility with old source syntax is optional; undocumented arithmetic behavior is not.

## Legacy evidence and starting points

Baseline: original miniMIDI commit `0554c951f9e52ea1ed30e5dffdb40c7ba37192d5`.

- [fpm.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/fpm.h): width/start-bit/sign descriptors, conversions, shifts, multiplication, and an explicit division TODO. Audit descriptor argument ordering, signed operations, and narrowing rather than assuming these are correct.
- [findtype.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/findtype.h) and [types.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/types.h): type selection and DSP integration starting points.
- [mod_DSP.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp): historical generator benchmarks, not fresh measurements or proof of arithmetic correctness.

## Scope and boundaries

Define a compact fixed-point format model with signed/unsigned storage, scale, representable range, and explicit conversion rules. Support the common 8-, 16-, and 32-bit cases first. Specify rounding, saturation or wrapping, intermediate widths, division-by-zero behavior, and invalid formats. Broader widths are optional until their intermediate arithmetic and portability have a defensible implementation.

Provide conversion, addition, subtraction, multiplication, division, and scale changes under documented policies. A status-returning checked path may coexist with a bounded fast path. Do not silently rely on signed overflow, invalid shifts, implementation-specific bitfield layout, or desktop-only wide-integer extensions.

This lab owns arithmetic, not oscillators, filters, or a DSP graph. Keep it allocation-free and independently usable. Consumers may initially use their own reference arithmetic rather than depending on this lab.

## First working slice

Implement one signed 16-bit fractional format with conversion, multiply, and explicit overflow handling. Run the same golden vectors natively and in WASM. In the browser, let the user change operands and inspect raw bits, exact scaled value, result, and error. Add division and wider formats only after that end-to-end path is verified.

## Web workbench

Provide a format editor, arithmetic calculator, bit-level display, rounding/overflow policy switches, and sweeps plotting numerical error. Export a selected example as a replayable fixture. Show expected and actual results separately, including errors and saturations.

## Acceptance checks

- Known exact vectors for zero, one quantum, minimum, maximum, sign changes, and half-way rounding.
- Exhaustive small-width tests against an independent integer/rational oracle; seeded boundary-focused tests for larger widths.
- Mixed-format conversion, multiplication intermediate overflow, narrowing, excessive shift counts, division by zero, and minimum-value edge cases.
- Exact native/WASM agreement for integer results and serialized fixtures.
- Native sanitizer runs; no reliance on warning suppression to hide undefined operations.
- Benchmarks that separate arithmetic cost from UI/binding overhead and report compiler flags.

## Pico handoff and completion

Document which operations need wider intermediates, their code-size/runtime implications to be measured on target, and which formats are supported by the embedded profile. Do not extrapolate desktop timings into RP2040 cycle counts. Supply examples suitable for future DSP VM and synth consumers without integrating them. Complete the shared evidence and documentation requirements and explain which legacy optimizations remain justified.
