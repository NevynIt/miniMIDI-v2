# Run patches in deterministic order on one core

A complex patch runs as one unit. Its instances share an audio clock and run on one core in manifest declaration order. Each instance keeps its [own register bank](0007-patch-register-bank.md) and private scratch buffers. The [installer](0019-link-named-buffers-at-installation.md) resolves shared names once. Each active VM uses a local numbered slot to access the corresponding cells.

Group controls by instance. A MIDI CC reaches every matching binding [on the path the author chooses](0027-let-instruments-interpret-their-inputs.md), even when two instances assign different meanings to the same register number.

Later instructions see earlier writes in the same cycle. Multiple patches can deliberately accumulate, replace or process values in place. Warn about likely accidental overwrites during compilation or in host tools only, keeping warning logic out of Pico builds.

Patches using the same shared name on one device address the same buffer. Persistent buffers start at zero and retain their contents until overwritten or explicitly cleared. This lets a feedback path read a previous value simply by scheduling its read before the next write to the same cell.

Run the block phase once, the sample phase once per frame, then the postblock phase once. Each phase follows the author's patch order. Postblock lets a bulk filter consume the samples a synthesizer just produced in the same block.

The [audio buffering experiment](../../../audio-buffers/BRIEF.md) handles buffering and transport between devices. Local patch communication adds no TDM buffering delay.
