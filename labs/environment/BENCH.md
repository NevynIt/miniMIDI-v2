# miniMIDI bench · Wired R9

**One operator at a time, assigned by Jill.** Check the [ledger](../orchestration/rounds/README.md) and latest handoff before use. Use the firmware you need on your assigned targets. **Skip firmware backups and restores.** Leave your build installed, silent and ready for the next operator to reflash. Keep the probe firmware intact.

<a id="what-stays-connected"></a>
<a id="installed-firmware-and-current-access"></a>

## Boards

The PC sees the **Probe Hub 4** RP2040-Zero at `3-1` (UID `50444668805F701C`, profile `four`, protocol 2), plus Alpha and Charlie. Rediscover by path and full UID each session. The probe gives four simultaneous UARTs and one selectable debugger.

| Port | Target | Flash UID | Power and USB | Probe TX → RX | Probe RX ← TX | Probe SWCLK / SWDIO |
|---|---|---|---|---|---|---|
| P1 | Bravo · B · YD-RP2040 | `50447350B0AA9A1C` | Black hub on A | GP0 → GP1 | GP1 ← GP0 | GP2 / GP3 |
| P2 | Alpha · A · WeAct RP2350B | `A1257247063E2178` | PC USB `5-1` | GP4 → GP33 | GP5 ← GP32 | GP6 / GP7 |
| P3 | Delta · D · compute RP2040-Zero | `5044466888A8CC1C` | External 5 V, USB unplugged | GP9 → GP1 | GP10 ← GP0 | UART only |
| P4 | Charlie · C · YD-RP2040 | `50447350C057631C` | PC USB `7-1` | GP26 → GP1 | GP27 ← GP0 | GP28 / GP29 |

UART columns start at the probe. SWD goes to dedicated target headers. Common ground, debug 3V3 open, no RUN leads. A and C support native USB and SWD recovery. B uses SWD. **Delta must remain reflashable over UART P3.**

<a id="earlier-test-scripts"></a>

## Connect

Run from the shared Probe Hub checkout. Confirm power and exclusive access. See `bringup/README.md` there for serial and debug details. The idle check opens only the probe control port. It works regardless of the installed target firmware.

```sh
python3 /workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py status
cd /workspace/labs/probe-hub/labs/probe-hub
python3 -B bringup/check.py --idle 50444668805F701C
```

With Bench Link running, check powered targets together. Omit pairs for other firmware or unassigned ports. Each port should pass 20/20 pings. The console uses 115200 8N1 with LF commands `id`, `ping hello`, `reboot` and `bootsel`. Use BOOTSEL only with target USB data connected.

```sh
python3 -B bringup/check.py 50444668805F701C \
    1=50447350B0AA9A1C 2=A1257247063E2178 3=5044466888A8CC1C 4=50447350C057631C
```

## Flash Delta through P3

For every new Delta app, build for the 2 MiB RP2040 layout `MM-RP2040-V1`. Follow `bringup/update/README.md` in the same checkout. Use `minimidi_uart_application` and `service.h`, preserve UART0 GP0/1, the watchdog, boot confirmation and the `id` and `update` commands. **Never send a full-board UF2 to Delta.** Keep its resident loader in the first 64 KiB.

```sh
./bringup/delta status
./bringup/delta check path/to/app.uf2     # Offline image check
./bringup/delta install path/to/app.uf2   # Assigned update
./bringup/delta status
```

Verify the new application accepts `update` over P3 and the loader answers `id`. Its `reboot` command starts the confirmed app again. A failed trial stays in `mode=loader` and accepts another install. For an unresponsive app, run `./bringup/delta catch` across a powered reset. Keep Delta’s USB unplugged while external 5 V lead 009 is fitted.

<a id="signal-ownership"></a>
<a id="wired-r9f-proposal-for-the-rebuild"></a>
<a id="red-hub-on-as-right-hand-usb-c-socket"></a>

## Board and peripheral map

These are the [recorded connections](../probe-hub/wiring/README.md) for firmware planning. The physical checks covered the service links. Peripheral operation remains untested.

| Board | Function | GPIO |
|---|---|---|
| A–D | Shared I²C | GP2 SDA, GP3 SCL |
| A–D | TDM clocks from A | GP8 BCLK, GP9 frame sync |
| A–D | Three separate TDM data lines | GP4 A sends, GP5 C sends, GP6 B sends. D listens. |
| A–D | Wired spares | GP26 and GP28 shared, keep inputs. Leave GP7 open and A GP27 unstrapped. |
| A | microSD on SPI1 | GP10 CLK, GP11 MOSI, GP12 MISO, GP13 CS. Confirm CLK and MISO labels before card use. |
| A | OLED and RGB strip | GP36 SDA, GP37 SCL. GP14 strip DIN. |
| A | PIO USB to black hub | GP16 D+, GP17 D−. Direct external 5 V feed. Keep host inactive pending power checks. |
| A | Local I²S | GP18 BCLK, GP19 WS, GP20 single amp DIN, GP21 both mic SD lines. Mic 1 L/R low, Mic 2 high. GP22 open. |

Keep unused outputs released. Verify the extra I²S clock leads before enabling audio. Use only the peripherals and media covered by the assignment.

<a id="acoustic-trial"></a>
<a id="what-has-been-verified"></a>

## Hand off

Stop sound and capture, release SWD, close clients and repeat `--idle`. Look for slot 0, no pending work, four disabled bridges and zero output-enable and pull masks. Record what you left running and how to reflash it. Keep a working watchdog and USB serial BOOTSEL where fitted. Preserve Delta’s UART update path. Leave your build in place.

**21 December 2026 check.** All four targets ran quiet Bench Link, D on `link_a`. UART passed 80/80. A and C passed 5/5 native USB pings each. SWD matched the running UIDs and advancing uptime on A, B and C. D accepted two P3 installs on external power. Probe released.
