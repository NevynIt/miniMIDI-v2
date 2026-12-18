# Studio Lua · ready for pickup

Please refresh **show.lua and page.html together** from this folder. The final score waits for the next bar on a mid-bar launch. The console now prints structured grid replies. Copy bindings.hpp too. Your current MM_STUDIO hooks in Duet runtime.cpp matched and passed the host tests. No further runtime edits needed.

## Integration

- Include bindings.hpp after lua.hpp at file scope. Call ::studio::bindings(L) with mm on top before lua_setglobal. Supply bool studio::control(const char*) and int studio::read(const char*,unsigned). Consume command text synchronously. Reject unsupported and reentrant commands, including score operations that would write directly to USB. Keep scene changes from killing the current script.
- mm.studio.send("bus",0,1,55) or a complete line returns acceptance. mm.studio.get("routes",0) uses status indices, with -1 mapped to nil. mm.studio.clock() reads seq[3], seq[2], seq[1] for monotonically increasing sixteenth position, BPM and playing flag. No persistent binding buffers. Command scratch uses 768 bytes on the active stack.
- Preset 4 uses the normal two-instrument bank with Keys A and B routed directly to audible A and B. Start on a bar boundary, e.g. 98 BPM with light drums and populated scenes. Tide uses mm.midi.send and mm.dsp.patch/cc and queues next-bar scene changes. It exits after eight bars leaving transport playing, or releases notes on halt or rewind if still scheduled. Forced cancellation including unscript and quiet requires firmware note cleanup.
- Mount page.html under #lua. It uses Ensemble.script, send, lua, onLine, onStatus and register("lua",...) for editor drafts. Recall Tide sends show 4. Run detached uses current routing. The grid snippet needs the framed score grid reply.

## Verification

From labs/lua-runtime run bash studio/test.sh and /opt/browser-venv/bin/python studio/browser.py.

The host suite also passed against the integrator's MM_STUDIO-enabled runtime.cpp with stub callbacks. Full runs at changing tempo and mid-bar launch produced 80 paired notes, 64 CCs and 16 program changes. Halt and rewind released all notes. Host peak Lua heap was 23,195 bytes. A separate Cortex-M0+ instruction emulation with the existing Tide archives, injected runtime and mock clock measured 18,496 bytes of peak Lua heap, eight scene requests and zero remaining allocation at teardown. These are Lua heap figures, excluding stack and engine costs.

Chromium passed at 350 and 1280 px with simulated Ensemble events, editor validation, draft restore, command routing and disconnect. Hardware audio timing, combined RAM headroom, USB and flash restore remain with the bench integrator.
