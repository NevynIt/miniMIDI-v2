# R219 · FW-HAL-AUDIO v1 · Audio Buffers

[Inspect the stereo trace](https://ai.dweomyr.it/minimidi/audio-buffers/#r219). Does a missing write on one lane disturb the other across wrap? No, in the synthetic endpoint. Silent digital test only.

## Import

From labs/audio-buffers/r219 at the staged REVISION use audio.c and audio.h with R207 memory.c/h (86442b88), R206 clock.c/h (f5dd8a61) and R204 include/fw.h (1ce55d19). Compile C11 with these include paths. See replay.c for a complete client. The pins file locks all three staged manifests. Plan 603a5a2, architecture 3a51b72, inventory 06. Reuses R02/R21 two-block preparation, R97 silence fallback and R122 stereo isolation checks. Lead counts directly from publication, excluding any transport hop or packet delay.

One scheduler owns each lane descriptor and its track advancement. Give each channel a distinct fresh R207 track. Bind once with lead 0…min(31,F). Begin each lane with the same R206 snapshot before processing. A busy advance leaves that lane unchanged. Retry only the failed lane or skip to the next tick. Epoch or rate changes require fresh binding. A successful begin expires previous sink access. Forward jumps discard skipped readiness.

Use audio_put for a complete 32-sample PCM16 source block targeting now + lead. Only one successful publication per step. Consume now once using audio_get or audio_pull (64 interleaved LR values plus two results). Use disjoint input, output and ring storage. At zero lead write before reading. PRIME means startup, MISS means no publication, BUSY means lease contention. Each produces 32 zeros on the affected sink only. A busy producer publishes nothing. Invalid calls leave output unchanged. Pair pull rejects unsynchronized or already consumed lanes. Separate source and sink lanes may bracket a PB job. Keep all device servicing outside PB. This model performs memory copies only, with no callbacks or device imports. Serialize descriptor use and allow other CPU views only through R207 leases.

## Acceptance

Run `bash check.sh pc` here with GCC and sanitizers or `bash check.sh` for additional Clang wasm32 bulk-memory, Node and Arm GCC checks. FIRMWARE defaults to /mnt/data/Firmware. Compare stdout to evidence.txt. From the lab run `python3 -B host/site.py` with existing site assets then `PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python r219/browser.py http://$(hostname -I | awk '{print $1}'):8104/`.

Three runs start at block 6 with eight cells per lane and F=2. Every one of 3,840 output values is checked against an independent index formula including PCM extrema. Golden rows give mode (0 immediate, 1 lead two, 2 lead two with faults), step, left/right status (0 ready, 1 prime, 2 miss), first/last ramp and impulse peak. Left contention at 8 and right omission at 11 yield isolated misses at 10 and 13. Also test duplicate operations, invalid lead, pair skew, busy sink, epoch rejection and 32-step stale expiry at 44.1 kHz.

Per lane each begin calls one advance (normally 32 clears, at most 32N on stall), put/get each attempt one lease and copy or clear at most 32 samples. Pull uses two gets plus 64 stores. No heap, voices, event queue or retries. Arm GCC 12.2.1 Thumb -Os object text 706/652 B M0+/M33, zero data/BSS. Own stack and object hashes in evidence.txt. Pull plus get accounts for 144/128 B before dependencies. R207, memset, atomic helpers, code, stacks and track storage need SRAM and linkage audit. No target cycles, WCET, DMA coherency, packet conversion or hardware qualification. E06, Q04, Q05 and G01 should replay both faults and clean digital parity before physical timing tests.
