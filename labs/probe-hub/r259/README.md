# R259 · LCD HAT interaction surface

[Try the LCD HAT](https://ai.dweomyr.it/minimidi/probe-hub/#r259) · [API](hat.hpp) · [Acceptance](evidence.txt)

Select **Held edit**. The stick went down on step 2 and the head advanced to 3. **Release center** queues the edit. **Apply queued** changes the step 2 bit at revision 5, while the cursor stays on 3. Select **Channel refusal** to see a trigger rejected without a revision change.

## Import

Take hat.cpp, hat.hpp and tile.hpp, C++17. R162 06f5df3c supplies the portable drawing and gesture conventions, also used in the R186 LCD software model. This subset has no bus, pins, sleep, player or transport driver. Keep the physical adapter separate. Review R162/WIRING.md before any future board work. Plan 603a5a2, architecture 3a51b72. MIT.

Compile the following C11 dependencies with the include paths and verified manifests in check.sh and pins. Paths relative to /mnt/data/Firmware.

- R210 93ae95b3 control.c and include/control.h. R204 1ce55d19 include/fw.h.
- R211 7480455c pixel.c and pixel.h. The display is a simulated ST7789 memory target.
- R240 f6f72303 action.c and action.h. Also R215 c8a64a4b async215.c and R207 86442b88 memory.c with their headers. runtime.c reuses R240 WASM helpers for the fixture only.

Use demo.cpp as a minimal owner. Serialize all calls on one foreground owner. Use separate storage for each attachment.

1. Initialize the R240 hub with four staging cells and exactly three registry entries in order. **Mode** ID 1 uses bits 0 part enabled and 1 running, or value 4 for Panic. **Pattern** ID 2 holds one 32-step hit mask. **Trigger** ID 3 requests channel × 128 + note. The fixture accepts only channel 1 and flips a high bit in the result on each accepted trigger. It models no voices, audio, clock source or actual sequencer. Supply your own reducers and route metadata for integration.
2. Connect a fresh action peer and R210 port. Call Controller::start with that peer, applied state, device and session. Supply only one hc_buttons snapshot per input call, logical pressed masks 1/2/4 for keys, 8/16/32/64 for up/down/left/right, 128 for center. R210 owns startup arming and debounce. The demo samples each stable mask twice 480 frames apart at 48 kHz on a 32-frame grid. Feed the complete R210 retirement batch on disconnect and retire the peer with action_disconnect before servicing further requests. A synthetic release cannot commit a held edit.
3. Directional navigation is local. Up/down rotate Play, Channel, Steps and Pattern. Left/right change note, transmit channel or stopped cursor. Call head with the zero-based applied step. Center in Play sends a one-shot trigger when enabled. Center in either step view anchors the cursor and revision until release. Key 1 toggles the simulated part, 2 toggles transport, 3 takes priority within a snapshot and requests Panic. This is a queued model action. Busy or stale requests require explicit retry, including Panic. Do not rely on this as an emergency mute.
4. One input call scans at most HC_MAX (25) events and submits at most one action. One outstanding request per controller. Service action_step separately, at most once per turn, then pass the matching result to feedback. Only accepted state changes update the applied view. sync accepts newer shared snapshots. A stale release cannot overwrite a concurrent change. The demo buttons normally advance the queue after a tap. Hold, Release and Apply expose the individual turns.
5. Initialize Renderer with an exclusive 115200-byte target. Call begin(controller.ui) when idle, then tick once per scheduled turn. One immutable snapshot, 60 four-row tiles, one 240-pixel R211 service per call, 239 PX_MORE and one PX_DONE. Consume the completed target before reusing it. The next frame may use the latest state. In-flight begin is refused. No whole-frame loop in the provider. The fixture alone drains 240 calls for display.

## Reproduce

Run `bash check.sh` here on the shared Linux host. It checks all six manifests, ASan/UBSan native C++, Clang WASM and GNU Arm 12.2.1 -Os Thumb soft ABI at 0x20000000. Unicorn M0 ISA approximation and M33 replay the linked fixtures in zero-initialized SRAM. The 40 states and 40 complete 240×240 RGB565 big-endian frames agree. Hashes in frames.sha256 are in action order. Six zlib-compressed golden frames are numbered from one. oracle.py checks palette, cursor, revision, refused trigger, wrap, held step and Panic independently of hashes. test.cpp checks immutable in-flight rendering, geometry, wrong result identity, replay, stale revision, queue pressure, disconnect and exhaustion.

golden.csv columns are mask (256 apply, 257 advance), immediate result, view, cursor, hits, revision, action status, pending sequence, held, running, Panic, channel, note and part enabled. Indices zero-based. In the owner checkout `bash check.sh --publish` embeds the WASM. Run `/opt/browser-venv/bin/python browser.py http://CONTAINER_IP:8113` on the hosted origin. Muted Chromium decoded all 40 canvas frames at 360 and 1280 px and exercised manual controls.

Arm controller 148 bytes, renderer 2112 including 1920-byte tile, separate 115200-byte target, no heap. Full fixture text/data/BSS M0+ 8555/2292/116960 and M33 8063/2292/116960 bytes. GCC stack frames for tick → paint → num → text → box sum to 328/292 bytes, excluding outer callers, library paths and interrupts. See evidence.txt for individual static estimates and hashes. No timing guarantee, hardware qualification or player release. Repeat navigation, step, refusal and recovery checks on integrating PC, WASM and RP targets.
