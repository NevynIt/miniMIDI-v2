# D05 · HAL design evidence · 27 December 2026

**Agreed.** At primary e6a31ef5f72ea0554250bb80cfd7fd704be591e2, history c2d6f01b, e67adad3 and 3a51b721 establishes [five families](../../../../../firmware/inventory/06-hal-device-families.md), [memory and clock](../../../../../firmware/architecture/02-memory-buffers-and-clock.md), [streaming](../../../../../firmware/architecture/04-storage-and-streaming.md) and [timing](../../../../../firmware/architecture/08-module-execution-and-timing.md). Use prepared shared memory, independent adapter progress and bounded CPU entry times. The 32-frame timeline continues during stalls. Keep baseline MCU PB code, constants, stack, helpers, descriptors and accessed data in internal SRAM.

**Evidence.** Followed 48 unique [predecessor commits](handoff.json) with git show. Compared D04R, D03R, D02 and D01 final sources and checks and the audit crosswalk. Reconciled all 57 unit memberships and 90 distinct capability names against [inventory 07](../../../../../firmware/inventory/07-binary-module-plan.md) and [catalogue 03](../../../../../firmware/inventory/03-module-catalogue.md). Carry forward [D04R research](../../D04R/v1/analysis.md) and [D03 audit](../../D03/audit/coverage.csv) for the R204–284 series. The latter records original processing verdicts. The matrix here addresses HAL participation. R numbers refer to Firmware research packages at their REVISION files, indexed by the [research catalogue](../../../../firmware-rounds/README.md). Historical source, README, trace and failure results are inspection. New executions are limited to [conformance](acceptance.md).

## Family decisions and alternatives

All H identifiers refer to [HAL catalogue 02](../../../../../firmware/inventory/02-hal-catalogue.md). The following are proposed representations. No device or application selector enters the PB path.

| HAL roles | Evidence and conflict | Decision |
|---|---|---|
| Communication H09,24–25,27,49–50,53,56,58–59,64 | R209 d1f718a1 comm.c, golden.csv and detach/pressure replay distinguish CDC and ordered MIDI. USB and network packets have their own timing | Reuse D02 RX/TX, including identity and scheduled offsets. No extra arrival timestamp, device parser or pixel route for APC feedback |
| Audio H13–20 | R219 fdc65945 audio.c checks lead, epoch and rate. R278 074febf1 reports two 32768-frame stereo marker runs with no mismatches in a two-slot profile | Reuse D01 directly. Producer readiness and grouped publication are owner obligations. Drop historical 31-block lead ceiling and avoid per-read leases |
| Control H04–06,30–34,41–44,51,54–55 | R210 93ae95b3 control.c and golden.csv distinguish relative counts, encoder ticks, contacts, held releases, clipped calibrated CV and raw ADC | Ordered typed records. Resolve units per ID. Adapter owns raw calibration and diagnostics. A last-value bank alone loses same-frame gate edges |
| Pixels H45–48,51–52 | R211 7480455c pixel.c checks page/stride and replaces pending jobs. Golden traces cover four surfaces | Logical mono/RGB565/RGB tiles with compile-time stride. Reuse an output range. Coalesce only before acceptance. Wire permutation belongs to adapter |
| Storage H28–29,35–40 | R215 c8a64a4b async215.c publishes separately from retire. R238 e39d6110 storage238.c withheld a worker through 400 PB windows and tested late ACK, cancellation and short reads | One pinned array per lane, D04R ticket and exact publication. Admit the known last partial page at its actual length. A short physical completion fails closed. VFS, snapshots and durable flush belong upstream |
| Infrastructure H01–03,07–08,10–12,21–23,26,57,60–63,65 | Clock, buses, DMA, USB controllers, TDM, discovery, commissioning and bench resources support multiple functions | Assign and price independently. TDM transports local copies, SWD provisions. Neither creates a sixth media family |

## Module crosswalk

The M column lists every primary capability once. The last column identifies direct support, composition or another owner. Historical implementations establish use cases, not mandatory dimensions.

| Units | M | Evidence and limit | Smallest HAL role |
|---|---|---|---|
| P01–02 | 14–19,35,36 | R225/242 relay and bursts | Direct D02. Bound expansion and releases above HAL |
| P03–04 | 20,22–26 | R226/227 mixer and modulation | Compose PCM and controls. Keep routing and ramps local |
| P05–07 | 28–30,33,34,37 | R228/243/244 clock, score, history | Compose ordered windows and staged capture. Transport owns beats |
| P08–10 | 50–55 | R229/245/246 kernels | D01 output. No HAL per voice |
| P11–13 | 49,56–59 | R247–249 zones, choke and layers | Ready generation and PCM. No file call for resident banks |
| P14–16 | 60–64 | R250/251/265 tails and history | Direct local windows. DSP owns state and continuity |
| P17–18 | 65,66 | R230/231 conversion and metering | Adapter conversion or prepared helper. Snapshot before deferred analysis |
| P19–20 | 68–70 | R266 limited events and R267 mixed native | Compose qualified views. Reject unsupported backend capacity |
| P21–22 | 78,79,84 | R232/233 tape and CV | Output ranges, calibrated controls and timed gates |
| P23–24 | 90,77 | R268/269 peer loss and refill | Communication and staged input. D03R RR or dedicated service owns progress |
| I01–03 | 39–41 | R256/257/220 pad, pedal, encoder | MIDI or normalized edges according to protocol |
| I04–05 | 42,43,47 | R221/239 lights and HID | Pixel tiles and controls. Keep MIDI lights on MIDI |
| I06–08 | 44–46 | R258/259/222 browser, LCD, OLED. R235 physical input held | Virtual and physical surfaces share representations. No bench claim |
| I09–11 | 48,72,83 | R260/272/261 macros, audition and console saturation | Compose controls, bounded asset input and byte stream. Lua belongs to D09 |
| L01–04 | 13,21,27,38,31,32 | R223/224/240/262 binding, values, clients and undo | Other owners publish coherent changes. No driver registry in helpers |
| L05–06 | 71,74,73 | R263 generation and R264 failed flush | Compose range descriptors with pinned object identity |
| L07–08 | 75,76,80,82 | R241 import and R273 interrupted save | Staged reads and writes. Keep parsing and commit outside playback |
| E01–03 | 01–07 | R205–207/214–216/236 bootstrap, memory, clock and loading | Other owners initialize, schedule and retire |
| E04–06 | 09–11 | R217/254/237 discovery and lanes | Bind sessions and lead. D12 owns remote isolation |
| E07–09 | 12,67,08,81 | R218/208/255 diagnostics, math and activation | Bounded console, target arithmetic, stopped activation |
| T01–03 | 85–87 | R212/213/234/253/270 schema, binding and admission | Offline validation of resources and closures |
| T04–05 | 88,89 | R274/204/271 replay | Test virtual adapters and instrument physical runs separately |

## Earlier assumptions and failures

* v1 [USB](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB.cpp) services TinyUSB and tracks SOF. [DSP](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.cpp) includes an allocated waveform export test. Keep USB timing reconciliation inside adapters and file tests outside PB. No source reuse. Root license unconfirmed.
* v2 labs/usb-descriptors/docs/adr 0001–02 and labs/audio-buffers/docs/adr 0002,0004,0006,0008,0012 (history bbdbfc3e and 79af7e03) support local audio time, prepared windows, buffered bursts and TDM frame agreement. Core 0 usually services adapters and Core 1 runs PB. Reprice exceptions. Older fixed ring sizes and timestamps are fixture details.
* R215's two-owner stress covered 100000 requests and 14285 cancellations with its own atomic protocol. D04R is serialized. Use synchronized publication outside the lane. R269 9f814435 golden.csv records one miss with zero injected stalls, eight deferrals and 32 blocks. Discard its 19-turn fixture. Do not copy one cell per grant. Qualified mapped PSRAM or XIP reads can remain direct outside baseline PB. Erase/program is maintenance.
* R275 06699f0b reports a same-bank call peak of 1509 cycles with setup-through-IRQ span up to 17262. DMA priority raised the former to 1781 and reduced the latter to 10544. Include interference even for autonomous work. R276 8155196a passed 30000 digital non-audio blocks. Reset and audio qualification remain separate. R277 371bfd1b holds physical host admission. R280 94c52eb1 replayed 64 captured PCM windows. None guarantees a combined schedule.
* R279 d5aa8073 evidence.txt records worst reported SD and USB periods of 39112 and 22997 microseconds and missed blocks. Simultaneous physical read/write remains held. A 2048-byte PCM16 read covers 1024 mono frames, 32 blocks or 21.33 ms at 48 kHz, half as long in stereo. Even one observed stall can exceed a page. Size reserves against supported latency and throughput or pre-stage and define fallback. No medium-wide guarantee or fixed SPI/SD mode follows.

## Planner and worked cases

Bind a profile to exact target, image, helper closure, placement, alignment, byte order, DMA visibility, physical transfer limits and session. Check each range fits the local array and object. Price D04R synchronous edges per caller. Submit and start inspect one slot each. Completion and collection are indexed. Only offset is queued because a lane binds one stable array and count until collection. No payload loop. A shared multi-entry pool saves metadata only if it also proves disjoint reservations. A flag alone cannot reject an obsolete completion. One ticket per logical batch avoids per-cell polling. Add copies of descriptors, synchronization and device resources. If hardware needs chunks, prove the chain or bounded service schedule before admission.

At 48 kHz all PB work shares 666.67 microseconds. Include mandatory IRQ, scheduler, bus stalls, adapter cadence, conversion, launch and return publication per core. Budget full-duplex buffers separately. A 2 KiB transfer uses 32 D01-sized cells of payload, plus metadata. Keep periodic I/O independent of refill. Stage at least 96000 bytes/s per continuous mono PCM16 channel. Validate actual slack and clock drift. Keep 16-bit samples and target-specific arithmetic in consumers. Wide object offsets and range checks occur once per request. Requalify RP2040, RP2350, Pi Zero, desktop, browser and mobile independently.

The executable maps one complete range, busy, stale and removal, independent MIDI and audio, normalized motion and contacts, and a padded display update. Consumer supplies musical playback and simulated transfer progression. V05–07 physical work needs separate authorization. Tracks and Rhythm share the same endpoints. Preserve ordered microtiming upstream, keep old bank generations pinned, account for simultaneous scene bursts and publish only prepared ranges before the hit. Deliberate absence cuts the lane. Pending at cutoff means silence and later drain without replay. Busy accepts nothing. Preserve independent Tracks chords, stale releases, choke and automation. R200 548fea90 retrigger.log reports 24000 exact frames per profile, five cuts or four when missing. V08 retains repeated flips and compensated remote lead. No HAL format tags or importer. Preserve unknown data and report restricted-export losses upstream.

## Primary comparisons · accessed 27 December 2026

* [Pico SDK 2.1.1 DMA](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2_common/hardware_dma/include/hardware/dma.h) (BSD-3-Clause) describes transfer counts in configured elements and abort caveats RP2040-E13 and RP2350-E5. Convert bytes to checked hardware counts at binding or launch. Never infer quiescence from a timeout or stray IRQ.
* [Linux v6.12 DMAEngine](https://github.com/torvalds/linux/blob/v6.12/Documentation/driver-api/dmaengine/client.rst) distinguishes asynchronous termination from synchronization before freeing resources. Adopt that lifetime distinction. No kernel API or callback requirement.
* [TinyUSB 0.18.0 audio](https://github.com/hathach/tinyusb/blob/0.18.0/src/class/audio/audio_device.h) (MIT) exposes buffered reads and stream support. Keep packet/FIFO adaptation behind D01 windows. No USB cadence imposed on other families.

Concepts only. No third-party implementation, asset or trace imported. R209, R210 and R219 include MIT notices. R211 and R238 have no top-level LICENSE in the inspected archive and were used only as evidence. miniMIDI decisions govern.
