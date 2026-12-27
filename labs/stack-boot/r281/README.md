# R281 · Can the probe start Charlie entirely in SRAM?

Yes, on a running R95net target. This qualifies a probe-driven core 0 takeover of one RP2040 proxy. The PC controls every start, including UART replacements. No autonomous Alpha loader, flashless power-on, concurrent PCM, TDM, three physical workers or strict deadline claim. No player release changes.

[Explore 16 recorded transactions](https://ai.dweomyr.it/minimidi/stack-boot/r281.html). The existing Labs origin on port 8102 serves the measured trace. Use node browser.cjs from this folder for muted Playwright replay. Run bash check.sh offline with GNU Arm 12.2.1, newlib, Python 3, Unicorn and GCC. It checks pinned export manifests under /mnt/data/Firmware, rebuilds the exact three binary hashes, runs Cortex-M0 software replay of both 32-frame blocks plus bad CRC and stale epoch, checks captured timings and samples, then exercises receiver.h in native C. Physical times are captured observations.

Plan 603a5a2, architecture 3a51b72. Pinned manifests in pins. Stack Boot R236 encode.py converts DSP-VM R234 context LINK/1 Pulse from R213. R254 supplies recorded three-M33 failure isolation with R205 identity policy, checked separately for each missing valid worker and subsequent rejoin. R271 Probe Hub supplies the UID-bound DAP driver and scratch/restore pattern. R281 uses a fixed local catalog in place of a general loader. Never run M33 images here.

## R280 import

Run python3 -B make.py. Take receiver.h and generated build/catalog.h plus build/pulse0.bin and pulse1.bin (step 1 and 3 of the same synth). See worker.c for binding, note 60 at velocity 99 and 48 kHz block call. Adapt the transport loop only. Zero Receiver once. Withdraw output before begin with increasing epoch, granted aligned frame, exactly 792 bytes and CRC0 or CRC1 selected locally. Feed bytes sequentially with their offsets. Reject on timeout, missing slot or transport error. Seal before grant at the actual matching frame and epoch. Only LIVE may call INIT then PORT and expose sink A. On failure discard the bank and retry with a higher epoch. CRC detects accidents only. Use trusted bytes exclusively. Protect the bank from competing writes. Keep other slots serviced. The fixture supplies a synthetic frame epoch × 32 and immediately grants it. TDM must supply a real clock and independent grant.

Charlie arena 0x20018000, 4096 bytes reserved peak including alignment gaps. +0..791 fixed bound image including mutable state, +532 sink A, +1024..1555 bootstrap code, +3072..3107 receiver and ready word at +3104, +3584..3839 unchanged guard, +3840..4095 descending stack. Thumb init +25 and port +365 fixed, no wire-supplied pointers or length. No heap. Guard evidence is not a stack proof. Reserve this exact address or relink and requalify. Probe SWD writes code plus 36 zero bytes, optionally payload, reads every write back, supplies registers and resumes with interrupts masked. UART mode polls the existing UART0 and uses a 250 ms deadline. A ready word matching epoch and BKPT at finish with exact samples are required. No receiver code reload within each series. Recovery accepted epoch 2 after one flipped bit and 4 after a 64-byte truncation, both failed attempts marked zero. First P4 ping had no response. A leading newline to clear parser state yielded exact UID pongs before all UART trials.

## Measurements

Host monotonic nanoseconds in trace.json. Three runs each, minimum–maximum ms, spread in parentheses. Cold means first sparse image write through ready halt. Additional debugger halt 2.40–3.82 ms and context/scratch save about 120–124 ms. Setup includes register verification. Execution includes UART reception, CRC, synth and stop polling. Reload excludes inspection of previous output. Gap includes inspection between halts, recorded on trials 2 and 3 only.

| Probe path | Cold | Reload | Gap |
|---|---:|---:|---:|
| SWD 1360 B then 792 B |85.62–86.47 (0.85)|56.27–58.69 (2.42)|148.65–153.64|
| SWD 568 B then UART 792 B per load |118.18–119.72 (1.54)|91.05–91.48 (0.43)|185.46–185.60|

SWD reload copy 17.35–18.33 ms or 43–46 kB/s before verification. UART at 115200 8N1 delivered about 11.3 kB/s including execution. Timeout stop at 251.01 ms execution. Single bank is unavailable during reload. No active stream so lost frames and PCM interference unmeasured.

## Reservation record

Only use capture.py as a reference after release. Its guard expires with R281. Within the reservation commands were python3 -B routes.py then python3 -B capture.py MODE NEWFILE for swd, uart or fault after software replay. Requires Probe Hub bringup/check.py and pytools. The first pair predates the gap field. No physical commands in check.sh.

Hub 7-1 50444668805F701C, P2 GP6/7 → Alpha 5-1 A1257247063E2178 M33 DP 4c013477, P4 GP28/29 → Charlie 3-1 50447350C057631C M0+ DP 0bc12477. Verified both native EP0 serial descriptors via SWD before and after. P4 GP26 to GP1 and GP27 from GP0. A0 proposal N0 GP16 shared SWCLK, GP17–19 separate SWDIO, GP20–22 reset, no dedicated worker UART. No such controller path demonstrated here.

Restored and verified Charlie scratch and core registers on every trial, resumed R95net USB pong without reset. Alpha R110 rev6 stopped, held, active, audio and SD enables zero. Hub epoch 508 all bridges disabled, SWD deselected, faults, queue, pending, OE and pulls zero, P4 errors and overflow zero. Silent release. No flash or probe changes.
