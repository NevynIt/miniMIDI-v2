# R212 · FW-T01 · Stack Boot

Can one portable compiler normalize a board and performance declaration without a device or linker? Both generic targets round-trip on Node 22 and the served browser. [Interactive compiler](https://ai.dweomyr.it/minimidi/stack-boot/r212.html)

Import compiler.mjs in R253 or R274. Call compile(jsonText, optionalTraceCallback) and JSON.parse its returned string. It throws Error at first failure. Field order is fixed, entries retain input order, indentation is two spaces and output ends with LF. Trace messages are for display. The CLI accepts a path or stdin and exits 1 on refusal.

    node cli.mjs RP2040.json | diff -u RP2040.golden -
    node schema.mjs | diff -u profile-v1.schema.json -
    node check.mjs | diff -u evidence.txt -
    node browser.cjs http://127.0.0.1:8102/

Last test requires Playwright and the existing Stack Boot server. Browser and CLI share the implementation. JSON Schema describes the closed board and performance structures for editors. Always run compile for unique IDs, duplicate keys, ASCII unsigned integer literals, 65536 UTF-16 unit input cap and per-entry checks against declared capacities. Entry IDs are opaque references. An empty needs map is allowed. SRAM and PSRAM are bytes, GPIO, DMA channels and PIO state machines are counts. Zero capacity is absence. These generic policies reserve no pins, assume at most 30 GPIO and model optional 8 MiB PSRAM on RP2350 only. R253 must arbitrate aggregate demand, connectivity, address layout and reservations. No placement, timing admission, binary linking or deployment.

Baseline 603a5a2 / architecture 3a51b72 T01. R204 1ce55d19b1374744b0a157f0f4a245b5cda60c47 include/fw.h v1 supplies positive uint32 Hz, 32 frames and PB/RR/Callable vocabulary. Staged hashes, pinned header and bash check.sh pc verified independently. Entries are declarations only, no runtime callbacks or executable doubles. No target RAM, WCET, instruction or hardware measurements. Reuses R23 bc17b94139ff resource separation, R28 internal versus external budget and R166 board profiles. Parked parser and compiler briefs informed scope. No legacy language compatibility claimed. Host-only addition leaves player behavior unchanged. See REVISION in staged distribution for source pin and SHA256SUMS for file hashes.
