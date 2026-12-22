# R95 · Individual checks on wired R9

> **[R131 recheck](../r131/README.md) supersedes this handoff.** The hub now enumerates Bravo and the sound card. Local audio and SD remain blocked. Rediscover the probe and Charlie by UID after the cable changes.

**21 December 2026, 21:13–21:33 UTC.** Four boards answered. Seven shared lines passed at static levels. Alpha's OLED and strip worked. **Leave Alpha GP18–21 as inputs.** GP19 read high when commanded low. We stopped before the first note. No microphone data was acquired. The card and upstream USB hub did not respond.

[Machine-readable handoff](handoff.json) · [Bench and port map](../../environment/BENCH.md) · [R9 operating instructions](../../orchestration/rounds/R9-NIGHT.md) · [Delta recovery](../bringup/update/README.md)

**Integration decision.** Leave the local audio, SD and PIO USB drivers disabled from reset. Alpha boots in that state. The SD and host commands below describe diagnostics for a separately authorized recheck only. R131 requires Jill’s explicit wiring handback or agreement on a specific new diagnostic.

## What responded

| Path | Stimulus | Observation | Result |
|---|---|---|---|
| A GP20 → amp data | Two finite 48 kHz stereo DMA runs with zero data, 32 bits per slot, self-read at the pad | 57,600 zeros each in 600,002 and 600,003 µs. No mismatch. This measures the data pin only. | Pass |
| A GP18 BCLK and GP19 WS | Request all three outputs low at idle and exit | Combined low check failed. GP19 was high on boot and at exit. After releasing all four pins, GP18 stayed low and GP19 high with separate weak pulls. | Fail |
| Speaker | Timed three-note cue prepared offline | Clock conflict blocked the phrase. No acoustic level, polarity or sound quality claim. | Unknown |
| Mic 1, GP21 left | Intended L/R low | Both microphones need the failed clocks. No left-slot samples. | Unknown |
| Mic 2, GP21 right | Intended L/R high | No right-slot samples. | Unknown |
| A GP36 SDA, GP37 SCL | I²C0 at 100 kHz, show A95 for 3 s, blank | ACK 0x3c, visible change and clearing on two separate runs. | Pass |
| A GP14 strip | One GRB pixel at 2/255, index 1 green, then 9 blue, 3 s each | Colour and position changed twice across two runs, then returned dark. Indices start at zero. | Pass |
| A SPI1 microSD | GP10 CLK, GP11 MOSI, GP12 MISO, GP13 CS | CMD0 returned only ff at 300 and 125 kHz. Independent slow GPIO reset with the fixed CRC byte 95 also returned ff. CLK, MOSI and CS read back as commanded for all 280 clocks. | Fail |
| Card identity and sector 0 | Read CID, CSD, then the same sector twice | No idle reply, so initialization stopped before any of these reads. No filesystem mount or writes. | Unknown |
| A PIO USB → black hub | GP16 D+, GP17 D−, 120 MHz system, PIO1, DMA7, two 8 s windows | Zero devices, configurations or mounts in both runs. Both pads read low. Pico-PIO-USB inverts both inputs, explaining the software state mask 8. | Fail |
| Bravo USB | Look for interfaces downstream | P1 UART and SWD confirm a live Bravo. No USB descriptor. | Unknown |
| USB sound card | Check control and streaming interfaces by descriptor only | No descriptors or streams. | Unknown |
| APC | Look for USB MIDI | Upstream failure prevents deciding presence. | Unknown |
| GP22 and D USB/SWD | Leave open per bench map | Unfitted by plan, no probing or continuity claim. | Absent |

**Electrical limits.** Jill confirmed the two microphones and amplifier on the local clocks, checked the SD leads and reported the direct hub supply. Those reports establish intent. No voltage, isolation, headroom or end-to-end pin measurement was available. GP19's source remains unknown. With output enables zero, two independent 2,000-sample input checks each read GP19–16 as 1000 throughout, including after resetting the input buffers. Weak pulls alone cannot diagnose a short.

**Next physical checks, powered down.** Trace yellow GP19 → L04 → WS/LRC and orange GP18 → L02 → SCK/BCLK in the saved harness. Check for a rail connection, misaligned header or unintended driver. Verify both clocks before enabling even a zero-valued I²S stream. Check the seated card's power, CS and CLK/MISO labels. Check the hub's upstream data plug and VBUS separately. Keep alternate pin guesses undriven. Recheck the assignment and quiet flags before any new acoustic trial.

## Visible evidence

With the R95g image, an exclusive assignment and Pillow, run `python3 -B r95/visual_check.py OLED` or `python3 -B r95/visual_check.py PIXEL` from the lab folder. The read-only camera publishes 640 × 480 frames. Compare positive channel differences above 45 against the pre-command frame. The final A95 acknowledgement arrived at 21:32:55.794 UTC. Two frames had 1,771 and 1,764 changed pixels around (146,88), then at most two after blanking. This establishes light and clearing. We did not independently read the glyphs.

The final strip test started at 21:33:02.940 UTC. Two steady green observations centred near (457,162) with mean RGB changes (22,63,49) and (21,63,48). Two blue observations centred near (312,56) with (3,16,63) and (4,16,63). Both pairs used distinct frames under 60 ms old. After the off acknowledgement at 21:33:08.907, four stable frames had at most one changed pixel. Exposure and glare limit brightness comparisons. Only aggregate observations were retained.

## Installed and recoverable

Probe Hub 4 at 3-1, UID `50444668805F701C`, protocol 2, build `1.1-four-3329c2b7dee9`, unchanged. Initial quiet Bench Link images answered over all four ports, with Delta on `link_a`. The table shows what remained installed. The JSON includes SHA-256 values for the exact UF2 files and Delta's padded payload.

| Target and UID | Port | Build | Test and recovery | Result |
|---|---|---|---|---|
| Alpha `A1257247063E2178` | P2 | R95g | Live SWD matched UID and advancing uptime. Native 5-1 CDC `bootsel`, ROM UID, UF2 verification, reboot, 5/5 USB pings. | Pass |
| Bravo `50447350B0AA9A1C` | P1 | R95net | Live SWD UID and advancing uptime, 1 MHz SWD install and 36,864-byte readback. Use P1 for recovery. | Pass |
| Charlie `50447350C057631C` | P4 | R95net | Same SWD checks and readback. Native 7-1 CDC `bootsel`, ROM UID, UF2 verification, reboot, 5/5 USB pings. | Pass |
| Delta `5044466888A8CC1C` | P3 | R95net app | External power only. Verified 40,960-byte UART install then app → loader → app. Preserve the resident updater and confirmation hook. | Pass |

Each target passed 20/20 tagged pings over 115200 8N1 at entry and again at handback. No new errors during either ping batch. P3's cumulative error counter rose from 6 to 12 over the whole round, including loader transitions. Cause unisolated. No overflows.

**Shared lines.** Two runs, all four receivers agreed. Under mask `37c` hex the initial and released state was `00c` for every line. A sank GP2 and GP3 separately with pull-ups on all four boards. A drove GP4/8/9 individually, C drove GP5, B drove GP6. D always listened. Exact masks appear in the JSON. This checks level changes and return to idle. Protocol timing, stress, GP26 and GP28 remain unverified.

## Reproduce the diagnostics

From `labs/probe-hub`, use the pinned Pico SDK `bddd20f928ce76142793bef434d4f75f4af6e433`. The build uses the same dependency cache as [the earlier host experiments](../tools/build-experiment.sh). In an empty cache clone the two pinned tags first.

~~~sh
git clone --depth 1 --branch 0.21.0 https://github.com/hathach/tinyusb.git build/tinyusb-next
git clone --depth 1 --branch 0.7.3 https://github.com/sekigon-gonnoc/Pico-PIO-USB.git build/Pico-PIO-USB
bash r95/build.sh
python3 -B r95/validate.py
~~~

The build runs the native cue bounds test and the offline Delta layout check. The installed Alpha image has no sound or microphone handler. The first transient zero test used [the duplex PIO](../experiments/r01/duplex.pio) with a 55 ms host heartbeat deadline, finite DMA, UART abort and a watchdog. The nonzero cue in [cue.hpp](cue.hpp) is offline only. The three faded notes at 660, 880 and 1100 Hz lasted 150 ms each and peaked at 5,293 in signed 24-bit units in the native test. It was never played.

- Alpha uses `build/r95/alpha/r95.uf2`. P2 UART `id` should include `build=R95g audio_oe=0`. Use `INPUT` for raw levels with no outputs. During an assigned test, issue one of `OLED`, `PIXEL`, `SD`, `HOST` at a time. `!` ends the visual sequence or restarts out of host mode. Host mode also restarts after eight seconds. USB CDC remains the recovery console.
- B and C use `build/r95/observer/observe.uf2`. For Delta use only `./bringup/delta install build/r95/observer/delta.uf2`, then `./bringup/delta status`. Keep the first 64 KiB, application base 0x10010000, UART update hook and watchdog. Never put the B/C image on Delta.
- With exclusive ownership and these four builds, `python3 -B r95/links.py` should print seven PASS lines. Each drive times out after 160 ms in the service loop. The script releases the line before starting another. Use the [bench check](../../environment/BENCH.md) for all service ports and `python3 -B bringup/check.py --idle 50444668805F701C` at release.

**Handback at 21:33:19 UTC.** GP18–21 inputs, no audio task, no capture, display and strip dark, USB host inactive, no card activity. All clients closed. Slot, active, queued, pending, probe OE and pulls zero. Four bridges disabled. The public page shows a saved, anonymous report.
