# R65 · Save a performance, then choose it at boot

[Try Save As](https://ai.dweomyr.it/minimidi/object-store/#saves) · [Results](results.json) · [Replay](replay.jsonl) · [Service API](store.hpp)

**All 4,036 simulated cuts reopened the previous state or a complete new state.** In 617 trials the two FAT copies disagreed. The service refused further writes on those mounts. Successful recall alone is insufficient evidence of filesystem health.

This is an offline rehearsal for R54. The only block driver addresses a private 8 MiB RAM image. No hardware, physical media, user library, audio route, flash writes or automatic repairs were involved.

## Try it

1. Start with **NIGHT 8** open. Choose **Use at boot** beside NIGHT 8. Preview **JAZZ 90**, then confirm Save. Restart. NIGHT 8 still opens stopped and unarmed.
2. Load JAZZ 90. Set the mix to 72%, Record starts to First note, Monitor to APC keys and Record from to Computer. Choose **Torn commit**, preview JAZZ 90 and confirm Replace. The card still has revision 1. The edits remain in RAM.
3. Preview again and confirm a normal replacement. Select **Use at boot** beside JAZZ 90. Restart to see revision 2 with the new settings. Download **Saved ZIP** to inspect the 18 files.
4. Remove the virtual card, restart, then insert it. The built-in set stays selected until an explicit Load. Restart discards unsaved RAM. Refreshing the page resets the entire demo.

Cancel, leaving the page or detaching the card invalidates the pending confirmation. R54 should also call `cancel()` on controller loss. The UI passes a literal name. Use 1–24 uppercase ASCII letters, digits or spaces with no outer spaces. Reject DOS device names, paths, escapes and truncation. This rehearsal has 12 visible names. Original asset names keep their case and punctuation.

## Reproduce from the lab checkout

From `labs/object-store/r65` in the Labs container, use Git, Node 22.12+, Python 3, GCC, Arm GCC, Emscripten and the Pico SDK.

```sh
out=$(mktemp -d)
bash build.sh "$out"
python3 -B rehearse.py "$out/r65"
node parity.cjs "$out/r65"
cmp results.json "$out/r65/results.json"
cmp replay.jsonl "$out/r65/replay.jsonl"
```

The builder exports only the needed mMedia sources at `a26b3941703abfce9aa8b159f024fb93729b49cc`. It runs R46’s own generator on a fresh directory, configures ChaN’s FatFs R0.15 patch 1 from the Pico SDK and seeds `night.img`. The R46 pack is 204,473 bytes. The browser build reruns the tests before serving the compressed clean image. Run [the browser checks](../README.md#run-locally) for ZIP parity and interaction.

The temporary `original/NIGHT 8` and `renamed/JAZZ 90` directories pass the R46 reference verifier, including 350 ordered events and 12 source files. `replacement/JAZZ 90` intentionally changes the settings that the reference verifier pins. The test compares its entire manifest to independently constructed JSON and all 17 payloads to their original bytes. Saved ZIPs match the three manifest SHA-256 values and every payload length and CRC32.

## One storage owner

[store.cpp](store.cpp) uses one serialized C++17 service on native, WebAssembly and both Arm builds. The mount owner supplies a verified media identity and explicit permission to write. A detach forgets the catalog and confirmation. A late attach leaves the current performance alone. The RAM session keeps the original media identity and source revision so a substituted card cannot inherit a pending save.

- **Save As** creates `Sets/<name>/A`. Replacement alternates A and B. The owner checks the live source and destination again, clears the inactive marker, streams files in 2 KiB chunks, closes them and verifies the inactive copy. It writes the 512-byte `A.OK` or `B.OK` record last. A valid record includes a version, little-endian generation, name, editable fields, end tag and CRC32. A verified old side stays intact. The newest committed generation must match the manifest and all payloads before loading.
- **Use at boot** verifies the chosen saved performance and updates only the inactive `BOOT0.CFG` or `BOOT1.CFG` record. The selection follows the name across replacements. No performance is renamed. A missing or invalid target leaves the built-in set available. Insertion never starts a song.
- **Failure** keeps edits in volatile memory until explicit discard, reload or power loss. A failed acknowledgement may mean the new record is complete. Rescan before retrying. Never infer that a failed acknowledgement authorizes another replacement.
- **No autosave** was verified by zero sector write calls and identical image bytes across normal loading, editing, transport commands, cancellation and restart. There is no flash backend. Jill’s original `mod_config` lookup by logical name informs this design. SD references are relative paths, with no flash pointers or in-place invalidation of the current revision.

The bounded codec preserves R46’s SQC1 song, relative originals and index, three program identities, kit, routes, mix, Ember insert, settings, Lua and license. It edits name, level, recording start and independent monitoring and recording inputs. Other fields are pinned to this fixture. General project authoring, Lua execution and audio rendering are outside R65.

## Failure evidence and R54 handoff

| Operation | 512 B writes | Commit write | Cuts | Prior | New | FATs differ |
|---|---:|---:|---:|---:|---:|---:|
| Save As JAZZ 90 | 678 | 677 | 1,360 | 1,357 | 3 | 205 |
| Replace revision 1 | 660 | 659 | 1,324 | 1,321 | 3 | 190 |
| Replace revision 2, reuse A | 670 | 669 | 1,344 | 1,341 | 3 | 222 |
| Change boot choice | 2 | 1 | 8 | 5 | 3 | 0 |

For each operation [the harness](rehearse.py) restores identical initial bytes, interrupts each sector write with 0 or 256 bytes retained, then interrupts the commit sector with 1, 508, 511 and 512 bytes retained. It drops all handles, remounts, restarts and compares every recovered file. Only a complete record or a later interruption exposed the new state. Every mismatched FAT pair was read-only on remount and restart. Ordinary failures were also tested with a full volume, same-size kick corruption at byte 128, modified manifest, missing WAV, media change and stale confirmation.

[replay.jsonl](replay.jsonl) contains 38 native commands. [parity.cjs](parity.cjs) compares replies, RAM state, write counts and the entire 8 MiB image hash after each command in WASM. `writes` counts attempted 512-byte sectors for that command, including an interrupted attempt. `arg` on start or insert identifies the simulated card. On edit it packs the four `tone` bytes low to high, level percent, first-note flag, monitor and record selection (0 all musical, 1 PC, 2 APC keys, 3 Aux). On save, replace or boot, 0 means normal, 1 cuts the first SF2 sector after 193 bytes, 2 stops before the marker, 3 tears it in half, 4 loses its acknowledgement and 5 interrupts the second FAT. The two file-specific cuts apply to performance writes.

**R54** should replay the steps above on authorized disposable media under concurrent sample reads. Use the extracted directories as reference files. Identify the actual commit and sync boundaries on the new filesystem. Measure stalls, lowest buffer fill, underruns, and time to reopen after each failure. Verify card identity, both allocation copies when mirrored, directory chains and available capacity before resuming writes. A divergent volume stays read-only. Preserve original libraries. The test image’s sector offsets and synthetic IDs apply only to this fixture.

The model assumes ordered sector writes with one possible torn prefix. It cannot certify controller caching, cross-sector damage, leaked clusters or power-loss durability. Equal FATs alone do not prove integrity. Save and verification use synchronous FatFs calls and must stay off the rendering path. R13 supplied read timing only. R34 exercised a read-only consumer. Neither measured these SD writes.

## Build costs

Arm GCC 12.2.1, `-Os`, Thumb, software floating-point ABI, Pico SDK `bddd20f`. The relocatable links include FatFs and exclude the RAM disk, driver, runtime, stack and application. The same source needs no PSRAM.

| Internal-memory target | Service text | With FatFs text | With FatFs data | With FatFs BSS |
|---|---:|---:|---:|---:|
| RP2040 Cortex-M0+ | 8,340 B | 18,092 B | 564 B | 7,865 B |
| RP2350 Cortex-M33 | 8,204 B | 17,472 B | 564 B | 7,865 B |

These are object sizes before final link and garbage collection. The mount owner also supplies the FATFS object. No installed firmware, timing or physical memory claim follows from these builds.
