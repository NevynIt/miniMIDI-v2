# R71 · One YD observes two transmitters

The [physical R72 follow-up](../r72/README.md) updates the common runner, firmware and physical decoder. The original R71 build sizes and digest below refer to revision `8e877a8`. The synthetic fixtures still use the original timing checks.

[Live offline replay](https://ai.dweomyr.it/minimidi/audio-buffers/#r71) · [Test records](results/offline.json) · [Decoder](decode.py) · [Capture program](scope.pio) · [Firmware](bench.cpp)

**Offline only.** R41 retained the YD bench. No devices were opened or flashed. All new traces in the page are synthetic. R38 and R67 evidence comes from previously saved sender records on separate clocks. The common-clock physical test, sample rate measurement and electrical conclusions remain open for R72.

## Reproduce

From `labs/audio-buffers` with the Pico SDK, C++20 and Python 3 installed, run the following commands. The first pulls the pinned R37/R38 inputs from local Git objects through [R67](../r67/README.md), rebuilds the two targets, runs both earlier checks and creates synthetic capture folders under `build/r71/examples`. The second prints the physical plan without opening a device.

```sh
bash r71/check.sh
python3 -B r71/run.py
python3 -B r71/decode.py build/r71/examples/71CA02missed
python3 -B r71/decode.py build/r71/examples/71CA02exact
python3 -B r71/decode.py build/r71/examples/71AB02g32
```

| Evidence | Result |
|---|---|
| Separate-clock replay | 9 R38 trials and 93 R67 trials. R38 missed sync reproduced 304 co-enabled bit positions with 181 opposing values. Late refill gave 2,435 co-enabled positions. The guarded handoff and R67 exact-frame test gave zero. |
| Original frame 32768 bit 133 | A sent 0, B sent 1 in the missed-sync case. All three receivers agreed. R67 exact sync left only A enabled. |
| Native queues and synthetic pins | 108 combinations from three observers, two writer orders and 18 profiles. A slipped writer gave 32 co-enabled bits in the short two-writer projection. Exact checking suppressed them. |
| Known pin edges | A four-tick gap decoded as +33.333 ns and a six-tick overlap as −50 ns. One tick, coincident edges, a retained level or a missing final sentinel were inconclusive. The injected pin overlap kept the simulated enables disjoint. |
| Missing evidence | All 15 damaged synthetic inputs and seven original R67 direction traces missing a clock edge were rejected. |
| Runner simulation | Twelve captures in C, B, A order and a rejected report, with all simulated ports released. No physical runner call. |

[check.py](check.py) compares independent clocks by bit index only. Original R67 pad repeats had no clock mirrors and the intentional pause violates the normal period check. Their dedicated tests run in `r67/check.sh`. [synthetic.py](synthetic.py) reads the actual C++ queues and emulates the one-frame skip, comparison and finite shifts. Its clock, OE bins and pin settling are generated examples. This is not a timing simulation of the silicon.

## Rotation and capture

| Observer | X then Y by default | Data inputs | Clock outputs on observer |
|---|---|---|---|
| C | A then B | GP4, GP5 | None |
| B | A then C | GP4, GP6 | None |
| A | B then C | GP5, GP6 | GP8 BCLK, GP9 FS |

[Wiring rows 033–050](../../probe-hub/docs/bench-wires.csv) keep GP4, GP5 and GP6 separate. Each YD can select only its own data pin for output. The observer skips transmitter setup entirely, including the number source when A watches. X supplies the number on its own wire. A alone supplies clocks in all rotations. Reversing the writers changes the number source too. No extra jumpers are needed for the planned digital captures.

- **Observer.** PIO0 SM0 waits for a new frame sync, then executes one `IN PINS, 6` per tick. The low bits are GP4 through GP9, including ignored GP7. A left shift with a 30-bit threshold puts the oldest sample at bit 24 and the fifth at bit 0 of each little-endian word. Bits 31–30 are zero. DMA 0 collects 6,400 words into 25,600 bytes. DMA 1 clears only SM0 enable. An eight-word FIFO gives a nominal 40 clocks of slack. Check RXSTALL even after a full transfer.
- **Budget.** Requested 120 MS/s, 96 MB/s of SRAM writes. The 32,000 samples span 266.67 µs at that rate. Twelve 48 kHz frames take 250 µs, leaving about 2,000 ticks after the last bit. The estimated sample rate uses the span of complete FS intervals against nominal 48 kHz. A’s observer shares its oscillator with its clocks. It cannot independently calibrate them.
- **Senders.** PIO1 runs R67’s five-tick pulse or exact matcher and direction mirrors. DMA records each local DBG_PADOE byte independently. GP2/GP3 are internal markers only. PIO0 SM3 and DMA 8 park the local transmitter on clock loss. A uses PIO0 SM2 for clocks in every role. Both senders retain the 2.5 s watchdog, 3.5 s arm timeout and 240 s maximum image lifetime, as does the observer.
- **One firmware.** The same SRAM image selects its role by straps and UID. RP2040 text/data/BSS are 25,916 / 160 / 27,484 bytes. RP2350 Arm link only is 23,172 / 128 / 27,020 bytes. Both use the same 120 MHz setting and internal RAM. RP2040 `build/r71/pico/release.bin` SHA-256 is `5078072b6f9c1ebe6a47095c60e7b243a8a1845e3bcf8bdca42df54f7992c514`. No flash, SD, PSRAM, USB, audio or unprobed board is required by the sampler.

## R72 handoff

Only after Jill separately starts R72 and grants the bench, recheck the ledger, STOP, current handback and identities. The [runner](run.py) requires a matching live R72 claim and the reviewed R29 probe guard. It verifies silent workbench firmware before and after each load. If R41 changed the handback, review that new baseline first. The default 12 shots arm C then B then A so that A always starts last.

```sh
python3 -Bu r71/run.py --r72 "$R72_CLAIM"
python3 -Bu r71/run.py --r72 "$R72_CLAIM" --reverse g0 g8 g16 g32 invert toggle
python3 -Bu r71/run.py --r72 "$R72_CLAIM" --observer A interval lost novote invalid missing repeat starve high low
```

The shot name joins `71`, observer, X, two session digits and profile. Each folder holds a manifest and files A, B and C. Only the observer file contains packed simultaneous pin levels. Sender files contain local enables. The runner requests idle before SWD reads, then resets and verifies the original flash images. Decode any saved folder with `python3 -B r71/decode.py FOLDER`.

- Start with `missed`, `exact`, `aligned` and `g32`. The first three project the R37/R67 X/Y words at 2 and 4 around the same 32768 handover. They omit the third payload. `interval` numbers every fourth frame. The first two profiles skip Y’s first FS. The other fault profiles inject decisions at the queue boundary, including missing votes and final commit. There is no live vote exchange in this fixture. Real load variation, halt, reset and recovery remain R72 work.
- For timing, `g0`, `g8`, `g16` and `g32` send high runs against weak pulldowns with the indicated blank bits before each transition. `invert` reverses the bias and `toggle` varies the interior bits. Both use 32-bit guards. These timing patterns consume two guards per frame, leaving 256, 240, 224 or 192 active test bits. Each burst has 12 X→Y boundaries at bit 128 and 11 Y→X boundaries across frame wrap.
- Decode status `inconclusive` exits 2. Check counts, digest, DMA pointers, sticky errors, clock cadence, FS alignment and both local traces. A valid deliberate clock stop reports separately. No detected loss is weaker than proving every sample arrived. A concealed one-tick timing change can fit inside sampling uncertainty. Preserve the captures and review anomalies even if the script completes.
- Signed separation equals the new pin crossing minus the old pin crossing. The displayed interval allows one tick per endpoint. If either crossing is ambiguous, keep the direction minimum unset. Positive pin-level separation alone cannot prove high impedance. The enable traces are local, and input thresholds, line charge, clock skew and pad switching are uncalibrated. **R39 stays deferred.** Independent exclusion and a positive worst-case separation on the intended circuit remain prerequisites.

Refresh the existing service with `python3 -B host/site.py` and check desktop, mobile, downloads and the single-file build with `/opt/browser-venv/bin/python -Bu r71/browser.py`.
