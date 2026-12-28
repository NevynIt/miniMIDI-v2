# V08 replay

Run from the stage directory with Git history available. Requires Python 3, GCC C++17, em++ under /opt/emsdk/upstream/emscripten, Node and Playwright Chromium.

    bash check.sh > build-result.txt
    diff evidence.txt build-result.txt
    node browser.cjs

[Recorded output](evidence.txt) · [Pins](handoff.json). The shell compiles with -Wall -Wextra -Werror and checks each contract header alone. Node compares all 384524 bytes per run including ordered event words, per-frame float mix, cut flags, active lanes, automation and counts. All twelve executions agree within each fixture after compensation. Each path retires 9758 PB calls and 3754 service turns with zero missed admitted calls. These counts are logical. D06 uses a zero elapsed clock. No deadline or stack qualification.

## Circuit reference

Use USB Descriptors R200 at 548fea90b640be10541122ae0ebaa1854c3aaf4f, r200/runtime.cjs and retrigger.cjs with r198/site/index.html. The first run uses unchanged sources. The second adds a cut-position log to the extracted copy. verify.cjs compares each of 24000 float samples per case after the same 0.55 tanh and 0.76 output scaling at 48 kHz and 120 BPM. Both profiles use the same normalized lane schedule.

- Full cuts at 3000, 7000, 12000, 15000, 19000. Missing flips cut to silence at 7000 and 19000, so there is no voice to cut at 12000. Old note releases at 3100 and 7100 and their repeats leave replacements intact. Lane B stays active.
- Tracks retains three simultaneous chord contexts. R200 checks its own chord mix separately. Square-wave audition timbre is deliberately synthetic. Exact R200 PCM comparison covers the four sample-only cases.
- Two synthetic scenes each chain two fragments. Draw 13 passes a 50 threshold at frame 31. At 32 the choke release precedes the replacement attack and gain becomes 96/127. Draw 91 skips frame 33. Frame 96 releases. The page slows this case for inspection.
- R200 reads synthetic USER and RUSE containers. A retained-byte writer changes only BPM at byte 52. Untouched output is identical including the sentinel at 35. A two-lane projection lists six omitted lanes. Cancellation discards the preview. No archive conversion, vendor sounds, general project serialization, lock mapping, device probability law or device fidelity is inferred.

## Publication

index.html embeds the actual WASM build. browser.cjs serves the candidate on temporary loopback HTTP, checks the Labs return, downloads, 375 px layout, six selections, nonzero buffers, progress, mute and stop with playback disconnected. This is local verification only.
