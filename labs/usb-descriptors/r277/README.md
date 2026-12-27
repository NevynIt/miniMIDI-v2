# R277 · Can Alpha keep MIDI and PCM moving when hub storage stalls?

[Explore captures](https://ai.dweomyr.it/minimidi/usb-descriptors/q04/) · [Current inspection](results/inspection.txt) · [Release](results/handback.txt) · [Admission profile](profile.json)

**Physical hold.** The offline provider passes. Keep host admission off. No electrical or strict scheduling qualification. FW-Q04 from 603a5a2 / architecture 3a51b72. Only R9 Alpha RP2350B is the intended host. No change to device builds, PiZero, travel boards or other targets.

## Fitted R9 · 2026-12-27 UTC

After R284 recovery and R278 release, native PC device and read-only SWD identity agreed on Alpha 5-1 A1257247063E2178 P2 and Charlie 3-1 50447350C057631C P4. Alpha R110 rev6 at 144 MHz reported host=0, zero joins/configurations, PIO0 disabled, GP16 D+ and GP17 D− at FUNCSEL 31, pad 0x116 isolated with input disabled. An empty table here cannot establish hub presence. Native USB power register 0xc overrides VBUS detection in software. It cannot certify the separate downstream supply. The native role jumper and PIO connector are distinct. Historical external direct 5 V and a schematic switch do not establish fitted CC termination, isolation or headroom. R177/184/185 simulated configurations cannot establish them either.

No host activation, reset, flash, audio, media, wiring or supply changes. Charlie R95net replied. Probe 7-1 50444668805F701C released 15:09:52 UTC epoch 991, SWD off, bridges disabled, queues, faults, OE and pulls zero. Alpha idle, muted, no local audio or SD drive. inspect_r9.py documents the claim-locked observation only. Do not run during replay.

Resume under a fresh reservation after physical confirmation of connector, role/jumper, CC, VBUS source, safe return/backfeed protection, load budget and attached inventory. Recheck UIDs and idle, then bound discovery, capture the port descriptors and repeat disconnect under held notes, concurrent MIDI and read-only bulk waits with known recovery. Only include optional digital ISO timing if separately cleared. Keep sound and microphones off. No native-host claim.

## Import and reproduce offline

Use host277.h and host277.c with R209 comm.c and R219 audio.c over R204/206/207. The imports file pins complete staged manifests including R271 clock evidence and R279 metrics. Original MIT sources and trace reductions are credited to miniMIDI labs. No complete player needed.

    FIRMWARE=/mnt/data/Firmware bash check.sh
    node browser.cjs http://127.0.0.1:8111/

check.sh verifies hashes, re-reduces counters, compares generated HTML and golden.txt, runs GCC ASan/UBSan and builds Cortex-M33 objects. browser.cjs checks the served origin with muted Chromium. Public ingress requires sign-in. No hardware commands in either test.

Single service owner, zeroed host277. Only call mount277 with independently verified role, CC, VBUS and topology including descriptors, endpoints and cable counts. The fixture supplies synthetic clearance solely for offline tests. Bind by physical port and VID/PID. On loss quiesce transfers and producers, release downstream notes and pedal, detach, discard old PCM tracks and rebind fresh tracks on remount. Reject old epochs and tickets. Never zero the owner across a live callback. The lower driver owns cancellation, endpoint recovery and payload checking.

- Once per 32-frame window, receive277 admits up to 16 short packets on cables 0/1 into R209. Drain MC_RX and supply MC_TX with the same session using R209. Four windows per direction, retry BUSY intact. pull277 consumes one prepared R219 stereo block. No synthesis or physical output here.
- read277 reserves one 2048-byte read. Feed monotonic µs to poll277 and finish277. Short, stalled or ≥40 ms requests latch until the transport has drained and cleared, then recovered277 accepts the matching ticket. This is a fixture timeout policy. Independent MIDI and PCM continue.
- Arm GCC 12.2.1 -Os M33 Thumb soft float freestanding. Adapter 588 B text, zero static data/BSS, 1352 B caller state, zero heap, ≤32 B own stack per function. Add caller buffers, R219 tracks, driver and callees. Combined relocatable objects need memset. No transitive SRAM closure or live execution bound. R271 144 MHz gives 96,000 nominal cycles per block at 48 kHz. No inference of spare cycles.

## Evidence boundaries

| Input | Observation |
|---|---|
| Probe Hub R131 fc39c392 | Earlier black hub discovery succeeded six times after one miss. Saved validator rerun. |
| USB R102 08b9bf3bc450 | Three marked Bravo cuts rejoined after 794010–794014 µs. Six 192-event runs. Idle vs 12 ms redraw lamp RTT p95 1990 vs 2235 µs. Bravo emulated an APC. |
| USB R112 2ddf8878e033 | VIA 2109:2822, ports 1 stick 8644:800b, 2 audio 001f:0b21, 3 Bravo f00d:0096. 38 windows, 7104 event replies, 1115620 extra lamps, 37676032 verified bytes. At 144 MHz mixed 2 KiB burst off/on maxima 34096/6018 µs, mean host frame work 34.82/62.43% of core 0 excluding foreground. |
| R112 optional UAC1 | 48 kHz PCM16 stereo OUT and mono IN. Across modes 214377 TX, 181839 valid RX, five empty startup packets, 997–1003 µs spacing. No steady missed USB ticks. Alternate changes can skip 18 foreground ticks. OUT has no receiver ACK. |
| Object Store R279 d5aa8073db15 over R140 | Four cold 2 KiB waits ≥10 ms across 512 reads, peak 10795 µs. Long waits are distinct from endpoint STALL. |
| R277 software only | Match phrase FNV ae615145 to each take and bucket relative Alpha arrival times by 32 frames. Echo check all 1152 packets in order. Separate fault tests apply 17 measured read maxima, short completion, timeout, saturation and stale callbacks. Injected STALL remains latched across 143285 synthetic stereo blocks total over six runs. No live stall or duplex proof. |
