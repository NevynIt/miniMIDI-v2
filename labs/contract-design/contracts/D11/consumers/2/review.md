# Configuration review · second consumer pass

**Approve for functional replay.** No new shared operation requested.

## 1. Independent extension

I added a tactile count-in to a two-voice rehearsal graph. A service turn produces a strong first beat and a lighter subsequent cue. Adding another independent actuator changes the rotation on the same core. With one allowed deferral, one completion block and eight frames of additional delay, one turn needs 104 frames. Two need 136. examples.cpp rejects the second output at 104. At 136 it rejects stale evidence and then accepts the matching replay record. The original two-voice selection stays intact.

The user edits Project in examples.cpp. The compact profile reserves pin 2. Report identifies claims 10 and 9. Explicitly moving the cue to pin 3 reveals the next failure at mixer job 2. Choosing expanded with pin 2 admits both voices. The editor can retain all rejected drafts. No automatic shrinking occurs.

## 2. Remove the examples

CHECKS.md compiles the header in isolation with D10 and D06 and their D03R, D02 and D01 includes. Project, pin choices, row mapping, cue policy and kernels are consumer files. The isolated header has no browser or audio dependency beyond its declared closure.

## 3. Coverage

| Area | Evidence |
|---|---|
| P08 voices and P03 mixer | A shared tone function advances two independent phases. Two matching PCM routes feed sum_pair. Native assertions check both phases and the mixed block. |
| P01 MIDI ingress | Demand 0 field 1 aggregates attacks, matching releases and three carried events. 24 pairs fit 51. A 25th pair requests 53 and fails. This checks capacity only. |
| Control output and D06 timing | Both cue values execute on the host. A second cue shares code but has a private state and pin. No actuator or clock is driven. |
| D10 packaging and memory | Moving the waveform to modeled PSRAM fails on job 0 claim 11. Changing a digest byte or profile invalidates evidence. An unsupported emulator grade blocks replay. |

The CPU fixture uses 48 kHz, a 32-frame period and 120 or 150 MHz model clocks. PB requires 12000 + 12000 + 8000 cycles against 30000 or 45000. RR reserves 5000 for one step, service 18000 and margin 7000. These synthetic bounds and SRAM placements describe a projection. The SHA-256 identifies the actual linked host library. The single 2048-byte code claim models a target residence, not the host ELF file size. No calibration, firmware linking, actual bus timing or physical admission is claimed.

Tracks and Rhythm require separate capability checks. A file adapter must retain the original archive, assets and opaque fields beside edits, report unsupported, approximated and discarded features by path before restricted export, and bind consent to the exact revision, report, profile and separate output. This is inspection scope. The fixture has no file codec, export or V08 playback.

## 4. Planner uniformity

The same inspect projection and assess call handle a two-input block mixer, two sources and one or two service owners. All rows live through the synchronous call. The report escapes by value. Job lists include shared code and serialized stack, private state or views, and the waveform for both voices. The cue service borrows MIDI ingress. The compact and expanded profiles use the same schema with different capacities and assignments. Rejected edits have separate handles. Handles 1 and 9 represent fixed single and dual profiles in a test registry. The replay grade is fixture evidence only. A durable registry must compare complete normalized records and protect the evidence store separately.

The editor keeps source, mappings, diagnostics and build evidence. Neither replay profile can be deployed. A separately qualified target would receive linked D10 images, load instructions, pinned assets and bindings, D06 schedule, readiness and start identity. D07 and D08 owners retain old generations and applied state through a failed edit.

## 5. Unused cost

The host Build occupies 36 bytes and Report 20. Both remain offline. The kernel is compiled independently without planning headers. Playback has no graph walk or evidence check. The second cue adds one 64-byte cell, one pin, one demand, one turn and one deadline. It shares code and the single-turn reserve but needs extra lead. The first 12 claims alone are assessed when omitted. The fixed host projection still reserves temporary array space for both options. One shared code claim saves a second 2048-byte allocation. Measure physical targets independently.

## Revised guide and interactive replay

The revised header is identical to the draft. The two-cue projection includes both deadlines, so adding a turn rechecks the first owner as well. The original host checks passed again. The preview uses separate native and WASM builds and distinct profile ranges starting at 101 and 201. Only the two accepted presets have replay records. A short lead or occupied pin stops the preview, disables Play and displays the reason. Selecting an accepted plan restores playback eligibility.

The browser compares the embedded module identity with a separate fixed digest through the C++ assessment. This is a local consistency test. The page and digest share a distribution channel and cannot authenticate one another. The demo supplies synthetic resource assumptions and sonifies tactile strength. It drives no actuator. All assessment completes before rendering. The preview stores 96000 floats plus a Web Audio copy outside the kernel.

Native and browser PCM matched exactly. An early test caught an unsigned multiplier that corrupted negative samples on both hosts. Signed multiplication now preserves polarity. Every sample passed the amplitude guard and the second cue doubles only beat three. The model still needs independent physical qualification and full Circuit replay.
