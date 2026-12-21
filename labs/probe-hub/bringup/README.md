# Wired R9 bench commissioning

On 21 December 2026 Jill assigned the new bench directly. The Zero probe at USB `3-1` is running [Probe Hub 4](../r74/README.md), build `1.1-four-3329c2b7dee9`, serial `50444668805F701C`. The previous three-port CLI and registry do not manage this profile. Use the four-port tools here. No hardware controls run over HTTP.

**Use [the resident UART updater](update/README.md) for all future Delta application changes.** Delta has no SWD connection. Writing an ordinary full-board UF2 to Delta would remove that recovery route. Its serial also appears in the historical three-port instructions as the old probe. Use the live roles below.

**Handback on 21 December, 20:42 UTC.** A and C are on PC USB. B and D use the normal hub and external supply respectively. Delta passed two full P3 updates with its USB cable removed. All four boards passed 80/80 combined UART pings. The probe is idle with all bridges off and SWD deselected. See [measurements and recovery tests](update/README.md#physical-check-on-21-december-2026).

| Port | Current target | Probe TX → RX on target | Probe RX ← TX on target | Probe CK / IO | Observed target ID |
|---|---|---|---|---|---|
| P1 | Bravo, hub YD-RP2040 | GP0 → GP1 | GP1 ← GP0 | GP2 / GP3 | `50447350B0AA9A1C` |
| P2 | Alpha, PC WeAct RP2350B | GP4 → GP33 | GP5 ← GP32 | GP6 / GP7 | `A1257247063E2178` |
| P3 | Delta, compute RP2040-Zero | GP9 → GP1 | GP10 ← GP0 | Open | `5044466888A8CC1C` |
| P4 | Charlie, PC YD-RP2040 | GP26 → GP1 | GP27 ← GP0 | GP28 / GP29 | `50447350C057631C` |

These are observations of this assembly. Match the physical ports and confirm power again after a move. Keep ground common and debug 3V3 open. For Delta use the external 5 V lead 009 only with USB removed. The [Zero's USB and 5 V pin connect directly](https://www.waveshare.com/wiki/RP2040-Zero). In normal use the PC sees the probe, Alpha at `5-1` and Charlie at `7-1`. Bravo gets power through the hub. Alpha's test program leaves the second USB host inactive.

## Repeat the check

Run in `labs/probe-hub` from an exclusive, powered session. Pass only the powered targets. The checker sends 20 tagged pings per port, keeping all named bridges open together. It verifies inbound IDs, checks for new receive errors and overflow during the ping run and releases the ports. Use `python3 -m pip install pyserial` in a virtual environment if needed.

```sh
python3 -B bringup/check.py 50444668805F701C \
    1=50447350B0AA9A1C 2=A1257247063E2178 3=5044466888A8CC1C 4=50447350C057631C
./bringup/delta status
```

All targets have a 115200 8N1 console. End commands with LF. If opening a bridge after a reset, send a blank line and discard startup fragments first. Both UART and native USB serial accept `id`, `ping hello`, `reboot` and `bootsel`. Use `bootsel` only with USB data available to the board. On Delta use `update` for UART maintenance. The application includes a 2.5 s watchdog. Its `link_status` symbol in SRAM exposes a magic word, elapsed milliseconds, UART and USB command counts and the ID. Read its address from the exact ELF for the installed build.

Build the quiet Alpha, Bravo and Charlie programs from one source with Pico SDK 2.1.1. The RP2040 version uses generic 03h flash reads. The RP2350B version leaves external RAM alone. These programs only start UART, watchdog and USB device service. No SD, application audio, display, MIDI, hub host or inter-board bus activity is requested.

```sh
bash bringup/build.sh
sha256sum build/r9/{pico,r9_weact}/bench_link.uf2
```

| Target | Image | SHA-256 |
|---|---|---|
| Probe | `artifacts/zero/probe-hub-zero-four.uf2` | `5a9a501d661921fdbae77793ae4dc997d620b725e945aef379679fc30cc1c609` |
| A | `build/r9/r9_weact/bench_link.uf2` | `5cbd920983ee228ac5809506a7982bacc0dd4487edceae4dfd24149001f6a771` |
| B and C | `build/r9/pico/bench_link.uf2` | `59f4a7647db1e6be71381d5389942ed470c0bfed523a7ff9fbbdc2a29af65158` |
| D first install only | `build/r9/update/bootstrap.uf2` | `52f0c198558bb201fb65a7714b84ae958f9e77561ee1f474a25b73e9aef513f2` |

## Hardware observations

- The new probe's flash was verified before reboot. P2 required a dormant-to-SWD wake sequence. At a requested 1 MHz the debug port reported DPIDR `4C013477`, TARGETID `00040927`, both M33 access ports at `2000` and `4000`, CPUID `411FD210` and chip ID `20004927`. Ten repeated ID pairs per core agreed. Debug reads of the running program's UID and advancing uptime matched its console. For secure application RAM, use the authorized secure MEM-AP transfer setting and restore CSW and TAR when done.
- P4 and P1 reported two running M0+ cores each, CPUID `410CC601` and chip ID `20002927`. Bravo failed SWD at 1 MHz and 100 kHz before Jill swapped its two debug leads. The corrected connection carried the flash write and full 36,864-byte padded readback. The other targets used their native USB for the initial flash. Charlie's cable was temporarily used on Delta.
- Specify the probe serial, `cmsis_dap_backend usb_bulk`, `cmsis_dap_usb interface 0` and `cmsis_dap_vid_pid 0x2e8a 0x000c` with OpenOCD 0.12.0. Two earlier default-discovery runs saw both cores but crashed on exit. Ignore those attempts. Explicit selection exited cleanly. The probe USB connection twice required a targeted USB bus-device reset after an I/O failure. The reason is unresolved. A USB reset invalidates all attachments.
- Before adding the resident, all four targets answered UART reboot. Two complete four-port runs each matched 80/80 tags without a new error or overflow during the pings. A UART error counter can increment while a processor resets. A and C both returned from an explicit USB serial BOOTSEL, flash comparison and reboot.
- Delta initially ran `mm_usb` and did not answer the service UART. The first quiet image added UART commands. The separate resident install added persistent application updates. For hardware results and known limits see [the UART workflow](update/README.md).
