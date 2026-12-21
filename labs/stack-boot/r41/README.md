# R41 · One YD updates another over I²C

[Live results](https://ai.dweomyr.it/minimidi/stack-boot/r41.html) · [4 KiB transcript](results/bench.txt) · [Studio-scale candidate and layout](full/README.md) · [R40 UART control](../r40/README.md)

A runs I²C1 at 100 kHz on GP2/3 using the installed wiring and internal pulls, following Probe Hub’s 100/100 UID reads at this rate. B listens at 0x31 and C at 0x32. One firmware per build chooses its role from the stable strap **and** the actual flash UID. A receives short test commands from the PC through the probe UART. The candidate itself, receipts, version requests and activation decisions travel on I²C. No target USB data, host playback, power changes, SD, USB storage or unprobed devices. This still needs an operator computer to run the test.

## R40 control · 4,096 bytes

The same resident [source](../r40/resident.cpp) selects the UART transport for R40 and [the bus adapter](bus.inc) for R41. A starts with the [exact R40 candidate](../r40/results/voice2.bin) at offset 0xb000. All roles start with v1 at 0x8000. B receives v2 at 0x9000. The comparison build reproduces R40’s original bootstrap hash. The control image links 16,792 bytes of text and 2,596 BSS plus an 8 KiB configured stack. These are build figures.

| Case on physical YD-RP2040 boards | Transfer ms | Observed reply |
|---|---:|---|
| Suppress all receipts for page 4 | 559.62 | A stopped at three attempts. A restarted with a fresh transaction counter. B expired the transfer. |
| Reset B after six pages | 516.89 | v1 in 63.30 ms. Stale page 6 rejected. |
| Send invalid activation digest | 1,168.23 | Complete staging, no activation, v1 after timeout. |
| Stall at candidate entry | 1,165.36 | v1 ROLLBACK_WDT in 892.58 ms. |
| Suppress one receipt each on pages 2 and 15 | 1,299.13 | Both retries recognized. Healthy v2 in 83.47 ms and again 76.86 ms after reset. |

The five cases ran without rescue or reinstall between them. B reported note 60 at 130.8 Hz before and 65.4 Hz after activation. These are digital table queries. C rejected the B offer, first page and activation. A obtained 14 full C identity reports. Post-run SWD comparison covered all 49,152 bytes on each board including B’s journal and exact candidate, with A and C unchanged from bootstrap.

The control adapter frames each command with a 16-bit sequence and CRC16 (0x1021, initial 0xffff, big-endian). A compares the reply sequence and CRC. One request at a time. The resident reads a complete frame in foreground, writes flash with interrupts masked, reads back and publishes the receipt. Each page carries 256 bytes in hex. No automatic replay of activation. The [first run](results/first.txt) polled the last receipt at 5 ms, retried and obtained a valid VERIFIED DUP that the test expected only during fault injection. After verified restoration we increased that wait to 25 ms, retained 5 ms for ordinary pages and tested A’s restart explicitly. No claim that these waits bound other parts.

The control handback at 18:05:58 UTC on 20 December 2026 verified silent 01604f693d9d on A/B/C, moving heartbeats, GP18–20 and PIO idle. Six C mounts. Probe E6625887D3712437 deselected, bridges off, epoch 3953. UART errors rose from 2/27/16 to 4/27/16 across the two runs with A resets. Overflows stayed 1/0/0. Jill then extended the same R41 claim for the [larger trial](full/README.md).

## Reproduce offline

Run `bash check.sh` here for both R40 and R41 control builds, page order, timings and expected flash digests. Run `bash full/check.sh` separately for the large image. Requires Pico SDK with mbedTLS, GNU Arm, Ninja, CMake, g++ and Python 3. Use `python3 -B ../r28/serve.py` for the shared read-only Stack Boot workbench. Its assets include results summaries only. The physical runners are locked to the original R41 claim.

## Limits for R44 and R53

These tests use a trusted probe operator and compiled image digests. No hostile-sender authentication or general flash command interface. A repeated address or stale identity must block an update. Preserve a separate explicit confirmation outside scripts, a finite trial, positive health evidence and a slot that remains bootable. Schedule writes during maintenance. The large frames block the controller for hundreds of milliseconds. No continuous musical traffic was tested. Do not copy offsets, credentials, pins or capacity assumptions to a Zero. Verify the actual part, recovery route and layout first.
