# R41 · Studio-scale update on YD B

[Candidate bytes](results/candidate.bin) · [Index](results/index.json) · [Hardware transcript](results/large.txt) · [4 KiB control](../README.md)

## Physical result · 20 December 2026

| Operation on YD B | Host elapsed | Evidence |
|---|---:|---|
| First 352 sectors | 178,813.71 ms | 1,441,792 bytes acknowledged |
| B reset | 62.29 ms | Original app answered. Direct sector 352 denied. |
| Prefix check after host reconnect | 1,506.87 ms | Resumed at 352 |
| Last four sectors | 2,043.74 ms | All 356 sectors acknowledged |
| Whole-image checks | 1,542.75 / 1,542.63 ms | Verified before each authorization |
| Deliberate trial stall | 2,997.75 ms | Original v1 reported ROLLBACK_WDT |
| Second trial | 1,677.21 ms | Confirmed sampler |
| Confirmed reset | 1,686.47 ms | Both digital checks repeated. New offer locked. |

The two data segments total 180.85745 s including host commands, 90 ms waits, flash writes, receipts and interleaved C checks. Boot timing ends at the first successful status reply, including polling. C returned its identity 30 times. Its three refused update requests are separate.

After the planned B reset and denied write, the host command exited with status 143. The log restarts elapsed time at RECONNECT. A’s UART overflow counter rose from 1 to 13 across this break. The operator closed the previous A bridge under the exclusive lock, reopened it and checked all three identities. No SWD access or reload was needed to finish the transfer. The earlier prefix request may have been delivered before disconnect. Only the acknowledged check after reconnect is timed. Transfer totals exclude the host outage, reset, deliberately denied write and digest requests. There were 356 ACKs, zero automatic data retries and one deliberate extra 4,096-byte sector 352 payload rejected in 506.99 ms before the authorized resend. B received 1,462,272 payload bytes in 357 requests for 1,458,176 unique bytes. The separate rejected C test also sent one sector. Missed status polls during reboot are not retransmissions. The deliberate failure was the first trial, followed by the healthy trial and a confirmed reboot. No post-confirmation failure was injected.

## Handoff for R42 and R44

Use the binary as a single **slot image**, never a UF2 or raw flash-at-zero image. The size is **1,458,176 bytes** against the 1,455,140-byte R08 RP2040 Studio reference at 68a258c, a difference of 3,036 bytes (+0.21%). This application is a dedicated digital sampler. It exercises Cortex-M0+ startup, internal RAM, its own watchdog and I²C service, an 88-key PCM bank, four-voice rendering and actual application confirmation. It does not contain Studio’s USB services, storage stack or editor.

The index pins SHA-256 `83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934` and lists 356 consecutive 4,096-byte sector hashes. Preserve all bytes including the short alignment gap. The first 16 KiB hold the 7,724-byte SDK application and alignment space. The remaining 1,441,792 bytes are original audio data. Each key from MIDI 21 to 108 has 8,192 mono signed little-endian 16-bit samples at 48 kHz. A stores the linked application in its data area and generates the PCM using [the same integer synthesis code](bank.hpp) as the offline packer. All bank bytes are transferred, never generated on B. In a release, replace A’s deterministic source with the indexed file reader.

| Offset on B | Use |
|---|---|
| 0x0000–0x7fff | Resident loader. Verifies the slot digest immediately before launching. |
| 0x8000–0x8fff | Original native R40 v1 application. The loader requires its correct note 60 mapping before serving as fallback. |
| 0xa000–0xbfff | Trial journal. Erased before the test. Six 256-byte pages used. |
| 0x10000–0x173fff | New linked image, ending before the 0x1f0000 maintenance boundary in the first 2 MiB. |
| 0x10100 | Candidate vector table. Initial SP 0x20042000, Thumb reset PC 0x100101f7. |
| 0x14000 | First sample. Read-only XIP, no external memory. |

Target tuple is RP2040, YD B strap 2, flash UID `50447350C057631C`, JEDEC `684018`. SPI flash capacity code indicates 16 MiB. The test only needs the measured range in the lower 2 MiB. [Scan](results/scan.txt) found 213 nonblank sectors there. The harness privately retains and checks the original window, restores the exact original bytes through the UID-gated Probe Hub agent in chunks of at most 64 KiB, checks each readback and deletes the temporary copy. Unused gaps outside the assigned windows are untouched.

### Porting the update

Use [loader.cpp](loader.cpp) for the resident protocol and [sampler.cpp](sampler.cpp) for the application. The RP2040 build shares one loader across A, B and C. Only A’s source data differs. B and C start without the candidate. C rejects every non-status operation. Shared [common.hpp](common.hpp) supplies framing, pins, marker readback and the IRQ mailbox. A controls I²C1 with GP2 SDA and GP3 SCL at 100 kHz. A data transaction carries a big-endian sequence, D, big-endian sector index, 4,096 binary bytes and a CRC16 for 4,103 bytes total. Sequence numbers match receipts within this run. They are not durable credentials. R42 can segment the same sectors across its dedicated lanes. Keep controls and receipts separate from payload, preserve exact byte order, and leave the GP2/3 management bus available for the application’s health queries.

1. A sends a B offer binding target, image and size. B accepts contiguous sectors from zero, reads every write back and checks exact duplicates. The host allows a maximum of three data attempts and never automatically repeats a launch.
2. Interrupt by resetting B after sector 351. Requesting the next sector directly must fail. A distinct P request verifies the full 1,441,792-byte prefix against its pinned SHA-256 before resuming at sector 352. This is a fixed checkpoint for the test. It is not arbitrary interrupted-page recovery.
3. H checks the whole image. F requests a first trial and writes journal page 0 with 0x41. Only a separate activation can reboot. The resident verifies the image and writes page 1 with 0x51 before entering its reset vector. The application marks page 2 with 0x73 at main and deliberately withholds watchdog service. On timeout, the next boot runs the original app. The witness should stay reachable throughout. Do not remove the injected stall from the shared image when comparing transports.
4. After confirming fallback, request H again. A new G authorization for the **same bytes** marks page 3 with 0x42. Page 4 with 0x52 spends that attempt. The application verifies both mix hashes before writing page 5 with 0x64. After confirmation the loader rechecks the digest on each reset. This finite fixture has no journal recycling or post-confirmation crash policy.
5. The sampler answers I²C status and digital render queries at 0x31. Send M and N for roots 48 and 60. Each renders four chords of four voices for 32,768 frames. Expect FNV-1a over the 16-bit sample values to give 6b8e2237 and 604f4e8d. The speaker and microphone pins remain idle. The sampler has its own SDK reset handler, stack, vector table and interrupts. The resident performs the validated handoff after its own flash startup.

This compares an original small fallback and one large candidate. It does not demonstrate two Studio-sized banks. The marker sequence, fault injection, trust in the operator and target-specific addresses are test conditions. An actual release needs an authenticated update policy, re-arming rules and its own measured layout. No power interruption or unprobed device used.

### Offline reproduction

Run `bash check.sh` here to rebuild and compare against the pinned files, decode the PCM using an independent Python mixer, and reconcile the transfer and cleanup logs. No hardware commands. The physical script is restricted to the original R41 claim. [Early setup log](results/early.txt) records a supervised stop after 14 sectors to correct the sampler’s locked response for long requests and allow variable render times. The original staging bytes and silent images were restored before the next run.

## Verified handback

After the digital tests, independent SWD readback matched the complete slot, all six B journal records and the expected 49,152-byte base on each board. SWD was used for initial provisioning, independent inspection and cleanup only. At 18:20:51 UTC the original staging region had been restored and verified in 23 chunks. A/B/C ran silent 01604f693d9d with moving heartbeats, GP18–20 and PIO idle. Six mounts on C. Probe E6625887D3712437 was idle at slot 0, epoch 4025, bridges off. Cumulative UART errors were 4/27/16 and overflows 13/0/0.
