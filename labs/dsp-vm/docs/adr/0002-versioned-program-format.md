# Give DSP programs a portable, versioned encoding

Jill’s [earlier encoding](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/wave_opCodes.h) and [later interpreter](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.h) assign different widths to the opcode, and the later model allows literal pointers. Preserve useful operations and assembly vocabulary in a versioned format that travels between PC and WASM without host addresses. Compatibility with either old binary layout is optional.
