# R74 · Four sockets on a spare RP2040-Zero

**Offline rehearsal passed. Physical qualification is open for R49.** Use the dedicated **four** profile on a separately assigned spare. The installed three-YD harness uses **bench** with different pin assignments. R74 did not open a device, contact a server, change the service or run a target.

[Interactive rehearsal](https://ai.dweomyr.it/minimidi/probe-hub/simulator.html?four) · [One-page front and rear guide](connectors.pdf) · [Pin list](connectors.csv) · [Spare UF2](../artifacts/zero/probe-hub-zero-four.uf2) · [SHA-256](../artifacts/zero/probe-hub-zero-four.uf2.sha256) · [ELF](../artifacts/zero/probe-hub-zero-four.elf)

**Try the failure case.** Select P2, queue a simulated write and swap P2 with P3. The old queue disappears and SWD releases. Select P2 again and retry the old write. Check that the replacement has zero writes. Both YDs are RP2040s with synthetic IDs differing only in the final digit. A fresh request succeeds. Move the UART-only Zero to P2 and try again. Drop the owner to release all four bridges.

## One connector convention

Look into each **panel socket**, key up. I chose pin 1 on the left. Looking from the wire side reverses that order. With the probe component side up and USB at the top, read clockwise from GP0. For rear right-angle headers, mirror the drawing left to right with USB still up. Read the GP numbers as GPIO labels.

| Socket | 1 · TX | 2 · RX | 3 · SWCLK | 4 · SWDIO | 5 | Engine | Front, USB up |
|---|---|---|---|---|---|---|---|
| P1 | GP0 | GP1 | GP2 | GP3 | GND | UART0 | Right edge downward |
| P2 | GP4 | GP5 | GP6 | GP7 | GND | UART1 | Right edge downward |
| P3 | GP9 | GP10 | GP11 | GP12 | GND | PIO1 TX/RX | Short edge right to left |
| P4 | GP26 | GP27 | GP28 | GP29 | GND | PIO1 TX/RX | Left edge upward |

- Bring a separate return from every contact 5 to **true common ground**. Each edge group supplies just the four signals. GP13 beside P3 is a signal. Leave GP8, GP13–16, supply pins, RUN and underside pads unused. Keep GP15 for the USB workaround and GP16 for the onboard LED. The keyed panel requires separate routing. The drawings show orientation only.
- **YD-RP2040** — contact 1 to GP1 RX, contact 2 from GP0 TX, then labelled SWCLK, SWDIO and GND. Its debug 3V3 stays open. Use the [YD header labels](../docs/wiring.md#finding-the-pins).
- **WeAct RP2350B** — contact 1 to the reserved GP33 RX, 2 from GP32 TX, then SWCLK, SWDIO and GND. Verify UART0 configuration and connector silkscreen for the actual board. Preserve GP40/41 for the other UART.
- **Compute Zero** — proposed UART0 with 1 to GP1 RX, 2 from GP0 TX and 5 to GND. Leave contacts 3 and 4 open. The dedicated probe Zero remains a separate device.
- Use 3.3 V logic, independent supplies and common ground. Verify wiring and ground continuity with power removed. Keep an unpowered or uncertain target undriven. This five-wire design has no power sense, isolation, automatic swap indication or power feed.

The primary checkout at `012b0d6f2bf6` documents the four equal sockets, the fit study and the serial reservations in `labs/orchestration/rounds/R32-B4.md`, `R32-B5.md` and `R32-B3.md` respectively. The compiled [pin table](../src/pins.h) and actual linked descriptors are checked against the CSV. No musical role is assigned by socket number.

## Firmware and attachment lifetime

The spare runs **one** `1.1-four-3329c2b7dee9` image regardless of target family, capability or position. The Zero is an RP2040. The WeAct and three RP2040 targets here are simulated. No target firmware, RP2350 timing or external PSRAM access was needed. A fitted 8 MiB bank would contribute zero bytes to this probe.

Use the spare's own serial and exact product `Pico Debug Hub 4 (CMSIS-DAP)`. CDC 0 is control, CDC 1–4 are the sockets. Control interface numbers are 1, 3, 5, 7 and 9 with the paired data interface immediately after each. CMSIS-DAP v2 stays on interface 0. The installed three-port CLI and updater deliberately reject the distinct product and UF2 marker. A spare-specific physical host adapter remains an R49 check. Never edit the installed registry to make a spare appear to be a three-port probe.

The [protocol](../docs/protocol.md) remains unchanged for existing profiles. The spare reports `profile=four proto=2`. An exclusive owner holds control DTR for the session. It must verify power, family, full UID and attachment independently **before** enabling any path. The model supplies those observations. The probe records a trusted owner's assertion. It cannot detect an unannounced replacement on the cable.

Example with simulated UID B700000000000002 and a freshly started spare, using uppercase lines terminated by LF. The first generation would be 1. Always use the returned generation.

```text
ATTACH 2 SWD B700000000000002
OK ATTACH slot=2 uid=B700000000000002 generation=1 mode=SWD
UART 2 ON 1
SELECT 2 1
```

- `ATTACH` leaves the pins released. `UART` in place of `SWD` allows only serial. Duplicate UIDs, invalid IDs and occupied sockets are refused. The family check belongs to the owner. A matching UID alone does not grant permission.
- A fresh generation is required to enable UART or reserve a debug port. The owner checks its own session, socket, family, complete UID and generation again before dispatch. Tokens restart at probe boot. Never carry work across a reconnect. The ordinary CMSIS-DAP bulk protocol has no per-write UID field.
- DAP Connect drives only the selected pair. Finish or discard queued work before switching. Disconnect followed by `DESELECT` releases SWD without resetting or resuming a target. `RELEASE FORCE` invalidates the current debug epoch. Neither action interrupts unrelated UARTs.
- Close and drain the affected client, `DETACH 2` and verify release before a physical exchange. This drops that attachment, stops its UART and invalidates selected debug work. Recommission even for the same UID. Close old OS handles and recheck all in-flight USB data in R49. Losing control DTR or USB clears all four attachments. A stopped application holding DTR open is a separate failure case.
- The spare refuses the generic target `RESET` and DAP ResetTarget. The original RP2040 watchdog memory writes are excluded. Family-specific halt, recovery and programming need separate qualification against verified identity. The probe retains its own 1.5 s watchdog, control BOOTSEL and physical BOOTSEL.

## What fit

[Linked checks](results/linked.txt) use the pinned Pico SDK 2.1.1, TinyUSB and Debug Probe v2.3.1 dependencies. A separate regression build also checked the installed pin map, including reversed SWCLK/SWDIO on B. The installed UF2 stayed byte-for-byte unchanged.

| Zero resource | Spare four-port image | Remaining |
|---|---:|---:|
| Flash | 51,844 bytes | 2,045,308 of 2 MiB |
| SRAM | 89,164 static + 2,048 minimum heap + 4,096 stack | 175,028 of 270,336 bytes before runtime growth |
| USB DPRAM | 2,240 bytes | 1,856 of 4,096 |
| USB configuration | 6 functions, 11 interfaces, 17 non-control endpoint addresses | Highest endpoint number 11 |
| PIO0 | 1 SWD state machine, 11 instructions | 3 machines, 21 words |
| PIO1 | 2 TX/RX pairs, 14 instructions shared | 0 machines, 18 words |
| DMA | 0 channels | All free |

USB starts its dynamic endpoint buffers at 0x180 according to the SDK's `usb_device_dpram_t`. Count both fixed EP0 buffers, twelve double-buffered bulk directions and five rounded interrupt endpoints. The earlier calculation started at 0x100 and understated both profiles by 128 bytes. The bench now accounts for 1,920 bytes. PIO UARTs use 8N1 with independent clocks. [The linked instruction test](../tests/check_usb.py) checks all byte values, three sample phases and nominal and ±2% baud skew. Actual service headroom, stack high-water marks and electrical timing require the spare.

## Rehearsal and overload

[Native](results/native.txt) · [ASan and UBSan](results/sanitizers.txt) · [WASM under Node](results/wasm.txt) · [Browser](results/browser.txt)

The [fixture](rig.cpp) uses the same [control state](../src/core.cpp), [DAP validation and queue](../src/dap.cpp) and [bounded serial transfers](../src/serial_flow.hpp) as the firmware. Only the electrical endpoints, identity and power observations, clocks and USB servicing are modelled. There is no physical USB enumeration, real debugger or target memory access.

The test covered all 16 target/socket placements, 12 permitted debug routes, four UART-only refusals, power withheld, family mismatch, same-family exchange, duplicate UID, same-UID replug, blocked switching, queued, delayed and already-popped stale work, queue exhaustion and owner loss. The route checks delivered 13 expected simulated writes, none to a wrong target. Invalidations rejected or discarded 12 stale DAP packets.

Each 60-second run generated 691,200 bytes in **each direction on every socket** at 115,200 baud, 8N1. A 75 µs serial tick moves up to 16 bytes each way. A 1 ms host poll moves up to 128. Each direction has its own 2,048-byte ring. A single DAP session rotated every 100 ms through three debug-capable peers, 600 sessions per run. The UART-only peer changed positions between runs. Across the three runs, every socket carried SWD under serial load.

| P4 host read pause at 30 s | Debug rotation | P4 RX peak | P4 delivered | Lost P1 / P2 / P3 / P4 | Native control p99 / max |
|---|---|---:|---:|---|---:|
| None | 1, 2, 3 | 13 | 691,200 | 0 / 0 / 0 / 0 | 0.27 / 10.37 µs |
| 100 ms | 2, 3, 4 | 1,164 | 691,200 | 0 / 0 / 0 / 0 | 0.18 / 3.64 µs |
| 250 ms | 1, 3, 4 | 2,048 | 690,356 | 0 / 0 / 0 / 844 | 0.19 / 2.95 µs |

The 250 ms pause contained 2,880 nominal byte times plus the previous poll’s backlog and clock rounding. The test checks the arrival count since the last successful poll. All delivered bytes matched after recovery. No TX loss. Control timing covers 60,000 native STATUS/DIAG handler calls per run, with zero exceeding 50 ms. It excludes transport and real-time scheduling. The 2,048-byte RX ring alone buys about 178 ms when empty. Silicon FIFO, TinyUSB, OS buffering, interrupts and host stalls can change the physical threshold.

## Offline reproduction

From `labs/probe-hub`, use the pinned toolchains in this checkout, C++17, CMake/Ninja, Arm GCC, Python 3 with pyserial, Emscripten, Node and Chromium with Playwright. The build only creates the spare artifacts. The three-port regression image stays under `build/r74`.

```sh
bash r74/build.sh
bash r74/test.sh
bash r74/wasm.sh
python3 -B r74/page.py --check
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r74/browser.py
PROBE_STATE="$PWD/build/r74/test-state" PYTHONDONTWRITEBYTECODE=1 bash tests/offline.sh
```

To refresh the embedded simulation, run `python3 -B r74/page.py` after rebuilding the WASM. The browser check intercepts all requests and serves only local files at root and simulated lab paths. It checks both simulators, 320–1350 px widths, the CSV, single-page print layout, swap and stale-write scenario, release and the index link. The existing lab page links to `simulator.html?four`. No new HTTP route or operator command was added. The authenticated live service was intentionally left unqueried.

## R49 handoff

1. Use a separate spare Zero and assigned targets. Keep the operating three-port rig in place. Check pin orientation, GND continuity, isolation, voltage, cable keying, header clearance, boot and both power orders before enabling any signals.
2. On the spare, verify USB identity and all five CDC interfaces by label and probe serial. Check that USB BOOTSEL, the reboot watchdog and physical recovery work. Preserve recovery on unprobed targets.
3. Establish trusted observations of family and full UID with writes disabled. Commission intrusive identification separately if required. Rehearse target replacement and controller loss, including late OS traffic. Verify safe pin release electrically through startup, suspend, disconnect, forced release and reset.
4. Exercise each family on each socket, a UART-only Zero, real four-way serial traffic with one selected debugger and stale requests. Repeat the two pause tests, measure actual losses and control latency and check PIO errors, overrun and stack counters. Qualify family-specific tools independently.
5. Give R52 the verified cable order, physical limitations, recovery procedure and measurements. Final rotation of the new rig belongs to R52. No hardware resources were acquired for R74.
