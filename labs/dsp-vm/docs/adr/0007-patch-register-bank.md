# Allocate operator state in one register bank per running patch

The assembler assigns each operator its register range in a [packed bank](0020-pack-registers-at-assembly.md). Operators that refer to the same variable use the same slot. This makes the state of native and scripted operators inspectable without per-operator runtime mapping. Two oscillators can have independent phase registers and share one volume register.

Keep all persistent operator state in the bank and declared buffers, including histories and random seeds. X, Y and OUT are execution temporaries. Separate runs of the same patch have independent banks.
