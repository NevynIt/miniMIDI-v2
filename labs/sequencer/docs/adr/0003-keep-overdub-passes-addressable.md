# Keep the passes of an overdub independently addressable

Jill wants one uninterrupted overdub to undo as a unit and each recorded pass to have its own mute control. Combining the events into a single phrase without retaining their pass membership would lose the ability to silence just the second pass. Keep both identities in the headless sequencer so a different controller can pick up where the first left off.

## What a player can do

Record a kick, hats and a clap on three successive passes. Each joins the groove on the next repeat. Mute the second pass and hear kick and clap. Unmute it to hear all three. Undo the overdub as a whole and the earlier material remains.

The [interface rehearsal](../../SCOPE.md#mute-one-pass-from-another-controller) describes the behaviour to test. Storage layout, identifiers and physical gestures remain open.
