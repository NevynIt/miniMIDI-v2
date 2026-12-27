# V04 · Whole-range transfers

**Offline pass.** Use a prepared D07 window and one dedicated engine. A 2048-byte range takes one successful CPU submission and one successful retirement. Device progress is independent of collection. No change to the approved contracts. [Interactive replay](./) · [Checks](CHECKS.md) · [Results](golden.csv)

## Wire one stream

Import labs/contract-design/experiments/V04/range.hpp with the contracts include root produced by pins.py. Follow sim.cpp for the software device and dma.cpp for the Arm build. Use an owner with stable addresses for the window, port, device and backing span. For example, given an initialized device named engine with an exclusive 8192-byte extent:

    using W = v04::Window<unsigned char,64,32,3>;
    static_assert(v04::fits(W::batchBytes,8192,8192));
    W w(0,8192);
    v04::Port port(w,engine);

In one serialized service opportunity collect once if pending, then submit once if free. Accepted transfers own their page until retirement. Busy leaves ownership unchanged. Idle means no work. Stop on failure, quiesce hardware and reconstruct with a clean binding. No retry loop inside the service. In each ordered 32-frame job use front only when non-null, consume 64 bytes then advance once. Use const unsigned char for drain, fill the writable view before advancing. Never retain a view after advance. The page array provides the actual working memory. Prime reads before starting. Arrange a final drain before reuse. No cross-core calls into the same window.

## What passed

At 48 kHz one tick is 32 frames or 2/3 ms. Each independent direction moves 4096 blocks (256 KiB) and checks every byte. Six device ticks per range are assumed. Transfer eight takes an extra 0, 60 or 120 ticks. The device clock copies a whole range at expiry even when service sleeps. The next collection publishes it. A missed deadline increments a counter and retries that block next tick for integrity testing. A live sink would need a discontinuity or abort policy.

| Pages | Service interval in ticks | Misses without stall | +40 ms | +80 ms |
|---|---:|---:|---:|---:|
|2|1|0|34|94|
|3|1|0|2|62|
|2|8|0|40|96|
|3|8|0|8|64|
|2|40|1016|1056|1136|
|3|40|976|1016|1096|

Both directions match. At eight ticks without stalls, 128 submissions and 128 collection attempts sustain 96000 B/s during active processing. Three-page read takes 4120 ticks including prime and drain direction takes 4105 including final retirement. Polling every tick costs 768 collection attempts without stalls. At 40 ticks the nominal service ceiling is 76800 B/s. Extra lead cannot fix that deficit. Counts exclude idle start probes, at most one per service. At eight ticks the 40 ms stall costs 136 collection attempts total.

The graph and CSV measure pre-job credit in 64-byte units. Read credit is occupied ready data. Drain credit is writable space limited by remaining extent. Credit ranges from 1 to 64 or 96 without misses including the last block, dropping to zero on a miss. Device-owned pages are unavailable. R269's 96-block ring passed its 60-tick gap with smaller 16-block batches. Larger transfers save CPU work but reduce slack at the refill trigger. Do not transplant its admission table.

## Target boundary

dma.cpp is a compile-only Pico SDK register adapter for local, disjoint, DMA-accessible SRAM regions. Reserve clean channel zero with masked interrupts and exclusive endpoints. Program byte transfers, both increments, permanent request, self chain and trigger last. Check BUSY once, fence before publishing, reject bus error or residual count. No flash, peripheral FIFO, files, cache maintenance, timeout recovery or channel allocation here. An indefinitely busy channel retains ownership. Supervisory reset and verified quiescence are required before reuse. V07 owns timing, contention and placement. V05 owns media transport. No physical SD or DMA result.
