# R43 · Two shells, one take

[Bench log](/minimidi/lua-runtime/r43.html) · [Try the take](/minimidi/lua-runtime/r69.html#take) · [Serial transcript](results/transcript.txt) · [Capture and pair timings](results/trial.json)

**USB CDC and UART0 worked together on YD A.** Arm track 3 on one terminal, start recording from the other, exit both and query the transport again. At the intervening native prompt Lua owned zero heap, stack and context bytes. The recording frame advanced from 13,248 to 18,336 across the exits and reopen. The sequencer and its RAM score belong to the instrument.

## Studio and R44

Use LF-terminated text. Select CDC with DTR asserted or UART0 at 115200 8N1. A plain expression starts a private Lua workspace and prints its results with tabs. A statement runs once. Native commands use a leading `:` and work with no Lua allocation. The [transcript](results/transcript.txt) pairs each input with its response, groups repetitive traffic and marks host actions in brackets.

| Serial exchange | Applied result on A |
|---|---|
| CDC `mm.seq.recordStart()` | `read play 0` on a fresh device |
| Close USB mid-line, then UART0 `mm.seq.recordStart('firstNote')` | `applied firstNote 1`. USB reconnect reads the same revision with fresh globals. |
| CDC sends `mm.seq.recordStart('pl` then `ay')` | UART0 reads revision 1 in between. The completed line returns `applied play 2`. |
| UART0 `mm.seq.record(3)`, CDC `mm.seq.play()`, UART0 `mm.seq.note(50,74)` | Recorder 3 running. One score row at frame 12,144. |
| CDC `mm.seq.recordStart('firstNote')` | `busy play 2` while recording. After note-off and `mm.seq.stop()` the same edit returns `applied firstNote 3`. |
| Arm 3 again, then `mm.seq.note(53,0)` and `mm.seq.note(53,80)` | The release leaves track 3 armed. The press starts recording. |
| Close CDC after applying Play but before printing the delayed reply | UART0 and then the reopened CDC both read `read play 4`. Read before retrying. |

`mm.seq.state()` returns playing, armed track (−3 for none), recorder (−1 for none), absolute 48 kHz frame and row count. The silent board advances its clock in 1 ms increments. R47 uses frame 11,520 for its scripted busy check. Serial traffic and host delays placed the physical snapshot 624 frames later. The modes and revisions agree. UART0 played the panel role. There was no physical panel test, audio path, storage write, Save or cold recall on A.

- **Recovery.** Dropping DTR clears a foreground CDC shell, partial Lua input and the separate `!` parser. A UART has no detach signal. Quiesce its writer, drain the bridge, then send Ctrl-] (0x1d) in text mode. It clears only that session. Resetting UART0 discarded `x=99` before the newline. USB unplug and bus reset remain separate tests.
- **Under load.** While CDC ran `while true do end`, UART0 still read its own variable and stopped the transport with `:panic`. `:resume` allows input again and leaves transport stopped. Ctrl-C (0x03) ended the loop. The single reported Lua error came from deliberately exhausting the allocator. `:pwd` and `21*2` then returned `/` and `42`.
- **R44.** Keep explicit local activation outside Lua. A missing reply gives no guarantee that a request failed. Read the applied state, then decide how to proceed. Pace commands and drain replies. Keep update bytes separate from text recovery controls. No update, target activation or persistence was added here.

## Measurements and limits

| YD A at 125 MHz | Observation |
|---|---|
| 64 pairs, one outstanding request per port | 128/128 checked replies. Host time to receive **both** replies had median 9.116 ms, nearest-rank p95 13.081 ms and maximum 13.678 ms. Includes the probe and host scheduler. |
| UART accounting | Probe sent 1,007 bytes and received 1,155. The transcript accounts for every byte. Zero new probe errors or overflows and zero flagged receiver errors. |
| Paused CDC reader | Of 98,304 bytes offered, 9,280 reached the host and the port counted 89,024 discarded. UART0 still answered. `:status` reports per-port drops. `!probe drops` counts MIDI queue loss separately. |
| Service peaks from `!probe` | Poll gap 14,861 µs, command handling 13,731 µs, Lua turn 2,167 µs. The gap spans roughly 171 byte times at 115200 8N1. This test gives no continuous line-rate or audio deadline guarantee. |
| After interleaving two assignments | Lua heap 28,082 B + shared stack 24,576 B + contexts 288 B = 52,946 B. Heap peak over the trial was 53,986 B. Largest sampled stack watermark was 1,716 B. Keep margin for other scripts. |
| Both shells closed | 0 B for each of those three allocations. All 106,496 B of the test budget available again. Fixed firmware, native buffers, strings, sequencer and other allocations remain. The console still polls. |

[Startup comparison](results/startup.txt) documents an unexpected receive byte before the first UART command. A pull-up added after enabling the UART still produced one byte. Pulling RX high and routing it **before** `uart_init` resulted in zero bytes before and after the bridge opened. The first `:pwd` returned `/` without discarding input. The adapter now counts flagged UART errors and discards malformed characters.

## Shared build and R56

Based on Lua [R69](../r69/README.md) at `9cd57c266eff` and Sequencer `3027d79abf03`. [The same adapter](../pico/adapter.cpp) drives CDC ↔ station 0, UART0 ↔ 1, UART1 ↔ 2. [The bindings](../r69/record.cpp) share one R47 `Performance<8>` and its native clock. Core 0 skips Lua scheduling with no open workspaces. In a combined firmware, supply the existing song owner and advance it from one transport clock only. The `MM_CDC_ONLY` build selects a [CDC-only USB configuration](../pico/usb/serial.cpp) with no audio worker, USB audio, MIDI or disk interface.

| Profile | Hardware links | ELF text / BSS in bytes |
|---|---|---|
| RP2040 `pico`, run on YD A | USB CDC and UART0 GP0/1. UART1 disabled. SWD confirmed GP4/5 and GP20/21 null. | 388,576 / 98,676 |
| RP2350B `r69_2350b`, cross-build only | USB CDC, UART0 GP32/33 and UART1 GP40/41. No PSRAM assumption. | 368,840 / 98,028 |

For R56, verify pin exposure and actual multiplexing on the new harness. Keep GP4/5 for TDM and GP20/21 for wired audio. Repeat the three simultaneous links and physical detach. The third shell, physical panel equivalent and all ten R47 settings snapshots ran offline. The browser uses a fresh score and a simulated 25 ms tick. Its guided take starts in First note mode and tries Play while recording, the reverse of the busy check on A.

## Offline reproduction

From `labs/lua-runtime` in the shared clone with the lab toolchain, run the following. The commands never open bench ports. The browser checks use the already running server.

```sh
make test
make r43
host="http://$(hostname -I | awk '{print $1}'):8108/"
/opt/browser-venv/bin/python r43/browser.py "$host"
/opt/browser-venv/bin/python r69/browser.py "$host"
```

`make r43` builds native and WebAssembly R69, compares the pinned R47 transcript, cross-builds both serial profiles, checks the stored physical capture and refreshes `dist`. If no server owns 8108, start `python3 -m http.server 8108 --bind 0.0.0.0 --directory dist`. `python3 r43/check.py --emit` regenerates the human-readable serial transcript from the recorded exchanges.

[Bench runner](bench.py) and [trial](trial.py) document the assigned operation. The runner is tied to this claim and UF2 hash. Only A was programmed, via the guarded probe. [Silent handback](results/handback.txt) at 19:44:12 UTC on 20 December 2026 verified the restored 49,152-byte application on A and the same `01604f693d9d` build on B and C. All heartbeats moved, PIO and protected pins were idle, C retained its devices and the probe returned to slot 0 with bridges off at epoch 7481. No full-flash backup or erase of unused space was performed.
