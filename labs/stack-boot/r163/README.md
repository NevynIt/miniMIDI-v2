# R163 · RP discovery and I/O

Shared C++20 layer for R165 and R166. The four IO163 images run the diagnostic in [example.cpp](example.cpp). R164 supplies the performance player separately. [concert.cpp](concert.cpp) is a working native player integration with the pinned R157 surface, R158 graph and R159 synth. Everything here was built or exercised offline. No board, USB port, physical output, user card or capture device was accessed.

## Reproduce

Use the staged R163 directory on a Linux build host. It includes the source, dependencies, licenses, test fixtures, logs and four audited UF2 files in `artifacts/`. Verify before unpacking dependencies. Install the build tools separately. Tested with Pico SDK 2.1.1 at `bddd20f928ce76142793bef434d4f75f4af6e433`, local picotool, Arm GNU 12.2.1, GCC 12.2, CMake 3.25.1, Ninja, Bash, GNU tar and Python 3.

```sh
export PICO_SDK_PATH=/opt/pico-sdk
bash verify.sh
```

This checks the manifest, builds all profiles without fetching, audits the linked binaries and USB descriptors, runs ASan and UBSan replays, compares the results and byte-compares every packaged image on the reference toolchain. A single build uses e.g. `bash build.sh yd163`. Use only the audited `build/artifacts/*-IO163.uf2` outputs. The SDK's intermediate WeAct UF2 includes a last-sector helper page.

In the lab checkout `prepare.sh` uses pinned git objects, the retained TinyUSB checkout and PIO USB archive, and a checksum-verified R159 runtime. After building and committing, `bash stage.sh /fresh/destination` exports the sources and `dependencies.tar.gz`. The staged build extracts this archive and needs no lab workspace. Use a fresh build directory when changing inputs.

## Select the board first

Numbers are RP GPIOs in order. All profiles use the dedicated native USB controller for the composite device and recovery. The optional second **full-speed host** requires a separate data pair with correctly wired D+ and D−, protected VBUS and adequate current. Confirm exact board revision, ground, supply isolation, USB role, connectors and peripheral voltage before any later commissioned use. No firmware-controlled VBUS switching. External pins require an appropriate carrier. UART DIN requires a MIDI electrical interface. I²C requires 3.3 V pull-ups. SPI lists SCK, MOSI, MISO and CS.

| CMake board | MHz | Host +/− | UART0 TX/RX | SDA/SCL | Read-only SD | Required layout |
|---|---:|---|---|---|---|---|
| waveshare_rp2040_pizero | 120 | J2 6/7 | 0/1 | I²C0 4/5 | onboard SPI0 18/19/20/21 | J1 native, 16 MiB, keep DVI free |
| r9_weact | 144 | 16/17 | 32/33 | I²C1 2/3 | optional SPI1 10/11/12/13 | WeAct RP2350B QFN80, unpartitioned 16 MiB, ARM secure, no PSRAM dependency |
| waveshare_rp2040_zero | 120 | 6/7 | 0/1 | I²C1 2/3 | optional SPI1 10/11/12/13 | standalone 2 MiB Zero only, **never Delta or P3** |
| yd163 | 120 | 16/17 | 0/1 | I²C1 2/3 | optional SPI1 10/11/12/13 | YD-RP2040, verify fitted flash, generic 03h stage 2, divide by four, 2 MiB ceiling |

The last three host and SD pairs are opt-in carrier assignments. Leave them disabled if unfitted or shared with existing wiring. These profiles give no clearance to repurpose a wired bench. No stock HAT on the RP PiZero. Direct switches reach J2 GP6 and SD GP19–21, among other conflicts. Follow R162 `06f5df3cfdfa` WIRING.md for the isolated interposer. Reserve `plan.reserve(Hat, {pins(4) | pins(8,8), 0, 0, 2})` before starting its SPI1 and I²C0 drivers. This conservative reservation permits J2 and microSD together. Remove the interposer with power off before using the peer bus.

## Integrate the player

1. Run `bash prepare.sh`. Copy the three path settings before the SDK import from [CMakeLists.txt](CMakeLists.txt), making them relative to this adapter directory. After SDK initialization include `adapter.cmake`, call `rp_io(your_target)` and generate the extra outputs. It provides TinyUSB callbacks, descriptors, PIO patches and the card reader. Keep SDK USB/UART stdio and other owners of those drivers disabled. Use one R158 header tree. Set `R163_GRAPH_DIR` to an absolute directory with all five matching R158 headers if already vendored. Set `R163_NO_LINK=ON` to omit the optional PiZero peer driver.
2. Keep one static `r158::Graph`, `r163::Ports io(graph, roles)` and `Graph::Audio` work area. Roles are project keys. Set unused native roles to zero. Retain the clock, watchdog and boot handling from the example. Call `io.start()` once. Only the native device starts at boot. Poll on core 0 with the next monotonically increasing 64-bit audio frame, before any events or rendering at that frame. Call `graph.render(frame, n, work)` for 1–48 frames of interleaved stereo S16 at 48 kHz. Keep callbacks bounded and non-reentrant. Advance the player independently if all its sinks are absent. Give panic, detach and forget the current frame.
3. For a fitted host call `io.enable(Host)`. Inspect `io.devices.hub.nodes` and options. Save the selected `Choice` with `io.devices.save(key,{epoch,index},rawKeys)`, then `io.assign(choice)`. Store its fields alongside the R158 project if persistence is needed. The adapter holds choices in RAM. The graph owns maps and saved routes. It never silently substitutes another port. `io.forget(key)` retires a choice. On refusal expose `reason(code)` and let the player choose an alternative. An absent choice is retried during polling. Forget and reselect after a conflict.
4. A choice names VID/PID, socket, kind, interface, alternate, cable and endpoint. Root is 1, hub ports are 256 plus port. Path zero requests a unique match. Two matches fail. Identical units swapped into the same selected socket cannot be distinguished. Reconfirm if moving units. Fresh leases and graph generations fence old transfers. For APC set rawKeys on cable 0 and use the panel role on cable 1. Drain R157 from `devices.notify` after **each** callback outside the graph lock. See the burst, repaint and disconnect sequence in [concert.cpp](concert.cpp). Generic keyboards use Keys. Keep mappings at the boundary.

## Transports and fallback

- **Native** exposes two duplex MIDI cables, CDC, UAC2 stereo in both directions and a read-only MSC snapshot. Audio starts disarmed. Select the stream first, then explicitly enable `sendPCM` or `receivePCM`. Alt changes disarm that direction. Reset clears the software FIFOs. The USB identity F00D/0163 is for local experiments. Qualify USB timing, drift, OS compatibility and production IDs separately.
- **Host** reserves PIO0 bank, SM0–2, DMA7 and a timer pool. One hub, four downstream addresses, four MIDI interfaces, one MSC LUN, 1024-byte configurations. R79 admits up to 16 streams, 12 pipes, 8192 B scratch, 960 periodic bytes and 900 µs per frame. R158 has 16 logical ports including absent saved roles. A partial failed host initialization retains its claim until reboot. Use native USB, UART0 at 31250 via `enable(Din)` or local parts if the host is unavailable. DIN handles short messages and running status. Explicitly disable on cable loss. No SysEx transport.
- **Host audio** is limited to the R112 fixed-rate 001f/0b21 layout, interface 1 alt 1 EP3 stereo 48 kHz S16, 384 B reserved, 192 B sent each millisecond. No automatic selection, general UAC clock negotiation, external input or microphone. `arm(key,ms)` checks ALT read-back and allows 1–16000 ms with four silent startup frames. Reconnect stays disarmed. `mute()` stops native and external PCM. Stop an active peer separately. Use graph panic for held notes and keep polling for ALT closure. Sink failure can leave independent routes running.
- **Storage** uses `enable(Card)` only if fitted. Prefetch a 512 B LBA before `graph.access` with the matching ticket and byte offset. One cached sector each for SD and USB MSC. USB reads complete asynchronously. A stale completion is discarded. SD uses CRC-checked blocking reads and retires on failure. Schedule SD and bounded `enable(Control)` I²C transactions outside real-time playback. SD start/read refuses active PCM or peer operation. No general filesystem, recording or writes. `snapshot()` takes an immutable image with static lifetime before mounting. The example uses its own FAT12 guide.
- **PiZero peer** is an explicit alternative to host or HAT. R146 uses I²C0 4/5 at 400 kHz, address 0x36, one base and one follower with shared ground. TDM clock/frame 8/9, data 10/11 with opposite directions. Local I²S clock/WS/TX/RX 12–15. Confirm external wiring and isolation first. Reserve both PIO banks and DMA0–3. Call `startLink`, then `pollLink` every foreground pass and `stopLink` on mute. Keys 0x16310–13 are TDM send/return on word 1 and codec send/return. Handshake, DMA progress and heartbeat gate service. Service each 64-frame half promptly. Late service stops the link. FIFO starvation sends silence. Keep local routes available. This is a separate digital role and needs its own explicit consent.

## Diagnostics and recovery

CDC accepts newline-delimited commands. Start with `id` or `ping`. In a provisioned host profile `host`, then `port 0 0` show the first node, epoch and option count. For the captured APC layout at epoch 1, `bind 11 1 0` assigns the keyboard and `state 11` reports its generation. Try `forget 11` then `din` for wired MIDI. The diagnostic only counts panel events and makes a small digital test signal while notes are held. No output is armed by default. `pc` opts into an open native stream. `route KEY` adds a stereo route to an assigned sink. External audio needs a separate timed `arm KEY MS`. `off` stops PCM and peer. `panic` releases and pauses. `resume` leaves USB sound disarmed.

All four standalone images start at 0x10000000. Use only a matching board label, family, flash layout and known free application region. RP2040 variants share a family identifier. Preserve any resident updater, partitions and media. These images require a separately authorized standalone target. CDC `reboot` requests a restart. `bootsel` or `BOOTSEL` enters ROM. Watchdog timeout after 3500 ms selects ROM at next boot. Keep physical BOOTSEL accessible for rescue and verify board identity before and after any later update. The R80 WeAct packaging drops the SDK E10 helper targeting 0x10ffff00. No A/B updater, rollback or partition migration. No actual flash, boot or recovery cycle was attempted.

## Evidence

| Profile | Raw bytes | Static SRAM B | Remaining B after two 4 KiB stack banks |
|---|---:|---:|---:|
| PiZero | 141524 | 92348 | 169796 |
| WeAct B | 131672 | 75596 | 448692 |
| Zero | 133268 | 76048 | 186096 |
| YD | 133260 | 76048 | 186096 |

[Build log](results/build.txt) uses the linked end address including RAM code, alignment and data. Ports accounts for 14328 B within each total. Remaining space precedes player allocations, heap use and timing qualification. The PiZero variant with R163_NO_LINK and external staged R158 headers used 133260 raw bytes and 76048 B static SRAM. RP2040 has 264 KiB and RP2350B has 520 KiB internal. Missing PSRAM rejects an external allocation. A separate simulated 8 MiB allowance applies only to proven WeAct external memory. No PSRAM controller is enabled.

[Replay log](results/replay.txt) covers all four profiles with the adapter logic compiled against simulated low-level calls. The linked 424-byte descriptor is decoded and every truncated prefix rejected. A simulated APC, MIDI rack, drive and audio device hold six streams, seven pipes, 4864 B scratch and an estimated 306931 ns periodic load. Returning a rack to itself is refused. APC to rack succeeds. Removal preserves 48000 exact monitor frames, 999 native packets and 499 host packets before loss. The R157/158/159 replay emits 385920 digital bytes with peak 1277, releases slots 1 and 10 and reaches zero voices and a silent tail. Tests exercise BOOTSEL/reboot dispatch and image bounds. The build audit compares every UF2 page with its binary. Bus enumeration, real DMA timing, CPU headroom, stack high-water marks, electrical behavior and physical hotplug remain unmeasured.

Baseline `docs/one-minimidi.md` SHA256 `695c4af8e615ec1b7910beacf02965a84e726f9fc64f915a4163a8d87c2ae351`. Exact inputs in [prepare.sh](prepare.sh) include R158 e3cd03835a3d, R79/R112 e8289ff0df80, R137 e3ced4dbfe25, R146 756919787076, R120 a651c54991da, R157 1cb16dff6f65 and R159 02345b589855. R79 configuration vectors from R158 include captured, rebuilt and synthetic fixtures, identified in [captures.inc](captures.inc). Keep the included licenses with the package.
