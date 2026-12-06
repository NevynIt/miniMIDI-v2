# Biquad

**Owned state.** Filter history and smoothed coefficient state.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/biquad/` |
| Placement | Base / Processing · audio core · per effect |
| Control | `prepare(spec, params), applyParameter(), reset()` |
| Inputs | Input block and scheduled parameter changes from Audio Graph. |
| Outputs | Filtered block to Audio Graph under a fixed work and memory bound. |

## First implementation

Implement one bounded stereo filter with parameter ranges tied to its sample rate. Own coefficients, history and smoothing for each instance.

## Acceptance fixture

Compare an impulse response and ramped parameter change against a golden trace. Exercise admitted cutoff and Q limits, independent stereo state and a reset to silence.

## Related sequences

- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [13 · Run a stereo effect on Processing](../../../docs/firmware-atlas.html#remote-effect/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/biquad) · [All briefs](../../module-briefs.md)
