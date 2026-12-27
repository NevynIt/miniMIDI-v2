# R264 · FW-L06 v1 · Pinned revisions

Can a caller open a stable object and replace it during playback without synchronously touching the filesystem? **Offline functional pass** for a prepared catalog over a single R238 backing store. The catalog switches in RAM. Persistent commit records and restart recovery belong to R273.

[Follow a save](https://ai.dweomyr.it/minimidi/object-store/?objects) · [Acceptance log](evidence.txt) · [Golden trace](golden.csv) · [Browser check](browser.txt)

Start at the write acknowledgement. Both readers still see bank A. Select Last turn to see a fresh open switch to B while the first reader retains A. Repeat with failed flush, removal or cancellation. The page runs the compiled provider, with simulated memory and one service step per 32-frame tick. Verified on the deployed Labs origin, port 8105, in muted mobile Chromium. The authenticated public edge was outside scope. Use index.html offline.

## Import

Use vfs264.c and vfs264.h from labs/object-store/r264 at the staged REVISION on labs/object-store. Compile C11 with GCC or Clang and include these sibling providers. Link from C or C++17. No player or runner required at runtime.

| Pin | Import |
|---|---|
| R238 e39d61109160391fd1ee7387b5753740ed17749b | storage238.c/h and optional desktop file238.h |
| R215 c8a64a4b3b1fbe6b90357ff602d23dd0dd3e546c | async215.c/h |
| R207 86442b88bbe4343264970956275af80274d29577 | memory.c/h |
| R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 | include/fw.h, fixture and runner for testing |

Plan 603a5a2, architecture 3a51b72. Reuses R138 attachment epochs and R161 relative name rules, separate candidates and fixture. R218 is optional and was unavailable. No dynamic registry or physical adapter required.

## Contract for consumers

- Mount one exclusive st_store. Initialize one vf_volume once per attachment. A single serialized scheduling owner calls the VFS and st_step. Only the independent R238 worker may issue file calls. No recursive entry or shared allocator. Do preparation, directory enumeration, binary file opening and catalog recovery outside playback. Keep descriptors and storage alive and stable.
- vf_define registers up to eight disjoint extents with case-sensitive relative names, 1–35 ASCII bytes plus terminator. Letters, digits, underscore, dash and interior dots are allowed, with slash-separated components. Names are keys only. A single-bank extent is read-only. A pair reserves two consecutive capacity-sized banks. Supply the verified current length and active bank. Revision starts at one per attachment. Reject duplicate names, overflow, overlap and invalid lengths.
- vf_open with target length zero pins a read snapshot. A positive target length reserves the other bank for complete replacement. At most eight open handles. A reader pin on the inactive bank prevents its reuse. vf_stat and vf_range return absolute backing offsets, length and revision. A zero-length range at EOF is valid metadata. The extent of a writer is a reservation, never a published read. Do not retain a mapping beyond close or removal.
- vf_read and vf_write take object-relative byte offsets and caller buffers of at least the requested length. One transfer is 1–2048 bytes. VF_ACCEPTED grants an exclusive loan through terminal vf_collect. Use separate buffers and tickets. VF_BUSY accepts nothing. Defer until another turn. Each volume has four FIFO transfers with R215 head backpressure. Readers may issue multiple requests. A writer must complete each chunk in order, starting at offset zero. No holes or partial replacement.
- Pump st_step on the service lane. For ST_FILE, separately call st_worker with st_stdio and the stable file context off that lane. No callback performs a retry loop. vf_collect does one poll. VF_BUSY leaves the ticket live with an empty result. A terminal result consumes it once. VF_READY returns the original caller span and object-relative offset for data, or zero bytes for replacement. No partial data is valid on failure.
- After all writes complete, vf_replace queues an R238 flush. Only successful collection changes the active bank, increments the attachment-local revision and turns the writer into a pinned reader. Close the writer before publication to abandon a candidate after settling all tickets. vf_close refuses live requests. vf_cancel requests revocation. Keep servicing and collecting until terminal. Posted operations can complete late. Failed candidate bytes may remain in inactive storage. R238 write faults block further replacement until remount. A file flush means fflush only.
- On removal call st_remove. Ranges become unavailable immediately. Do not reclaim outstanding loans until the old worker acknowledges. Close handles, remount with a fresh session and rebuild the catalog. Handles and tickets are scoped to this particular volume/store lifetime. Never move them across volumes or reset generations in place. Exhausted handle generations are skipped. A stale close cannot release a new occupant. Missing names, offline media, invalid bounds and stale references have distinct refusals.
- For R273, keep previous validated data separate, track persistent generations independently and verify the candidate and its references before choosing its bank at restart. This wrapper provides no filesystem rename, power-fail atomicity, automatic persistent index or multi-object transaction. R269 may consume a pinned extent only with coordinated HAL ownership. Do not let two schedulers service one store.

## Reproduce

Run `bash check.sh` here. FIRMWARE defaults to /mnt/data/Firmware. R161 defaults to /mnt/data/miniMIDI-parity/R161 (e2b76d3eae9b15e68fddf624b72fc3d24a29562f). The script checks prerequisite manifests and R161 hashes. It uses native GCC/G++, Emscripten clang, Node and Arm GCC. Binary equality needs the same toolchain. The seed option is only for replacing reference artifacts. Run `python3 embed.py` to rebuild index.html and `node browser.cjs` to check the running lab. Normal web/build.py bundles the route. refresh.py accepts the pre-R264 R269 workbench snapshot for an incremental refresh.

- [trace.c](trace.c) checks 124 schedules and 3,348 rows across delays 0–30. Modes 0–3 select success, flush failure, removal or cancellation. Each turn advances HAL, collects once, inspects an old handle and opens another. A close using the previous generation must fail. Operation 0 writes 128 bytes and 1 flushes. Worker codes follow st_action, result codes follow vf_status. Zero revision denotes offline. Both native and WASM match golden.csv.
- [check.c](check.c) under ASan/UBSan exercises limits, reverse collection, stale generations, partial saves, failure and removal. T05 invokes PB once per 32 frames at 48 kHz, one collect per PB, one range callable and one RR step, zero events or voices. With the file worker withheld, 400 blocks observe BUSY. A late acknowledgement after removal exposes no result.
- [example.cpp](example.cpp) uses an anonymous temporary file and the actual R161 Night.mmp reader and builder. It changes event three to key 67, transfers 41 chunks, flushes and rereads both 83,024-byte snapshots in 82 reads. Both match byte for byte. The new project also passes R161 validation. Host-only example loops simulate separate scheduling turns.

## Resource limits

No provider heap, static tables or blocking I/O. Open inspects at most 36 name bytes, eight names of at most 36 bytes each and eight handle slots. Range and close use one direct slot. Each transfer submission can inspect four R238 loans then one R215 queue slot. Collection performs at most one poll and one retirement, including the retirement's internal poll. No data copy on this path.

Arm Thumb GCC 12.2.1 -Os -fno-jump-tables freestanding objects have 1,972 B M0+ and 1,776 B M33 text, no data/BSS. Volume 828 B on both, plus R238 store 268 B, arena 256 B and separate caller buffers. Host volume 832 B. Compiler stack reports in evidence.txt. Conservative frame sums for vf_collect through st_retire → aq_retire → aq_poll are 152/144 B. Read/write through submit → st_submit → aq_submit_span → submit sum to 256/276 B before caller and interrupts. Keep all reachable code, literals, names, catalog, queue, stack and PB-accessed buffers in internal SRAM. Only setup calls memset in these objects. No linked placement, target clock, observed cycles, emulator counts, interference or WCET qualification. This covers shared recovery and exchange checks 5–6 for future consumers across profiles. No shared playback semantics changed.
