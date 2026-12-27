# R280 · FW-Q08 · Audio Buffers

[Play Alpha’s capture](https://ai.dweomyr.it/minimidi/audio-buffers/#r280) · [Digital replay results](evidence.txt) · [Release](handback.txt)

**Physical pass for a reduced lane.** A probe installed the SRAM receiver on Charlie. Alpha then loaded and replaced the instrument over TDM without another debugger load. Both renders match a separate Cortex-M0 reference. This tests live application takeover on powered proxies. Autonomous cold boot from Alpha, full-width TDM, an interrupt-driven scheduler and strict timing remain open.

## Reproduce offline

From labs/audio-buffers/r280 or the staged folder, run `bash check.sh | diff -u evidence.txt -` with pipefail. Requires GNU Arm 12.2.1, host GCC, Python 3 and Unicorn in the DSP-VM tools path. The script verifies pins, replays all six physical records, rebuilds only these paired images and checks 64 captured PCM blocks via R237. No device access. Build directory is disposable. Import run.c, build.sh and R281's receiver.h, build/catalog.h and pulse0/1.bin together for this fixed layout. first.c is the original release-tail experiment. Use reference.py and the JSON files for regression. Do not rerun capture.py, routes.py or continuity.py after release. These document the expired reservation only.

Pinned inputs under /mnt/data/Firmware with manifest digests in pins. R271 257039c4 provided the UID-bound SWD protocol, core save and scratch layout. R281 f8be46cf supplied the M0+ receiver and two R234/R213 Pulse images. R237 103e53d1 provides the typed local replay via R206/R207. The physical 32-bit profile uses the same block placement principle, with its own compact framing. It does not carry the full 16-slot R237 packet. Plan 603a5a2, architecture 3a51b72. PIO based on Audio Buffers R120 lead/follow and earlier R02/R37/R42 block ordering. The old YD routes and flash updater do not apply here.

## Physical path and evidence

R271 and R281 released first. Current serial, retained EP0 UID over SWD, chip and CPU matched P2 GP6/7 Alpha A1257247063E2178 RP2350B M33 at 5-1, P4 GP28/29 Charlie 50447350C057631C RP2040 M0+ at 3-1. Probe 50444668805F701C at 7-1. Before enabling clocks, only weak pulls with output disabled. Alpha input enabled gave lingering highs (continuity.txt). Disabling its input during pull test gave exactly one Charlie high in GP4,5,8,9 order with low baseline and finish (noie.txt). All pad values restored. No inferred local SWD net.

One 48 kHz frame = one 32-bit word per direction. Alpha 144 MHz PIO1 SM0 divider 31.25, three cycles per bit, GP8 1.536 MHz and GP9 high on first bit. GP4 Alpha sends a 16-bit absolute frame tag then a 16-bit message slot. GP5 Charlie returns the tag then PCM16. Independent writers. Epoch and boundaries fixed by schedule. The tag and expected slot index must agree. Value markers 1/2/3 are echoed in the top two tag bits by XOR on the velocity frame. This tests small ordered values, not arbitrary parameter banks. Charlie 125 MHz PIO1 SM0 follows sync and bit clock. A and C core 0 poll, no device service calls inside the instrument. A DMA0 DREQ12 reads PIO1 RX0 into a 32-word SRAM ring. DMA completion raw IRQ bit sampled as 1 then cleared. Interrupt delivery masked. No active ISR latency measurement.

Probe wrote and read back both SRAM images and restored the original 4 KiB scratch and core registers afterwards. Charlie was released first. Alpha delayed clock launch 150 ms after resume. Both debug enables cleared and probe routes detached before timed playback. No UART, USB, SWD or other worker transport during exchange. Results read after the autonomous run. The existing firmware was never erased or programmed. Neither bench speakers nor microphones used.

## Four clean runs

main1…4.json are separate physical takes. Each contains Alpha's actual signed samples for both instruments, respectively attack, retrigger, note-off and Panic. Each excerpt spans 256 samples. The page loops one with a short fade. Panic silences 224 frames before the next note begins. main1…4.txt record probe and host timing. replay checks 2,048 retained samples exactly and two rolling 32-bit sums per run against Unicorn. The sums cover every returned sample following the three preload words. They are regression checks, not collision-free proof of every unsaved sample. Last three generated samples are outside capture.

- Each run 32,768 frames, Alpha 682,667–682,668 µs, Charlie first receive to final service 682,677–682,678 µs. Four separate runs total 2.731 s. No long soak. Timers resolve microseconds. A's end-of-stream TXSTALL bit was set after finite feeding, with complete DMA, no observed midstream tag slips and matching checksums. C FDEBUG zero. 32,765 checked return tags per run, zero mismatches. No inferred sub-frame jitter bound.
- Blocks start at frame 832 within each half. Frame 0 of each block carries MIDI status and key, frame 1 velocity and value. PB receives the first frame stamp. One voice, one event maximum per block, 32 frames. Phrase repeats each 2,048 frames. Note 60 velocity 99, retrigger 64 at +512, release +1024, note 64 at +1536, CC123 Panic +1824. Wrapper gates off on release and resets Pulse on Panic. try1.json initially showed a release tail continuing until the next attack. first.c checksums split three frames earlier than the final profile.
- Output starts one block plus three FIFO frames later, **35 frames (729.17 µs)** with zero observed whole-frame variation. First nonzero samples land at 51 and 41 frames due to different attacks. No observed dropouts outside planned mute. Value tag and reference mismatches fail replay. A counts tag errors with first index and word, C aborts on unexpected frame, unverified data never executes. No deliberate electrical clock fault.
- Charlie rendered 972 blocks per run, total 20,115–20,139 µs inside the gated call bracket (about 2.95% of elapsed), maximum 24 µs including timer resolution. Both polling cores occupy their full service intervals. No IRQ, other-core or WCET headroom claim.

## Loading and replacement

At frames 0 and 16,384, mute and begin a 792-byte transfer, one byte per frame, 48,000 B/s. Seal at offset 792, independent Alpha grant at 800, first note at 832, first returned block at 867. Each physical half used its own full payload. Alpha generated variant 1 by changing byte 356 from 1 to 3. No host intervention. The instrument bank is single-buffered. Tags continued through replacement with 864 scheduled zero samples before the first new output block. Other audio streams were not tested.

| Path | Bootstrap and payload | Observed time |
|---|---|---|
| R281 probe SWD full | 1,360 B cold, 792 B reload | 85.62–86.47 ms cold, 56.27–58.69 ms reload |
| R281 probe UART after SWD | 568 B + 792 B | 118.18–119.72 ms cold, 91.05–91.48 ms reload |
| R280 probe + Alpha | C scratch write and verify 4,096 B including 1,188–1,200 B code/rodata, then 792 B via TDM | C copy/verify 177.38–186.08 ms. First grant 16.669–16.670 ms from first receive. Second grant 358.007–358.008 ms from first receive |

The timed TDM load alone is faster than probe reload. Cold setup also includes Alpha staging, route changes and deliberate wait. C release to A release was 553–567 ms, then 150 ms plus first grant delay. These are different measurement boundaries. No evidence that cold deployment is faster. R281 used sparse writes. R280 replacement leaves the receiver resident and needs no debugger round trip.

fault.json used the same wire with a bit flip, only 64 admitted bytes before the frame deadline and a stale begin injected locally in C's receiver schedule. All three rejection flags set, failed intervals muted, retry reached grant at 80.671 ms and replacement at 358.008 ms. This exercises a scheduled timeout and retry, not automatic recovery from cable removal. A missing direct Alpha SWD route remains untested. R281's missing-worker simulation is separate.

## SRAM audit and handback

Both reserve exactly 4096 B without heap. C base 0x20018000, M0+ only. R281 image +0…791 including executable, constants, step at +356, state +392, signed 32-bit sink +532 and binding +788. No external sample data. Thumb init +25 and port +365. Receiver +1024, final text 1172 B and rodata 28 B, fault build total 1520 B. VTOR +2816, 48 entries with MSP at top and handlers pointing to the SRAM park loop. PRIMASK set, no worker DMA or external handlers. Diagnostics +3456, stack region +3520…4095, observed changed depth 276 B. Alpha base 0x2007f000, image bytes +0, code +800, capture +2304, DMA ring +3328, diagnostics +3456, observed stack depth up to 68 B. DMA source is PIO RX FIFO. No flash-linked dependencies in the worker ELF. Unicorn maps only SRAM for Pulse. This is core 0 execution evidence, not proof of whole-board flash independence. Build regenerates map, ELF and stack reports. Initial captures preceded explicit PIO direction latch cleanup used on the final three runs. All released pads.

Diagnostic words in order are completion, frame count, errors, first index, first word, elapsed µs, two sums (C grant times), FDEBUG, render total, render maximum, raw DMA completion (C rejection bits). See handback.txt for both restored VTORs, NULL TDM pins, watchdog, running C pong, stopped A with ISO mute and zero USB streams and audio/SD enables. Probe idle epoch 702, deselected, OE/pulls/queues/faults zero and bridges disabled. No B/D, card, host or probe firmware changes.

Lab page replay from the existing checkout uses python3 -B host/site.py and PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r280/browser.py http://CONTAINER_IP:8104/. Public gateway requires sign-in.
