# R38 · Can three senders share a wire?

**No clearance for the physical R39 trial. Keep GP4, GP5 and GP6 separate.** On 20 December 2026 three real YD-RP2040 boards replayed R37. With B one frame late, two senders enabled their separate outputs in 304 of 11,008 scored bit positions. All three receivers saw opposite values in 181 of those positions. No outputs were wired together.

[Open TDM timing in Probe Hub](https://ai.dweomyr.it/minimidi/probe-hub/#r38) · [203 R37 boundaries](results/edges.csv) · [Fault summary](results/summary.json) · [Silent handback](results/handback.txt)

The read-only replay opens at frame 32768, bit 133. A alone owns channel 8. B used the previous frame’s mask. Each receiver saw GP4 low and GP5 high. Both direction records read `11100`. Select **Guarded** to compare normal operation, **Frame wrap** to see C yield to B, or **Late refill** and **Refill blocked** to compare recovery policies. The 43 scored frames are selected windows. The display breaks the trace across jumps. No operator pairing or sound is involved.

## Decision for Audio Buffers

A positive margin would require the previous output to go high impedance before the next one turns on, with uncertainty deducted. Here a positive sign means an apparent gap. A negative sign means overlap on the aligned digital traces.

| Guarded trial | Frame / bit, zero-based | Register samples | Apparent gap | One sample per board |
|---|---|---|---:|---:|
| Tightest normal B → C | 70305 / 128 | B `1110` then C `11100` | +20.345 ns | 36.621 ns |
| Tightest R37 wrap C → B | 32768 / 0 | C `11100` then B `11000` | +32.552 ns | 32.552 ns |
| B missed first sync, A and B opposed | 32768 / 133 | A and B both `11100` | −48.828 ns | 32.552 ns |

**Total electrical uncertainty remains unbounded.** The last column is sampling sensitivity alone. The narrowest normal estimate falls to −16.276 ns after subtracting that allowance. Even on this basis 93 of 201 active R37 handoffs lack a positive margin. The other two entries are startup and the return from a position with C absent. All nine active frame wraps in the template set were checked. Across all 450 adjacent writer changes in the shortened transmission, including four artificial joins, the minimum stayed the same and 198 were unresolved. The original fixed-direction serializer had no release at all.

Use one writer per net. A revised circuit would need independent exclusion, for example a default-off one-hot output gate that rejects stale or out-of-phase enables and times out without the sender, its CPU or incoming clocks. No such gate was fitted or qualified. A second data wire for grants would fail the R39 brief. Before reconsidering sharing, keep the outputs isolated and measure actual disable and enable at the intended load with a common time base, including reset, lost sync, loss of a clock at either level and stalled execution. Require positive worst-case separation after instrument, propagation and switching uncertainty. The existing bench cannot establish that bound. The existing dedicated lanes remain available for other work.

## Exact circuit

[Installed harness](../docs/bench-wires.csv), wires 033–050. Each row connects A at column a, B at c and C at e on the right breadboard. All pin numbers below refer to the YDs. Inputs on the other two boards stay inputs.

| Row | Same pin on A, B and C | Wire | Driver |
|---|---|---|---|
| 35 | GP8, pin 11 | Orange | A, 12.288 MHz BCLK |
| 36 | GND, pin 13 | Black | Common return |
| 37 | GP9, pin 12 | Blue | A, 48 kHz frame sync |
| 38 | GP4, pin 6 | Yellow | A only, D0 |
| 39 | GP5, pin 7 | White | B only, D1 |
| 40 | GP6, pin 9 | Grey | C only, D2 |

GP7 stayed unused at the header. Each sender used PIO1 with normal output enable, the existing pull-down and pad configuration 0x56. No cross-links, added components or cable changes. The Zero kept the [bench profile](../docs/wiring.md#long-edges-only) with all three YDs individually probed.

## What was measured

[One SRAM image](bench.cpp) selected A, B or C by the strapped board role and verified its full flash UID. [The schedule](schedule.hpp) uses Audio Buffers commit `827357d5287d2acb5d210ab2d373a57d53906498`, including its allocator, saved reference and actual ownership masks. The native input check verified 22,500 records and 24 full R37 blocks. At each arm all three boards consumed the original complete management words in order before playback. Seven grants were accepted. The stale message at slot 1610 was rejected. C was absent in slots [1400, 1632), with the fresh grant at 1620 effective at 1632. This tests the allocator and serializer with a prepared queue. On-wire renegotiation during the run was outside this capture.

One duplicate primer and 43 frames cover entry and repeat patterns in all eight maps plus withdrawal and grant windows. Each frame has 16 channels of 16 bits, MSB first. Each slot spans 32 frames. The captures sample every R37 boundary type in shortened windows. The five-second record supplied the reference. At 120 MHz, the new [PIO sender](release.pio) fetches a data bit and a direction bit from a finite buffer. It drops direction after five system ticks, including on entry to a stalled WAIT. Guarded mode parks off on an empty shift register until explicitly armed again. It still needs a working PIO system clock. R37’s [clock generator and delayed listener](../experiments/transport.pio) remain in use. The baseline isolates the fixed serializer without the R37 CPU override during C’s longer absence.

| Run | Physical result |
|---|---|
| Original | All three directions held for all 115,200 samples per board, including stall. Every scored bit had three enabled outputs. Sending zero still drives the line. |
| Timed and guarded | Both ran with one enabled writer per assigned bit, no enable in vacant positions and zero assigned-bit errors in all nine sender/receiver comparisons. |
| Clock stopped high or low | After 32 falling edges, B’s last pulse cleared without a further falling edge. GP5 stayed released for the final 14,000 reads in each trial. |
| B starved | DMA ended after 50 words. B missed 3,664 assigned bits and stayed released after index 800. |
| B refilled one channel late | Without lockout, 2,819 wrong-owner bits, 2,435 with multiple enables, 957 opposed. With lockout, B left 645 of 654 refill words pending and missed 3,664 bits. No wrong writer. |
| B missed one sync | B’s transmitter deliberately skipped the first frame marker while all receivers stayed aligned. Every B direction matched the previous frame’s permission. A/B shared 160 bit positions and B/C shared 144. The FIFO guard cannot detect a valid buffer in the wrong frame. |
| B CPU halted | SWD read DHCSR 0x30003 before and after the clocked run. The trigger count fell from 1 to 0. PIO and DMA completed, released and matched every assigned bit. Stopping a CPU alone cannot silence an already armed sender. |
| B reset | With the original serializer and a high data witness, GP5 remained enabled after clock loss and through a halted-core read and another read after a 20 ms pause. Watchdog reset cleared the enable by the next SWD read. The 343.3 ms host interval includes deliberate waiting and debugger overhead. The release edge and any reset glitches were unresolved. |

There were also two C → A bit errors in the separate GPIO status repeat and three in the unguarded late-refill run. Earlier pilots with less input delay produced errors. The retained runs use the original two-cycle sampling delay. A clean short run gives no error-rate guarantee.

## How to read the evidence

[Capture archive](results/captures.tar.xz) contains fixed-size digital buffers. Under each mode, A, B and C are local byte streams. Each .rx file contains three arrays in GP4/5/6 order, each 352 little-endian 32-bit words serialized most significant bit first. Partial clock-stop trials omit incomplete RX buffers. [Stats](results/stats.json) include DMA counts, GPIO setup, watchdog and halt reads. No microphones or audio peripherals supplied the data.

- Each board used DMA to sample the low byte of [PIO1 DBG_PADOE](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2040/hardware_regs/include/hardware/regs/pio.h#L387-L396). Bits 4, 5 and 6 are PIO output directions before the pin mux. Bits 2 and 3 record synchronized BCLK and FS through two other PIO state machines. Those markers stayed internal. GP2/3 were never selected for PIO1 output.
- A separate 40,000-byte run per board read [GPIO_STATUS bits 15–8](https://github.com/raspberrypi/pico-sdk/blob/2.1.1/src/rp2040/hardware_regs/include/hardware/regs/io_bank0.h#L52-L67). The peripheral enable and post-override pad enable agreed on all 120,000 reads. A/B/C had 5,910 / 5,265 / 2,937 enabled reads. That repeat has no simultaneous clock marker.
- The [decoder](analyze.py) checks 11,264 falling markers including the terminal stall, with 44 detected FS markers aligned within one read. Each scored bit had three to six local samples. Each trace uses its own sampled bit length as the scale. PIO directions determine enable independently of received data. Opposed counts require all three receivers to agree on differing levels on the enabled wires.
- For adjacent bits, add the fraction of trailing zeros in the outgoing direction to the fraction of leading zeros in the incoming direction. Multiply by 81.3802 ns per bit. For two active senders within one bit, negate the width of the intersection of their enabled sample intervals. The sampling allowance is one local interval for each sender added together. DMA cadence varies. These are digital estimates on three time bases. They do not bound clock skew, pad switching time, signal propagation or transients between reads.

## Reproduce without a device

Run from `labs/probe-hub` in the shared clone with the R37 commit, Python 3, C++20, CMake, Ninja, Arm GCC and Pico SDK 2.1.1. The build only reads the pinned Git object and writes under the ignored build directory.

```sh
bash r38/build.sh
python3 -B r38/analyze.py
python3 -B r38/page.py --check
node --check web/bench.js
# With the static lab server running on port 8113
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r38/browser.py
```

The native check compares 33,792 data/enable pairs. It also passed with ASan and UBSan and as WASM under Node. The browser test checks all eight complete runs, navigation, two timing examples, all 203 boundary options and the five files in the download. The saved viewer is independent of the bench. [The capture runner](bench.py) is historical, tied to the original exclusive claim. It is not part of offline reproduction.

| Profile | Text / data / BSS in bytes | Scope |
|---|---|---|
| Three YD-RP2040s, Cortex-M0+, 120 MHz | 27,332 / 128 / 124,776 | One physical SRAM build. 27,472 bytes loaded and compared per board. |
| RP2350 Arm Cortex-M33 | 8,792 / 92 / 119,940 | Link check for the schedule and recorder only. No timing or hardware claim. |

All active memory was internal. The planned 8 MiB PSRAM profile would use zero external bytes here. There was no PSRAM, flash-write or SD traffic to compete with capture. The recorder uses both PIO blocks and reserves eight DMA channels. This is a measurement fixture. It does not establish application capacity.

## Release

At **16:59:03 UTC** all three boards were verified back on silent `01604f693d9d` by identity, 49,152 flash bytes per board, advancing heartbeats and idle GP18–20 and PIO. C had six USB mounts. SWD was deselected at epoch 2661 and all UART bridges were off. Cumulative UART errors rose by 0 / 2 / 2 across pilots and final runs, including one on B in the retained run. Overflows stayed at 1 / 0 / 0. Cause unknown. No sound, microphone capture, SD or drive access, probe update or unprobed board use. The temporary firmware had a 2.5 s watchdog, 3.5 s arm timeout and 240 s lifetime. Flash recovery remained installed.
