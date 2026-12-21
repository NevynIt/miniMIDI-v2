# R92 · Memory

[Patch eight bars](https://ai.dweomyr.it/minimidi/sequencer/memory.html) · [Editable take](fixtures/memory-1.json) · [Replay](fixtures/replay.csv) · [All runs](fixtures/cases.csv)

**One ordinary MIDI destination.** Keys starts the phrase. Pads joins at bar 3. At bar 5 Keys drops out of Memory while the other destination keeps receiving it. Follow the long mint C4 in the roll. Its release missed the cable by one frame.

1. Choose **The handoff**, press **Keep 8**, then **Replay**. Choose **Enable sound** to hear the delivered notes as the line moves.
2. Select event 5 and try **+10 ms**, **Undo**, or edit velocity and press **Apply**. The recorded history stays unchanged.
3. Choose **Fill the buffer**. The previous editable take survives. Try **No cables** and **Off** to compare an empty destination with an absent one.
4. Open the controller test. It runs in a separate WASM instance so the current take survives.

The page starts with an explicitly patched synthetic example. Each route edit re-runs that fixture from the start. Only **Keep 8** replaces the displayed copy. No device discovery, sound, microphone or user performance data.

## What reached Memory

| Source | Sent to the independent test counter | Written into history | Kept |
|---|---:|---:|---:|
| Keys · bars 1–4 | 157 | 132 | 27 |
| Pads · bars 3–8 | 56 | 42 | 41 |
| Dial · no cable | 12 | 0 | 0 |
| Total | 225 | 174 | 68 |

The synthetic [score](score.hpp) supplies all three senders. [R06 Patchbay](pin.py) at `abd3ff60a6b2` merges only active cables. The [adapter](relay.hpp) passes just `patch.block(tap)` to the recorder. The test counter aggregates counts. Memory never receives that block, a global bus or a table of routes. Neither score playback nor an armed track implicitly enters Memory. This follows the [routed input decision](../docs/adr/0001-record-the-routed-input.md).

[check.cjs](check.cjs) computes expected delivery from the authored schedule and cable changes independently of the C++ receiver. It compares all write counts and the ordered frame/message digest including evicted rows, then compares every recovered row, opening key, pedal, program, replay event and final receiver state. The hash is a diagnostic. Admission happens before history and opening state are updated.

- Omitting all unpatched sends, using the normal Dial or adding **4,096** unpatched moves produced the same 174 writes, hash `1230035011` and byte-identical phrase and replay. Even the Dial's pre-cut sustain and PC117 never entered the opening. Patching Dial alone admitted 12 messages and kept 10.
- All cables off gave zero writes while all 225 messages reached the counter. Omitting Memory removed its sink port altogether. Routing both players throughout yielded 106 phrase events. Routing all three yielded 116.
- An absent Pads endpoint in phrase bar 6 rejected seven sends. The cable became live again in bar 7. There was no backfill or automatic release. Repeated notes match oldest first by source, channel and key.

## Timing and capacity

At 48 kHz and 125 BPM a quarter is 23,040 frames or 2,880,000 score ticks. The phrase is the last eight complete bars at frame 829,536. It covers **[92,160, 829,440)**, 737,280 frames or 15.36 seconds. The first patch extends over the lead-in and the last patch covers 96 further frames. Apply a patch before the first event at the new downbeat. For simultaneous messages use cable insertion order, then original order within the cable.

| Relative frame | Observation |
|---:|---|
| 0 | Opening D4 held, A3 sustained by CC64, program 12. A new D4 arrives at frame zero. No extra attack is inserted. |
| 17 / 54 | Key-up for the earlier D4, then pedal-up. |
| 368,639 / 368,640 | Keys C4 on, then the cable comes out. Pads delivers PC27, CC74 and A♯2. The Keys release is absent. |
| 737,279 / 737,280 | Pads G4 on, then a release exactly outside the cut. Replay ends with Keys C4 and Pads G4 held. |

- A **128-row ring** and nine marks retain eight complete bars when all required rows still fit. Events after the cut also consume space. The default wraps past 46 old rows without losing the phrase. Adding 160 patched CCs asks for 228 rows and loses 101 because one post-cut release occupies the ring. Recovery reports `Overwritten` and preserves the previous take. Bursting Keys with only Pads patched still gives the original 54 Pads rows.
- [Memory](../include/mini/memory.hpp) uses R24 `7fff1c25ea95` history and editable takes, R47 `3027d79abf03` opening state and R83 `b46577500cb9` ordering and edit optimizations. Supply one logical source ID per endpoint, 0–15. This fixture uses one cable per source. Only short messages are supported. Opening metadata tracks 24 depressed strikes, 24 further sustained strikes, pedal by source and channel and latest PC by channel. It is not a full synth snapshot.
- Call `begin` on a known downbeat, `boundary` before deliveries on each played bar, then `receive(frame, position, midi)` only for explicit deliveries. After an upstream loss call `gap()` and start a fresh run deliberately. Out-of-order input, invalid source IDs or key-state overflow also invalidate capture. Removing a cable needs no call. Use `keepEight(phrase)` between blocks. A short, damaged or oversized capture leaves the last successful copy untouched.
- Replay into a new receiver seeded from `phrase.opening`, then call `phrase.replay(from, until, send)` with half-open frame windows. The callback receives offset, ID and MIDI. A live jump still skips earlier work. No implicit Panic, release generation or chase.

## Handoff for R32

`memory-1.json` rows are `[id, relativeFrame, originalTick, source, status, a, b]`. IDs break ties. The tick remains provenance after an edit. Source IDs 0, 1, 2 mean Keys, Pads, Dial. Opening keys use `[absoluteFrame, source, status, key, velocity]`. Pedal entries are channel bitmasks by source. Program entries are PC + 1 by channel, zero for unset. Replay CSV contains only actual events. The MIDI download uses 23,040 PPQ at 480,000 µs per quarter, one tick per frame. MIDI Port meta-events preserve source changes. The JSON carries the opening state. The MIDI file intentionally contains unmatched notes.

From `labs/sequencer` on branch `labs/sequencer`, with the R06 Git object available locally, use C++17, Node 22, Emscripten, Arm GNU, Pico SDK, CMake, Ninja, Python and Playwright Chromium.

```sh
make r92
make r92-sanitize test parity
printf '%s\n' 'run 15 252 0 48 1 0 0 0' keep 'edit 5 17893 65 112' 'play 53' undo | build/r92/run
```

`run` takes three 8-bit source masks, width, present, Pads disconnect, extra Keys CCs and test mode (0 ordinary, 1 omit off-route, 2 flood unpatched Dial). Bit zero is phrase bar 1. Expect event 5 at 17,413 initially and 17,893 after the edit, velocity 112. No other delivery changes. Open `build/r92/R92-Memory.html` directly or use `make serve` on a free lab port 8110. The installed desk links to `memory.html`.

Native and WASM matched 96 replies across 25 captures, widths 1, 7, 31, 32, 47, 48, 53 and 64. Chromium verified edits, MIDI parsing, JSON, isolation and 15 viewport widths. `make r92-arm` links [one offline program](firmware.cpp) per target with the same Fixed16 Patchbay, transport, optional sink, take and digital receiver. The host also executes that program.

| Internal SRAM link · Arm GNU 12.2, -Os | Text | Data | BSS | Total bytes |
|---|---:|---:|---:|---:|
| RP2350 Cortex-M33 Thumb softfp, nominal 150 MHz | 31,096 | 1,000 | 142,488 | 174,584 |
| RP2040 Cortex-M0+ Thumb, nominal 125 MHz | 32,424 | 1,044 | 142,956 | 176,424 |

The combined rig accounts for 120,112 bytes, Memory 14,640, detached take 7,224 and receiver 904 on both targets. Text includes the synthetic input. Section sums are link sizes, excluding runtime stack headroom. No flash payload, PSRAM, SD or physical device needed. Neither target ran on hardware. Actual clock, contention and deadline margins with full Studio I/O remain unmeasured.
