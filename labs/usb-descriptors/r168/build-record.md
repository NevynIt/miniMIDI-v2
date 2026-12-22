# miniMIDI Studio · Crossing v1 · 22 December 2026

**R168 target revision** is `labs/usb-descriptors` commit `fc30aa25a1c52ceb617af87c7eabe97befb83e7e`. The release handoff adds this record. The original shared fields are in `/mnt/data/miniMIDI-parity/R164/baseline/COMMON.md`, copied into the handoff under `baseline/`. First coordinated set. Requirements `8cd0528288160efd208dc3224f836f8e8f74dd8f`, player, actions and fixtures `1b2d4337a27f7948a8b3abcedb1964254c9f8c37`. Generation 2 MMP1 with M164 v1. No migration. The existing Studio shell is pinned at `2135009f55b1ae708fd3b76b2b631fc13e95f750`.

## Target results

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| miniMIDI Studio | [Portable HTML](../artifacts/miniMIDI-Studio.html), [SHA-256](results/hashes.txt), [guide](README.md) | Chromium 134.0.6998.35 · [file](results/browser.txt) and [hosted](results/hosted.txt) WASM | Pass | Pass | Pass | Pass | Pass | Pass |
| Studio connected · simulated | Same HTML and build | [Worker and simulated Web Serial X1](results/browser.txt) · endpoint replay and file transfer | Pass | Pass | Pass | Pass | Pass | Pass |
| Studio connected · physical | Same client | No physical access in R168 | Untested | Untested | Untested | Untested | Untested | Untested |

Use the first row for the target index, with connected simulation as supporting evidence. The six checks refer to the full shared replay executed in the selected endpoint. The two plain board consoles have separate protocol checks only. The client never claimed an on-board replay from those checks.

## Reproduction and evidence

Run `bash r168/check.sh` from the lab directory or the full R168 handoff. The handoff includes pinned inputs for an offline rebuild. The clean input rebuild [returned identical hashes](results/rebuilt.txt). Run `bash r168/stage.sh DESTINATION` from the lab checkout to package after testing. Node 22.24.0, GNU g++ 12.2, Emscripten 3.1.64, Playwright 1.51.0. Digital-only browser with muted output, silent sink, simulated MIDI and serial. The local lab server on port 8111 served the exact tested bytes.

* **1–3** — [Live endpoint](results/live.txt) checked quiet output, six attached roles, duplicate refusal and stable Main. C4 yielded stereo data after opt-in. The common checks exercise two MIDI channels, pedal-free piano split, layered feedback, Device patch edit, held edits and a 32-step view. Live LED bytes followed steps 4, 5, 8, 9, 32, 1, 24 and 3. Both surfaces navigated independently.
* **4** — [Native and WASM](results/build.txt) matched at multiple block sizes. The client retrieved 708 event bytes, 1,600,000 stereo PCM bytes and 505,342 saved project bytes from each endpoint. All matched the native SHA-256 manifest exactly. 59 ordered deliveries, absolute frames, cable and three MIDI bytes. 400,000 frames at 48 kHz, stereo PCM16 LE, zero tolerance. Print CRC32 6faba003 and overdub 9e9292f9. Separately, a live record, unload, overdub, reopen and undo recovered 48,000 stereo frames exactly.
* **5** — Capacity refusal preserved the previous sound. Free and retry, unplug with a held key, stale ticket refusal, Panic, resume, rejected partial transfer, unsupported firmware and disconnect fallback passed. The [existing Studio suite](results/legacy.txt) reopened all six edited .MMS sets and exercised synthesis, sequencing, routing, Lua and startup.
* **6** — R164 native After.mmp generation 3 → Studio local, worker and framed serial Hybrid edits → native generation 4. All exports equal Return.mmp, ten unchanged sections. Missing Dusk.wav was named, the active project survived and the original reopened. Explicit startup reopened stopped. Simulated R165 stored-slot hex and R166 binary export both returned the 95,627-byte starter intact.

## Resources and delivery

| Item | Observed size or configured limit |
|---|---|
| Portable HTML | 2,248,443 bytes · SHA-256 702fbe9521a17772647d63388b015c5e535b72b291fb913cf39e3fb5df3ade48 |
| miniMIDI-Studio-Crossing.zip | 2,117,271 bytes · SHA-256 322072e8990d7cee8db1a5a5004db44893f7c34084dcd8ee1080713089000a27 |
| WASM live / reference | 146,377 / 150,898 bytes. Each live instance reserves 4 MiB linear memory. Replay uses a separate 8 MiB instance. Excludes JS, Studio shell and Web Audio. |
| Player | 86,496 bytes WASM, 87,400 bytes native. 16 slots, 3 program pages, 6 voices, 2 sample streams. Two 600,000-byte project banks and three 204,800-byte writable tape banks within live memory. |
| X1 test | 1,836 framed requests including polling. Largest write 704 bytes. No physical latency or board CPU estimate. |

## Differences to carry forward

| Target and check | What the player experiences | Evidence and cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| Studio connected 1–6 | Full X1 controls require an endpoint implementing the extension. Legacy Studio retains its existing editors. | Worker and fragmented serial tests use a WASM peer. Board remote uses the narrower R165 and R166 consoles. | Use This browser or Simulate Pico for full replay. Use the remote for board control and download only. | USB and board owners to verify actual enumerations, commands, readback and timing on authorized hardware. |
| Studio 4 | Browser scheduling and speaker resampling may affect listening. Writable takes are one second. | Fixed-size store and foreground timer. No speaker or background timing test. | Keep the tab visible and use the exact digital comparison. | USB to measure live latency separately. |
| Studio 6 | .MMS and .mmp remain separate. Existing libraries need prepared samples. | Different project schemas. No raw SoundFont or Decent Sampler importer added. | Use the three supplied .mmp projects and keep original media. | Studio and storage owners to verify future importers. |

Offer the portable HTML and the offline ZIP together for browser and simulated use. Unzip and open the HTML, then choose Crossing. Save edits before changing players. Use Panic then Resume to recover. Clear startup and load Crossing for a clean project. Keep the existing travel firmware and drive images. Physical compatibility remains unverified.
