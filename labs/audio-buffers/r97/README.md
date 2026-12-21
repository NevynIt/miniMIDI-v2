# R97 · APC Live on one speaker

**Offline handoff for APC Emulator.** The WeAct RP2350B link example builds against
`7abeff13487f99edf4a90ba75ce760a6afa2f92e`. No board, microphone or speaker took part.
R95 reported an unexpected high on GP19 when commanded low. Check its latest
handback before driving either clock. This build is for linking only. It does
not establish a usable acoustic level, wiring, interrupt latency or timing margin.

## Bring the adapter into one player

Copy `speaker.hpp`, `live.hpp`, `weact.hpp` and `mono.pio` together under
`performance/r97/`. Generate the PIO header as shown in [apc.patch](apc.patch).
The patch is a **WeAct-only reference against stock APC Live**. Use its call sites
when merging the session and mixer changes. It replaces the former line output.
It preserves the USB stereo packet size of 192 bytes.

1. Core 0 calls `r97::holdLow()` early. The reference uses 120 MHz. Core 1 calls
   `r97::init()` once before the first block. **By default GP18 and GP19 stay
   untouched and GP20 stays SIO low even on Play.** DMA and PIO still run
   internally. Only after the bench owner clears both clocks for speaker use
   should the integration call `r97::init(r97::ClockPins::Verified)` instead.
   Reserve PIO2 SM0, 22 instructions and sticky IRQ flag 4,
   GP18 BCLK, GP19 WS, GP20 data, DMA8 and a shared DMA IRQ1 handler on core 1.
   Keep GP22 open, GP21 untouched and DMA7 available to USB.
2. On core 0 keep one `r97::Buttons` per trusted panel session. Clear it on
   detach. On panel cable 1 run `buttons.observe(speaker,status,note,velocity)`
   **before** checking queue space. Carry the returned ticket in the event.
   Other inputs use `speaker.stamp()`. Never give a key or guest a Play ticket.
   Shift (98) then Stop (81) clamps GP20 and advances the Panic epoch directly.
   A separate command can call `speaker.panic()` without queuing anything.
3. On core 1 call `r97::poll(speaker,panel)` at the top of **every** loop, before
   any timer or DMA wait. It consumes global Panic, stops transport, clears
   voices, effects and controls, and invalidates queued tickets. Keep session
   retirement separate. Continue servicing Panic while disarmed. Use
   `r97::dispatch` after session validation. A new Play (91) press calls
   `speaker.arm(ticket)` and starts 48 zeros. A held key, Record, page change
   or old Play cannot resume. A Play during an unfinished abort is refused.
   Release and press it again after DMA retires.
4. While armed use `speaker.ready()` to pace the producer. Keep rendering stereo
   after effects in 48-frame blocks at 48 kHz. Fold once, then
   `speaker.push48(mono)` copies into a free bank. Only DMA completion frees
   an active bank. Tag any other buffered audio with the pre-render epoch and
   discard stale frames. The example handles USB software queues. It cannot
   retract bytes already accepted by a USB endpoint.

```cpp
// Core 1, inside the ready branch. stereo is 96 interleaved PCM16 values.
int16_t mono[48];
auto levels = r97::fold48(stereo, mono, ceiling);
bool queued = r97::speaker.push48(mono);
```

`fold48` adds in signed 32 bits and divides by two toward zero. It reports
post-limit magnitude and the number of limited frames. A ceiling of 8 maps
(12, 8) to 8, (7, −8) to 0 and (−32768, −32768) to −8. A zero or out-of-range
ceiling mutes. For quiet trials `monitor48` also applies linear Q15 gain
before folding. The link example uses 8/32768 gain and an 8-count peak bound.
These are uncalibrated example parameters. R20 found breakup as level rose.
Set actual gain only from the bench owner's evidence.

## What happens at the pins

Each FIFO word contains signed PCM16 in its top half and 16 padding zeros.
The PIO copies it into both 32-bit I²S slots. The divider is 9 + 196/256,
giving 12.288 MHz, four ticks per bit and 3.072 MHz BCLK. WS changes one
bit before each MSB. There is one low WS preamble bit before the first frame.
An empty FIFO at the decision point inserts a complete zero pair, even if a
new word arrives during the last bit.

Panic overrides GP20 low first, independently of the queue, DMA IRQ or audio loop.
Core 1 disables the SM and DMA IRQ, clears the unchained DMA enable before
requesting abort (RP2350-E5), invalidates both banks and clears the FIFO.
It never spins on BUSY. Once idle it clears any late FIFO write and pending
completion, resets the shift registers, pins, divider and PC, and scrubs both
banks. An indefinitely stalled channel stays muted. A bit already shifted out
cannot be recalled. The model tests the order of operations, not wall time.

Read `speaker.stats()` on core 1. `signal` and `silence` count submitted banks
selected for transfer. `primes` counts zero starts and `starved` counts missing
producer blocks replaced by zeros. `fifoGaps` counts observations of a sticky
hardware flag, so multiple missing frames may count once. `rejected` counts
failed pushes and `discarded` includes an interrupted active bank. These are
software counters, not a physical sample count.

## Reproduce

From `labs/audio-buffers` run `bash r97/check.sh`. It stages the pinned git
archive under ignored `build/r97/`, runs ASan + UBSan on the real APC panel,
mixer and sequencer with a peripheral model, checks the replay, links the
WeAct firmware in both configurations and decodes the resulting PIO header.
It builds the verified-clock variant for the link check first, then leaves
the isolated configuration staged. It never deploys.
For just the portable tests run `bash r97/stage.sh && bash r97/native.sh`.
Use `bash r97/check.sh --record` only to regenerate the two replay fixtures.

The Labs toolchain used Arm GCC 12.2.1, Pico SDK
`bddd20f928ce76142793bef434d4f75f4af6e433`, bundled Lua, Emscripten and the
stock APC packer. Its `PROBE_CACHE` contains bare or local git objects for
TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539` and Pico-PIO-USB
`b186e36bea0f3bcc2ee94ca1fa81e7f71281443a`. Only pinned archives are used.

| Check | Offline observation |
| --- | --- |
| Fold | 15,728,640 stereo cases across five ceilings |
| Full queues and stalled transfer | 48/48 offsets, two banks and 128 events full. GP20 model low before service, 1,000 busy polls per offset. Late writes cleared. Fresh Play starts from zero. |
| Assembled PIO | 256 frames, including 111 empty FIFO decisions. All pairs matched. Each frame took 256 ticks. |
| Stock band and D4–F4–A4–C5 at 120 BPM | 768,000 frames, 16,000 blocks, zero native drops or missed refills under scheduled completion. At unity gain with a digital ceiling of 8,192, 379 frames limited. |
| WeAct full reference links | 467,124 bytes text with isolated pins and 467,220 with opt-in pin routing. Both have 223,340 bytes BSS. This excludes later integration work and runtime allocation. |

The web example uses the first two seconds including a 1 ms zero prime.
`results/bar.s16le.gz` holds generated mono samples. `results/replay.json`
contains four native runs with sample fingerprints. In the Panic case the
model stalls with two occupied banks at 640 ms, retires at 840 ms and gets
fresh Play at 1,240 ms. The same phrase restarts. These injected times do
not measure real DMA, speaker latency, USB service or an on-chip 1 ms budget.
