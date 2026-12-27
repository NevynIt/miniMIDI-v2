# R230 · Tape speed

How much ready PCM does a 32-frame render require? At 4× prepare for **128 source frames of advance**. The final output starts at most 124 frames ahead, so linear interpolation addresses at most a **126-frame span** including its neighbour. At most 64 frame fetches (384 bytes for folded stereo PCM24). A loop can split the span across its seam. Make both regions addressable. This provider expects a resident view. Streaming callers must stage a contiguous logical view and preserve fractional phase across refills. Only a true sample end should trigger the end policy.

[Play Tape speed](https://ai.dweomyr.it/minimidi/dsp-vm/cursor230.html). Select 48 kHz, +12 semitones, block 750. The read head has just wrapped. At 32 kHz and original pitch that block starts at 16000 + 8000/65536, showing accumulated step rounding.

## Import FW-P17 v1

P11, P12, P14 and L07 can compile pcm.c and pcm.h as C11. Include R204/include (1ce55d19b137), R207 (86442b88bbe4) and R208 (e559e604daeb). See pins for manifest hashes. Add ratio.c for preparation only. Adapts the R12/R14 sampler/player.hpp integer position and fractional cursor with full 16-bit interpolation and R208 saturation. Works on prepared PCM as in R161. No container, file, storage service, instrument or vendor data required. No changes to R202 imports.

* Packed signed little-endian PCM16 or PCM24, width 2 or 3 bytes. Scalar pack/unpack require one valid sample. Internal mono Q15. Decode rounds to nearest with ties toward positive infinity and saturates. Encoding PCM24 pads the low byte with zero. Conversion to Q15 loses low bits. Interleaved stereo select left, right or equal fold after decode. Mono accepts left or fold.
* Set step with ratio230(sourceHz,48000,pitchQ16). Unity pitch 65536, octave up 131072. Inclusive combined ratio ¼–4, zero on rejection. Nearest step can drift by up to 0.367 source frames per second at 48 kHz. Linear interpolation rounds ties upward. No antialias filter. Prefilter externally for quality downsampling.
* Initialize stream230 as in take.c. Supply exact accessible byte extent, positive frame count at most UINT32_MAX/6, integer pos and frac 0–65535. Loop bounds [start,end) permit an intro and up to four wraps per sample. Zero bounds disable looping. Hold final sample for its fractional interval, then silence at EOF. Rebind out to a disjoint exclusive R207 output lease each block. Call pb230 with 48 kHz, 32 frames, no events. Return 32 to publish. Invalid configuration returns zero without writes. See test.c for lease replay. No pending queue or allocation.

## Replay and costs

Run bash build.sh with sibling Firmware packages or set FIRMWARE. Host UBSan exercises every Q15 value, both interpolation directions at all fractions, all 245761 supported steps over two windows, rate, pitch, fold, wrap, end and rejection. verify.cjs compares WASM with 144000 native samples and independently checks 4500 block cursors. golden.sha256 pins three renders in test order, each 48000 little-endian int16 samples then 1500 uint32 position/fraction pairs. Run node browser.cjs for muted checks against the live origin. External sign-in required.

Arm Thumb soft ABI -Os freestanding M0+ / M33 PB object text 552 / 524 B. Stack chain 88 / 80 B. Zero data, BSS or helper imports. Include 40 B stream state on 32-bit Arm, input view backing, 64 B output, caller, leases and interrupts in SRAM planning. Setup object 78 / 56 B and own stack 16 / 8 B before arithmetic helpers listed in evidence.txt. Keep setup outside PB. No target execution, clock or deadline qualification. Recheck final placement and replay shared render and sample import on MCU, desktop and browser before adoption.
