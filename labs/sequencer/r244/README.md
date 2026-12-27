# R244 · FW-P07 v1 · Keep eight

[Play the duet](https://ai.dweomyr.it/minimidi/sequencer/keep/index.html) from Sequencer → Demos. Try the changing meter, then flood the tap. The last good take stays playable. The offline handoff includes index.html. The plucks are a browser preview of captured strikes. The event table and statuses come from the compiled provider.

## Import

Can a dedicated routed tap retain the last eight complete bars without a record gesture or copying the take during playback?

Import history.c and history.h from labs/sequencer/r244 at REVISION. C11 with GCC or Clang, C++17 header, one owner per instance. Target architecture 3a51b72 P07 on baseline 603a5a2. Include R204/include (1ce55d19), R206 (f5dd8a61), R207 (86442b88), R228 (5aea503b). Link R207 memory.c. Feed accepted R228 views from the existing transport. The host fixture links R206 clock.c and R228 transport.c. check.sh pins and verifies the four manifests.

1. Initialize an R207 arena with a 64-byte aligned backing array. Call p07_init once from known empty state. Reserve 32 cells per tap. Leave storage resident and separate from the take.
2. Every PB pass call p07_capture with one consecutive 32-frame view and 0–16 ordered p07_input rows. Route upstream. Only admitted channel messages enter history. Use source 0–3, channel status 0x80–0xEF and two 7-bit data bytes, padding absent bytes with zero. Offsets 0–31, ties in input order. P07_BAD rejects invalid input, epoch change or gaps before mutation. Retry that block or start fresh from known state.
3. With the writer quiescent call p07_keep from control code. Copy out to independent editable storage. Replay rows by relative frame in array order. The nine relative cuts delimit eight half-open bars. start and original strike frames are absolute within epoch. rate is Hz. The live ring can immediately resume. The caller must arrange exclusion. There is no concurrent snapshot, wait, allocation, automatic MIDI thru, persistence or edit engine.

Opening metadata precedes same-frame deliveries. Track per-source/channel program plus one, pedal and up to 16 combined held and sustained strikes. Release the oldest matching depressed key. CC64 below 64 drops sustained keys. Other CCs including mode messages pass literally without state interpretation. No chase, inferred release or synthetic retrigger. This is a MIDI opening, not a synth snapshot.

Tempo follows applied phase. A new meter at a downbeat sets the following span. A mid-bar meter change, seek, restart or resumption begins a new run at the next aligned cut, including an exact landing. Stop retains prior complete bars and counts an exact final crossing. Input continues while parked. No joining across runs. P07_SHORT needs nine cuts, P07_LOST means a needed row was overwritten including by later traffic, P07_UNKNOWN means the opening exceeded key capacity. Unknown state stays latched until fresh initialization. Errors preserve the previous take.

## Replay and evidence

Run from the lab round directory or staged bundle with the verified sibling Firmware directories available. Set FIRMWARE to override /mnt/data/Firmware.

    bash check.sh

memory.csv is the unmodified R92 routed replay at 7f36d6c6. fixture.c reconstructs its admitted lead-in and exclusive end, using the R92 FIFO/pedal policy. R160 rack and R185 target adapters remain outside the tap. The score driver and output sink are test doubles. No vendor data. The provider handles 174 writes into 128 slots. Keep returns 68 rows starting at frame 92160. The new D lands at zero while the earlier D is still down. The pads program, CC and note retain their order at frame 368640. The last strike survives at length minus one. Its release lies outside.

Native 32-frame replay, Node WASM and sanitizer traces match the golden plus the independently scaled second half. At 48 kHz four bars of 4/4 at 125 followed by four of 3/4 at 100 shorten 737280 frames to 714240. Tests also cover a 44.1 kHz offset start above 2^32, fractional boundaries, exact Stop, source separation, duplicate pitches, invalid batches, independent edits and three failure modes. See evidence.txt and staged native.csv.

PB walks 32 points, validates at most 16 inputs, writes at most 16 rows, scans at most 16 keys per release and snapshots at most once per point even under repeated seeks. Control extraction copies up to 128 rows and one opening. Host history 3568 bytes plus 2048 arena bytes, separate take 2480. Zero heap or provider globals. Arm GCC 12.2 -Os Thumb soft float M0+ / M33 object text 1800 / 1596 bytes, capture local stack 168 / 136 bytes. SRAM test links at 0x20000000 including memory reservation, compiler arithmetic and libc helpers resolve with 3576 / 2868 text bytes and zero data/BSS. Hashes and local stack reports are in evidence.txt. These are isolated links. Full caller stack, final firmware placement, CPU clocks and WCET are unqualified. Replay both traces on each consuming firmware, native and WASM build before deployment.

Refresh the existing lab from labs/sequencer after check.sh

    python3 r244/publish.py
    python3 tools/web.py
    cd r244
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

The hosted URL requires Cloudflare Access. Browser verification uses the live origin, matching HTML bytes and a muted null sink.
