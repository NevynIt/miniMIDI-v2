# Distinguish a DSP pause from a live capture

[Capture and replay](0005-state-and-replay.md) let the author inspect a run while playback continues. In Debug, a breakpoint or Pause freezes all running patches at a common instruction boundary so the author can change state and resume there. Audio stays silent during pause and manual steps, and microphone samples arriving during the pause are discarded. [Live steps can perform external actions](0029-keep-back-in-recorded-traces.md).

Whole-buffer instructions such as BIQUAD count as one instruction. Show the affected buffer before and after the instruction and highlight changed cells. There is no debugger stop partway through that operation.

An instruction breakpoint stops before execution so the operands are still visible. A data watchpoint stops after the responsible instruction so the new value is visible. Both interrupt counted runs and retain the history leading up to the stop when recording is armed.

From partway through a cycle, Step Cycle finishes that cycle. Run N cycles counts that completion as the first one. At the end of recorded input, replay pauses and keeps the final state available for inspection.
