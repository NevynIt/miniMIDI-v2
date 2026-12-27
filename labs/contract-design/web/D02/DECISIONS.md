# D02 · MIDI events and communication streams

Both second reviews approve the refinement. The final header and console example are byte-identical to it. The optional suggestion to remove the repeated preparePort check in the Circuit loop was left unapplied to preserve those bytes. The browser renderer is a separate consumer.

## Handoff pins

```text
D01-final      approved 1849d20afadfa6b5a44754b4488567036c44d024
D01-listen     approved ddf8575bb5a8ba5f745f234f2167a1013cba664c
D02-draft      ready    6ed657eae10ef4eda6f2d2c0b00bffba95d2bb24
D02-planner-1  changes  ab7504da3de3a4d531c2076df2647145bf9a0645
D02-runtime-1  changes  cbcdbe19c05a689e5710963825078155c1adafc4
D02-refine     ready    f58862f6e9dad19af039449a0dedff88dcfccb78
D02-planner-2  approve  b038aebb92c3cfe6b4d57eb9d31d675665fd7da8
D02-runtime-2  approve  8e76e8547c747cf8d36d77692749b269b4fc80a2
```

Draft consumes both D01 pins. Each review pair consumed its preceding proposal. Refinement and finalization each consumed both preceding reviews. Inspect handoff.json at each pin under labs/contract-design/contracts/D02 in v1, reviews/ROLE-PASS or v2. The draft's analysis.md contains the full capability matrix. D01 listening carries the identical D01 header and adds no source dependency.

## Choosing the boundary

The DSP-VM triad fixture expands 16 notes into 48. Three 64-byte cells hold only 38 five-byte events and a count. Four cells hold 51. Status implies message length, so the three raw bytes leave room for a port and a local offset. HAL callers omit the offset. Keep serial and SysEx fragment state separate. Exclude F0/F7 framing, reserved status, running-status parsing and MIDI 2.0. Adapter framing must preserve realtime order and discard stale fragments on detach.

Both first reviewers rejected walking two original lists at an overloaded ordered sink. It can invert ties or duplicate messages. Admission now checks the worst case at every intermediate including pending releases. Never remove a required pedal change. Only a genuinely independent display can take the example CC. The two selects examine eight records and copy four. The final merge writes 51 more, totaling 275 logical bytes. Binding separate producers can avoid the split. Grouping adjacent sources of sizes 48,1,1,1 from the small end preserves ties and writes 56 instead of 150 records with two scratch windows.

Planner feedback also established endpoint publication and port lifetime rules. preparePort checks the full index once. Passing an unchecked integer to a Byte parameter can still truncate. Session checks cannot revoke copied ports. Quiesce adapters, finish borrows and retire staged traffic before reuse. An intentional Patchbay cable edit generates no automatic cleanup.

Runtime feedback led to one resolution per grouped burst. Narrow byte cursors save 12 bytes per serial endpoint. Explicit field copies removed a per-event memcpy from the M0+ merge probe, with some object code growth. No cycle saving is assumed. The profile-independent contract keeps compact integer events across M0+, M33, Pi Zero, x86 and WASM. The demonstration uses fixed-point phase and integer envelopes. Different internal DSP precision or vectorization can be selected independently in future build profiles without changing event layout. No new compiler flags or numerical ABI are introduced here.

## Limits

R192 seed-1 decisions are prepared once. Tracks and Rhythm retain the same 31/0 boundary and offset-24 flip in the console client. V03 should repeat ordered pressure, fanout, tie, detach and grouped processing across PC/WASM, Pi, mobile and RP2040/RP2350. V08 still needs R200 repeated and missing flips, sustained independent lanes, stale releases, polyphonic Tracks chords and compensated remote timing. The new listening fixture demonstrates local order only. Concurrent transport, wire capacity, SRAM placement and timing remain unqualified.
