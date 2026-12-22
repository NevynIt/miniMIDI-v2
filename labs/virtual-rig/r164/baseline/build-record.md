# miniMIDI build record

Copy once per coordinated release beside the release index. Link to the [shared requirements and reference performance](one-minimidi.md) at the revision used. Replace the blanks with evidence or an explicit gap. Keep this template clean for the next release.

## Common baseline

| Item | Revision or link |
|---|---|
| Release name, date and previous known-good set | — |
| Shared requirements revision and agreed changes since that set | — |
| Player revision or manifest of pinned component commits | — |
| Project format, migration notes, test project and asset checksums | — |
| Action replay revision, expected events, sample rate and audio tolerance | — |

## Target results

Use the six check numbers from the reference performance. Enter **Pass**, **Fail**, **Blocked**, **Untested** or **Stale**. For mixed results, identify the affected checks and environment in the evidence. A successful build alone leaves all six checks untested. After a relevant change, mark old results stale until rerun.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| Waveshare RP2040-PiZero | — | — | — | — | — | — | — | — |
| WeAct RP2350B | — | — | — | — | — | — | — | — |
| RP2040-Zero | — | — | — | — | — | — | — | — |
| YD-RP2040 | — | — | — | — | — | — | — | — |
| MIDI Room | — | — | — | — | — | — | — | — |
| miniMIDI Studio | — | — | — | — | — | — | — | — |
| Linux Pi Zero | — | — | — | — | — | — | — | — |
| Linux Pi Zero 2 W | — | — | — | — | — | — | — | — |
| Android native | — | — | — | — | — | — | — | — |

For each row, link the exact target revision, packaging instructions, resource measurements, platform-specific checks and logs. Identify native, browser, simulated, emulated and physical runs separately. Name both ends of a project transfer. If a hardware adapter was simulated, label its physical result untested.

## Differences to carry forward

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| — | — | — | — | — |

Record missing features separately from measured limits or unavailable equipment. State which combinations actually worked. End with the scope of the comparison, known gaps, install and recovery guidance, and the decision about which packages to offer together. Carry open differences into the next set.
