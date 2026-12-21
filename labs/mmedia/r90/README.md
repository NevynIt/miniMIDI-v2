# R90 · One Reed, three editors

[Open the Reed workbench](https://ai.dweomyr.it/minimidi/mmedia/#r90) · [Manifest](manifest.json) · [Edited state](results/state.json) · [Digital replay](results/replay.json) · [Load costs](results/cost.json) · [Linked sizes](results/links.csv)

**Recommendation for review** — Keep the sound, program, setup, controls and optional rich page together. Keep one applied state in the instrument, one file for explicit saves and a small recovery editor in flash. Compared with carrying this rich page in flash, the small page saves 5,632 linked bytes per tested build. Keeping only the rich page on the card would save the fallback cost but lose editing when the page is damaged. These are fixture results for Jill's design discussion.

## Try it

1. Open **Reed editor**. Use **Enable sound** and **Play** beside the waveform for an optional browser preview. Increase Drive once with the slider's right arrow, then increase Tone once with APC K2. Choose **Save to card**. The card remounts and both views show revision 3.
2. **Move folder** renames `REED` to `NIGHT KEYS` on an 8 MiB FAT16 volume. **Remove page** deletes `EDITOR.HTM`. Increase Level once in the flash editor. Save, restore the page, then reload. Expect revision 4, Drive 92, Tone 48, Level 81 and per-channel PCM CRC32 `ec93d379`.
3. Under **Test a damaged copy**, try each fault. The active unit and card stay usable. **Reload** discards edits since the last save. The simulated card lives only in this tab. The ZIPs and **Export state** capture the current values, including unsaved edits.
4. Unzip **Full ZIP** and open `EDITOR.HTM` directly. Use **Open state** on the folder's `state.json`, then **Export state**. The standalone page starts from factory values until a file is selected. The standalone [fallback](tiny.html) takes the same JSON in its text box. Paste and tab out, or copy back the edited JSON. Transfer between standalone pages is explicit. In the workbench, both pages receive applied values automatically.

**Save playable HTML** exports the selected editor and current values with a self-contained browser preview. This extra file is separate from the measured ZIPs and flash image. The scope on the right plots real digital samples. The amber curve on the rich page illustrates the controls. No physical SD, MIDI, speaker, microphone, USB or probe access is required.

## Minimal folder and shared state

The builder uses [R46 NIGHT 8](../r46/README.md) at `a26b3941703a`. Its original, redistributable [Reed sound](../r46/originals.js) is bank 0, PC 0. Only this program is included. The [MIT license](../LICENSE) covers the fixture. The builder refuses an existing output directory.

```text
REED/
  manifest.json       miniMIDI.instrument v1, id reed, relative names, sizes and CRC32
  Keys/Reed.sf2       Generated 22,050 Hz mono PCM16 SoundFont
  REED.MMI            123-byte MMI1 with one relative source
  EMBER.DSP           DSP-VM source
  EMBER.DVM           423-byte assembled image
  setup.lua           Finite setup and controller binding
  presets.json        Felt, Reed and Brass
  apc.json            R68 Voice controls
  state.json          Only mutable file
  LICENSE.txt
  EDITOR.HTM          Optional, omitted from the minimal ZIP
```

[Factory state](state.json) has revision 1. This is the edited example.

```json
{"id":"reed","version":1,"revision":4,"heat":92,"tone":48,"level":81}
```

| UI name | State key | APC knob and CC | Ember CC |
| --- | --- | --- | --- |
| Drive | heat | K1 · 48 | 74 |
| Tone | tone | K2 · 49 | 71 |
| Level | level | K3 · 50 | 7 |

- **For surface integration** — [controls.cpp](controls.cpp) owns the revision and three integer values in 0–127. The browser uses its WASM build. Absolute edits include the observed revision, e.g. `{"rev":1,"key":"heat","value":92}`. A preset uses `{"rev":1,"preset":0}`. Each applied change advances once. Stale and invalid edits leave values intact. No-op edits and saturated turns keep the revision. Revisions run from 1 to 2,147,483,647 without wrapping. An explicit open replaces the snapshot. There is no distributed merge or reconnect protocol.
- **APC** — R68 (`baf530e65e5c`) supplies the layout convention. Shift + Select and pad 24 select Voice. The simulation starts on Voice. Cable 1, status 176, data 1 or 127 steps the latest value by +1 or −1. Cable 0, sustain, K8 Main and other messages pass through untouched. The preset picker and editor choice stay local.
- **For storage integration** — Resolve all names relative to the folder containing the manifest. [instrument.js](instrument.js) checks every reference before resolving paths, verifies payload sizes and checksums, reopens the MMI1 and validates state before replacing the active instrument. A missing or changed optional page selects the fallback. The test rejected 21 cases, including all eight damaged mandatory assets, a missing sample, a wrong package version, five invalid paths and six invalid states. In each case the last working unit rendered the same PCM. File checks detect accidental changes. They provide no authentication. The test loader accepts this specific reference. Saving, selecting a boot program and recovery after interrupted writes remain separate storage concerns.

## Digital results

[Native replay](replay.cpp) runs the packaged Lua 5.4.8 setup with four local test bindings, a 20,000-instruction hook and no standard libraries. It opens the verified MMI1 and SF2, loads EMBER.DVM into both effect instances and sends parameters from the same C++ state. Only the generated fixture enters that harness. The browser uses the R46 sampler with its compiled Ember effect. It never executes imported Lua. The sandboxed page sends edits and receives readback through its parent.

R76 (`cc62abd4e357`) informs the Fixed16 and block choices. The native sampler uses a 32 KiB cache, six voices and the R46 800 kB/s setting. The two-bar probe takes track 0 of NIGHT 8 in order, including its initial rest. At 48 kHz it covers 184,320 stereo PCM16 frames in 2,880 blocks of 64, with eight attacks. The test checks equal left and right channels and compares every sample between native and WASM. All six cases matched with no steals, starvation, missing regions, clipping, drops or active tails.

| Applied values in Drive, Tone, Level order | Peak | Per-channel CRC32 |
| --- | ---: | --- |
| 91, 47, 80 · factory | 14,186 | 38df0953 |
| 92, 47, 80 · page | 14,316 | 42465b4e |
| 92, 48, 80 · APC, also after move and page removal | 14,318 | 31efdbd0 |
| 92, 48, 81 · fallback and restored page | 14,497 | ec93d379 |
| 119, 104, 92 · Brass | 20,834 | cae3fdf7 |

### Storage and host load

[card.cpp](card.cpp) and [volume.js](volume.js) use real FatFs operations on an isolated memory image based on R65 (`45009875cc35`). Each cold filesystem remount includes metadata reads. The table counts 512-byte sectors and 1,024-byte file allocation units, excluding directory and volume overhead from file allocation. Both opens wrote zero sectors.

| Default pack | Files | Payload B | File allocation B | Sectors read | Mount + open median / p95 | Through first block median / p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Full | 11 | 64,001 | 72,704 | 161 | 0.410 / 1.629 ms | 1.568 / 2.940 ms |
| Minimal | 10 | 57,293 | 65,536 | 147 | 0.382 / 1.134 ms | 1.419 / 2.298 ms |

Linux x64, Node 22.24.0, five warmups then 51 trials per layout. Times include validation and state instantiation. The final column also includes fresh sampler creation, controller values, a note, refill and the first nonzero 64 frames. Volume construction, DOM layout and physical I/O are excluded. The separate native setup timer covers local file reads, sample validation, binding and Lua from script open through VM close. Its 30 runs gave median 337 µs and p95 532 µs. Do not combine these host measurements into a board estimate.

### One firmware

[link.sh](link.sh) follows R34's external-page comparison (`016504b01b15`) using R76's isolated Studio build helper. It links stock Studio (`68a258cb8d29`) and three variants from the same sources for both Arm targets. The test verifies actual page bytes in the read-only drive image, reads the flash end and static RAM boundary from linked symbols and checks the map. The final variant retains all five state entry points through section garbage collection.

| Target | Stock flash B | Tiny page Δ B | Rich page Δ B | Tiny + state Δ flash B | Tiny + state static RAM B |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pico 2 · RP2350 | 1,441,864 | 1,616 | 7,248 | 1,968 | 179,532 (+16) |
| Pico · RP2040 | 1,455,140 | 1,616 | 7,248 | 1,952 | 183,840 (+16) |

The raw pages use 1,458 and 6,708 bytes. Neither page alone changes static RAM. Both builds use internal RAM only. The 8 MiB card model is independent of the target's proposed PSRAM. This measures a linked fallback in Studio. The board transport, live SD loader, Lua bindings, heap and stack peaks, power-loss recovery and contention on fitted hardware remain unmeasured. No board was flashed. The main integration risk is publishing a stale editor write after a package change. A device bridge should bind edits to the installed instrument instance as well as its revision.

## Reproduce offline

Use Node 22.12+ from `labs/mmedia` to create the full folder, move it and verify the minimal version.

```sh
out=$(mktemp -d)
node r90/pack.mjs full "$out/REED"
mv "$out/REED" "$out/NIGHT KEYS"
node r90/pack.mjs verify "$out/NIGHT KEYS"
node r90/pack.mjs minimal "$out/REED"
cp r90/results/state.json "$out/REED/state.json"
node r90/pack.mjs verify "$out/REED"
```

For all checks use the Labs checkout with the pinned Git objects, C++20, CMake, Ninja, Make, Python 3, Emscripten, Arm GNU tools, Pico SDK, vendored Lua and the installed browser dependencies. The check prints a temporary results directory and keeps all compiler output there. It compares rebuilt modules, deterministic replay, edited state and linked sizes with the recorded files. Timing varies by host.

```sh
bash r90/check.sh --links
export PLAYWRIGHT_BROWSERS_PATH=0
npm run build
npm run snapshot
npm test
```

Omit `--links` for the host-only check. [Browser tests](../tests/reed.spec.js) exercise both local HTML files, the live controls, narrow screens, ZIP round trips and rejection paths. Use `npm run serve` to serve the built workbench on port 8107 if the lab server is down.
