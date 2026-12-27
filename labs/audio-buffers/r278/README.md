# R278 · FW-Q05 · Physical stereo return

[Inspect both DMA captures](https://ai.dweomyr.it/minimidi/audio-buffers/#r278) · [Results](evidence.txt) · [Handback](handback.txt)

**Pass for the R280 two-slot digital profile.** Two physical 32,768-frame takes produced zero forward or return marker mismatches. The first stereo pair (1, −23206) arrived at receive frame 32 and 64 respectively. Both leads include FIFO priming. No acoustic, I²S or TLV320AIC3101 qualification.

## Import and replay

Use service.c with prepare.py and build.sh from labs/audio-buffers/r278 at staged REVISION. prepare.py takes the exact PIO setup and cleanup from R280 94c52eb1. R271 257039c4 supplies the UID-bound SRAM access and clock profiles. R219 fdc65945 with R206, R207 and R204 supplies the independent host sink. Manifest pins checked by check.sh. Plan 603a5a2, architecture 3a51b72. R02 motivated testing both leads and R122 motivated independent channel markers.

Run `set -o pipefail; bash check.sh | diff -u evidence.txt -` from the stage or round folder with Arm GCC 12.2.1, GCC and Python 3. This rebuilds just these SRAM binaries, checks the physical diagnostic records, compares the retained 256 stereo frames per take to R219 and checks that swapping channels changes the result. Physical scripts document an expired reservation. No hardware commands in replay. In the existing lab checkout use python3 -B host/site.py and PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r278/browser.py http://CONTAINER_IP:8104/ to test the hosted origin.

## Physical path

Alpha RP2350B at 144 MHz drives GP8 BCLK 1.536 MHz, GP9 FS 48 kHz, GP4 data. Charlie RP2040 at 125 MHz returns GP5. Same R280 verified wires, no other outputs. One 32-bit MSB-first word per frame. Upper half is left (frame + 1), lower right (0xa55a + 73 × frame), modulo 65536. Charlie checks every received pair and copies it into a 64-word ring. The read lag is 29 or 61 frames plus three preloaded FIFO words. Alpha DMA0 DREQ12 reads PIO1 RX0 into a 128-byte wrapping ring. The CPU polls the remaining count, refills TX and checks all returns including zero priming. The final lead worth of sent data is outside return capture. Raw little-endian pcm arrays store right then left. No remote pointer. R219 replay converts channel order explicitly.

| Lead | Alpha elapsed | Alpha peak frame / block cycles | Charlie peak frame / block cycles |
|---|---|---|---|
| 32 frames, 666.67 µs | 682667 µs | 34 / 1046 | 62 / 1984 |
| 64 frames, 1333.33 µs | 682667 µs | 38 / 1120 | 62 / 1984 |

SysTick brackets start after readiness polling and end after marker validation and progress update. Block costs sum 32 brackets. Peak active service 7.78 µs on Alpha and 15.87 µs on Charlie per 666.67 µs block. Frame maxima 0.264 and 0.496 µs against 20.83 µs. No observed deadline loss. Excludes polling wait, statistics bookkeeping and setup. The polling cores are occupied throughout. Interrupts masked, no WCET or sustained-load claim. Charlie elapsed 682656 µs from first RX. Alpha TXSTALL latched at finite stream exhaustion as in R280, DMA completed and no in-stream alignment slips observed.

lead1/2.json contain first 128 block sums, first 256 Alpha stereo pairs and full-run diagnostics. diag fields are completion, frame count, errors, first bad index and word, elapsed µs, maximum frame and block cycles, PIO debug flags, accumulated cycles, lead blocks and raw DMA completion bit. Each board used 4096 bytes of temporary SRAM including code, data and stack. Observed changed stack depth 68/64 bytes A/C. No heap. See generated build maps. The SRAM loop uses no firmware calls.

## Release

Previous R284 recovery left Alpha R110 mode 0. First attempt stopped on R280's older heap marker. Charlie's 1.5 s no-clock timeout and verified restoration are recorded in timeout.txt. Verified both current mode markers against R284 and checked both targets before paired starts. Firmware unchanged. No reset, flash write, host, SD, microphone, speaker or probe change. After each completion verified SRAM park PC and restored scratch and register context. Both SWD serial matches, Alpha stopped and muted, Charlie USB pong, probe deselected and quiet epoch 977. See handback.txt.
