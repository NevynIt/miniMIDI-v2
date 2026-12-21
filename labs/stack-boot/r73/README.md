# R73 · Direct UART update of a Studio-sized sampler

[Live comparison](https://ai.dweomyr.it/minimidi/stack-boot/r41.html#comparison) · [Hardware log](results/bench.txt) · [Elapsed milliseconds](results/times.json) · [R41 image and flash layout](../r41/full/README.md)

## Physical results · 20 December 2026

| Step | Measured elapsed |
|---|---:|
| First 352 sectors | 141,198.64 ms |
| B reset and original v1 reply | 52.01 ms |
| Deliberately denied sector 352 | 365.41 ms |
| Check saved 1,441,792-byte prefix | 1,487.49 ms |
| Remaining four sectors | 1,519.33 ms |
| Full SHA-256 requests | 1,504.03 and 1,504.81 ms |
| Stall at sampler main to v1 rollback reply | 3,080.51 ms |
| Authorized launch to sampler confirmation | 1,681.50 ms |
| Confirmed reset to sampler reply | 1,676.26 ms |

**142.71797 s** for the two transfer segments, including flash writes, 356 receipts and interleaved C checks. Compared with 180.85745 s for I²C this saved 38.14 s (21.1%). Different sender pacing and framing contribute. For example, R41 waits 90 ms before reading each sector receipt. Do not treat this as a general ranking of buses.

The successful sequence reached first full verification at **146.18708 s** from the start of identity checks, including the late interruption. It reached confirmed boot at **152.47047 s**, including deliberate stall, rollback and second digest check. These figures exclude provisioning, independent SWD audit and restoration. Boot intervals include status polling, so they bound the first observed response.

Each of 356 unique sectors received one ACK. Zero automatic data retries. The intentionally denied probe before resume sent sector 352 once extra (357 × 4,096 = 1,462,272 payload bytes total). C returned 29 witness replies. The first reset produced a leading NUL before a valid status frame. During the failed trial a lone NUL was rejected as incomplete before a later poll returned the correct identity and rollback state. Both digital checks after confirmation returned 6b8e2237 and 604f4e8d before and after the last reset.

## Scope for R44

This run uses the **exact R41 slot image** from commit 01861f2a89bc. [Binary](../r41/full/results/candidate.bin) and [sector manifest](../r41/full/results/index.json) contain 1,458,176 bytes at B flash offset 0x10000, SHA-256 `83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934`. Its SDK sampler and 88-key PCM bank exceed R08 Studio by 3,036 bytes. This is a representative payload with a real application, a small R40 fallback, and a fixed 352-sector checkpoint. No Studio services or second full-size rollback bank.

One 49,152-byte bootstrap for all three YD RP2040s, selected by strap and UID. B checks its flash part. No board starts with the sampler inside the bootstrap. B runs the original v1 voice from offset 0x8000, whose note 60 mapping must pass before the UART handler runs. The shared [loader](../r41/full/loader.cpp) has a compile-time UART option. Its UART build reports 16,440 bytes text, 13,880 bytes BSS and an 8 KiB configured stack. The [UART parser](uart.inc) listens on GP1 and replies on GP0. A can check C and the launched sampler over GP2/3. Neither A nor C supplies UART firmware bytes.

A PC writes through the Zero probe’s USB serial bridge to B at 115,200 baud, 8N1. This keeps target USB unused. The PC runs [a supervised sequence](experiment.py), including two explicit trial commands. Lua, a player approval prompt and computer-free operation remain separate. Use only a trusted controller. CRC, target checks and compiled hashes do not authenticate a sender.

## Transport

* Each request begins with bytes 55 73 hex and a big-endian 16-bit body length. Reuse R41’s sequence, command, optional data and CRC16-CCITT (initial 0xffff). A data body has 4,103 bytes including its big-endian sector index. One sector per request. A 100 ms inter-byte gap discards a partial frame.
* Replies are R41's 60-byte sequence-bound CRC receipts. Wait for the ACK before sending another sector. At most two automatic data retries after a timeout. No automatic launch retry. Reset and launch are observed by status polling.
* Send B, then D000 through D351. R requests reset. Check v1 and require rejection of D352. P verifies the entire previously stored prefix. Send D352 through D355 and H for full SHA-256. F triggers the failed trial. Confirm v1 reports watchdog rollback before H and G authorize the same bytes again. Journal entries distinguish trial entry, deliberate stall and healthy confirmation.
* The unchanged sampler only accepts I²C. A queries B after G, checks two four-chord mixes, resets B over I²C and repeats both checks. C supplies independent identity checks. B needs no target USB or SWD intervention for transfer, interruption, verification, rollback or boot. SWD provisions the loader, independently reads the slot and journal after the test, then restores the original storage and silent images.
* Run `bash check.sh` here offline. It rebuilds and checks R41, rebuilds this loader, checks all 356 UART frames and rejects single-bit damage in the host CRC model. It reconciles the recorded transfer, application replies and handback. No hardware commands in that check.

## Host interruption before the measured run

[Provisioning and partial attempt](results/partial.txt) ends after sector 291, with 292 positive receipts in 118.55 s from the start of the command sequence. The host command terminated with exit 143. The last in-flight write is unknown. The 15 s staging timeout on B resets to the original application. On reconnection the B UART counters had risen from 27 errors and 0 overflows to 28 and 1. Both bridges were closed and reopened under the same exclusive assignment. A and C answered identity queries and B positively identified its original version. Because this was before the pinned checkpoint, the second run began at byte zero and sent the entire image. No SWD or USB access to B occurred between the attempts. [The retry](results/reset.txt) sent 352 sectors in 144,533.30 ms. Its fixed-length host reader rejected every reset response. The original reader logged mismatched frames as TIMEOUT, so the exact rejected bytes are unknown. This retry restored the initial snapshot and returned all boards to silent idle before the final test.

R40 previously saw NUL bytes on reset. A single unexpected byte would leave a strict 60-byte reader out of sync. The revised parser accepts up to eight leading NULs during reset status polling only, testing the whole sequence and CRC at each offset. [Offline tests](test_frames.py) cover zero high sequence bytes, truncation, nonzero junk, stale receipts and corrupted frames. The final run starts with a new preflight and snapshot, loads the same bootstrap, and sends every sector again. Neither earlier attempt counts toward its timings.

## Release

At 18:38:40 UTC independent inspection had verified the entire candidate byte for byte, the base on all boards and six expected B journal pages. The original staging region was restored and read back in 23 chunks. A/B/C ran silent 01604f693d9d with 49,152 flash bytes checked per board, moving heartbeats, GP18–20 and PIO idle. Six mounts on C. Probe E6625887D3712437 was idle at slot zero, epoch 4089, bridges off. Cumulative UART errors changed from 4/27/16 to 4/32/16 across R73 and overflows from 13/0/0 to 13/1/0. B incurred three additional errors and no new overflow during the final run. No physical audio, microphone, SD, wiring or power changes.
