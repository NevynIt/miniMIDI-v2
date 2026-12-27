# D08 · Interaction and shared state

Use [contract.hpp](contract.hpp) with C++17 and `minimidi::interaction`. Choose the smallest operation that fits. The [five checks](acceptance.md) contain executable conformance probes. See [coverage and evidence](DECISIONS.md) for admission limits.

| Need | Operation | Authoritative owner |
|---|---|---|
| Local knob, automation or shared register | Value<Unit, Low, High> | The job or library applying due writes |
| Gesture whose target must survive navigation | Held<Target> | The originating surface or processor before a merge |
| Competing edits against a common snapshot | Peer and Edits<State, Intent, Depth> | One serialized owner per conflict domain |
| Early work area returned exactly once | Startup<Work> | Boot owner |

## Apply local controls directly

D05 Controls supplies ordered axes and contact coordinates from 0 to 65535, signed deltas, down/up edges, touch/lift and calibrated microvolts. Keep D02 MIDI messages on their own ports. Check session, kind, ID, units and capability before mapping. Endpoint IDs identify detachable functions. MIDI cable numbers and local page numbers do not identify a session.

Use a distinct unit tag and signed 16-bit bounds, for example `Value<struct Pan,-10000,10000>`. The initial value is Low. Set and check the intended default before activation. Convert to a representable signed 32-bit input before set(). It rejects out-of-range values without mutation. Scale, smooth or implement pickup in the mapping provider. A held absolute knob may need to cross an already applied value before taking control.

Bind names to typed fields offline. Order due writes by absolute block, frame offset 0–31, prepared writer order and stable input order. For equal times the last successful write wins. Apply before the affected sample or render segment. D02 event offsets and D05 control offsets carry local timing. Keep future events in the transport. A control observed too late must be explicitly deferred or rejected. Never backdate a write. One owner may lend a const view to ordered readers. Transfer an immutable copy with the full schema, units, epoch and revision across owners. Validate the entire incoming bank before replacement. Never race readers against mutable fields.

## Submit an edit

1. Choose small, self-contained, trivially copyable State and Intent records. Provide nonthrowing copy and assignment, default construction for Intent and semantic bool equality for State. Avoid owning pointers, borrowed transient payloads and padding comparisons. Validate initial state offline. For larger objects store a pinned prepared index. Keep old and candidate generations live through retirement.
2. Construct Edits(initial) once at a stable address. The initial revision is zero. Keep a distinct noncopyable Peer per endpoint and edit domain, constructed from the actual D02 Endpoint. Maintain a single sequence stream per such pair. Never create a second peer to bypass its high-water mark. Peers and endpoints must outlive queued work. Keep session IDs unique and reject previous process epochs before decoding. A session is a lifetime token, not authentication.
3. Validate wire version, length, permissions, action and target before submit(peer, session, sequence, expectedRevision, intent). Capture the revision the user saw. Sequence numbers start at one, increase without wrap and may skip lost packets. Only queued consumes the sequence. Busy permits retry unchanged before a newer submission. Duplicate includes zero and older accepted numbers. Offline means the endpoint is no longer live. Renew an exhausted sequence through a fresh attach after cleanup.
4. Serialize producers into one ordered ingress. step<Reduce>() consumes at most one FIFO entry. Use the same reducer for the domain throughout. Its signature is `bool(State&, const Intent&) noexcept`. It operates only on a private candidate. Return false to discard it or true to accept the normalized candidate. Perform no external actions, reentrant calls, retained references or device waits. Equality produces unchanged. Only applied replaces the authoritative state and increments revision. An exhausted revision requires a fresh quiescent epoch. A detached generation yields offline even after reconnect. A conflicting expected revision yields stale before reduction.
5. The receipt contains source session, sequence, resulting revision and outcome. Idle has zero identity. Pair receipts with the domain and epoch. Reserve response space before dispatch or provide explicit snapshot resynchronization. Read revision() and read() together before any mutation. The reference aliases current state. Copy it for later use. A receipt can accompany a newer complete refresh, but never label that refresh with the older revision. Reconnect from a fresh snapshot without replay. On conflict re-read before explicitly rebasing. A queued request must never light an applied lamp.

## Boundary and feedback

For an APC route change keep performance keys independent of the edit path. Submit one prepared wiring selection for the entire change. Reserve a boundary service before promising the next tick. Freeze ingress for that cut, resolve the admitted batch before the first reader, then use the selected binding for the complete block. Later requests await the next cut. If only one edit fits, refuse extra admission or label it pending for a later cut. A stereo swap uses one candidate. A score editor similarly switches a validated inactive score index while older readers finish. The applied field must itself select the real prepared data. Do not acknowledge applied based on forwarding to another queue.

Subtract outstanding requests from both queue depth and guaranteed steps before promising a cut. With three slots, one pending request and two guaranteed steps, only one new request can be promised for that cut. Include stale and offline work. Reserve receipt capacity separately. Stop a bounded drain on idle. Even an idle step may call a clearing helper for its receipt. Include linked helpers in SRAM placement and timing. Run constructors before playback.

A surface projects read() into D05 Pixels or D02 MIDI feedback using its private page, layout and mapping. Retain the last confirmed picture across busy sends, coalesce replaceable refreshes, repaint on attachment and preserve nonreplaceable edges. Distinguish physical presses from sounding voices. Follow the applied playhead while playing, including 4→5, 8→9, wrap and jumps. Keep a fully visible 32-step view fixed. Browsing stopped or opening a second view changes no shared music. Headless owners omit all display state.

## Release and recovery

Reserve release output before admitting a press. Capture the original transformed action after checking a free Held slot and before making the attack visible. Keep separate slots for independent controllers, repeated keys, pedals and held edits. An already captured slot refuses replacement. The nonthrowing bool callback to release receives a const target. Only true consumes the obligation. False must leave no partial delivery. Retry under a bounded cleanup plan. Stop ingress on disconnect, invalidate queued work, retire hardware views, discharge distinguishable obligations through the still-valid path, then detach and invalidate staged work before reuse. Serialize this transition without stepping edits in the middle. If delivery is impossible, quarantine and report the unresolved output. Never silence an unrelated merged player by guessing.

A captured action identifies the source-side release, not a remembered cable destination. A cable change sends no cleanup, chase or replay. Later messages follow the current patch. Removing an automatic feedback delay discards its pending data. Audio may click. A jump tests its landing only and may skip a literal key-up. Stop suppresses new sequencer steps but preserves committed releases, echoes, applied controls and tails. Panic needs a reserved path independent of edit pressure. Latch silence, request external silence, clear queued musical traffic including Returns, reject fresh music and retain control and repair paths. Only explicit Resume admits fresh traffic. Neither reconnect nor an edit resumes it. External sound already delivered cannot be recalled.

## Retire startup

Construct one Startup around the boot allocation for the whole boot epoch. Use get() for minimal controls, RGB and OLED until selection is committed. Stop dispatch, revoke input sessions, finish or cancel device borrows with confirmed quiescence and end all views. Then take() returns the allocation once for reclamation and disables get() permanently. Later takes return null. Do not reconstruct the guard or keep aliases. Main UI acquires fresh sessions and repaints. A serial-only or headless plan need not instantiate display or startup storage. Panic, recovery and browser disconnect never recapture BIOS.

## Hear the decision on beat three

Open the [player](player.html) and press Play. A simulated pedal requests a new rehearsal range on beat two. The editor decides on beat three. Watch the score step as you compare these choices.

| Pedal edit | Decision | Played steps |
|---|---|---|
| Recall steps 9–12 | Applied at the boundary | 1, 2, 9, 10 |
| Remote edited first | Stale because the pedal observed an older revision | 1, 2, 3, 4 |
| Reversed range 12–9 | Refused by the range validator | 1, 2, 3, 4 |

The last two phrases sound alike for different reasons. The remote edit selected 1–4. Refusing the reversed range kept 1–8. The four-beat excerpt ends before those ranges would diverge.

The [C++ renderer](listen.cpp) uses the editor from [support.hpp](support.hpp). WebAssembly renders 96000 mono float samples per trial. Web Audio loops the two-second buffer and drives the display from the recorded decision and step numbers. Changing the selection restarts the trial. The browser buffer and playback copy are separate from the editor's memory cost.
