# R206 · FW-E02-CLOCK v1

[Hosted frame counter](https://ai.dweomyr.it/minimidi/sequencer/clock/index.html) under Sequencer → Demos. Click Next tick twice at the 32-bit crossing. Switch to 64-bit limit, step twice and restart. Silent, actual C implementation via WebAssembly with inputs from golden.csv.

Can consumers agree on consecutive windows irrespective of musical position? Yes for the tested deterministic source with a common epoch, rate, first frame and identical tick count. Physical synchronization and transport mapping are separate.

## Import

Use REVISION on labs/sequencer, path labs/sequencer/r206. Compile clock.c once as C11. Include clock.h in C or C++. Supply only the include path of R204 Probe Hub 1ce55d19b1374744b0a157f0f4a245b5cda60c47 (fw.h v1). The runner, player and WASM adapter are test-only. Source baseline 9532942, architecture 3a51b72, plan based on 603a5a2. MIT.

    #include "clock.h"
    int example(void) {
        frame_source s;
        frame_tick t;
        if (!frame_start(&s, 7, 3200, 48000)) return 0;
        if (!frame_next(&s, &t)) return 0;
        return t.epoch == 7 && t.block.first == 3200 && t.block.frames == 32;
    }

* Supply a shared opaque uint64 epoch, aligned absolute start and positive uint32 Hz. Zero epoch is valid. Start once per timeline. A successful restart replaces all state. Use a fresh epoch for discontinuities.
* One owner calls frame_next **once per block**, including silence, and shares that snapshot with all consumers. Pass t.block as FW-T05 fw_clock. Preserve t.epoch separately. Serialize fields explicitly and synchronize publication externally, especially for 64-bit values on 32-bit cores.
* Frame f belongs to block f >> 5 at offset f & 31. Frame 3211 belongs to block 100 at offset 11. Keep wire numbering across ring wraps and late reads, per Audio Buffers ADR 0006/0011. First is inclusive. A representable exclusive end is mandatory. Start 2^64−32 is therefore refused. Failure returns 0 without mutation, including repeated exhaustion. Use distinct objects, start before ticking, and never mutate internal fields.
* R214 scheduler, R219 endpoint, R223 routes, R228 transport, R232 tape, R237 link and R242 timed MIDI can inject the same snapshot. Tempo, seeks and pauses leave this source alone. All host, browser and RP profiles share these frame semantics. No target firmware changed.

## Reproduce

From this directory run **bash check.sh**. Default R204=/mnt/data/Firmware/R204, override with the identical full staged folder. GCC/G++, Node, Arm GNU and wasm32 Clang (override WASM_CC) required. The checkout uses Emscripten if the R192 fixture is absent. Staged deps contains the pinned Sequencer regression subset. No wall-clock waits.

1. Verify producer manifest and files. Compare R204 cases 0–4 against its runner with dummy PB, callable and RR. Diff build/native.csv against golden.csv. Compare WASM fields including held output on failure. Rates 44100 and 48000.
2. Assert every start in 134,217,730 consecutive ticks from zero, a separate stream crossing 2^32 blocks, invalid alignment, zero rate, alias rejection, exhaustion and rebase. Run two actual Sequencers for 6000 blocks with R160 snapshots (3f6a8b28eff0). Compare R192 synthetic Tracks and Rhythm partitions (39bc8fc) at 257 and 32 frames across rollover. Shared replay checks cover frame continuity and render partitioning.
3. Refresh from labs/sequencer after check.sh with the existing desk engine. Serve dist on 0.0.0.0:8110 and verify through the container address. External sign-in stays in place. Staged index.html opens offline.

    python3 r206/publish.py && python3 tools/web.py
    cd r206
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

## Resource boundary

One fixed synchronous update, one 24-byte source, one caller-owned 24-byte snapshot. No variable iteration, event storage, queue, voices, I/O, allocation or nested calls. At 48 kHz one block spans 2/3 ms. CPU frequency unspecified. See evidence.txt for .text hashes and check.sh for flags. GCC -O2 Thumb soft-float Cortex-M0+ and M33 both emit 148 bytes of code, zero static data/BSS and no unresolved symbols. Inclusive stack start/next 12/20 and 12/16 bytes respectively, excluding caller. Place code, caller, both objects and stack in SRAM and verify final linked placement. No final image, IRQ, bus, DMA or peer interference bound, execution maximum, emulator counts or WCET measured. Strict timing remains unqualified.
