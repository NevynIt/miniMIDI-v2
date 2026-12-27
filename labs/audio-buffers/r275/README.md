# R275 · FW-Q02 · Alpha SRAM interference

[Explore all 2,048 measurements](https://ai.dweomyr.it/minimidi/audio-buffers/#r275) · [G03 import](profile.json) · [Acceptance](evidence.txt) · [Release](handback.txt)

**Measured pass for one finite workload.** Prioritizing the synth can delay its DMA completion interrupt. In the busiest same-bank case the call finished within 1,509 cycles under core 0 priority, yet the transfer and IRQ needed up to 17,262 cycles from setup. All 32 calls returned before that IRQ had finished. Giving DMA priority with the same placement raised the call peak to 1,781 but cut the total to 10,544. Moving the destination from bank 4 to 5 with DMA priority reduced that total to 6,449.

## Import and reproduce

Use profile.json (miniMIDI.interference/1, strict=false) from labs/audio-buffers/r275 at staged REVISION. Each of 64 groups reports minimum and maximum cycles for the timed call and the overlapping interval through completion. Do not add them. For the tested fixture only, candidate screening budgets are 2,560 cycles for PB alone or 22,000 through completion, roughly 25% above the respective maxima rounded up. These are engineering margins. Retest the final linked schedule before admission. Do not transfer these numbers to another CPU, image, frequency or bus load.

Run this offline in the staged directory or lab round folder.

```sh
set -o pipefail
bash check.sh | diff -u evidence.txt -
```

GNU Arm 12.2.1, GCC, Python 3 and Unicorn at the path in env.sh. Rebuilds the generator, checks pinned exports, emulates the original R271 workload, rejects bad sample and timing fixtures, checks captured rows, compares the profile byte for byte and replays the expected sink through R207. No hardware commands in check.sh. Measurements are recorded observations. Physical scripts document an expired reservation. No hardware rerun without reassignment. For page replay from the existing lab checkout use python3 -B host/site.py and PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r275/browser.py http://CONTAINER_IP:8104/.

Plan 603a5a2 and architecture 3a51b72. Pinned R271 257039c4 via profile.payload(2), R207 86442b88, R204 1ce55d19. R271 also checks its R252/R234 pins and R213 image reconstruction. R280 supplied UID guards and the dual-board status procedure. R16 5d5c7c4d inspired the placement matrix. R02 and R122 motivate testing simultaneous processing and transfer deadlines. This is a bus generator, with no wire, USB host, media or sound workload.

## Measured envelope

Alpha WeAct RP2350B M33 at 144 MHz. R271 peak case 20, Pulse one voice, four ordered 903c63 attacks per 32-frame block at 48 kHz. Reset state, level 2048 and gate 1 before each repetition. All 65,536 sink words matched (16 zeros then 16 × 3000 per block). R207 signed mono +2 block conversion and wrap checked separately on host. The hardware call uses the original R271 32-bit sink ABI.

- Eight batches of 256 jobs. Each mPB.json file uses P=0 halted peer or 1 busy peer, B=0…3 for DMA destination banks 4…7. Eight modes × 32 samples each. Modes 0/1 omit bulk DMA. Modes 2/3 equal priority, 4/5 core 0 high, 6/7 DMA read/write high. Odd modes additionally run DMA0 and IRQ10. Placement and priority are inactive controls in modes 0/1.
- Core 1 repeatedly increments a bank 4 word in groups of eight then publishes progress. DMA1 performs 4,096 unpaced fixed-address word transfers from bank 4. DMA0 performs 256 such transfers within bank 4 then interrupts core 0. The handler acknowledges and reads 16 words. Count 1,024 IRQs, 160 outstanding at the check after return. All drained before next trial. The two DMA buffers and peer writer use distinct words. SRAM stripes follow bits 3:2 of the upper 256 KiB region per [RP2350 datasheet p. 29](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=29). Debug access follows [Raspberry Pi OpenOCD’s M33 AP map](https://github.com/raspberrypi/openocd/blob/rpi-common/tcl/target/rp2350.cfg).
- SysTick core cycles modulo 24 bits. rows brackets the function call including any preemption inside. span starts before DMA setup and runs through call and completion polling. Excludes state reset, priority selection, result validation and host operations. Total measured spans 95.068 ms. Host resume-to-halt observations 9.506–20.998 ms per batch including polling. No paced release or soak. Zero spans exceeded 96,000 cycles (666.67 µs). That comparison does not establish a deadline for a composed patch.
- Idle call 1,500–1,502 cycles. Peak 2,043 (14.19 µs, equal priority, bank 5, peer and both DMAs), 543 above idle minimum. Largest within-group range 41 cycles for PB, 21 for span. Peak span 17,262 (119.88 µs, core 0 priority, bank 4, peer and both DMAs). Fixed phase, finite traffic and one IRQ source. R271's different timing bracket measured 1,518–1,536 cycles. Use the paired idle here.
- Pilot data in pilot/ excluded. The initial R271 guard check failed because an interrupt requires more stack. The allocated region was already 512 bytes with MSPLIM at its base. Direct high-water check found 344 bytes in pilot and 352 final, leaving 160 untouched. No stack bound inferred. The first preflight also found an old debug HALTED flag with clear fault registers and a nonzero saved CONTROL/PRIMASK. Cleared only HALTED and saved/restored the complete register. The final collector checks the actual guard and outputs independently.

## Scope and placement

4 KiB scratch at 0x2007f000. First 780 bytes are R271 Pulse. Generator at +1024, 704 bytes including peer and handler, block at +1856, paired timing words at +2048, vector table at +3072, diagnostics +3328, traffic words +3392 through +3507, stack +3584 through end. No heap. GCC -Os Thumb, stack report 64 B start, 8 B IRQ, peer stackless. build.sh emits ELF and stack usage. Evidence pins generator and input hashes. info offsets 0–3 hold peer address, count, destination and reserved word. Next four hold IRQ count, errors, accumulator and sampled peer progress. Last eight count IRQs still outstanding per mode. Peripheral priority and NVIC masks were restored. Core 1 was debug halted or running the bounded-test peer loop under debugger control.

Flash and PSRAM excluded from the RAM-only reservation and strict PB admission. Separately, R16's different 150 MHz FM interpreter under competing flash DMA took 614 µs all SRAM versus 1,009 µs with just its 12-byte program in flash. Those figures cannot scale this Pulse result. No matched PSRAM measurement or allowance.

P2 5-1 A1257247063E2178 and P4 3-1 50447350C057631C verified through probe 7-1 50444668805F701C. Only Alpha ran the matrix. Charlie identity and quiet console checked. Scratch, core contexts, bus priority, DMA and IRQ configuration verified restored. Probe idle epoch 764. No flash writes, resets or probe firmware changes. See handback.txt.
