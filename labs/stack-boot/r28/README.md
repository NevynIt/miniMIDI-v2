# R28 · Show why a patch fits

**Preview the short stereo reverb on C.** Send A’s existing dry pair on D0 channels 1–2. Return wet stereo on C’s D2 channels 13–14. Leave dry playing on A. B can host the same effect on D1 if the player wants to keep C free. Nothing switches automatically.

Three hypothetical RP2350 boards run different recorded FM workloads. The table shows each candidate with one new short reverb. The deadline is 666.67 µs. A negative margin rejects a placement.

| Candidate | Recorded peak | Estimated peak | Time left | Internal SRAM left | Slots over budget |
|---|---:|---:|---:|---:|---:|
| A · 30 chain voices and storage | 654 µs | 752 µs | −85.33 µs | −40 KiB | 514 / 3,300 |
| B · 24 chain voices | 525 µs | 623 µs | 43.67 µs | 40 KiB | 0 |
| C · 30 compiled voices | 509 µs | 607 µs | 59.67 µs | 40 KiB | 0 |

**The whole patch still depends on A.** Without the reverb A has just 2.67 µs left after the routing allowance. Extra interrupt or storage contention could invalidate either remote option. At 48 kHz, budgeting R02’s +2 scheduling for each hop adds six slots (4 ms) for the round trip. The player can keep this as pre-delay or choose to align dry separately. The preview leaves the dry timing unchanged.

## Try a placement offline

Run from `labs/stack-boot/r28` with Python 3 and the two local Git objects. No fetch, server, peripheral or playback. The planner reports all candidates even when the requested placement fails.

```sh
python3 -B fit.py
python3 -B fit.py --target B --effect 125
python3 -B fit.py --target C --long
python3 -B fit.py --target C --long --fitted --mbps 20
python3 -B fit.py --swap
python3 -B check.py | diff -u matrix.csv -
```

[Scenario results](matrix.csv) · [Planner](fit.py) · [Trace reader](evidence.py) · [Regression tests](check.py)

## Recorded inputs

* **R16** at `5d5c7c4d0dad1c917197f83af5aed3f27313730b`, `labs/dsp-vm/r16/HANDOFF.md` and `results/`. One isolated RP2350B M33 at 150 MHz, Fixed16, simulated transport and two real DMA load streams. A, B and C reuse separate takes from 20 December at 09:53:35.518983, 09:55:14.097478 and 09:53:40.567249 UTC. The reader walks bench.csv in order through timing.bin.gz, checks counts, total work, peaks and PCM hash labels, then uses paired lag plus work per slot. The two 30-voice recordings share hash f48792b7. Adding constant costs to each observation estimates deadline crossings without modelling queue growth. R16 never timed a reverb.
* **R13** at `f1aa73505295a815436646d984c4819c3e097135`, `labs/object-store/r13/{trace.csv,buffers.csv,replay.py}`. A separate RP2040 at 125 MHz measured 2 KiB reads. The reader reproduces R13’s prefilled round-robin policy for eight stereo PCM16 streams at 1×, 8 KiB each. Both 1,024-request traces sustain 1.536 MB/s in replay. Mean supply was 1.848 MB/s SF2 and 1.818 MB/s WAV. Worst reads were 1,601 and 6,902 µs. Minimum fill matched 4,368 and 3,284 bytes. The two source traces are alternatives. A dedicated second core is assumed to service this traffic with the recorded pacing. No sampler processing, library load or concurrent SD timing was measured here.

## Assumptions behind the estimate

* Each board keeps the full R16 comparison image. From footprint.csv and bench.csv, 351,832 static bytes including code, capture and rings plus 25,000 heap and 8,192 stack consume 385,024 of 532,480 internal bytes. No credit for unused voice positions. A adds 64 KiB stream buffers and 16 KiB for worker stack and metadata. The 119,012-byte RAM payload is included. Reserve two flash sectors (8,192 bytes) for 6,320 XIP bytes as in R16. The model assumes a RAM load and no additional flash or SD storage for the effect.
* Per board allow 10 µs for routing and interrupts. The proposed reverb has eight 16-bit delay lines and 8 KiB internal code, coefficients, scratch and staging. The short delay pool holds 49,152 samples total. Estimate 40 cycles per line per frame plus 2,960 cycles for stereo mix and control, giving 13,200 cycles or 88 µs. These are adjustable design allowances. Keeping the old short instance for a crossfade doubles processing and adds 6 µs for blending while reusing one return pair. This independent replacement model exceeds CPU and SRAM on every board.
* Reserve two R16 stress DMA channels (4.6875 MB/s SRAM and 1.171875 MB/s flash), three for one TDM transmit and two receives (1,024 bytes each per slot), two on A for SD and one for external transfers when needed. One writer per lane, 16 PCM16 positions, channel 0 control, 1–12 reserved for existing audio, 13–14 available and 15 spare. A local insert needs no return. Each delay bank reads and writes 1,024 bytes total per slot. The test patch allows eight DMA channels and 16 decimal MB/s of tracked payload per board. These are allocation limits, not silicon maxima. CPU accesses, bus arbitration, transaction overhead and bursts remain unpriced. Tests also constrain DMA, bus and channels individually to verify rejection.
* **Default fitted PSRAM budget is zero.** Long history needs 384 KiB external, leaving 7,808 KiB in the optional 8 MiB model. Missing memory rejects it without shortening the tail. For sensitivity the matrix still shows hypothetical copy time on rejected boards. With no overlap, 1,024 bytes at 20 MB/s adds 51.2 µs. C retains 8.47 µs, B exceeds budget once by 7.53 µs. At 10 MB/s none fit. At 40 MB/s B and C fit. Short mode stays internal even with external RAM available.

These are offline commissioning proposals. No R28 hardware test, fitted-memory detection, combined physical bus verification, effect execution or acoustic evaluation took place.

## Stack Boot web workbench

Run `python3 -B serve.py` from this folder on the Labs host. Open [Stack Boot](https://ai.dweomyr.it/minimidi/stack-boot/) through Labs or use port 8102 locally. The read-only server builds 24 configurations from the same pinned traces and Python evaluator as the command line, using the default 88 µs effect estimate. Restart after changing source files.

Choose a board to preview its stereo route. Expand **Resource budgets** to see all six limits. **Save to simulated patch** remembers the choice and settings in this browser. Reload to restore the saved choice. No device or Studio connection is involved.

With the server running, `/opt/browser-venv/bin/python -B test_web.py` checks desktop and narrow layouts, persistence, rejection, alternative placements and Labs navigation in isolated Chromium contexts.
