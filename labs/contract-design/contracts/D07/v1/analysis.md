# D07 · Evidence and trade-offs

Research cutoff 2026-12-27. Primary tree d00c385a148af155882b19739f207920847451b6. Followed 66 unique predecessors by git show from the [two accepted pins](handoff.json). Reused the D05 and D06 evidence for tickets, retirement, clocks and cadence. D01–D06 revisions are unchanged.

## Decisions and counterexamples

Agreed baseline from firmware/architecture chapters 02, 04 and 08, history 92437f71 and 3a51b721, audio-buffers ADRs 0002/0004/0012 and orchestration ADRs 0004/0008/0009. PB uses prepared internal SRAM only. A shared writable track has history and ordered processors. A storage page has exclusive device or local access. Reusing the track's rotating clock to release DMA would violate lifetime. Keep separate storage only when needed. Use D01 directly for resident loops. Installation, current choice, saving and boot selection remain distinct.

| Evidence inspected | Observation and design consequence |
|---|---|
| v1 [DSP slots](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h) and [USB audio](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp) | Relative clock slots and separate channel pointers explain a live sink. Never infer media readiness from the slot index. |
| labs/object-store R138 pi/prepare.py, sd_ext.inc and baseline/final traces, R140 drive.hpp, player.hpp and paced results | Polling only between sectors gave a 32696 µs service gap and 3501 misses. Servicing every 64 busy bytes during token wait helped. Preserve independent progress without imposing that polling interval. The 4 KiB paced PCM24 tests failed on both systems. Three 16 KiB passes per system establish only those runs. |
| R215 async215.c c8a64a4b and R238 storage238.c e39d6110 | Stale ACTIVE, busy, cancellation and short returns. Retain the D05 echo, exact length and quiescence. Blocking file workers stay outside both scheduler lists. |
| R232 tape.c 4e3e9efe, R230 PCM conversion, R247 bank.c 5fd7de27 | Resident stereo overdub and undo avoid storage. Zone loss can withdraw one layer. Keep a prepared bank for arbitrary pitch and random starts. Conversion, interpolation, guard samples and anti-alias filtering have independent costs. |
| R264 vfs264.c 22bc5116, R161 runtime/boot.hpp and R273 project273.c 87821a0d | Pinned handles survive replacement. Recovery switched from old take at turn 51 to new at 52 before acknowledgment at 56. Commit visibility and caller notification differ. Preserve old roots through validation. Slot switch alone cannot guarantee persistent ordering. |
| R269 stream269.c, limits.py and golden.csv 9f814435 | One KiB required submit, take, sixteen 64-byte copies and publication with poll/retire. At two grants per tick 17 remaining turns need nine ticks. One injected 40 ms gap passed at 6 KiB, but 32 deferred ticks added 21 silent blocks or aborted a take there. One grant per block cannot sustain 19 turns per 16 blocks. The 8640 trials model a single gap. |
| R279 replay.py, latency.csv, sd/usb raw, save and paced traces d5aa8073 | At 288000 B/s, first SD pass mixed with inserted saves needed 228 KiB in the model versus 6 KiB by isolated delay. USB mixed needed 1182 KiB. These are replay depths, not measurements of concurrent writing. See the independent PCM16 replay in acceptance.md. |
| R187 tree preservation, R197 exchange preview, R200 flips and R282 composition scope | No byte format changes. Retain opaque assets and original bytes. Prepare a separate edited copy after loss preview. Keep actual format replay in V08. |

Firmware round identifiers refer to the read-only Firmware/Rnnn packages and REVISION files. The eight principal R215/232/238/247/264/269/273/279 archives carry MIT notices. No external or prototype source copied into the header.

## Bandwidth and placement

Observed R138 RP2040-PiZero 125 MHz SPI0 at 20.833 MHz and R140 Alpha RP2350B 144 MHz USB through hub are different complete systems. Loaded sequential 2 KiB reads achieved 520933 and 333102 B/s respectively, at 8 KiB 536988 and 440593. SD 2 KiB loaded p50/p99/max were 1785/33158/33352 µs, USB 5788/7785/10781. Save 8 KiB maxima reached 36682 and 645153 µs. Request time excludes some scheduling gaps. Measure end-to-end span and actual completion cadence separately.

R138 pi/README maps SPI0 clock/MOSI/MISO/CS to GP18/19/20/21. labs/environment/r9g/pins.csv maps panel A SPI1 to GP10/11/12/13. Neither four-wire assignment proves six usable native lines. Native SD memory needs CLK, CMD and DAT0–3. Check connector breakout, pull-ups, voltage, GPIO conflicts, consecutive pin requirements, PIO state machines, instruction space, DMA channels, IRQ load, bus priority, bank placement and CRC costs before V05. At 20.833 MHz the ideal SPI payload ceiling is about 2.60 MB/s, four data lines at the same clock about 10.42 MB/s. Commands, card busy time, tokens, filesystem fragmentation, retries and contention survive. No fourfold application claim. Treat mapped PSRAM or flash as staging for this path. Budget explicit SRAM hops. Flash erase/program needs separate exclusion or qualified safe execution.

Primary comparisons accessed 2026-12-27, design references only. [FatFs disk_write](https://elm-chan.org/fsw/ff/doc/dwrite.html) preserves multi-sector requests and separates delayed writes from synchronization. Its caller buffer may cease to be valid on return. D05 instead pins a borrowed range until retirement. [Pico FatFs SDIO/SPI implementation](https://github.com/carlk3/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico) illustrates PIO constraints including consecutive data pins and a clock relationship. These are driver-specific. Neither its benchmarks nor its pin choices establish support on these boards. No code or license dependency adopted.

## Proposal and limits

Prefer a page per D05 lane to a shared bounce buffer. This pays fixed lane metadata and can strand a partially consumed page, but removes a second payload copy, per-cell service and custom generation protocol. One outstanding range per stream preserves order. Multiple outstanding requests need independent windows or future evidence for resequencing. Admission requires aggregate sustained throughput above demand and a cumulative deficit bound over bursts. A shared media arbiter must prove fairness and maximum delay for each stream. Verify one bounded dispatch and one bounded retirement per page including submission, synchronized handoff and notification. D06 fitsLead covers one turn only. Include both opportunities, all deferrals, media and conversion. An unbounded device or unknown service curve requires preload, explicit soft fallback or refusal.

At 48000 frames/s one quantum is 2/3 ms. For 2 KiB pages the following figures assume full pages and eager service. Submissions/s are averages, with an equal number of retirements.

| Shape | Bytes/s | Blocks/page | Submissions/s | Eight-page headroom after one page unavailable |
|---|---:|---:|---:|---:|
| Mono PCM16 | 96000 | 32 | 46.875 | 224 blocks, 149.33 ms |
| Stereo PCM16 | 192000 | 16 | 93.75 | 112 blocks, 74.67 ms |
| Stereo read plus stereo capture | 384000 | 16 each | 187.5 | Independent 112-block reserves, 32 KiB payload total |

A 40 ms delayed token costs 60 blocks. With four additional blocks for scheduling and guard, mono needs at least three pages and stereo five for this isolated assumption. Repeated 40 ms delays exceed both page periods. Even USB's measured 2 KiB read rate falls below stereo duplex demand before write costs. No duplex hardware approval. One hour mono spans 345600000 bytes, independent of window depth. Cache short loops or account for more requests and stranded page tails. Four simultaneous 2 KiB flips need 8192 bytes and up to four serial completions before the cue, plus old pinned generations. Prestage across scene changes. Preserve independent Tracks chords, Rhythm retriggers and choke, 31/32 timing, missed flips, stale releases and repeated swaps. No retroactive substitution. V08 must check sustained voices and compensated remote lead.

## Inventory crosswalk

Primary inventory 03 and 07, one row per development unit. Ownership is by inspection. Only the focused operations in acceptance.md ran. On PC, Pi Zero, mobile and browser use a worker or asynchronous provider. On both Pico families admit only measured profiles. Recheck all boards and emulated providers against the same ordered bytes and fault outcomes. No device equivalence inferred.

| Unit | Capabilities | D07 use or boundary |
|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | Event state stays in D02, persist edits separately |
| P02 · Timed MIDI generators | M19, M35, M36 | Generate locally from resident data |
| P03 · Audio mixer and conditioning | M20, M22, M23 | Consume prepared blocks, mute a missing lane |
| P04 · Modulation processors | M24, M25, M26 | Resident controls, no storage call |
| P05 · Musical transport and sync | M28, M29 | Own absolute cue and pause policy |
| P06 · Sequencer and automation player | M30, M34, M37 | Preflight scene bursts and ordered changes |
| P07 · MIDI history and record tap | M33 | Snapshot MIDI before service serialization |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | Preload tables and patches |
| P09 · FM and phase-modulation synth | M51 | Resident operator state |
| P10 · Additive, harmonic and formant synth | M52 | Resident partials and tables |
| P11 · Sample and GM playback | M56, M58 | Compose sequential pages or preload multisample zones |
| P12 · Drum instrument and kits | M57 | Pin old and new hits through flips |
| P13 · Instrument rack and layered voice engine | M49, M59 | Admit simultaneous layers and voice tails |
| P14 · Delay and modulated delay effects | M60, M62 | Use D01 history for short feedback |
| P15 · Reverb and spatial return | M61 | Preload impulse data or qualify partitions |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | Local DSP only |
| P17 · Resample and PCM conversion | M65 | Convert and prime across range boundaries |
| P18 · Audio analysis and test signals | M66 | Analyze ready blocks or capture a snapshot |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | Load inactive bytecode outside PB |
| P20 · Mixed-I/O native reference and extension SDK | M70 | Same finite window for native extensions |
| P21 · Audio capture and tape runtime | M78, M79 | Direct writable pages, drain new take, undo by generation |
| P22 · MIDI–CV/Gate mapping | M84 | Control timing independent of files |
| P23 · Network and MIDI Room coordinator | M90 | Network owner compensates lead and jitter |
| P24 · Stream and prefetch manager | M77 | Direct source refill and sink drain |
| I01 · APC Key 25 surface | M39 | Request recall through control owner |
| I02 · P85 Wrap and generic piano surface | M40 | Select prepared generations |
| I03 · Local panel and gesture surface | M41 | Request save without blocking |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | Display readiness |
| I05 · HID/XY modulation surface | M43 | Issue edits outside storage owner |
| I06 · Web/desktop/mobile session surface | M44 | Stage uploads and report failure |
| I07 · LCD HAT surface | M45 | Show bounded progress |
| I08 · OLED and text/status renderer | M46 | Show status only |
| I09 · Control Learn and gesture macros | M48 | Serialize mappings separately |
| I10 · Library browser and mMedia surface | M83 | Browse pinned catalogue snapshots |
| I11 · Lua runtime and programmable console | M72 | Script requests under separate admission |
| L01 · Patchbay and graph-control library | M13, M21 | Graph owner binds ready paths |
| L02 · Shared values and parameter library | M27 | Snapshot parameter values |
| L03 · Session and applied-state library | M38 | Publish applied state at boundary |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Encode edit history independently |
| L05 · Asset, program and instrument library | M71, M74 | Pin validated program and asset generations |
| L06 · VFS and object-store library | M73 | Own handles, extent, lifetime and retirement |
| L07 · Media import and file codecs | M75, M76 | Prepare sample layout and file offsets |
| L08 · Project persistence, take management and recall | M80, M82 | Direct revision switch after verification |
| E01 · Bootstrap and recovery | M01 | Recover validated roots |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | Supply SRAM, cadence and DMA budgets |
| E03 · Early UI / BIOS | M07 | Display boot availability |
| E04 · Device and stack registry | M09 | Advertise backend capabilities |
| E05 · Stack and compute deployment | M10 | Stage inactive images separately |
| E06 · TDM and remote buffer exchange | M11 | Own transport buffers and remote deadlines |
| E07 · Diagnostics and minimal console | M12 | Collect misses outside PB |
| E08 · Numerical and native primitives | M67 | No file path |
| E09 · Performance and prepared-image manager | M08, M81 | Activate validated plans separately |
| T01 · Configuration compiler and authoring | M85 | Compile extents and resource requirements |
| T02 · Native compiler, packer and offline linker | M86 | Link SRAM closure |
| T03 · Resource and timing planner / deployment builder | M87 | Check queue depth and cumulative deficit |
| T04 · Workbench, editor and simulator | M88 | Inject delays and unavailable media |
| T05 · Test, probe and conformance tools | M89 | Verify completion traces and cost |
