# Resolve register names during assembly

The DSP Pico has limited resources and recompilation is cheap. Assemble names such as `cutoff` into specific numbered register operands so the audio path needs no name lookup or parameter binding table. Keep labels and control metadata available to authoring tools.

Reserve indirect access for data that the program actually selects at runtime. As in Jill’s [indexed lookup](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L801-L837), one register can select a buffer and another can supply a changing index. Bound the access to the selected region.

Programs can receive controls and publish results through shared registers and buffers with declared ownership. Keep MIDI routing outside the audio instruction loop.
