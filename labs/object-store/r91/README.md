# R91 · One song, two instruments

[Try Restore](https://ai.dweomyr.it/minimidi/object-store/#restore) · [Results and hashes](results.json) · [Service](restore.cpp) · [Checks](check.py)

**Keep the score intact and bind its tracks to the receiving rig.** This let all 122 NIGHT 8 notes play on Soft Keys even with Chime.wav missing. Full restore reproduced yesterday’s sampler render byte for byte. Everything ran offline through a digital sink. No hardware, speakers, audio devices, microphones or personal media were used.

## Try it

The page starts after a snapshot and opens a song preview. **Reset demo** and **Take snapshot** repeat the capture on a fresh virtual card. Turn on **Allow shared destinations** under **Song only** to send two or three tracks to the same Soft Keys channel. With it off, duplicate assignments block the preview. Each track still needs a destination. Cancel a preview and check the write counter. Apply changes RAM only.

1. Choose **Song only** and **Apply song**. DAYBREAK keeps its synth and the other settings below. Compare the two peak envelopes, each scaled to its own peak.
2. **Save as REMIX**. Restart still opens DAYBREAK. Select REMIX and **Set boot** to change this. Saved names follow the latest committed version. A restart always loads stopped and unarmed.
3. Choose **Full performance**. Hide Chime.wav and try both modes. Damage the score to block both. Return to all files present and apply the full rig. Interrupt a replacement and inspect the reopened version before retrying.

| Working state | DAYBREAK | Song only | Full restore |
|---|---|---|---|
| Score | 2 bars at 100 BPM | NIGHT 8 at 125 BPM | NIGHT 8 at 125 BPM |
| Channels and output | 5, 7, 12 · aux | 5, 7, 12 · aux | 1, 2, 10 · main |
| Programs | Soft Keys × 3 | Soft Keys × 3 | Reed, Halo, Pocket |
| CC for level, monitor, record | 74, 71, 11 | 74, 71, 11 | 7, 10, 91 |
| Monitor, record, start | PC, aux, Play | PC, aux, Play | keys, PC, first note |
| Insert and level | Low-pass, 58% | Low-pass, 58% | Ember, 72% |
| Frames / events / attacks | 230,400 / 24 / 8 | 737,280 / 350 / 122 | 737,280 / 350 / 122 |
| Peak voices / absolute sample | 1 / 585 | 7 / 2,763 | 5 / 14,862 |

## Evidence

- R46 `a26b3941703a` supplies redistributable NIGHT 8. The 18 files of the captured JAZZ 90 match R65 `45009875cc35`’s replacement fixture through its original reader. They total 204,469 bytes. `RIG.JSON` adds 415 bytes, making 204,884 payload bytes across 19 files, excluding directories, allocation slack and commit records. The native adapter accepts only an unlinked private 8 MiB R65 FAT16 file. The browser has an independent copy in memory.
- The song needs the valid commit, the 6,819-byte `song.sqc` and a resident three-part target. Full restore checks all 19 files. Song only can ignore missing or altered sampler files and a damaged rig description. Both modes check the selected dependencies again at Apply. A stale target, absent card, damaged score or busy transport blocks application. No automatic remap or program fallback occurs.
- [The replay](render.cpp) uses Sequencer `3027d79abf03` and DSP-VM R64/R76 `cc62abd4e357`. It checks every delivered event against R46’s ordered list, translating 106 program changes to Soft Keys (3) and matching all attacks and releases at the original frame. Swapping the first two channels changes the MIDI trace and leaves the identical Soft Keys timbres sounding alike in the digital mix. Pre-level full PCM matches the R46 reference `104d387fbc02…`. After level the full hash starts `b57b23517b69` and the selective hash `901a34cf1ebe`. There were zero fallbacks, renderer errors, clips or cuts in these replays.
- All **272 commands** match for native in-memory bank, native paged bank and WebAssembly, including the complete FAT16 image hash after every command and **16 renders**. Hash inputs are one signed 16-bit little-endian channel at 48 kHz before and after processing, and five little-endian 32-bit words per delivered event (frame, track, status, data 1, data 2). The first frame is zero. No PCM leaves the test.
- **18 targeted interruptions** cover capture, new save, replacement and boot. Each run copies the resulting bytes into a fresh file descriptor, discards the mount and cold-loads. Four lost acknowledgements exposed a complete new commit. The other 14 retained the previous selection or no new entry. Three divergent FAT mirrors forced read-only mounts. No automatic repair. R65 separately repeats its 4,036 cut baseline. These models cannot establish flash-controller write ordering.

## One firmware service

Reuse R65’s single storage owner, inactive A/B slot and separate boot record. `R65_EXTENDED` adds an RS1 tag at commit offset 37 and 16 bytes at offset 40 under the same CRC. [Offsets and service entry points](restore.hpp) describe the bounded record. Boot holds only a name. `RIG.JSON` mirrors the state for inspection. Selective saves need just that description and the score. The full pack includes the original setup, license, manifest, event list, index and instrument assets. The two examples use fixed valid files, routing choices, inserts and assignments. This rehearsal does not execute Lua or import arbitrary packs. R90 is independent.

Call `mounted` after the volume owner establishes identity. Serialize setup on the stopped control path. `preview(false,0x210)` maps zero-based track slots 0, 1, 2 in successive low nibbles. `0x201` swaps the first two. `preview(false,AllowShared | 0x200)` sends Reed and Halo to channel 5 while Pocket stays on channel 12. This permission belongs to the preview. The saved song retains the actual bindings. Soft Keys tracks note ownership by source track even when channels coincide. `preview(true,0)` selects the original rig. Inspect `proposed`, then `apply` or `invalidate`. `save(false)` requests a new REMIX and `save(true)` explicitly replaces it. `boot` selects a verified name. Invalidate on disconnect. Keep FatFs and this offline rendering loop out of real-time callbacks. The original controller IDs and the DAYBREAK insert are explicit fixture choices. No adoption or on-device migration is assumed.

| Arm component | Text + rodata B | Data + BSS B | External bank B |
|---|---:|---:|---:|
| RP2350 internal | 50,734 | 338,935 | 0 |
| RP2350 planned 8 MiB PSRAM | 50,734 | 155,521 | 183,414 |
| RP2040 whole bank | 53,200 | 338,935 | 0 |
| RP2040 paged | 53,688 | 157,569 | 0 |

These are garbage-collected relocatable links with FatFs, sequencer and both instruments, excluding platform block I/O, final runtime, stack and host traces. The whole bank exceeds RP2040’s 264 KiB. [The paging adapter](paged.patch) applies to a temporary R76 export and uses synchronous 2 KiB reads. It recovers 181,366 static bytes. Use internal memory on stock RP2350 first. External placement is a model. Streaming deadlines, contention and physical power loss remain unmeasured.

## Reproduce

From `labs/object-store` with the [workbench toolchain](../README.md#run-locally) and local Git objects, run the following. Build outputs, private images and parity traces stay under the temporary root.

~~~sh
out=$(mktemp -d)
bash r91/test.sh "$out"
cmp r91/results.json "$out/r91/results.json"
node r91/parity.cjs "$out"
~~~

The test script runs both native profiles and WebAssembly. `$out/r91/parity.json` contains the ordered operations, resulting state and hashes. `$out/r91/day.img` is the initial card. `bash web/build.sh` builds and verifies the self-contained page. Run `node web/check.cjs` against the lab server for the silent browser checks.
