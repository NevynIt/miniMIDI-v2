# Signal lanes · FW-HAL-COMM v1 · R209

[Run the live trace](https://ai.dweomyr.it/minimidi/usb-descriptors/comm/) or open trace.html locally. Choose **Run pressure test**. The fifth send returns BUSY. Read frees a slot, so the retry publishes frame 128. Try **Type id**, **Read line**, **Send LF**, **Read line**. Queue OK, disconnect, start a fresh session and read again. This is the real C provider on WASM with fake USB/CDC peers. No MIDI device, Lua interpreter, speaker or microphone.

## Import

Use the producing commit in REVISION, path labs/usb-descriptors/r209 or the staged folder. R204 v1 is pinned to labs/probe-hub 1ce55d19b1374744b0a157f0f4a245b5cda60c47. Its fw.h is the only external provider header. Compile once per target, using matching C/C++ ABI flags.

```sh
R204=/mnt/data/Firmware/R204
cc -std=c11 -Os -Iinclude -I"$R204/include" -c comm.c -o comm.o
# In the consumer, include mm_comm.h with those include paths and link comm.o.
bash check.sh
node browser.cjs
```

The check uses the verified R204 stage, including runner.c, fixture.h and cases.h for tests only. Override the R204 environment variable for a relocated stage, OUT for scratch. check.sh uses GCC, G++, Arm GNU, Python 3, Node, emsdk Clang and Bash. browser.cjs uses Playwright and optional CHROMIUM, and checks the existing lab on port 8111 plus the portable page. demo.c shows minimal service actions. No runtime registry, driver, worker or callback dependency.

## Producer and consumer rules

- Zero-initialize one naturally aligned mc_link per logical endpoint and one mc_lines per optional line input. Bind via mc_reset(link, session) with a nonzero registry id and generation. Never reuse a generation for the same id while stale users can exist. The owner must quiesce **both sides** before reset or reassignment. Detach with (mc_session){0}, discard partial input, pending adapter writes and any externally held responses. Old sessions fail MC_DOWN. Reset invalidates slots without wiping bytes. This is ownership isolation, not secure erasure. Use separate links for independently detachable functions, e.g. CDC DTR vs MIDI.
- Each of MIDI RX, MIDI TX, bytes RX, bytes TX has four slots. For RX, HAL alone puts and Engine alone gets. Reverse roles on TX. Use a single producer and consumer per queue in coherent shared memory. GCC/Clang atomic 32-bit cursors release after complete copy, acquire before consumption or reuse. Unsigned subtraction tolerates wrap. Don't inspect cursors concurrently as in the serialized demo. Never share slots with DMA directly. No lock, polling or retry within a provider operation.
- Supply a valid link, initialized adapter and separate caller buffers. put copies the valid prefix. get transfers ownership to a caller copy. Only count/size elements are defined. MC_EMPTY, MC_BUSY, MC_DOWN, MC_ORDER and MC_INVALID leave whole-record queues and destination unchanged. Retry a BUSY record unchanged later. If the driver can only write partially, keep the outbound copy and offset until accepted before requesting more. Never dequeue simply to check availability.
- Each MIDI direction accepts one complete ordered window per supplied 32-frame interval. Absolute first frame aligned to 32, rate nonzero and fixed until reset, gaps and empty windows allowed. Equal or older intervals refused. A boundary event goes in the new window. The adapter closes each batch, preserving ingress order, without sorting by cable. Identity is session id + generation + cable (0–15). Preserve that tuple through routing. No implicit ordering across different links. The four-byte mc_event carries cable and R204 fw_midi only. No original within-block phase promised.
- mc_usb_rx accepts 0–16 USB MIDI 1.0 event packets, validates the entire batch and publishes once. mc_usb_tx refuses a short destination without popping. The short-message profile handles channel voice, zero padding and defined single-byte realtime. SysEx, system common, running-status parsing and physical endpoint scheduling are outside v1. Do not silently split an over-cap window or map arbitrary serial bytes to MIDI. APC palette short messages fit. RGB SysEx needs another profile.
- Byte records are 1–64 opaque bytes including NUL. The optional CDC/UART mc_feed adapter consumes up to 64 bytes per invocation, preserving CR and LF. Multiple complete lines can publish. Always advance by *used*, including on refusal. A full ring retains the prefix and leaves LF unconsumed for retry. The 64th non-LF byte returns MC_OVERFLOW and discards that line through its next LF. A new generation drops stale fragments. Use the raw record API for binary diagnostics or protocols needing other framing. No serial language semantics. A response is independently prepared with mc_put_bytes(..., MC_TX, ...).

## Evidence and reuse

See RESULT.md, golden.csv and check.c. R122's r127/device.hpp supplies the 16-packet service budget and short packet approach, extended here to preserve both cable and channel. The D4 pair reuses R127 bridge velocities 81 and 70 (R122 4e6e23931c30). R84 e3d003a05a88 motivates CDC backpressure and lost-response cleanup. R43 0bf8326e4251 motivates LF framing and isolated sessions. Original miniMIDI work, NevynIt MIT. Architecture reference 3a51b72, inventory 06, upstream 603a5a2. R204 staged checksums and independent PC replay verified before import.
