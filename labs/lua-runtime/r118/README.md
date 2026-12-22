# R118 · Did the edit land?

[Open the musical console](https://ai.dweomyr.it/minimidi/lua-runtime/r118.html) · [Integration handoff](HANDOFF.md) · [Read the wire trace](results/transcript.txt)

**A lost reply did not duplicate the music.** The player replaced C5 with A4 at block 4,000. The client verified all 32 cells after reconnecting. In a separate run it missed the final decision too and stayed away for both repeats. The sequencer kept playing with no Lua runtime or browser polling.

## Play it locally

1. Choose **Run lost-reply test**. The first four seconds play D4–F4–A4–C5, the next two loops end on A4. Browser sound is opt-in. The test resets only the local simulation.
2. Paint any step or edit [reed.lua](reed.lua) and choose **Build draft**. Cells are numbered 0–31. Try `mm.note(6, 74, 84)`. Each pitched step holds one key and velocity. A second hit on the same step, a bad index or `while true do end` fails without publishing the partial draft. Apply publishes at the next local two-bar boundary. Read Alpha discards the draft.
3. Inspect any of the eight strips. Try `tone 96`, then `status` and `receipt` in the musical console. Choose Long room, request it, then drop Charlie’s vote and ask for Short room. The previous effect remains assigned. The local rack simulates worker votes and displays the actual R117 decision. Local sound comes from stock Fixed16 APC Live. No remote DSP returns are mixed into this preview.

The workbench starts as a local [WASM fixture](fixture.hpp) with an injected 48 kHz clock, 48 stereo frames per block and a 120 BPM factory loop. Actions advance the local clock. The preview plays the actual computed PCM. A compatible user-selected M1 device uses its own clock instead. Connecting stops local preview and disables local rehearsal controls. Sound preferences never arm or monitor hardware. No file save, raw command forwarding, automatic port selection, MIDI output or microphone access.

## What was observed

| Point in the take | Applied state |
| --- | --- |
| Frame 144,000 | The original loop’s step 24 sounds C5. |
| Block 3,999 | Revision 1 still reads C5. The accepted draft is ready. |
| Block 4,000, frame 192,000 | Revision 2 reads A4. Receipt 1 records exactly one publication. |
| Frames 336,000 and 528,000 | A4 sounds on both passes. The accumulated stereo checksums match the clean run. |
| Block 12,000 | After 8,000 disconnected blocks, H, R and Q independently confirm receipt and content. No write on reconnect. |

[Events](results/events.txt) · [Detached take](results/detached.txt) · [Fault checks](results/faults.txt)

The client treats a timeout as uncertain. It reconnects by explicit user action, then verifies boot, request, clip, base, deadline, digest, applied revision and bytes. A new boot or later request can leave the outcome unknown. Only the latest receipt is retained. Incoming panel changes invalidate a pending full edit. Reusing an ID with different content conflicts. Repeated commits do not publish again. An accepted complete edit can outlive a session. Partial uploads expire after 1,000 blocks or at their deadline, whichever comes first.

The browser tested a fake serial connection with fragmented replies. The native process and WASM agreed on 25 replies and 11 clock or PCM checkpoints. Tests cover all 24 chunk orders, detached drafts, duplicate and conflicting writes, stale generations and revisions, full TX, recording, late boundaries, Panic, live pedal over a sequenced unison, and a negative placement outcome. The fixtures use pinned Git objects and no R116 code.

## Control costs and the target decision

The same 64 data bytes can come from the grid or from a disposable Lua 5.4.8 state patterned on [R93](../r93/script.cpp). The only binding is `mm.note(step,key,velocity)`. It exposes no libraries. The compiler accepts up to 1,024 source bytes, a 16 KiB allocator and 4,096 VM instructions. VM hooks do not bound parser or native execution time. All authoring stays off the target. [The benchmark](results/bench.txt) checks byte equality for every compilation.

| Operation | Measured result |
| --- | --- |
| Load, run and close the example Lua state | Host median 6.67 µs over 1,000 runs. Peak requested heap 6,693 B native, 4,729 B WASM. Both returned to zero. |
| Precompiled form | 64 B, four chunks, one prepare and one commit. Host median 0.85 µs for six decoded commands including reply formatting. No device Lua state, job, stack or callback. |
| Publication with the clock running | Host median 0.10 µs for one pitch and 2.40 µs for all 32 cells. 2,000 accepted edits in 96,000 frames, zero player drops. |
| Cortex-M33 simulation | 19 instructions for an idle mailbox step. 233 for a phrase read on the music owner. 3,386 for its reply on the USB owner. A one-note change took 1,404 instructions, a dense change 18,600. |
| Digital Alpha build | The R105-M1 overlay adds 1,476 bytes through flash end and 1,936 bytes through SRAM BSS end. Main SRAM includes executable code. 159,964 bytes remain between BSS end and the heap limit before runtime allocations. |

[Arm instruction counts and component sizes](results/arm.txt) · [Linked comparison](results/link.txt)

Host times exclude physical serial and USB timing. Instruction counts include the measurement markers and are not cycles. R105’s installed digital duet had previously measured only 39 µs of slack in one block. The [R105 overlay](r105.patch) therefore uses a small live profile. A single cell can become a nonempty note during playback, retaining unrelated row IDs. Erasure and multi-cell changes return `cpu` at the boundary while running. They can apply while stopped. The unconstrained local fixture exercises full 32-cell replacement under playback. Neither profile touches Kit’s additional drum layers.

The overlay links the pinned R105 player, native USB MIDI, CDC and read-only drive. Its roster contains Alpha alone. A placement request returns unavailable without a fitted worker. The separate R117 fixture proves the vote path. These builds were never installed. Physical link timing, real worker returns, device enumeration and the remaining render margin with USB traffic are open.

## Reproduce from labs/lua-runtime

Use Bash, Git with the shared producer objects, a C++20 compiler, Node 22, Emscripten, Python Playwright with Chromium, Arm GNU and Unicorn 2.1.4. The link test uses the Pico SDK and the same pinned USB source cache as R105. All scripts are offline.

```sh
bash r118/build.sh
bash r118/web.sh
node r118/parity.mjs
python3 r118/package.py
/opt/browser-venv/bin/python r118/browser.py
bash r118/faults.sh
bash r118/bench.sh
bash r118/arm.sh
bash r118/link.sh
```

`make r118` includes the studio index and previous local workbench builds. `make r118-check` also runs the sanitizer, host timing, Arm and muted browser tests. `make r118-link` compares the two Alpha images in an ignored directory. To serve the built lab, use `python3 -m http.server 8108 --bind 0.0.0.0 --directory dist` if no existing lab server owns that port.

Pinned producers are the APC Live, Sequencer and Patchbay base `7abeff13487f`, the R117 rack `8824ebaa0cff` and the separate integrated digital R105 base `64061fdd9210`. The latter also contains the existing R96, R97 and sample player inputs. See [HANDOFF.md](HANDOFF.md) for all integration boundaries, the JS API and a minimal example.
