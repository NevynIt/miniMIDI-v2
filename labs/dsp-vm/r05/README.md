# R05 · One sweep, three controls

**Move right. Glass gets brighter and Echo fades faster.** One CC1 knob can cut across the score. The next score point takes over again.

[Bindings](bindings.json) · [Ordered writes](results/trace.csv) · [Frame comparison](results/zoom.csv) · [Block sizes](results/windows.csv) · [Fixed16 checks](results/digital.txt)

```text
R04 Pan points ─┐                 ┌─ Glass R16   4% ──→ 44%
                ├─ Sweep ─────────┼─ Echo  R12  72% ──→ 12%
local CC1 ──────┘                 └─ bus pan     L  ──→ R
R04 Colour or CC74 ───────────────── Glass R16 only
```

**Recommendation** · Carry sparse moves as ordered, timestamped writes. Hold the last setting locally. Allow the receiver to glide on selected lanes. Use a frame window for a continuously changing signal when the producer runs a whole block ahead. Pulse and Glass can share one cell because they run in sample order.

## Try it locally

Run from `labs/dsp-vm` on branch `labs/dsp-vm`. Everything stays offline. The checks process numbers in memory with no media devices, playback or firmware changes.

```sh
bash r05/check.sh
# Also cross-compile the receiver and run both sanitizers
CHECK_ARM=1 SANITIZE=1 bash r05/check.sh
# Optional silent visual trace with the installed visual-explainer kit
python3 r05/view.py
node /home/agent/.agents/skills/visual-explainer/kit/render.mjs build-r05/Sweep.src.html
```

Open `build-r05/Sweep.html`. Compare **Score** with **Add knob** at 308,417, then choose **Lost updates**. In the close-up, change 48 to 64 and press **Go to write**. The page reads measured traces and runs without a server.

The check uses C++20, Python 3, Emscripten and Node. `NATIVE_ONLY=1` skips WASM. `SEQUENCER` can point at any local Git checkout containing R04 commit `b7df872a2384c44e292b98073bbddb7a1c6ced1c`. The default is `/workspace/labs/sequencer`. The script extracts the pinned player, headers and score into the ignored `build-r05/` and checks the four fixture digests. Nothing writes to the sequencer checkout. [prepare.py](prepare.py) converts the named bindings to compile-time numbers.

## The handoff

The local revision **sweep-1** consumes **glasshouse-1**. Use the same input conventions in a binding or a replay.

- Read [trace.csv](results/trace.csv) by `run,board,frame,order`. Times are absolute zero-based **48,000 Hz frames**. For `[start,end)` use `frame - start`. Columns `offset48` and `offset64` assume aligned windows. The incoming slot and order select a single logical write. Order can have gaps where other score actions ran.
- `sourceFrame` is the send time, `arrivalFrame` is availability and `frame` is the time to apply it. `input,raw` give the origin and value. The last three columns hold the target after **each** write, including intermediate ties. Divide by 10,000 for the physical ratio or signed balance. At a sample read the last write to each lane wins.
- Parameter 1 (Pan) becomes **Sweep**. CC1 maps 0…127 to the same signed −10,000…+10,000 domain. Each lane scales independently over its own endpoints. Use linear interpolation and round to nearest, ties away from zero. The initial local state is Sweep 0. For the stereo test, left and right gains are `(1−pan)/2` and `(1+pan)/2`.
- Parameter 2 (Colour) uses the signed domain. Track 0 CC74 uses 0…127. Both address just the 0…0.48 Glass range. This binding deliberately selects one destination even though Echo also declares CC74. Each Glass voice reads its own local parameter. Fanning out to six voices creates no new input.
- [control.hpp](control.hpp) accepts `Write{frame,order,raw,input}` in a local `Inbox`. Pass `push` the earliest frame still open. Check its result. Call `render` with `Hold` or `Linear` and a reader for each offset. The return value counts stale queued writes skipped by the renderer. The structure is a local C++ type. A wire format, shared allocator and installation API remain open.

| Source frame | Delivery | Glass | Feedback | Pan |
|---:|---|---:|---:|---:|
| 288,000 | Sweep −8000, order 21 | 8% | 66% | 80% L |
| 288,000 | CC74 96, order 23 | 36.28% | 66% | 80% L |
| 288,124 | Colour 3500 | 32.40% | 66% | 80% L |
| 302,400 | Sweep −6000 | 12% | 60% | 60% L |
| 308,417 | Optional knob 112 | 39.28% | 19.09% | 76.38% R |
| 316,800 | Sweep −4000 | 16% | 54% | 40% L |
| 403,200 | Sweep +8000 | 40% | 18% | 80% R |

## What changes with timing

The [player test](test.cpp) loads the actual `switch.sqc` and checks all 49 straight callbacks against the R04 CSV, both in one call and split at 24, 47, 48, 49 or 64 frames. The jump matches all 15 rows including the seek marker. [verify.py](verify.py) independently checks the mapping and the interrupted ramp.

| Consumer | State for three lanes | Result on the straight score |
|---|---:|---|
| One cell per lane, reader after whole producer block | 6 B | At 48 frames, Colour appears at 288,096. At 64 it appears at 288,064. That is 28 or 60 frames early. |
| Same cells, alternating producer and reader each frame | 6 B | Correct at 288,124, including ties. |
| Dense signed 16-bit window | 288 B at 48, 384 B at 64 | Correct at every frame. Multiple consumers can reuse the window. |
| Timed steps | 136 B inbox + 6 B current | Exact match to the dense window. At most two of eight pending entries used during normal playback. |
| Timed linear changes | 136 B inbox + 18 B ramps | First increment on the due frame. Reaches target after 240 samples. Same results across block splits. |

The five-millisecond glide is a **receiver experiment**. The nine points are independently due, 14,400 frames apart. No future point is needed. A new Colour move starts from the last rendered value and leaves both other ramps running. At 288,123 Colour is 2386. At 288,124 the new target is 3240 and the glide reads 2390. It reaches 3240 at 288,363. See [probes](results/probe.csv) and [the 400-frame close-up](results/zoom.csv). In probes, C, F and P mean colour, feedback and pan.

[Window checks](results/windows.csv) cover 1, 24, 32, 47, 48, 49, 64 and repeating 47/48/49 frames (width 0). Each timed step and glide sample is compared with its per-frame reference. `cellWrongFrames` counts frames where any lane differs after a whole-block producer. `firstWrong` is −1 if none. `maxOffset` is the latest write offset encountered. `glideDifferentFrames` counts intentional differences from the step.

## Takeover, jumps and a second board

- **takeover** adds one knob action at order 28 and shifts later orders by one. There is no latch or automatic restoration. In **peerLast** and **knobLast** the same three writes at frame 24 end with different Colour values, 1209 or 3928, solely because execution order changes.
- **jump** goes from bar 2 to 9 at frame 96,000. Only the two initial writes run. Pan stays centred and R04 still has Felt, Room and the held D3. The committed bell release and echo attack still occur at 102,000. **visits** lands between points, then exactly on a point, backwards and on the same point again. It delivers −2000, −6000, −6000 once each. Absolute time keeps advancing.
- **B** owns independent local state. The explicit send targets B with a due time 96 frames later (2 ms). This is a simulation inspired by the [R02 +2 dry path](../../audio-buffers/docs/results/README.md), with invented arrival times of +13 frames for CC74 and +31 for other messages. No physical control latency was measured. B accepts arrivals up to each block start. Sorting by due frame and order restores the Pan/CC tie even when CC arrives first. All normal B frames equal A shifted by 96. Colour arrives at 288,155 and applies at 288,220.
- **loss** delivers that edit one frame late and drops the knob transmission. At 48 frames the late edit reaches the next intake at 288,240 and is discarded. B keeps its actual local state until the next due write. Both paths agree again at 316,896. Tests also cover a full queue, duplicates, invalid values, an omitted render interval and timestamps above 2³².

## Digital evidence and limits

[Fixed16 checks](rack.cpp) use [Pulse and Glass](../examples/ensemble.rack) and [Echo](../examples/echo.dsp) in the existing DSP-VM. Native GCC 12.2 and Emscripten 3.1.64 under Node produced byte-identical logs. ASan and UBSan passed. No sound was played.

- The [seven-event rehearsal](../../orchestration/BUFFERS.md#one-block-three-writers) produced two attacks, two releases and three CC74 writes. At the actual multiply, Glass first read each value at frame 8, 20 and 40. The off at 24 precedes the new attack. The final CC is 48. There were 18,991 nonzero samples after the last off. The 24,000-frame checksum matched for 24, 48 and 64.
- Swapping only the two part declarations made the [Glass lookup](results/lfo.csv) see the previous Pulse sample, starting at zero. Of 1,536 reads, 131 changed due to the order. The rest were equal after Fixed16 quantisation.
- The isolated **Glass → Echo → balance** test uses track 0 notes from frame 288,000 through 441,599 in the takeover run. Left dominates early and right late. Stereo checksums match at 47, 48 and 64 within each policy. The step and glide renders differ. Slot switching, the other score tracks and board transport are simulated or outside this slice.
- [digital.txt](results/digital.txt) records object sizes, late timing, rehearsal width/counts/read frames/tail/hash, Pulse reads/differences, then policy/width/left and right hashes/early and late sums of absolute left minus absolute right in Q15 counts. The [ARM object](footprint.cpp) for queue insertion and linear rendering compiled to 832 B of text on Cortex-M0+ and 808 B on Cortex-M33 with GCC 12.2.1 at `-Os`. These sizes exclude linking, transport, driver, runtime, harness and VM. The full dense reference is host-only.

**Open choice** · Offer the glide per receiver where an abrupt change is distracting. Real scheduling margin, physical link delay and listening preference remain unmeasured on both RP2040 and RP2350. No PSRAM is needed for these control structures.
