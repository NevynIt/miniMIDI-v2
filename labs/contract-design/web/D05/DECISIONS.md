# D05 · Five acceptance decisions

[Reviewed checks](acceptance.md) · [Inputs and verification](CHECKS.md)

## 1. Independent extension

Pass. The consumer's gate recorder rejected a reversed pair before mutation. Both edges at frame 9 survived on two rows of a ten-byte monochrome tile. A third event returned busy. The planner and runtime probes independently confirmed that clearing one direction preserved the other. Detach and reattach advanced the generation, rejected stale access and cleared both windows. The unrelated byte stream retained its data.

## 2. Remove examples

Pass. D05 compiles with D01 and D04R alone. D02 adds detachable streams and paired controls. One generation covers both directions. Separate capture and playback tracks permit overlapping audio. Trigger policy, gain, display geometry, renderer and resource assumptions live with the consumer. One serialized owner operates each lane. Hardware synchronization belongs to the adapter.

## 3. Coverage

The inventory covers 57 units, 90 software capabilities and 65 HAL capabilities. The table groups roles by their shared representation. Tests exercise representative operations. Physical mappings remain inspection.

| Family and units | Executed evidence and boundary |
|---|---|
| Communication · P01–02, I01–03 | Scheduled MIDI attack and release forwarded. Old session rejected. Reserve release capacity. Adapters own framing and pacing. |
| Audio · P03–18 | Capture hidden until complete. Output at lead one refused edits during borrow. Readability alone cannot prove epoch, rate or grouped channel readiness. |
| Control · P22, I01–05 | Gate ties, touch and lift order, signed output and axis limits tested. Calibration and physical debounce stay external. |
| Pixels · I04–08 | Padded mono, RGB565 and RGB probes check bounds and packing. Freeze submitted bytes. Wire order and refresh stay external. |
| Storage · P21, P24, L05–08 | One descriptor for 2048 bytes. Busy until collection, stale echo rejection, short read, retry and removal tested. No usable prefix or durability guarantee. |

P19–20 and I09–11 require bounded imports. P23 needs network service. L01–04 retain routing, session and editing policy. E01–09 and T01–05 own infrastructure, resource planning and validation. Transport and provisioning add no media family.

Tracks and Rhythm require enough disjoint buffers to keep old generations sounding through a scene burst. One 2 KiB mono PCM16 page lasts 21.33 ms at 48 kHz. The archived R279 SD interval of 39.112 ms exceeds that reserve. Pre-stage or define a safe fallback. Missing flips cut the affected lane. Pending at cutoff requires silence and later drain without replay. Busy admits nothing. Full V08 repeated flips, sustained independent Tracks voices, stale releases, choke, automation and compensated timing remain open.

## 4. Planner uniformity

Pass for declared dimensions. The consumer rejected one block of lead where two were required, then rejected reuse of an occupied channel and accepted a separate channel. The reviewer probes rejected insufficient endpoint capacity. Fixture budgets establish no timing bound. Account for simultaneous bindings, alignment, memory reach, staging, core, bus, pins, PIO, IRQ and DMA conflicts. Charge launch and completion separately from transfer residence. A short transfer may have modified memory. Confirm quiescence and visibility before reporting retirement.

## 5. Unused cost

Pass. Direct control append requires no range queue. The runtime review's M0+ object kept the same 68-byte append body when a duplex endpoint added 68 BSS bytes. It also emitted a 40-byte static initializer and referenced memset. Verify startup for global objects or construct during stopped setup. The consumer's host lane occupies 56 bytes plus tickets, descriptor storage and payload. Submit and start inspect one slot each. Completion and collection are indexed.

The preview uses 96000 floats in WASM plus a Web Audio copy. Neither belongs in a firmware budget for the HAL alone. The fill loop simulates device work. No hardware throughput, concurrency, clock drift, acoustic output or deadline qualification follows.
