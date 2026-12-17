# APC Controller

**Owned state.** APC model, knob and pad map, local page and last rendered pad state.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/apc_surface/` |
| Placement | Base / Processing · service |
| Control | `configure(model, panelIn, feedbackOut), refresh()` |
| Inputs | Panel MIDI from the Patchbay, explicit surface configuration and acknowledged state from Session. |
| Outputs | Configured CCs or typed edits, plus LED feedback on a separate port. The keybed has its own musical path. |

## First implementation

Interpret APC Key 25 mk2 gestures according to the active surface setup. Tap to latch the default matrix. The surface may send CCs or request an explicit edit. Encode LED feedback from acknowledged state. See the [surface handoff](../../../labs/orchestration/PLAY.md#change-only-what-you-choose) for Panic, Learn and recall.

## Acceptance fixture

With the editor closed, try the [feedback rehearsal](../../../labs/patchbay/SCOPE.md#make-the-loop-visible). Show the automatic delay while it applies. Pulse the pad for a [pending route](../../../labs/patchbay/SCOPE.md#move-to-an-unplugged-synth). Try a distinct LED indication for a failed attempt.

Check that the player can reach [Panic](../../../labs/patchbay/SCOPE.md#recover-from-feedback), release the control, inspect the matrix and cut a cable while the output remains suspended. Verify a separate, explicit Resume.

Replay a route pad and cutoff knob trace. Confirm the request and LED update. A keybed Note On reaches its musical route independently. Configure a knob for CC74 and swap only the instrument. The next turn must still send CC74. Then try a deliberately configured Program Change that selects both setups. Replay LED feedback and check for spurious gestures.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/apc_surface) · [All briefs](../../module-briefs.md)
