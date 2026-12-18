# Fixed-point arithmetic

> **Retired as an independent lab.** Preserved for reference. See the [active assignments](../README.md#experiments).

**Goal:** complete and extend the numerical library behind Jill's DSP work, retaining useful implementations and making its behavior easy to understand and reuse. Follow [shared guidance](../AGENTS.md).

## Original work

Read [src/dsp](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp), especially `fpm.h`, `findtype.h`, `types.h` and their consumers. [mod_DSP.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp) contains historical performance notes; [uti/explorations](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/explorations) contains numerical explorations. Reproduce useful results rather than assuming old numbers still apply.

## Full experiment

Develop the format/type model, signed and unsigned arithmetic, conversions, scaling, rounding, overflow behavior, multiplication and the unfinished division work into a coherent library. Support the formats useful to the original DSP and expand where justified. Preserve performance-oriented ideas where correct; explain tradeoffs and changes rather than replacing them with an unrelated arithmetic package by default.

The web workbench should explore formats and raw bits, operations, conversion chains, saturation/wrapping, numerical errors and performance comparisons. Include DSP-relevant examples, not just a single multiplication calculator.

Use reference comparisons, boundary cases and practical benchmarks across the supported operations. Choose the testing depth according to risk; a huge exhaustive suite is not a prerequisite for implementing missing capabilities. Deliver native/WASM usage, understandable examples and notes on wider intermediates, resource cost and Pico portability. Completion covers the numerical layer, not merely one verified format.
