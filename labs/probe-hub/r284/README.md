# R284 · Alpha recovered · Strict timing unqualified

[Compare the three physical traces](https://ai.dweomyr.it/minimidi/probe-hub/#r284). How much of a block is left when one Pulse voice runs with two DMA channels, an IRQ handler and a competing core?

Import idle.json, peer.json and mixed.json alongside report.json and corrected.bin. The older hold schema in report.json applies only to the instruction simulation. Each physical file pins the loaded 4096 bytes including arguments. verify.py reconstructs them and checks each row against the simulation. Rows are ordered by zero-based block index and contain release lateness, processing (PB), optional meter (RR), end relative to due time, IRQ body, digital FNV32, peak and PB fault bit. Timing uses 24-bit core SysTick cycles. IRQ body excludes exception entry/exit and can overlap PB. End includes DMA wait. Host elapsedNs includes SWD polling. Samples are replay values matched by physical block hashes and peaks plus direct last-block readback. Hash equality alone cannot prove sample equality.

| Normal maxima in cycles | Late | PB | RR | End | IRQ body | Forced PB | Forced end |
|---|---:|---:|---:|---:|---:|---:|---:|
| Peer halted |16|2363|291|2721|0|60008|60074|
| Peer traffic |17|2542|306|2920|0|60012|60086|
| Peer + DMA + IRQ |17|2945|313|10250|114|60013|60099|

All 96 deadlines met. Minimum observed slack 35,901 cycles including injection. Block 16 in mixed returned late with hash 2552148677, RR zero. Block 17 PB 2936, RR 308, peak 3100. Three short windows cannot bound contention or interrupt phasing. Keep strict admission off even at exactly 57600 PB cycles. Requalify on changes to clock, layout, service, workload or target. No timing transfer to M0+, browser or full firmware.

## Replay

From the export run `bash check.sh`. Plan 603a5a2, architecture 3a51b72. Pinned R271 257039c4, R275 06699f0b, R276 8155196a and R282 d1620168 manifests in pins. Requires staged siblings, GNU Arm 12.2.1, Python and Unicorn at the shared path. Rebuilds the corrected 4 KiB template, reconstructs the R271 Pulse image, checks M33 symbol offsets and nonoverlap, retains archived pilot metadata and rejects writes into the table or harness on the corrected run. report.json records the two SHA256 values after idle argument insertion. corrected.bin is the template before those arguments. No USB or debug access by check.sh.

The selected reference is the R282 right layer only. Four opening blocks use R282 events and reproduce its right channel exactly. The next 28 each reset one Pulse voice at level 2048 and inject R271 peak case 20 with four attacks. Add the R282 triangle to half the Pulse output, safely in PCM16 range, in 32-bit SRAM words. Check 1024 digital words and each block hash. One optional RR peak scan per block. 48 kHz, 32 frames, nominal 144 MHz, period 96000 cycles, PB budget 57600. The emulator advances its artificial counter by 120 per read to exercise control flow. Block 16 forces a returning PB budget violation, preserves output and defers RR. Normal RR resumes at 17. Fake counts are excluded from physical results. Excess voices, events, over-budget PB and missing time bounds all reject strict admission.

## Physical profile and handback

R275-derived harness at 0x2007f310, 856 bytes Thumb -Os, Pulse region 780 bytes at 0x2007f000. Code, vector table, mutable state, samples, traffic, rows and 512-byte stack fit the arena without separate BSS, heap or external calls. Changed stack depth 240 bytes each run, no proven upper bound. Core 1 halted or running stackless eight-update bursts (77472 peer, 76035 mixed at finish). Mixed adds DMA1 4096 fixed words and DMA0 256 fixed words per block, IRQ10 with 16 reads, 32 services. Other enabled IRQs masked during measurement. R276 USB profile verified separately. No concurrent USB handling, storage, physical audio or full player guarantee.

See history.md for the failed pilot. Never run it. After checking both UIDs including Alpha SRAM UID and installed boot literals, P2 SWD set watchdog scratch0 to R110 cookie 0x41504310 and scratch4 to zero then triggered watchdog reset. DAP faulted on reset and USB re-enumerated 91 to 92. Mode 0 disabled host. R110 completed its internal ROM render silently. No flash changes. See recovery.txt and handback.txt. Probe 7-1 idle epoch 906, Alpha 5-1 responsive and muted, Charlie 3-1 pong. No B/D access.

bench.py and collect.py document the expired reservation only. Faults and timeout select reset instead of returning through invalid context. safety.py tests that policy with callbacks, without inducing another physical fault. A failed reset transport still requires fresh identity and state checks. Offline replay never connects to hardware.

From owner checkout run python3 embed.py then /opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113. Muted Chromium checked 96 rows at 360 and 1280 px.
