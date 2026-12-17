# Cancel fresh sequencer steps up to handoff

On normal Stop, cancel new steps that are still with the sequencer. Once a destination accepts an event, let it play even if the sound has yet to reach the listener. This gives the sequencer a clear point at which its responsibility ends across local and external destinations.

## Consequences

The sequencer still emits releases and echoes committed by earlier hits. Leave sounding tails and applied controls alone. Distinguish preparation, acceptance and audible output when [checking the timing](../../GRAPH.md#stop-at-frame-8-fresh-step-due-at-frame-40). Panic remains a separate action.

Stop leaves the cables in place. If the player also [changes a connection](../../../patchbay/docs/adr/0002-separate-patching-from-processing.md), messages still to be routed follow the new wiring. The sequencer can keep an echo pending without reserving any path to its former destination.

## Panic stays engaged until Resume

Feedback could start again on the very next tick after a momentary mute. Panic silences local outputs, requests silence from connected external instruments and suspends musical output until the player explicitly chooses Resume. Keep the configuration and leave the wiring visible and editable throughout.

On entry, discard all musical MIDI and audio waiting in the Patchbay, including automatic delays and explicit Returns. Discard new musical traffic while Panic is engaged. Keep the routes, Return pairs and control paths available. Surface feedback, wiring edits, silence requests and Resume must still get through.

Cutting a cable, releasing the Panic control or reconnecting a device never resumes the rig. Resume uses the wiring the player leaves in place, including edits made during Panic. [Check local silence and external response separately](../../../patchbay/SCOPE.md#recover-from-feedback). External instruments decide how they respond to a silence request.

The Patchbay starts forwarding fresh traffic on Resume with no replay. Sequencer playback state and DSP voice and effect state belong to their respective engines. A signal already delivered to another device is outside the Patchbay's control.
