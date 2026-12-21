# miniMIDI application updates over UART

Use this route for routine **Delta** development. The probe sends the application through P3, receives a receipt for each sector and checks that a compatible application answers after reboot. Delta needs power, common ground and the crossed UART pair. Its USB port can stay free. Use the same sequence for new miniMIDI ports. The currently implemented flash layout is for an RP2040 with 2 MiB dedicated to the loader, application and update staging. Other chips need their own layout and first-stage implementation.

## Update the commissioned Delta

Run from `labs/probe-hub` with exclusive access to the powered bench. The short command selects the current probe, slot and target. The uploader uses Python 3 and pyserial. No web service is involved.

```sh
bash bringup/update/build.sh
python3 -B bringup/update/test_update.py
./bringup/delta check build/r9/update/link_b.uf2
./bringup/delta status
./bringup/delta install build/r9/update/link_b.uf2
./bringup/delta status
```

The two example applications `link_a` and `link_b` identify their builds separately. Both run the quiet Bench Link console on Delta. Substitute your own **slot-linked** application UF2 in the install command. An ordinary UF2 beginning at flash offset zero would replace the resident code if copied over USB. The uploader refuses those files. Keep the ordinary RP2040 Bench Link UF2 for B and C only.

For an offline build check run `python3 -B bringup/update/upload.py check "$APP"`. This checks the UF2 family, block order, bounds, vectors and compatibility marker. It prints the padded size and SHA-256 without opening a device. The install path uses the same checks before connecting. Build with Pico SDK 2.1.1, including its TinyUSB and Mbed TLS submodules, GNU Arm Embedded, CMake, Ninja and picotool. Export `PICO_SDK_PATH` before building. The prebuilt kit only needs Python 3 and pyserial on Linux.

**Recover a failed application.** Check `status` for `mode=loader` and install a known application normally. If the running application ignores commands, use `./bringup/delta catch` and press the powered Zero’s RESET once within eight seconds. The resident reads `update` for 800 ms before an application launch. Never drive an unpowered UART. A disconnected target cannot receive an update. `bootsel` enters the ROM USB loader and leaves UART service. With no USB, a board reset or power cycle is then needed.

**Other targets.** Use the generic tool with the intended device's current ID. The direct serial option is for a 3.3 V TTL UART adapter. Use one driver per input. Disconnect the probe's pair when using the adapter. Keep supply pins separate.

```sh
python3 -B bringup/update/upload.py --probe "$PROBE" --slot "$SLOT" --uid "$TARGET" status
python3 -B bringup/update/upload.py --port "$ADAPTER" --uid "$TARGET" install "$APP"
```

## Bring another miniMIDI application

1. Build for RP2040. Include [application.cmake](application.cmake) and call `minimidi_uart_application(my_target)` after `add_executable` and before `pico_add_extra_outputs`. Use the usual SDK `.uf2` output. This places boot2 at 0x10010000 and the vectors at 0x10010100. The resident starts the application from its vectors.
2. Include [service.h](service.h) in one source file on core 0. Keep UART0 on GP0 TX and GP1 RX at 115200 8N1 with a pull-up on RX. The loader leaves a watchdog running on entry. Set up a fresh watchdog and service it from the healthy foreground loop. Reserve watchdog scratch register 2 for the update request.
3. Accept LF-terminated `id` and `update`. Report a single line containing `chip=RP2040 uid=<16 uppercase hex> via=uart mode=app layout=MM-RP2040-V1`. Include a build identifier. On `update`, quiesce application I/O, send `OK update` plus LF, drain TX, then call `mm_request_update()`. Preserve the USB serial `bootsel` and reboot controls when native USB is present.
4. Once the service is ready, call `mm_confirm_boot()` before starting a second core or DMA that can read flash. If confirmation fails, call `mm_request_update()`. A first start writes the health page once. The existing [application](../main.c) shows this order. A marker declares compatibility. It cannot prove the application actually serves updates. Test two successive installs and a reset before handing a new build to others.
5. For a fresh, compatible compute Zero, make one initial USB ROM install of `build/r9/update/bootstrap.uf2` on the intended **target**. Disconnect the external 5 V lead before connecting PC USB. [Waveshare documents the direct connection to VUSB](https://www.waveshare.com/wiki/RP2040-Zero). This 64 KiB package clears the installed manifest and opens the recovery console. Then use UART for applications. Keep this recovery UF2 away from the probe.

## What survives a failure

| Flash offset | Contents |
|---|---|
| 0x00000–0x0EFFF | Resident. No packet can select it as an erase or write destination. |
| 0x0F000–0x0FFFF | Manifest and separate attempted-boot and confirmed-boot pages |
| 0x10000–0x1FFFFF | Application grows from the bottom. Temporary staging uses the top of the same range. |

There are 496 sectors of 4 KiB available for the application and staging combined. Keep unrelated storage outside this range. The default install refuses to overwrite a live application during transfer. If both builds cannot fit together, `--replace` explicitly allows the resident to invalidate the old application before receiving the new one. An interruption in that mode requires another transfer.

In a staged install the old application remains intact until activation. An inactivity timeout or invalid frame resets the board. During activation the resident clears the manifest, copies the verified image down in ascending sector order, checks it again and publishes the manifest last. A failed copy, missing manifest, bad digest or unconfirmed trial leaves the recovery console available. Once copying begins there is **no guarantee of rollback to the old application**. The first-stage recovery code is the fallback. No hardware write protection is assumed. A raw USB or SWD write, or arbitrary application code writing flash, can overwrite it.

## Wire contract

This uses Stack Boot R73's sector framing and R41's vector handoff with a new offer and boot policy. There are no YD straps, board IDs, song data or fixed application hashes compiled into the receiver.

- The application resets into maintenance on `update`. The console reports `mode=loader`. Send `upload` over UART and wait for `READY`.
- Requests consist of ASCII `Us`, a big-endian 16-bit body length including the CRC, then a 16-bit sequence starting at 1, an opcode, payload and CRC-16/CCITT with initial 0xFFFF. Each 60-byte receipt has the same sequence, 56 zero-padded ASCII bytes and the CRC. Keep DTR open until the receipt returns.
- `B` opens a staged install. `X` additionally permits replacement if staging would overlap. The 66-byte offer carries the layout name padded to 16 bytes, 16 ASCII UID bytes, a big-endian sector count and the binary SHA-256 digest. The digest covers the exact UF2 payload padded to 4 KiB with 0xFF.
- `D` carries a big-endian 16-bit sector index and 4096 bytes. Every sector is read back before ACK. Repeat the offer with `H` to verify and `G` to activate. An incomplete frame has a five-second timeout. Restart interrupted uploads from zero.

This is for a trusted wired operator. The ID, marker, CRC and digest catch mistakes and corruption. They do not authenticate a sender. No signing or pairing key is embedded.

## Physical check on 21 December 2026

Delta on P3 reported RP2040 flash ID `5044466888A8CC1C` and 2 MiB. The following results are for this Zero only. Alpha, Bravo and Charlie retain the standalone Bench Link programs.

| Check | Observation |
|---|---|
| First installation | Installed the 64 KiB bootstrap via the borrowed PC USB cable. Verified it before reboot. The empty manifest selected the loader. |
| Application changes | P3 installed `link_a`, then `link_b`. Each image occupied seven sectors. The first transfers and verification took 2.65 and 2.72 s at 115200 baud, excluding resets and activation. |
| Interrupted or wrong upload | Aborted after one sector, corrupted a frame CRC, offered another device ID and changed a payload byte with a valid frame CRC but wrong final SHA-256. In each separate test, the resident returned to the previous confirmed `link_b` before activation. |
| Failed first boot | An 8 KiB test image stalled before confirmation. The watchdog returned to maintenance. A second reset also stayed there. P3 installed `link_a` and a subsequent reset confirmed it still ran. |
| Independent flash comparison | A USB ROM comparison matched the exact 64 KiB bootstrap area including the new manifest and trial and health pages, and matched the app UF2. Comparing the SDK's raw `resident.uf2` first showed different tail padding. The delivered bootstrap fills unused space with 0xFF. |
| P3 alone as transport | Repeated `link_a → link_b → link_a` with the uploader restricted to opening only the probe control and P3 device nodes. Transfer and verification took 2.71 and 2.72 s. The PC cable remained attached to Delta for power. |
| Restored wiring, Delta off USB | The PC saw only the probe, Alpha and Charlie among the bench boards. The probe sampled the UART lines with inputs only using a temporary SRAM program, then returned to the installed four-port firmware. Delta started the previously confirmed app on external power. Two normal P3 installs, `link_b` then `link_a`, each transferred and verified 28,672 bytes in 2.72 s. The PC USB assignments stayed unchanged. |
| Powered reset | Sending `update` about 200 ms after a UART-requested reboot caught the resident before the app. A normal reboot then launched `link_a`. |
| Counters | Closing the host serial session too early during the first bad-CRC test dropped queued data. Repeated the test after allowing the UART to drain. On a subsequent instrumented install, the P3 overflow counter held at 2113 throughout. The error counter went from 35 to 36 while entering the loader, stayed at 36 through the offer, seven sectors, digest verification and activation receipt, then rose to 38 during restart. Compare counters within a phase. |

The kit's `link_a.uf2` SHA-256 is `e42f5a6e35efac3107231d27976c17450233af533e5a743dd7efef574491da2b` and `link_b.uf2` is `bf2727c827c403100fd423f3b54dcf041056c25980cdc754801b863b218d5fae`. The wire digest covers the padded application bytes and differs from the UF2 file digest.

Offline tests covered the bootstrap extent, UF2 validation, framing, receipt corruption and a device-free preflight. A separate C++ CMake target linked against the same application hook and passed the image check. The application marker verifies layout compatibility only. Exercise the service on each new firmware. Large images, `--replace`, loss of power while copying and an RP2350 layout remain untested.

**Handback at 20:42 UTC.** Delta runs `link_a` on external power with the resident in place. The PC cable is back on Charlie. All four named targets passed 20/20 tagged pings each on concurrent bridges. The counters stayed unchanged during the pings. After the probe's return from SRAM, P3 counted six UART errors across the two update cycles including resets and zero overflow. All other ports showed zero errors and overflow. The last self-test passed. All four UART bridges were off, SWD deselected and the output-enable and pull masks clear. No serial or debug handles remained open. No host service is needed to keep the resident available.
