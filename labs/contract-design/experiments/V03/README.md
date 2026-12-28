# V03 · One MIDI window across the chain

[Play Relay](index.html) · [Adapters](adapters.hpp) · [Original trace](golden.csv) · [Evidence](CHECKS.md)

**Pass for ordered local processing.** At frame 368640 a program change, a controller move and a bass strike reach both voice jobs in that order. The recovered duet preserves all 68 events across 23,040 blocks.

    score page → Emit → Split → keys ─┐
                              → pads ─┴→ Join ┬→ Voice 0
                                              └→ Voice 1

## Use the adapters

Import labs/contract-design/experiments/V03/adapters.hpp with the pinned D03R, D02 and D01 final directories under one include root. Run bash run.sh here to materialize that tree in out/. See replay.cpp render for the complete wiring. The score owner groups already prepared D02 Events into pages by absolute block. Keep pages separate from writable windows and the 128-entry unsigned phase increment table alive through stop.

Every job uses D03R prepare, pb and stop. One owner runs jobs in order. Select writes filtered windows for ports 0 and 1. Merge copies canonical records into a distinct ordered output. Both voice jobs borrow this same const window. No format conversion, intermediate voice commands or duplicate fanout payload. Bypass routing altogether for compatible direct consumers.

**Tie rule matters.** Left wins ties, preserving order within each branch. Splitting interleaved simultaneous sources and rejoining groups those ties by source. The stress case verifies this change. For strict original cross-port order retain the original stream. R92 already has the required priority.

## Plan before playback

Use MidiWindow::fits on worst simultaneous demand including controller changes, repeats and owed releases. An exclusive partition of one admitted window preserves its bound. For independent sources sum their bounds. Reject an unsupported mix before attacks, even if ordinary traffic is sparse. One input may use all 51 slots. Independent readers add work without consuming slots. Keep every output exclusive until ready.

The negative probe deliberately exceeds admission. D02 preserves the previous destination on failed merge. Suppress stale output, discard it and service outstanding pedal release through a separately owned recovery window. A partially written invalid score page faults the emitter. Discard its output and prepare afresh. No automatic panic, retry queue or silent truncation.

This is a local voice audition with last-strike monophony per configured channel and port. The C++ preview starts from silence and reads literal events. It does not reconstruct opening state, load patches, implement full voice allocation or certify device timing.
