# Run compiled generators and scripted synthesis in the same patch

Use the DSP patch runtime for synthesis. Retire the separate synth runtime from the target design and keep the [synth lab](../../../synth-engine/BRIEF.md) for reference sounds, operator development and comparisons.

The [six-voice comparison](../voice-bench.md) found that compiled voices feeding a programmable mixer produced identical samples at a fraction of the cost of scripting each sample. Make selected generators available as optional native operators. Compiled and scripted parts use the same voice assignments, registers and buffers so the debugger can follow a note across both.

[Native register groups](0021-native-register-groups.md) define how compiled algorithms share the VM’s visible state with the surrounding patch.
