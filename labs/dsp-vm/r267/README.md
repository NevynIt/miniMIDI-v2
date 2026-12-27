# R267 · Touch into tone · FW-P20 v1

[Play the trace](https://ai.dweomyr.it/minimidi/dsp-vm/mix267.html). Select block 187 and toggle Broken. Velocity falls from 40 to zero and the outgoing PCM peak and CC74 disappear together. The original C example uses synthetic note events and oscillator input.

## Import a native extension

Compile mixed.c and scale.c with mixed.h, R204/include and R207. Use one zeroed mix267 per instance. Assign gain 0…256 and fill input.pcm with 32 signed mono samples. Call mix_pb267 as fw_pb with 48 kHz, 32 frames and zero or one ordered short event. Return 32 publishes output.pcm, peak and one meter event. On zero discard outputs. No scheduler, heap, queue or device calls. This reference omits the optional request service.

Channel 1 Note On latches velocity, Note Off closes the gate for any key, and other messages leave the latch alone. Each signed sample is multiplied by gain × velocity / 32768 with truncation toward zero. The only imported helper scale267 processes exactly 32 samples and returns absolute peak. CC74 is peak divided by 256, truncated. This is a per-block internal meter. Rate-limit before routing to a physical MIDI port. Hard transitions can click.

## Linking and replay

Run bash build.sh with /mnt/data/Firmware siblings or FIRMWARE override. Requires GCC, Arm GNU 12.2.1, Python Unicorn 2.1.4, emcc and Node. Run node browser.cjs with Playwright for muted hosted checks. An alternate Labs base URL may be supplied. The browser executes precompiled WASM. C editing, target compilation and linking require the offline backend. No browser Arm compiler or Faust adapter is provided.

pins locks R204 1ce55d19b137, R207 86442b88bbe4, R234 0f82d7eb67d4 and R252 6dde7bdef525. Following the R17 and R35 restricted module approach, check.py uses R234 resolve and fix for one Thumb BL and compares every byte with GNU ld. The R234 Pulse package entry stays unchanged. Use out/cortex-m33-20001000.json and its .bin or the corresponding M0+ and 20018000 pairs. Copy bytes to the declared base, pass context and borrowed block in r0 and r1 and call the odd entry. No global mutable state. The helper moves with the entry, so the relative branch bytes are identical across placements.

| Arm build | Text | Data/BSS | PB + helper stack | Max observed instructions | Conditional cap |
|---|---:|---:|---:|---:|---:|
| M0+ on M0 model |196|0|16 + 16|584|2944|
| M33 |184|0|16 + 12|440|2368|

Both placements interleave two independent 136-byte contexts at base +1024 and +1280. Each run borrows a 24-byte block and up to 3 event bytes. The harness allows 64 stack bytes. Keep all of this in SRAM. Caller and interrupt margins are separate. R252 decode and graph use a local two-entry profile and normalize BLT/BCS to equivalent two-successor edges for traversal only. The only loop advances two bytes per sample to 64 on M0+, or advances a halfword pointer to the last sample on M33. Cutting its 31 back edges leaves an acyclic graph with one direct call. Reachable instructions × 32 bounds this reviewed profile assuming valid inputs and stack returns. Unknown indirect call test fails closed. Re-audit changed bytes. No physical cycles, clock assumption or strict deadline qualification.

Golden stream starts with 16 alternating records containing pre-state, three event bytes, count and post-state. Each Arm replay matches full native state including rejection of oversized batches and malformed data. Next come four one-second native renders, each followed by 1500 velocity, gain, peak and CC74 tuples of unsigned 16-bit words. WASM matches every byte. Repeat these checks on both Arm profiles and the browser before adopting changes.
