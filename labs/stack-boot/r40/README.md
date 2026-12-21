# R40 · UART update and rollback on YD B

[Live recording](https://ai.dweomyr.it/minimidi/stack-boot/r40.html) · [SWD rescue](results/rescue.txt) · [Five attempts and handback](results/trial.txt) · [Indexed candidate](results/index.json)

One resident installation handled five consecutive attempts on the physical YD-RP2040. All candidate data travelled from the PC through the Zero probe’s UART bridge to B GP1, with replies on GP0. No target USB data, I²C or TDM. **No SWD intervention between attempts.** The first four returned to version 1. Version 2 passed its startup check, ran the new note mapping and stayed selected after another reset.

| Attempt | Received | Transfer ms | First complete boot reply ms | Outcome |
|---|---:|---:|---:|---|
| Stop sending after five pages | 1,280 B | 389.99 | 1,584.55 | v1 after inactivity |
| Flip one bit on page 5 | 4,096 B | 814.98 | 49.45 | SHA-256 mismatch, v1 |
| Withhold valid activation | 4,096 B | 813.58 | 1,575.33 | Verified bytes alone leave v1 active |
| Stall at candidate entry | 4,096 B | 814.67 | 910.65 | Watchdog expired, v1, no retry loop |
| Authorize healthy trial | 4,096 B | 813.85 | 61.77 | v2 confirmed, v2 again 49.58 ms after reset |

These are single observations from the host monotonic clock. Transfer starts before BEGIN and includes erase, hex expansion at 115200 8N1, page replies, C checks and any injected duplicates. Boot timing starts after the last reply for the first three rows and before the activation request for the final two. Polling begins after 1,510 ms for the 1,500 ms inactivity cases and 45 ms otherwise, with 60 ms reads. These are observed response times including polling. The runner stopped sending pages, without unplugging anything or cutting power. The failed boot uses the identical v2 executable with its stall argument set.

## What was installed

One resident executable, one shared ABI and two versions of [the same small native app](voice.c). Both return pitch values from a 128 × 14 table. The app enters with a service function and fault flag. It calls back with its version, note and tenths of Hz. The service supplies the next key. Note 60 returned 130.8 Hz on v1 and 65.4 Hz on v2. Notes 69 and 72 were also checked. No audio generated. The watchdog is enabled for 800 ms. The candidate must return the expected version and first pitch before confirmation.

B reported strap 2, flash UID `50447350C057631C` and JEDEC `684018` via SWD (capacity byte 0x18 indicates 16 MiB). The resident repeats identity and part checks before serving requests. This trial uses only the first 12 sectors, within both the SDK profile and Probe Hub's 2 MiB programming limit. Capacity beyond this span was not write-tested.

| Flash offset | Allocation | Use |
|---|---:|---|
| 0x0000 | 32 KiB | Boot and resident, 13,660 B load, 1,996 B BSS, 8 KiB configured stack |
| 0x8000 | 4 KiB | Immutable v1, Thumb entry 0x10008001 |
| 0x9000 | 4 KiB | Staging and v2, Thumb entry 0x10009001 |
| 0xa000 | 8 KiB | Eight append-only records, no recycling |

The resident programs single 256-byte pages from SRAM with interrupts masked and core 1 unused. It reads back each page. Records have separate pages filled with 0x40 (open), 0x11 (arm, or 0x22 for stall injection), 0x44 (attempt spent before jump), 0x88 (confirmed). Erased pages are 0xff. Only a complete matching marker counts. The last record governs boot. The original slot and candidate must match their respective pinned SHA-256 digests. An unconfirmed spent trial falls back without help. A confirmed v2 refuses another update. Exhausting the eight attempts requires maintenance.

**Scope.** This is a bounded trial, not a complete release loader. The authorization boundary is a trusted probe operator, explicit live claim, exact target and image allowlist plus a separate digest-bound activation request. It does not authenticate a malicious serial sender. No signing keys, arbitrary package loading, downgrade policy, post-confirmation crash recovery, power-cut qualification, simultaneous playback or RP2350 validation. Do not ship the fault injection command. A full build must budget two complete application slots and resident services against the measured flash layout.

## R41 and R42 handoff

Use [results/voice2.bin](results/voice2.bin) exactly, including padding. **Do not flash this file at offset zero.** [protocol.py](protocol.py) exports OFFER, DIGEST, IMAGE and PAGES and verifies the [index](results/index.json). Each slot has 3,628 executable and table bytes padded to 4,096 with 0xff. The index lists 16 SHA-256 hashes in zero-based page order. The v2 full-sector digest is `483193d67c806e0e281377d9d5ca9012a8fdded3794db3ddb6ca2a0089cf42da`.

* Keep the slot addresses and service ABI. Adapt the transport around [resident.cpp](resident.cpp) and recheck the resident size. R41 can reassemble one page over I²C. R42 can segment it across dedicated TDM lanes. Allow time for flash stalls, separate control traffic and issue receipts only after readback. Neither transport has been tested here.
* Check RP2040, B, UID, JEDEC, ABI 1, version 2, size and digest before erase. The UART reference uses ASCII lines terminated by LF. Send OFFER, then P + one lowercase hex index + 512 hex characters. Expect READY, ACK and finally VERIFIED. Same-page duplicates before completion return DUP, conflicting repeats CONFLICT, gaps ORDER. Restart from zero after timeout. A valid separate ACTIVATE plus space and DIGEST arms one attempt. Require a fresh operator decision outside script control in R44.
* Query STATUS and N3c, N45, N48. Preserve C as the independent witness, UID `5044187858B16B0C`. Send ? on its probe UART before, during and after transfers. Collect full role replies and compare SWD boot count, moving heartbeat and original image before and after. Here C answered 12 times and stayed on boot 185. C did not receive UART candidate traffic. Rejection by shared-bus peers still needs testing.
* SWD recovery on an assigned bench only. Verify profile, slot registry, operator absence, full identities, pins and power first. [session.py](session.py) uses R29’s scoped guard and Probe Hub’s RP2040 agent. The rescue phase reads JEDEC via [geometry.c](geometry.c), resets B, then reinstalls the known silent probe-hub-workbench.uf2 on slot 2 with UID checks inside each write and complete readback. Verify the fresh heartbeat and idle pins. The trial programs build/bootstrap.bin once and restores the same silent image in cleanup. If interrupted, recheck ownership and actual UID before using the same B-only program routine with SILENT. A failed runtime preflight needs manual SWD inspection. Never bypass identity checks. The archived runner is gated to the closed R40 claim.

## Reproduce offline

From this directory run `bash check.sh` with the Pico SDK including mbedTLS, GNU Arm, Ninja, CMake and Python. It rebuilds both programs, verifies the candidate and page index, checks transcript outcomes, timings, pitches, journal and witness against [cases.json](results/cases.json). It never opens a device. Serve with `python3 -B ../r28/serve.py` on port 8102 and run `/opt/browser-venv/bin/python -B test_web.py`. Only the case summaries and static page assets are served.

## Setup failures and release

Three earlier setup runs each restored and verified the original image before retrying. [First](results/first.txt) had no initial STATUS reply, so the runner added line synchronization. [Second](results/witness-fix.txt) exposed a missing device argument in the host witness parser. [Third](results/reset-byte.txt) treated a reset NUL as a boot report. The final runner logs and strips leading NUL bytes only during reset polling and requires the complete expected identity and state. Four bootstrap writes total including the final five-case run.

At 17:57:52 UTC on 20 December 2026 A/B/C were back on silent 01604f693d9d with 49,152 flash bytes checked per board, advancing heartbeats, GP18–20 and PIO idle. Six C mounts. Probe E6625887D3712437 deselected, bridges off, epoch 3899. Cumulative UART errors went from 2/19/16 to 2/27/16, with eight observed B reset NULs across runs. Overflows unchanged at 1/0/0. No sound, microphone, user media, wiring, power or unprobed board changes.
