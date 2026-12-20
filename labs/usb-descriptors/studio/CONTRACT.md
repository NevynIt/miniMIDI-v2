# Studio integration

Run the following from `labs/usb-descriptors` with the [lab toolchain](../../environment/README.md). The source, drive and listening page are independent of any sibling worktree.

```sh
bash r08/check.sh                   # compare the native and WebAssembly engines
make studio-page                    # standalone HTML with embedded WASM and companion files
make studio                         # standalone page and both UF2s, including the complete drive
make test test-host test-ensemble test-studio
python3 r08/footprint.py
python3 tests/read_ensemble.py --studio
python3 tests/studio_sim.py build/studio-site/START.HTM
python3 tests/studio_sim.py artifacts/miniMIDI-Studio.html
make serve                          # port 8111 inside the lab
```

The build accepts `STUDIO_BOARDS=pico` or `STUDIO_BOARDS=pico2` for one target. The build checks the firmware binary against the first 2 MiB minus the 64 KiB boot reservation. Each 512-byte UF2 block carries 256 bytes of flash payload. Verify board IDs with `picotool info` on each UF2. For the workbench, use the lab proxy or localhost. Direct HTTP to a LAN IP can lack the browser permissions needed for Web Serial.

## Browser simulation

The Emscripten build uses `emcmake` (override `EMCMAKE` if needed). The [simulator build](sim/CMakeLists.txt) compiles the Studio engine, band, project commands, Lua 5.4.8 runtime, sequencer, Patchbay and Fixed16 DSP-VM with the firmware's generated patches. [The device adapter](sim/pico.cpp) advances musical time from 64-frame blocks at 48 kHz. Both hosts send the same [musical status fields](status.hpp) to the editors. CPU readings and transport diagnostics belong to each host.

[The worker](sim/worker.js) receives commands, Web MIDI and optional decoded file audio. It supplies four stereo PCM16 blocks per packet to [the audio worklet](sim/output.js). Consumed packets return directly to the worker. Hosts without AudioWorklet use a longer Web Audio schedule. The meter divides elapsed worker rendering time by rendered audio time between status polls. Gaps count queue underruns. Browser scheduling and speaker latency can affect these readings.

[The connection](sim/connect.js) starts only on a user gesture and closes the worker and audio context on exit. Simulated flash uses two in-memory banks. Explicit browser saves copy the latest validated MMS1 record to local storage, separate from the Pico. The simulated cables are internal and can use selected Web MIDI endpoints. The simulator does not enumerate as an OS USB device or model RP2040 core cycles, USB transactions or flash timing.

The offline Playwright test needs Chromium and exercises the same editor workflow as the serial bench, including all 18 program installs, rejected uploads, MIDI, six voices, Lua and project import/export. It uses a virtual MIDI controller and checks browser boot persistence across reloads. The separate audio test below records the simulated output, including independent left and right tones sent through the file loop.

## Ownership and sources

The four labs supplied Studio adapters and offline views under their respective `studio/` folders. The copies here target the [Ensemble engine snapshots](../ensemble/INTEGRATION.md). Changes to the standalone labs require an explicit refresh and bench run.

| Owner | Files here | Boundary |
| --- | --- | --- |
| DSP-VM | `parts/synth.html`, `glass.rack`, `fx.hpp` | Instruments, MIDI processor, wet effect, six-voice score and assembly editor |
| Sequencer | `parts/sequencer.html`, `arrangement.hpp`, `project.hpp` | Timing, record, editing, Night Train, SQP1 import and export |
| Patchbay | `parts/patchbay.html`, `arrangement.hpp`, `mixer.hpp` | MIDI and audio connections, matrix, returns, Night Ferry |
| Lua | `parts/lua.html`, `bindings.hpp`, `show.lua` | Live terminal, script tools, musical commands and Tide |
| USB | Remaining Studio sources, firmware, host tools and tests | Shared transport, runtime integration, Perform, storage, Afterglow, distribution and measurements |

The [R08 handoff](../r08/README.md) pins the R04–R07 sources and describes the six arrangements. Keep Studio's compact sequencer limits, 128-step editor and flash-resident cue tracks on refresh. `pack.py` embeds the WASM assembler, simulator, panels, all six setups, Afterglow drafts and shared serial queue. Shortcut files open the matching tab. The drive includes sources and NOTICE.TXT.

## Setup and playback

The [setup interpreter](setup.hpp) loads text in a fresh library-free Lua 5.4.8 state with only `mm.project`, a 20,000-instruction hook and a 32 KiB maximum allocator within the existing Lua budget. The score name and declared programs and bindings must match a prepared combination. `p.wire("keys2", "chord")` or `"direct"` selects the cable. `p.tempo(20..300)` overrides tempo and Tide accepts eight MIDI roots from 12 to 100. `p.start()` arms the plan. The state closes before any replacement or playback. Failed preflight leaves the current performance intact.

A cover or a slot 5 upload containing `mm.project` uses that interpreter. Other slot 5 text uses the existing detached script path. Both are limited to 1,536 ASCII bytes. The interactive console exposes a live `mm.project.wire` edit without rebuilding the set. Wiring changes produce no synthetic note events. Change between notes or use Stop all to recover a missing release.

The sequencer binds one immutable cue track by preset. Notes, tracks, mixes, routes and tempo stay editable. Automation is baked into the firmware. `lead` cancels pending automatic scene requests, `follow` resumes without replaying skipped changes. Status `automation` contains [following, count, last lane, value, frame, completed setups, last setup peak bytes]. The sweep value uses signed 32-bit representation and the frame is the low 32 bits at 48 kHz. `echoFeedback` is Echo X feedback in units of 1/128. `script` marks a running detached job.

## Runtime

Core 0 services USB, the sequencer, Lua and the Patchbay MIDI engine. It dispatches one MIDI event at a time through the 19-port, 88-edge configuration. A returned MIDI program can lead to recording or another destination. The router prevents a processor self-loop and track feedback into Record or Arp. Core 1 reads a consistent mixer snapshot and renders 64 frames at 48 kHz. All audio uses Fixed16 with wider intermediates for arithmetic. The Studio FM fast path combines existing kernels and keeps register results. The native test compares 300 randomized blocks with the reference operations.

The sound bank is **2 A + 3 B** or **6 A**. Install at most 2,048 bytes of compiled DVM per slot. A/B need the matching shared note buffer (b3/b4), up to 128 private cells, an accelerated sample chain and the attack and release handlers. Slot 3 accepts a MIDI processor with up to 1,024 private cells. Slot 4 binds a mono X effect of up to four supported stages. See [loader.hpp](loader.hpp) and [fx.hpp](parts/fx.hpp). A patch can compile and still fail the live rack checks. The installer stages a replacement while the audio core is parked. Preserve the last working project before a bank change. This build cannot host arbitrary desktop graphs.

The eight-track sequencer has three pattern slots per track, 256 event rows and 16 passes. The project codec is specific to the copied v1 sequencer. Lua supports the existing `mm.midi` and `mm.dsp` APIs plus `mm.studio.send`, `get` and `clock`. Only synchronous musical commands in [bindings.hpp](parts/bindings.hpp) can run from a Lua callback. A detached script can contain up to 1,536 ASCII bytes. The browser terminal and controller keys are released on loss of the serial connection. A detached script and transport can continue.

## CDC shortcuts

Use one command per line. The application adds `@` to commands for a reply prefixed by a newline and ASCII RS (0x1e), distinct from asynchronous Lua output. Wait for one reply per request. The [shared console](console.js) and [bench client](../host/perform.py) implement framing.

| Command | Meaning |
| --- | --- |
| `show 0..5` | Reset and play First Light, Glass Tide, Night Train, Night Ferry, Tide or Afterglow |
| `lead`, `follow`, `start`, `sequence`, `halt`, `quiet` | Manual control, follow cues, start set, start grid, stop transport, stop all |
| `wire row mask` | Keys A/B rows 0–1, tracks 1–8 rows 2–9, processor return row 10. Destination bits A 1, B 2, kit 4, USB A 8, USB B 16, Record 32, processor 64, Arp 128 |
| `audio row mask` | USB L/R, A, B, kit, X and Y in rows 0–6. Bits L 1, R 2, X 4, Y 8. X may feed Y. No self sends or backward sends |
| `strip row level pan mute`, `master level` | Level 100 is unity, pan 64 is center, mute 0 or 1 |
| `bus index mode amount` | X 0 or Y 1. Modes off 0, echo 1, reverb 2, drive 3, uploaded X 4, low pass 5 |
| `status` | Live `show`, `seq`, `routes`, `audio`, `strips`, `buses`, `images`, `rack`, `peaks`, `automation`, `script`, `boot`, timing and error counters |

For an example, send `wire 0 96`, then `wire 10 2`, then `take 6`. Keys A records raw notes into track 6 and sends them into the MIDI program. Synth B plays its output. End the take with `take 0`.

### Storage

MMS1 retains the existing flags for play, automatic tour and detached script. Recall loads the edited SQP1 directly and rebinds the cover's cues. It skips rerunning setup, which would replace the edits. Old detached scripts take priority over a simultaneous tour flag. Earlier Glass Tide and Night Ferry versions kept their autonomous notes in separate players outside SQP1. Their old files cannot reproduce those parts exactly. Launch the new cover to start with its editable rows.

The desktop .mms is JSON with editor state and a hex-encoded MMS1 board record. The record contains a CRC32, versioned header, controls, four installed images, script and SQP1 score, capped at 18 KiB. To read, use `snapshot`, then `fetch offset` in 384-byte increments, then `cancel`. To load, use `project size`, contiguous `part offset hex` chunks and `recall`. To abort, send `cancel`. The CRC detects corruption. Treat uploaded programs and scripts as trusted code.

`boot save` and `boot clear` require both audio streams closed. `boot load` recalls the newest valid generation. Offsets 0x1f0000 and 0x1f8000 alternate between two 32 KiB reservations, giving one boot project. Only empty banks and recognizable Studio records can be written. Clear writes an empty generation. A different firmware may reuse this area, so keep a computer copy.

## Test the monitor without hardware

After `make studio` and `python3 tests/read_ensemble.py --studio`, run `python3 tests/studio_listen.py build/studio-site/START.HTM` with Playwright, Chromium, PulseAudio and its client utilities. The test starts an isolated sound server, feeds 440 Hz left and 880 Hz right into a virtual line input and checks channel separation on two different playback devices. It also checks the independent input meters and verifies that the left speaker test finishes before the right one sounds. It checks a default output named miniMIDI, a generic alias sharing the Pico input group, late capture after mute and the speaker test with no board selected. No browser audio APIs are replaced during the initial routing measurements. Later cases simulate device lists that hide IDs until a capture stream is live, anonymous entries and temporary permission denial. The test checks that discovery releases its temporary stream, the default input needs an explicit choice and Rescan recovers after access returns.

## Reproduce the bench run

These hardware commands are for the original single-Pico setup. On the [current bench](../../environment/BENCH.md#earlier-test-scripts) the probe occupies the old target port.

Use an idle, authorized lab Pico running this UF2. The hardware tools expect the lab board on 3-1. The reset and boot tests use the debug probe and the boot test writes and clears its own test performance. It refuses to overwrite a saved project. The scripts need PyUSB, Playwright with Chromium, ALSA utilities and FFmpeg. Run in this order.

```sh
python3 host/verify.py --reset
python3 tests/midi_ensemble.py
python3 tests/read_ensemble.py --studio --bench
python3 tests/check_ensemble.py --studio
python3 tests/studio_audio.py
python3 tests/boot_studio.py --bench
python3 host/perform.py 5 0 1 2 3 4
python3 host/studio_tour.py
python3 tests/studio_tour.py
```

The browser harness writes `build/session.mms` and checks every uploaded checksum, including a refused bad image. The audio test takes Octave from that project. A 440 Hz pulse at the left USB input produced a wet-only return with 54.6 times as much amplitude at 880 Hz as at 440 Hz. Echo arrived about 160 ms after the direct control. Reverb, chained return, channel isolation, boot replay and clear passed. An idle USB regression used to leave commands in TinyUSB’s receive queue when the alarm consumed the USB event. The main loop now drains queued CDC and MIDI independently. A burst of 600 requests passed. The slowest of ten halt replies immediately after loading a set was 4.97 ms.

To update the bundled Afterglow setup, edit [afterglow.lua](afterglow.lua), run `python3 studio/setup/prepare.py` in the lab directory and rebuild. This reuses the four pinned program images and the checked R07 score. The earlier physical `host/afterglow.py` recipe targets the retired polling script.
