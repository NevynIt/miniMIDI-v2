# Boot

**Owned state.** Startup state, safe outputs and recovery decision.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/boot/` |
| Placement | Base / Processing · startup |
| Control | `start(profile), requestRecovery(reason)` |
| Inputs | Reset cause, board profile, resource verdict, audio and codec readiness. |
| Outputs | Starts Runtime; requests inventory and resources; authorizes Codec Config to unmute or leaves safe outputs. |

## First implementation

Start with the Base USB-only profile. Order safe pin state, diagnostics, resource admission and readiness. Compose cold-stack startup through the same port when those capabilities are present.

## Acceptance fixture

Use fake reset and readiness providers to exercise normal boot, a missing optional device and startup timeout. A trace shows that an injected failure keeps shared transmitters inactive and Audio muted.

## Related sequences

- [08 · Boot safely and discover a stack](../../../docs/firmware-atlas.html#cold-boot/sequence)
- [11 · Save and recover after interrupted flash](../../../docs/firmware-atlas.html#save-recovery/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/boot) · [All briefs](../../module-briefs.md)
