# USB lab copy

Source snapshot taken 16 December 2026 from the local `labs/dsp-vm` worktree, including the uncommitted changes on top of `8bdc5b0a7e3d9662765052882dc277745318379b`. This lab includes the interpreter, rack, two patches and sine generator needed to build and check the Pico instrument.

The voice allocation loop moved from `src/rack.cpp` into `include/dsp/rack.hpp` so both renderers share it. The native kernel table uses constant initialization to avoid a cross-file startup dependency. See the [integration notes](../docs/studio.md) for the specialized renderer and reverb.

# Original work

This lab builds on Jill’s [miniMIDI DSP engine at 0554c951](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp). The direct and indirect registers, wave lifecycle, sample/advance split, table indexing, user operations, parameter reflection and script/native composition come from that work. See the DSP-VM design decisions and [repository license](LICENSE).

The fixed-point descriptors and scaling in `include/dsp/numeric.hpp` adapt `fpm.h` and `types.h`. The phase accumulator and table indexing adapt `wave_logic_builtin.h`. The low-pass design and history update in `src/vm.cpp` adapt `iir.cpp` and `iir.h`. The interpreter takes its semantics from `exec_asm.*`, `wave_opCodes.h`, `wave_script_wave.h`, `wave_logic_wave.h`, `wave_logic_base.h` and the assembly sketches in `todo.md`.

The midpoint sine formula in `tools/table.py` comes from `genTables.py`, adapted in miniMIDI from John D. Haughton’s picoX7 tooling. The original generator and generated tables carry the following notices.

Copyright (c) 2023 John D. Haughton

Copyright (c) 2024 NevynIT

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
