# R237 · FW-E06 v1 · Audio Buffers

[Compare the deliveries](https://ai.dweomyr.it/minimidi/audio-buffers/#r237). Can receiver-local PCM, ordered MIDI and a versioned bank stay aligned when service time shifts? Yes inside the prepared window. A late copy is discarded. The sender continues independently.

## Consumer contract for G02 and Q08

Import link.c and link.h from labs/audio-buffers/r237 at staged REVISION. Compile C11 with R207 memory.c/h (86442b88), R206 clock.c/h (f5dd8a61) and R204 include/fw.h (1ce55d19). The worked caller replay.c additionally links R219 audio.c/h (fdc65945) for the local output. pins locks the staged SHA256SUMS files. Plan 603a5a2, architecture 3a51b72 chapter 02.

Use separate, nonaliasing storage. One writer owns one virtual lane. One receiver instance per channel per peer owns a fresh R207 track exclusively. Initialize with channel 0…255 and fixed lead 0…3 within track future capacity. Call e06_begin once per increasing R206 tick. Reinitialize with fresh storage on epoch change. Encode from the sender tick, deliver the wire bytes by value, and call e06_receive before e06_take for same-block delivery. Use the same path for producer-local monitoring. No pointer crosses the wire.

One cooperative owner serializes begin, receive and take. Only expose completed take outputs to consumers. The PCM lease alone does not publish control metadata to another core. Pending controls use four absolute-tagged cells. Target equals source block plus lead. Arrival may be out of order within current through min(3,F) ahead. First accepted copy wins. Earlier packets require caller retention or drop. After take the current block is closed. A gap yields silent PCM, empty MIDI and no bank update (check status, retain previous bank externally). Busy lease leaves the operation uncommitted. Retry only within deadline. No automatic catch-up messages, clock recovery, global wait or peer acknowledgement.

## Virtual lane

Adapted R120 slot roles and big-endian order to R02/R21 block timing. R109 and R122 physical results, R143 staging and R185 simulation give context only. This profile differs from R120's 48-frame header. One block occupies 32 frames × 16 slots × 2 bytes at 48 kHz, 12.288 Mbit/s including padding. Read bytes down each slot, high byte first per frame.

| Slot | Payload in order |
|---|---|
| 0 | E6 01 hex, channel u8, lead u8, epoch u64, source block u64 |
| 2 | 32 signed PCM16 samples |
| 10 | count u8 then up to four ordered channel messages of three bytes, unused data byte zero |
| 12 | version u32 and two u32 values effective together |

Unused bytes transmit zero. Complete fixed-size virtual packets assumed, no CRC or physical arbitration. MIDI timing is block-granular.

## Replay

Run `bash check.sh pc` here for GCC sanitizers or `bash check.sh` for additional Clang wasm32, Node and Arm GCC. FIRMWARE defaults to /mnt/data/Firmware. Compare stdout to evidence.txt. From lab root with existing site assets use `python3 -B host/site.py` then `PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r237/browser.py http://$(hostname -I | awk '{print $1}'):8104/`.

Two runs begin at block 2^32−2 with eight-cell tracks and lead two. Golden CSV gives mode, relative target, observed arrival (−1 priming), PCM sample zero, first note, value zero and bank version. Checks cover every output sample, both messages, both words, future PCM placement, simultaneous local version, wrap, malformed count, wrong epoch/channel, duplicate, busy, too early and late. Injected source 4 arrives at 3 for target 6, 7 at 9 for 9, 10 at 13 misses 12. Target 13 recovers. This models service skew using scheduled packet deliveries, without oscillator drift.

No provider heap or globals. Each encode clears 1024 bytes and packs one block. Receive handles one packet and one writer attempt. Take copies 32 samples and one bank/batch. Begin delegates one advance (32N clears worst case). Fixture batches at most two arrivals per tick. Arm GCC 12.2.1 Thumb -Os text 1584/1466 bytes M0+/M33. Own receive stack 104 bytes plus helpers (get 32/20). See evidence for object hashes and own frames. SRAM closure including memset, R207 atomics, arenas and stack, linked WCET, DMA, clock acquisition and physical qualification remain open. No hardware timing claim.
