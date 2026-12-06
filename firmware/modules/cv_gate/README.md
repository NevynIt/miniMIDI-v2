# CV and Gate I/O

**Owned state.** Calibration per channel, input-edge state, scheduled outputs and safe defaults on Eurorack CV and gate.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/cv_gate/` |
| Placement | Eurorack CV and gate · firmware target |
| Control | `configure(channelProfile, calibration)` · `schedulePitch()` · `scheduleGate()` · `safeOutputs()` |
| Inputs | ADC samples, gate and clock edges, and typed pitch, CV or gate requests from the local mapping. |
| Outputs | Calibrated CV samples and timestamped edge events, plus scheduled DAC, gate, clock and trigger outputs. |

## First implementation

Use the native USB service connection for the first standalone fixture. Map one note to calibrated pitch and gate through the writable channel profile. Provide an independent clock input with timestamped edges. Keep output enable under the board's safe startup policy. Qualify the assigned stack link before admitting CV or gate traffic on the backplane.

## Acceptance fixture

Use fake ADC, DAC and timestamp ports to check calibration, clamp behavior, gate edges, clock and trigger timing, and inactive outputs across reset. On the bench, verify voltage accuracy across the pitch range, stable gate thresholds and clock jitter against the published hardware targets.

[Module interface](../../../docs/firmware-atlas.html#module/cv_gate) · [Board and standalone USB](../../../hardware/eurorack-cv/README.md) · [All briefs](../../module-briefs.md)
