# R250 · Second wind

[Play three plucks](https://ai.dweomyr.it/minimidi/dsp-vm/echo250.html). At block 600 the echo grows from 150 to 300 ms. Compare with steady delay, then try two opposed chorus taps or one swept flanger tap. Each replay starts empty and the preview ends at one second.

## Import FW-P14 v1 for P15

Compile delay.c and delay.h with R207 memory.c (86442b88bbe4) for setup, R230 pcm.c (6cad0aa59f91) for linear230, R208 numeric208.h (e559e604daeb), and R204/include (1ce55d19b137). Exact manifests in pins. Use section GC. Following R02 frame accounting, R15 history separation and R159's bounded processing model, history is private and resident. No PSRAM, paging, clock service or file callbacks.

- Zero delay250. Call bind250 once with an internal SRAM R207 arena and a power of two from 1 through 512 cells. Reservation zeroes 32–16384 mono samples. Supply 32-sample Q15 input and exclusive output separate from history. Keep ring, previous taps, head and started private after binding.
- Set base in Q16 samples, minimum 65536. Base plus whole-sample depth must fit the ring. At 48 kHz maximum delay is 341⅓ ms. Echo ignores modulation. Flanger adds a triangle from zero toward depth. Chorus averages this tap with its complement. Phase step is cycles/sample × 2^32, capped at half a cycle per sample. Read before write permits the full ring delay. R230 interpolates next older samples across wrap.
- Call pb250 with 48 kHz, 32 frames and zero events. Publish only on return 32. Invalid parameters return zero before mutation. Mode, base or depth edits crossfade old to new over one block, including the feedback signal. Rate edits keep phase. Wet 0–32768 blends dry to fully wet. Signed feedback ±32000 Q15 truncates toward zero to avoid stuck tails. Abrupt gain edits can click. Dry still records history. Pass silence to drain tails.
- At most four tap evaluations per sample during transition, each reading at most two samples. One write per frame. No heap, events or queues. History and phase advance without allocation.

## Replay

Run bash build.sh with sibling Firmware packages, GNU Arm, Node, emsdk and Unicorn 2.1.4 (local R132 fallback). Host UBSan checks 16 full wraps to silence, negative feedback, split fractional impulse, exact chorus/flange taps, 32 crossfade values, retained history, bounds and dry output. golden.sha256 pins a 32-sample fixture then six takes (echo, chorus, flange, steady before change), each 48000 int16 samples and 1500 rows of three uint32 values (start head, phase, base in samples), little endian. Node checks samples and independent cursor predictions. Run node browser.cjs for muted checks against the hosted origin. External sign-in required.

Arm Thumb soft ABI -Os, function/data sections and GC. M0+ / M33 provider text 670 / 628 B, zero provider data/BSS. Linked baseline text including interpolation and fixture constants 736 / 704 B. State 56 B and maximum history 32768 B, plus two 64 B windows and static stack chains 96 / 80 B before caller and interrupts. The maps and ELFs under out place all reachable PB work in SRAM. trace.py maps only 64 KiB at 0x20000000 on M0 and M33 models and checks all observed accesses and exact PCM during a wrapped fractional chorus crossfade. No physical timing or strict admission. Recheck final placement, impulse, bypass and tail replay on adopting MCU, desktop and browser builds. Existing players unchanged.
