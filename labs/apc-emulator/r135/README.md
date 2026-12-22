# R135 · Switch instruments while playing

[Play the library](https://ai.dweomyr.it/minimidi/apc-emulator/r135/) · [MIDI replay](../web/r135/replay.json) · [Results and image hashes](results.txt) · [R105 base](../r105/README.md)

**Offline rehearsal.** APC Live runs the keyboard, transport, mixer and OLED model together. The library uses original lab fixtures. The tests used no hardware, microphone or private media. The two WeAct images are cross-builds only.

## One-minute play card

1. The browser opens Library on the built-in Reed. **Live on keys** is the sound for the next strike. **Highlighted** is the item under the cursor. On the OLED, the inverse row is the cursor and the last two lines identify the live source. Turn off pad labels to work from just the lights and display.
2. Open **Reed.sf2** and press **Load preset**. When ready, go back one level and highlight **Halo.dspreset**. Use **Enable keyboard**, toggle Sustain, tap Q and immediately load Halo. Tap W at Ready, then lift Sustain. The first note started on Reed, the next on Halo. For a mouse-only run, try **Play chord** just before and just after the load. The meters also work muted.
3. Try **Fail next load** with Pocket. Halo stays live. Retry, cancel midway, then load again. Play the kick and snare using MIDI notes 36 and 38. The kit also maps 39, 41, 42, 45, 46 and 49. Unmapped notes are silent. **Built-in** restores the original playing part immediately.
4. Open **Night Atlas.sf2**. The first two Reed names are intentional duplicates. Press **Send MIDI** with Bank 1, Program 103. Expect row 232 of 384, B001 P103. Bank 12 gives NO PROGRAM. For duplicate filenames, open Sessions → After midnight → Kept → Stage recordings. Wait for the scrolling East or West suffix. Each subfolder has its own Reed.sf2 identity.
5. Play the band. Try **Slow reads** and **No OLED**, then start a load. Use **Panic** during the transfer. Restore the OLED, release Shift and Stop, press Play to rearm and Stop to finish. Escape or loss of browser focus releases local notes.

## APC Key 25 mk2 map for R136 and R110

Count rows from the top and columns from the left. A tap sends Note On then Note Off. Panel notes below are decimal.

| Gesture | Result |
| --- | --- |
| Tap and release Shift (98), then row 2 column 5 (28) | Open Library. The firmware starts on the ordinary MIDI page. The web demo sends these two taps for you. |
| Rows 1–4 (32–39, 24–31, 16–23, 8–15) | Highlight one of 32 items. Bright white is focus, green is live and a bright green item is both. Enter confirms. |
| Up / Down (64 / 65), K1 (CC48) | Previous / next entry. |
| Left / Right (66 / 67) | Parent / open folder, open SoundFont bank, load preset or retry. |
| Bottom row (0–7), left to right | Parent, previous page, next page, previous bank, next bank, built-in, cancel, enter. Enter blinks while waiting or loading. |
| K2 (CC49), K3 (CC50), K8 (CC55) | Move 32 entries, change bank keeping the program, master level. Relative +1 and −1 use 1 and 127. |
| Keyboard Bank Select and Program Change inside an SF2 | Hex `B0 00 00`, `B0 20 01`, `C0 67` selects and loads Bank 1, Program 103, zero-based. K3 only moves the cursor. |
| Keys and Sustain (CC64), Play (91), Stop (81), Record (93) | Ordinary APC Live controls. Shift + Stop latches Panic. Only fresh Play rearms. Shift + Record retains R105’s finite SHOW, which owns the controls until Stop or completion. |
| Tap Shift, then 35 for Scenes, 39 for Files or 28 to return | Exiting Library cancels pending work. Reopening retains the directory position. The Files page remains independent. |

The virtual mk2 and replay use **0 Keys / 1 Panel**. On the R105 native USB device send **2 Keys / 1 Panel**. Native cable 0 is the computer patchbay row. LED bytes come from `live::panelPacket`, one USB MIDI Note On on cable 1 per changed lamp. K4–K7 have no library function.

Library focuses the Reed playing part, track index 2. A loaded sample replaces live key attacks on that part, including its focused pages. The backing sequence and timed previews keep their existing instruments. Saved songs do not persist a mounted library token. Old voices keep their source until release or sample end. Two occupied windows show WAITING FOR TAILS. Moving the cursor or cancelling revokes a pending load. No voice stealing occurs when all eight sample voices are busy.

## Playback and display evidence

The [results](results.txt) and [replay](../web/r135/replay.json) cover 25.049 seconds at 48 kHz. All 28 native and WebAssembly checkpoints agreed on cumulative stereo CRC32, the simulated 1,024-byte display, 55 LED messages, sounding source, phase, sample voices, cursor, read bytes and drops. Stuck and absent OLED reruns had blank displays with identical musical results. C4 peaked at 2,823 with Reed and 3,205 with Halo. The full stereo CRC32 was `f354bdbe`. Panic produced zero on the very next 48-frame block. All 213 MIDI messages were accepted. No drops or clips were observed.

R105’s eight-bar dry SHOW still gives `2e57a821` in the model with the display working, absent or stuck. The unchanged R105 Halo test separately matches the historical `cdca5ba3`. R135 has no new physical timing result. The previous R105 duet used as much as 961 µs of the 1 ms block on Alpha. Check deadlines again before adding live I/O.

The [R113 copy](r113/) comes from Probe Hub `e134c7b7a1d8`. The OLED extension adds a copied eight-line frame, punctuation, row inversion and changed-row tracking. Panic takes precedence. The screen polls I²C0 on GP36/37 at address `0x3c`, 100 kHz, with at most 5 frames/s, a 4 ms transfer timeout and a 2 s retry interval. A simulated ACK commits bytes to the model. The canvas reads that memory. The web directory is an extra control. The OLED uses uppercase 5×7 cells, with unsupported glyphs blank. Names scroll every 250 ms, within bounded display strings.

## Two offline WeAct RP2350B links

Both build the R105 player (`64061fdd9210`) with `APC_LIBRARY=ON`. R105 itself still defaults to off and reproduces its original UF2 exactly. Both R135 images retain native USB device, digital stereo, I²C1 Halo, watchdog and serial BOOTSEL. GP18–21 stay released. PIO USB host, SD and local speaker stay disabled. The bundled R105 drive page remains independent. Serial `INFO` identifies the build. `LIBRARY` reports numeric source, Bank, Program, zero-based row, phase, error, progress, read count, OLED frames, faults and stale replies.

| Image | Fixture source | Flash bytes | Static SRAM bytes | Bytes from BSS end to heap limit |
| --- | --- | ---: | ---: | ---: |
| [R135-mmi](../artifacts/APC-Live-R135-mmi-weact_r80.uf2) | Same indexed fixture as the browser | 733,056 | 493,712 | 30,576 |
| [R135-raw](../artifacts/APC-Live-R135-raw-weact_r80.uf2) | R134 parses original SF2, XML and loose WAV bytes in memory | 733,408 | 485,984 | 38,304 |

The linker gap precedes runtime heap use. Both profiles store sample inputs in flash. The indexed profile checks source sizes and CRCs in chunks of at most 2 KiB. It models one completion per 34 ms from R103, or 110 ms in slow mode, without sleeping. A stalled request times out after 1.5 s without progress. The raw reader checks source and WAV stamps again before offering the program. Its parser can make several metadata reads per poll. Neither build streams from storage after note-on.

Both have two fixed mono PCM16 windows and up to eight regions per instrument. The indexed profile holds 26,460 frames per window, enough for all of the 22,050 Hz Reed and Halo samples. Pocket shares the window equally across eight hits, up to 3,307 frames each. The raw profile uses 12,288 frames per window to leave space for the parser. Longer sounds are cut at that limit. The OLED marks `TRIM` for shortened samples and `LESS` for simplified envelopes, pan or reader warnings. A live SF2 with either limitation carries an asterisk. Pitch uses semitone transposition and linear interpolation. Unsupported loops, release triggers, round robins, fractional tuning and unsupported encodings fail the load. The previous selection remains playable.

### Reader handoff

- [adapter.hpp](adapter.hpp) defines the C++20 protocol. `Browser<Reader>` runs on the foreground owner. Implement `begin(Query, Page&, Program*, now_us)`, `poll(now_us) → Notice` and `cancel()`. List, Bank and Find deliver 32-entry pages with partial `More` and final `Done`. The first four fixture rows appear after 1 ms. An early load interrupts the scan, which resumes on success. A Load alone borrows an inactive Program. Cancel must stop all writes before returning. Progress is 0–100. Timestamps are wrapping 32-bit microseconds.
- Keep a stable one-to-one token per exact volume-relative path for the mount. Root is zero. Invalidate tokens and outstanding generations on remount. Preset identity includes kind, source, ordinal, Bank and Program. Use the complete path in the catalog. Display hints are bounded to 71 bytes, folder breadcrumbs to 31 and descent to 12 levels. Folder cursor state belongs to this surface.
- [reader134.hpp](reader134.hpp) binds mMedia `e0f16135c36b`. Replace [the memory catalog](raw_fixture.hpp) with a read-only mount provider implementing `init`, `resolve(token)`, `io()`, folder `begin/poll/cancel` and `spacingUs()`. Set spacing to zero for actual timed I/O. Provide R134 stat, exact reads of at most 2,048 bytes, revision and cancellation. During metadata and disk waits, pump USB and watchdog from the I/O owner, check the active request and control generation and abort stale operations. A blocking call needs its own timeout. The browser only observes time between polls. Keep the path storage stable throughout a request.
- [browser.hpp](browser.hpp) checks the reply generation, identity, ranges and page bounds. [sound.hpp](sound.hpp) accepts a fully prepared offer on the audio owner after MIDI drain at the next block boundary. A second generation check rejects even a ready offer cancelled just before that block. Current and ringing PCM remain immutable. The audio path performs no filesystem reads or screen writes. See [guards.hpp](guards.hpp) for cancellation, queue pressure and retriggers.
- R136’s first offline comparison can use [direct.cpp](direct.cpp). The direct reader finds Atlas ordinal 231, rejects changes to the SF2 or just the preset XML, survives loss of the simulated mount and recovers. The loose Switch preset adds its second voice at key 60, velocity 80. Dusk trims and Lantern’s loop is declined by this resident player. To prove long playback later, use a streaming voice backend and measure fresh read bytes beyond the preloaded window. Keep actual paths, screen frames and media local.


## Rebuild and replay

From `labs/apc-emulator` in this checkout, use the lab image with Node 22.12+, Playwright Chromium, GCC, Emscripten, Arm GCC, Ninja, CMake, the Pico SDK and the R101 cached USB dependencies. The committed page can be served directly with `python3 -m http.server 8103 --bind 0.0.0.0 --directory web` when no lab server is running.

```sh
bash r135/verify.sh
cmp build/r135/evidence.txt r135/results.txt
cmp build/r135/arm/apc_live.uf2 artifacts/APC-Live-R135-mmi-weact_r80.uf2
cmp build/r135/direct/apc_live.uf2 artifacts/APC-Live-R135-raw-weact_r80.uf2
```

`verify.sh` uses the running lab host on port 8103. Override `R135_URL` with its root URL including a trailing slash. It checks every served asset, runs Chromium muted with a null sink, builds both target images, checks the original R105 hash, runs the native tests and sanitizer builds and compares the replay in WebAssembly. For the native replay alone run `bash r135/native.sh`. For the raw parser run `bash r135/direct.sh`. The pinned lab revisions must be present in the shared Git object store.

The Pico SDK embeds the compilation date. [build.sh](build.sh) sets `SOURCE_DATE_EPOCH` to 21 December 2026 UTC for R101 and R105 and 22 December for R135. It refreshes the generated SDK date object so both an incremental build and a fresh checkout can reproduce the archived bytes.

[prepare.sh](prepare.sh) extracts the R46 NIGHT 8 pack from `a26b3941703a`, the R12 sampler index at R76 `cc62abd4e357` and R134 from `e0f16135c36b`. It regenerates and verifies both original packs locally. [fixtures.mjs](fixtures.mjs) builds 384 real SoundFont preset headers across three banks, with repeated names and coarse tuning over one shared Reed sample. The folders are aliases for testing path identity. Unsupported.dspreset is a deliberate refusal in the indexed fixture and an actual looped XML preset in the raw test. Original samples and derivatives are covered by the [mMedia MIT notice](../web/r135/LICENSE.txt).

Replay records are arrays sorted by absolute 48 kHz frame. Apply events in file order before rendering that frame. All timestamps are multiples of 48.

| Record | Fields after frame and type |
| --- | --- |
| 0 · MIDI | Logical cable, status and two data bytes. Program Change uses a zero placeholder for the last byte. |
| 1 · Simulation | Fault number and value. 0 sets read interval in µs, 1 fails next load, 2 stalls, 3 corrupts, 4 gives a stale completion, 5 changes OLED state (0 normal, 1 absent, 2 stuck), 6 removes storage, 7 detaches and reattaches MIDI. |
| 2 · Check | Label, cumulative stereo CRC32, OLED CRC32, lamp CRC32, source ID, UI phase, active sample voices, zero-based row, bytes checked and dropped events. Stereo is interleaved little-endian PCM16. |
| 3 · End | No payload. [parity.cjs](parity.cjs) is the reference replay client. |
