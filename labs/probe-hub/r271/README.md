# R271 · FW-Q01 · How many cycles does the linked path take?

[Inspect the 64 passes](https://ai.dweomyr.it/minimidi/probe-hub/#r271) · [Import profile.json](profile.json) · [Harness](bench.S)

## Measured core 0 results

Each cell gives the raw minimum / median / maximum in processor cycles over one 64-pass run. Each interval includes a SysTick read bracket. The count excludes both reads. Use the same row's empty interval as an overhead estimate. Flash wait states, scheduling, contention limits and deadline guarantees cannot be inferred.

| Path | Dynamic instructions | Alpha RP2350B M33 144 MHz | Charlie RP2040 M0+ 125 MHz |
|---|---:|---:|---:|
| Empty | 0 | 1 / 1 / 1 | 2 / 2 / 2 |
| ADD, EOR × 32 | 64 | 65 / 65 / 65 | 66 / 66 / 66 |
| CMP, taken BEQ over NOP × 32 | 64 | 97 / 99 / 105 | 98 / 98 / 98 |
| STR then dependent LDR × 32, same SRAM word | 64 | 75 / 77 / 87 | 130 / 130 / 130 |
| BL, ADD, EOR, BX LR × 16 | 64 | 96 / 99 / 101 | 114 / 114 / 114 |
| BLX + port234 + Pulse + envelope + copy | 1309 A / 1819 C | 1518 / 1525 / 1536 | 2710 / 2710 / 2710 |

The ALU pair costs two net cycles on both. The taken branch pair reached 3.25 and 3 cycles respectively, SRAM pair 2.6875 and 4, helper 6.25 and 7, averaged across each slowest group. Do not assign those averages to isolated opcodes. Pulse raw maxima 10.667 and 21.680 µs, spreads 18 and 0 cycles. Host monotonic resume request through halt observation including SWD polling took 1.590845 and 2.397811 ms, excluding debug staging and readback. Core-clock SysTick down-counter, 24-bit subtraction, no interval near wrap, nominal one-cycle granularity. Bracket variation and pipelining can affect subtraction. Assumes 12 MHz crystal, PLL locked, refdiv and system divider one, postdiv 5×2 or 6×2, feedback 120 or 125. No external frequency measurement. Other core and DMA left as found. IRQ masked on measured core, debug stop outside all brackets. No intentional competing traffic. Only Q02 can characterize interference.

## Reproduce without a panel

From this directory use Python 3, Unicorn 2.1.4 and GNU Arm binutils 2.40. On the shared host run

```sh
export PYTHONPATH=/workspace/labs/dsp-vm/labs/dsp-vm/build-r132/tools
python3 -B accept.py
```

This checks the two staged manifests, reconstructs the exact payloads with arm-none-eabi-as -mcpu=cortex-m33 or cortex-m0plus, Thumb assembly, ld -Ttext base+1024 and objcopy. It verifies the relocated copy sections against R252's linked input except for recalculated absolute addresses, counts instructions from the actual linked Thumb bytes using Unicorn hooks (M0 model for M0+), compares every interval, final PCM, state, counter, untouched B and stack guard, then reproduces profile.json byte for byte. It rejects 63/65 passes, changed payload hash, clock mismatch, impossible duration and zero readings. The PC check replays the digital workload and validates captured timing, it cannot regenerate physical cycles. Hardware checked every return length, final state and output, scratch and core context. No hardware instruction counter used.

Plan 603a5a2, architecture 3a51b72. Pinned DSP-VM exports below /mnt/data/Firmware. R252 6dde7bdef5257bcc2f19ed41d1a6ebd628c310ff supplies the 101-case audit and reviewed context images at 0x20018000. R234 0f82d7eb67d49d072576e352d1dfa8eb40f2cae1 supplies linker.py and port adapter. R213 5da3a0b6a82b13512d4db3f404324a6fb714a1c7 supplies r213/pulse.json pinned by that linker (GNU Arm 12.2.1 -Os soft ABI). No player build. R252 maximum observed count cases differ by CPU. A case 20 repeats 903c63 four times, starts at level 2048 gate one. C case 17 repeats 803c00 four times, starts at zero gate zero. Phase and counter reset per pass. One voice, 32 frames at 48 kHz, step one, four valid three-byte events, no queues, three 32-iteration loops. Both R252 counts reproduced including M33 conditional path on these cases only. The conservative R252 instruction caps 4236 / 5280 exclude BLX. Neither cap nor the highest count case proves the slowest cycle path.

Import miniMIDI.sram-profile/1 by target key. Require exact traceSha256 for p2.json or p4.json, source for the producer image JSON, sha256 for all 4096 initial payload bytes, base and clock. Rows in capture order match the table. Clock registers are PLL CS, FBDIV_INT, PRIM, CLK_SYS CTRL, DIV, SELECTED. Times in ns for host and µs for maxUs. netMax subtracts the matching empty measurement. Reject unknown profiles. Keep strict false and cycleBound null. Q02–05, Q08 and G03 can repeat this fixture at owned placements and remeasure. No behavioural change to physical, PC or WASM players. Retain shared render and recovery checks on integration.

## SRAM and physical handback

Alpha base 0x2007f000 at R110 heap end, Charlie 0x20018000 above R95net static data. R234 A/C code including adapter 356/366 bytes, constants 16, initialized step 4, zero region 404 (counter 4, state 140, sinks 256, binding 4), aligned totals 780/792. Harness with literal pool 680 bytes at +1024, borrowed block plus events 36 at +1856, scratch word +1920, result rows 1536 at +2048, 256-byte guard then 256-byte stack (R252 observed 176/180). No heap, flash references or device I/O inside payload except SysTick. Probe-loaded core 0 only, no autonomous boot claim.

Probe Hub 4 50444668805F701C on 7-1 idle before and after. P2 GP6/7 SWCLK/SWDIO → Alpha 5-1 A1257247063E2178 DP 4c013477 AP 34770008 chip 20004927 CPUID 411fd210. P4 GP28/29 → Charlie 3-1 50447350C057631C DP 0bc12477 AP 04770031 chip 20002927 CPUID 410cc601. Each native USB serial matched its UTF16 EP0 descriptor via SWD before and after. route.py and capture.py document this reservation only, locked to its ledger claim. Require owner checkout bringup/check.py and host/link.py, pyserial and PyUSB. Future operators must independently reserve, verify exact installed map, available arena, inactive SysTick, watchdog pause, no competing clients and current routes. Never assume R110's heap symbol on another image.

Charlie first preflight rejected an inactive counter parked at reload. Confirmed disabled and stable before admitting that value. Both successful runs ended at BKPT. Restored temporary SRAM, core context, disabled SysTick and reload (inactive current count cleared), resumed without reset. No flash change, probe update, B/D, card, USB host operation or audio path. Charlie R95net pong. Alpha R110 rev6 stopped, notes, held, active, tails, peak, nonzero, audio and SD enables zero, ISO muted alt zero and TX/RX zero. Unlike earlier R122 handback mounted=verified=panic=0, UI error=3, PCM fail=2. No pre-run player counter baseline or causal attribution. Leave library and player readiness unqualified. Final epoch 465, slot, active, pending, queued, faults, OE and pulls zero, four bridges disabled and clients closed.

In the lab checkout python3 embed.py updates the existing static page. Verify with /opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113 in muted Chromium. Both 360 and 1280 widths checked all 768 values. Public gateway requires Cloudflare sign-in.
