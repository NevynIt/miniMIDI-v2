# R103 · Replacement card on wired R9

**On hold, released to Jill at 23:35 UTC on 21 December 2026.** Alpha received no valid CMD0 idle response. No sectors, user files, card writes, mount or stage. The card, reader, wiring and supply cannot be distinguished from the observations at Alpha. The earlier R13 timings are unrelated.

| Fixed-map observation in order | Result |
|---|---|
| R95g in SRAM, SPI1 at 125 kHz, ten reset attempts | Last CMD0 returned ff. Expected 01. |
| R95g slow GPIO check after SPI | GP10 did not read back the initial low. The check released it before generating clocks. |
| Separate R131 SRAM trace at 300 kHz in the same scheduled check | CS and idle clock check passed. 96 initial, 176 selected and 8 trailing clocks, no MOSI mismatch. MISO sampled low 4 times in 8,360 selected samples. Reply ff. |
| Input-only SRAM check twice | GP13 through GP10 stayed high across 4,000 observations. CS had a weak pull-up. GP10–12 included weak pull-downs and input buffer cycles. Both physical output-enable masks were zero. No alternate pin assignment. |

Fixed map GP10 clock, GP11 MOSI, GP12 MISO input, GP13 select. R95g and R131 came from Probe Hub fc39c392808d, verified SRAM images. The second trace was already queued with the slow check. After seeing the mismatch only the input observation ran. Keep the SD path disabled. No physical recheck without a fresh handback and clearance.

## Release evidence

Live paths and full UIDs matched R131. Probe 7-1, Charlie 3-1, Alpha 5-1. P1 and P4 R95net returned 20/20 pings each. P3 status reported Halo104 in the app slot. No updater invocation or probe changes. P2 and ROM matched Alpha. Directed flash comparison against R105 at 64061fdd9210 (SHA-256 d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7) passed before the last SRAM run. Only SRAM was loaded. The final reboot returned to R105. Native CDC PANIC acknowledged, playing, gates, voices, USB streams, host, speaker, audio OE and SD all zero. GP18–21 remained inputs. No sound or capture. P2 bridge exit verified idle, all four bridges off, SWD deselected, OE and pulls clear. Clients closed. No access after Jill's stop.

## Offline build and remaining evidence

From labs/object-store/r103 with Pico SDK 2.1.1 and the board definition from fc39c392808d, build the input-only diagnostic locally. This command never contacts the panel.

```sh
out=$(mktemp -d)
cmake -G Ninja -B "$out" -DCMAKE_BUILD_TYPE=Release
cmake --build "$out" --target pads
```

The measured image was SRAM only, SHA-256 b524769f8c94fc72811b8455cf16792b5b6cf2ba5f779ba14fd4e3b1c5e55670. Its P2 `inputs` reply was `INPUT gp13..10=ffffffff changes=0 n=2000 sd_oe=0 audio_oe=0` both times. It accepts `id`, `reboot` and `bootsel` and auto-returns after 90 seconds from startup.

Pending under a new assignment only: identity, capacity, volume health, free space and sample reads. No directory exists from this round. R98 afd6c8664313 BANK.BIN and LICENSE.TXT remain unstaged. Unique-directory creation, manifest-last verification, read-only remount, bounded preload, fault fixtures, real timings and the card-only Halo comparison are outstanding. Reference from R98 at key 72 velocity 127 is 5,568 PCM16LE frames at 24 kHz with CRC32 02e54042 or 11,136 at 48 kHz with CRC32 4ba09cca. Do not count the installed Delta Halo104 app as evidence of this sample.
