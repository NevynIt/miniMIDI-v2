# Keep editable execution history on the host

On PC and WASM, changing a register or writable buffer in the past creates a separate continuation so the original recording survives for comparison. Recording and full debugging belong on the host because their storage costs grow with history and can dwarf the DSP state. Pico builds must work with these facilities absent, and any shared instrumentation must be easy to compile out.

Keep conditional breakpoints, data watchpoints and navigation to the last writer in the browser interface only.

Bound the rolling recorder by duration and memory. All histories share one memory ceiling and a finite count limit. Aim for up to four histories including the original when capacity permits. Use measurements to set the actual limits and avoid running every retained history continuously. Replay the same recorded inputs except for explicit edits in the selected branch. A change to one recorded MIDI event recomputes the dependent output and leaves the original take available for comparison.
