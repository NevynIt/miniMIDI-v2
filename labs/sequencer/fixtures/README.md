# Atlas on Prism

[Play the 19.2-second comparison](atlas-prism.mp3) · [Download the events](atlas-prism.csv) · [Sequencer proposal](../SCOPE.md)

![Four passes of the same two bars. The third adds a higher voice.](atlas-prism.png)

**Use the same notes to compare different modules.** The first pass is the Lua lab's Atlas instrument. The next three use the DSP lab's Prism rack. The middle Prism pass adds eight high notes. One of those notes is 12 ms late on purpose.

This is an offline reference, made on 17 December 2026 with the local lab builds. A prepared score supplies the extra part and its removal.

**Play it yourself.** Open [the editable reply](atlas-reply.json) in the [workbench](../README.md), press Play, then Undo. For the real Lua and Prism handoff, run `make neighbours`. The [native rehearsal](../examples/jam.cpp) records a reply during lap one, plays it during lap two, then undoes the take for lap three. The 64-frame render matched the original hash below. This test runs on the host.

## What to replay

The CSV covers the three Prism passes. Frame zero starts at **4.8 s** in the MP3. The file is a small example for comparing implementations. It imposes no serialization format on the engine.

| Start frame at 48 kHz | At this point in the MP3 | Expected |
|---:|---:|---|
| 0 | 4.8 s | Source 1 plays the 28 notes of Atlas. |
| 230400 | 9.6 s | Both sources attack together. Source 1 plays key 50 and source 2 plays key 77. |
| 259776 | 10.212 s | Source 2 plays key 76, 576 frames after the grid line at 259200. |
| 460800 | 14.4 s | Only the original phrase remains. Its relative timings are identical to the first pass. |
| 691200 | 19.2 s | End of the score. All 92 note attacks have matching releases. |

Use the CSV row order for ties. Events fall in half-open blocks, including the first frame and excluding the end. Use separate source identities on MIDI channel 1. This score has at most one outstanding note per source and pitch. The future event interface also needs to handle overlapping attacks.

### A complementary test from the DSP lab

In one 64-frame block, play C4 at frame 4. At 24, release it and attack the same pitch with the same velocity. Release the second note at 48. Repeat with the block split exactly at 24. Both transitions at 24 must arrive in order, even though the gate looks unchanged afterwards. Then use two sources and disconnect just one.

This proposed test comes from the [voice-event discussion](../../../docs/firmware-research/10-voice-events.md#one-shared-test). The [Midnight Glass score](../../orchestration/BUFFERS.md#one-block-three-writers) adds three control changes. Both are separate from the listening comparison above.

## What was measured

The offline driver supplied the same 184 ordered events to the existing native and WebAssembly Float32 versions of Prism. Each run rendered 691,200 left-channel samples at 48 kHz. The native run also checked that no keys remained held. The comparison used the raw float samples before encoding the MP3.

| Block size | Native and WASM result | SHA-256 of either raw output |
|---:|---|---|
| 64 frames | Byte-identical | `6dff1cecd59d1740dce5539a28424e4bf4b054b1555f62535993464dd729e5ee` |
| 128 frames | Byte-identical | `5f5bce1d061c18a370d95ff86eb6cb7c96047866ff6416a11e14c3b0d8f5ecd0` |

**Changing the block size changed the sound.** The first difference was at frame 64. In a separate native comparison, setting the Motion modulation depth to zero moved the first difference to frame 36000. Also replacing the voice's end-of-block `done` with `ret` made the two block sizes match in that diagnostic copy. Both block-rate modulation and voice completion matter here. The original rack was left intact.

For the sequencer, compare event identity, order and absolute time across different block sizes. For audio comparisons, keep the patch, numeric profile, initial state and block size fixed. This result measures a renderer receiving prepared events. It says nothing yet about scheduling accuracy under load.

## Reconstruct the example

The source paths below refer to the **separate working copies** of the Lua and DSP labs on the experiment host. Their in-progress builds are independent of this branch. The CSV and MP3 can be used without either build.

1. In the Lua lab, run `build/console --cmd 'boot /flash/atlas.lua' --cmd status --export atlas.mml --wav atlas.wav 5`. The console reported zero Lua bytes and zero errors after boot. Read the tempo and 32 pattern entries from the checked settings image, using `Settings::encode` in `src/instrument.cpp` as the layout reference.
2. At 100 BPM, each sixteenth spans 7,200 frames. Skip the four rests. Use velocity 96 and release 7,199 frames after each attack, following the Atlas example's existing player. Repeat the two bars three times. Source 2 is a new illustrative part, specified in the CSV.
3. In the DSP lab, load `examples/prism.rack` fresh for each run. Deliver rows with block-relative offsets to `dsp::Rack::begin` and `run` for native playback, or to `web/machine.js` with `dist/FLOAT32.wasm`. Save channel zero as little-endian Float32. Keep every event, including multiple events at the same offset.
4. For listening only, prepend the first 4.8 seconds of the Atlas WAV to the native 64-frame Prism render. The Atlas intro has a gain of 1.14 and a 10 ms fade at the join. The MP3 is mono.

### Source fingerprints

- `lua-runtime/examples/atlas.lua` SHA-256 `7d1dbc9e0ead55758be1b8c14c8ed3fcb3cba8081a45214fabe91981853a8d8e`
- `dsp-vm/examples/prism.rack` SHA-256 `6e2818257d238d9f81a97f75e4b437533457e4afbfc7ae325ec22030a7d05b26`
- `dsp-vm/dist/FLOAT32.wasm` SHA-256 `f07bd363b275b67a84d77166ec52e2a48867b1a8121aa3ccbb1089f015fcd293`
- `dsp-vm/build-FLOAT32/libdsp.a` SHA-256 `7193c6f15ad1b0c8012af8de74b2a85c42862af77e4d9e727bb21c0482d7a3f1`
