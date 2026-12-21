# R88 · Solo inside Studio

[Try the silent WASM keyboard](https://ai.dweomyr.it/minimidi/usb-descriptors/#solo) · [Stock Pico UF2](../artifacts/miniMIDI-Studio-Solo-pico.uf2) · [Stock Pico 2 UF2](../artifacts/miniMIDI-Studio-Solo-pico2.uf2)

**Recommendation for R32** — keep Studio as the boot default and offer Solo for a recording session. Switching simplifies the computer's USB choices. To reclaim most of the code and RAM, build Solo alone. The stock-board downloads contain both modes in a single linked application per chip.

**Offline preview.** No board, microphone, speakers, real USB traffic or acoustic tests. The UF2s passed cross-compilation, layout and payload checks. Physical enumeration, sustained playback timing, OS device names and reboot recovery still need a separate hardware run.

## Play it

1. On a stock board, hold BOOTSEL while connecting USB and copy the matching preview UF2. Open **STUDIO → START.HTM** in Chrome or Edge. Connect, save unsaved work and choose **Switch to Solo**.
2. After re-enumeration open **SOLO → START.HTM**. Send MIDI from a DAW to **Soft Keys**. Record **Solo mono**, signed 16-bit, 48 kHz. The local page also plays notes over serial, with no network or microphone permission.
3. Try `mm.level(78)` and `return mm.status()`. A fresh read shows `level=78 rev=1`. Play `mm.note(60,100)`, release with `mm.note(60,0)` or use `mm.panic()`. A control disconnect clears console notes and Lua globals. MIDI notes and the applied level survive.
4. Choose **Return to Studio**. Serial commands are `profile`, `profile solo`, `profile studio`, `REBOOT` and `BOOTSEL`, one ASCII line each at 115200 baud. Reconnect after a switch. Unplugging and restoring power also defaults to Studio.

## Matched release builds

All values are bytes. Flash is the entire linked application extent including padding, code, initialized data and drive content. Static RAM spans the vector table, RAM code, initialized data and BSS through the heap start. [Exact measurements, image hashes and endpoint list](results/sizes.json).

| Build | RP2040 flash | RP2040 RAM | RP2350 flash | RP2350 RAM |
|---|---:|---:|---:|---:|
| Full Studio | 1,455,140 | 183,824 | 1,441,864 | 179,516 |
| Studio + recovery | 1,456,756 | 184,044 | 1,443,408 | 179,704 |
| **Studio + recovery + Solo** | **1,479,708** | **185,500** | **1,466,016** | **181,120** |
| Solo + recovery alone | 178,244 | 53,508 | 173,196 | 52,920 |

| Net linked cost | RP2040 flash / RAM | RP2350 flash / RAM |
|---|---:|---:|
| Recovery and command framing over stock | +1,616 / +220 | +1,544 / +188 |
| Selection, extra drive and Solo over recovered Studio | +22,952 / +1,456 | +22,608 / +1,416 |
| **Together over stock** | **+24,568 / +1,676** | **+24,152 / +1,604** |
| Savings from removing Studio in matched recovery builds | 1,278,512 / 130,536 | 1,270,212 / 126,784 |

The SDK linker additionally reserves 12,288 bytes for stacks and leaves 4,096 bytes unmapped on each chip. The combined build has 68,452 / 334,976 bytes between heap start and heap limit, before dynamic allocations. The shared 36 KiB startup buffer is already in BSS. Solo reuses it for the instrument, mailbox and worker stack. Lua's allocator caps live allocations at 28 KiB. No PSRAM assumed. No runtime free-memory or CPU claim.

Both images stop below Studio’s first project sector at `0x1f0000`, leaving 551,908 / 565,600 bytes. Flash consumption differs from the padded UF2 file size. The RP2350 family compatibility block is validated separately.

| Computer sees | Full Studio | Solo |
|---|---|---|
| MIDI 1.0 | Two paired cables | One destination, bulk OUT 05 |
| Audio recording | Stereo, up to 196 bytes | Mono synchronous IN 81, 96 bytes/ms |
| Audio from computer | Stereo plus feedback | Absent |
| Other functions | Serial Lua + read-only MSC | Serial Lua + read-only MSC |
| Interfaces / endpoint directions excluding EP0 | 8 / 10 | 7 / 7 |
| Configuration descriptor | 439 bytes | 287 bytes |
| Estimated USB DPRAM including EP0 | 1,792 bytes | 1,216 bytes |
| Worst periodic frame estimate | 349,803 ns | 99,925 ns |

The shared TinyUSB driver keeps its largest buffers in the combined build. [Solo's descriptor](prepare.py) reuses the Studio export based on Jill’s original USB layout. Distinct development PIDs `cafe:4052` and `cafe:4088` separate host caches. Both share the board serial number. The on-drive Solo page occupies 9,537 bytes. The entire Solo drive contributes 14,413 stored bytes, including FAT and VERSION.TXT.

## Selection and recovery

[The selector](selector.cpp) accepts a complete command, allows up to 100 ms for the reply, drops USB for 25 ms and requests a reboot. Solo requires a matching two-word scratch ticket on deliberate reboot. Boot consumes it before enabling the six-second watchdog. A torn or missing ticket, watchdog timeout or power cycle selects Studio. A heartbeat older than 500 ms stops watchdog feeding. Selection writes no settings or media. Reboot and host enumeration latency remain unmeasured.

Solo uses R82's four-voice configuration of Soft Keys from `7ce0ac1a04ee` with Q15 samples and 32-bit phase. MIDI plays on core 0. Core 1 runs a small Lua 5.4.8 console with a 5,000-instruction hook, 16 edits per request and no filesystem or OS library. Failed or detached jobs cannot apply their edits. Studio retains its full console. The selection preserves [R80](../r80/README.md) serial recovery verbs. That WeAct-specific UART and A/B updater remains separate.

## Evidence and reproduction

[Offline trace](results/offline.txt) · [Browser checks](results/page.txt)

- Native and WASM produced bit-identical mono PCM for 48,000 frames. A sustained chord survived a control drop. CC7, note release, Lua failure, cancellation, readback and return passed. A fresh [R08](../r08/README.md) Studio instance rendered Glass Tide stereo on both sides of detach.
- [TinyUSB host test](sim/usb.cpp) runs the actual device class drivers against a memory controller. It exercises configuration, 48 kHz readback, MIDI, CDC, 400 packets over two starts, two DTR drops, all drive sectors, write rejection, eject and remount. The capture-close handling follows [R84](../r84/README.md). USB wire timing is outside this model.
- Chromium exercised both extracted START files with mocked serial and the live WASM controls with device APIs disabled. The return action in the preview models the boot choice. Studio's full synth is exercised separately.

From this lab with Pico SDK `bddd20f928ce`, TinyUSB `86ad6e56c170`, Arm GCC, CMake, Ninja, Node and Emscripten installed, run the following. Use the existing server on port 8111 when available.

```sh
bash r88/build.sh
bash r88/check.sh
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r88/page.py --staged
# To start a new lab server when needed
python3 host/server.py --offline --bind 0.0.0.0 --port 8111
# Against the running service
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r88/page.py
```
