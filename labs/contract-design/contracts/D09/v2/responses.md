# D09 refinement decisions

The three first passes approve offline execution and conditional admission. The [header](contract.hpp) remains byte-identical to draft 6b5562dc668f1c1e05f168b892adfef2ac729f5a. The [guide](README.md) and [five tests](acceptance.md) now distinguish dispatch from deferral. The independent replays use the three revisions in handoff.json.

## Planner

Accepted the rotation correction. Deferral holds the D06 cursor. Dispatch advances it even when the provider never runs. Counting all entries lets the planner use the same lead calculation for every service. Skipping blocked slots would require runtime scanning and a different cadence argument. Remove unused slots while stopped and recompute lead. The two-provider replay rejected 299 cycles and accepted 300 for entries costing 200 and 300. Reserve of 80 left 120 and 220 respectively. The constant clock checks selection only.

Keep D04R evidence tied to the exact build and entry. Keep tables, providers and task addresses stable until references retire. Offline ownership transfer follows reply reconciliation and quiescence. Independent D05 completion and D08 application protect playback from script latency.

## Runtime

Retain the full Cycles type, service-only admission and one direct resume. Replayed wrong profile, missing evidence, exhausted reserve, waiting, freeze, duplicate wake, invalid provider return and single transfer. Added startup and context costs to the guide. The runtime review's M0+ global fixture includes initialization and provider code, explaining its 120 bytes of text versus the isolated 58-byte wrapper. Omission avoids both workspace and scheduled entry. Freezing retains storage and dispatch overhead.

Stock Lua remains offline. A restricted interpreter needs bounded indivisible steps including allocation and collection. Native suspension needs private stack, interrupt and context evidence. A returning violation requires freeze. A nonreturning provider requires independent supervision. V06 still owns actual expiry, recovery, stack and playback qualification.

## Consumer

The cue finder resumed through 189 turns to its request. Beat one stayed accented until the D08 cut. A mismatched receipt could not wake the script. The matching result resumed once and a later invalid request preserved beat three. Keep beat validation, PCM, mailbox layout and Lua bindings in the consumer. Its single outstanding command and trusted setup cannot establish a general transport or sandbox policy. Require resynchronization on ambiguous loss, protected initialization and independent memory and execution limits.

No reviewer requested a specialized operation. Adding a cue mailbox or an automatic wake would bake one correlation policy into every provider. Keep copied results and receipt checks with the owner. Tracks sustained voices and Rhythm flips and choke, frame 31 to 0 ordering, automation, probability, releases and Panic remain independent of script progress. Retain the last applied selection and discard expired cues. V08 still needs both profiles. Repeat recovery and omission on PC, WASM, Pi, mobile and both RP families before claiming target parity.
