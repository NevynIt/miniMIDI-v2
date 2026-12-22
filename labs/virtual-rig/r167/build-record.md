# Crossing v1 · MIDI Room · 22 December 2026

## Common baseline

| Item | Revision or link |
|---|---|
| Baseline and previous set | [Crossing v1](../R164/baseline/COMMON.md), first coordinated release. R11 Session and Surface are retained. |
| [Requirements](../R164/baseline/one-minimidi.md) and build record | miniMIDI-v2 `8cd0528288160efd208dc3224f836f8e8f74dd8f`. No shared changes. |
| Player | labs/virtual-rig `1b2d4337a27f7948a8b3abcedb1964254c9f8c37`. Unmodified R164 live and replay WASM. APC browser panel from R157 `1cb16dff6f657c0baf29f5afb62c7a39b96ff009`. |
| Project, assets and actions | MMP1 / M164 v1. [Generation 2](../R164/reference/Crossing.mmp), [actions](../R164/reference/actions.inc), [asset and output digests](../R164/results/baseline.sha256), [expected events](../R164/results/events.csv). No migration. |
| Comparison | SHA-256 equality, zero tolerance on all 59 frame-stamped 12-byte events and 400,000 stereo PCM16LE frames at 48 kHz. Also compares the generation 3 and 4 projects. |

## Target results

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| MIDI Room | [miniMIDI-R167.zip](miniMIDI-R167.zip) · 938,766 bytes · SHA-256 `54da2ec9102d0c1fd71d59c91d493eec994fcc62a9237417525e7e6ea324cda3` · [recipe](README.md#reproduce) | Linux x86-64, Node 22.24.0, two Chromium 134.0.6998.35 processes. [Packaged runner](results/duet.txt) · [Labs port 8106](results/live.txt) · [resources](results/resources.txt) | Pass | Pass | Pass | Pass | Pass | Pass |

Source and tests are on labs/virtual-rig `e844c312f426bbc6e43dc9224fa1d5f8d7ea9ee1`, labs/virtual-rig/r167 and r11/server.mjs. Run `python3 r167/package.py` from labs/virtual-rig with the pinned inputs. Two consecutive packages matched byte for byte. Extract, enter MIDI-Room and run `node server.mjs`. Select **Play Crossing** in Session, then **Open seat B**. Use **Copy invite** for another browser. [Hosted room](https://ai.dweomyr.it/minimidi/virtual-rig/r11/crossing.html) checked locally through the existing lab port. The authenticated public edge was outside the offline run.

## Evidence by check

1. Cold browser, no audio context, zero digital blocks before G4. Opt-in produced a local peak of 0.02292 full scale with the output disconnected. Adding B left A playing. Six simulated ports, duplicate-seat rejection, wrong-seat MIDI, remote project replacement by B and sound control attempts checked.
2. Live channel 1, kit on 10, B’s pedal-free split, A’s layered key colours and B’s Voice page. Master read 86 on both after B nudged 83. B could mute independently with browser storage blocked. The application never requested device access.
3. System start, row and page LEDs at 4 → 5 and 8 → 9, jump to 32, wrap and stopped browse. A held the third-column pad across a beat. B’s exported SQP1 contained key 71 at tick 2,160,000, the original step 4. The replay also checks the held Detail target and 24 → 3 jump.
4. A cued the full replay via WebSocket. Both actual browsers ran the immutable check module at block sizes 480 and 127 and exchanged successful results. The native/VM loop and overdub matched after unloading and recall. Loading the printed project kept the shared transport stopped until B requested tape playback, producing a signal at A. Live monitor blocks were checked separately against the server with a rolling fingerprint. 118 overlapping blocks matched on port 8106. Replay actions run inside each check module, without timing the network as a sample clock.
5. The fourth load failed visibly. Freeing slot 2 allowed slot 3. Closing A’s socket under sustain caused a silent tail on B. Rejoin restored slot 3 and master 86. Panic, stale input rejection and a fresh note passed. The resource test also expires a peer by heartbeat and verifies its previous ticket was unusable. [Original R11 unit tests](results/unit.txt) and [hosted regression](results/hosted.txt) passed.
6. R164 Linux native generation 3 → real private browser file open → Hybrid via the live controls → Save As → R164 Linux native restart. Both the interactive and replay outputs were 505,342 bytes, SHA-256 `7f4221909c38c52b29cd113e16a18a382d56429bf6afec7c80726da872924230`. Native reopened generation 4 stopped with nine score rows and both takes. A valid directory with Dusk renamed reported Dusk.wav and preserved the session. Restoring the original fixed it. File contents and names stayed off the socket. The common replay verifies boot choice separately.

## Resources and differences to carry forward

The server and each client use one 2 MiB WASM memory for live play. A replay temporarily adds an 8 MiB WASM memory on each client, plus JS output copies. The server model measured 0.194 / 0.272 / 1.212 ms median / p95 / max per 20 ms digital block. Two instances matched all 1,440,000 frames during 30 simulated seconds. Tick JSON averaged 2,262 bytes/s per seat before framing or controls. Measurements exclude browser scheduling, networking, audio drivers and total process memory.

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| MIDI Room 1–3, 5 | Two seats, simulated APCs, channel keyboard and P85. Physical devices, internet latency and speaker output untested. | Muted Chromium on local WebSockets. 20 ms input blocks and initial 25 ms monitor margin plus network and browser delay. | Use separate profiles and local preview for comparison. | Virtual Rig · measure WAN delay separately before making live timing claims. |
| MIDI Room 4, 6 | Shared recall offers Crossing and Overdub. Local files open privately up to 600,000 bytes. General tape recording, SF2/Decent Sampler import, arbitrary routing and boot editing have no room UI. | The pinned replay prints, overdubs and undoes. The live ABI plays existing takes. | Save As before replacing or leaving. Use prepared MMP1 projects and the reference print. | Virtual Rig · verify writable tape and consent-based sharing when supported. |
| MIDI Room 5 | A reconnect replays the journal silently. Long sessions require a fresh project. | Join cutoff 30 minutes or just below 16,000 actions. Panic at 16,000. Empty rooms expire after about a minute. | Save locally and reload a shared project or start a fresh room. | Virtual Rig · verify longer sessions with bounded checkpoints. |

Offer this MIDI Room package for the Crossing v1 comparison within that scope. Recovery is **Panic → Resume** or **Rejoin**. Restarting the process discards rooms. No bench or physical playback was used. The nine-target release decision remains with the release index.
