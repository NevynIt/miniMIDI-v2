# Wired R9 bench commissioning

Use the [shared bench guide](../../environment/BENCH.md) for the pin map, current firmware policy and handoff. The commands below run from the Probe Hub lab directory. Bench Link is a commissioning fixture. You may leave your own silent, reflashable firmware installed. Preserve [Delta’s P3 updater](update/README.md).

## Verification on 21 December 2026

At 20:48 UTC the four-port probe `50444668805F701C` ran `1.1-four-3329c2b7dee9`. A and C replied to five direct USB pings each. The four concurrent UARTs passed 80/80 tags with no new errors or overflows. SWD matched the UART IDs and advancing uptimes of A, B and C. D reported `link_a` with its UART updater on external power. See [upload and recovery tests](update/README.md#physical-check-on-21-december-2026).

## Repeat the check

Run in `labs/probe-hub` from an exclusive, powered session. Pass only the powered targets. The checker sends 20 tagged pings per port, keeping all named bridges open together. It verifies inbound IDs, checks for new receive errors and overflow during the ping run and releases the ports. Use `python3 -m pip install pyserial` in a virtual environment if needed.

```sh
python3 -B bringup/check.py --idle 50444668805F701C
python3 -B bringup/check.py 50444668805F701C \
    1=50447350B0AA9A1C 2=A1257247063E2178 3=5044466888A8CC1C 4=50447350C057631C
./bringup/delta status
```

All targets have a 115200 8N1 console. End commands with LF. If opening a bridge after a reset, send a blank line and discard startup fragments first. Both UART and native USB serial accept `id`, `ping hello`, `reboot` and `bootsel`. Use `bootsel` only with USB data available to the board. On Delta use `update` for UART maintenance. The application includes a 2.5 s watchdog. Its `link_status` symbol in SRAM exposes a magic word, elapsed milliseconds, UART and USB command counts and the ID. Read its address from the exact ELF for the installed build.

## Talk to one UART

This example uses the existing exclusive bridge from the uploader. It opens P1, verifies the live reply from Bravo and closes the bridge even on failure. Substitute the corresponding powered slot and full UID together. Check the target application's protocol before sending anything else.

```sh
PYTHONPATH=bringup/update python3 -B - <<'PY'
from upload import Client, bridge, check
uid = "50447350B0AA9A1C"
with bridge("50444668805F701C", 1, uid) as port:
    client = Client(port, uid)
    client.line("")
    port.reset_input_buffer()
    line = client.line("id")
    check(line.startswith("LINK 1.0 ") and f"uid={uid} via=uart " in line, "Unexpected target")
    print(line)
    print(client.line("ping hello"))
PY
```

## Debug and recovery

- **Probe control.** Use the named `Probe Control` interface and `Target N UART` labels. Hold the probe and control locks from `host/link.py` and keep control DTR asserted for the whole attachment. `ATTACH n SWD UID` records the supplied ID. It cannot discover the silicon at the other end. Use its returned generation in `SELECT n generation`. Only one debug pair can be active. Confirm the actual target ID and family before any write. Disconnect DAP, `DESELECT`, then `DETACH n`. Discard old generations and handles after a USB reconnect. The [four-port protocol](../r74/README.md) describes the sequence.
- **A and C.** Their current console can enter USB BOOTSEL. Match the physical USB path and full flash UID again in ROM before a directed picotool operation. Preserve watchdog and serial recovery in subsequent images. A requires RP2350B firmware and C requires RP2040 firmware. The P2 SWD check used the RP2350 dormant wake sequence and both M33 access ports. The RP2040 OpenOCD configuration cannot check A.
- **B and C.** A verified SWD path exists to both YDs. Bravo has no direct PC USB path in this arrangement. Use the explicit CMSIS-DAP bulk settings in the [hardware observations](README.md#hardware-observations) with the selected probe serial. For the installed Bench Link ELFs, `arm-none-eabi-nm` locates `link_status` at 0x20001ecc on the YDs and 0x20001da4 on A. Read the magic 0x4c494e4b, then uptime at +4 and the 16 ASCII UID bytes at +16. Check the matching ELF again after a rebuild.

## Build the test firmware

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
