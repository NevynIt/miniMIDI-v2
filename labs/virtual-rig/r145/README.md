# Join the band · R145

[Open the rehearsal](https://ai.dweomyr.it/minimidi/virtual-rig/r145/) · [Save the standalone client](https://ai.dweomyr.it/minimidi/virtual-rig/r145/Join.html) · [Digital results](results/fixture.json) · [Browser results](results/browser.txt)

**R145 is offline only.** The page plays two independent copies of the R110 rev 6 player in WebAssembly. Both run locally. A physical pass needs its own exclusive R124 assignment. No board, USB port, card, drive, microphone or speaker was used for this result.

## Try it in a minute

1. Choose **Local** and **Play kit + Reed**. Watch four kick strengths followed by D4, F4, A4 and C5. The Alpha counters stay put. Sound is optional. The meter and MIDI log work muted.
2. **Join Alpha** and play the same phrase. Look for four Reed attacks and 24 more sends. **A S D F** also play the four notes.
3. **Start band**, then **Hold Dm**. The three key-ups have already gone out. Sustain holds the chord. Switch to **Local** or **Leave** and watch three live gates fall to zero, pedal up. Clip attacks continue. Rejoin and play one note. Check the same run and MIDI route and one more attack.
4. Choose **Stage +1**, **APC +1**, **Apply**. The simulated APC takes the panel, changes master from 83 to 86 and disconnects. The old browser turn is discarded. Use **−** to return to 83. This comparison checks the model's current value only. A change away and back can escape it.

The page keeps the band running across destination changes. Closing the entire page destroys its in-page models. The separate browser test keeps Alpha alive outside the closing tab.

## What passed

- The performance code at `labs/apc-emulator@0bf26225b8b2` matches the rev 6 source at `73a793162773`. R110 and `labs/probe-hub@2ad3f48fd371` (R111) agree on Alpha UF2 SHA-256 `22d83b1a9e0b60880b12e18082690adf7970862cbcd2bef2bd4a5ee923cdc628`. The pinned R96 host comes from `labs/usb-descriptors@e8289ff0df80`. The R116 contact tracker and permission request come from `r116/midi.mjs` at `31f21275b4d1`.
- [Build](build.sh) compiles the released Live init, drain, binding and render paths with R101, the embedded flash kit, fixed-point Patchbay, Sequencer and R105 answer logic. [Memory adapters](fixture.cpp) replace peripherals and return a composed Delta answer. No filesystem, command console or USB driver runs in WASM. This reuses the integrated player's code without a firmware change.
- At 48 stereo frames/ms, the 16 s SHOW checks match both releases. CRC32 is `2e57a821` without Delta and `cdca5ba3` with the simulated worker, 109 flash strikes each. Isolated kick peaks were 722, 1449, 2175 and 2877. Relative K8 reproduced 83 → 86 → 83.
- [Deterministic replay](prove.mjs) sent the [same score](player.mjs) to each destination. All 153,600 stereo PCM16 frames matched over 3.2 s, CRC32 `749fd5d1`, peak 3913, 66,455 nonzero frames. Browser timers and physical USB timing can differ. This is a fixed-time render comparison.
- [Muted Chromium](browser.cjs) used two fake Web MIDI outputs, an unrelated port, denied permission, duplicate and reversed selections and a simulated disconnect. The normal tab close actually ran the browser exit handlers. A separate WASM player accepted 34 packets through closure, ending in cable 0 `b0 40 00`. Live gates fell from 3 to 0. Session 21 and run 1 survived, the clock and backing advanced, and the route was unchanged. Reopening sent nothing. The next repeated keydown gave one attack. The hosted page and its download matched the local file byte for byte. Audio testing used a disconnected meter with a silent sink and muted browser.
- **Failure to deliver the last pedal-up leaves three notes held after one second.** True modeled USB detach cleared them. Browser close does not detach USB. Use **Release** before leaving in ordinary use. A crash, permission loss, disconnected port or lost packet can defeat cleanup. There is no automatic replay or reconnect. Verify at the player before retrying.

## Repeat offline

From `labs/virtual-rig` on this branch, use the local Git objects pinned in [build.sh](build.sh), Python 3, Emscripten, Node 22 and Playwright Chromium. Set `R145_GIT` to an alternate local repository containing the pinned objects if needed. No downloads or board SDK build are required for `check-join`.

    make check-join
    make check-hosted
    node r145/review.test.mjs --example > build/r145/example.json
    node r145/review.mjs build/r145/example.json
    sha256sum build/r145/Join.html

The example uses a fresh WASM run with synthetic peripheral fields. The checker also rejects eight incorrect or missing observations. Hosted checks start a temporary local server. `node r145/browser.cjs --live` checks the running lab on port 8106.

## R124 operator card · separate future assignment only

Verify the live reservation, latest handback, primary BENCH and R9-NIGHT rules, STOP and SILENT before any physical work. Preserve the installed player. Use digital observation, closed USB audio and disabled physical outputs. Check Alpha's identity, revision and cable labels independently. Do not select by enumeration order. If the build, state or permission cannot be established, hold the physical check.

**Preflight.** Compare the delivered file with the local build. Use a foreground desktop browser. Try the local phrase first with sound off. Only a downloaded file opened directly offers **Find MIDI outputs**. The hosted page blocks MIDI. Allow ordinary Web MIDI only. Require two distinct confirmed R110 outputs, Keys on cable 0 and Panel on cable 1. No input, SysEx, serial, probe, storage or audio endpoint is requested. If the browser hides the names or denies access, record the gap. Do not substitute another device.

**Starting state.** Flash Live, MIDI page 0, transport stopped, SHOW and recording off, all Shift and other contacts up, master 83, no competing owner. The R110 player card specifies a fresh operator Play to unlock after Panic. Confirm unlocked and stopped before the test. The browser never issues Play, Stop, clock, Panic, a global reset or a card command. For the backing use ordinary Play. SHOW ignores incoming keys.

**Independent observations.** The assigned operator may save one redacted line per reply from `band`, `panel`, `meter`, `ui` and `iso` at each stage using existing approved tools outside the browser. Use arrays of strings keyed by stage as in `example.json`. Wait at least 50 ms for dispatch and publication, preferably 250 ms or longer. Do not reset counters between stages. Keep the browser focused during sustained holds. Focus loss itself releases contacts. Confirm the closed card, no Panic, no new conflicts, drops, stale events or rejects, stable epoch and normal page at every step.

| Stage | Action and expected observation |
| --- | --- |
| ready | Explicitly join native MIDI. Both send counters start at zero. |
| phrase | Let **Play kit + Reed** finish and wait a second. Expect 16 panel and 8 key sends, PCM pc +24, pads +8, notes +4, flash hits and nonzero PCM increasing, no held gates. |
| up, down | One K8 **+**, then **−**, separate readings at 86 and 83, one PC event each. |
| held, left | **Hold Dm** adds seven PC events and three held gates. **Leave** adds one pedal-up and clears all three. Stop here on any mismatch. |
| band | Separate operator starts ordinary backing while browser is detached. Verify playing and signal. This interval has its own traffic baseline. |
| joined, chord | Explicit join adds zero sends, then **Hold Dm** adds seven PC events and three note-ons. |
| closed | Supervised clean tab close under sustain. Expect one PC event and continued playing and signal. Treat a missing release as a failure. Follow the operator's approved Panic procedure if needed. |
| rejoined, fresh | Reopen, select and confirm the same ports. No new sends on join. Tap **S** once for two PC events and one attack request. |

Run `node r145/review.mjs saved.json` privately. This checks aggregate evidence only. Finish with the current operator handback procedure and independent idle verification.

## Limits of rev 6

- The native path is send-only. No lamp return, parameter acknowledgements, mixer revisions, atomic stale-edit resolution, session identifier or USB PCM return reaches this browser. The client hides model readings on native join. R116's optional lamp and editor extensions do not apply. The model verified APC priority, equal-note takeover, a rejected PC turn and Panic lock. A real second controller and its lamps remain unverified. R111 had no physical APC.
- Rev 6 shares the key and panel owners between PC and APC. A higher-priority APC can displace PC. A PC event may count at ingress and still be refused by the player. A browser cannot release only its own notes if other PC clients share that origin. Keep one PC sender. Check the real owner and master independently before and after any separate APC edit.
- BAND held counts all gates. PCM pedal and held describe the library sampler. BAND frame tracks SHOW. PCM ms measures rendering. With backing active, these readings alone cannot prove individual releases, transport phase, route identity or an uninterrupted run. A separate observation is required for those claims. The stronger checks here use model internals.
- The standalone client uses the flash band. File delivery by the panel, native browser permission, cable placement, real timing, audio hardware, physical Delta and USB or SD sample loading remain outside this offline test.
