# R69 · Three consoles, one recording setting

[Open the live rehearsal](/minimidi/lua-runtime/r69.html) · [Expected serial transcript](transcript.txt)

[R43](../r43/README.md) subsequently measured USB CDC and UART0 on YD A and added a [guided track 3 take](/minimidi/lua-runtime/r69.html#take). The original R69 build sizes and open checks below describe the offline baseline. On installed YDs the serial profile leaves GP20/21 with wired audio.

Choose **Try three values**. Each shell evaluates x+1 independently and reports 12, 23 or 34. Pause CDC output, select **First note** on CDC, then **Read** on UART1. The setting is already applied even though the CDC reader has no reply. Resume output. To abandon a partial command, reconnect that port. The other shells retain their variables.

## Reproduce from labs/lua-runtime

Run `make r69` with CMake, Ninja, Arm GCC, Pico SDK, Emscripten, Node and the shared Git clone. This builds locally without programming hardware. The existing Lua server on 8108 serves dist. If starting from scratch, run `python3 -m http.server 8108 --bind 0.0.0.0 --directory dist`. Check with `/opt/browser-venv/bin/python r69/browser.py http://localhost:8108/`.

- `bash r69/check.sh` extracts Sequencer 3027d79abf0322d52e730e8f8c423a10e26e7323 and runs its R46 pack verifier. It builds the same Lua station, stream adapter and R47 owner for Linux and WebAssembly. Both execute NIGHT 8 with a simulated panel. Byte comparison covers the transcript. compare.py checks every applied snapshot against the ten R47 settings.jsonl rows. Save and cold recall copy settings in memory. The interactive page starts with a fresh owner.
- `bash r69/boards.sh` after preparation links the same Pico application twice under build-r69. MM_R69 adds the Lua prompt and shared recording binding to that application. The target uses the R47 settings owner with eight history rows, without the host's test song or panel driver. This is a reduced integration probe. There is no physical recorder or SD persistence claim. The other lab builds retain the original native prompt.
- `make test` exercises the existing native regression suite and Linux pseudo-terminals. The page uses simulated streams. It does not connect to serial devices.

## Contract for R43, R44 and R56

Device CDC ↔ station 0, UART0 ↔ 1, UART1 ↔ 2. The former UART input path used the peripheral number directly while output added one. Both paths now share uartPort. The test interleaves input bytes, drains replies two bytes at a time, verifies partial lines and checks a zero-byte writer. A stalled CDC reader retains 1024 bytes and counts 1024 excess bytes from sixteen 128-byte writes. Both UARTs still answer. An earlier single 25,000-byte string exhausted the limited Lua allocator before exercising the queue. After closing all three sessions Lua reports zero heap. Transport buffers, shared instrument and sequencer have independent costs.

Lua starts lazily. Try `x=42`, `x+1`, `mm.seq.recordStart('firstNote')` and `mm.seq.recordStart()`. An expression prints its return values. A statement runs once. Ctrl-C interrupts the foreground job. Use `:status` for the native escape and `exit` to release the shell. Ctrl-] (0x1d) resets an individual text session, never binary mode. CDC DTR low and unmount reset the session including the separate ! command parser. UART silence cannot detect detach. A lost acknowledgement leaves the result unknown. Read the setting before retrying.

In the recorded test, the uncompleted write vanishes on disconnect. The panel selects firstNote at revision 1. A split CDC write applies play at revision 2. During recording on track 3 at frame 11520 (240 ms at 48 kHz), firstNote is busy and readback remains play, revision 2. After Stop it applies at revision 3 and UART1 reads the change. Lines beginning @ report status, applied mode, revision, armed track, recorder, frame and saved mode. The cold row reports mode, armed and running. R07 already established playback after setup teardown. R69 measures the control path only.

| Build profile | UART0 TX/RX | UART1 TX/RX | ELF text / BSS bytes |
|---|---|---|---|
| YD RP2040 via Pico, M0+ | GP0/1 | GP20/21 | 403416 / 139520 |
| RP2350B, M33 | GP32/33 | GP40/41 | 382744 / 138876 |

These assignments match SDK hardware/gpio.h. The compile-only B profile assumes a conservative 2 MiB flash map and no PSRAM. All links use 115200 8N1 for UART. GP4/5 stay reserved for TDM. Configuring wired YD without MM_YD_FREE_GP20_21 fails. The cross-build sets that option solely to model a free pair. Never enable it with local audio on GP18–20. ELF sizes exclude dynamic runtime demand. Physical timing, simultaneous load, accessible headers and memory headroom remain unverified.

## Remaining physical checks

After a separate assignment, verify actual pin availability, voltage, ownership and recovery before connection. Repeat the transcript on exposed YD links and finish three simultaneous links on WeAct in R56. Check real DTR drop mid-command and mid-!probe, unmount, probe and UART FIFO drain before explicit reset, stalled CDC, lost acknowledgement, Ctrl-C during a long script and Panic under load. Measure missed bytes, worst service interval, stack and heap peaks. Confirm the applied setting from the physical panel. R44 must keep update authorization outside Lua. No updater, physical test or firmware installation was performed here.
