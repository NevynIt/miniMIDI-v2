# D02 evidence and decisions · 27 December 2026

## Agreed requirements

At primary 6e1ce8ed2c9a14e71a359d4a133c37e0c50989e4 the architecture and inventory baseline remains 3a51b7210ce367162545fa09c0f0e715133535c8. See firmware/architecture 01, 02 and 08, firmware/inventory 06 and 07. Preserve complete ordered short MIDI, implicit endpoint time, locally schedulable events, stable identity, independent generic byte directions and 32-frame SRAM playback. The full unit partition below uses inventory 07's capability IDs. Earlier common platform and memory research stays pinned at D01 draft c742d54533ab58a74031e717c9111e87f3d06916. Both accepted D01 inputs and their review chains agree on one trivial, empty-on-value-initialization track payload. No prior MIDI prototype defines the new ABI.

## Evidence matrix

R numbers refer to the matching Firmware export, README, source and trace at its REVISION or to the named earlier Git revision. Observations are fixture-specific. The last column gives draft choices or explicit exclusions.

| Units and capabilities | Observed workload and limit | Proposal and alternative |
|---|---|---|
| P01 M14–18, L01 M13/21 | R225 aaf3b6d7 transform.c retains split and pitch across held-key edits. A seventeenth output fails atomically. R223 binding.c and golden.csv show a pulled cable can strand a release | Stable merge, const fanout and explicit filtering. Transformer owns held mapping. Patchbay ADR 0002 forbids automatic cleanup on cable edits |
| P02 M19/35/36, P05 M28/29 | R228 transport and R242 aeb6099b timed.c reserve echoes and release pairs. golden.csv starts at 5, 3005 and 6005 | Reserve consequences before attack. Keep musical phase outside endpoint data. Forward realtime clock bytes unmodified |
| P06 M30/34/37, L04 M31/32 | R243 e9dde3ea player.c limits mixed cues to 32, rejects 33 without click mutation. R262 records original frame and ID | Schedule only prepared MIDI, retain score IDs and automation externally. A click, scene or tempo cue need not consume a MIDI record |
| P07 M33, P21 M78/79 | R244 ee432bf0 history.c and native.csv retain frame, source, pedal and FIFO strikes across bars. R232 tape owns PCM copies | Archive before track reuse and preserve bindings with takes. MIDI windows cannot reconstruct bars or missing original arrival phases |
| P03 M20/22/23, P04 M24–26, L02 M27 | R224/226/227 applied values, conditioned PCM and modulation | Map CC in order. Keep sample-rate curves in D01 PCM/value lanes. A final scalar loses intermediate changes |
| P08–P13 M49–59 | R229/245–249 bounded voice engines, missing samples and shared pools | Events feed per-instance logic. Distinguish zero velocity from raw Note Off. Chokes, steals and release ownership belong to D03 |
| P14–P18 M60–66, E08 M67 | R230/231/250/251/265/266 PCM analysis, effects and kernels | Consume mapped automation or emit explicit messages. No MIDI queue in a pure audio kernel |
| P19 M68/69, P20 M70 | DSP-VM tests/msp.cpp bursts(), R234/252 Pulse bounds and R267 mixed oversized rejection | One representation for interpreted and native bindings. Bound selected expansion offline instead of changing the format for each program |
| P22 M84 | R233 368ab000 cv.c accepts an optional ordered offset array, holds pitch and carries gate pulses across blocks | Consume ordered offsets without a side array. CV calibration and output lanes remain separate |
| P23 M90, I06 M44, L03 M38 | R240/258/268 queue pressure, delayed duplicates and peer loss | Keep packet sequencing and acknowledged actions above generic streams. Do not retry committed musical work |
| P24 M77, L06 M73 | R215/238/269 async retirement and stalls | Stage future score data with lead. Bulk media and storage traffic do not pass through console FIFOs |
| I01 M39, I02 M40 | R256 ae4d0a1a apc.c and golden.csv separate key releases from actions and lamp feedback. Tests include 129 releases. R257 41f29b75 i02.hpp checks owner and generation, disconnect spares the other cable | Bind by session and cable, retain active notes per owner. Drain across admitted windows or silence the owner. Never assume one window covers all keys |
| I03–I05 M41–43/47, I07–I09 M45/46/48 | R210/211/220–222/235/239/259/260 panel, learn, key light and display traffic | Teach mappings from original bytes. APC palette uses MIDI, RGB SysEx needs fragmentation. Native pixels, HID and non-MIDI controls keep their HAL formats |
| I10 M83, I11 M72, L05 M71/74 | R261 Lua, R263/272 program selection and browser actions | Parse CDC outside playback. Bind programs at prepared boundaries. No console syntax or yield state in a MIDI event |
| L07 M75/76, L08 M80/82 | R241 codecs, R273 take recovery, R187–203 reversible Pack editing | Preserve long files, original bytes and unknown fields. Decode and resolve assets before scheduling. Report losses before separate restricted export |
| E01 M01, E03 M07, E04 M09, E05 M10, E09 M08/81 | R205/216/217/236/254/255/281 bootstrap, stale registration and replacement | Unique function ID and quiescent generation change. Firmware loading and registry are external. Keep maintenance bytes distinct |
| E02 M02–06, E07 M12 | R204 1ce55d19 runner.c and golden.csv cross 31/32 with four entries. R206/207/214 define clock and ownership. R218 counters and R209 d1f718a1 comm.c separate duplex cursors | One block snapshot and owner. No absolute timestamp per event. Use bounded diagnostics outside note delivery |
| E06 M11 | R237 link.c and golden.csv have four events per wire fixture. R278/280 physical reduced lanes establish digital timing only for their profiles | Preserve intended block, peer, epoch and order. Explicitly budget wire count and lead. Local capacity grants no transport bandwidth |
| T01–T03 M85–87 | R212–214/234/253/270 config, linking and stale plan rejection | Check route closure, simultaneous releases, helper costs, SRAM and service deadlines. Reject oversubscription before activation |
| T04–T05 M88/89 | R204/274/282/283 replay and worker recovery. R276 four attacks drive one voice. R277 371bfd1b offline evidence reports 1152 ordered packets yet physical host admission held | Compare exact event sequences and failures across targets. No general timing or hardware inference |

## Why 51

Observed in labs/dsp-vm/tests/msp.cpp, 16 inputs at offsets 0,2,…,30 generate three outputs each at intervals +2,+6,+9. Both attacks and releases test capacities 24/47/48/64. At 47 the last event is lost. Audio Buffers ADR 0007 splits a ten-note chord 8+2 with an eight-byte local record. R209 instead handles 16 USB packets and four queued windows. Its golden.csv records the full fifth put and new-generation errors. These limits measure different boundaries. None is a voice count.

The proposal retains status and two data bytes, one prepared port index and one optional local offset byte. A declared status uniquely determines length in this subset. Reject nonzero padding and invalid data. Reserving one byte even on untimed HAL paths buys a single direct layout for R233-style timed gates and ordinary taps. The adapter supplies no timestamp. A four-byte record with separate timing saves space for endpoint-only storage but requires synchronized parallel edits, merge and lifetime. An eight-byte record wastes local space on redundant metadata.

With the count inside the D01 allocation, one through four cells fit 12, 25, 38 and 51 complete five-byte records. Four cells are the smallest admitting the observed 48-record release burst. Use all remaining places. A 32-entry limit would lose 16 events in that workload. A 64-entry limit needs six cells. Compared with one-cell storage this costs 192 extra bytes per window and another 288000 logical clear bytes/s per continuously rotating track at 48 kHz. Small boards can use a static pair and share completed views. They must reject a plan that cannot afford it. No assumption that 51 always suffices.

## Boundary decisions and contradictions

* [v1 message copy](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/msg_MIDI.cpp) copies a fixed array. [USB MIDI](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_MIDI.cpp) contains initialization and tick placeholders. Neither settles ordering. DSP-VM ADRs 0026/0028 preserve status and original bytes. Retain the prepared local port through a merge unless deliberately collapsed. A source-specific release requires identity at the consuming owner.
* ADR 0028 permits dropping failed appends. Keep prefix preservation but require explicit failure handling. Audio Buffers ADR 0008 suggests buffering before the first bottleneck. Use bounded staging only where a plan accepts latency. No automatic replay of a missed wire slot. ADR 0010 Panic clears musical rings and history while preserving controls. Detach isolation differs from a performer intentionally pulling a cable.
* R209 check.c and evidence.txt exercise CIN, stale clocks, rollover, split LF, NUL, full retry and reconnect. R84 e3d003a0 and R43 0bf8326e motivate cleanup. A 64-byte raw queue per direction admits one full fixture chunk. Adapter owns framing and any partial writes. Network, UART, BLE, RTP, DIN/TRS, USB host/device and virtual endpoints must handle their own timestamps, packet sizes, link rates and running status. R209 atomic queues remain a possible adapter for independent threads. Draft endpoints require serialized access and provide no atomics, no implicit multi-window queue and no DMA safety.
* SysEx stays outside short MIDI. Use separately budgeted ordered fragments with session, cable, transfer identity, start/end and length. Preserve interleaved realtime at the adapter, reject gaps, abort partial state on detach or pressure and never leak a fragment as notes or console commands. No fragment ABI, MIDI 2.0, file parser, retransmission, voice allocation, driver or scheduler proposed here.

## Circuit traces

R192 preparation is pinned at 39bc8fc28500895c9b0646b7e188e49bb7634281. In labs/sequencer/r192/profile.js scene zero selects [0,1] per lane in example(). test.cjs and results.txt establish a 96000-frame second pattern boundary, 1000 frames per microtick at rate 3, 48 kHz and 120 BPM. I ran the pinned schedule preparation against a recording add callback for each profile, seed 1, lane 0, delay 2, raw probability 7 then 0. First attack tick/key changed from 240000/50 to 2160000/57. The next pattern began at tick zero with key 55. This checks preparation only. The recorded R192 clock replay supplies frames 2000 and 18000. One draw governs the complete step. D02 takes these prepared inclusion decisions as input. The R192 reader models one scene and bounded chains with inferred device behavior, not complete native equivalence.

The C++ client adds a synthetic release at 95999 before the next scene-pattern attack, maps Tracks and Rhythm to distinct local ports and channel statuses and checks the first three R200 hit positions. R200 548fea90 labs/usb-descriptors/r198/render.js and r200/README.md establish the later V08 comparison with the same hits repeated at +12000, B held 24000, missing flip, stale releases and independent Tracks synth chords. This draft covers delivery, not sample cuts. R187–191 and R193–203 concern preparation, controllers, editing, import, rendering and listening. Preserve unrestricted scheduling and avoid any runtime profile tag.

## External comparison

Primary material consulted 2026-12-27. No external code copied. miniMIDI requirements govern.

* [MIDI Association MIDI 1.0 summary](https://midi.org/summary-of-midi-1-0-messages) gives channel and system byte patterns, reserved statuses and Exclusive framing. Use the defined short lengths, keep F0/F7 in the fragment path. The table supplies no queue policy.
* [TinyUSB 0.18.0 MIDI device](https://github.com/hathach/tinyusb/blob/0.18.0/src/class/midi/midi_device.c), MIT. USB framing, stream writes and cable treatment belong at the edge. Keep explicit local port bindings and avoid USB packet layout as the processing ABI.
* [CLAP 1.2.2 events](https://github.com/free-audio/clap/blob/1.2.2/include/clap/events.h), MIT. Reuse sorted sample-relative processing order conceptually. Its general event headers and event spaces are unnecessary for a fixed short-message list.

## Checks and limits

Host commands and observed output in README.md. An additional temporary probe checked all 256 status bytes with zero data (122 supported) and every pair of input counts 0–51 (2704 merges), checking order and unchanged destination on pressure. Compiler and runtime checks from v1 follow.

```sh
c++ -std=c++17 -O2 -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o checked
./checked
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -mcpu=$cpu -mthumb -std=c++17 -Wall -Wextra -Werror -Os -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
done
```

GCC 12.2.0 and Emscripten 3.1.64 under Node 22.24.0 agreed. Arm GCC 12.2.1 objects referenced memset, printf and unwind support plus memcpy on M0+. Audit linked helpers and actual stacks separately. Desktop and Node execution do not qualify browser audio, mobile, Pi, RP2040 or RP2350. V03 should replay full bursts, tie order, overflow, release protection, split/merge and fanout through real adapters. No physical service or latency claim.
