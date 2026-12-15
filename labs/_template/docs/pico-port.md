# Pico porting boundary

Target: RP2040 first. The core needs C++20 and standard fixed-width types, but no SDK/OS/USB/browser services. It uses caller-owned buffers, no heap, and a bounded loop of at most 4096 samples. Exact stack/flash/code size and execution time have not been measured on target. Input/output buffers cost 2 bytes per sample each; identical in-place buffers are allowed. Browser allocations are outside this core.

An optional compile/link probe lives in `platform/pico/`. Install a suitable ARM compiler and a Pico SDK at an exact recorded revision, set `PICO_SDK_PATH`, then run from the lab directory:

```sh
python3 tools/lab.py pico
```

The helper selects `PICO_BOARD=pico` and uses `build/pico/`; no flashing or automatic SDK fetch is requested. SDK setup may require its own dependencies; record them and prevent unpinned downloads. Inspect the ELF/map and measure actual resources before making claims. This path has not yet been cross-built here. A successful link would not validate physical audio, scheduling, interrupt/multicore handoff, DMA, codec framing, power behavior or sustained real-time performance.

The synth lab should replace the gain probe with its own minimal consumer and separately report per-voice state, tables, stack/heap, bounded rendering work and the required audio adapter. Do not assume an FPU or other RP2350-only capabilities for the RP2040 profile.
