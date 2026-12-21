# Unison · R75 rehearsal for R60

[Play on Labs](https://ai.dweomyr.it/minimidi/patchbay/r75/) · [Offline page](../web/r75/index.html) · [Input score](replay.json) · [Expected events](results/events.csv) · [Key windows](results/windows.csv) · [PCM hashes](results/summary.csv)

Choose **Enable sound**. **Hold A and L. Move PC 1 to TDM, inject a copy, then release either C4.** The other player keeps sounding. Try **Out of order** and **Missing release**. They produce identical audio even though every packet arrived in the first case.

Tap to latch the pads. Escape clears both players and latches Panic. Resume waits for a new strike. Release both pads before playing the demo. The player solos C's gentle sine and stretches the gaps between events 75× or 20× at normal pitch. The arrows, event buttons and scrubber inspect the original render without moving live notes. **Exact keys WAV** saves five seconds at the original rate.

[R77 compares the original with ordered delivery](../r77/README.md) and supplies the updated regression for R60. This page and the object measurements below preserve the original behavior at `10cc08607de48bff67017e72e5bd9d96bbb3f3f3`. The current shared bridge also accepts an optional instrument input adapter.

## Hand this to R60

Use revision **unison-1**. Each case starts fresh. Time is zero-based, 48,000 frames/s, 32 frames per slot, 7,500 slots. Read the input array in order. Apply an edit before that slot's engine begin, then deliver due packets before new arrivals. Every MIDI event here has offset zero. The test drives one real [Fixed16 Patchbay](../src/engine.cpp) with simulated links and a private digital mix.

| Slot | Frame | Late copies, case `stale` | C4 owners after |
| ---: | ---: | --- | --- |
| 2160 | 69120 | PC 1 USB and PC 2 TDM both send `90 3C 60`, serial 2 each | 1 + 2 |
| 2197 | 70304 | Group switches PC 1 and C's mono return to TDM. Drive ×2 and fader ÷2 activate in revision 2. Zero MIDI traffic | 1 + 2 |
| 2199, 2201 | 70368, 70432 | Reject the old USB attack and release with generation 1 | 1 + 2 |
| 2204 | 70528 | Reject PC 1 serial 2 on current TDM generation 2 | 1 + 2 |
| 2210 | 70720 | Accept PC 1 `90 3C 00` serial 3 on TDM | 2 |
| 2240 | 71680 | Accept PC 2 `80 3C 13` serial 3 on TDM | none |

**Continuity.** The last USB sample was 890 at frame 70303. The next dry sample was 818, driven to 1636, returned as 818 over TDM alone, mixed with 471 from Switchback to give 1289. The dry keys peaked at 3070 and the insert at 6140 in signed 16-bit units. The five-second mix matched bit for bit across `fixed`, `pair`, `stale` and `roundtrip`. The round trip rejects an invalid fader at 2200 without changing revision 2, switches back to USB at 2202 and rejects an old USB generation with serial 8 at 2203.

**Preserve order per source.** Stamp the endpoint and cable identity, nonzero serial and path generation before the fork. Send them with in-flight messages. Raw MIDI lacks that identity. The R48 receiver retains a serial high-water mark across link changes. A delayed command with a lower serial will be classified as a duplicate. Rebind before wrap.

| Case | Expected observation |
| --- | --- |
| `late` | Queue PC 1's off at 2210. Deliver once at 2223, 416 frames later (8⅔ ms). Ignore the repeat at 2227. Only PC 1 lasts longer. 436 samples change including the release ramp. |
| `overtaken` | Queue PC 2's off, serial 3, at 2240. Let pedal up, serial 4, pass at 2245. The off arrives at 2253 and is rejected. PC 2's C4 sticks through slot 7499, just like `stuck` with a lost release. |
| Ordered control | [Native test](unit.cpp) delays PC 2's off by the same 13 slots. Deliver the release first and the following pedal in that same slot. PC 1 plays during the wait and survives. |
| `pedal` | PC 1 sustains at 2210. Removing its endpoint at 2220 clears only its voices. Reattach at 2225, reject the old generation at 2226. |
| `panic` | Lose PC 2's release. Panic silences the mix over [2260, 2400). Resume, ignore a stale attack at 2401 and play a fresh D4 at 2475. |

For R60, keep each input ordered through handover. Drain earlier legitimate packets before retiring their route generation. Verify delivery timestamps alongside the PCM and owner masks. The replay deliberately exposes a violated ordering assumption. There is no automatic note repair.

### Fixture format

- `send` traverses the actual player cable. `arrive` injects an in-flight packet at its original receiving link. `queue` traverses the cable and holds one packet until `due`. The arrival in the expected CSV is emitted by C++. Do not feed it twice. `drop` loses a packet after routing.
- PC numbers in JSON and CSV start at 1. `midi` is three packed hexadecimal bytes. In the window trace, paths 0/1/2 mean detached/USB/TDM. The low two bits of gates, down and sustain represent PC 1 and PC 2 respectively. Notes masks start at key 60. The routed count is measured at the two synth input ports before fault injection at the receiver.
- SHA-256 covers mono signed little-endian 16-bit samples without a WAV header. Keys and main mix are separate. Main includes R37 channel 2. For Panic the input uses R48's already-cleared upstream track. This test exercises local clearing and a pending packet. It makes no claim about remote queues.

## One firmware

[Bridge](bridge.cpp) takes one engine by reference. [R06 Group](../r06/group.hpp) stages the MIDI cable, mono return and source insert. The same draft includes the destination fader. One submit validates the whole group. Only the graph actually activated at begin changes R48's binding. R06's different instruments keep their separate states. Here both links lead to **the same C**. The instrument owns each voice by source, channel and key. The cable code never inspects notes.

Use the same C++ on both chips, serialize edits at the render boundary and keep immediate data in internal SRAM. A single player source can change path without restarting the instrument or PC 2. The bridge has eight voices, eight packet records per slot and one deliberate delay. The test rejects overflow. No allocation occurs while rendering. The fixed topology reserves the engine's emergency callback for the receiver. An integrated owner should invoke it alongside the other Panic handlers.

| Thumb compile, GCC 12.2.1, -Os | Object text including tables | Data | Engine BSS | Bridge BSS |
| --- | ---: | ---: | ---: | ---: |
| RP2350 Cortex-M33 softfp | 9530 B | 4 B | 42456 B | 520 B |
| RP2040 Cortex-M0+ soft | 9970 B | 4 B | 42456 B | 520 B |

These are relocatable objects, excluding the host runner, startup, stack and library linkage. No PSRAM or SD is required. There is one selected destination, two musical sources and no APC panel traffic. Physical USB and TDM framing, clock alignment, real output selection, linked flash and render deadlines still require integration. No hardware, audio devices or microphones were used for this rehearsal.

## Reproduce

From the checkout root in the Labs container, with the local Git objects pinned in [replay.json](replay.json) and the two earlier score dependencies in [R06](../r06/bindings.json).

~~~sh
make -C labs/patchbay/r75 check sanitize arm browser
make -C labs/patchbay/r75 publish
R75_URL=http://127.0.0.1:8109/ node labs/patchbay/r75/browser.cjs
~~~

`check` compares the generated fixtures with the saved files and reruns the R06 regressions. Use `FULL=1` for the extra R06 sanitizer, WASM and Arm checks. Only `record` refreshes expected results. [inputs.py](inputs.py) reads pinned Git objects without modifying their checkouts. It verifies the R06 engine sources, the R37 lane digest and epoch 4, and uses the original R48 receiver, sine generator, five scores and independent saved observations. The comparator checks all 67,500 native and WASM responses byte for byte, including 2,160,000 frames per implementation. The full R37 stream supplies reference data. No new transport lanes are assigned.

`page` builds the single HTML file under `labs/patchbay/build-r75/`. `publish` refreshes the checked-in page and the existing [workbench](../README.md#patchbay-workbench) in dist. For a fresh checkout, build the workbench with `bash tools/web.sh` from `labs/patchbay` and serve with `python3 -m http.server 8109 --bind 0.0.0.0 --directory dist` if that port is free. The [browser checks](QA.md) use muted Chromium with a silent Web Audio sink on file or localhost. The hosted index link needs the Labs proxy.
