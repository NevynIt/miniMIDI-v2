# FW-HAL-CONTROL v1 · R210

[Try the real trace](https://ai.dweomyr.it/minimidi/probe-hub/#r210) · [C interface](include/control.h) · [Golden CSV](golden.csv) · [Results and object hashes](evidence.txt)

**Can a virtual panel and a decoded physical report produce ordered, calibrated controls without deciding what to play?** Yes for the input types below. The provider owns physical normalization and release bookkeeping. Interaction and processing modules choose gestures, notes, routing, smoothing, safety policy and transport actions.

## Import

Take `include/control.h`, `control.c` and **one** copy of FW-T05 v1 `fw.h`. Build with `cc -std=c11 -Iinclude -c control.c`. C++17 callers can link that C object. No player, MIDI stream, allocator, OS or driver dependency. Keep the MIT license. The other files are test inputs, examples and demo tools.

```c
#include "control.h"
static hc_port port;
static hc_batch batch;
int example(void) {
    fw_clock clock = {32, 48000, FW_FRAMES};
    hc_report down = {.session=1, .offset=5, .kind=HC_BUTTON, .id=7, .x=1};
    if (hc_attach(&port, 42, 1, clock.rate)) return 1;
    if (hc_input(&port, &clock, down, 0, &batch)) return 2;
    /* Consume button 7 down at frame 37 before reusing batch. */
    hc_report unplug = {.session=1, .offset=6, .kind=HC_DEVICE};
    if (hc_input(&port, &clock, unplug, 0, &batch)) return 3;
    return batch.count != 2 || !batch.events[0].synthetic ||
           batch.events[1].action != HC_LOST;
}
```

Zero-initialize one port per source, one optional bank per port and one optional decoder per encoder. Serialize calls. Supply valid, separate storage for all arguments except the optional calibration pointer. Attach with nonzero device, increasing nonzero session and positive sample rate. The absolute frame epoch continues across reconnects. Use a new port after retiring an exhausted session space. Device and session are boundary metadata. Do not copy them onto merged internal musical cables.

Every sample uses an aligned 32-frame FW-T05 clock and offset 0–31. Times must be nondecreasing. Ties follow call order then array order. Drain `events[0..count)` immediately, including releases, before submitting the next report. A caller merging ports must supply tie order. No internal queue. Errors return zero events without advancing input state. HC_INVALID covers malformed data, HC_TIME covers invalid or backwards clocks, HC_STALE covers offline or replaced sessions and HC_BUSY prevents live replacement.

## Report contract

| Input | Meaning and emitted value |
|---|---|
| HC_BUTTON / HC_GATE | x = 0 or 1, button ID 0–15 or gate ID 0–3. Down/up edges only, with no debounce on decoded reports. A gate rise and fall at the same frame are distinct. |
| hc_buttons | Optional raw logical press mask. Invert active-low wires first. Boot-held inputs must all clear for 10 ms. Sample regularly. Each bit stabilizes for ceil(rate/100) frames. Simultaneous changes emit low bit first. Use either this bank or decoded button events on a port. |
| HC_ENCODER / HC_REL | Signed detents or relative counts in x. Zero emits nothing. No accumulation, acceleration or implicit axis pairing. hc_quadrature instead accepts sampled AB in x (0–3). 00→01→11→10→00 gives +1, reverse gives −1. A two-bit jump discards partial progress. |
| HC_AXIS | Pass normalized absolute x in 0–65535 or use hc_axis with signed raw x and increasing inclusive limits. Linear scaling rounds down and clips at endpoints. The original code survives in raw. |
| HC_CONTACT | ID 0–3, x and y both 0–65535, touching 1 for down/move and 0 for up. Include coordinates on release. Repeated idle reports emit nothing. The last active position survives synthetic release. |
| HC_CV | x is unsigned 16-bit ADC. Null profile yields HC_ADC with calibration 0. Otherwise pass a stable nonzero profile revision, ADC lo < hi and signed endpoint microvolts. Output HC_UV retains raw count, revision and clipped flag. Interpolate with int64 products and truncate the signed change toward zero. Inverted transfer functions work. Keep the immutable profile by device, channel and revision. |
| HC_DEVICE | Terminal report. Releases active buttons, gates, then contacts by ascending ID and marks these synthetic. HC_LOST follows exactly once. Clear any continuous values on loss. No invented zero voltage or centered axis. Old reports cannot release a replacement's input. |

Each event gives frame, device, session, kind, ID, action, unit, synthetic/clipped flags, value, y, raw and calibration revision. Axis, delta and CV IDs use the full byte. Values are signed 32-bit words. Frame is uint64. This is a source contract, not a wire struct. The demo CSV begins with fixture, step and status. An empty step has zero payload, distinguishable by kind zero. Only the fixture display uses low frame words. Full-width rollover is tested separately.

## Reproduce

1. Run **`bash check.sh pc`** with GCC/G++ and diff. This links a C++ consumer, checks boundaries and runs the imported R204 clock through an RR test entry. PB and callable are inert doubles. No MIDI payload carries control data.
2. Run `bash check.sh` for ASan/UBSan, Node parity and a local build/controls.html. Requires Python 3 and a freestanding Clang with wasm-ld, selectable via WASM_CC. The demo compiles the same control.c. `bash measure.sh` adds Arm GNU object and stack checks. Compare with `diff -u golden.csv build/native.csv`. No test updates the oracle.
3. In the owner checkout only, `python3 embed.py --publish` after the full check embeds the replay on the existing allowlisted Labs index. Verify via `/opt/browser-venv/bin/python tests/browser.py http://$(hostname -I | awk '{print $1}'):8113`. The shipped bin/controls.html is self-contained. No audio or hardware access.

Native and WASM agreed on all 47 rows, 36 events and two stale refusals. Muted Chromium on the container-facing hosted server checked all four sequences at 360 and 1280 px, frame order, disconnect, ADC clipping and reset. The page and bench.js matched the checkout. External authentication was not tested.

**Sources.** Primary plan 603a5a2, architecture 3a51b72, inventory 06 family 3. R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 staged manifest 9c2a94ebf3dd2d88bced17d4c45899e43479e5eceb51120f2bbdaffafd50b461 verified and PC acceptance rerun. Its fw.h and tests/t05 runner and fixture are unmodified. R162 06f5df3cfdfa supplied the stable-mask filter and K1/K2/K3/Up/Down/Left/Right/Center bit order. R186 96af3fd r186/test.py supplied the key sequence, with synthetic stable samples and final release. Other cases use decoded fixture reports, signed HID-style axes, Gray-code transitions and a synthetic ±5 V calibration. No device descriptor parser, transport, electrical validation, real calibration or control outputs are claimed.

**Consumers.** E03, I03, I05, I07, I09, P22, Q06 and G01 can import the adapter directly. Reserve output space before taking input. Q06 still needs actual hardware. Shared checks 2 and 5 gain input and recovery fixtures. No target player behavior changed.
