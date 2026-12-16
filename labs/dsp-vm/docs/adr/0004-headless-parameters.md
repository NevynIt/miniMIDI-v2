# Make parameters accessible without a browser

The DSP Pico must be controllable from miniMIDI surfaces with no browser present. A program declares its parameters and exposes them through shared registers or buffers. The workbench generates controls from those declarations, and a routed MIDI CC can drive the same value.

Jill’s [interpreter](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp/exec_asm.cpp#L103-L177) already allows indirect access to wave parameters and global buffers. The [miniMIDI surface design](../../../../docs/firmware-research/02-midi-and-surfaces.md) describes how multiple surfaces can reach the same core state. The lab must demonstrate that path locally without depending on the finished MIDI router or Pico transport.
