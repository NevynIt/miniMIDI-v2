# R228 · FW-P05 transport v1

[Skip seven bars](https://ai.dweomyr.it/minimidi/sequencer/transport/index.html) in Sequencer → Demos. Drag from offset 15 to 16. The audio frame moves from 96047 to 96048 while bar 2 jumps to bar 9. Try Lose clock, Relock and Settle. Stop parks the score while +½ second keeps advancing audio. Silent C → WASM trace. Each preset starts a fresh replay. Use index.html offline.

**Question.** Can one R206 tick drive a sample-accurate musical timeline through remote controls, clock interruptions and score jumps? Yes within the v1 envelope below. Shared checks cover applied playhead position, deterministic render windows and ordered System input. No synth, UI policy, note scheduling, physical sync or firmware admission is implied.

## Import for R242, R243 and R244

Use branch labs/sequencer and REVISION, path labs/sequencer/r228. Compile transport.c as C11. Include transport.h from C or C++. Supply R206 f5dd8a61ae2b2f1b7732eac1d176ec4bc006487d and its pinned R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 include directory. The caller owns R206. Never advance it again inside a consumer. The provider has no dependence on the test runner or full Sequencer.

    p05_state song;
    p05_view view;
    p05_event start = {0, 0, P05_START};
    /* first is an accepted frame_tick, not an already advanced cursor */
    if (p05_init(&song, &first) != P05_OK) return;
    if (p05_block(&song, &first, &start, 1, &view) != P05_OK) return;
    p05_score score = p05_position(&view, 0);

* Initialize once per agreed epoch. Default stopped at 120 BPM in 4/4. Supply separate, valid storage. A call consumes one contiguous aligned 32-frame tick at 44100 or 48000 Hz, including silence. A different rate, epoch, gap or replay is rejected. Reinitialize deliberately after discontinuity.
* Maximum 8 events per block from one selected System stream. Preserve nondecreasing offsets 0–31 and input order on ties. The final state at an offset governs delivery. Apply before serving that frame. Offset 32 belongs to the next block. Over-cap, invalid, wrong clock or exhausted phase returns a typed error without changing state or output. Correct and retry the same tick. Never publish a stale view.
* Start resets to zero and runs, Stop parks, Continue resumes, Rewind is local stop at zero. Seek takes 0–1,000,000 quarters in ticks. SPP takes 0–16383 sixteenths (MIDI low byte + 128 × high byte). Neither starts playback. Manual tempo 20000–300000 milli-BPM releases external sync. Meter is numerator × 256 plus denominator, 1–32 beats and power-of-two denominator 1–32. Changing it reinterprets the current tick from zero. Other commands take value zero.
* Read the immutable accepted view at offsets 0–31. Exact position is phase / Hz in ticks. One quarter is 2,880,000 ticks. Each running frame adds 48 × milli-BPM to phase. No fractional drift. p05_position floors to whole ticks with zero-based bar, beat and ticks within beat. The guard reserves a full fastest block before uint64 exhaustion. Rebase explicitly at P05_END.
* p05_due tests one candidate tick against the open previous and closed current phase. A jump tests only the landing tick. No chase, inferred release, Panic or replay of intervening events. At Stop the unserved edge stays parked until Continue. Keep absolute deadlines, voices and committed echoes in the owning generators. P05 never writes to the audio clock.
* Pulse is one MIDI F8 at 24 PPQN. The follower adapts the existing Sequencer::pulse and cycle logic. Reject gaps below 380/350 frames at 48/44.1 kHz. Reset interval acquisition over 125 ms. Average six intervals and slew by at most 500 milli-BPM every 240/221 frames. At 150 ms without pulses freewheel at the last applied speed. At that exact deadline loss precedes input. Six fresh intervals reacquire without phase reset or auto-start. Input timestamps, endpoint selection, packet jitter and network drift are outside this fixture.

## Acceptance

Run **bash check.sh** from the round directory. FIRMWARE defaults to /mnt/data/Firmware. Both full producer manifests are verified. Requires GCC/G++, Arm GNU, Node and wasm32 Clang (WASM_CC override). Compare golden.csv with build/native.csv and see evidence.txt. No wall sleeps or external samples.

* Test all 1,920,000 offsets across two 123.456 BPM runs through low-word wrap. The independent first-quarter reference is start + ceil(60000 × Hz / milli-BPM). Exercise ties, meter, overflow refusal, wrong epoch, backward and repeated jumps. R03 landing semantics and R192 pattern boundary at 96000 frames are replayed in WASM.
* R47 NIGHT 8 projection from r47/fixtures/replay.json uses 960-frame pulses until 359040 exclusive, then 36 pulses from 373440 spaced 1200 frames apart. Loss at 365280, return lock at 380640, tick 51327000 at 416640. Compare seven WASM checkpoints and every frame against the original C++ transport using R160 snapshots from R206/deps. No full player in the provider. The sync parity comparison covers 48 kHz. 44.1 kHz clock thresholds are scaled software choices.
* Refresh from labs/sequencer with python3 r228/publish.py then python3 tools/web.py using the existing desk engine. Serve dist on 0.0.0.0:8110. Run the muted check from r228 with the command below. Verified at the container address behind the existing Access gate.

    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

## Bounds and limits

Source baseline f5dd8a6, architecture 3a51b72, plan 603a5a2. MIT. All host, browser and RP profiles share this proposed source interface. No firmware changed.

One PB per tick, 32 iterations plus at most eight validations and eight applications, no callbacks, voices, audio channels, queued obligations or heap. Caller owns state 104 B, output 792 B, up to 128 B of events and R206 tick 24 B. Query calls are constant work per candidate, outside PB. At 48 kHz the block period is 2/3 ms. CPU frequency unspecified.

Arm GNU -Os soft-float Thumb M0+/M33 objects use 1616/1388 bytes text, zero data/BSS. Linked footprint including runtime helpers is 3184/2196 bytes. Own PB stack 96/64 bytes. See evidence.txt for flags via check.sh, hashes, stack reports and runtime symbols. Place linked helpers including division, multiply, switch and copy routines in SRAM with code, caller, state, view and stack. Footprint links at 0x20000000 are not boot images. Inclusive runtime stack, IRQ/bus/DMA interference, actual cycles, observed maximum, emulation and WCET are unmeasured. Strict timing remains unqualified.
