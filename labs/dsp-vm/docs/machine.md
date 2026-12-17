# The DSP machine

See [Studio](studio.md) for multi-patch scheduling, timed notes and recording.

## Callers

```cpp
auto result = dsp::assemble(source); // or dsp::load(bytes, byteCount)
if (!result) return;                 // show result.error
dsp::VM patch(std::move(result.program), 48000);
patch.midi(74, 80);                  // mapped CC, or control(reg, engineeringValue)
bool ok = patch.process(inputs, outputs, 128, dsp::Hook::Attack);
```

Prepare one VM per independent patch outside rendering. Supply planar arrays of float channel pointers matching the declared layout, with 1–256 frames per channel. A null input is silent. The host owns the arrays and serializes control changes, migration and block execution. Read meters with `value(reg)`. For native sample storage use `begin(n,event)`, fill input views via `buffer(Input+i)`, `run()`, then read `buffer(Output+i)`. Respect the returned lengths and write permissions. The host supplies input data and treats tables as immutable.

The render loop uses preallocated memory. On a valid block it starts setup once, dispatches at most one optional attack/release/stop event, runs block once, then runs sample per frame and an optional postblock. Missing hooks are skipped. End hooks with RET. A CALL can enter any label including advance, which is deliberately under the author’s control. SAMPLE reads the sine table at the current phase. ADV adds the step modulo phase width. NEXT performs both. Repeated reads at the same phase agree.

Split blocks at a desired event boundary for precise native scheduling. This also invokes block again. The workbench applies controls at block boundaries and coalesces lifecycle requests received before the next block to the last request. The default control curve is linear. Append log or a table ID to a parameter declaration to map CC positions through a curve in C++. Real MIDI input is optional. Device profiles, channel routing and physical LED feedback belong to future adapters.

## Storage and arithmetic

- One bank of 64 numbered registers per patch, plus eight indirect selections and X, Y, OUT. The last three clear on entry to a hook. Subroutines share them. Named allocations are processed in declaration order. Put fixed assignments before `auto`. A register alias introduces no new storage. Keep state matches name, declaration kind and parameter range/unit. Buffer migration matches name and length and excludes read-only tables. Reissue SEL on replacement.
- `.param` registers are externally owned. Assembly reads their normalized fraction. TUNE and COEFF interpret that fraction in the declared range. Direct writes are rejected and indirect stores trap. Publish values in `.meter` registers. UI labels and CC mapping are outside the sample loop. Use `.index` for raw quantities and `.state` for signals. Operations on raw bits are explicit, with no runtime type tags.
- Signals are Q1.15 or Q1.31 with saturating arithmetic, or IEEE float/double with headroom. MOV copies bits. ADD/SUB/MUL operate on signals. CLIP limits to ±1, including before host output. Fixed MUL rounds a widened product. MULCARRY saves low product bits in a separate register for long decays. Floating builds clear that register. Integer instructions use unsigned 32-bit wrapping values and mask shifts to five bits. JZ/JNZ test raw zero. Register cells have 32 bits except Float64 cells, which have 64. Fixed16 saves memory in sample buffers.
- COEFF computes five normalized RBJ low-pass coefficients at control rate. Fixed coefficients use two additional integer bits and the accumulator sacrifices two product bits for headroom. FILTER and BIQUAD use four consecutive history registers. Use disjoint coefficient, history and signal slots. See [Stereo low-pass](../examples/lowpass.dsp). TUNE and COEFF use floating-point calculations even in fixed builds. Keep them out of the inner loop on RP2040.
- SEL binds an indirect register to a numbered buffer or a register base. LKP_ARR reads OUT and STORE writes OUT using the current unsigned index. A register base can access up to R63. LOOKUP and INTERP use phase to traverse a buffer cyclically. The final interpolation interval wraps to its first element. Global raw pointers and unchecked negative indices from the original are removed.
- [Native kernels](../src/native.cpp) have stable numeric IDs, names, bounded C++ functions and work charges. Scalar calls take two signals. Grouped calls take a signal and the numeric base of a validated register layout. All state remains in the VM. See [Prism](prism.md) for layouts, work costs and the fixed-point shortcut. Add an entry and rebuild the target and assembler together. Incompatible changes require a program version change. Scripted operators are callable labels using explicit register arguments or numbered regions, as in [Twin voices](../examples/twins.dsp).

## Bounds and faults

| Resource | Limit |
|---|---|
| Source or compiled input | 1 MiB, 65,535 source lines, 40-character identifiers |
| Code | 4,096 instructions, 128 distinct literal words, 16 nested calls |
| Audio | 0–8 inputs and 0–8 outputs, 8–384 kHz clamped at preparation |
| Tables and scratch | Eight slots with 65,536 samples total |
| Work per block | 2,048 + 512 × frame count, shared across every hook and call |

Each instruction costs one unit, plus declared native work, 80 for coefficient design, and the destination length for block operations (six times length for BIQUAD). Budget checks precede bulk work. This bounds interpreter work. A unit has no fixed cycle duration. Branch targets and operand classes are validated before execution. Buffer bounds, non-finite signal results, exhausted work, call overflow, zero modulus and fall-through are checked in execution.

A native processing fault returns false and supplies dry input repeated across available outputs or silence for a generator. Inspect `trace()` for the faulting PC, hook, frame, stack depth and charge. The browser holds fallback until re-application, retaining a copy of the failed block for inspection. Discard or restart a faulty instance before relying on its state. Invalid frame counts return false without touching host output. A bad draft leaves the active instance intact.

## Programs with MIDI

The [MIDI guide](midi.md) covers the working message registers, loop expansion, signal conversion, raw record words, shared output capacity and local routes. Use `.in` and `.out` for named ports or `.io 0 0` for a program that needs no signal lanes. A rack gathers host events once per window. Local producers run before the batch drives the instrument host.

## DVM1 and DVM2

DVM2 adds a one-byte record capacity and four counted port-name lists immediately after the eight-byte header. Their order is audio inputs, audio outputs, MIDI inputs and MIDI outputs. DVM1 remains the default for programs with no named ports and default capacity. Both use the same four-byte instruction and source-line encoding. Existing opcode numbers are unchanged. Older loaders need the new instruction and channel validation to run new programs.

The source of truth is [program.cpp](../src/program.cpp). Little-endian DVM1 begins with the four-byte magic, precision byte (high bit for fixed), phase width, input and output counts. Register declarations, buffer metadata and tables, labels, literal words, instructions and source line numbers follow. Each instruction is opcode plus three operand bytes. Branches place a 16-bit PC in the last two. Signal and integer literals reference pool indices starting at 128. Native IDs and direct register numbers require no symbol lookup. FNV-1a detects accidental corruption and provides no authentication. The loader independently validates program structure.

The two earlier encodings remain documented in the [encoding decision](adr/0002-versioned-program-format.md). Assemble original ideas in the new syntax. DVM1 carries no host addresses. Disassembly preserves executable meaning with direct operands and canonical declarations. Comments, aliases and source formatting belong to .dsp. Reassemble for a different numeric profile.
