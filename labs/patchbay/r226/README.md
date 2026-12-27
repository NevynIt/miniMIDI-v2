# R226 · FW-P03 v1 · Afterimage

[Open Afterimage](https://ai.dweomyr.it/minimidi/patchbay/r226/) or open index.html offline. At block 450, choose Mute lead. Dry L drops to zero while Lead in reads 7797 and Echo L reads 1920. Mute echo removes the return too. Reset, then stack 16 inputs to see saturation in red. Stress playback stays silent. The monitor requires opt-in and follows the shared Labs sound preference.

**Can an ordinary PB job mix separately bound mono channels without owning the graph?** Yes in software. The fixed matrix reduces up to 16 inputs into 4 independently weighted mono outputs, with a ramp per coefficient and a single saturation per output sample. R223 or the Engine owns the bindings. The mixer has no cable, effect, note, scheduler or transport logic.

## Import for R283

Use labs/patchbay/r226 at the staged REVISION. Source baseline 57e0a81dd526, plan 603a5a2, architecture 3a51b72. Build only mix.c as C11, include mix.h from C or C++. Pin these staged providers, also checked by manifest digest in check.sh.

| Root under /mnt/data/Firmware | Pin | Use |
|---|---|---|
| R204 | 1ce55d19b1374744b0a157f0f4a245b5cda60c47 | include/fw.h v1 |
| R207 | 86442b88bbe4343264970956275af80274d29577 | memory.h and Engine-owned memory.c for reservations and leases |
| R208 | e559e604daeb65a6334a60b3876dcd236e1471a4 | numeric208.h only, no fast math |

1. Zero a p03_mix per job. Set inputs 1–16 and outputs 1–4. Allocate local cells in each node's own arena. Acquire R207 leases before dispatch. Set active input and output pointers to the beginning of 32 contiguous signed PCM16 samples. Shared input addresses are fine. Supply exclusive, disjoint outputs. Equal pointers are checked, arbitrary partial overlap is outside contract. Never send these pointers to another processor.
2. Stage target[output][input] gains before the boundary. Signed Q15 extends through exact +32768 unity. Prime current to the initial target for immediate attack or leave zero for a fade. Use p03_pan off the PB path to prepare a pair of mono coefficients. Pan 0/64/127 gives left/center/right with both center gains at the supplied level. No implicit stereo, normalization or wet/dry law. For 75% dry and 25% wet, set 24576 and 8192 on two sources feeding one output.
3. Call p03_pb(&state, &block) once on a 32-frame aligned R204 tick. No events consumed. Freeze the state and buffers during the call. P03_OK means all outputs and active meters are ready. On refusal skip delivery or explicitly clear the sink. Outputs and current gains stay unchanged. Publish writes and release reads according to Engine ownership. test.c demonstrates the lease lifecycle. A stopped reload must reacquire local buffers and explicitly choose the starting gains.
4. pre records input magnitudes before mute. peak and clips record final magnitude and count of saturated samples for each output in this block. Read after dispatch. The muted bit for each input cuts its contribution immediately while its pre-meter and ramp continue. Upstream jobs keep running independently. The monitor switch only gates playback.

Each ramp uses from + trunc((to − from) × (sample + 1) / 32), reaching target on sample 31. p03_ramp requires valid gains and sample 0–31. R208 products round ties toward positive infinity. Positive unity bypasses multiplication. The absolute sum is bounded by 16 × 32768 = 524288, safely inside int32. Opposite polarity can cancel before final saturation. R158 supplied wide accumulation, Studio the balance law, and R97 the separation of monitor and mix. R196’s unresolved Circuit sends stay outside this contract.

## Replay

Run from the staged folder with the pinned siblings. GCC, Arm GNU 12.2.1, Emscripten clang, Node and Playwright Chromium are used.

```sh
bash check.sh
bash cost.sh
node browser.cjs
# Existing container server only
node browser.cjs http://$(hostname -I | cut -d' ' -f1):8109/
```

* check.sh verifies dependencies and compares native ASan/UBSan and freestanding WASM output byte for byte, including all 4 channels and 11 meters per block. golden.txt lists mode, total stereo clipped samples and SHA256 over 6000 little-endian records of 128 channel-major int16 samples and 11 uint32 meters. Modes are default, hard right, lead mute and stack. Only stack clips, 92670 samples. Use bash check.sh refresh to intentionally regenerate the embedded fixture after review.
* test.c checks 12 and 6 kHz square tones at 48 kHz, peaks 7168/8192, ramp endpoints, muted transitions, wet/dry weighting, 128 pan positions, invalid clock, aliases, limits and rejected gain. Full-scale 16 × 4 checks clips 32/32/0/16, including an eight-positive, eight-negative cancellation channel.
* demo.c supplies an original Night Bus variation, bass, external 12000-frame delay and duplicate lead lanes for overload. This fixture owns the delay and generates audio separately from the mixer. Controls render a fresh four-second trace from silence. The browser plays the same main PCM at reduced level. This is a deterministic replay, with no live device input. browser.txt covers muted desktop/mobile, shared preference, stop, navigation and both served and standalone pages. The hosted check uses the container origin with the Labs menu intercepted. Authenticated edge outside scope. tools/web.sh copies the self-contained page to dist/r226. Existing server uses python3 -m http.server 8109 --bind 0.0.0.0 --directory dist from labs/patchbay.

## Bounds and qualification

At most 2048 contributions and 128 output clamps per call, 64 gain pairs validated and committed. No heap, events, queues, recursion or waiting. 652 bytes per Arm state plus 1280 bytes for 20 distinct cells at maximum, excluding Engine descriptors and leases. GNU Arm Thumb -Os freestanding with function sections gives M0+/M33 objects of 714/672 text bytes, zero object data/BSS. Linked PB-only SRAM probes at 0x20000000 retain p03_pb and p03_process, 592/558 text bytes, zero initialized data and 0/2 BSS bytes including alignment. Static stack accounting is 8+88 / 0+88 bytes before caller and interrupts. Control-side pan division stays outside the PB closure. evidence.txt records relocation, symbol and hash evidence. Keep code, state, stack, block descriptors and all reachable channel cells in internal SRAM. Audit the final linked image again.

cost.txt records Linux host batch means with changing gains. The 48 kHz budget is 666.67 µs for all jobs together. No target clock, device timing, emulator cycles or WCET qualification. This small linker probe excludes transport, arbitration, publication and DMA. R283 should align local and remote renders by declared lead before comparing. Shared render and mixer checks 2 and 4 remain for any adopting release target. No firmware or parity change.

MIT · NevynIt. See LICENSE and DSP-NOTICE.md for the R208 lineage.
