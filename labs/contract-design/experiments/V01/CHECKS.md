# V01 executable checks

From labs/contract-design/experiments/V01 in the linked repository with the accepted Git objects available, run

```sh
set -eo pipefail
bash check.sh | diff -u evidence.txt -
python3 page.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python browser.py
```

Use C++17 with warnings as errors, GCC/G++, Emscripten from /opt/emsdk, Node and GNU Arm 12.2.1 with newlib nano. ATOMIC_OBJECT can point to the existing Pico SDK 2.1.1 RP2040 pico_atomic/atomic.c.o with the SHA256 printed in evidence.txt. Default is the lab's existing R67 Pico build object. No SDK firmware build or target execution. Generated build files are disposable. The linked jobs are measurement fragments without startup code.

prepare.py extracts the immutable inputs in handoff.json and checks second-pass approvals and byte equality against each refinement via git show. D06's CHECKS pins D02 and D03R in prepare.py. R207 memory and golden CSV come from 86442b88bbe4343264970956275af80274d29577. R204 fw.h comes from 1ce55d19b1374744b0a157f0f4a245b5cda60c47. V1 reference 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5 src/hwConfig.h, mod_DSP.h and mod_USB_Audio.cpp. Reused index behavior only. See Audio Buffers ADRs 0002/0004/0005.

## 1. Independent extension

test.cpp Edge is a discontinuity probe wired to a prepared lookbehind and future port. D06 runs it at block 0 with differences 10 and −7, reports failure for a missing short-track tap and accepts recovery on block 2. No replacement scheduler. The clock is a synthetic increment, not a budget measurement.

## 2. Remove the examples

check.sh compiles D01 alone without examples or test adapters. Only the reviewed headers and their declared dependencies are extracted. path.cpp contains the independent comparison. No policy added to a header.

## 3. Coverage

All four modes matched all ten R207 rows exactly on native and Node WASM. The executable replays cursor wrap, future marker, history mutation, disjoint edit during borrow, blocked recycle, full-turn clearing, stale ticket rejection, failed input clearing and successful replacement. Native additionally executes one worker thread. WASM uses serialized completion. Transfer refusal models a DMA deadline conflict, not a device measurement.

E02 memory and local execution use D01/D06. HAL and P14 delay taps compose direct windows. D12 lane capacity success and insufficient mask refusal are compile-time checks. D05 physical barriers and V04 ranges, V07 target timing and V08 complete compositions remain separate. Circuit Tracks and Rhythm both require stable pinned sample lifetimes through replacement. This validates only cell retention and failure recovery. Voice ownership, profile-specific retriggers, event order and pack fidelity stay with their respective owners. No special-case planner path.

## 4. Planner uniformity

One D06 plan admits two contexts with 4/1 and 8/3 slots/future, stable backing storage, one read per tap and the same 20-unit synthetic limit each. Reserve 39 fails and 40 succeeds. Require prepared offsets, distinct mutable owners, bounded advance and one retirement deadline per outstanding transfer. No workload switch.

## 5. Unused cost

See README and evidence.txt for raw/direct/leased/lean modes 0…3. meta disassembly gives owner sizes. Linked text includes helpers retained from job only. All target data sections are empty, with up to two bytes of reported alignment padding. No executable external handoff machinery is linked into the direct job. External synchronization is tested separately.

## Publication

Static, silent memory visibility experiment. No musical output to audition. The trace comes from the executable CSV, sizes from linked evidence. browser.py tests all ten positions, target selection, exact downloads, parent navigation and brand destination at 360 and 1280 pixels on loopback. Candidate under web/V01/ pending independent sync. No host status claim.
