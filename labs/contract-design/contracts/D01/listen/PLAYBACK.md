# Hear the two readers

Open index.html in Chromium and press Play. The HTML works by itself offline. Keep the adjacent files for relative downloads. Each sixteenth lasts 120 ms at 125 BPM. Try a three-step echo, switch the history edit on, then shorten the delay to one step. The gold reader keeps the same melody. The mint reader hears the new octave 120–480 ms later. Mute leaves time running. Stop resets the positions and the next Play starts the bar again.

## Audio path

listen.cpp uses the approved Track and Pcm in contract.hpp. The separate eight-slot walkthrough and examples.cpp remain unchanged. The listening client uses 1024 mono slots (65536 bytes), two future blocks and 1021 history blocks so a musical delay fits. At 48 kHz one step spans 180 blocks of 32 frames. The synth writes a pluck two blocks ahead. The first reader takes current PCM. On the following turn the optional edit replaces that block at −1 with an octave-up pluck. The other reader resolves −180, −360, −540 or −720. No device borrows are needed.

C++ primes a bar before returning two 92160-frame float planes. JavaScript mixes direct plus 0.62 times echo and uses a Web Audio master gain of 0.32. The looping mono AudioBuffer runs at 48 kHz with browser resampling as needed. Changing either setting renders a new bar and crossfades at the current phase over 8 ms. Both position indicators follow AudioContext.currentTime. The edit substitutes a newly rendered bar at the same phase, so the change can be heard immediately. This is a listening demonstration, not a real-time throughput test.

## Rebuild

Place listen.cpp beside contract.hpp. With Emscripten 3.1.64 active, run the following in the listening directory. The Python step replaces the embedded module in the supplied page. No external runtime, network fetch, audio file or server is needed to play.

```sh
em++ -std=c++17 -Wall -Wextra -Werror -O3 listen.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o listen.wasm
python3 - <<'PY'
import base64, pathlib, re
page = pathlib.Path('index.html')
data = base64.b64encode(pathlib.Path('listen.wasm').read_bytes()).decode()
text, count = re.subn("const bytes='[^']+';", "const bytes='"+data+"';", page.read_text())
assert count == 1
page.write_text(text)
PY
```

The embedded module has no imports. SHA-256 is 8248808570106cf5bed6ed3398331637d39f2b73bc7ea23bb476333e4f640cc7.

## Evidence

The publication derives from 1849d20afadfa6b5a44754b4488567036c44d024. The original README.md, CHECKS.md, DECISIONS.md, examples.cpp and contract.hpp are byte-identical. CHECKS.md records the original publication. The C++17 example was compiled, linked and run again with the documented commands. Its five output lines matched README.md.

A Node check instantiated the module extracted from index.html, called _initialize once and render(delay, edit) for all eight settings. Delays 0 and 5 returned null. Every unedited echo matched the wrapped direct plane sample for sample. The direct plane stayed identical across settings. The edited echo differed by 0.06416 RMS at each delay.

Chromium 134.0.6998.35 ran the standalone file with networking disabled. At 320, 390 and 1280 CSS pixels, no audio context existed before Play. An AnalyserNode connected in parallel at the master output captured 16384 samples per check. Peak absolute amplitude was about 0.0815 during default playback and 0.1306 after choosing one step and enabling the octave edit. The readers advanced and reported the selected separation. Mute and Stop each measured zero after the fade and analysis window elapsed. Unmute and restart restored signal. Stop cleared both positions. All expanded sections fit the viewport with local code scrolling.

The default headless device clock stalled. Chromium's --disable-audio-output provided a running synthetic clock for digital checks. No physical output, acoustic latency or hardware timing was tested.

[Published edition](https://ai.dweomyr.it/minimidi/apc-emulator/contracts/D01/) uses the existing authenticated route. The same Chromium checks passed against the origin on port 8103 at /contracts/D01/. All eight public files matched disk. Browser downloads of listen.cpp, contract.hpp and examples.cpp matched their sources at all three widths. The top-left Labs anchor retains /minimidi.
