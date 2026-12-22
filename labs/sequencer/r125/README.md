# After you · R125

[Open After you](https://ai.dweomyr.it/minimidi/sequencer/after-you.html) · [R122 stereo canon](CANON.md) · [Portable score](hesitation.hpp) · [Memory adapter](phrase.hpp) · [Timing](fixtures/hesitation.csv) · [Render checks](fixtures/renders.csv)

**Play a little late. Let the grid take the first solo. Answer it the way you actually played.**

| Try this | Listen for |
|---|---|
| Enable sound, choose **Trade places**, then **Loop** and **Play** | At the break, Bell leads on the right. Reed answers a beat later on the left. The two parts switch roles in bar six. |
| Switch between **As played** and **On grid** | The same Reed voice plays either timing. The played F4 starts 51 ms later and lasts 75 ms. The grid holds it for 103.75 ms. |
| **Live chord** → **Clear** → latch C4, E4, G4 → **Play chord** | The keys lift. Delta answers C5, G5, E5, C5 over the break. |
| **Keep reply** → select a note → **−** or **+** | The answer plays alone in Reed E. The worker is off. Download **Reply**, then **Open take** to bring it back. |
| **Stereo canon** → choose Alpha or Charlie → **WAV** | Each four-second export matches the first two bars of its R127 sender, including the signed clicks. |

Sound needs an explicit gesture. The page renders locally. It never opens MIDI, USB or a microphone.
**Shift + Record remains experimental for capture.** It still starts SHOW in the pinned APC player.
The lab uses an explicit Keep reply action. No controller mapping changed.

## One moved onset

Use the [R106 player card](../r106/README.md) with [these 48 gestures](fixtures/hesitation.csv).
All times are 48 kHz stereo frames from Play, starting at zero. At 120 BPM one frame is 120 score
ticks, a sixteenth is 6,000 frames and a bar is 96,000. Windows exclude their end. Use file order
for ties. The control matches all 204 R106 sink messages and stereo CRC32 `8be76c78`.

| F4 | Attack | Release | Gate | Offset from the grid |
|---|---:|---:|---:|---:|
| R106 control | 30,048 | 36,048 | 6,000 | 1 ms |
| R125 hesitation | 32,448 | 36,048 | 3,600 | 51 ms |
| First recorded repeat | 222,000 | 226,980 | 4,980 | 0 ms |

Gesture 12 alone moves by 2,400 frames. Its release stays put. The two stereo renders first
differ at frame 30,050. Live still writes F4 with velocity 64 to zero-based step 5. All four cells
stay at steps 0, 5, 16 and 23 with velocities 32, 64, 96 and 127.

```cpp
// Include r125/hesitation.hpp and keep its sibling r106/rehearsal.hpp.
// Once per 48-frame block, before the existing Live input drain.
while (index < r106::count && r125::hesitation[index].frame == frame)
  send(r125::hesitation[index++]);
```

[Played + grid](fixtures/played-grid.json) keeps the entire eight bars. The played line uses source 0
in bars 1–2. The grid line uses source 1 in bars 3–4. The [break score](fixtures/trade.csv) references
the original row IDs. Only the derived answer gets a one-beat shift. Drain the first line into Reed
and the second into Bell. The source clip rests during the exchange. Kit and Bass stop at 384,000
and return with the original clip at 576,000. Stop is at 768,000. The post-return MIDI sequence is
identical to the hesitation pass.

## What reached Memory

| Cables to Memory | Keys offered | Grid offered | Delta offered | Kit offered | Rows kept |
|---|---:|---:|---:|---:|---:|
| Keys and grid | 18 | 24 | 0 | 54 | 42 |
| None | 18 | 24 | 0 | 54 | 0 |
| Delta only, Dm7 | 42 | 24 | 8 | 54 | 8 |

The unpatched and patched hesitation renders are byte-identical. Memory never listens to the whole
mixer. In the host harness, the pinned player has already sealed its ports. A second **offline**
Patchbay instance takes its processed source blocks and delivers only explicitly connected messages
to the R92 sink on the same clock. [portable.cpp](portable.cpp) shows the one-graph version. Allocate
the destination before submitting the graph, bind `Inputs` to the actual Keys, Reed E and Delta port IDs
(14, 6, 20 on this pin), then supply its merged block. A bad port, cable, lost packet or out-of-range
offset invalidates recovery. The previous good take survives.

The `memory-1` files use the R92 envelope. Each row is
`[id, frame, tick, source, status, data1, data2]`. Source 2 means Delta. Preserve the MIDI
bytes, frame and ID. Rows sort by frame then ID. This rehearsal starts at frame zero with no
held keys or pedal. A pitch edit changes the attack and its matching release. To move a row in
these files, update both frame and tick. The browser test moves the F4 attack exactly one frame.
This four-note editor accepts complete monophonic lines from this 120 BPM exercise. It rejects
incomplete pairs. The original Memory take keeps the later polyphonic chord and pedal intact.

## A reply after release

The [chord variant](fixtures/chord.csv) deliberately moves the Kit and Bass **buttons** half a beat
earlier to 324,000 and 330,000. Their musical cut stays on bar five. A later scene change would
invalidate the pending reply. The original and hesitation tests keep R106's button timing.

| Held on Reed | Asked | Released | Response | Target | Result |
|---|---:|---:|---:|---:|---|
| Cmaj7 | 240,000 | 252,000 | 287,952 | 288,000 | One block left, rejected as late |
| Dm7 | 336,000 | 348,000 | 348,048 | 384,000 | Four notes accepted |
| Gm7 | 624,000 | 636,000 | 624,048 | 672,000 | Bad CRC, rejected |

The R105 adapter polls live voice owners, excluding a simultaneous C5 from the grid. The R104
worker composes from that packet after the keys have lifted. The response delays and corruption
are injected. The client, CRC check, tag checks, scheduling and voice engine are the pinned C++.
Only accepted MIDI is captured. In the CSV, `gesture` carries cable, status and two data bytes.
`ask` lists the polled pitches. Response rows name the target frame. `delta` carries the Live source
ID, status and two data bytes. The two misses produce zero Delta notes.

| Captured pitch | Original on → off | Local on → off in E | Velocity |
|---|---|---|---:|
| D5 | 390,000 → 402,000 | 6,000 → 18,000 | 95 |
| C6 | 420,000 → 432,000 | 36,000 → 48,000 | 70 |
| A5 | 438,000 → 450,000 | 54,000 → 66,000 | 95 |
| D5 | 468,000 → 480,000 | 84,000 → 96,000 | 70 |

[Original reply](fixtures/delta.json) → [B♭5 edit](fixtures/delta-edit.json).
The empty, stopped headless pattern on track 2, slot 4 gets four rows with the complete captured
gates. Each row has a stable ID for `Sequencer::update`. Occupied targets are refused. Only
the embedded Reed plays, with four sample starts and zero worker requests. The second pitch
changes from MIDI 84 to 82. First differing PCM is at local frame 36,002. Reloading the edited
take reproduces every stereo sample, CRC32 `6fb38396`. These are in-memory score edits. No
firmware slot or user project is overwritten.

## Reproduce offline

From `labs/sequencer` on branch `labs/sequencer` with the local Git objects, C++20, Node 22,
Python, Emscripten, Arm GCC and muted Playwright Chromium available, run

```sh
make r125                 # model, native, WASM, Arm objects, browser and lab bundle
make r125-sanitize        # repeat the musical cases with ASan and UBSan
make test                 # sequencer core
/opt/browser-venv/bin/python tests/sound.py  # all installed lab pages in this checkout
```

Open `build/r125/After-you.html` directly for the single-file version. `build/r125/*.pcm` are
private digital renders, interleaved S16_LE. To replay a portable edit without any browser,
run the following after building. Mode 6 loads the answer, -1 keeps its pitches and the last
number is ignored. Use `6 1 82` with `delta.json` to perform the same edit directly.

```sh
python3 -c 'import json,sys,csv; csv.writer(sys.stdout).writerows(json.load(sys.stdin)["rows"])' \
  < r125/fixtures/delta-edit.json |
  build/r125/run 6 -1 0 build/r125/reopened.pcm >build/r125/reopened.csv
cmp build/r125/reopened.pcm build/r125/edit.pcm
```

- **Pins** · Sequencer R92 `7f36d6c67f23`, R106 `7fedc261542f`, APC R105 `64061fdd9210` with
  the R101 embedded flash player and Fixed16 Patchbay, Stack Boot R104 `2108a8d2c362`.
  See [CANON.md](CANON.md) for the R127 and R120 model bindings.
- **Evidence** · Eleven native and WASM cases agree byte for byte, including the event logs.
  The R106 baseline is unchanged. The exhaustive browser-engine test covers all 162 nonempty
  selections of up to four of the eight white keys and replays every accepted reply. Peak
  magnitude across the listed reference renders is 14,336. No dropped events or sequencer
  overflow. MIDI timings are distinct from the first changed sample.
- **Footprint** · Cortex-M33 and Cortex-M0+ objects each reserve 12,080 bytes for Memory,
  4,152 for the saved phrase and 784 for the answer score. That is 17,016 bytes of zero-initialized
  storage plus a four-byte initializer entry. The existing sequencer, stack, mixer and device
  drivers are outside that measurement. No desktop PCM buffers enter the portable object.
- **Limits** · All inputs were simulated. All audio stayed in memory, local files or a muted browser
  with no audio sink. No actual keys, physical Delta, USB, SD, speakers or microphones were used.
  USB latency, hardware timing, DMA, full-firmware memory headroom and installed playback remain
  unmeasured by this round.
