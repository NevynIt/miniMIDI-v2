# R46 · NIGHT 8

[Play the set and download the ZIP](https://ai.dweomyr.it/minimidi/mmedia/#r46) · [Manifest](manifest.json) · [Score](song.sqc) · [Ordered events](events.json) · [Setup](setup.lua)

Choose **Enable sound**, then **Play**. After a short rest, Reed plays D minor. Halo answers in the upper register while the Pocket kit moves from hats to a tom fill. Eight bars take 15.36 seconds. **Download ZIP** includes 18 files, 204,473 bytes unpacked. Unzip and move the whole folder. **Check folder** verifies the chosen copy locally. **Play** always uses the bundled reference. The browser never runs imported Lua.

## Reproduce from a checkout

From `labs/mmedia`, Node 22.12+ alone can create the exact pack in a fresh directory, check it and run the sampler tests. The builder refuses an existing destination.

```sh
out=$(mktemp -d)
node r46/pack.mjs build "$out/NIGHT 8"
mv "$out/NIGHT 8" "$out/JAZZ 90"
node r46/pack.mjs verify "$out/JAZZ 90"
node r46/check.mjs
```

Moving the folder preserves its performance name. [The recall test](check.mjs) also makes a separate Save As copy with `name` changed to `JAZZ 90`. It reopens both copies, checks the complete manifest and compares the audio. It then flips bit 0 at offset 128 of the copy’s 14,156-byte `Kit/Hits/Kick.wav`. Both the manifest and MMI1 reject the edit and a missing WAV. A changed setup path outside the pack fails. The original still verifies.

For the full offline test, use the [installed browser tools](../README.md#run-and-verify), a C++20 compiler, CMake, Ninja, Make, tar and Python 3. Everything builds in temporary directories. The lab page builds separately.

```sh
export PLAYWRIGHT_BROWSERS_PATH=0
bash r46/check.sh
npm run build && npm run snapshot && npm test
```

[check.sh](check.sh) regenerates the score, reloads it and compares every callback. Chromium rebuilds the MMI1 from the originals. Lua 5.4.8 runs the finite setup against [five test bindings](check.lua) in each directory and exits. [Native replay](replay.cpp) reads the score directly. The browser sampler uses the resulting event list. Both render through the same DSP-VM Ember insert. The browser test compares **every** ZIP entry with the CLI output.

## Handoff for one firmware

- **R47 · Sequencer.** [score.cpp](score.cpp) uses the [R04 writer and reader](../../sequencer/r04/project.hpp). The 6,819-byte SQC1 wraps SQP1 with eight tracks and eight slots each. Slot zero on tracks 0–2 plays once. The initial tempo cue is 125,000 milli-BPM at tick zero. Each quarter has 2,880,000 ticks. Clock is internal, send and remote transport are off, and recording defaults to Play. Recall stays stopped and unarmed. Boot selection belongs to the card separately.
- **R54 · Object Store.** Resolve every manifest and MMI1 path from the directory containing `manifest.json`. Each preset resolves WAVs from its own directory. The 3,986-byte reference manifest lists 17 payloads with byte lengths and eight-digit CRC32 values. Keep routes, mix, insert, settings and program identities on Save As. Revalidate on media change before binding. The fixture checker accepts the reference and renamed copies. It does not write a boot choice or implement transactional SD saves.
- **R55 · DSP-VM.** The 922-byte [R12 index](set.mmi) addresses 12 original files totalling 183,414 bytes. It has ten regions. All PCM is mono 16-bit at 22,050 Hz. On bank zero, PC 0 selects Reed SF2, PC 1 Halo Decent Sampler and PC 2 Pocket Decent Sampler. Each attack group begins with its PC because R12 shares one selection across channels. Keep the order of simultaneous messages. Bind Ember during setup after the native operator table initializes. A global player in the first host run captured a null drive kernel before main. Constructing it at first use fixed this. The [R12 WASM loader](../../dsp-vm/sampler/wasm.cpp) rebinds on load.
- **R61 · APC and OLED.** Use `kit.pads` in order for kick, snare, closed hat, open hat, clap, low tom, high tom and ride. Each produces increasing peaks at velocities 32, 64, 96 and 120. Use `NIGHT 8` and `JAZZ 90` as separate names. Preserve program numbers when a source fails.

The [R08 setup convention](../../usb-descriptors/studio/CONTRACT.md#setup-and-playback) informed this project. The proposed relative manifest adds external samples to the saved settings. The existing six-cover Studio catalog cannot load this as a drop-in MMS1. The setup calls use a test catalog and omit automatic start. The native harness receives verified paths and the fixed mix separately. Registering the sample set and waiting for Play in the integrated firmware remain integration work.

## Reference output

[events.json](events.json) has 350 rows in delivery order. Each row is `[absolute frame, track, status, a, b]` at 48,000 frames per second. Track and channel numbers start at zero. The end frame is exclusive.

| Frame | Expected event |
| ---: | --- |
| 0 | Tempo cue in SQC1. No MIDI yet. |
| 11,520 | PC 0, then D–F–A (50, 53, 57) together at velocity 74 |
| 17,280 | PC 1 and bell 69, then PC 2 and hat 42 |
| 92,160 | Start of bar two |
| 725,760 | Last three note releases |
| 737,280 | Eight complete bars |

The original, moved and named copies matched across 11,520 blocks of 64 frames, with 122 attacks, 122 note offs, five peak voices and zero steals, dropped layers, clipped samples or starved blocks. First nonzero PCM at frame 11,530. Both centered channels matched the same PCM16 little-endian SHA-256 before browser monitor gain.

```text
104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625
```

The native run uses R12’s 62 KiB attack and 50 KiB streaming split. File reads complete synchronously. Six layers and 800 kB/s are player settings. These offline checks establish content and replay equivalence. They do not measure SD latency, CPU deadlines or physical output. No hardware was used.

All music and [generated sources](originals.js) are original to this fixture and distributed with the lab’s [MIT license](../LICENSE). No user library or rendered audio is checked in. To intentionally revise the reference, run the score generator in `r46/`, capturing stdout to `events.json`, then run `node r46/refresh.mjs --update` from the lab. Review the new fingerprints and replay expectations before publishing.
