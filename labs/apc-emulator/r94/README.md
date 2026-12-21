# R94 · One instrument, three views

[Try the lab](https://ai.dweomyr.it/minimidi/apc-emulator/r94/) · [Replay](../web/r94/replay.json) · [Test results](results.json) · [Studio link sizes](links.csv)

**Recommendation for R32** — Keep one owner of the instrument in miniMIDI. Give each attached controller its own page, focus, connection and pedal state. A preset changes the shared sound in a single revision. Moving around a surface never changes the sound. This is a proposal for review.

## Try it

Choose **Run replay** or **Step**. The first step starts from factory Reed. The controls remain available for taking over. Reset starts fresh. Release all stops the notes and keeps the edits.

1. The APC sustains B4. The P-85 selects Upper, joins B4 and recalls Brass with D1. The browser stays on Presets. Check that Drive, Tone and Level become 119, 104 and 92 together.
2. At steps 4–6, paused browser feedback leaves Tone at 104 after an APC turn to 105. An old Felt recall fails. The returned state refreshes the browser and the old snapshot cannot rewind it.
3. At steps 8–10, use Shift + Select and the second lit pad on the APC. The browser keeps Controls and the P-85 plays through its local mode change. The two pedals now share B4.
4. Steps 11–14 disconnect only the APC, change Drive, then reconnect. The APC returns to Presets, with the latest values and no held keys. The P-85 releases B4 last. All three end on revision 5 at 92, 105, 81 with zero gates or sounding voices.

The walkthrough advances 30 digital blocks per step, then 480 for the release. The screen waits 2.9 seconds between steps for reading. Manual play follows the browser clock and keeps the most recent waveform visible. A held gate and an active voice are shown separately. The original R94 run was digital only. The web page now offers **Enable sound** for the same stereo PCM. Run replay plays the joined 1.16-second phrase at its true rate while the guide advances slowly. Step plays one slice with a short fade at its edges. There is no microphone, hardware MIDI or board access.

## What is shared

[engine.cpp](engine.cpp) runs the same C++ owner on native and WebAssembly. It links the exact R90 control implementation at `98ac4ffc01fe`, R46's sample player and the compiled Ember stages. The verified minimal package supplies one 53,448-byte Reed SF2 and its 123-byte index. Felt, Reed and Brass are parameter sets for this one instrument. The bundled Lua 5.4.8 runs the fixed setup at build time with four project operations and an instruction hook. It resolves Drive, Tone and Level to CC74, CC71 and CC7. There is no live script loader or writable media.

| Surface | Local controls | Shared actions |
| --- | --- | --- |
| APC Key 25 mk2 | Shift 98 + Select 86 on panel cable 1. Release pad 24 for Voice or 25 for Presets. Track buttons 64–66 set focus. | K1–K3 send CC48–50 with 1 or 127 for a tick. The first three Voice rows set eight absolute values each. Pads 32–34 recall presets on Presets. K8 stays reserved. Keybed and CC64 use cable 0. Shift + Stop clears the notes. |
| P-85 wrapper | Simulated left pedal CC67 enters Edit. A0 and B0 focus Lower and Upper. Both halves target Reed. | In Edit, C1, C♯1 and D1 recall the three presets. Keys 48–71 stay musical. The right pedal sends CC64. A release follows its original press across a mode change. |
| Browser | Controls or Presets and slider focus. Pause updates and deliver an old snapshot to test lag. | Absolute 7-bit edits, preset recall and a B4 key with its own sustain. A stale pointer drag stays rejected until a new gesture. |

The APC reuses the [R09 component](../web/apc-key-25.js), [R68 picker](../r68/picker.hpp), [R78 sampled set approach](../r78/README.md) and [R85 panel shortcut](../r85/README.md). LED messages return on cable 1. The first two R86 Atlas page changes at `3009c3e39ec6` supply 12 actual panel edges. With B4 sustained the page changes occur at frames 6,272 and 25,472. R94 maps Atlas's second slot to Presets because Reed has no Space effect. Only the two relevant slots are enabled.

The wrapper follows Jill's original P85-wrap-manual.pdf and miniMIDI-P85.html key chart. The screen exposes the six low keys and both middle octaves. The input model accepts 21–108. In Edit, unused outer keys are consumed. Holding B♭0 suppresses recall because the original chart uses it for Store. Storage, the rest of the chart, independent instruments per half and the electrical pedal mapping remain outside this simulation. The left pedal number and preset assignments are experiment choices. The source documents stay private. [Attribution and licenses](../web/r94/licenses.txt) include GridPico.

## Handoff and conflicts

Pass each replay command's first eight unsigned words to [perform](engine.hpp) in the order recorded. The ninth is the expected result. The file names the operations, results and view fields. Sources 0, 1 and 2 are the APC, piano and browser. A source may have multiple cables. The keybed and panel operations preserve status, note or CC, and value. The applied revision starts at 1. Connection sessions start at 1 and sequence numbers increase within each session. Apply all commands for a step before rendering its block count at 48 kHz, 64 frames per block. Compare cumulative frame, values, local views, B4 owner bits 1/2/4 and the step CRC32 of interleaved little-endian stereo PCM16.

For example, after a reset, `[2,1,1,2,0,92,0,1]` sets Drive to 92. Then `[0,1,1,1,176,49,1,1]` turns K2 one tick on the same boundary. Both return Applied. The second uses the current Tone despite its older observed revision. The result is r3 at 92/48/80. Reversing the commands rejects the browser edit and returns r2 at 91/48/80.

With all three editing Drive at frame zero from r1, the owner serializes in arrival order. All six permutations were checked.

| First command | Final Drive | Revision | Rejected stale edits |
| --- | ---: | ---: | ---: |
| APC +1 | 92 | 2 | 2 |
| Piano Brass | 120 | 3 | 1 |
| Browser 103 | 104 | 3 | 1 |

A relative turn uses the latest value. An absolute command must match the current whole-instrument revision. A stale command gets the current snapshot without automatic retry. Older snapshots, old sessions and repeated sequence numbers are ignored. Disconnect clears only that player's inputs and uncommitted gestures. Reconnect starts a new session and hydrates it from the owner. This test assumes ordered delivery within each source. It does not repair lost events or define identity after a power cycle.

**Open decisions**

- One revision keeps preset changes atomic and can reject independent slider edits. Per-parameter revisions could merge disjoint edits if preset writes still check all affected controls.
- While a pitch sounds, its first attack supplies velocity and the last owner's release closes the gate. This prevents one pedal cutting another player's note but suppresses another articulation. Separate per-player voices would cost more polyphony. Reed's B4 ends naturally at frame 30,528 with velocity 91. A later player can re-strike an ended or stolen voice even while another pedal still owns the pitch.
- The model remembers page and focus for a recognized surface. A real device needs a pairing rule before inheriting those choices. The piano's momentary Edit always clears on release or disconnect. Preset permissions and whether Lower and Upper should address distinct instruments are product choices.

## Evidence

- Native C++ under ASan and UBSan matched WASM on 516 observations, each with 80 state words and 43 feedback values, and all 1,415,744 stereo frames. The 33-command guided replay alone renders 55,680 frames, CRC32 `bb826055`, with one rejected edit and two discarded snapshots.
- Four two-bar renders of Night 8 track 0 match the R90 per-channel CRC32s `38df0953`, `42465b4e`, `31efdbd0`, `ec93d379`. Each has eight attacks over 184,320 frames. Program 0 is already selected. The test also covers all six pedal release orders, rejoining each source, deliberate voice stealing, old LED feedback, a held low key reused as a command and canceling a pending APC selection by disconnect.
- Chromium on the lab origin exercised the 14 steps, both APC cables, knob and slider edits, a mid-drag collision, two concurrent touch contacts, keyboard, blur, panic, six widths from 320 to 1,450 pixels and both symbol click and keyboard activation to the Labs index. Only the index destination is stubbed. All instrument assets are local.

### One firmware

[studio.sh](studio.sh) uses the R76 helper at `cc62abd4e357` and the same Studio baseline as R90 at `68a258cb8d29`. It links all five entry points into a disposable full Studio image using Studio's DSP kernels. The measurements use the linker boundaries for flash and static SRAM. The scheduler does not call this module on a board. These are link checks only.

| Build | Flash bytes | Added flash | Static SRAM bytes | Added SRAM |
| --- | ---: | ---: | ---: | ---: |
| Pico 2, RP2350 Arm Cortex-M33 softfp | 1,506,376 | 64,512 | 221,820 | 42,304 |
| Pico, RP2040 Cortex-M0+ Thumb | 1,520,428 | 65,288 | 226,144 | 42,320 |

The stock path uses internal SRAM for the 32 KiB cache, six voices, controls and imminent block. Sample and index are in flash. SD and optional 8 MiB PSRAM use zero bytes. The 800 kB/s sampler setting is a modeled budget. Board clock, worst render time against the 1.33 ms block, heap/stack peaks, contention, actual USB traffic and physical response are unmeasured. No firmware was installed.

## Reproduce from labs/apc-emulator

Use a Labs checkout containing the pinned Git objects, C++20, CMake, Ninja, Node 22, Playwright with Chromium, Emscripten, Python 3, Arm GCC 12.2.1 and Pico SDK 2.1.1. The minimal R90 packer reports the optional EDITOR.HTM absent. This workbench supplies its own editor.

```sh
bash r94/build.sh
node r94/test.cjs
bash r94/link.sh
bash r94/studio.sh
cmp r94/links.csv build/r94/studio/results/links.csv
```

The first link checks the module alone. The second measures the full images. The default tests compare the checked-in fixtures. Use `node r94/test.cjs --write` only for an intentional fixture refresh. PCM is compared in ignored scratch space and discarded.

Use the existing host on 8103. For an isolated checkout with no host, start `python3 -m http.server 8103 --bind 0.0.0.0 --directory web` and run the browser check in another terminal.

```sh
APC_LIVE_URL="http://$(hostname -I | awk '{print $1}'):8103/" node r94/browser.cjs
```
