# miniMIDI Studio for WeAct · R80

**WeAct Studio RP2350B Core Board v1.0, 16 MiB unpartitioned flash, USB device mode.** Preview built and tested offline. First boot, real stereo and MIDI, flash timing, UART signal quality and watchdog resets on this board still need a physical check.

## First song

1. Extract the kit. Use a USB-C data cable. Hold **BOOTSEL** on the WeAct while plugging in, then release. Copy **miniMIDI-WeAct-Studio.uf2** to the **RP2350** boot drive once. This replaces the previous firmware. Leave the board powered through the restart.
2. On the read-only **STUDIO** drive open **START.HTM** in desktop Chrome or Edge. Click **Connect Pico** and select **miniMIDI Studio**. Close other serial tools first.
3. Choose **Listen**. Allow USB audio capture. Set **From Pico** to the miniMIDI line input and **Play through** to separate PC speakers or headphones. Start at low volume. **Test speakers** plays a low note on the left and a higher note on the right.
4. Press the pink **Afterglow** cover. The step lights advance and both master meters move. Mute **Kit** for one bar. Bring it back on the downbeat. Use **Stop all** to finish.

| Want to try… | Play this |
|---|---|
| Effects | **First Light** · Move Sweep and listen to echo feedback and pan. |
| Polyphony | **Glass Tide** · Take over and play a six-note chord on Keys A. |
| Sequencer | **Night Train** · Follow the A, B and Fill changes. |
| Patchbay | **Night Ferry** · Watch the connections change every two bars. |
| Lua | **Tide** · Change the first root from 50 to 54 and run setup. Track 5 starts on 66. |
| The full band | **Afterglow** · Two racks, kit, effects and a sequenced Harmony part. |

Studio runs on the board. USB carries two bidirectional MIDI cables (Prism and Reed), 48 kHz 16-bit stereo each way, serial controls and a read-only drive. The controls work from the drive without internet. **Simulate Pico** runs the separate browser version.

## Update later from a terminal

Use the **same UF2** for either port. The first BOOTSEL copy installs the resident selector. Future serial installs replace the complete Studio application, engines, performances and embedded drive. Replacing the selector itself requires BOOTSEL. Use only a trusted R80 WeAct image. The checks detect damage and wrong targets. They do not authenticate a publisher.

Save your work. Stop playback, mute monitoring, close audio clients and disconnect Studio. Enter the extracted folder in a terminal. Install Python 3 and pyserial 3.5 once. On Windows, replace the example COM ports with the entries in Device Manager. If needed, use `py` in place of `python`.

```text
python -m pip install pyserial
python upload.py inspect miniMIDI-WeAct-Studio.uf2
```

**Option A · USB CDC** — connect the board with a USB data cable. Use its serial port.

```text
python upload.py --port COM6 status
python upload.py --port COM6 install miniMIDI-WeAct-Studio.uf2
```

**Option B · UART0** — use a 3.3 V TTL USB-to-serial adapter at 115200 8N1 with no flow control. With power off, disconnect any other driver and cross the two signal wires. Leave VCC, 5 V, DTR and RTS unconnected. Avoid RS-232 voltage levels. Power the board separately, for example through USB-C. The adapter alone carries the update. A USB data link to the board is optional for UART.

```text
WeAct · components up, USB-C below          Adapter
H2 on the left, counting rows from the top

row 4 outside   H2 pin 24   GP32 TX  ───►  RX
row 5 inside    H2 pin 21   GP33 RX  ◄───  TX
                H2 pin  1   GND      ────  GND
```

**H2 pin 22 is GP34.** Check the [WeAct schematic](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_SCH.pdf), [component-side pinout](https://github.com/WeActStudio/WeActStudio.RP2350BCoreBoard/blob/main/HDK/RP2350B_PINOUT.png) and [RP2350 GPIO function table](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=19). These assignments were checked against the drawings. Pin continuity is untested.

```text
python upload.py --port COM9 status
python upload.py --port COM9 install miniMIDI-WeAct-Studio.uf2
```

The same board reports the same 16-digit UID over both ports. On Linux or macOS use `python3` and your exact device path, e.g. `/dev/ttyACM0` for CDC or `/dev/ttyUSB0` for UART on Linux. Only one transfer can own the board. The tool opens only the port you name.

Expect **Verified flash SHA-256**, a restart, then **Confirmed** with the matching UID, slot, generation and digest. A fresh copy reports A, generation 1. Successive installs select B/2 then A/3. Keep power connected. UART needs **at least 4 min 14 s** for the data frames alone at 115200 baud. Allow extra time for flash and replies. Reopen START.HTM and play Afterglow again.

## Restart or recover

Use either serial port in these commands. Run only the action you want.

| Action | Command |
|---|---|
| Check active slot and hash | `python upload.py --port COM6 status` |
| Cancel an incomplete transfer | `python upload.py --port COM6 abort` |
| Restart and verify Studio returns | `python upload.py --port COM6 reboot` |
| Request the RP2350 ROM USB drive | `python upload.py --port COM6 bootsel` |

A terminal can also send a whole line containing `!R80 INFO`, `REBOOT` or `BOOTSEL` and LF. Assert DTR on CDC. Opening a port or changing baud does not request a reboot. In BOOTSEL the Studio ports vanish. Use a USB data cable to copy the UF2, or power cycle to leave ROM without writing.

- **Interrupted before activation** — the current slot stays selected. Abort on the original port or wait 15 seconds after the last accepted block, then rerun the install from the beginning. Losing CDC DTR cancels only a CDC transfer.
- **No final confirmation** — the last acknowledgement may have been lost. Wait for reboot and check status, including a changed COM number. Compare the reported slot and SHA with `inspect` before retrying.
- **Trial fails to start** — the 10-second watchdog is set to restart through the previous confirmed slot. Once confirmed, a stall requests ROM BOOTSEL. A working ROM, watchdog, power and startup path are needed. If neither serial port responds, use physical BOOTSEL and copy the kit UF2 again.
- **Silent with both meters moving** — rescan, choose a separate playback device and check the PC mixer. For a single meter try **Stereo mix** and check that the host opened a stereo line input.
