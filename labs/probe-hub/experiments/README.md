# Run the three-YD experiments

Use the [bench handback](../../environment/BENCH.md) and [measured limits](../docs/quiet-bench-results.md). Run from `labs/probe-hub`. Only the assigned operator may use the live bench. One probe lock covers a local trial. The browser reports busy until the lock is free.

**Both speakers stay off.** No program here drives A or C GP18–20. Only B captures microphone statistics. USB ISO experiments require the unused, unplugged TX USB Audio adapter on C, with no headset or other audio hardware attached to it. Reconfirm this physical arrangement before repeating. The second Zero, APC and probe retain their original firmware.

## Workbench

The [protected page](https://ai.dweomyr.it/minimidi/probe-hub/) starts in view mode. For the live operator, use **Pair controls**, enter the private key and check that all three identities match. **Run light test** sends a tag, three pairs of low-level pixel and pad changes, then clears both boards. B accepts 1–4 uppercase letters or digits, a border, a checkerboard and one dim pixel. C sends LED feedback to one APC pad. **Check USB** reads C’s mounted-device list. The four inventory fields are two Realtek hub controllers and three peripherals. Only mounted devices are counted. The monitor uses the existing signed-in camera route. If that preview is unavailable, try the [camera viewer](https://ai.dweomyr.it/minimidi/webcam/). Use fresh frames to confirm the visible result of each acknowledged command.

Start only one server on port 8113. The default `python3 tools/serve.py` serves reference material and the [offline simulator](../web/simulator.html). Use the following for the live service in this checkout with Python 3.11 and pyserial.

```sh
python3 -m pip install --only-binary=:all: --target build/workbench-deps aiohttp==3.14.5
PYTHONPATH=build/workbench-deps python3 tools/serve.py --operator
```

The first operator launch makes `.private/operator.key` readable only by the local account. Keep it out of URLs, logs and Git. Stop the service and remove the private key before restarting to rotate it. Disconnect the operator and stop the live server when reassigning the bench. Camera images remain with the existing camera service. Passive reads use cached measurements, USB discovery and file age. Static files are allowlisted. The paired WebSocket accepts only a small set of typed experiments from the specified lab origin or localhost. Pairing is per connection, with a 30-minute idle timeout. No endpoint accepts raw UART, file paths, firmware, SWD, reset, audio, microphone or arbitrary MIDI messages.

```sh
tests/offline.sh
PYTHONPATH=build/workbench-deps python3 tests/remote.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python tests/browser.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python tests/workbench_browser.py
```

The last test models the protected prefix and substitutes a test socket. Its explicit `--physical` mode uses the real local operator key and drives the lights.

The light test checks the boards again before starting. If the APC is unavailable, the page identifies that condition and runs the OLED and strip sequence on B alone. It never resets C. For a full physical sweep, use the fixed camera framing and Pillow with the assigned bench idle. Each test holds the probe lock, acknowledges each change and logs two fresh colour measurements per state. It keeps no frames.

```sh
PYTHONPATH=host python3 tests/visual_walk.py corners
PYTHONPATH=host python3 tests/visual_walk.py strip
PYTHONPATH=host python3 tests/visual_walk.py pads
PYTHONPATH=host python3 tests/visual_walk.py positions
```

The first three walks measure excess colour in the strip or pad area. The last uses the observed corner positions for a separate, all-red sweep. For each of 40 pad centres it compares the dimmer of two on readings with the brightest of the other 78 readings there. The two-level margin is a conservative heuristic for this camera. Treat a close result as inconclusive and recalibrate if the framing changes.

## Build without touching hardware

Use the [pinned Pico SDK](../docs/operations.md#development). The build tool pins [TinyUSB 0.21.0](https://github.com/hathach/tinyusb/tree/dae3f9a366bfcddbf9dcf1b48d7500286a849539) and [Pico-PIO-USB 0.7.3](https://github.com/sekigon-gonnoc/Pico-PIO-USB/tree/b186e36bea0f3bcc2ee94ca1fa81e7f71281443a) in the ignored build directory. It checks dependency revisions and builds against a separate TinyUSB checkout. The SDK and sibling labs stay untouched. Keep the [notices](../licenses/README.md) with binaries.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
HUB_REV=01604f693d9d tools/build-experiment.sh workbench
tools/build-experiment.sh dual
tools/build-experiment.sh native
```

- **workbench** creates the shared [YD workbench UF2](../artifacts/probe-hub-workbench.uf2), matching ELF and checksum. The ordinary YD UART protocol stays available. It adds B’s panel and starts C’s native host only with matching straps and full UID. No experiment runner, card, ISO, TDM or mic code is linked. For a changed release, use its real source revision and update the host’s accepted build.
- **dual** builds `build/dual/learn.uf2` for A and B. A can host B while both use native device mode. The VIA hub descriptor fix is restricted to that build. **native** builds `build/native/learn.uf2` for C. Its experimental single-buffer USB transport adapts the [USB lab source](../../usb-descriptors/usb-host/iso.c) in the build tree. Both temporary images wait for local UART commands after boot.
- The [shared workbench](../src/target.cpp) and the [timing experiments](main.cpp) are independent. Logged hashes identify the iteration actually tested. The final sources incorporate later checks and instrumentation. Historical failures are retained in the logs.

## Local physical tests

### Replacement microSD on A

On 19 December 2026 Jill requested a read check and one new sample on the loaded card. A ran temporary [card check firmware](card_check/main.cpp) `349c95a609f9` on SPI1, GP10–13. The existing [512 KiB test](card.hpp) is for expendable media only. Keep the sample library out of that test.

| Physical check | Result |
|---|---|
| Read-only discovery | 30,250 MiB card, FAT32 at LBA 8192, 32 KiB clusters, 4 MHz SPI. CMD13 returned zero, write protection clear and FAT clean bits set. |
| Library | Read the HTML redirect, first 8 KiB of the guide, complete comparison page, 512 bytes of a SoundFont bank and 8 KiB of a 24-bit stereo 48 kHz AIFF including sample data. No scripts or audio ran. |
| Single new file | `/PHCHECK.WAV`, 15,404 bytes. Generated 1 kHz sine, 160 ms with 20 ms fades at about −60 dBFS peak, 48 kHz mono 16-bit PCM. Synced, closed, remounted and compared every byte twice. Host decoded 7,680 frames. SHA-256 `62bc61586842ec97bedff943f5fad66e33b5d7e3da7bc0d54f924d182d080f87`. |
| Preservation | Only the new file appeared in the root. Ten sampled directory inventories matched. Host SHA-256 matched before and after for the five reads above. No full-library scan or throughput measurement. |
| Handback at 15:32 UTC | Slot 1 UID `5044187888936B1C`. Restored and twice compared all 81,920 covered flash bytes, including the tail beyond silent `01604f693d9d`. Heartbeat advanced, GP18–20 outputs disabled, SWD deselected and all bridges off. The operator stayed stopped. |

During bring-up a stray boot byte obscured the UART identity request. The replacement build resets partial lines on `?`, runs from RAM and rejects unknown commands before mount. A host parser also skipped the first field of `FILE` replies. One UART overflow accumulated during the aborted reads. The corrected checks finished with that counter unchanged at one and zero UART errors. The [old miniMIDI timeout report](https://github.com/NevynIt/miniMIDI/commit/a4e2deeee3805e5bff324e7abc4832ccde3a35fa) remains a separate lead. No SD timeout occurred during the successful run.

**Offline build.** Run `PICO_SDK_PATH=/opt/pico-sdk bash experiments/card_check/build.sh`. FAT32 and exFAT tests use sparse RAM disks, including an existing Unicode filename and a duplicate create attempt. Only the native tests enable formatting. The Pico build uses the SDK's FatFs sources in an ignored build directory. The physical result above covers FAT32 only.

**Assigned operator only.** Stop the operator service and confirm exclusive bench access. With `PYTHONPATH=host:experiments`, run `python3 experiments/card_check/bench_card.py` with one action per call. The default queue check expects idle. An explicitly offline assignment can be distinguished by setting `CARD_OFFLINE_NOTE` to the SHA-256 of its reviewed latest history line without the final newline. The line must explicitly release hardware. Recheck ownership if the ledger changes.

1. Use `install` from the silent image. Keep the build and private flash backup together until handback. An existing backup prevents another installation. Archive it privately after confirmed recovery before a new session.
2. Use `status`, `ls /`, then `ls /directory` or `read 512 /path`. Quote paths containing spaces. Reads are prefixes up to 65,536 bytes. The local reply goes to ignored `.private/card-check/reply`. Treat listings as private too.
3. Only for an authorized **new** file, use `create TAG ROOT_CRC PHCHECK.WAV` with the card tag and root listing CRC from the read-only inventory. The firmware rechecks both and uses `FA_CREATE_NEW`. The current card already has this file. Use `verify` to compare it without writing.
4. Finish with `restore`, then `handback`. Confirm the exact original bytes, heartbeat and idle probe. The restored image leaves SD inactive.

### Warm restart of C with the powered hub

With the shared workbench image already installed and the assigned probe idle, use the [local test](../tests/usb_warm.py) from the lab directory. It holds the probe lock, checks the pin map, UID, role and application revision, then reboots C over UART. The hub stays powered. The first inventory request starts 3.6 s after the reboot acknowledgement. An incomplete list gets one more check at 8 s. The test expects two hub controllers, Studio, the audio adapter and the APC. When all are present it asks the APC to clear its pads. A miss at the first poll makes the test exit nonzero, even if the second succeeds.

```sh
PYTHONPATH=host:experiments python3 -u tests/usb_warm.py 30 --counters --stop-on-miss
```

Omit `--counters` for UART alone. With it, the test uses the matching workbench ELF and a non-halting SWD read after each trial. The boot total `enum_retry_count` covers all hub ports. A bit in `enum_retry_stages` marks the pending TinyUSB state when a port restart was scheduled. In this build bits 7, 8 and 19 correspond to the first descriptor, address assignment and full configuration read. `idle_status_reclaims` counts stale EP0 buffers reclaimed separately. See [measurements and limits](../docs/quiet-bench-results.md#usb-discovery-on-c).

### Flash and run temporary experiments

Confirm the installed probe, application, pin profile and target UIDs first. Never run this against the old harness. Slots must already be commissioned in the local SWD registry. [Recovery and setup](../docs/operations.md#fixed-slot-programming) remain local. The example changes target flash and uses a requested 1 MHz SWD clock. It verifies the installed profile, UART UID, registry and each write through the existing guarded flash routine.

```sh
export PYTHONPATH=host:experiments
host/probe list
python3 experiments/run.py install 12 dual
python3 experiments/run.py install 3 native
python3 experiments/run.py bus                       # includes B restart
python3 experiments/run.py cmd 2 mic meter           # statistics only
python3 experiments/run.py sweep 24000,7,2 48000,7,5
python3 experiments/run.py cmd 2 device
python3 experiments/run.py cmd 1 device
sleep 2
python3 experiments/run.py cmd 1 pio
python3 experiments/run.py cmd 3 host
sleep 4
python3 experiments/run.py cmd 3 tree
python3 experiments/run.py cmd 1 ports usb 'loop 100'
python3 experiments/pc.py 500
```

B should appear on the black hub’s port 3 and C should see the three expected devices. Use `product N` and `descriptor N 0` with the newly discovered address. For an isolated reconnect test issue `replug` on B and query A again. `mixed.py recovery` deliberately stops clocks, restarts B and re-enables its USB device. Wait for A to rediscover B. Never infer a device identity from a USB address.

On the confirmed silent adapter, run `python3 experiments/mixed.py 1800 loop` for a half hour of continuous TDM with periodic MIDI, RAM replay and USB duplex bursts. Run long jobs in a persistent terminal. The running firmware keeps clocks going if the host dies. After an interrupted host process, verify that it has exited and inspect the original bridge state before restoring it. Query `stats` before rearming to preserve evidence. Use `python3 experiments/report.py docs/results/soak.log` to validate captured counters. `python3 experiments/deadlines.py` measures dynamic event returns, including deliberate overload. Expect misses under some loads.

A separate `card 4000 512 8` test is only for a writable, expendable FAT card in A. It attempts to create a new 512 KiB file `PH-TEST.BIN`, sync after each eight blocks, remount, compare and remove a verified file. The parameters are SPI kHz, block bytes (512 or 4096) and blocks per sync. A locked card is rejected. No erase, formatting or unlocking command is present. This path remains unvalidated on writable media.

Finish by stopping A, B and C in order, clearing B, disconnecting A’s test device and restoring the agreed fixture. A’s logical disconnect avoids a sporadic OpenOCD exit failure. Run it before SWD on any slot while A’s dual device is connected.

```sh
python3 experiments/run.py cmd 1 stop disconnect
python3 experiments/run.py cmd 2 stop clear
python3 experiments/run.py cmd 3 stop
python3 experiments/run.py install 123 workbench
sleep 4
printf 'check\n' | python3 host/bench.py
```

Check slot 0, no active or queued SWD work, and all three bridges disabled using the [CLI](../docs/operations.md#daily-use). For the earlier A/C UART fixture plus B panel use `python3 experiments/run.py restore 123`. For three completely idle YDs use the original shared [YD image](../artifacts/probe-hub-yd.uf2) through the commissioned CLI.
