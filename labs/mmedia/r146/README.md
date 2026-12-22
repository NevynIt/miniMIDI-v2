# R146 · Studio146 on Waveshare RP2040-PiZero

[Travel card and Linux hookup](PLAY.md) · [Linux helper](studio146.py) · [Public lab](https://ai.dweomyr.it/minimidi/mmedia/#r146) · [Earlier player](../r139/README.md)

The installed release is Studio146-PiZero.uf2, SHA-256 `4d1f0eed5c9756a6fda5e3c28c1ec894ea11d3aeeb27d567f1744450ba25ae95`. The travel bundle includes the UF2. The public checkout contains sources and aggregate results only. The integrated boot uses R88 Studio guard mode at 120 MHz. The full Studio engine, sequencer, patchbay, mixer, effects, Lua terminal, project staging and explicit internal boot settings remain linked. The flash demo and card volumes are read-only. No settings were saved in this trial.

## Evidence on the installed image

Native USB exposes eight interfaces, ten endpoint directions and 1,792 bytes of endpoint DPRAM. Stereo UAC2 uses 48 kHz PCM16 both ways, 192 nominal bytes/ms, up to 196 bytes, with asynchronous feedback. EP1 IN captures the digital mix. EP2 OUT plays to Studio and EP2 IN returns feedback. CDC uses EP3 IN and EP4 both ways. EP5 carries two MIDI cables and EP6 carries both MSC volumes.

- The operator verified one physical port and its full flash identity before changes, through BOOTSEL and after each install. A separate final ROM verify compared the installed image with the delivered UF2. A normal reboot and ROM reboot each returned the serial identity and 20 pings. The six-second R88 watchdog requires a live audio heartbeat. Timeout selects ROM. No artificial crash was induced.
- Linux sent MIDI A middle C at velocity 55, then note-off. The digital return peaked at 5,929 left and 4,445 right. The final second after Quiet was all zeros. MIDI B played six checked Tide presets. All 3,840 flash sectors matched the generated Studio image. Both LUNs reported write protection. LUN1 was initially absent, appeared after explicit sharing, then ejected independently. The operator issued no write commands. The card reader verified the R138 source and R142 copies by CRC.
- The serial Lua expression `?6*7` returned 42. A project snapshot returned 3,958 bytes and was cancelled. Afterglow advanced through 18 steps in the 2.5 s window, with both FX returns active and a 1,268 µs worst block, zero misses. The offline START.HTM opened in muted Chromium with all 16 PiZero controls. Hardware replies and the page were tested separately.
- A real native USB MIDI replay used the APC mk2 protocol. The board returned all 55 distinct lamp addresses. It played a sustained key, accepted K8 from 90 to 91, opened Pages, Drums, Scenes and Keys, and played the grid. Shift + Stop cleared the sampler, a blocked key left the attack count unchanged, and the next Play unlocked without starting. A fresh key then sounded. Turning the bridge off cleared the held note. A new session repainted the lamps. A five-second stereo capture ended in silence.
- Direct J2 PIO host startup, empty polling, native identity and the role exclusion passed. Physical gear, a hub, disconnect under load and external audio routing on the destination Pi were unavailable. The helper passed a pseudo-terminal test with simulated ALSA commands for status, stop, synth and sample, plus partial-write and backpressure checks. The board tests used the same Linux ALSA tools directly.

### Simultaneous traffic

Each trial used an explicit hardware PCM node, a 4 s stereo capture, a 3.4 s digital playback stimulus, both MIDI cables, status queries and repeated pairs of 512-byte BOT reads from the two volume headers. The sample held for about 1.6 s. The following counters cover the overlap after clearing meters. Peak DSP budget is 1,333 or 1,334 µs per 64 frames.

| Patch / pages | Read pairs | Refills | CPU 0 / 1 | Worst block µs | Starved blocks | Playback underruns | Late USB | Longest USB gap µs |
| --- | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| Dense / 8 | 91 | 161 | 36.4 / 71.6% | 1,208 | 1 | 1 | 9 | 6,947 |
| Loop / 10 | 92 | 0 | 17.1 / 69.4% | 1,092 | 0 | 0 | 2 | 1,913 |
| Dense / 10 | 89 | 161 | 35.4 / 71.6% | 1,127 | 0 | 1 | 10 | 6,190 |
| Dense / 10 | 91 | 161 | 35.5 / 71.6% | 1,209 | 0 | 1 | 8 | 6,264 |

Zero DSP deadline misses, capture overruns, MIDI drops and refill I/O errors in those four windows. USB delivery was imperfect. SPI, FatFs, the two volumes and native USB share core 0. Read-only access prevents writes but cannot remove card delays. Depth is eight 48-frame intervals. Loop is the conservative choice. Leave sharing closed when playing. Do not infer the earlier Play139 polyphony from this profile.

## Memory and ownership

| RP2040 image | Flash span | Static RAM | Free at idle | Main / audio stack observed |
| --- | ---: | ---: | ---: | ---: |
| Play139 read-only | 109,052 | 241,952 | 12,000 bytes below main stack | 1,888 / 604 worker |
| R88 Studio guard, rebuilt | 1,456,756 | 184,044 | 69,908 before heap | unmeasured |
| Studio146 | 1,551,952 | 181,552 | 38,952 runtime | 4,404 / 5,492 audio |

Static spans RAM origin to BSS end and includes RAM code. Studio146 saves **60,400 static bytes** versus Play139. Play139 reserved a further 16 KiB for main. The measured BSS end was 12,000 bytes below the reserved stack bottom, including both scratch banks in total RAM. Its runtime heap was not instrumented. Studio146's main stack occupies both contiguous scratch banks, 8 KiB total. The audio core uses the upper 12 KiB of a 36 KiB static boot stack. The lower 24 KiB is leased to Lua, project staging or the foreground SD validator and reader. Stack paint measures post-boot audio use, not startup depth. The firmware counts free heap blocks plus unextended heap. Fragmentation can still refuse a request.

Core 0 allocates the bank, one refill buffer, 1–8 voices and a separate contiguous page pool before publishing a stable address. The six presets use up to five zones. Tables are bounded to eight files and eight zones. The cache uses 2 KiB per requested page and voices cost 72 bytes each. A new bank must fit beside the old one with a 4 KiB reserve. Loader failure leaves the old pointer in place. Core 1 owns 64-frame rendering, the event ring and cache publication. A parked block protects retirement. The R88 engine and its normal USB queues stay resident.

Ten pages and four voices requested 29,752 B and left 9,184 B free. A six-page single voice left 17,592 B. Each optional bus role reserves 14,335 B plus allocator cost, including alignment for 10 KiB of DMA rings. The optional block display uses 256 B and reports peak level. Eighteen load / pressure / note / Panic / unload cycles covered all presets three times. Requests for 32 pages and eight voices were rejected and the old preset still played. Twenty alternating role reservations, conflicting requests, and ten scope cycles all returned to 38,952 B. Early experiments with more DSP code in flash missed deadlines. The release keeps the rack, native voices and VM execution hot.

## Physical assignments and limits

Checked against the [Waveshare schematic](https://files.waveshare.com/wiki/RP2040-PiZero/RP2040-PiZero-Schematic.pdf). Use the RP2040 GPIO numbers, not Raspberry Pi BCM numbers.

| Function | GPIO | J4 physical pins |
| --- | --- | --- |
| Native device J1 and USB serial recovery | Dedicated USB | Keep GP0/1 free for UART0 |
| I²C0 SDA / SCL | 4 / 5 | 8 / 10 |
| J2 PIO USB D+ / D− | 6 / 7 | 31 / 26, keep free |
| TDM BCLK / FS | 8 / 9 | 24 / 32 |
| TDM base TX / follower TX | 10 / 11 | 23 / 19 |
| Local I²S BCLK / WS | 12 / 13 | 21 / 33 |
| Local I²S TX / RX | 14 / 15 | 7 / 29 |
| microSD SPI0 SCK / MOSI / MISO / CS | 18 / 19 / 20 / 21 | On-board socket |
| Reserved HDMI signals | 2, 3, 16, 22–29 | No alternate use |

Both ends select a role first. Connect enables I²C at 400 kHz, address 0x36. A four-byte greeting and commit carry 0x46, step 1 or 2, a nonzero token and step XOR token XOR 0xa5. The reply is token XOR step XOR 0xb6. Outputs stay released until agreement. Base renews about every 75 ms. The follower has a 250 ms lease. A stalled receive DMA trips foreground fallback after 3.5 ms without progress. Foreground delays can extend detection.

PIO0 SM0/1 use the R120 shifters, 256 clocks per frame, main stereo in word 1. This point-to-point audio link omits the R9 multi-board control frame. PIO1 SM0 derives 64 I²S clocks per frame from TDM. DMA 0–3 use 128-frame rings. Hardware pinless tests looped 1,024 words through PIO and DMA for each role. Without connecting the GPIO mux the base TX consumed 402 words in about 1 ms including FIFO fill. The follower queued nine and waited. Stopping clocks and advancing the test timeout exercised fallback. Handshake success and out-of-order rejection were simulated. No claim of external sync, I²C acknowledgement or codec audio.

The optional J2 host reserves PIO0 SM0–2 and DMA7 until reboot. A bus role excludes it. The SDK host stack uses Pico-PIO-USB 0.7.3, the R96 capability parser and a compact bulk MIDI 1.0 driver. Limits include one hub, two devices, 768-byte configurations, 12 endpoint slots and one MIDI endpoint pair per peripheral. It recognizes the two-cable mk2 and generic MIDI inputs, and counts AudioStreaming interfaces by device. No external USB audio class streaming. Removal retires bindings and stops held music. The native bridge requires a Linux route and a fresh session after removal. Earlier R96 simulated hub coverage and R101/R110 mappings informed this work. R110 physical results belong to a different board.

## Rebuild and replay

Use the lab SDK and toolchain with the pinned Git objects available. Place a private target.h in an empty build directory defining BANK_ID and BANK_DIR for the existing R139 handoff. No card files are copied. Run `bash r146/build.sh /path/to/build` from mMedia. The builder extracts R88, R96, R120, R134, R138 and R142 into this isolated tree, specializes R139 read mode and checks the link for forbidden writer symbols and stack bounds. The build performs no device discovery. A second clean build produced an identical UF2.

For a supervised replay use the travel card. Compare `health` before and after each lease. After `open`, send `play 3 10 4`, then `play 1 32 8`. Expect a memory refusal and a new MIDI B attack on Dense. Send `quiet`, `unload`, `off`. For the panel use cable B note 98 down/up, note 37 down/up, then pads 16 and 17. Hold 98 and press 81 for Panic. After releasing both send 91 down/up. Check `apc` and `health`. End with `apc off`, `quiet`, `off` and verify silent capture.
