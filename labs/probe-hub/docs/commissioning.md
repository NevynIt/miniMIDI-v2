# Commissioning the Zero with Target 1

> Historical single-target results. The [current bench](../../environment/BENCH.md) uses a different probe, harness and main YD. Rediscover identifiers and use the `bench` profile.

The only host link was USB to the assigned Waveshare RP2040-Zero at Linux `3-2`. The Pico remained powered on its own supply, connected by its SWD header and ground. There was no target USB access, external UART pair, RUN wire or other Pico. Slot 1 was already bound to flash ID `5044187858B16B0C`. All observations below used the physical Zero.

## Installation and rollback

[First installation log](results/first-install.txt). After the one-time physical BOOTSEL handoff, the ROM's generic descriptor serial was `E0C9125B0D9B`. The uniquely routed picotool device query returned RP2040, 2048K flash and **`5044466888A8CC1C`**, matching the stock probe serial. The updater used that ID on each device command. Installation of rescue with direct USB verification moved from address 47 to 48. A software BOOTSEL request reached ROM at 49 and the full hub returned at 50.

| Hardware-tested image | UF2 SHA-256 |
|---|---|
| [Rescue 0.1](../artifacts/zero/probe-hub-zero-rescue.uf2) | `1d8d2b4dd54c3d2a9993c5abc61a10f163464c8b76b714495abe6dd57fc87b07` |
| [Hub 1.0](../artifacts/zero/probe-hub-zero-hub.uf2) | `df901f3b8cfa2e85763f7c51c07a20797f3f05a648e3367b4abcf673acfc0fc8` |

The [update test](results/update.jsonl) performed a normal reboot and two rounds of rescue → hub → diagnostic → hub. All eight software handoffs acknowledged BOOTSEL. A fresh updater read the persisted journal and used explicit recovery for rescue. All eight loads verified, returned the expected build on the original port and passed self-test. The update sequences took 1.813–2.027 s apiece against a 20 s limit per phase. Idle output-enable and pull masks were zero. There were no timeouts. Interruption during an erase and a second ROM remain [simulated tests](verification.md#offline-evidence). Physical BOOTSEL remains the fallback for a dead USB stack.

The hub exposed CMSIS-DAP v2 on interface 0, Probe Control on 1/2 and the three UARTs on 3/4, 5/6 and 7/8. All four CDC labels and tty nodes matched discovery. The three `PINS` replies matched the [wiring guide](wiring.md) with RUN disabled. Each tty accepted 57600 and 115200 baud without changing any other port or enabling an output. A disabled UART can retain its last hardware rate of 115207. The repeat test compares untouched ports with their prior readings.

## Programming and session recovery

- [Ten cycles](results/hub.jsonl) took 25.615 s including identification, initial fixture installation and empty-slot checks. The hub reported `ERR NO_TARGET` for both empty slots. Target 1 kept the same boot marker and flash while its heartbeat advanced. Each cycle used OpenOCD at requested 3000 kHz, with 15 s per tool invocation. The eleven 8,192-byte programming operations totalled 90,112 bytes. All 42 fixture samples matched the same [stock-run digest](verification.md#physical-target-1-through-stock-debugprobe). Cycle durations were 2.393–2.443 s, mean 2.406 s.
- GDB broke at `tick`, stepped from `0x10000320` to `0x10000322`, detached and left an advancing heartbeat ten times. All ten SWD watchdog resets changed the boot marker. Killing OpenOCD blocked a switch until explicit forced release. All ten reconnects succeeded.
- [Ten interrupted queues](results/queue.jsonl) each left five deferred DAP packets on slot 1. Forced release and selection of empty slot 2 increased the discard counter by five each time. **None of the 50 dispatched.** Each before/after pair confirmed the original Pico's boot marker, advancing heartbeat and programmed flash.
- [Supervisor loss](results/session.jsonl) held a real GDB session quiet for two seconds. Competing select, force-release and reset commands returned busy. After killing the CLI, the supervised OpenOCD lock cleared. The firmware still rejected switching. Forced release left core 0 halted at boot 139 and heartbeat 1,083,134,022. A separate resume advanced the counter to 1,083,971,661 without a restart.

The same [test](../tests/session_hil.py) abandoned a USB Connect reply before each switch. Selection stayed blocked while the reply was outstanding. After forced release the hub detached and re-enumerated once per incident. A fresh USB client on the next slot received exactly the requested DAP firmware information. The original Pico kept running with unchanged flash and boot marker. Recovery below spans the release request through rediscovery and idle diagnostics.

| Switch | Active output mask | Pull mask | Recovery |
|---|---|---|---:|
| 1 → 2 | `0000000c` | `00000008` | 734.330 ms |
| 2 → 3 | `000000c0` | `00000080` | 725.346 ms |
| 3 → 1 | `00000c00` | `00000800` | 721.734 ms |

One persistent PyUSB context in the container still listed address 68 after sysfs reported 69. The test now launches a fresh client per connection under the inherited probe lock. It checks the current route, address and serial again. A new process also matches ordinary CLI use. No control or debug session was reassigned on a timeout.

## Control latency with physical USB

The observer measures elapsed host time from writing `STATUS` through receiving its full line. It opens and verifies the control port before starting each timer. Samples include Linux scheduling and USB, excluding acquisition of the short transaction lock and the opening `INFO` exchange. The budget was 50 ms. Each 15 s run included five complete Target 1 program, readback, GDB and reset cycles with UARTs disabled.

| Profile | Replies | While selected | p99 | Maximum | Timeouts |
|---|---:|---:|---:|---:|---:|
| [Hub](results/control.jsonl) | 1,048 | 710 | 0.588 ms | 0.912 ms | 0 |
| [LED](results/control-led.jsonl) | 1,048 | 705 | 0.627 ms | 0.872 ms | 0 |

Both profiles reported 3,068 bytes of stack remaining. The LED profile kept PIO0 SM1 active. Neither run showed new faults, rejects, stale packets or USB resets. Keep the indicator optional. A single run per build cannot resolve a small speed difference and the lamp's appearance was outside the test.

## Three USB streams without serial wires

A [temporary test build](results/loopback-install.txt), `1.0-loopback-c7dbc11da642`, kept the Zero's UART pins released. The two PL011 peripherals used internal hardware loopback. A test PIO program returned bytes through one machine's FIFOs every ten bit times. This exercises the real USB stack, UART rings, timer service, SWD and scheduling. The [bare Pico experiment](onboard.md) separately covers the production PIO transmitter and receiver. Neither configuration tests external wires.

Both 60 s runs offered 340 distinct 32-byte frames per second on each port, equivalent to 10,880 bytes/s each way at 115200 baud 8N1. Frames include slot, sequence and CRC-16. The host checked the entire returned frame. Each window included 20 actual flash, verify, GDB and SWD reset cycles on Target 1. Each port accepted 652,800 bytes. There were zero new UART framing errors, SWD failures or control timeouts. The reported stack margin was 3,044 bytes on the test build.

| Run | Verified bytes on 1 / 2 / 3 | Overflow on 1 / 2 / 3 | Control samples / while selected | p99 / max |
|---|---|---|---:|---:|
| [Continuous, 46.97 s of SWD work](results/usb-loopback.jsonl) | 652,800 each | 0 / 0 / 0 | 4,118 / 3,196 | 0.887 / 2.920 ms |
| [Port 3 reader paused for 1 s, 46.70 s of SWD work](results/usb-stall.jsonl) | 652,800 / 652,800 / 649,952 | 0 / 0 / 2,788 | 4,130 / 3,182 | 0.883 / 1.897 ms |

Every continuous stream had zero missing or corrupt bytes. The stalled port lost 89 complete frame verifications. Its overflow count of 2,788 bytes plus 60 unparseable bytes during resynchronization accounts for the 2,848-byte shortfall. The parser calls those fragments `corrupt_bytes`. It verified the final frame, sequence 20,399. Both other ports delivered every byte. Host buffering affects how long an application can stall before overflow. Monitor overflow counters and application sequence numbers when loss matters.

### Repeating the internal test

Use the [single-board prerequisites](verification.md#repeatable-physical-tests) and a known working rescue image. This replaces the firmware on the assigned Zero and overwrites the slot 1 fixture. The loopback image stays in the ignored build directory. The test refuses to enable the bridges unless the matching loopback profile and flag are present. Restore the release image when finished.

```bash
# From labs/probe-hub with the release fixture ELF already built
SN=5044466888A8CC1C
args=(--assigned --serial "$SN" --port 3-2 --loopback)
tests/build-loopback.sh
host/probe --serial "$SN" --timeout 20 update build/zero-loopback/hub_program.uf2
python3 tests/usb_hil.py "${args[@]}" --seconds 6 --rounds 1
python3 tests/usb_hil.py "${args[@]}" --seconds 60 --rounds 20
python3 tests/usb_hil.py "${args[@]}" --seconds 60 --rounds 20 --stall
host/probe --serial "$SN" --timeout 20 update artifacts/zero/probe-hub-zero-hub.uf2
host/probe --serial "$SN" selftest
```

## Handback

The [final CLI check](results/final.txt) confirmed `1.0-hub-1a19c9020ddc` on the Zero. The CLI programmed and verified the release fixture on Target 1. Its SWD reset advanced the boot marker from 244 to 245. Rebooting the Zero then preserved 245 and the flash digest while the Pico heartbeat advanced. The Zero returned with no selection, active debug session, queued packets, pending replies, enabled UARTs, pin drivers or pulls on the signal set.

Still open are external UARTs, populated slots 2 and 3, effects on live peers, actual interrupted flash erases and electrical behavior beyond register observations. Use the [build-matched guide](wiring.md) for additional wiring.
