# R272 • FW-I10 v1 • Audition library

Can a small browser controller search a prepared library, audition without committing and display only the acknowledged selection? Functional pass. The C controller combines R263 stable tickets with one private R240 action. The WebAssembly workbench runs that controller and R247 sample playback.

[Open Audition library on Labs](https://ai.dweomyr.it/minimidi/mmedia/assets/library272.html) or open library272.html offline. Preview the initial Wood SF2 selection, first muted and then after Enable sound. Apply it. Search for Loose, select it and use Missing file. The applied selection survives. Choose it again, Prepare, select G4, preview and cancel or apply. Clear the query and go to page two for Pulse. Open Replay verified transitions and compare steps 17, 24 and 25. Moving the slider resets the session and reruns the C transitions silently. The live origin served the staged bytes and passed muted mobile Chromium. Anonymous external HTTPS returned the sign-in redirect. No authenticated edge or device claim.

## Import

Use library.c and library.h with C11 and the staged inputs/ include directory. Link catalog.c (R263 d93f4071), action.c (R240 f6f72303), async215.c and memory.c. No player or screen dependency in this controller. For the optional audition example see demo.c, fixture.py, inputs/items.inc, manifest.json and R247 5fd7de27 with R230. Producer SHA manifests are pinned in pins.txt and revisions in notices/. Plan 603a5a2, architecture 3a51b72.

1. Initialize a fresh library272 with init272, a nonzero lifetime generation, an immutable table of up to 32 entries and an mm_arena with four available 64-byte aligned cells. Keep all storage alive and stationary. One serialized owner, one private hub, no other producers. Never copy a live owner. Use a fresh generation after draining old callbacks when replacing the catalog.
2. search272 accepts 0–12 printable ASCII bytes, case insensitive. Empty means all. It resets the page without touching pending or applied state. page272 and row272 use zero-based pages of three. Missing rows return null. Pass the displayed stable ID to choose272, then copy catalog.pending.ticket. One pending request. A later choice supersedes it.
3. Outside the UI step verify and pin each part. supply272 consumes the original ticket, part index, observed digest and nonzero handle. A missing part uses handle zero. Reject late completions and release stale or cancelled leases in the host. cancel272 invalidates the candidate only. audition272 accepts either the matching ready candidate ticket or the active ticket. Consume the returned binding only on OK272. Stop previews before retiring their leases.
4. Pass the displayed applied.revision to apply272. It checks readiness, submits and dispatches a single action with ID 272 and commits only an accepted or unchanged result. Stale revision keeps the candidate available for review. Read applied.values[0] and applied.revision for feedback. Selecting the same ID does not increment the revision. Leave binding lifecycle and retirement at a safe host boundary. On sequence exhaustion retire the owner. Module IDs represent selection only, not execution.

## Evidence and bounds

From the staged directory on Linux with GCC 12, Arm GNU 12.2.1, Node 22, Python 3 and Emscripten 3.1.64

```sh
sha256sum --quiet -c SHA256SUMS
WORK=$(mktemp -d) bash check.sh
```

The checkout imports verified producer handoffs under FIRMWARE (default /mnt/data/Firmware). Run browser.mjs from the lab with Playwright, optional CHROME path and the origin root URL. evidence.txt and staged.txt cover native ASan/UBSan, WASM and cross-object inspection. browser.txt covers shared sound preference, opt-in, mute, stop, search, missing asset recovery, mobile layout and Labs return. No unrelated release or playback engine changes.

30 steps match native and WASM including 12 fields per result. trace.csv columns are operation, argument, status, match count, page, pending ID, supplied and required counts, applied ID, revision, active ID, last preview ID and three row IDs. See demo.c for operation numbers. Native limits include a short arena, 32 matches, partial final page, 12/13 byte boundary, empty search result and completion after cancel. Four 24000-frame mono 48 kHz S16LE captures in takes.pcm match byte for byte. R247 renders one voice with one note event at the first of 750 32-frame blocks per take. No parsing or loading in playback. The desktop demo renders offline, outside the target UI step.

R263 fixture files are verified against SHA-256 offline. Wood SF2 and loose DS reference the same original 1600-frame sound. The fixture projects raw PCM at root 60 without emulating instrument envelopes. It restricts notes to 50–72 because 48–49 at 22050 Hz fall below R230's quarter-speed limit. Stereo ramp uses its first channel and is only a click. Pulse module playback is explicitly unsupported. Delivery handles and missing responses are simulated. No live storage, microphone or hardware.

One controller operation per target step. At most 32 names × 31 positions × 12 byte comparisons, constant page lookup, one R263 request or one part digest (32 bytes). One candidate with four parts maximum. Apply checks at most four handles per readiness check and performs one 28-byte R240 submission, one FIFO step and one commit. No UI heap or PB entry. Browser Prepare batches at most four supplies. Arm Thumb soft-float -Os M0+ / M33 library text 854 / 822 bytes, 3862 / 3858 including relocatable catalog, action, queue and memory objects. Zero static data and BSS in those objects. Arm owner 496 bytes plus 256 queue storage and up to 5632 table bytes. Largest controller stack frame 168 / 160 bytes excluding callees. See .su files. Both builds require memset, M0+ also needs atomic compare-exchange and fetch-sub helpers. No transitive timing bound, clock measurement, strict admission or target execution. Replay shared selection, sound and recovery checks when connecting actual leases and hardware.
