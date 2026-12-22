# R157 · Shared APC Key 25 mk2

[Play APC Live duet](https://ai.dweomyr.it/minimidi/apc-emulator/shared/) · [Evidence](results.txt)

A opens on Scenes, B on Play. Enable sound if desired. Press Play, launch a scene on A and play a drum on B. Choose MIDI on both, tap a top-row pad on A, and watch both keyboards change. Disconnect A. Change the patch again on B and reconnect A. All musical state stays with the player. The browser uses two local controllers. It never requests device access.

## Bring it into R164

**Copy six headers** with their relative paths preserved from labs/apc-emulator. Use C++17 or newer. No audio backend, device driver, Lua interpreter, heap allocation or second sequencer is needed by the surface.

- `r157/apc.hpp`
- `performance/{controls,song,kit}.hpp`
- `r66/files.hpp` and `r135/keys.hpp`

For the R158 adapter also take `r157/patch.hpp` and put R158 on the include path. The original standalone renderer now instantiates the same Controls template. The portable surface binds its own navigation and gestures to shared state. Leave the old Pocket snapshot in place for comparison.

```cpp
#include "r157/apc.hpp"
static apc::Project<2> set;  // 2 RAM save slots, or apc::Performance for 8
static apc::Event last;
static void play(void *, const apc::Event &e) { last = e; }
static apc::Surface keys(set, 48000, play, nullptr);
static apc::Feedback image;
void example() {
  set.song.midi.wet[0] = 4;  // Keys to column 3
  set.song.midi.wet[4] = 1;  // Pads to Kit
  set.song.audio.wet[0] = 255;
  keys.usb(0, {0x09, 0x90, 62, 100});    // last.wet == 4
  keys.input(1200, 1, 0xb0, 55, 1);     // K8 increases master by 3
  keys.feedback(1200, image);
  keys.disconnect(2400);                 // paired Note Off at frame 2400
}
```

**Clock and edits.** Use one serialized writer. Keep the project alive across every attachment. Each surface accepts nondecreasing uint64 absolute audio frames at the supplied rate. Keep this counter running across transport rewinds. Split render blocks at the scheduled events. Send status, data1, data2 on zero-based mk2 cable 0 (keys, sustain) or 1 (controls). Supply zero for unused data. USB-MIDI 1.0 event packets and screen gestures enter the same handler. Accept channel 1 as documented for the mk2. Ordinary multichannel keyboards go to R158 or R156 separately.

**Playhead.** Feed the applied track heads into `set.cursor[i]` before input and paint. Step is zero-based 0–31. Set secondHalf to round recording to the next sixteenth. Pending is a requested slot 0–4, State::none or State::halt. Publish the actual slot and stopped flag through `song.slot[i]` and `song.stopped[i]`. Either use the sequencer heads as in band.hpp or call boundary() at an applied launch. Also publish playing, paused, recording, panic, armed and mix changes. Keep validated slot, kit, FX and MIDI ranges when importing another project.

Steps shows four sixteenths down each column. Read `surface.panel.visibleBeat()` for the displayed bank 0–7. The selected part's applied position controls the bank, with the first running lane as fallback when that part is stopped. The overview computes the bank directly on every event and paint. A seek or wrap needs no extra command. The held edit stores track, slot and step until release even as the visible cells change. The 32-step page stays fixed. Stopped browsing uses the manual bank. The older Lanes view uses two eight-step banks.

**Admission.** Optional `set.apply` receives context, frame, previous State and proposed State synchronously. Return nullptr to commit or a short reason to roll back the musical edit. Validate resources before changing a graph. A refused edit returns false from input, with the reason in panel.msg. Keep Stop and Panic available. A changed silence counter tells the host to retire sound and pending output globally. For external Panic, stop the rack and call panicNow(). Live MIDI is delivered separately, including releases when a recording edit is refused. RAM Files and macro captures are shared. Observe saveVersion and saveIndex to persist a validated snapshot through the project owner. The surface never mounts storage. The optional Library binding takes R135 key gestures on a local cursor and its host-published lamp word. This is separate from project storage.

**Routing.** Each Event has neutral status/a/b and wet/dry destination masks. Bit i denotes performance column i. The example maps Kit to slot 10 and Reed to slot 1. These eight visible parts are a chosen projection of the player's slots. R158 owns the 16 external channel assignments. Focus bypasses ordinary key routing on the single-part editors, including 32 steps. A Preview needs a host gate. Apply sourceFX() only to wet destinations and sinkFX(i) to both. Standalone names and insert IDs follow Live. Use the same column assignment through matching releases. Keep path distinctions at the boundary, with independent ports where required. Merged cables carry no hidden sender. Protect against stale sessions before calling the surface. Disconnect emits outstanding offs and a pedal lift, and cancels held gestures without stopping the band. Start a replacement only after retiring both old ports.

**Graph example.** See `graph-test.cpp` for the R158 and R159 wiring. Register the two raw roles as Panel and Panel | MidiOut. Call Link.stage from Player.panel, Link.retire from Player.lost, then Link.drain immediately after each receive or detach returns. This avoids graph reentry. Handle a refusal separately from transport failure. Send feedback only to the panel ticket. Lamps.flush retries unaccepted changes within a packet budget. Reset its cache on port replacement. For screens, drop each 0x19 USB header, send the 55 triples to the controller's own feedback port and pass the separate 73 bytes to setKeyLights. The physical keybed has no MIDI-addressable strip. See PROTOCOL.md for the palette and local octave lamps.

## Run and verify

Run from the lab root or exported R157 directory. Native tests use g++ and sanitizers. The comparison builds the pinned Pocket reference with C++20. For the graph trial the checkout reads the pinned R158 headers from git and R159 runtime from the shared handoff. The exported directory includes both under inputs. R158 pin e3cd03835a3d5daca817a57dbe626b63e553c542. R159 pin 02345b589855a09faf791e63d8e8b2844d91c57b.

```sh
bash r157/build.sh native
bash r157/build.sh graph
bash r157/build.sh compare
bash r157/build.sh arm
bash r157/build.sh wasm
bash r157/build.sh web
node r157/follow.cjs
```

Use EMXX to override the Emscripten compiler. The export includes runnable native binaries and Node WebAssembly replays in bin, plus web/shared/index.html. To try the staged pages serve web locally and open /shared/. The existing Labs server listens on 8103. With Playwright installed, run `node r157/browser.cjs` there or set APC_URL to the full local /shared/ URL. In the full checkout, `bash r157/refresh.sh` rebuilds all affected web players using the prepared public R135 fixtures. It updates only the embedded engine in Pocket and P85 Wrap. Run `bash r157/check.sh` for the full check including original Live, R101 and R135 regressions in the prepared checkout.

## Evidence and bounds

- Native and Node WASM agree on 267,072 frames at 48 kHz, stereo signed PCM16, hash f77bb483. The second input stays audible after the first disconnects. A pending launch completes. Panic returns zero.
- 2,282 input edges matched every lamp and key byte against the ca7af6f panel in Pocket at fixed time. Additional tests cover the intentional new time-window behaviour, jump, rejection, sustain, held edits, file recall controls, optional library gestures and LED backpressure.
- Simulated USB class packets and a virtual replacement passed through R158 into the real R159 software rack. Peaks 998 and 890, zero remaining voices and a silent tail. That exercise uses dry notes. The separate Band example uses the existing Live synth, sequencer and effect paths. Full common project assembly belongs to R164.
- ARM object builds for Cortex-M0+ and M33 measured 3,824 bytes per surface, 16,116 for a shared two-save project, 293 per feedback image and 116 for the optional lamp cache. The eight-save project occupies 38,292 bytes on WASM. The prepared ARM object includes code for a single surface and two saves. This excludes the rack, graph, audio buffers, linked libraries, stack and platform. No board, USB timing, strip or physical audio test was run.
