# R44 · Launch a worker update from Lua

[Recorded comparison](https://ai.dweomyr.it/minimidi/stack-boot/r44.html) · [Hardware transcript](results/bench.txt) · [Timing data](results/r44.json) · [R41 image and layout](../r41/full/README.md)

## Physical results · 20 December 2026

| Observed on the YD-RP2040 bench | Dedicated TDM | Direct UART | I²C |
|---|---:|---:|---:|
| **Data transfer, seconds** | **19.45842** | **142.79860** | **181.27294** |
| Earlier run, seconds | R42 19.39220 | R73 142.71797 | R41 180.85745 |
| First 352 sectors, ms | 19,324.25 | 141,278.72 | 179,223.13 |
| B reset to v1, ms | 90.70 | 90.08 | 90.41 |
| Resume prefix check, ms | 1,580.21 | 1,580.12 | 1,580.53 |
| Last four sectors, ms | 134.17 | 1,519.88 | 2,049.81 |
| First SHA-256, ms | 1,579.59 | 1,579.91 | 1,579.80 |
| Failed trial to watchdog rollback, ms | 3,086.27 | 3,087.30 | 3,077.91 |
| Second SHA-256, ms | 1,580.24 | 1,579.68 | 1,579.65 |
| Healthy trial to confirmation, ms | 1,761.84 | 1,762.84 | 1,768.82 |
| Subsequent confirmed reboot, ms | 1,759.12 | 1,736.91 | 1,750.11 |

Use dedicated TDM for maintenance when the separate lanes and clock are free. I²C can still carry the management commands. Each run had 356 accepted sectors, one deliberately denied extra sector 352, zero automatic data retries and 29 C identity replies. TDM additionally reported C's independent SEEN receipt for all 357 requests.

Times are host elapsed. The two data segments include sender pacing, flash programming, receipts and witness queries. They exclude the interruption, denied write, prefix check, full verification, approvals, boots, provisioning and independent audits. Boot intervals end at the first correct identity and state response, including polling. Operator waits are recorded separately. Earlier tests had different firmware, clocks and pacing. The differences between these single runs do not isolate Lua overhead. The I²C sender waits 90 ms before trying each data receipt. UART waits for the full acknowledgement. TDM clocks back two receipts together after both ready lines assert.

## Handoff for R53 and R63

On A, a short-lived Lua 5.4.8 state selects B, its pinned image and the transport. Lua closes before A sends the selected offer to B. The resident continues without an interpreter. The three boards run **one executable** with distinct role data. The sampler is a separate bootable slot, unchanged from 01861f2a89bc. It is a real digital instrument with 88 keys of generated PCM, 1,458,176 bytes total. The workload represents Studio size. Studio services were absent.

* **Dedicated TDM.** A supplies GP8/9 clocks and GP4 data. B replies on GP5 and C on GP6. R42's PIO1 and four DMA channels run 171 frames per data request, eight 32-bit words per frame at nominal 48 kHz. C checks and reports every packet. Clocks pause between bursts. Use a maintenance window.
* **Direct UART.** The PC reads the pinned binary and supplies the sectors via the Zero probe's UART bridge to B GP1, reading receipts on GP0 at 115200 baud 8N1. Only a sector frame is accepted on this interface. The management commands go through A. R73 was the separate UART-only staging and activation test.
* **I²C.** A sends binary sectors to B at 0x31 on GP2/3 at 100 kHz. As for TDM, A has the linked 16 KiB app prefix and generates the PCM bank in order. All 356 sectors cross the selected wires. C at 0x32 responds to independent identity checks.

A also controls I²C for offers, resume, digest requests, trial commands and health on all three paths. The selected payload source is enforced on B. All tests had a PC driving A's UART terminal through the probe. No target USB data, SWD rescue, power change, SD access, live music, microphone or acoustic output. Even the peer transfers are host-stepped. Fully computer-free operation remains unverified.

## Local terminal protocol

Send one LF-terminated line at a time to A, GP0/1 at 115200 8N1. Ctrl-] clears a partial line. The first three commands check UID and state. Choose **one** of the last three per fresh trial.

```lua
:id
:B
:C
mm.update('B','sampler','tdm')
mm.update('B','sampler','uart')
mm.update('B','sampler','i2c')
```

Expect A 5044187888936B1C, B 50447350C057631C ORIGINAL, C 5044187858B16B0C WITNESS. The console reports the selected B UID, sampler, route letter and complete SHA-256 before READY. The negative cases reject C, an unknown image and a USB route. A valid activation line before verification is denied. Transfer exactly as in [trial.py](trial.py).

1. Send `:sector 000` through `:sector 351` on A for TDM or I²C. For UART send R73's binary frames 000 through 351 directly to B. Each starts with hex 55 73 and a two-byte length, then a 4,103-byte body including sequence, command, sector index, data and CRC. Wait for a checked ACK before advancing. Check C every 16 sectors.
2. Send `:reset`. Poll `:B` for ORIGINAL. Attempt sector 352 and require DENIED. Send `:resume` and expect RESUMED 352 only after B checks all 1,441,792 prefix bytes. Send 352 through 355.
3. Send `:verify` and require VERIFIED. Lua has no activation function. The console rejects `mm.activate('B')` and a wrong native approval. At a WAIT LOCAL checkpoint the operator separately supplied the complete native line below via a one-use local input file to the UART terminal. No web input. The test harness checks the typed command against the pending trial and sends it verbatim. Each approval must arrive within 95 s. B expires a verified image in RAM after 120 s. An interrupted receive times out at 15 s.
4. F marks and spends the first trial. The actual sampler reaches main then deliberately stalls. Poll `:B` for ROLLBACK_WDT. The original v1 voice checks its note 60 mapping before replying. Repeat `:verify` before authorizing G on the **same bytes**. The second launch validates two digital mixes before confirmation. `:mix48` returns MIX 6b8e2237 and `:mix60` returns MIX 604f4e8d. Repeat both after `:reset` and SAMPLER CONFIRMED.

The six approvals used for this fixture were

```text
:activate B 50447350C057631C sampler T F 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
:activate B 50447350C057631C sampler T G 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
:activate B 50447350C057631C sampler U F 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
:activate B 50447350C057631C sampler U G 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
:activate B 50447350C057631C sampler I F 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
:activate B 50447350C057631C sampler I G 83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934
```

Keep these separate from script execution. This is a trusted maintenance terminal on a wired bench. No authentication, signed manifests, arbitrary checkpoint recovery or general restart after a confirmed crash was tested. Do not copy YD pins, addresses, capacity or the two-attempt trial policy to a Zero. Recheck recovery, watchdog, USB serial BOOTSEL, UID, board family and fitted storage on each new target.

## Settings and flash integrity

The console is a narrow on-device test binding. It uses R43's vendored Lua archive and terminal conventions. It has no USB shell, filesystem, full sequencer or stock editor. Ordinary operations exercise a built-in demo note and transport state in RAM. The SD save fails through an unavailable backend. No real filesystem failure was induced.

| Lua or terminal action | Observed on A |
|---|---|
| `:state` | Note 60, stopped, erased value 255 |
| `mm.write(60+7)` | WROTE, 67 in one reserved page |
| `mm.load('demo')` | Note 64, stopped |
| `mm.edit(72); mm.play()` | Note 72, playing flag set |
| `mm.stop()`, then `mm.save()` | NO SD BACKEND, note 72 retained in RAM, stopped |
| `:restart`, then `:state` | Note 60, stopped, saved 67, heap 0 |

An independent dump after the write, another after restart and one after each update matched the entire 4 KiB test sector, SHA-256 `e4da7faf43777f601dae7d6d6d57746dbb2b4b402226cf18dd93e7e9a9bc3e68`. The first 256 bytes equal 67, the rest are erased. No autosave path exists. This fixture allows a single deliberate write to an erased page. Restoring the silent image removes the test value.

[Earlier run](results/first.txt) stopped on the deliberate write. The initial caller passed byte offset 0x7000 to a trial-journal helper expecting a page index. The resulting 0x70a000 was outside the SDK's 2 MiB limit. [Compiled range guard](results/bounds.txt) compares offset plus count against 128 shifted left by 14 and calls hard assertion failure before any programming for that range. The runner restored all three boards, then the corrected writer was rebuilt and pinned. It uses a separate compile-time byte address and verifies the entire page.

## Build and storage costs

[prepare.py](prepare.py) builds around R41 with R73 framing, R42 wire sources pinned at 8a55cc207fbd and Lua 5.4.8 pinned at 0bf8326e4251. [console.inc](console.inc) supplies the A terminal. Use `bash check.sh` here to rebuild and reconcile the transcripts offline. It needs this linked Git history, the Pico SDK, CMake, Ninja, GNU Arm, g++ and Python 3. The physical runner requires the original active claim. The page exposes static summaries only.

| RP2040 allocation | Bytes | Basis |
|---|---:|---|
| Linked flash | 110,044 | One executable on all boards, including load image for RAM code |
| Static RAM | 33,232 | 29,480 BSS and vector table, plus 3,752 bytes initialized RAM |
| Configured stack | 8,192 | Build setting, high-water mark unmeasured |
| Lua allocator | 4,466 observed, 32,768 cap | Settings sequence, excludes allocator overhead, zero live bytes after each command |
| Lua linked XIP sections | 60,313 | Lua object files in the link map |
| TDM driver | 3,249 XIP, 15,386 static RAM | wire.cpp object, includes frame buffers |
| Direct UART frame | 4,107 RAM | Reserved even for peer runs |
| I²C input and response | 4,163 RAM | 4,103 and 60, plus a shared 4,103-byte packet buffer |

Rows overlap. [costs.py](costs.py) counts linked sections. Transport selection does not change installed bytes. The earlier smaller builds had different features. R41 I²C reported 16,168 text and 9,768 BSS, R73 UART 16,440 and 13,880, R42 TDM 29,020 and 26,280. These are comparison builds, not incremental costs. No RP2350 or PSRAM figures are inferred.

Use **only** the generated sparse spans. Never flash the flat linker output. Its gap includes the candidate and data regions. The low 49,152 bytes contain boot2 and vectors, A's test sector at 0x7000, A source or B/C fallback at 0x8000, and B's journal at 0xa000. The linked upper span occupies 110,592 padded bytes from 0x174000 through 0x18efff, just beyond B's candidate at 0x10000 through 0x173fff. Boot and high code are common. The 1,458,176-byte slot and 4 KiB fallback do not demonstrate two Studio-sized banks. No external RAM was used.

## Verification and release

SWD installed the common resident and was idle through each transfer, interruption, two authorizations and reboot. After each run, independent SWD readback matched all candidate bytes, the full 49,152-byte low span on each board including the six expected B journal pages, and A's saved sector. B's original staging bytes were restored and read back in 23 chunks between runs and after the last run. This gives each transport the same occupied flash. B's low span was reinstalled between runs to reset the finite journal. All three upper regions still matched the shared executable at the end.

On 20 December 2026 at 20:23:40 UTC the original upper spans were restored and verified, private temporary copies removed and all three boards returned to silent 01604f693d9d. Each low span matched 49,152 bytes, heartbeats advanced, GP4–9 and GP18–20 and PIO were idle. C had six mounts. Probe E6625887D3712437 was idle at slot zero, bridges off, epoch 7643. Cumulative UART errors rose from 7/47/32 to 9/50/32 across both sessions and resets. Overflows stayed 13/1/0. No automatic data retries or byte mismatches occurred in the three completed transfers.

The read-only page and the existing Stack Boot pages passed local browser checks at widths 360 and 1280. The comparison only reads the summary JSON. It has no access to the console or the bench.
