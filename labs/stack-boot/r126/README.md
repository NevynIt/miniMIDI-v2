# R126 · Answer the missing accent

**Offline only.** Use the optional GP2/3 envelope path for an R123 trial
when authorized. Keep the wired [R104 note worker](../r104/README.md)
as the default. Neither firmware nor the panel was changed here.

## What moved

At 120 BPM one 96,000-frame stereo bar has eight 12,000-frame intervals.
For each, sum L² + R² in 64 bits and shift right 29, giving 0–48,000.
Rank ascending with earlier positions first on ties. Send D5 at velocity
48 to the minimum and A5 at 38 to the runner-up. Each lasts one sixteenth.
Sort the answer by onset. Flat or incomplete bars produce no layer.

The dry fixture adds eight fixed percussion accents to the first Reed
gesture in R125 (sequencer d51f31f6a659, played-grid.json, F4 at frame
32,448). The local triangle synth uses the same event list and times on
every pass. Only the mix gain of one percussion hit changes. The numbers
below are **one-based half-beats**. Wire steps are zero-based sixteenths.

| Mix | Eight energies | D5 | A5 |
|---|---|---:|---:|
| Original | 306 91 261 194 388 136 328 171 | 2 | 6 |
| Fifth hit suppressed | 306 91 261 194 0 136 328 171 | 5 | 2 |

[All nine mixes](results/dry.txt) matched exactly across the simulated
paths, including both note packets. All eight mutes became first choice.
Muting an already quietest accent leaves the choice unchanged. These are
relative minima. A quiet note can still overlap another instrument.

## Blind test

In [blind.py](blind.py) Bravo privately shuffles four sets of eight
omissions. For each trial a producer plays seven equal 100 ms attacks.
Charlie sends one half-level reflection per attack delayed 6,000 frames
(125 ms), without dry leakage or feedback. The listener is a separate
native executable built without the score or generator. Its sole input
is 384,000 bytes of signed stereo PCM16 from Charlie. It receives no
choice, hit list, envelope or trial index. The test checks seven wet
windows and silent margins. It freezes all answers before comparing
after Stop. [Saved reveal](results/blind.json) gives **32/32** correct
first choices over eight distinct patterns. Repetitions check order
independence. The second choice is a tie. Delay and attack fit inside
one half-beat. Longer tails, acoustic noise and room identification are
outside this test. Bravo, Charlie and the lane are simulated.

## R123 interface

| Path | Input | Cost and evidence |
|---|---|---|
| Passive Delta model | R120 A Main GP4 dry or C Main GP5 wet, slots 2/3 | One receive lane at 1,536 bytes/ms plus validation. No writer on Delta. Native and WASM model only. |
| Optional Gap126 | Alpha computes eight values from dry or isolated wet PCM | 16 bytes inside one 48-byte I²C request, 48-byte reply per bar. No TDM pins, PIO or DMA on Delta. Cross-built, offline P3 check only. |
| Original Halo104 | Held notes and velocities | R104 wired GP2/3 evidence. Independent of audio or changes to it. |

The passive simulation uses Audio Buffers a651c54991da R120 Wire and
Input with expected role, boot, epoch, revision, counter and Main pair.
C starts at block 3 for source block 0. Delta computes and ranks the
bins locally in that model. Both simulations pass the computed bins
through the same in-memory dispatcher. No physical TDM receiver or
I²C bus was exercised. The P3 image implements only envelope and note
requests. There is no dependency on PSRAM or browser services.

1. Vendor [gaps.hpp](gaps.hpp), R104 halo.hpp and bus.hpp. Use C++17,
   pico_stdlib and hardware_i2c. See [alpha.cpp](alpha.cpp) for the M33
   example, [listen.hpp](listen.hpp) for the host exchange and R104 for
   Bus::start/poll. Keep one Sender across worker resets.
2. On the downbeat initialize Meter with live transport epoch and absolute
   first block number. Push 48 signed interleaved stereo frames per block
   before adding Halo. Never substitute silence for a lost lane. At 2,000
   consecutive blocks publish a copy and reset the meter on the audio owner.
   An absent clock requires an independent foreground watchdog. On clock
   loss, Stop, Panic or scene change advance epoch, invalidate the meter,
   cancel the link and drop queued layers. Resume on a fresh downbeat.
3. In foreground use Sender.link.hello(epoch) and bind the Ready result.
   Use GP2/3 I2C1 at 100 kHz to 0x34. Select Gap126 explicitly by known
   build. Hello is shared and does not advertise capabilities. Prepare
   only with an idle bus. For source bar N, request N+2 at the beginning
   of N+1, e.g. observe bar 1, send at frame 96,000, target bar 3 at
   frame 192,000. A complete last bin cannot meet the immediately following
   downbeat. The browser previews a repeat without this waiting bar.
4. Send the **wire output of prepare**, never link.query. Listen kind
   0xa6, count 8, little-endian uint16 energies in bytes 20–35. All tags,
   CRC and Answer use R104. Poll only outside rendering. Apply R104's
   25 ms per-exchange limit checked at next poll and 48-frame cutoff.
   These are policy values. R126 hardware timing remains unmeasured.
5. On Done use receive then take once. Recheck full boot/epoch/scene/bar/id
   on the audio owner. On fault cancel and stay dry. Restarted forces
   fresh Hello for a future bar. Reject reused source or target in the
   same epoch, even across a rebind. A repetition of the random boot
   nonce itself cannot be detected from that field alone. Never replay.
   Gap126 passes ordinary R104 requests to the original composer. A
   Halo104 worker rejects Listen. Switch back to note requests on a
   fresh target with a valid binding.

The example state is 224 bytes on M33 excluding the existing bus, queue
and stack. Its unlinked -Os object has 802 text bytes. Gap126 linked
RP2040 text 39,956, BSS 4,268 bytes. [P3 checker](results/worker.txt)
accepted MM-RP2040-V1 at 0x10010000, 40,960 padded bytes. Reuses the
R104 resident application layout, console, confirmation and watchdog.
No resident loader in the artifact. Only the authorized panel operator
may install through the resident P3 path.

## Reproduce from labs/stack-boot/r126

- Run `bash check.sh` for native and sanitizer tests, a new randomized
  blind order in build/blind.json, WASM parity and M33 object. Includes
  lost clock, missing/repeated blocks, stale lane and reply, 384 request
  and 384 response bit flips, late cutoff, duplicate Ready and Answer,
  generation replay, reboot, fresh binding, cancellation and note compatibility.
- Run `PICO_SDK_PATH=/opt/pico-sdk bash worker.sh` for build/pico/gaps.uf2
  and the offline P3 checker. R104 source pin 2108a8d2c362, base 7abeff1.
  For the separate proven image run `bash ../r104/build.sh`. Original
  padded SHA256 9391304ba5550c7a76208738041bf0ab1ba860757d96f051b83c7a5f73890044
  rechecked offline. No install step in either script.
- Serve with `python3 -B ../r28/serve.py` on the lab host. Open
  /minimidi/stack-boot/r126.html. The browser runs the compiled listener.
  Enable sound only for an intentional local preview. The blind web
  exercise is illustrative. The independent process test supplies the
  evidence. Browser checks use muted Chromium in ../r28/test_sound.py.
