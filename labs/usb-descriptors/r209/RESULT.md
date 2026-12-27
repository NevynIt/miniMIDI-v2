# R209 · FW-HAL-COMM · usb-descriptors

Can independent MIDI windows and bidirectional byte buffers share a nonblocking publication discipline? Functional pass for MC_VERSION 1 against FW_VERSION 1 and FW_FIXTURE_VERSION 1. Import include/mm_comm.h and comm.c with R204 include/fw.h. See README.md and staged REVISION. No other firmware or released player changed.

Run bash check.sh in this folder. actions.txt drives demo.c on PC and WASM. diff -u golden.csv reports the first differing row. Fields are action, result, generation, MIDI RX/TX depths, byte RX/TX depths, partial size, frame or byte count and three payload words. MIDI input words encode cable/status/a/b from most significant byte. Output uses the USB header instead of cable. The 24 rows cover BUSY on send five, ordered two-cable read, retry, TX, partial line, response, disconnect and fresh empty queues. No difference. A separate R204 runner replays frames 0,31,32,63 plus an empty window through PB → callable → RR. The callback sequence is test plumbing only. The actual provider does not synchronously call any consumer.

Native assertions and ASan/UBSan cover all 16 cables, 44.1/48 kHz, malformed CIN and padding, queue and destination limits, stale clocks, 32-bit frame rollover, empty and full windows, reply buffers, truncation refusal, line recovery and disconnect. The threaded fixture passes 100000 ordered windows across cursor wrap. Busy loops occur only in that stress harness. Browser checks replay pressure, order and CDC without equipment. The public route redirects to Access, verified on the serving origin and portable file.

| Entry | Max work per invocation |
|---|---|
| MIDI put/get | 32 frames, 0–16 events, one validation and one copy pass on put, one copy on get. No voices. |
| USB RX/TX | RX decodes ≤16 then calls put once. TX reserves once and emits ≤16. |
| Raw byte put/get | One frame ≤64 bytes. Four slots per direction per protocol. |
| Line feed | ≤64 input iterations, ≤64 puts with ≤127 bytes copied total including one carried 63-byte prefix. Stop at first refusal. |
| Reset | Two direction iterations with no payload traversal. Quiescent owner only. |

GCC 12.2 -Os -ffreestanding, Linux x86_64 SysV and Arm Thumb soft-float AAPCS Cortex-M0+ / M33. No unresolved object calls. Sizes below in bytes. Inclusive stack sums conservative GCC .su own-frame figures over the longest disassembled call chain USB RX → MIDI put → validation. Separate feed chain includes byte put and its largest helper. Excludes caller, runtime/interrupt frames and scheduling. See evidence.txt for every own-frame figure, compiler identities, target hashes and measured PC time. WASM32 Clang -Oz single-thread trace only.

| Provider object | text incl. constants | data / BSS | USB RX own / inclusive | feed own / inclusive |
|---|---:|---:|---:|---:|
| x86_64 |2471|0 / 0|176 / 224|56 / 88|
| M0+ |1628|0 / 0|152 / 224|40 / 104|
| M33 |1596|0 / 0|152 / 224|48 / 96|

No heap. Caller owns 1320 bytes per link, 80 per line adapter, 88 per window and 68 per byte frame in tested host layout. Stage all comm.o text, literals, link state, caller packets, copies and stack in SRAM for a future PB candidate. No linked placement, IRQ or contention audit here. Benchmark measures 100000 full 16-event and 64-byte echo pairs using host monotonic time, including assertions. Host frequency uncontrolled. No emulator counts, physical clock, IRQ, bus, DMA or peer-core bound. No WCET or strict service admission. Q03/Q04 still need linked placement, actual adapters, reset and sustained deadline tests. Downstream registry, console and routing consumers must retain generation, direction, cable, event order and bounded retry under pressure. No USB enumeration or physical performance claim.
