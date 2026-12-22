# R156 · portable P85 for R164

Vendor **[p85.hpp](p85.hpp) and [profile.hpp](profile.hpp)** together. This C++17 port follows Jill’s P-85 chart and the [Pocket gestures](../README.md) at `c687c5a`. It owns local contact pairing, chart commands, split, pedals, presets, phrases, loops, click, mirroring and strip state. The rig owns discovery, project storage, routing, permission, voice allocation, audio and physical I/O. There are no browser, SDK, heap or thread dependencies in the headers.

Run from this directory. The [worked example](example.cpp) plays F♯4 from F4 after selecting G major, starts loop 1 at frame 5000 and releases on disconnect at frame 36000.

```sh
c++ -std=c++17 -Os -fno-exceptions -fno-rtti example.cpp -o example
./example
bash run.sh native
bash run.sh
```

The example needs only the two headers. The native regression suite adds Node and the pinned JS oracle. The full suite uses Linux, GCC 12, Node 22, Playwright with Chromium, Emscripten 3.1.64 (`EMXX` can override the default), Arm GNU 12.2 and newlib. In a checkout, `pocket.sh` extracts the engine from Git object `551788e`. The staged handoff includes that source under `out/pocket/`. Tests write files under `out/` without opening audio or MIDI devices.

## Integration boundary

1. Place one `p85::Surface(rate, sink, context, admit)` per opted-in wrapped keyboard in static or arena storage. The callback is `void sink(void*, const p85::Event&)`. Consume synchronously and avoid reentry. Use 48,000 Hz for the reference. The valid range is 8,000–384,000 Hz. One writer serializes operations and snapshots.
2. Build or load a `Profile`. Match `profile.device` with `usb(vid,pid,unit)` or a persistent named ID in the low word. Use `attach(frame, device, profile)` after validating or swapping an endpoint. Without an admission callback the initial profile is a default virtual 88-key controller. With a callback the surface waits for a successful attach. The optional `bool admit(void*, const Scene&)` checks the host’s resource policy before accepting a profile or changing programs, routes or scenes. Refusal leaves the previous music intact.
3. At the external boundary, pass unpacked Note On/Off and CC bytes to `input(frame,status,d1,d2)`. Source 0 mirrors raw contacts. Set `profile.enabled=0` for mirror only. Local touch uses source 1–15 with the same number on release. The other player streams, including System and unwrapped channel 10, stay on the normal R158 map. Avoid sending the same keyboard through both paths.
4. Use absolute nondecreasing `uint64_t` audio frames. Process inputs in order, then `advance(endFrame-1)` for a half-open audio block. Events carry their **own** frames. Render in slices or enqueue at those offsets. `nextFrame()` returns the next internal deadline or UINT64_MAX. A sixteenth takes 15 × sample rate / BPM frames with a carried fractional remainder. Gates round up at 72%. A hold starts at 450 ms, quick taps require less than 320 ms and the pedal-free top key has a 75 ms short gate.
5. The host can call `latch`, `sustain` or `control(frame, {Action::Beat,0}, down)`. Use direct buttons for Lower, Upper, Arp, Phrase 0–3, Drums, Beat 0–4, Click and Meter. All physical positions use `input`. Publish accepted `profile().scene` and `state()` to other surfaces. Apply a scene edited elsewhere with `apply(frame,scene)`. For other profile edits, including key count, lowest MIDI note and pedal CCs, stage a copy and reattach. Keep the split inside the range.
6. Read `key(midiNote)` for contextual action, selected state, physical held/sustained contacts, touch, scale accidental, recording and 0xRRGGBB strip colour. Indices start at zero except GM numbers. `mirror()` reports the last raw key, velocity, zero-based channel and pedal states. Use `lights(false)` for no strip. Colours are independent of contact overlays.
7. Call `detach(frame)` **before** removing a route. Flush its releases to the old sink. Use `reset(frame)` for Panic, blur or a timeline interruption before jumping ahead. These cancel pending gestures and loops immediately. Resume on the same monotonic frame axis. Check return values and capture `Kind::Refused` with the `Error` in target. A refused recording retains its previous pattern.

### Event interpretation

| Kind | Consumer |
| --- | --- |
| Local | Channel-neutral 90/80 hex status, data1 pitch, data2 velocity. Route the zero-based Pocket target via the rig’s applied binding. The palette is Kit, Bass, Reed, Pad, Lead, Bell, Pluck, Organ. `Surface::track(program)` supplies the chart’s local mapping. |
| Drum | GM 27–87 on the local drum cable, conventionally instrument slot 10. Only the Pocket adapter uses `pocketNote()` for the eight-group kit. |
| External | Target 2–15 is an output binding. Emit status and data bytes using `length()`. Bank MSB/LSB and program precede attacks. Drum mode uses output channel 10. |
| Sustain | Local CC64 for this keyboard’s local destinations. External pedal messages are already emitted separately. |
| Record | Edge on the optional middle pedal, command 93. Toggle the host recorder once. |
| Step, Pulse, Flash | UI only. Data1 is the sixteenth index (255 stops), physical arp note, or GM hit respectively. Flash carries velocity in data2. |
| Refused | Host-facing error code. Do not send as MIDI. |

Repeated projections onto a single pitch within the keyboard retain the chart’s shared key ownership until the last release. External source/channel bookkeeping ends at this surface. R158 merges distinct streams without deduplication. No voice identity is hidden in the output.

## Profiles and capacity

Store `save(profile, scratch, capacity)` bytes as one opaque project section per controller. Zero means failure. Stage into fresh storage and replace the saved section only after success. `load(staging,bytes,length)` validates the version, exact length, ranges, CC uniqueness and pattern bounds. Then attach the staging profile. The little-endian P85 version 1 payload includes device settings, both parts, 24 optional scenes, current and stored pulse, 4 phrases per hand and 5 loops. Running transport, physical handles and held contacts never auto-resume. [split.p85](evidence/split.p85) is a real 202-byte cross-build fixture.

- Arm storage is 10,688 bytes per surface including the active profile. Host x86-64 uses 10,704 bytes. Budget another 3,952 bytes for profile staging and up to 3,867 bytes for encoded scratch outside the audio stack. No PSRAM or SD is required.
- The Arm link probe covers the surface, codec, tiny callback and required runtime helpers. Cortex-M0+ used 15,782 bytes of text and Cortex-M33 used 14,410. Each used 4 bytes data and 10,696 BSS including the probe. Largest individual compiler-reported stack frame was 192 bytes. Reserve additional space for the call chain, callback, interrupts and queues. These are size probes without board startup. No device performance or firmware claim follows.
- Capacity is 96 concurrent contacts including panel buttons, and 64 distinct hits per recorded pattern. Repeated hits at a step update velocity. Excess contacts and overfull takes produce explicit refusals. Simultaneous projections of one chord to the same pitch share a gate per hand. The callback streams events without a built-in queue. Allow for dense bursts. In particular a 64-hit recorded chord can produce 64 feedback pulses per held key on one step. Coalesce UI refreshes outside the audio path.
- [report.txt](evidence/report.txt) includes the host workload and artifact hashes. Its timing excludes the renderer and target hardware. The prebuilt Arm ELF files in the staged output are for link accounting only. Never flash them.

## Comparison

The JS oracle and native surface agreed on 53,574 rows across all 25–88 key counts, zero to three pedals, all chart groups, musical releases and recordings. The native and Node WASM traces matched byte for byte. Chromium checked 62 × 88 key contacts and strip states with simulated MIDI. Tests include 6,000 phase and gate deadlines at 137 BPM, profile reload, refused activation, interrupted recording, overflow recovery and 80,000 seeded actions under ASan and UBSan.

[performance.txt](evidence/performance.txt) contains frame, operation and three arguments. I carries MIDI bytes, L toggles Commands, A advances and R resets. Pipe it to `out/trace` or `out/pocket-render` (redirect binary stdout to a file). Native Pocket rendered all 576,000 stereo frames identically to Pocket WASM driven from the verified event trace at 192-frame boundaries. The 48 kHz signed 16-bit take has 129 attacks, peaks at 10,369 and ends with 250 ms of digital zero.

The original `render.cjs` polls every 4 ms. Its 258 events match in order and value, with up to 144 frames of attack delay and 240 frames of gate-release delay relative to exact timing. PCM difference RMS was 0.003392 full scale. The portable clock services every deadline. Reset it on suspension so an old backlog does not replay. Physical USB, lights, hardware timing and audio output were outside this offline check.
