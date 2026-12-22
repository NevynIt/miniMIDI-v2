# R127 · Two players, one pulse

[Try the stereo bridge](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [R122 operator recipe](R122.md) · [Offline results](results/offline.txt) · [Portable bridge](bridge.hpp)

For the wired panel, use the [R143 handoff](../r143/README.md) with the R109 receiver phase and SRAM execution. This page documents the earlier R127 baseline.

**Offline pass, 21 December 2026.** Both USB desks can trade D4, hold the pedal and send different stereo parts through the R120 model. Kill Charlie's client mid-chord and only its holds retire. In a separate take, the MIDI rim lands **144 frames before** its audio click. These timings belong to the simulation. The two physical USB links, ALSA and panel wiring still need R122 after R109.

```text
            One computer for R122, two isolated clients

  A client ⇄ native USB ⇄ Alpha    GP4 ──────▶  Charlie ⇄ native USB ⇄ C client
                                   GP5 ◀──────
                           A clocks GP8 / GP9

       Every 1 ms     48 stereo PCM16 frames on 6/7     MIDI on 11
```

On the page, choose **Left only** and **Preview Charlie** after enabling sound. Select **Swap L / R** to hear the alternating notes cross. Run 40 simulated seconds, then ignore feedback and replay. The meters show playback buffer extrema. The stress vector stays silent.

## What passed

| Test | Result |
|---|---|
| Five matrices × five USB period pairs × two directions | **287,975,040** non-prime stereo frames verified over 25 two-minute simulations. Zero mismatches, forbidden-channel samples or FIFO faults |
| Straight, swap, left, right, arithmetic half-sum | Independent signed reference for every sample. Exact silence on the unrequested return in the one-way takes |
| 40-second model duet | Per direction, 120 MIDI messages, 304 unique pulse codes and 1,920,000 captured frames. The fixture measured 3 ms MIDI and 10 ms PCM from submission to delivery |
| Session failure | Two D4 velocities, note-offs and sustain, dropped client at 2.25 s, stale serial, lost release, blocked USB IN, full queues, clock rollover, Panic and explicit fresh arm |
| Clock recovery | 47/48/49-frame capture packets and measured-fill playback feedback. High/low marks across both signs of 100 and 300 ppm stayed in 119–264 frames for playback and 89–296 for capture. Each FIFO holds 384 |
| Ignored feedback | First fault at 32.514 or 36.879 s at 100 ppm and 10.883 or 12.338 s at 300 ppm, depending on direction and initial phase |
| TinyUSB in memory | Both device descriptors, CDC readiness, heartbeat and Panic, opposite MIDI, two UAC2 alt 1 → 0 cycles per role, 38,208 playback and 38,160 capture frames checked **per cycle** |
| Browser | The native and WASM programs agree on ten stereo auditions and both feedback trials. Static-only muted Chromium at 1366, 780, 390 and 320 px |
| Deliberate failures | Detected a one-bit leak, one-frame slip, local echo, wrong device, missing release, duplicate note, mixed runs, lost cleanup and damaged rim |

**What the timing means.** The deterministic musical fixture submits the audio and MIDI on the same simulated millisecond. Three transmission blocks, USB playback priming and capture priming together yield its 480-frame audio offset. The onset mode compares a short left click with a 12-sample right rim generated on the receiving board at the MIDI event offset, with no leading zero. The right sound arrives at 336 frames. Subtract the left onset at 480 in the very same capture. Both directions gave −144 on all 48 strikes. On hardware, compare this with the measured MIDI-versus-PCM submission times. Client queues, MIDI arrival phase, both USB stacks and instrument attack affect the result. A negative difference does not mean negative transport latency.

## Reproduce from labs/usb-descriptors

```sh
bash r127/check.sh
python3 -B r127/pair.py 301 straight midi
python3 -B r127/pair.py 302 swap both
python3 -B r127/pair.py 303 onset both
python3 -B r127/compare.py build/r127/takes/303
```

Use a new number or a separate `--dir` to preserve previous traces. Without `--panel`, each invocation runs an isolated local replay of a deterministic pair. The two traces are compared after both replays finish. The real ALSA executables contain no simulated peer or stream forwarding. No serial service, microphones, media or hardware were used for this result.

For the page check, pass the running lab's local base URL to `bash r127/check.sh`. The test serves no hardware action, rejects API requests, denies AudioContext creation and verifies gated stereo buffers. [check.sh](check.sh) builds the images, clients, signed vector, sanitizer runs, drift sweeps, memory controller, client fixtures and WASM. [build.sh](build.sh) builds the images and host programs alone. Files remain under ignored `build/r127/` including operator-only identity checks. No target identifiers are embedded in the web model.

The shared Git object store provides R120 `a651c54991da2cf1c18c10dcb07f8627369f1658` and R95 `70a041285976`. [pin.sh](pin.sh) extracts the exact protocol, PIO and reference vector. The build uses the installed Pico SDK `bddd20f9`, Arm GNU tools, CMake/Ninja, G++17, ALSA development headers, Python 3 and the offline TinyUSB Git mirror selected by `TINYUSB_CACHE` at `dae3f9a366bfcddbf9dcf1b48d7500286a849539`. Emscripten builds the page. R88 supplied the memory-controller pattern, R79 informed source retirement, and R19 informed signed digital comparison. R19's RP2040 hub timings describe a different rig.

## Bring the slots into a combined build

* Include [bridge.hpp](bridge.hpp) beside pinned `wire.hpp`, `adapter.hpp`, `control.hpp` and `drift.hpp`. The transport owns clocks and completed snapshots. Native endpoints never advance music. `BridgePort::start(role, approvedPlan, matrix)` accepts a new externally authorized run, with distinct roles, boots, revision and epoch. The finite diagnostic firmware fixes boots to 1/2/3 and revision/epoch to 1. Use a fresh increasing run on both boards after any reset.
* The transport owner begins one wire, writes the rack, calls `port.putSlots(k+3, tx, playback)`, and seals once. It refuses an occupied slot, wrong writer, stale plan or wrong **transmission number** before dequeuing MIDI. The test preserved Main, Send and Notes on both A and C. Use `encode` only for a dedicated wire. Gate all active peers before the mix and call `stop()` on global Panic.
* On a completed snapshot call `port.decode(k, remote, capture, listening)` with the opposite writer. In this fixture an invalid peer stops the take. Slots 6/7 and 11 always use transmission k, including Charlie. The rack origin k−3 has no part in this comparison. The USB host, worker and native MIDI sources stay independent.
* [firmware.hpp](firmware.hpp) runs the same foreground loop on the MCU and memory-controller test. The Pico code protects FIFO transactions against the native transfer interrupt. [device.hpp](device.hpp) accepts one MIDI 1.0 cable, channel voice only. Eight events fit each block, with bounded 64-event queues. A local serial client renews every 125 ms. DTR loss or 750 ms expiry advances that source's session in every Computer batch, even empty batches. Old attacks are discarded. Channels already delivered to the far USB endpoint receive pedal up, all notes off and all sound off. Cleanup retries on backpressure. This assumes one exclusive client per desk.
* [model.hpp](model.hpp) offsets the two 1 ms USB intervals by opposite signed ppm, uses different start phases, delays one callback by 83 µs every 97 transactions and integrates playback feedback after four USB frames. Playback requests 48 frames plus filtered fill correction, clamped to ±0.25 in 16.16 units. Capture uses R120's packet selector. Only packet boundaries move. Faults flush the FIFO and require fresh priming. The host must honor feedback for the result to carry over.

**Reopen fix.** The pinned TinyUSB code clears the feedback state after the close callback and schedules the next first feedback transfer before the open callback. The second opening initially sent zero. [build.sh](build.sh) seeds 48 in 16.16 units just before that first transfer in the private fixed-rate copy. The memory DCD checks the on-wire value at every transfer on both opens. The shared SDK stays unchanged.

## Cost of the linked fixture

| Build | Flash bytes | Static SRAM span | BSS | Heap gap | Largest single application stack frame |
|---|---:|---:|---:|---:|---:|
| A · WeAct RP2350B | 55,896 | 58,104 | 50,184 | 466,184 | 584 B |
| C · YD RP2040 | 62,312 | 67,020 | 50,828 | 195,124 | 632 B |

Static SRAM includes linker alignment, data, RAM code and BSS. Each board reserves 4 KiB stack and leaves another 4 KiB scratch region outside the heap. The gap precedes runtime use. Single frames exclude nested calls and interrupts. The R120 bus occupies 40,960 B including its 8 KiB aligned rings. The USB bridge object uses 4,308 B including two 1,604 B lanes. No external RAM. [budget.py](budget.py) verifies both UF2 families, linked payloads and embedded descriptors.

| Native full-speed configuration per board | Endpoint directions |
|---|---|
| UAC2 PCM16 at 48 kHz, stereo each way | 81 IN and 02 OUT, 192 B nominal, 196 B peak. 82 IN carries 4 B feedback |
| CDC | 83 IN notification, 04 OUT and 84 IN bulk |
| One paired USB MIDI cable | 05 OUT and 85 IN bulk |

One 384-byte configuration, seven interfaces, eight directions beyond EP0. Estimated USB DPRAM is 1,536 B. Worst-case periodic reservation per link is 349,803 ns per 1 ms USB frame including CDC notification. This is bus time. CPU load, IRQ cost, actual free stack and physical delay remain unmeasured.

R120 uses 120 MHz system clock, GP8 at 12.288 MHz and GP9 frame sync from Alpha. PIO1 SM0 transmits, SM1–3 receive GP4/5/6. DMA0–3 use finite counts with no DMA IRQ. The programs use 9 instructions on A and 11 on C. Both service the transport and USB from core 0. Check the 750 µs service target and strict 1 ms age limit on the real panel. These are finite diagnostic images for up to 120 seconds per arm. The continuous travel player is a separate release decision.
