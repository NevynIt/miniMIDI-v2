# R220 · FW-I03 v1 · Local panel gestures

[Panel gestures on Labs](https://ai.dweomyr.it/minimidi/apc-emulator/gestures/) · [Interface](panel.h) · [Acceptance evidence](evidence.txt)

Can one RR turn translate normalized input into ordered gestures while preserving the original target through navigation and loss? Yes for the button and encoder contract here. No hardware, display, action consumer, scheduler or song is required.

## R282 import

Take **panel.c and panel.h** from labs/apc-emulator/r220. Compile as C11 with R210 control.h and one R204 fw.h on the include path. Use the existing R210 producer in your build. The pinned dep/ copy also allows standalone compilation. No second control.c or fw.h needed. The provider has no callbacks, register dependencies or global state. The staged REVISION identifies the producing commit. MIT, NevynIt, see dep/LICENSE.

```c
#include "panel.h"
static panel_state panel;
static panel_output actions;
panel_result attach(void) {
    return panel_open(&panel,42,1,15,19200); /* 400 ms at 48 kHz */
}
panel_result serve(const hc_batch *batch, uint64_t through,
                   uint8_t page, uint8_t focus) {
    return panel_rr(&panel,batch,through,page,focus,&actions);
}
```

Zero-initialize one state per device. Attach at the start of its R210 session, before any input. Drain a whole R210 batch and consume the resulting actions before reusing storage. Separate callers must serialize each instance. Supply an inclusive 64-bit audio-frame watermark with no older undelivered reports. For one report use its timestamp. For a fully drained block use first+31. Run with an empty batch as time passes so holds can fire without another edge. Unrelated R210 controls are ignored. Inputs, state and output must not overlap. No pointers retained. See demo.c for a FW-T05 RR signature adapter with a fake panel, manual clock and dummy action log. Each invocation uses the last available offset of a 32-frame window. The fixture skips idle intervals.

- Button IDs 0–15, one designated modifier. A down captures page, focus and modifier. The caller maps these local tokens to its own targets. Use stable IDs until release. Navigation does not mutate an outstanding gesture. An encoder uses the current context and preserves a signed detent report in one action. No velocity curve, acceleration, musical interpretation or global focus.
- A release before threshold emits Tap. Deadline emits Hold once, even if serviced late, then physical up emits End. At exact equality Hold precedes End. Deadlines tie in press order. Ordinary input ties follow R210 order. Threshold and times are frames. A new threshold requires a fresh session.
- R210 synthetic releases in a retirement batch cancel outstanding buttons without inventing taps or starting overdue holds. Already delivered holds get Cancel for cleanup. Lost follows releases, then only a higher session reconnects. Deliver retirement intact. Version, modifier and capacity bounds are fixed. Wrong device/session, backwards time, malformed button/encoder actions, duplicate edges and oversized batches return errors with zero actions and unchanged state. Retry a valid batch or retire through R210. Caller retains responsibility for handling rejected or lost reports.

## Reproduce

Run `bash check.sh` from this folder or the staged root. Bash, GCC/G++, Node, Arm GNU and /opt/emsdk/upstream/bin/clang are used. Compare `build/demo < inputs.txt | diff -u golden.csv -`. For the browser, serve web/ on the existing APC port and run `node browser.cjs http://127.0.0.1:8103/gestures/` with Playwright. From the checkout, bash publish.sh refreshes web/gestures. Tested the origin over the container network by byte comparison and muted Chromium. External URL redirects to sign-in. Click Replay example, then change 400 to 399 ms and replay. The first release now produces Hold and End at frame 19152. Trace is WebAssembly running the same R210 and R220 C as native. No audio or device APIs.

Input columns are operation, signed value, elapsed milliseconds. Operations 0–5 are timer, button 0, modifier 15, encoder 0, page change and disconnect. Golden rows give absolute frame, kind (1 Tap, 2 Hold, 3 End, 4 Turn, 5 Cancel, 6 Lost), control ID, delta, modifier, zero-based page, focus. UI pages display one-based. Exact native and WASM comparison includes the 399/400 ms boundary, modifier release before hold, shifted reverse dial, forward dial, captured page and cancellation.

Plan 603a5a2, architecture 3a51b72. Prerequisite R210 at 93ae95b3a0d2fb03ee08f2106e7e8bd6fd964c52 verified via staged SHA256SUMS and bin/replay against its golden.csv. dep/ contains unmodified provider and headers including FW-T05 v1. The raw-mask regression reuses R186 test.py key sequence and R162 ordering via R210 hc_buttons. Seven taps, independent banks, boot-held bounce, simultaneous holds, rollover past 2³², delayed retirement, 24 synthetic releases plus Lost, stale session and atomic refusal tests pass. No second debounce implementation. Shared surface and recovery checks are limited to local context, ordering and pairing. No release target changes.

## Limits

Per turn one batch of at most 25 events, one output batch, no heap, no backlog, no PB, voices or audio ports. Up to 15 non-modifier keys. At most 25 validation and 25 dispatch iterations. Up to 26 deadline scans of 15 keys and at most 25 release searches and compactions of 15 entries each. A timer can fire once per preexisting key or new down. Each other event contributes at most one action. Hence 15 + 25 = 40 outputs, exercised at saturation. An arbitrarily large encoder delta costs one action. State 264 bytes plus caller-owned 968-byte output and separate R210 input storage.

| GCC 12 -Os freestanding | Text | Data / BSS | Own RR stack | RR + expire + emit |
|---|---:|---:|---:|---:|
| x86-64 | 1401 | 0 / 0 | 112 | 176 |
| Cortex-M0+ Thumb soft float | 984 | 0 / 0 | 88 | 192 |
| Cortex-M33 Thumb soft float | 972 | 0 / 0 | 96 | 168 |

Bytes from size and compiler stack reports. See evidence.txt for flags' output and hashes, check.sh for invocations. Stack sums exclude caller and unresolved runtime helpers. M0+ references memcpy, memset and switch helper, M33 memset. No full link, SRAM closure, processor clock, measured maximum, instruction count or WCET established. No strict timing admission. Next integration needs the selected owner’s action mapping, RR scheduling and a linked timing budget.
