# Reproduce V04

Use labs/contract-design/experiments/V04 in a checkout with the pinned Git objects. The source archive has the same layout inside that folder. Run with Bash, Python 3, GCC, Arm GNU 12.2, Pico SDK bddd20f928ce76142793bef434d4f75f4af6e433, Emscripten at /opt/emsdk, Node and Playwright Chromium.

    set -eo pipefail
    bash check.sh | cmp - evidence.txt
    python3 publish.py
    python3 -m http.server 18464 -b 127.0.0.1 -d ../../web &
    server=$!
    trap 'kill "$server"' EXIT
    sleep 1
    node browser.cjs http://127.0.0.1:18464

pins.py reads each accepted handoff via git show. Exact input revisions are in handoff.json. Header chain D07 → D05 → D04R and D01. D12 provides the separate-owner boundary. V01 provides the ordered local access precedent. Neither is linked into this single-owner test. Earlier provenance stays in each predecessor handoff. The script rechecks R215 delayed/stale publication, R238 partial staging visibility and R269 stall reference rows at the full revisions in pins.py. Their prototype queues are excluded.

## Five checks

1. **Independent extension.** sim.cpp exercises a 520-byte scan of 8-byte records. Start a 512-byte batch, reject a duplicate, advance the device six times with no service call and verify no visibility until collection. A one-byte-short completion fails closed. Reconstruct and publish 512 plus an 8-byte tail. Native assertions and ASan/UBSan pass.
2. **Remove examples.** check.sh compiles range.hpp alone against pinned headers with C++17 and warnings as errors. No demo dependency. The Arm build instantiates both directions without the simulator.
3. **Coverage.** D01 64-byte PCM-sized quanta, D04R ticket lifecycle via D05 and D07 source/sink execute in both native and WASM. All 36 summaries match golden.csv. Every transfer is checked against a deterministic byte pattern. verify.cjs counts zero-credit ticks independently. Circuit Tracks sample reads and Rhythm capture can compose these directions. Codec, Pack semantics, physical overlap, durable writes and simultaneous duplex are outside this isolated transport test. D12 deployment and cross-core ownership remain separate.
4. **Uniform planning.** Both scan and stream use the same zero-offset extent and batch bound plus D07 shape validation. Reject 4096-byte batches at preparation. Require stable disjoint DMA-safe backing, one channel per in-flight port, and service spacing within the tested budget. The size predicate alone cannot establish throughput. Slow-service negative controls fail as expected.
5. **Unused cost.** Omitting the port adds zero adapter state. Enabled Arm layout adds 20 bytes for references and ticket plus 12 for engine state over the 6376-byte three-page window including 6144 payload bytes. No device clock, trace or virtual dispatch on target. Both directions together at Thumb -Os use 2096/1692 bytes text for M0+/M33, zero data/BSS and no unresolved symbols. Largest individual compiler frames are 72/56 bytes, excluding callees. The standalone numbers in evidence.txt after each size table count three emitted DMB instructions. Source and object audit show no payload copy helper, allocation or blocking wait. These are relocatable object costs, with no board timing inference.

## Local publication

Candidate labs/contract-design/web/V04/index.html embeds the actual WASM. Byte integrity and page pressure have no musical output. Muted loopback Chromium checks all 36 settings at 360 and 1280 pixels, exact downloads, parent navigation and Labs brand destination. Host sync is independent.
