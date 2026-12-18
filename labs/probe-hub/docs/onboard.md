# Running the hub on Target 1 through stock debugprobe

Before [installing the hub on the Zero](commissioning.md), the assigned Zero at Linux `3-2` (serial `5044466888A8CC1C`) kept its stock firmware. OpenOCD programmed the bare RP2040 Pico, flash UID `5044187858B16B0C`, over its debug header. The Pico took the role of a hub **with all three downstream slots empty**. The host used only the Zero's USB connection. No additional wires or BOOTSEL entry were needed.

## What ran on the Pico

[The test build](../tests/onboard/CMakeLists.txt) uses `PICO_BOARD=pico`, a generic flash boot stage and a RAM-resident image. It shares the main loop, TinyUSB device and class drivers, CMSIS-DAP implementation, control logic, PIO programs, UART bridges and watchdog with the Zero build. The watchdog pauses during debugger halts. A [test controller](../tests/onboard/controller.cpp) replaces the physical USB driver and injects bus, configuration, line coding and endpoint events. TinyUSB opened 14 non-control endpoints. The physical USB controller stayed disabled.

The [driver](../tests/onboard_hil.py) posts requests and retrieves results over SWD through a 696-byte mailbox in SRAM at `0x20040000`. The Pico runs the high-rate virtual host locally. It measures control latency from delivering an OUT request to collecting the IN reply using the on-chip timer. This excludes real USB transactions, host scheduling and SWD access to the mailbox.

The test ELF identifies itself as `onboard-hub`, `onboard-pio1` or `onboard-led` at source revision `1a19c9020ddc`. The shared `INFO` handler reports the Zero design and the actual Pico's serial. The test ELF has no Zero updater marker. Its BOOTSEL test intercepts the call to ROM and uses a watchdog reboot to keep the Pico accessible over SWD.

## Debugging and recovery

The [full run](results/onboard-hub.jsonl) verified the 53,248-byte programmed span. GDB stopped at `hub::Hub::command` while processing `STATUS`, stepped from `0x20001e14` to `0x20001e16` in SRAM and detached. The Pico completed the request with slot 0, no active session and empty queues.

- **Clock fix.** With both SWD pins requested high, `DAP_SWJ_Pins` originally returned `0x82` instead of `0x83`. A waiting PIO instruction drove SWCLK low again. [The fix](../src/swd.c) pauses the state machine during manual pin control and restarts it for the next transfer. All four combinations read back correctly on each slot, both on the write with a 200 µs timeout and on a later query. Clocking resumed and forced release also worked with the clock held high.
- **Pins.** The active output masks were `0x00c`, `0x0c0` and `0xc00` for slots 1–3. Only the corresponding SWDIO pull was enabled. Release cleared both masks. Resetting empty slots returned `ERR NO_TARGET` in 523, 523 and 518 µs respectively.
- **Interrupted work.** For each switch 1 → 2, 2 → 3 and 3 → 1, the hub refused the initial switch and discarded five deferred packets on forced release. The dispatch count stayed unchanged across all 15 packets. A virtual bus reset cleared selection. An unread DAP reply caused a virtual reconnect and left no pending reply.
- **Stopped clock engine.** OpenOCD disabled PIO0 state machine 0 during an active session. The next sequence failed in 18,025 µs. The pins released, the control path remained available and slot 2 then ran a sequence without a reboot.
- **Handoff.** Delaying the BOOTSEL reply read by 550 ms prevented reboot. Injecting residual pulls on GP9 and GP13 also blocked handoff, even after acknowledgement. With the UARTs under firmware control, shutdown cleared the pins and the ROM intercept recorded `0xb007acac` after receipt of the acknowledgement. A normal reboot and a deliberate hang both recovered. The watchdog test took 2.457 s including host polling and returned to slot 0.
- **Line coding.** Each port accepted 57600 and 115200 baud. The PIO port rejected parity. This intentional failure explains its one pre-existing error at the start of the full load run.

## Serial and control load

[The load generator](../tests/onboard/load.cpp) sends distinct byte patterns through three CDCs at 10,880 bytes/s per direction per port, 94.4% of 115200 baud 8N1. Hardware UARTs loop back internally at 115207 baud. Each PIO receiver samples its own TX GPIO at 115200 baud. The test schedules bytes every millisecond and drains for 150 ms. It checks every position and independently calculates the expected CRC-32 on the host.

Every 100 ms the test rotates slots, connects, clocks SWD, defers one packet, attempts a conflicting selection, forces release, resets an empty slot and checks status three times. Each minute therefore includes 600 intentional discards, 600 empty-slot faults and 1,200 expected rejections. Seven timed control replies per cycle have a 50 ms budget.

| Run | Sent per port | Received on 1 / 2 / 3 | Overflows on 1 / 2 / 3 | Replies | p99 / max (µs) | Stack free (bytes) |
|---|---:|---|---|---:|---:|---:|
| [Default, 60 s](results/onboard-hub.jsonl) | 652,800 | 652,800 each | 0 / 0 / 0 | 4,200 | 679 / 682 | 3,076 |
| [Slot 1 also on PIO, 60 s](results/onboard-pio1.jsonl) | 652,800 | 652,800 each | 0 / 0 / 0 | 4,200 | 679 / 681 | 3,156 |
| [GP16 indicator active, 60 s](results/onboard-led.jsonl) | 652,800 | 652,800 each | 0 / 0 / 0 | 4,200 | 680 / 681 | 3,156 |
| [Port 3 reader paused for 500 ms, 10 s](results/onboard-stall.jsonl) | 108,800 | 108,800 / 108,800 / 107,442 | 0 / 0 / 1,358 | 700 | 679 / 720 | 3,108 |

Each row is one run. All four had zero timeouts and zero new framing errors on each port. In all three continuous runs every byte matched and the CRCs were `a9078cf3`, `6ee145ef` and `fdbb188a`. In the paused run the missing 1,358 bytes matched the overflow counter. The recovered stream passed the CRC check with one gap at offset 58,471. The raw `positional_mismatch` count includes bytes compared at shifted positions after the gap. The other ports continued without loss.

Keep the two hardware UARTs and one PIO pair by default. The alternative consumed two more PIO state machines with no observed benefit at this load. The indicator also had no measurable effect on delivery. Leave it optional. Neither visual output nor the Zero's LED hardware was checked.

## Repeat on the same setup

**This overwrites Target 1 and actively drives its GPIOs.** Use only the assigned, separately powered bare Pico with the debug header attached and no downstream signal wires. The Zero must still be a stock debugprobe. Use the [pinned development environment](operations.md#development) and an existing [stock commissioning record](verification.md#repeatable-physical-tests) for slot 1. The driver requires the assigned serial, physical USB port and saved flash UID. It verifies flash readback for each test image.

```bash
# From labs/probe-hub
set -e
for variant in hub pio1 led; do
    tests/onboard/build.sh "$variant"
done
args=(--serial 5044466888A8CC1C --port 3-2 --bare-target-assigned)
python3 tests/onboard_hil.py "${args[@]}" --variant hub --seconds 10 --stall 500
python3 tests/onboard_hil.py "${args[@]}" --variant pio1 --seconds 60
python3 tests/onboard_hil.py "${args[@]}" --variant led --seconds 60
python3 tests/onboard_hil.py "${args[@]}" --variant hub --seconds 60 --full
```

This historical run left `onboard-hub` idle. A separate SWD check confirmed slot 0, no queued or pending packets, all UARTs disabled, both PIO blocks idle and zero output-enable and pull masks on the signal pins. The later [fixture tests](verification.md#repeatable-physical-tests) replaced this image once the Zero was commissioned.

## Limits

These checks establish RP2040 behavior with a virtual USB controller and bare GPIOs. They cannot establish real USB timing, enumeration, ROM identity, upgrades or rollback on the Zero. No downstream device answered SWD on the test hub. Electrical isolation, external UART links, concurrent programming and effects on other real boards remain [open bench tests](verification.md).
