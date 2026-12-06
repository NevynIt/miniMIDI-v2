# Codec Config

**Owned state.** TLV320AIC3101 setup, mute, reset and ADC output arming state.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/codec_config/` |
| Placement | Base · startup / service |
| Control | `configureMuted(), armAdc(), unmute(), resetSafe()` |
| Inputs | Selected Audio I²C path, assigned slots, expected audio clock and readiness permission. |
| Outputs | Register transactions via Stack I²C, reset/arm GPIO control, readiness/fault result to Boot. |

## First implementation

Configure Audio's TLV320AIC3101 over its selected branch while muted. Sequence clock readiness, reset, ADC bus arming and unmute from the supplied hardware profile.

## Acceptance fixture

A fake register bus verifies startup order and error cleanup. On hardware, confirm the codec clock and stereo loopback, and verify that reset clears the latched ADC output enable.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/codec_config) · [All briefs](../../module-briefs.md)
