# Ensemble integration contract

The USB lab owns the combined build, shared page shell, CDC framing, storage and bench. The DSP-VM, Sequencer, Patchbay and Lua labs provided the four editor fragments. The checkout contains the complete build snapshot. Standalone images have their own launch behavior and USB identities.

## Update a lab

A sibling worktree at `<root>/<lab>/labs/<lab>/ensemble/` can supply `page.html`. Use lab names `dsp-vm`, `sequencer`, `patchbay` and `lua-runtime`. Sequencer also provides `editor.hpp` and Lua provides `show.lua`, each alongside its page. Use `python3 ensemble/import_pages.py <root>` to refresh all four. Keep UI markup and inline styles scoped to the matching ID. Use classic scripts and relative files so the pages work on a read-only drive.

`import_labs.py` is the optional snapshot refresh for C++ and the offline Fixed16 compiler. Review its small-board capacity changes against the upstream source before updating. It expects the DSP-VM worktree to have built `dist/FIXED16.wasm`. The script makes targeted replacements and stops on a source mismatch. Use a clean checkout when refreshing. The Lua engine and Space effect come from the existing Duet integration. The DSP-VM compiler, rack, native kernels, Sequencer and Patchbay retain their original code, attribution and notices.

## Page API

- `Ensemble.send(line)` queues one printable ASCII command of up to 766 characters. It returns a promise for OK or parsed JSON and rejects on ERR or disconnect. CDC commands from the shell carry a leading @. The reply starts on a new line with ASCII record separator 0x1e. An ordinary terminal can use unprefixed commands.
- `Ensemble.lua(line)` writes up to 767 printable ASCII characters without framing. `onLine(fn)` receives asynchronous terminal output. Avoid using the serial prompt from a second application.
- `onStatus(fn)` receives a snapshot about four times per second and null on disconnect. `status` holds the latest snapshot. `onPage(fn)`, `active` and `report(message)` handle navigation, keyboard focus and notifications.
- `compile(source)` assembles a single Fixed16 program in the browser. `upload(slot, bytes)` sends `upload SLOT SIZE`, ordered `chunk OFFSET HEX` commands and `install`. It verifies the returned image checksum on the Pico. The board keeps executable images in RAM. The page holds draft text.

| Snapshot | Values in order |
| --- | --- |
| engine | enabled, ready, event count, faults |
| seq | song, playing, BPM, sixteenth position, armed track or 0, rows, mute mask, track 1 slot, arp track or 0, Harmony, Minor, emitted, overflow, route errors, wiring revision |
| routes, audio | ten MIDI masks and six stereo masks |
| duet | programs A and B, sounding voices A and B, Lua bytes, unallocated heap headroom in bytes |
| knobs | CC74, CC71 and CC7 packed into the low three bytes for each part |
| images | Prism, Reed and Harmony checksums, initially zero |
| fx | mode, level, include synths |
| core0, core1 | cumulative busy µs, total µs, peak per thousand and windows since clear. Use deltas for live meters. |

## Programs and routing

| Slot | Required shape |
| --- | --- |
| 1 · Prism | Two voices, shared b3 with six cells |
| 2 · Reed | Three voices, shared b4 with nine cells |
| 3 · Harmony | One MIDI input and output, no audio or sample hook, up to 64 messages and 512 private cells |

Instruments need attack and release hooks, zero inputs, mono output, no MIDI ports, a native straight-line sample chain and at most 128 private samples. Program limits are 2,048 compiled bytes, 256 instructions and 24 labels. A slot change stops playback and serial Lua. Core 1 acknowledges a silent window while core 0 validates all replacement voices. It swaps a group only on success. A valid program can still be too costly to play in real time.

| Command | Behavior |
| --- | --- |
| `key PORT NOTE VELOCITY`, `cc PORT NUMBER VALUE`, `program PORT INDEX` | Ports 1–2. Zero velocity releases. Four control presets per part, numbered 0–3. |
| `wire SOURCE MASK` | Keys A/B are 0–1, tracks 1–8 are 2–9. Bits 1, 2, 4, 8, 16 select Prism, Reed, kit, USB A and USB B. Default tracks 1–4 play the kit, 5 and 7 play Reed, 6 and 8 play Prism. |
| `harmony 1`, `minor 0..127`, `harmony 0` | Enable the Keys A insert and route to Reed plus USB A. CC1 moves the third with the factory program. Disabling restores Prism. |
| `audio SOURCE MASK` | Sources 0–5 are USB playback L and R, Prism, Reed, kit and wet return. Bits 1 and 2 enable capture L and R. |
| `fx MODE LEVEL INCLUDE` | Dry, echo, reverb or drive at indices 0–3. Send level 0–127. Include 1 adds the synths to the USB playback send before the dry routing masks. |
| `normal`, `halt`, `quiet`, `clear` | Restore MIDI wiring and stop, stop playback, silence the engine and Lua, or clear measurement counters. |
| `song 0..5`, `start`, `tempo 20..300`, `scene 0..2` | Empty score or one of five grooves. Playing changes scene on the next bar. |
| `mute T FLAG`, `mix T TRANSPOSE+24 SWING`, `take T`, `undo T`, `capture T`, `arp T` | Track numbers start at 1. Zero ends a take or disables the arpeggiator. |
| `score grid T PAGE`, `score flip T SLOT STEP` | Read a 16-step page or edit a step. Slots and pages start at zero, steps start at one. See [editor.hpp](editor.hpp) for hit fields, pass management, scene chains and stale-edit checks. |

USB MIDI, Lua and page notes enter the same Keys A/B rows. Controllers address the matching instrument directly, except Harmony's CC1. MIDI USB outputs require an explicit route. Patchbay's C++ engine handles event routing. The stereo matrix and pre-fader Space send are implemented in the Fixed16 audio adapter. Stereo dry audio runs at 48 kHz, with the wet echo and reverb path at 12 kHz.

Core 0 services USB, the MIDI insert, events, edits and Lua. Alarm 2 pumps TinyUSB through long operations. Core 1 renders blocks of 64 stereo frames. The lower 24 KiB of the 36 KiB startup stack become the leased Lua and upload workspace after boot. Recheck stack and heap budgets whenever adding VM features. See [the hardware guide](../ENSEMBLE.md) for reproduction commands and measurements.
