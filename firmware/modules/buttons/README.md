# Button Bank

**Owned state.** Input sample history, debounce and held state per button bank.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/buttons/` |
| Placement | Base · service · per panel |
| Control | `configure(selectedDevice, keyMap, debounce), sample()` |
| Inputs | TCA9555 input registers through Stack I²C and an IRQ/service hint. |
| Outputs | ButtonEdge(instance, key, time, pressed) to Panel Surface. |

## First implementation

Read both input registers behind each UI instance's lease. Apply a per-bank debounce policy and report only stable key transitions.

## Acceptance fixture

Two banks share the same device address behind different mux paths. Replay bounce and overlapping holds, then verify one press and release for each key with the correct bank and timestamp.

## Related sequences

- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/buttons) · [All briefs](../../module-briefs.md)
