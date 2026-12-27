# R257 · P85 on firmware windows

[Explore the live trace](https://ai.dweomyr.it/minimidi/apc-emulator/p85-wrap/i02.html). Choose 25 keys and zero pedals. Jump to Disconnect and step forward. Cable 0 releases while cable 1 keeps C4. Applied state follows when the queue drains. The browser runs the C++ fixture silently. The P85 player link returns to the existing musical workbench.

Can Jill’s chart keep the middle playable and release only its own keys under action pressure? The golden replay checks all 256 combinations of 25–88 keys and zero to three pedals. It uses synthetic USB packets, real R209 d1f718a and R240 f6f7230 with a fake accepting reducer and event probe. The unmodified chart is R156 9f0381f. See pins for exact manifests including R204/207/215.

## Reproduce

Run `bash check.sh` here with the sibling providers under /mnt/data/Firmware or set FIRMWARE. GCC 12 with ASan/UBSan, Emscripten 3.1.64, Node 22, Arm GNU 12 and Python 3 generate out/native.csv, out/wasm.csv and out/i02.html. Both CSVs must match golden.sha and each other. Keep assertions on in replay.cpp. The staged directory includes portable/ and the generated outputs. In Git use ../portable/. To refresh the hosted static P85 copy run `python3 publish.py` from this folder, then `node browser.cjs http://$(hostname -I | awk '{print $1}'):8103/p85-wrap/` with Playwright. The origin test checks navigation to /minimidi. External authentication and the proxy index are outside the test.

## Import v1

Compile i02.hpp as C++17 with portable/p85.hpp and profile.hpp. Compile R209 comm.c, R240 action.c, R207 memory.c and R215 async215.c as C11 with the includes in check.sh. See run() in replay.cpp for wiring.

- One noncopyable Keyboard per live session and cable. Host matches the USB profile, supplies a synchronous non-reentrant event sink and optional scene admission callback. Check value() is nonzero before use. Keep context and destinations alive until close(). Reconstruct on reconnect with a fresh generation.
- Fan out each validated R209 RX window to process with its session, including empty windows. Input is ordered at the first frame. Internal deadlines keep individual frames. Only notes and CC are consumed. Route remaining messages separately. Use contiguous 32-frame windows at 48 kHz below frame 2^62. Clock and offline errors consume nothing. A rejected window was consumed and may include successful events. Inspect Refused. On a gap close immediately, flush the old route and rebind.
- Use the R156 Event callback for ordered performance actions including releases, record and drum hits. Read view() for keys, full scene and storage. Dedicate one L03 registry slot per keyboard for coalescible applied control feedback. The fixture registers ID 257 for cable 0. Bits 0–6 split, 7 hand, 8 commands, 9 sustain, 10 drums, 11/12 lower/upper arp, 13 any saved preset, 14–21 and 22–29 lower and upper programs. Zero means offline.
- Start sequence at zero per fresh peer. Publish after changes, including close. Keep one outstanding request per peer. Host steps the hub and consumes the matching result. Retry latest on busy or stale. Only applied/unchanged confirms state. Handle refusal or exhaustion explicitly. This projection does not replicate full scenes or authorize audio changes. Use admission before scene changes.

## Limits and replay expectation

All future P85 ports should match 72,424 trace rows. Exercises both split targets, all 24 middle notes on 88 keys and the compact playable centre under Commands, 450 ms escape hold, pedal modifier, record and sustain, preset store and recall around arp, drum mode, stale session, repeated window, 16 packets and refused 17th, queue full and independent disconnect. No changes to other targets.

Serialized control service only. One window per call, 16 inputs, 96 contacts, 64 hits per pattern, five loops, one action per publish and four queued requests. Sink cost and fanout are external. No provider heap. Arm Keyboard storage is 10,720 bytes each. M0+ and M33 -Os replay objects use 17,205 and 15,833 bytes text, four data bytes and zero BSS excluding linked dependencies. Fixture run stack frames are 28,824 and 28,832 bytes because both keyboards and harness storage are local. Allocate instances statically on target. See evidence.txt for compiler frames and hashes. No PB admission, transitive SRAM, WCET, physical timing, audio or device qualification.
