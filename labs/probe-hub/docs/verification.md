# Verification, risks and technical debt

See the [current handback](../../environment/BENCH.md) for the installed three-YD harness. The [physical hub report](commissioning.md) covers the Zero release `1a19c9020ddc`, RP2040 target fixture `c2efc8007872` and a separate USB loopback build. All runs in that report used only the USB cable to the assigned Waveshare Zero. The original stock probe tests and the [bare Pico experiment](onboard.md) preceded installation.

| Evidence | Completed | Open |
|---|---|---|
| Offline | Pinned reference build, seven Zero builds, native command and failure tests, host updater tests, ring load, compiled pin and USB checks, browser and stock-demo builds | Electrical timing and actual USB service cannot be inferred. |
| Target 1 through stock debugprobe | Commissioning, repeated flash and readback, watchdog resets, GDB, killed OpenOCD, competing clients and reconnection | The stock probe has no slot selector, new control CDC or hub updater. |
| Hub code on a bare Target 1 | GDB, real PIO pin control, UART loopbacks, queue isolation and restart tests with a virtual USB controller | Physical USB and downstream devices were absent. See [measurements](onboard.md). |
| Target 1 through hub firmware on the Zero | [First installation, reboot, upgrade, rollback, forced release, empty slots, GDB, repeated SWD programming and reset, USB timing](commissioning.md) | Interrupted erases remain simulated. |
| Three simultaneous USB streams on the Zero | [USB loopback alongside Target 1 programming](commissioning.md#three-usb-streams-without-serial-wires) | Internal loopback omits external UART wiring and PIO waveform generation. |
| Long-edge Zero and shared YD firmware | Offline checks. Compared the compiled pin table to the guide, exercised all 16 pairs of role samples, checked UART replies with simulated devices and matched the YD ELF and UF2 flash contents. | Electrical margins and reset behavior require separate checks. |
| YD console `1cde8cb4424d` | Native parser and host tests. Ran the ARM payload from `main` in Unicorn with simulated inputs for all four jumper codes. Checked exact UART output, valid and corrupted binary frames containing commands, and arguments at the watchdog and ROM entry points. | GPIO, UART hardware, SDK initialization and reset effects were simulated or bypassed. Verify actual restart, USB enumeration and a second [identity query](operations.md#yd-commands-over-uart) on hardware. |
| Installed bench profile and three UARTs | Probe and A previously matched their UF2s via USB. [All three YDs](#three-yd-reachability) passed physical identity and SWD readback checks. [All 54,000 frames](results/stress.jsonl) checked out with B under concurrent SWD reads. | B’s earlier isolated read failure remains unexplained. |
| Shared silent workbench and temporary applications | [Physical notebook](quiet-bench-results.md) covers flash verification, B’s UART and BOOTSEL recovery, inter-board transfers, USB, camera checks, readback and measured failure cases. | Card locked. USB startup and playback deadlines have separate limits. Speaker outputs remain disabled. |

## Three YD reachability

The [later physical experiments](quiet-bench-results.md) cover programming, remote recovery, inter-board traffic, host devices, visual controls and measured limits. The following records the initial UART-only baseline.

On 19 December 2026 at 00:34–00:36 UTC, the Zero on `3-1` reported serial `E6625887D3712437`, profile `bench` and build `1.0-bench-6584c859e5bb`. The self-test and all three pin tables matched the [installed wiring](wiring.md#long-edges-only).

| Slot | UART role | Flash UID from UART and SWD | Running build from SRAM |
|---|---|---|---|
| 1 | A · 0 | `5044187888936B1C` | `yd-A-1cde8cb4424d` |
| 2 | B · 2 | `50447350C057631C` | `yd-B-1cde8cb4424d` |
| 3 | C · 1 | `5044187858B16B0C` | `yd-C-1cde8cb4424d` |

With all three bridges enabled at 115200 8N1, three rounds of the single-byte `?` query returned nine matching identities. Each bridge sent 3 bytes and received 108 bytes during this check. All three reported zero errors and overflows. C’s UID also appears in the historical single-target log below. Use the current probe and slot mapping.

OpenOCD detected both Cortex-M0+ cores per board. Two reads of the 88-byte fixture state at `0x20040000` showed advancing heartbeats on every board. The 18,688 bytes at `0x10000000` matched all 73 payload blocks of [the YD UF2](../artifacts/probe-hub-yd.uf2) on every board. On B, the first read at a requested 3000 kHz failed at `0x100048f0`. Ten further reads at 3000 kHz and ten at 1000 kHz all matched. The cause remains unknown.

No target was halted, reset or flashed. Boot counters stayed at 1. The slot registry was unchanged. Handoff showed slot 0, no pending DAP work, UARTs off and probe output enables and pulls clear. The live camera showed the pad grid, the strip and a dark display area. No output patterns or APC communication were tested. No images were retained.

## Physical Target 1 through stock debugprobe

The probe appeared at Linux `3-2`, `2e8a:000c` with serial `5044466888A8CC1C`. OpenOCD saw CMSIS-DAP v2, version 2.0.0, six buffers and both Cortex-M0+ cores. SWD reported DPIDR `0x0bc12477` and DLPIDRs `0x00000001` and `0x10000001`. The Pico's flash UID was `5044187858B16B0C`. These are three different forms of identification.

- [Release fixture run](results/stock.jsonl) — 26.447 s at requested 3000 kHz, 15 s per tool invocation. One initial installation and ten repeated 8,192-byte flash/readbacks, 90,112 programmed bytes. Ten complete cycles took 2.5111–2.5529 s each, mean 2.53194 s. All ten broke at `tick`, stepped from `0x10000320` to `0x10000322`, detached and advanced the heartbeat. All ten watchdog resets changed the boot marker. All ten deliberately killed OpenOCD processes were followed by successful reconnection. No timeouts or unexpected digest changes. Forty post-installation samples gave the same full-sector SHA-256, `31890ecc7484cca9b6cb3e4e04e3202157de4e332959198dc1d57934f5aa3eee`.
- [Reset recipe](results/registers.jsonl) — Ten additional repetitions at requested 1 MHz with a 1 s DAP transaction bound and 150 ms settling. The stock probe replayed the dormant activation, TARGETSEL, DP/AP operations and watchdog writes used by the hub. All ten changed the boot marker with identical flash. DAP transaction groups took 11.497–20.631 ms including host USB round trips. The 4.049 s run includes SWD sampling. This is independent evidence for the register sequence only.
- [Reset comparison and contention](results/compare.jsonl) — Five alternating trials per method, identical fixture and 200 ms settling. Both methods returned both cores to `running`, changed the boot marker and advanced the heartbeat every time. OpenOCD invocation times excluding settling were 248.103–261.325 ms for SYSRESETREQ and 132.777–137.772 ms for the watchdog. The watchdog covers the reset domains used by the SDK and was quicker here. All five competing CLI attempts returned busy while a quiet server owned the probe. After the server was killed, the next sample succeeded.
- A comparison during development found 20 bytes of final-page padding that differed between ELF and UF2. The CLI now matches the SDK's zero padding through the last page, then pads the erased sector with `0xff`. The release fixture run above was repeated after this correction. The test suite compares the two formats when the fixture ELF is available.
- One RX byte appeared at startup in the fixture samples. A floating input or startup transition can produce activity. There were no verified UART frames. This does not establish a serial connection. External UART loss, overflow and corruption remain **unmeasured**. USB control timing was measured later on the hub.

## Offline evidence

Run `tests/offline.sh`. It never opens bench hardware. Build the fixture first for the optional cross-format check.

- ASan/UBSan native tests cover 10,000 queue interruptions and 3,000 complete lost-client sessions, malformed packets, reset with an unavailable target, simulated power loss, late completion and post-release delivery. A deliberately crossed 1/2 physical mapping is detected by counting writes on the actual simulated recipients. The in-memory model has no analog behavior.
- [126 raw OUT requests](../tests/openocd.hex) were captured at OpenOCD 0.12.0's libusb submissions to the assigned stock probe during `init; mdw 0x20040000 16; shutdown`. The native test replays this sequence through the actual hub packet parser with an instrumented backend. The uninterrupted trace is accepted. At each of 126 cut points, forced release followed by selecting slot 2 rejects the old packet and a late USB completion. There were 14 Connect and 14 Disconnect packets in a single client invocation. This is why the host lock spans the whole operation.
- 25 Python tests cover the CLI, host transactions and recovery. The CLI talks to the compiled C++ control engine over a raw pseudo-terminal, including serial mismatch, overlong input, BUSY and ownership during read-only queries. Other tests exercise discovery and journal logic against synthetic devices. They include a second ROM, missing assigned port, duplicate route, wrong UID, address reuse inside the load, interruption during programming, erased first pages, changed build, missing picotool, restoration of the retained image and a lost acknowledgement. In the model, ambiguous routes made zero helper calls. Wrong UID gave zero flash writes. An interrupted write could affect only the recorded board. Recovery required a fresh check. A real subprocess test kills the supervising process before a delayed simulated write and verifies that the child cannot finish it. Pseudo-terminals check valid framed replies and detection of a deliberately corrupted frame.
- [Linked checks](../tests/check_usb.py) verify CDC interface associations, endpoint uniqueness, DPRAM budget and GPIO table against the wiring guide. They also check PIO program encodings and model all 256 bytes at three sample phases and −2%, nominal and +2% period skew. These are digital timing calculations. [Memory results](results/resources.txt) and stack assumptions are described in [architecture](architecture.md#linked-resource-budget).
- Both demo UF2s passed `picotool info -a` with the respective `pico` / `rp2040` and `pico2` / `rp2350-arm-s` pairings. A second clean build of unmodified debugprobe reproduced the pinned baseline digest. A clean derivative build reproduced all nine UF2s, the RAM helper and WASM byte for byte. The hub UF2, ELF, version string and checksum are separate from the demos.
- [Browser test](../tests/browser.py) passed at 1360×940 and 390×844 in Chromium. It exercises denied switching, discard, a successful transfer, simulated power failure, malformed input and clearing the log. The page and WASM were fetched over the container's network address. Source requests are rejected and HTTP has no command handler. The authenticated host proxy was outside this test.

### Buffer and indicator experiment

[Raw run](results/buffers.txt). Each row models 60 s of three simultaneous full-duplex 115200 baud 8N1 streams, 691,200 offered bytes per port per direction. The deterministic model services at 1 ms intervals, limits copies to 128 bytes and times 60,000 native control calls with a 50 ms budget. It uses the firmware rings and command parser on the test PC. The last reader stalls once halfway through each run.

| Capacity per direction | Drops at 0 ms | Drops at 100 ms | Drops at 500 ms |
|---|---:|---:|---:|
| 256 | 0 | 907 | 5,515 |
| 2,048 | 0 | 0 | 3,723 |
| 4,096 | 0 | 0 | 1,675 |

All drops were confined to port 3 RX. Ports 1 and 2 dropped zero bytes in every run. All three TX paths delivered all bytes. There were zero mismatches among delivered bytes and zero control budget overruns. At 2,048 bytes without a stall the measured native p99/max were 180/4,380 ns with the indicator off and 180/3,090 ns with 1,200 indicator updates. Simulated LED updates left all loss counts identical in the three matched runs. The measured intervals include scheduling the color word, without physical PIO or USB. The maximum difference is too small to infer a hardware speed improvement.

Use 2,048 bytes. It absorbs the 100 ms interruption in this model and saves 12 KiB across six rings versus 4,096. Neither size covers a 500 ms stoppage. Base diagnostics on counters and frame IDs. Keep the optional LED off to save its state machine and avoid depending on a human observer.

## Repeatable physical tests

**Historical single-Pico procedure.** These commands and alternative profiles target the old harness. They can overwrite the YD fixture. For the [installed bench](../../environment/BENCH.md) follow the [current procedure](operations.md#long-edge-wiring-and-yd-roles).

These commands are destructive. Use the assigned port, serial and actual populated slot count, and only the Zero USB link. Run from the lab directory. The scripts emit timestamped JSON lines. Preserve stderr and the exit code. For each new build run one short cycle first. Stop on identity mismatch or unexpected peer change.

```sh
HUB_REV=c2efc8007872 tools/build.sh target    # build the release fixture and GDB symbols
SN=5044466888A8CC1C
PORT=3-2
args=(--assigned --serial "$SN" --port "$PORT")
# For raw DAP tests if PyUSB is missing from your environment
python3 -m pip install --target build/pytools pyusb==1.3.1
export PYTHONPATH="$PWD/build/pytools${PYTHONPATH:+:$PYTHONPATH}"
# Only while stock firmware is still installed
python3 tests/hil.py "${args[@]}" --stock --rounds 10
python3 tests/reset_hil.py "${args[@]}" --rounds 10
python3 tests/compare_hil.py "${args[@]}" --rounds 5

# After first installation and successful idle checks on the hub
python3 tests/update_hil.py "${args[@]}" --rounds 2
python3 tests/hil.py "${args[@]}" --slots 1 --rounds 10
python3 tests/queue_hil.py "${args[@]}" --slots 1 --rounds 10
python3 tests/session_hil.py "${args[@]}"
python3 tests/usb_hil.py "${args[@]}" --seconds 15 --rounds 5

# Only after all three slots have been connected and assigned
python3 tests/hil.py "${args[@]}" --slots 3 --rounds 10
python3 tests/queue_hil.py "${args[@]}" --slots 3 --rounds 30
python3 tests/streams.py --wired-and-assigned --serial "$SN" --port "$PORT" --slots 3 --seconds 60
```

- `update_hil.py` starts idle, checks output enables, pulls and stack margin, reboots, downgrades to rescue via a fresh recovery instance using the saved journal, upgrades to hub, installs diagnostic and restores hub. Each phase has a 20 s bound. Actual interrupted erases are simulated only. The [tested rescue digest](commissioning.md#installation-and-rollback) is the recovery baseline.
- `hil.py` inventories the whole set using the halted-core helper before the first erase. It rotates programming, readback, breakpoint, step, resume, watchdog reset and process death. It checks empty slots 2 and 3 with one board present. With three boards it compares peer boot, heartbeat, identity, build and the complete programmed fixture span before and after each turn. The SWD witness is an 88-byte record at `0x20040000`. A snapshot can miss a very short pause. Check peer serial continuity as well.
- `queue_hil.py` leaves five deferred DAP sequence packets behind, drops the USB client, forces release, changes slot and compares both the discard and dispatch counters plus all populated peers. It requires PyUSB as does `reset_hil.py`. Neither needs a physical UART.
- `session_hil.py` kills the CLI with GDB halted, checks recovery, explicitly resumes the fixture and leaves an unread USB reply on each slot in turn. It intentionally disconnects USB. `usb_hil.py` samples control latency while flashing, debugging and resetting Target 1. See the [internal loopback instructions](commissioning.md#three-usb-streams-without-serial-wires) for the separate USB traffic build.
- `streams.py` requires confirmed wired pairs and running fixtures. Each request and reply is 32 bytes including direction, slot, little-endian sequence, eight ID bytes, payload and CRC-16/CCITT with seed `0xffff`. Each port offers 340 frames/s (10,880 bytes/s in each direction) at 115200 8N1. Before load it varies line coding between 57600 and 115200. It runs one normal window, one with the last reader paused for 1 s, then one per programmed slot with all three streams active. The selected Pico can lose data during its deliberate halt and reboot. Peers must have no gaps, corruption, overflow or errors. The test records the paused port separately and requires recovery. A separate observer measures STATUS p99 and max against 50 ms, counts timeouts and requires samples during selection. Host kernel buffering can mask the reader stall.
- With only the Target 1 UART confirmed, run `streams.py` with `--slots 1`. Repeat unchanged on `hub`, `pio1` and `led` using `probe update` between runs. Restore `hub` afterwards. Never test a connected unpowered board. The missing-slot experiment is distinct.

## Risk register

| Exposure | Mitigation and remaining uncertainty |
|---|---|
| Power sequencing or RUN pull contention | Use [direct-wire limits](wiring.md#limits-of-direct-wiring). No RUN wire. USB cannot prove absence of current, transient glitches or physical high impedance. |
| An interrupted transaction | Old queued work is discarded. Already executed writes cannot be undone. An unmanaged client can issue a fresh untagged DAP packet. Use one managed host and exclusive raw access. |
| Target or probe swapped | Fixed slots and physical port, flash identity and same-handle checks. UID is not cryptographic proof. A first-use miswire or cloned ID can defeat assumptions. |
| Overrun or prolonged IRQ delay | Per-port backpressure, counters and bounded service. PIO flags can merge errors. Real worst-case latency and serial loss are unknown. |
| Failed probe update | Pinned images, checksums, journal, re-identification and physical BOOTSEL. A crash may require a person. Keep power stable and avoid moving the USB cable. |
| Interrupted target flash or inaccessible SWD | Halts and partial flash can persist. Reprogram the original target explicitly. No hard reset or automated power switch is available. |

## Technical debt

1. Extend the observed stack and response measurements to external UART and three-target traffic. Investigate timer jitter and revisit the 18 ms SWD deadline if legal slow packets hit it.
2. Measure three-board isolation, independent resets and external UART delivery including the same-pair PIO comparison. Check all status counters after churn. Use external instrumentation for electrical claims if equipment becomes available.
3. Linux sysfs, flock and parent-death handling are host-specific. Windows WinUSB metadata is retained but interoperability is untested. This lab also reuses the upstream VID/PID on a private bench. Public distribution needs a USB identity decision.
4. Flash programming targets RP2040, assumes standard ROM services, sector geometry and unique 4Bh support. Verification covers the programmed span. No blanket guarantee covers unrelated flash space, run-time SRAM, unsupported boards, a dead SWD port or an adversarial host.
