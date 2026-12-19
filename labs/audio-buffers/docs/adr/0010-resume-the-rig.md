# Resume the rig from any board

The player can press Resume on any board to clear all earlier [Panic requests](0009-advertise-lane-maps.md#panic-requests-and-rig-state). A Panic in the same time slot wins, regardless of arrival order. Only a later explicit Resume can end that Panic.

## What Panic clears

On entry, silence musical output and clear queued musical traffic and the live audio and MIDI rings. This includes history, the current slot and prepared future slots. Keep the rings free of music while Panic is active. Preserve the patch, control communication and the ability to edit it. [Resume starts with fresh traffic](../../../orchestration/docs/adr/0002-stop-at-handoff.md#panic-stays-engaged-until-resume).

For example, C reads an echo from 250 ms ago. If the player presses Panic and resumes 50 ms later, the old hit must never emerge from C’s input ring. Recordings, waveform tables and private instrument memory remain with their owning modules.

## If a board disappears

With healthy clocks, silence the missing board’s incoming channels and mark its ports unavailable. Other routes keep playing. A can still hear B’s dry signal while C is away. Loss of clock or assignment requires [releasing the affected shared outputs](../../BRIEF.md#physical-transport-and-messages--port-8104).

A returning board waits for [Stack Boot](../../../stack-boot/BRIEF.md) to verify its identity, assign resources and synchronize it. Restore the matching patch connections automatically with fresh data. If the rig is in Panic, the board joins in Panic. Link recovery cannot authorize Resume.

## Q57 · Cost of repeating an action

Keep the [Panic flag](0009-advertise-lane-maps.md#what-goes-in-a-block). An explicit Resume message can use the existing block type field. The [shared audio clock](0006-count-tdm-frames.md#what-the-count-means) already identifies each transmission. Reserving four bytes for the last action in every block would consume 6,000 bytes of system payload per second on each lane, including while nobody touches either control. Leave those bytes available.

If a board misses a Resume, it stays silent until it receives an explicit Resume. The case to resolve before adding automatic repetitions is an old copy arriving after a new Panic.

| Time slot | Action or delivery | Result |
|---|---|---|
| 100 | B requests Panic | The rig goes silent. |
| 120 | A requests Resume | A listener that misses this block remains silent. |
| 121 | C receives the repeated Resume from slot 120 | C resumes. |
| 125 | B requests Panic again | The rig goes silent. |
| 126 | C sees another copy of Resume from slot 120 | C stays silent. |

An action message could carry its original slot number in its own payload if repetition becomes useful. The encoding and repetition policy remain open. A still-asserted request flag can also outlive a missed Resume. A listener cannot infer the age of a request from that flag alone.
