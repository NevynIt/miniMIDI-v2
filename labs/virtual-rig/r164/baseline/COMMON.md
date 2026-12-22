# Crossing v1 · 22 December 2026

This is the first coordinated nine-build baseline. There is no previously verified nine-build set. Earlier individual releases retain their own evidence. This record supplies the common fields for the [release checklist](build-record.md). Each target owner supplies a separate row using the same six tests.

| Item | Pin |
| --- | --- |
| [Requirements](one-minimidi.md) and checklist | miniMIDI-v2 `8cd0528288160efd208dc3224f836f8e8f74dd8f`. Includes four-row follow on the applied playhead. |
| Common player, presets, mappings and fixtures | labs/virtual-rig `1b2d4337a27f7948a8b3abcedb1964254c9f8c37` under `labs/virtual-rig/r164`. Same source for all nine. |
| R156 P85 / R157 APC | `9f0381fdbae4f6fb60694682a6472f4a577f1bea` / `1cb16dff6f657c0baf29f5afb62c7a39b96ff009` |
| R158 Patchbay / R159 rack | `e3cd03835a3d5daca817a57dbe626b63e553c542` / `02345b589855a09faf791e63d8e8b2844d91c57b` |
| R160 score and tape / R161 storage | `3f6a8b28eff023de9bc316c17d8c8e60891afab9` / `e2b76d3eae9b15e68fddf624b72fc3d24a29562f` |
| Project and replay | [Crossing.mmp](../reference/Crossing.mmp), generation 2, MMP1 with M164 v1. [Actions](../reference/actions.inc), [expected events](../results/events.csv), [SHA-256 manifest](../results/baseline.sha256). No migration. |
| Comparison | 59 ordered deliveries. Each binary row is uint64 LE absolute frame, cable 1–16 and three neutral MIDI bytes. 400,000 frames LR PCM16 little endian at 48 kHz including reopen and undo. Exact comparison with zero tolerance at this fixed-point boundary. Measure later resampling, latency and polyphony separately. |

## Results for the shared code

| Check | Evidence |
| --- | --- |
| 1 Start | Silent 48 frames, slot 1 alone, velocity 101 C4, attach six distinct roles, duplicate refused, Main unchanged. |
| 2 Play | Channel 1 and channel 10, pedal-free piano split at 60 to Cascade and Tines, layered keyboard lights, local Device selection changes slot 1 to Brass. The same key at 88 arrives on two cables at 44 and 64 through different MIDI effects. |
| 3 Follow | At frames 47,999 and 48,000 the step advances 4 → 5. At 71,999 and 72,000 it advances 8 → 9. Both surfaces follow wrap and the 24 → 3 jump. The step-4 key remains 71. The held Detail edit lands on 8. Manual beat 6 works stopped. |
| 4 Render | The recorded note, CC74 and velocity-39 release recur at frames 96,117, 97,713 and 99,622. Wood attack and Dusk stream, Kit, Brass, Cascade and return are printed together. Original lap CRC32 6faba003, overdub with Velvet 9e9292f9. Both match after unload and after restart, with zero stereo endpoints. |
| 5 Recover | Fourth load refused with current notes intact. Unplug retires the held note and pedal. Reused ticket refused. Unload 2 then retry 3. Panic at 295,017 through 296,002. New attack at 296,033. |
| 6 Exchange | Valid project without Dusk reports Dusk.wav. Restore original project bytes, reopen stopped, play overdub then undo. Boot selection preserved. Native generation 3 → Node WASM Hybrid edit → native generation 4. Ten of twelve sections unchanged, including graph, score and takes. |

These results cover the common player only. [Checks](../results/check.txt) and [fault cases](../results/sanitize.txt) are offline. Arm CPU emulations use synthetic storage. The SDK builds prove linking. Mark target work untested until its owner supplies evidence. Re-run every affected package against any replacement pin or flag its result as stale.
