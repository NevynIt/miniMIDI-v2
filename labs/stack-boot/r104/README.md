# R104 · Halo104 on wired R9

**Use the installed Delta worker.** Alpha can be replaced independently. Bring
[halo.hpp](halo.hpp) and [bus.hpp](bus.hpp) together into a C++17 target
linked with pico_stdlib and hardware_i2c. See [rehearsal.hpp](rehearsal.hpp)
for the working foreground example included by [endpoints.cpp](endpoints.cpp).
The latter also contains the Delta IRQ and a synchronous diagnostic driver.
Keep that driver out of the player. No host service composes or clocks the answer.

## Integration

- Reserve I2C1, GP2 SDA / GP3 SCL, pull-ups, 100 kHz, sole controller
  Alpha, 7-bit Delta address 0x34. Call Bus::begin once. No DMA, TDM or
  audio connection. Each transaction writes 48 bytes with STOP, waits at
  least 1 ms, then reads 48 with STOP. See Packet in halo.hpp for the exact
  little-endian v1 layout, zero reserved bytes, CRC16/CCITT-FALSE over
  bytes 0–45, low byte first. Delta boot is a nonzero random 32-bit nonce,
  with a small collision risk. It is neither monotonic nor an identity check.
- One foreground owner and one outstanding transaction. Start with
  `bus.start(client.hello(epoch))`. While busy call `bus.poll()` once per
  foreground turn, outside audio. On Done call `client.bind(bus.rx)` for Hello.
  FIFO work per poll is at most 16 reads and 16 writes. Schedule frequent
  service (tested with tight foreground and a diagnostic 80 µs pause).
  Timeout is checked at the next poll after 25 ms per exchange. A fault
  resets the peripheral via SDK calls. This is no hard real-time guarantee.
- Halfway through a bar, snapshot 1–4 held Note values with velocity 1–127,
  step and length zero. If `client.request(epoch, scene, nextBar, boundaryFrame,
  held, count)` succeeds, start `bus.start(client.query)`. Use a monotonically
  increasing absolute bar within the epoch and wrap-safe 32-bit 48 kHz frames.
  On Done call `client.receive(bus.rx, nowFrame)`, then
  `client.take(copy, nowFrame)` once. At 48 frames or less remaining both
  reject. Play step and length in sixteenths (6,000 frames per step at 120 BPM).
- Enqueue only successful copies. On the audio owner recheck the complete
  tag against the live target, deduplicate per absolute bar, and mix at the
  boundary. Never wait, replace the local phrase or replay a missed layer.
  On Stop, Panic or scene change advance epoch, cancel, discard queued copies
  and release sounding Halo voices. Drain old bus work without consuming it.
  The example counts silent events on one core. The player supplies queue,
  voice release, tempo and rendering. A reboot after a valid answer is invisible
  until another exchange. Invalidate queued copies on any known generation change.
- On Nack/Timeout cancel this bar. A Restarted reply with matching request
  context clears the binding. Use a fresh Hello for a future bar. Keep
  transport advancing if Delta vanishes.

## Measured on Alpha RP2350B and Delta RP2040

[Recorded session](results/take.json) · [offline checks](verify.py)

Held D4 F4 A4 (72, 68, 70 velocity) yielded D5 A5 on steps 3, 11 for
four steps each. Adding C5 at 110 yielded D5 C6 A5 D5 on steps 1, 6, 9,
14 for two steps each. Delta sorts pitches, folds the upper voice into
60–88 and uses peak velocity 88 as the density threshold. No gap analysis.

Alpha's 16 s silent take counted four local quarter-note attacks per bar,
each two sixteenths long. It used the hardware timer scaled to frames.
The host started it and requested maintenance at +2.5 s, then reboot at
+5.4 s via P3. Loader and app identity checked against the same UID.

| Bar | Result | Halo attacks | Exchange µs | Max poll µs |
|---|---|---:|---:|---:|
| 1 | local intro | 0 | — | — |
| 2 | original worker | 2 | 13783 | 10 |
| 3 | loader timeout | 0 | 25027 | 24 |
| 4 | loader timeout | 0 | 25006 | 4 |
| 5 | generation mismatch | 0 | 13760 | 3 |
| 6 | Hello + Ask | 2 | 27527 | 3 |
| 7 | fresh worker | 4 | 13775 | 3 |
| 8 | fresh worker | 2 | 13784 | 3 |

Three dry bars (6 s, ten optional notes omitted). All 32 local and 10
Halo attacks had corresponding release counts. Worst observed step lag
one frame. No physical audio, APC input, SD, PIO USB or render load tested.
Only the separate chord probes log pitches. Take rows log counts and tags.
The page reconstructs the matching chord probes over a pitched local pulse.

Fault probes used real exchanges. Alpha fed a received packet twice,
discarded one, flipped a reply bit, used a 6 ms cutoff and cancelled after
receipt for scene, Stop and Panic. Only one duplicate copy played. A bad
request CRC reached Delta and yielded an invalid response. A deliberate
26 ms pause in the gap led to timeout at 32,437 µs (29 µs peak poll).
The stale diagnostic client independently failed and rebound after restart.
Native test.cpp covers 1,000 bars, 384,000 bit flips and frame wrap.

## Reproduce and handback

Run `PICO_SDK_PATH=/opt/pico-sdk bash build.sh` and `python3 -B verify.py`
offline here. setup.py reads the console at 7abeff13487f and emits build
sources. Use the same revision of labs/probe-hub/bringup for headers and
application layout. session.py documents the claim-guarded physical trial,
including the P3 bridge from Probe Hub 70a041285976. It requires the live
assignment and installed builds. Do not rerun after release.

- P3 resident checker MM-RP2040-V1 at 0x10010000, 40,960 padded bytes,
  SHA256 9391304ba5550c7a76208738041bf0ab1ba860757d96f051b83c7a5f73890044.
  Probe Hub bringup/delta check and install build/pico/halo.uf2 over P3
  only, verified in 3.89 s. UF2 SHA256
  406acff2634e1e782680fe23820067ac121df9c91e01ad33e6d5847bf843c318.
  Resident preserved. App → loader ID → reboot → app, boot nonce
  66bff74e → a98880de. No Delta USB or SWD.
- P2 Alpha via UID-checked native serial BOOTSEL and targeted picotool
  load, verify and reboot. Final build/r9_weact/halo.uf2 SHA256
  21bb9ef5d6ce1d908465eff78f52316dcb5e93c87bc4c9db37f9ad66a475609c.
- Both left Halo104 silent, GP4–21 OE zero, no pending run. P1/P4
  untouched. P2 and P3 each 20/20 final matches without new errors.
  Cumulative P3 errors 12 → 18 over session, cause unisolated. Other
  errors and all overflows zero. Unchanged probe SELFTEST pass, slot 0,
  epoch 109, bridges disabled, no pending work, enables and pulls clear.
