# R251 · Pressure points · FW-P16 v1

[Play the hosted riff](https://ai.dweomyr.it/minimidi/dsp-vm/level251.html). Can one fixed-size insert support modulation, nonlinear transfer and bounded dynamics? Switch from dry to processed at block 750. The compressor takes the peak from 31634 to 20000 even during attack.

## Firmware import

Compile level.c with level.h and R227 mod.c. Include R204/include, R207, R208 and R227. The pins file locks their staged manifests respectively at 1ce55d19b137, 86442b88bbe4, e559e604daeb and 26dfbc302a27. R208 supplies the R159 Fixed16 arithmetic. R227 supplies signed-square and per-sample slew. The demo generates its own triangle carrier and riff. There is no dependency on a rack, voice allocator or graph.

Use one zeroed level251 per mono insert. Bind 32 signed PCM16 samples each for input and output and a synchronous bipolar Q15 carrier for tremolo or ring. Set mode before calling pb251 with a 48 kHz R204 block, zero events. Returns 32 or rejects before writing with zero. Update controls between blocks. Reduction freezes outside COMP251. Clear it to start fresh. No heap, voices, queues or variable-length loops.

- Tremolo maps carrier to 0…32767. Ring multiplies directly. Q15 products round ties up and saturate.
- Shape multiplies by saturated magnitude. Drive hard clips four times the input. Neither is oversampled, so high notes can alias.
- Compression targets floor(max(0, |input| − 8192) × 21846 / 32768) Q15 reduction. Positive attack and release are maximum reduction steps per sample. With 512 and 16, a sustained −32768 reaches half gain in 32 frames and a return to 8192 restores unity in 1024. The independent ±20000 sample clamp acts immediately. This makes no intersample peak guarantee.

## Acceptance

Run bash build.sh with staged siblings under /mnt/data/Firmware (override FIRMWARE). Requires GCC, Arm GCC, Unicorn 2.1.4, emcc and Node. Run node browser.cjs with Playwright for muted hosted checks, optionally passing an alternate origin ending in slash.

Native UBSan checks all 65536 inputs per mode, cycling three carrier levels, exact static curves, dynamic ceiling, attack and release trajectories, silence and invalid configs. golden.sha256 pins five fixture blocks then ten dry/processed takes each with 96000 PCM16 samples and 3000 triples of int32 input peak, processed peak and end reduction. WASM matches every take and trace byte.

| 32-frame replay including wrapper | M0+ binary on M0 model | M33 |
|---|---:|---:|
| Tremolo |848|682|
| Ring |913|842|
| Shape |773|696|
| Drive |729|674|
| Compression |1876|1481|

Unicorn instruction counts for fixture.c only. No clock model, physical timing, WCET or deployment admission. Replay on both targets and WASM when changing the provider. Keep all code, R227 callees, block, windows, descriptor and stack in SRAM per ram.ld. Arm -Os with jump tables disabled avoids a Thumb runtime dispatch helper. Object text is 328/316 bytes with zero data/BSS, plus 20 bytes per Arm descriptor and 64 per window. See evidence.txt for linked sizes, observed stack including calls and binary hashes.
