# Button polling and OLED contention

The Base can poll the button expanders locally. With inter-board MIDI and commands carried on TDM, button reads and OLED writes dominate steady-state I²C service in these examples. The [interactive polling model](../firmware-atlas.html#polling) compares seven scenarios and plots the first 50 ms of each bus.

## Transaction model

| Operation | Two-slot or Four-slot Base, root mux | Compact Base, per-face bus |
| --- | ---: | ---: |
| Select and close root | 36 clocks | 0 clocks |
| Select and close module mux | 36 clocks | 36 clocks |
| Register pointer, address write/read and two input bytes | 45 clocks | 45 clocks |
| **Total button read** | **117 clocks** | **81 clocks** |
| **With assumed START/STOP allowance at 100 kHz** | **1.20 ms** | **0.83 ms** |

The model counts nine clocks per bus byte and estimates 30 µs per Flat transaction group or 20 µs on Compact for START/STOP and bus-free overhead. The expander count covers address write, register pointer, repeated-start read address, and two input bytes. Reading both latches gives one sample for the whole bank. Each OLED job includes the same mux overhead, seven estimated bytes for cursor/command and data addressing, then its chunk data. Effective overhead depends on the fitted OLED and driver. [TCA9555 read and IRQ behavior](https://www.ti.com/lit/ds/symlink/tca9555.pdf) · [TCA9546A channel selection](https://www.ti.com/lit/ds/symlink/tca9546a.pdf) · [I²C bus timing](https://www.nxp.com/docs/en/user-guide/UM10204.pdf)

The discrete-event model runs for 3 seconds, staggers periodic reads across panels on each controller, and schedules waiting button reads before OLED jobs. An already active OLED transfer runs to completion. The worst stable-edge delay is measured for a press immediately after a sampled edge opportunity, assuming the input then stays stable and two reads confirm it. This excludes mechanical bounce duration, IRQ/CPU latency, retries and rendering. Compact assumes its two hardware I²C controllers can be serviced independently. Neither 400 kHz nor an asynchronous driver is a hardware measurement.

| Simulated scenario | Requested load on busiest bus | Longest poll wait | Longest stable-edge delay |
| --- | ---: | ---: | ---: |
| 1 bank, 100 kHz, 10 ms, no OLED writes | 12.0% | 0.00 ms | 20.00 ms |
| 2 banks, 100 kHz, 10 ms, 128 dirty bytes/s per OLED | 28.5% | 1.32 ms | 21.32 ms |
| 4 banks, 100 kHz, 10 ms, 128 dirty bytes/s per OLED | 57.0% | 2.57 ms | 22.57 ms |
| 4 banks, 100 kHz, 5 ms, no OLED writes | 96.0% | 0.00 ms | 10.00 ms |
| 4 banks, 100 kHz, 10 ms, one whole-screen transfer per OLED per second | 85.4% | 92.24 ms | 112.24 ms |
| 4 banks, 400 kHz, 5 ms, 128 dirty bytes/s per OLED | 28.2% | 0.48 ms | 10.48 ms |
| Compact Base, 1 bank per face, 100 kHz, 10 ms, 128 dirty bytes/s per OLED | 10.3% | 0.95 ms | 20.95 ms |

**Starting policy.** Poll at 10 ms per bank on the Flat 100 kHz bus and stagger the reads. With clean periodic reads, two samples recognize a stable edge within about 20 ms. Give OLEDs a time budget and coalesce obsolete frames into small dirty writes. Full OLED transfers are the main latency risk, even at a load that fits the average capacity. Four banks at 5 ms already use 96% of the modeled bus before an OLED write or retry.

**When faster response matters.** Verify the shared active-low IRQ electrically and use it to start a priority scan. At 100 kHz one complete scan of four flat paths costs about 4.8 ms before any current OLED chunk finishes. Follow an immediate read with a timed debounce confirmation and retain slower background polling for missed edges and health. The IRQ reports that a bank needs attention. Firmware still has to find the source, read the input state and handle bounce or stuck low. Model and measure the actual IRQ-to-confirmation sequence with 1, 2 and 4 panels. Separately qualify 400 kHz with the real pull-ups, loaded mux branches and display on each path.

Bench captures should report maximum scan lateness, stable press/release latency, OLED backlog, and USB/audio service progress in the same run. Include a stuck branch and a burst of simultaneous presses. [Board profiles](05-hardware-and-processing-nodes.md) · [Two-panel sequence](../firmware-atlas.html#dual-panels/sequence)
