# Crossing 1.5 · MIDI Room · 24 December 2026

Shared requirements miniMIDI-v2 5229c4c. Prior room R167 e844c31. Source labs/virtual-rig 32f29d8073026e2262912bc71c50084285d086a7 under labs/virtual-rig/r182. Common R178 e440397, Android 121a2e1. Unchanged MMP1 / M164 v1 and reference actions. Pack and project hashes in ROOM.sha256. [Instructions](README.md).

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| MIDI Room | room/server.mjs and [manifest](ROOM.sha256), manifest SHA-256 a5ef58339e28a8cf83573420175cd8454b65e195871666426bf6d6aace3cf6c5. bash r182/export.sh with fresh destination | Linux x64 Node 22.24, two independent Chromium 134 processes via loopback WebSocket, [browser and model](verified.log), [Android JNI host](jni.log) | Pass | Pass | Pass | Pass | Pass | Pass |

1. Zero initial monitor, G4 digital peak 0.0229 full scale after activation. B’s storage denial did not prevent opt-in or mute. Moon-Kite continued with the monitor muted.
2. Independent simulated MIDI and P85, channel 10, layered keys and Voice, shared master 83 → 86. APC sweeps paired, Grid Files changed the remote sound, fullscreen toggled. Duplicate seat, foreign role, remote sound and project controls rejected. Room model tested 136 GM choices and 64 pad trims at 0 and 100.
3. System start, both APC lamp windows, 4 → 5, 8 → 9 and 32 → 1. B saved A’s held key 71 at step 4. AAEEA with lengths 8 and 16 survived restart. R178 separately tested all lengths and eight entries.
4. Both clients ran the Android replay with blocks 480 and 127. Zero tolerance SHA-256 on 59 ordered deliveries, 400,000 stereo PCM16LE frames at 48 kHz, print and Hybrid edit. Separately, both clients shared a live one-second print, unload, new sound, queued overdub and undo. Live block fingerprints detect drift and are separate from exact replay comparison.
5. The fourth program now loads. Admission is heap-based. Reconnect under sustain, disconnected release, Panic, stale command rejection and fresh notes passed. Rejoining a looping overdub retained both takes. Private checkpoint recovery was stopped and preserved mix and selection.
6. Room.mmp → original Android JNI on Linux, both takes sounded, Android undo and Viola → AndroidRoom.mmp → Chromium with AAEEA and take 1 intact. Missing Dusk refused without leaving the room. Restored Hybrid transfer also passed the previous native verifier.

## Limits to carry forward

The server and each client render locally. Each instance starts at 64 MiB linear memory with growth capped at 128 MiB. Replay and transactional replacement can add instances. Inputs about 17 MB. Four-song model timing and size measurements are in verified.log. Six Crossing rooms maximum, two seats each. 20 ms blocks plus 25 ms monitor margin and network delay. Limit 1–10 seconds per print and 8 MiB private import. Rejoin journal bounded at 30 minutes or just below 16,000 actions. Save before limits. Restart discards server state.

Manual checkpoint only. No Android service, automatic crash recovery, raw library import or boot setting UI. Copy/paste shortcut is A-only. Android JNI covered copy/paste. Macro and label fidelity, physical control surfaces, speakers, WAN timing, memory exhaustion and load under six simultaneous rooms remain unverified. Virtual Rig should verify these separately before a wider deployment. Offer as an offline software comparison only. No change to public hosting.
