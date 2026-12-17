# Give compiled algorithms named register groups

The [scalar NATIVE call](../../src/native.cpp) takes two samples and returns one. A compiled six-operator voice needs persistent phases and feedback that the patch can inspect and modulate. Pass the base of an explicit [packed register group](0020-pack-registers-at-assembly.md) and derive field names, C++ offsets and the guide from one layout.

## Consequences

- The target spelling `native fm5, x, bell` returns the mixed sample in X. The assembler resolves the native ID and the base register of `bell`. Each field has a fixed offset. For instance, with phase, step and level in that order, `bell.op2.level` occupies base + 5. Separate voices use separate banks.
- The patch supplies increments, levels and feedback amount. MIDI, envelopes and scripted modulation stay in the patch. The native operation computes oscillators, routing, feedback and mixing. It emits one sample and advances once, preserving [same-cycle order](0010-single-core-patch-execution.md).
- Treat this as one debugger step. Include the output, updated phases and feedback history in watchpoints. Preserve every persistent value in the bank. Use the equivalent script to inspect individual operations. Charge the native work against the existing execution budget.
- Compare matching scripted and native implementations of [FM routings 5, 1 and 32](https://github.com/google/music-synthesizer-for-android/blob/master/app/src/main/jni/fm_core.cc#L29-L75). These are tests of the operator connections. The envelope curves, tuning and feedback scaling belong to the patch.

Implemented in the [Prism instrument](../../examples/prism.rack). The assembler expands .group into the existing .index and .state records. Disassembly uses flat names. The [hardware measurements](../prism.md) cover ordinary and resolved dispatch.
