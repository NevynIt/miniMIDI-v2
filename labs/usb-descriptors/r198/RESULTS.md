# R198 · muted software checks

[Lab entry](https://ai.dweomyr.it/minimidi/usb-descriptors/circuit/) verified at the serving origin on 8111, including the home link, three pages, container address and staged full Studio companion. The public host returned an Access redirect. No login attempted. The navigation test intercepts the index destination after checking the keyboard route.

| Pack | Projects | Scenes | Note starts | PCM starts | Ambiguous |
|---|---:|---:|---:|---:|---:|
| Tracks factory | 16 | 183 | 25818 | 15548 | 0 |
| DLR | 7 | 56 | 6698 | 5723 | 0 |
| Shadow Child | 8 | 64 | 11403 | 7415 | 0 |
| Rhythm factory | 16 | 142 | 21480 | 21480 | 250 |

The Node digital audit covered 193880834 frames at 48 kHz, about 67 minutes of saved passes. Every scene had a nonzero sample. No missing sample references, rejected or entirely silent synth parts, or external MIDI starts in those passes. Rhythm default disagreements by project were RMR 2 (4), RMR 3 (48), RMR 4 (6), RMR 6 (56), RMR 7 (2), TAETRO 2 (22) and HD 2 (112). These are counts of triggered notes, not distinct samples.

Muted Chromium used Web Audio with a null sink. Both ZIPs selected together gave 47 advancing transports and 47 nonzero first scene buffers. Local Web Tracks agreed on all 1984 Tracks pattern end fields. Play all reached completion after 445 actual rendered buffers with playback durations shortened to 1 ms for that test. A separate normal-speed 3.84 s opening switched to the prepared second scene, then Stop cleared both sources. Layout fit 375 CSS pixels. Sound restored without autoplay and synced both ways. Simulated controller and mocked Web MIDI input selection passed. No device discovery or actual sound.

Clock and voice WASM memories were 1048576 and 17104896 bytes respectively. Browser JS heap observation after the accelerated run was about 107 MB, neither an upper bound nor a board budget. Per-project timings in audit.jsonl include VM overhead. No real-time capacity claim.

Independent Python ZIP comparison checked 380 Tracks and 156 Rhythm members. Only Bristol offset 747 changed from 67 to 43 and DN 1 offset 743 from 96 to 43 in the respective copies. Both converted returns equalled the edited NCS byte for byte. The original probes changed 112 to 43 and passed the same return test. Malformed ZIP and short NCS refused. Folder and standalone inputs passed. See browser.log for before and after SHA-256 values, links.log and transition.log for UI checks. No vendor files or audio distributed.
