# USB lab sound

[Open the workbench](https://ai.dweomyr.it/minimidi/usb-descriptors/) and choose **Enable sound**, then play a preview. **Mute sound** cuts the browser output. Changing the sound setting leaves the simulator clock, open drafts and board settings alone. The switch shares `minimidi.sound` across demos and labs on the same origin. Only explicit toggles write `on` or `off`. Missing or invalid values default to off. Returning to a page restores the preference without starting playback. A mute in another tab takes effect immediately. If storage is blocked, the switch works in the current page.

## What you hear

| Example | Source |
|---|---|
| Two players, one pulse | Alternating PCM16 notes through the selected R120 routing matrix in WASM. The two stereo previews are separate from the silent signed-frame test. |
| Profile and Pocket Studio | A pluck per configured MIDI port, repeated for each stereo pair. Pocket Studio uses its four white-key chord. |
| Live bench and Results | Existing USB capture. Solo the six-voice synth, wet or dry signal and individual test tones. |
| Studio and Ensemble | Each instrument tab offers its matching Studio performance. In **Simulate Pico**, the active project feeds the output directly from WASM. |
| Concert | Two minutes of Afterglow at 1× from the R29 local render. The score and edits reproduce the measured digest before MP3 encoding. Scrub or jump to an edit, then press **Hear cue**. The silent trace runs at 4×. |
| USB roles, role check and demo drive | A rising or falling phrase follows the selected role. ROM resolves in two notes. The role check plays four ports. The drive demo maps LED on and off to opposite phrases. |
| R112 · Eight bars, one hub | The pinned R105 player and R104 reply render 768,000 stereo frames offline. All eight PCM checksums match Alpha before MP3 encoding. Jump to Delta cues bar three in the mix. Rebuild with `bash r112/reference.sh` and `python3 r112/preview.py` after the R112 build. |
| R102 · One chord, 55 lights | Eight bars use Alpha’s measured MIDI arrival times, pedal releases and four APC kick strengths. The local browser score is gated by the header. No board audio was used or recorded. |
| Hub | The changing port inventory, active streams and R79 MIDI packet sequence determine the notes. MIDI is slowed for clarity. |
| WeAct | Six RP2040 Studio excerpts matched to the covers. No sound from a physical WeAct is claimed. |
| Latency | D–A–C–D with the measured attack delays, idle on the left and busy on the right. Live timing uses the same reference pitches. The player's notes remain private. |
| Reconnect | Glass Tide from the local R84 stereo reference. All 166,416 frames match the measured digest. Pick a control gap to hear across it. |
| Solo | The plotted WASM samples, including keyboard, sustain and Lua level. The independent serial console offers the matching one-second native test render. |
| APC and Duet | The APC browser sketch reads the WASM route mask, gain, patch, depth and effect values. The Duet page and guide use the saved USB recording. |
| Recording tours | The original audio elements and their own playback controls. |

## Web build and checks

[Sound controls](sound.js) gate browser output after metering. [Workbench previews](music.js) use the visible experiment state. [The page builder](../host/pages.py) adds the same controls to the served drive pages and embeds them in the standalone HTML copies. [The gallery build](../../../docs/showcase/extras.py) includes the concert and its audio with relative links. Existing flashed pages, UF2s and ZIPs are unchanged.

Run these from the lab root with the usual Studio and Solo web assets in place.

```sh
make web-pages
export PLAYWRIGHT_BROWSERS_PATH=/opt/playwright
/opt/browser-venv/bin/python -B tests/web_sound.py
# With the USB lab already serving port 8111
/opt/browser-venv/bin/python -B tests/web_sound.py --live
```

The test uses muted Chromium with a null audio sink. It checks actual samples downstream of the gain switch, media playback, cancellation during decode, draft retention and keyboard or pointer navigation. The live run fetches lab assets through the container address. It builds gallery copies in a temporary directory and intercepts the menu destination locally. The five-set collection test runs when its optional source ZIP is available.

The audio files are already included. To reproduce them, use [render.py](render.py) with FFmpeg, the R29 and R84 host reference players and the R88 native test output. The script verifies the three digests and extracts the six excerpts from the existing public Studio tour. It never opens a physical audio device.
