# R273 · Recover a take

FW-L08 · M80/M82 · upstream 603a5a2 · architecture 3a51b72

Can a save interrupted during a new take recover a complete snapshot without changing the running performance? [Move the interruption point](https://ai.dweomyr.it/minimidi/object-store/?recover). The embedded WASM runs the provider and reopens disposable storage after each turn. The live edit stays at 111. Turn 51 restores take 2 at 65, turn 52 restores take 3 at 89 and turn 56 normally acknowledges it. A failed last flush can leave a readable but unacknowledged take. Reopen before retrying.

## Import

Compile project273.c with project273.h as C11. Use the exact source list and include paths in check.sh. R264 22bc51167036 supplies vfs264, R240 f6f723031284 supplies action, R238 e39d61109160 supplies storage238, R215 c8a64a4b supplies async215, R207 86442b88 supplies memory and R204 1ce55d19 supplies fw.h. The script checks six manifest pins and their contents. This extends the inactive-slot and CRC approach of R161 and R179. L08 v1 has its own format. No legacy project importer or private assets are included.

1. Follow scene.h for caller-owned storage. Mount a dedicated R238 store and fresh R264 volume. Bind stable, immutable objects by portable relative name. Reserve 640 zeroed bytes at base, disjoint from all other objects. Keep both generations' referenced objects until superseded. Only this owner may operate the volume and queue. Keep all storage alive through completion.
2. Call l08_begin once per mount. Pump l08_step while l08_busy from a control scheduler. Each turn advances bounded work with no completion wait. File I/O runs separately via st_worker. EMPTY permits the first save. PREPARED exposes a validated image. See check.c for a complete file example.
3. l08_save copies the connected R240 peer's applied state and up to three references with length and CRC32. Publish take bytes beforehand. One current take and one optional undo take fit alongside an asset. L08.slot is reserved. A false return rejects admission. On acceptance pump to SAVED. Verification reads up to 256 bytes per chunk before modifying the inactive bank.
4. l08_recall reloads the committed image. Only PREPARED permits l08_prepare into a separate fresh arena and hub with a new epoch. Supply matching IDs and pure bounded reducers accepting the exact persisted values. Revision restarts at zero. The application owns the stopped-state swap. No transport start, voice restoration or live mutation occurs.
5. Missing or changed objects block preparation. Repair bindings and remount. After IO errors reopen with fresh volume state. A nonblank journal with no valid generation (including a torn first save), equal valid generations or an unsupported sealed format requires explicit recovery. Never autoformat. Generation exhaustion rejects saves.

## Disk contract and limits

Two 320-byte banks use little-endian u32 fields. L08P, version, generation, source revision, action count and reference count precede eight ID/value pairs at 24. Three 48-byte records at 88 hold kind, length, CRC32 and a 36-byte NUL-terminated name. Unused bytes are zero. CMIT and generation at 256 precede CRC32 over bytes 0–311 at 312, three zero bytes and A5 at 319. Invalidate last byte, flush, write body, flush, write seal, replace with final flush. Highest valid generation wins. CRC detects accidental damage only. Requires ordered barriers and isolated writes. The file fixture uses stdio. Physical sector tearing, power durability, device timing and concurrent writers remain unqualified.

Arm GCC 12.2.1 Thumb -Os freestanding object text is 2713 B on M0+ and 2589 B on M33. Both need 1184 B per service plus dependencies, caller arenas and stack. Step frames are 72/56 B and prepare frames 152/160 B respectively. See evidence.txt for flags' results, relocations including memset and per-function frames. These exclude transitive calls and final link costs. Keep validation outside audio callbacks.

## Acceptance

From /mnt/data/Firmware/R273 run

    sha256sum --quiet -c SHA256SUMS
    bash check.sh | cmp - evidence.txt
    python3 embed.py
    node browser.cjs | cmp - browser.txt

Use bash with pipefail. Browser replay needs the existing Labs origin on 8105 and Playwright Chromium. Standalone index.html embeds the same module. The checkout web/build.py integrates the route. refresh.py takes a pre-R273 page from the lab checkout. No external login was tested.

Replay on host, browser and before either MCU integration. Compare all 164 rows in golden.csv across native and WASM for success, body flush failure and final flush failure. Run ASan/UBSan for every prefix of generation 3, every single-byte low-bit flip, missing and changed objects, invalid versions and both seals lost. Check reordered IDs and stale peer isolation. Withhold the file worker for 400 polls then resume and compare all 1920 bytes after restart. Turns are scheduler calls, with no wall-time interpretation.
