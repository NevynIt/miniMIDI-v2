# R122 · Two clocks, one D

Alpha plays straight. Charlie answers one beat later with an F4 that hangs
back another 2,448 frames. Listen for both parts landing together on D4 in
the second bar. Alpha hangs on longer. Two bars at 120 BPM take 192,000
stereo frames at 48 kHz. All frame numbers start at zero on **each sender**.
The two clients have no shared downbeat guarantee.

## Plug into R127 on the host

Copy only [canon.hpp](canon.hpp) alongside the host's `score.hpp` at
`labs/usb-descriptors` revision `2fc9bb29481d`. Include `"canon.hpp"` above
the namespace. In `Trace`, immediately after `log.reserve(...)`, add

```cpp
if (r125::canon(*this)) return;
```

No changes to firmware, transport, checker or command line. The stereo
trials play twice in `full` and ten times in `long`. MIDI-only, cut and
onset use the existing R127 score. Keep the two physical clients separate.
Only compare files after both exit. The local model requires no USB.

```sh
# from labs/sequencer on the Sequencer branch, with the local Git objects
bash r125/canon.sh
```

The script applies those two lines only to a private build copy. It replays
the R127 C++ model with R120 `a651c54991da`, then runs the upstream checker
and compares [attacks](fixtures/canon.csv) and [routes](fixtures/routes.csv).
The model writes `build/r125/canon/0-{A,C}.out` and `.in` for straight,
raw interleaved S16_LE. Its 480-frame audio offset and 3 ms MIDI delay
describe the software model only. Real captures need their own alignment.
Model CRCs assume seeds 46 and 91. For different nonces compare with the
actual local TX as R127 does.

## What should cross

| Sender | Remote destination | MIDI channel 1 | Signed first L, R | First marker |
|---|---|---|---|---|
| A | C | velocity 51, gate 6,000 | +4096, −1024 | 36,720 |
| C | A | velocity 101, gate 3,600 | −3072, +1536 | 38,496 |

Each marker occupies 32 frames every 6,000 frames, 48 codes in eight
seconds or 304 in forty. Each overwrites any underlying tone for those
frames. Six decaying triangle notes per side, with shared D4 attacks at
120,000 and 168,000. The MIDI offs also carry distinct velocities.
Outside the half-open gates in the attacks table repeated every 192,000
frames and the marker windows above, **both samples must be zero**.
The first 24,000 and final 18,000 frames of a run are silent on both
senders. Muting one source leaves that direction entirely zero including
its markers. MIDI still crosses both ways. No local echo.

| Matrix | Remote L | Remote R |
|---|---|---|
| straight | L | R |
| swap | R | L |
| left | L | 0 |
| right | 0 | R |
| mix | trunc((L+R)/2) | trunc((L+R)/2) |

Check every aligned frame, including the silent lane, after finding all
32-frame codes in order. A missing marker, a changing offset, a local
copy or any unexpected sample fails the model.
