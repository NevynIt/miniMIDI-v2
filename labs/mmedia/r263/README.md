# R263 • FW-L05 v1 • Prepared program selection

Can an owner select a prepared program by stable identity without replacing the active binding until all dependencies match? Functional pass for the resident catalog. The caller owns resource lifetime and publication at a safe boundary.

[Open Program selection on Labs](https://ai.dweomyr.it/minimidi/mmedia/assets/catalog263.html) or open catalog263.html offline. At step 8 Wood SF2 is active while Wood loose DS has one of three parts. Try Commit then Missing file. Choose Pulse direct, supply its part and commit. To see the stale-ticket case, choose another entry, remount and send Late response. The slider re-executes the native golden actions from reset, checking each result and nine fields in WASM. The muted mobile check used the live origin on port 8107 through the mMedia link. The served asset matched the staged bytes. Anonymous HTTPS reached the sign-in redirect. No authenticated edge test.

## R272 import

Take labs/mmedia/r263/catalog.c and catalog.h with R204 include/fw.h from the staged inputs. C11, little-endian fixture serialization. No player, filesystem, dynamic allocator or callbacks inside the provider. See demo.c for a minimal R204 fw_entries.call adapter. Use the checked items.inc inside a const item263 array and manifest.json for host-side labels, relative paths and expected part hashes. Do not treat row numbers, filenames or display strings as identities.

1. Zero a catalog263 at the start of a serialized ownership session. Mount immutable entries with a strictly increasing nonzero generation. Keep the table alive until replaced, including any external readers. Each nonzero ID is assigned by the publisher and stays with its logical program. Reject duplicate IDs or bank/program pairs. find263 returns a borrowed pointer. Re-resolve after replacement. Retain the old table separately if old labels or hashes are still needed.
2. Use request263 with ID, program263 with bank/program or select263 with call263 containing owner and expected generation. Copy pending.ticket for the loader. Generation, serial and ID must all match. One pending request, no queue. A new valid lookup supersedes it, including a lookup miss. Stale generations leave it alone. Exhausted serial requires a new generation. Never recycle a generation while old completions can arrive.
3. Outside the callable, resolve, hash and pin each exact prepared object. Supply its part index, observed 32-byte SHA-256 and a nonzero opaque ready handle. Supply zero for missing. Out-of-order parts work. Wrong hash or missing part invalidates that candidate. Duplicate or stale completions cannot change it. Demo handles and delivery are doubles. The demo uses real manifest identities but does not open a device, stream audio or execute Pulse.
4. Only ready263 == OK263 permits commit263. At an owner-controlled safe point commit copies the binding, including module ID and handles. No concurrent mutation or lock-free publication is promised. Save the previous binding before replacement or stop. Release superseded pending handles and stale deliveries externally. Keep active leases pinned until users drain. A remount invalidates pending work while a pinned active binding keeps its original generation. If storage cannot retain that lease, stop safely before removal. cancel263 affects the matching pending ticket only. stop263 requires the exact active ticket. Do not reset a live owner.
5. The module field identifies R255 installed plans 1 and 2, both M33 fixtures. R255 lifecycle, CPU validation, memory admission and actual start remain external. Commit here changes library selection only. R247 zones and R269 readiness can supply resident handles later. No implied permission to overwrite shared executable memory.

## Evidence and bounds

Inputs follow plan 603a5a2 and architecture 3a51b72. Verified R204 1ce55d19, R241 915ac40e and R255 148e2642 via pins.txt. fixture.py verifies MMI1 CRC and file sizes and CRCs for both original Wood mappings. It hashes metadata and dependencies separately, adds the R241 stereo WAV and hashes each installed Pulse plan as 29 little-endian words plus all 1024 image bytes. These fixture mappings and names are examples. No general file parser or discovery service was added.

| ID | Bank/program | Entry | Parts |
|---|---|---|---|
|101|1/0|Wood SF2|MMI1, Light.sf2|
|102|1/1|Wood loose DS|MMI1, preset, Waves/Wood.wav|
|103|3/2|Stereo ramp|stereo.wav|
|201|2/3|Pulse context|R255 plan 1|
|202|2/4|Pulse direct|R255 plan 2|

From /mnt/data/Firmware/R263 with Bash, Python 3, GCC 12.2, Arm GCC 12.2.1, Emscripten 3.1.64 and Node

```sh
sha256sum --quiet -c SHA256SUMS
WORK=$(mktemp -d) bash check.sh
```

In the checkout check.sh instead verifies the producer folders under FIRMWARE (default /mnt/data/Firmware). Run browser.mjs from the lab with Playwright, optional CHROME path and the origin root URL as its first argument. See browser.txt, evidence.txt and staged.txt. trace.csv columns are operation, index, result, generation, active ID and generation, pending ID and serial, supplied and required counts, readiness result and active module. Operation order is in demo.c. No pending ticket returns STALE263. All 25 rows matched native ASan/UBSan and browser-compatible WASM. Native boundary checks cover 32/33 entries, 4 parts, duplicate addresses, reversed order, missing identity, repeated same-ID selection, cancellation, stale stop and exhaustion.

Bounded single-owner callable only. Each lookup examines at most 32 entries. Offline mount checks at most 496 pairs. Supply compares at most 32 bytes and readiness checks at most four handles. Commit copies one 36-byte binding. No heap. Arm Thumb soft-float -Os freestanding M0+ / M33 objects use 848 / 868 text bytes and zero data/BSS. One owner is 92 bytes, call state 8, each entry 176 (5632 maximum). Largest reported individual stack frame 40 bytes. Both objects import memset for fixed clears. Include helper placement, nested stack and caller in any future timing audit. No PB entry, no device tests, no WCET or strict admission. Replay shared selection and recovery when binding actual storage or voices. Code and generated fixtures under MIT, notices included.
