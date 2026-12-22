# R137 · Pocket Reed on Waveshare RP2040-PiZero

Dedicated board only. No R9 image, probe or storage dependencies. The private
R137 ledger handback gives the USB path and full flash UID. Reuse only under
the active PiZero assignment. No writes to the card, names, sample data or
identifying service records in the web assets.

## Build and recovery

Run `PICO_SDK_PATH=/opt/pico-sdk bash build.sh` here with the lab toolchain
(SDK 2.1.1, Ninja). Bench Link 1.0 at 7abeff1 supplies the serial parser,
watchdog, normal reboot and ROM route. prepare.py adds TinyUSB service,
the finite voice and SD commands. Generic pico, generic 03h stage 2.
A clean rebuild matched the installed 139,264-byte build/card137.uf2.
SHA256 199a65661c434ee4a9ff2a0c94caf405ab05f37ae5ee4b8474534032f3e69dee.
Text 69,648 bytes, BSS 31,764 bytes, including the 24,000-byte render.
Copy for the next operator in /mnt/data/miniMIDI-RP2040-PiZero-Reed137.uf2.

- On the lab host set PIZERO_UID from the private release and
  PIZERO_ASSIGNMENT to your exact active line from primary rounds.py status.
  `python3 -B board.py` checks the dedicated physical path, matching serial
  and tty device number, USB id and 20 pings. CDC LF, 115200. Keep one owner.
- First trial verified the supplied Bench Link digest 59f4a7647db1e6be71381d5389942ed470c0bfed523a7ff9fbbdc2a29af65158.
  Sent bootsel, checked the full ROM flash ID on the **same path**, ran
  picotool load -v and separate verify, rebooted and checked the same USB
  UID with 20 pings. Repeated the entire cycle on final Reed137. Normal
  serial reboot also passed. No manual intervention.
- Exact update procedure for a separately authorized operator follows.
  Before bootsel check the approved UF2 digest and STOP. Use board.console()
  and board.verify(), then send board.cmd(port,'bootsel') and check
  `OK bootsel <full UID>`. Close CDC. Wait for 2e8a:0003 on the very same
  sysfs device path. Read its busnum and devnum anew. With Bash set
  `sel=(--bus "$busnum" --address "$devnum")`. Check
  `picotool info -a "${sel[@]}"` for RP2040 and exact 64-bit flash ID.
  Recheck path, address and STOP before every operation. Use
  `picotool load -v "$file" "${sel[@]}"`, then
  `picotool verify "$file" "${sel[@]}"`, then
  `picotool reboot "${sel[@]}"`. Abort on any mismatch. Never use a
  generic VID/PID selector. Run board.py again after re-enumeration.
  The 2.5 s watchdog sends an actual watchdog timeout to ROM on startup.
  A forced watchdog hang was not part of this test.

## Object Store and mMedia

See [reader.h](reader.h), [card.c](card.c) and [sample.py](sample.py).
Use one foreground owner, never call from audio. SPI0 mode 0 SCK GP18,
MOSI GP19, MISO GP20, CS GP21 on this board only. SD is detached at boot.
Only card identification, block length for SDSC and CMD17 reads are present.
The shared main loop services USB between commands. One blocking request
may delay MIDI. R138 needs to measure that delay under load.

| USB serial command | Meaning |
|---|---|
| id, ping TEXT, reboot, bootsel | Original recovery commands, also on UART0 GP0/1 |
| sd | mount_sd(status,capacity), check sd_ready(). 300 kHz requested for initialization, 900 ms ACMD41 limit |
| read LBA | Decimal sector, read_sd(lba,bytes), 512 bytes as 1024 hex digits after CRC16 succeeds. Discard entire buffer on failure. 120 ms token wait |
| off, status | close_sd() releases GP18–21. Confirm active, ready and oe all zero |
| voice, pcm N | Counters and 0–49 chunks of 240 signed samples, four hex digits each, high digit first |
| clear | Zero the voice buffer. No physical output or audio endpoint |

Run `python3 -B sample.py` against Reed137. Host FAT32 proof follows short
entries and cluster chains within bounded budgets. It prints only counts
and formats. [Card result](results/card.txt) shows MBR LBA 2048, 32 sectors
per cluster, 3.90625 MHz read clock. Three distinct stereo PCM WAVs, 24-bit
48 kHz, each had a 787,644-byte data chunk. Two reads of 2 KiB at data+2048
matched for each file. No exhaustive scan. The card stayed inserted.
`bash check.sh` tests absent and slow media with simulated SPI and time
against the same reader. Detached reads returned an error on hardware.

Run `python3 -B notes.py` while SD is off. RawMIDI goes only to the same
verified USB device. One note at a time, cable 0, latest attack wins.
The triangle voice computes 250 ms mono at 48 kHz in 48-frame batches
as fast as possible. Note-off, velocity zero or CC120/123 cancels it.
[Measured](results/render.txt) D4 A4 D4 matched all 36,000 host reference
samples. Note-offs and CC120 cleared every sample. Longest measured
render batch 92 µs excludes MIDI and USB service. No real-time streaming
or card-backed voice claimed. Final verified release left SD detached,
pins released, empty voice and both host clients closed.
