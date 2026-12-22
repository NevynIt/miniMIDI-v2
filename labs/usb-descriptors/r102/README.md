# R102 · One chord, 55 lights

[Replay the six takes](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [R112 recipe](R112.md) · [Measured times](results/summary.txt) · [Verified release](results/release.txt)

**Wired R9, 22 December 2026.** Alpha received all 1,152 MIDI packets. Bravo got 1,152 matching timing lights back, plus 211,145 extra lamp messages. Every release arrived in six eight-bar takes. Neither board emitted sound.

```text
Bravo RP2040  ── keys + pedal (0) ──▶  black hub  ──▶ Alpha RP2350B
              ── pads + K8    (1) ──▶   port 3         PIO0
              ◀── lamp replies (1) ────────────────────┘
                                       port 1   stick · idle
                                       port 2   sound card · idle
```

Bravo was an explicitly commanded USB device with its own test ID, F00D:0096. The hub, transfers, counters, software disconnect and lamp replies were physical. **No APC enumerated.** No real key presses, pedal movement, visible lamps, audio streams, microphone use or sample reads were tested. The browser adds an optional local interpretation of the measured note and pedal events. No board or browser was listening during measurement.

## The cost of the lights

Three 16-second performances per column. Each has 112 keyboard and pedal packets, 80 panel packets and 192 timing lights. Each busy take adds 1,279 or 1,280 full 55-lamp repaints. [Original counter windows](results/runs.txt) include ~143 ms for arming and draining each run. Percentiles use the nearest rank on pooled event rows.

| Physical measure | Replies only | Full repaints |
|---|---:|---:|
| Key attacks, USB IN completion p95 / max | 930 / 1,022 µs | 953 / 1,061 µs |
| Key attacks, lamp return p95 / max | 1,953 / 2,044 µs | 2,537 / 2,962 µs |
| All events, USB IN p95 / max | 967 / 1,025 µs | 984 / 1,061 µs |
| All events, lamp return p95 / max | 1,990 / 2,048 µs | 2,235 / 3,020 µs |
| Alpha host completion to MIDI callback, p95 / max | 23 / 24 µs | 63 / 68 µs |
| Alpha callback to dispatch, max | 5 µs | 5 µs |
| Alpha frame routine, mean share of core 0 | 2.842% | 5.102% |
| Longest frame routine / longest foreground USB poll | 62 / 71 µs | 81 / 141 µs |
| Largest gap between foreground polls | 76 µs | 147 µs |
| Host transfer failures / missed 1 ms ticks | 0 / 0 | 0 / 0 |

**Use replies only for normal timing.** Full repaints cost another 2.26 percentage points of Alpha’s first core inside the frame routine alone. The p95 change for a key transfer was 23 µs. Its lamp round trip increased by 584 µs. A separate eight-times-speed burst returned 192/192 replies alongside 9,240 lamp messages with a 3,984 µs maximum. This short run sets no capacity limit.

[Bravo](bravo.cpp) times submission to its USB IN completion interrupt and submission to reading the matching cable-1 reply. [Alpha](alpha.cpp) separately times host completion, MIDI receipt and dispatch. Both use local microsecond counters. The USB IN figure stops at the device completion event. Do not equate it with key-to-synth latency or subtract timestamps across boards. The PIO timer wraps the actual frame routine. Foreground polling, the rest of the IRQ, rendering and available application CPU need separate measurements. The firmware runs a MIDI owner and lamp test, with no DSP or APC Live audio engine. No total CPU headroom claim follows from these percentages.

## What was connected

[Hardware log](results/hub.txt) · Full speed on the single black hub. No cascaded hub appeared. Alpha GP16 D+, GP17 D−, 120 MHz, PIO0 SM0–2, DMA7. SM3 remained free. The application left GP10–13 and GP18–21 released, including startup and recovery.

| Address | Route | USB VID and PID | Advertised endpoints beyond control |
|---|---|---|---|
| 7 | Root 1 | 2109:2822 | Hub interrupt IN 81, 1 B, interval 255 |
| 1 | Hub 7 port 1 | 8644:800b | Storage bulk IN 82 and OUT 01, 64 B |
| 2 | Hub 7 port 2 | 001f:0b21 | Audio alt 1 OUT 03 up to 384 B, IN 83 up to 208 B per frame. HID IN 82, 16 B |
| 3 | Hub 7 port 3 | f00d:0096 | Two MIDI jack pairs, bulk OUT 01 and IN 81, 64 B |

Seven of 32 PIO endpoint slots were occupied. Four served EP0, one polled the hub, two carried MIDI. On disconnect usage fell to four and returned to seven on every rejoin. The card stayed at alternate zero. Storage, HID and audio class drivers were excluded. No SD, SPI, TDM, speaker, mic, OLED, strip or PSRAM service ran. The verified stick and card remained connected. The supply was already on. Responsive devices and a quiet probe establish operational power only. No rail voltage or current margin was measured.

**Discovery needs a fallback.** Three of four independent host starts on the powered hub worked, one pilot and two of three final-image attempts. Each successful start reached Bravo in 2.825 s. The miss had zero configurations, one control slot, four successful and five failed host transactions at 8 s. A fresh RAM boot recovered without a cable change. The cause remains open. USB frame ticks alone would have given a false positive.

## Faults and recovery

[Fault log](results/faults.txt) · [Shared transport](../r96/host.hpp) · [Test phrase](phrase.hpp)

- Bravo sent an invalid third cable. Alpha rejected the packet before dispatch.
- With sustain, two keys down, one released but sounding and a pad held, the test deliberately stopped draining the simulation queue. The 33rd packet was a note-off. Its failed admission retired the old session, all 32 stale packets and the holds. All 55 lamps and the fresh phrase came back.
- On three separate USB pull-up disconnects, one queued attack was discarded each time. Alpha cleared all three sounding notes, pedal and pad. The host observed removal within 64–128 ms including control polling. Its remove-to-rejoin interval was about 794 ms including the harness pause. The USB stack reported 14, 34 and 33 failed completions in those unplug windows. No failure occurred in the timed performances. Each new session validated the full panel in 7.957–8.883 ms from Bravo’s mount callback. No stale event played. The next 24/24 packets and replies matched each time.
- Closing the probe bridge immediately after sending a reboot command left Bravo’s uptime advancing. Flushing and keeping P1 open another 180 ms fixed the operator sequence. Both repeats rebooted and rejoined with zero autonomous notes, 55 valid lights and a 284 ms host removal-to-mount interval. A fresh Alpha start after that also passed.

## Handoff at 00:29:26 UTC

Alpha’s installed R105 flash matched the pinned image before every temporary SRAM load. Native USB on the observed 5-1 returned to R105 in Panic with gates, voices, host, SD, streams, speaker and audio output enables zero. Re-enter ROM via native CDC BOOTSEL after rediscovery or use P2 SWD. **Bravo now runs R102B revision 2**, idle with zero pending events. Its P1 SWD installation passed chip and live UID checks, guarded flash UID verification, exact 36,864-byte padded readback and advancing uptime. Recover via P1 SWD. Charlie on 3-1 stayed on R95net. Delta answered Halo104 in app mode over P3. Preserve the resident updater and keep Delta’s USB disconnected.

The probe at 7-1 passed self-test and idle. SWD deselected, bridges off, no queued or pending work, enables and pulls clear. Cumulative P1 UART errors increased from 0 to 3 across the session including resets. P2 and P3 remained at 1 and 3. No overflows. Both final P1/P4 tests matched 20/20 pings without new errors. No cable or media changes. All clients closed, panel released.

## Reproduce the offline checks

From the USB lab folder, run `bash r102/check.sh`. Append the lab’s local base URL to include muted Chromium. It rebuilds and checks both images, extracts the actual APC Live pad and packet functions, checks the MIDI owner under ASan and UBSan, recomputes the statistics and compares all 1,152 timing rows to the native replay. The browser test compares those rows with WASM, checks controls at four widths and verifies the preview score with audio disabled. A clean rebuild reproduced both measured UF2s byte for byte. [Build and operating details](R112.md).
