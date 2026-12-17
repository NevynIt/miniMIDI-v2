# What does Lua cost?

**On the RP2040 build, enabling Lua adds 384 bytes of static RAM and 233,636 bytes of flash to the same instrument and recovery console.** Once all workspaces close the counted heap, job records and interpreter stack return to zero. The first open shell costs much more than the next two because they share one temporary C stack.

The evidence below comes from three distinct experiments on 17 December 2026. **Physical Pico timing, USB reliability and headroom remain open.** No board access was used.

## RP2040 linker comparison

Release, Pico SDK 2.1.1, Arm GNU 12.2.1, board `pico`. See the [build and probe notes](../pico/README.md).

| Bytes | Lua omitted | Lua available | Difference |
|---|---:|---:|---:|
| Flash, raw binary | 126,244 | 359,880 | 233,636 |
| RAM vector table | 192 | 192 | 0 |
| Initialized RAM | 10,104 | 10,472 | 368 |
| Zero-initialized RAM | 50,720 | 50,736 | 16 |
| **Static RAM subtotal** | **61,016** | **61,400** | **384** |

The subtotal sums the three RAM sections, including code copied into RAM. Both images also reserve identical main and core 1 stack regions of 8,192 and 4,096 bytes. The explicit 8,192-byte audio worker stack already lives in BSS. The linker heap marker is a minimum within the heap region. Neither the marker nor dynamically allocated bytes are included in the subtotal.

The baseline keeps the recovery console, ports, budget counters, six empty job pointers, instrument, embedded examples, queues and USB probe. The increment measures the cost of linking Lua into **that** application. The whole Lua-enabled Station is 3,712 bytes on Arm, including a 2,748-byte native Tone. That tone includes the 2,048-byte wavetable, 512 bytes of frequencies, 128 bytes of velocity, 32 pattern bytes and 28 other bytes. The probe additionally has an audio-core copy and a one-entry handoff queue. These remain when the interpreter disappears.

Allocating job records only on demand saved 840 bytes in *both* images compared with six embedded records. Moving `frexp` into flash reduced the incremental RAM difference from 496 to 384 bytes. Fixing Lua's decimal point alone did not remove newlib's 364-byte writable locale object. Its number conversion and printing code still need it.

## Arm instructions in emulation

The [harness](../tests/arm.py) links the Arm runtime and upstream Lua archives into a freestanding test executable. It runs actual Thumb code with 264 KiB mapped SRAM under Unicorn. It exercises allocation and core logic with a different memory layout from the USB firmware. It supplies neither hardware peripherals nor a cycle model.

| Open, untouched shells | Lua allocator | Job records | Shared stack | Total counted bytes |
|---|---:|---:|---:|---:|
| 0 | 0 | 0 | 0 | **0** |
| 1 | 12,098 | 144 | 24,576 | **36,818** |
| 2 | 24,196 | 288 | 24,576 | **49,060** |
| 3 | 36,294 | 432 | 24,576 | **61,302** |
| Closed again | 0 | 0 | 0 | **0** |

Three workspaces executed table-building scripts. With one in an infinite loop another completed a check and the operator interrupted the loop. Orbit peaked at 36,403 Lua bytes, installed eight steps and released all counted allocations. Its second run in a shell touched at least 1,884 stack bytes by watermark. This is a single workload, **not a safe upper bound**. The emulator also checked decimal floats and unsigned 64-bit packing.

A 106,496-byte delay allocation then succeeded, filling the probe's configured budget. Another shell was refused, with all counted Lua resources at zero. Freeing the delay allowed a new shell to open and close. This demonstrates reuse under the test allocator. Actual firmware heap fragmentation and the maximum contiguous allocation still need board testing.

## Native host and browser

Linux x86-64 on AMD Ryzen AI MAX+ 395, GCC 12.2 release, Emscripten 3.1.64, Node 22.24.0 and headless Chromium. [Raw host output](host-output.txt) includes the command timings and sample comparison. Reproduce with `make check sanitize bench`.

### How much memory can the music use?

The host normally admits 288 KiB across Lua, job records, staged Settings objects and the native delay. This is a configurable accounting limit over real allocations. It is not a physical Pico RAM model. For [this capacity test](../tests/benchmark.cpp) we reduced it to 96 KiB and used all remaining bytes for a delay.

| Quiet shells | Lua bytes | Job bytes | Largest admitted delay | Samples |
|---|---:|---:|---:|---:|
| 0 | 0 | 0 | 98,304 B | 49,152 |
| 1 | 15,834 | 216 | 82,254 B | 41,127 |
| 3 | 47,502 | 648 | 50,154 B | 25,077 |
| All closed | 0 | 0 | 98,304 B | 49,152 |

The full delay actually produced its expected echo at sample 49,152 while another Lua request was refused. A separate test checks that a held note survives the refusal. With three private states after `x=123`, Lua used 51,777 bytes. Three `_ENV` workspaces sharing one interpreter used 20,471 bytes but deleting a module function affected a peer. [Why choose private interpreters](adr/0006-disposable-states.md).

The counter measures requested bytes, not allocator headers, rounding, free-list fragmentation, stack on the host, or memory the host allocator retains. Provider storage, record payloads, strings, port buffers, VM patches, browser UI and trace data are separate. A 0 B heap reading refers to Lua alone. Enabled and omitted builds both spend time servicing native ports and music. The Pico control loop bypasses the scheduler entirely when no workspace is active.

### Latency on this computer

Elapsed microseconds. The [benchmark](../tests/benchmark.cpp) ran 1,500 shell cycles and 120 repetitions of each script. Opening includes the native command and queuing the ready response. No serial transmission time is included.

| Operation | Median | 99th percentile | Maximum |
|---|---:|---:|---:|
| Open an interactive shell | 13.01 | 17.93 | 88.02 |
| Parse a loop that fills 600 slots | 1.30 | 2.02 | 24.68 |
| Run that loop | 5.51 | 8.04 | 25.44 |
| Close shell | 1.91 | 2.37 | 13.17 |
| Orbit from creation through teardown | 142.92 | 155.06 | 181.65 |
| Boot with staged Orbit | 153.25 | 166.34 | 231.60 |
| Native status snapshot | 0.22 | 0.39 | 1.36 |
| Run probe.lua and release it | 23.65 | 29.28 | 38.26 |

Orbit's requested Lua peak was 41,938 bytes on this host. Boot additionally used 3,016 bytes for the job and candidate settings. The disposable diagnostic peaked at 19,885 Lua bytes. A background Sweep retained 18,667 Lua bytes after 1,000 updates with a peak of 19,099. Its 25 ms simulated updates took a median 0.22 µs. A sleeping poll measured 0.02 µs, near the clock measurement cost. Browser trace storage is host-only and samples about every 30 ms while recording or replaying. Short jobs may fall between samples. The allocator peak still counts them.

For the same three 30,000-iteration jobs, repeated 80 times, 128, 512, 2,048 and 50,000 instructions per turn yielded p99 turn times of 0.54, 1.85, 7.21 and 127.67 µs respectively. Median time to finish all three jobs fell from 990 to 663 µs across the range. The 512-instruction host default balances those observations. The probe's 128-instruction default is provisional. Host scheduling can dominate maxima and C library calls can exceed a slice.

### Service while playing

The [wall-clock simulation](../tests/cadence.cpp) schedules 1,000 service ticks, 750 blocks of 64 samples at 48 kHz, six simultaneous notes and 150 releases per one-second trial. Every 40 ms the busy trials send a print flood to an unread console and, with three ports, a table allocation workload and a peer query. The work column measures elapsed time inside timed dispatch and rendering, including instrumentation and preemption, as a fraction of one second. It is **not a processor utilization reading**. All time columns are microseconds.

| Lua | Work | Max control turn | Max service gap | Max MIDI lateness | Late blocks |
|---|---:|---:|---:|---:|---:|
| Omitted | 0.104% | 0.37 | 1,062 | 55 | 0 |
| Dormant | 0.132% | 0.38 | 1,076 | 54 | 0 |
| One quiet shell | 0.149% | 1.00 | 1,065 | 53 | 0 |
| Three quiet shells | 0.145% | 0.62 | 1,053 | 53 | 0 |
| One busy shell | 0.209% | 105.15 | 1,074 | 107 | 0 |
| Three busy shells | 0.356% | 67.36 | 1,053 | 135 | 0 |

All six runs delivered 150 releases with equal output energy. The worst peer reply was 68.27 µs. A separate unpaced 3,000-block test per condition delivered all 600 releases per run and deliberately dropped 2,553 excess print bytes in the busy cases. Neither experiment measures a USB controller. A single short trial cannot establish a worst case or resolve the small difference between dormant and omitted.

### Independent checks

- The native suite passed 19,351 checks in release and ASan/UBSan builds. It includes 460 allocation-failure thresholds, 1,000 repeated shell cycles, 1,500 malformed-format trials, provider substitution, boot fallback, MIDI control of an audible echo after teardown and recovery from a full delay.
- Two raw PTYs and a pipe exchanged data concurrently. One reader was stalled. A separate test used `uploadhex` to restore the complete image into a build without Lua.
- Python generated 150 independent golden records for both engines. Seven scripts exchanged exactly equal images between C++ and WASM. Across 48,000 Orbit plus Low-pass samples the maximum PCM16 difference was one unit.
- The same Orbit image produced 144,000 identical PCM16 samples in enabled and omitted builds. The [Atlas example](../examples/atlas.lua) booted with Lua and played back from its image without Lua produced identical 10-second WAV files, including all 480,000 samples.
- The offline browser test exercised four viewport sizes, nonzero samples sent to Web Audio, three shells, interruption, a background script, a binary UART, byte editing, file transfer, corrupt images, recording and edited replay. This checks generated buffers. A physical audio capture is still needed to evaluate transport discontinuities.
