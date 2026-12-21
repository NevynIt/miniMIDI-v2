# R15 · Five minutes around the tape

[Compare the queues offline](results/tape.html) · [DSP access contract](ACCESS.md) · [PCM checks](results/takes.csv) · [Timing](results/timing.csv) · [Queue sizes](results/space.csv)

**A 30-second stereo echo fits the planned 8 MiB bank. A five-minute overdub needs streaming.** With a modeled 2 ms write time, eight pages per queue handled a 50 ms pause. A 250 ms pause cost the reverse-head loop 18 writes. Moving to 32 pages kept the entire 601-second reverse-head take identical to its in-memory reference.

R15 ran offline on 20 December 2026. **Only the read times come from hardware**, via Object Store’s [R13 trace](../../object-store/r13/README.md). Write speed, pauses, scheduling and memory profiles are simulations. The host actually wrote and reread bounded scratch files. Its disk speed contributes nothing to the simulated clock. No card, library, audio or bench device participated. All inputs were generated as numbers. The self-contained report uses the shared Labs sound preference. Choose **Enable sound** if needed, then **Play tape** to hear each head’s logged misses applied to the first twelve Switchback notes at four times the original time scale.

## The tape

The miniMIDI [slot model](../docs/adr/0011-keep-wire-slot-numbers.md) and [R02](../README.md) supply the 48 kHz, 16-bit format, the 32-frame calls and the synthetic instrument. Each storage page carries 480 stereo frames, exactly 15 calls. Ten milliseconds per page gives both requested durations an integer number of pages. Position wraps exactly at the requested frame. An index, lap number and CRC fit alongside the audio in the 2,048-byte transfer timed by R13.

| Tape | Stereo frames | Raw PCM bytes | File bytes | Rendered |
|---|---:|---:|---:|---:|
| Short test for RP2040 | 15,360 | 61,440 | 65,536 | 3 turns |
| Short test for RP2350 | 61,440 | 245,760 | 262,144 | 3 turns |
| Echo | 1,440,000 | 5,760,000 | 6,144,000 | 91 s |
| Overdub with reverse or 2× head | 14,400,000 | 57,600,000 | 61,440,000 | 601 s each |

- **Echo.** Starting on blank tape, record one turn, then feed the returned signal back. The stereo marker came back at frames 1,440,000, 2,880,000 and 4,320,000 with values (12,000, −8,000), (5,040, −3,360) and (2,116, −1,411) before the monitor mix. The [R05](../../dsp-vm/r05/README.md) knob interrupted the feedback sweep at offset 308,417, changing 60% to 19.09% inside a DSP slot. See [the probes](results/probes.csv).
- **Overdub.** A forward head reads the previous turn and records live input plus feedback. A second head reads backwards at 1× or advances at 2×. The reference checks both heads before mixing. The two clean five-minute trials each covered 28,848,000 frames, four overlapping read/write page positions, two writer wraps and a deliberate hot overdub. There were no missing or differing samples, unexpected saturations or wrong final pages. The 2× test takes every other sample and may alias.
- **Wrap.** The reverse and 2× monitor signals had peak absolute steps of 71 and 120 PCM units across writer and moving-head wraps. Every step matched the unpaged reference, including its sign. The isolated echo impulse intentionally produces a much larger step. [Seam errors](results/seams.csv) measure the difference from the expected step. An arbitrary musical cut can still click.
- **Integrity.** Flipping one audio bit after sealing a write failed the checksum. Omitting a write left valid bytes from the wrong turn and failed the lap check. Each test rejected the affected page, first differed at frame 1,440,000 and changed 958 monitor frames over the two affected returns. The bad signal propagated into the feedback path even after the next page was healthy.

## One long write, three disturbances

[The queue trace](results/events.csv) spans the first wrap and every later fault or different output window. In the five-minute reverse test, write 29,991 took 252 ms. The virtual worker kept serving that write while the effect continued at the original rate.

| Time from start | Eight pages per queue |
|---|---|
| 300.000 s | The writer first ran out of space. The main head still had one valid page. |
| 300.010 s | The first output sample changed. Over the stall, 18 main reads and 19 reverse reads missed deadlines, and 18 whole writes were dropped. |
| 300.200 s | Both inputs were back in time. Earlier damage remained on the tape. |
| 449.840 s | The reverse head first rejected one of the 18 old pages. |
| 599.990 s | The forward head reached those pages and rejected them again. |

Across 601 seconds the shallow run had 28,236 different monitor frames and 20 pages still different at final readback. With **32 pages**, the writer peaked at 26 queued pages and the main head retained at least eight ready. No slot changed. The virtual startup prefill rose from 18.244 to 71.220 ms. This is startup work, separate from the 300-second effect time.

## How far the numbers travel

The [1,650 timing replays](results/sweep.csv) use the same scheduler as the PCM runs. Each of R13’s ten ordered series supplies 1,024 durations, cycled independently starting at request zero. A trace label such as `wav-2` names the original timing workload. Stream count 0 denotes the random-seek series. No audio from those sources enters the test. A trace is a service-time proxy for each new request, including reverse reads and idle gaps. Neither the order of writes on a real card nor fresh seek penalties can be inferred.

At 2 ms per write, all ten series and all three head modes passed the following single extra pauses on a 30-second tape over 61 seconds. The simulator added each pause to write number 2,995, counting from zero.

| Pages per queue | Largest tested pause with zero misses | First tested pause with loss |
|---:|---:|---:|
| 2 | 0 ms | 20 ms |
| 4 | 20 ms | 50 ms |
| 8 | 50 ms | 100 ms |
| 16 | 100 ms | 250 ms |
| 32 | 250 ms | 500 ms |

The [envelope](results/envelope.csv) also tests **sustained** write cost with eight pages. In the table below the middle column is the largest tested write duration passing all ten 61-second replays. The right column is the first tested duration failing all ten. The values in between depend on the trace. None establishes a safe write speed.

| Access pattern | All ten pass | All ten fail |
|---|---:|---:|
| Forward and writer | 8.50 ms | 8.91 ms |
| Forward, reverse and writer | 7.50 ms | 7.81 ms |
| Forward, 2× and writer | 6.50 ms | 7.00 ms |

With 7.79 ms writes and a reverse head, **7/10** traces finished 61 seconds cleanly. Keeping the same 30-second ring for 601 seconds reduced that to **3/10**. A five-minute ring passed **2/10** over 601 seconds. Without credit for forwarding, all ten exceed the 10 ms mean budget. Initial fill and the occasional avoided read can hide a deficit. A longer ring gives fewer chances to reuse a pending write. The conservative estimate charges every read.

## Reproduce

Run from `labs/audio-buffers` with Python 3.10+ and a C++17 compiler. The extended checks also use Arm GNU, Emscripten, Node and the GCC sanitizers.

```sh
python3 -B r15/check.py
source /opt/emsdk/emsdk_env.sh
python3 -B r15/check.py --extended
```

The runner verifies space before creating a private directory in this checkout’s ignored build tree. It requires 256 MiB available there. Each tape rechecks its length plus 64 MiB free, creates one fresh mode-0600 file, immediately unlinks it, caps the length and checks every page offset. The largest file is 61,440,000 bytes. It checks the unlinked file size after draining and rereads all pages before close. A separate host-only reference holds at most 57,600,000 PCM bytes. The stop file `/tmp/minimidi-watch-20261219/STOP`, interrupt or termination stops the run. There is no storage path argument.

[fixtures.py](fixtures.py) checks the pinned numerical inputs. It reproduces both R13 tables and runs the upstream tests inside the temporary directory. R13 came from `f1aa73505295`, R05 from `b7aeb688baa3`. [check.py](check.py) compares the deterministic results byte for byte. `--record` refreshes only the nine small reports here. No scratch PCM is retained.

[The independent reference](render.hpp) computes stereo addresses per frame on a flat tape, then commits the whole window after both reads. It shares the input generator and control points. The checks cover 15 PCM cases and 139,228,800 stereo frames, including the deliberate failures. ASan and UBSan reproduced all five detailed tables. Four resident WASM runs matched native monitor CRCs. Cortex-M0+ and M33 object checks covered the DSP operation, page validation and layout. Real CPU timing, media contention, writable filesystem behavior, power loss and fitted PSRAM remain unmeasured.
