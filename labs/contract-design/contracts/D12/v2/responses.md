# D12 refinement decisions

The [guide](README.md) defines the missing cross-lane rule. The [five tests](acceptance.md) include all three independent clients. The C++ header remains byte-identical to draft 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58.

## Planner · accepted

Reproduced the alias for two payload widths. Each lane had a legal mask and the same writer. Passing A's packet to B with identical logical identity consumed B's cell. The corrected mapping refused A and admitted B. A physical mask proves position ownership within one lane only.

Require a unique logical source per ticket and channel at every common decoder, across lanes and directions. Keep identical fan-out. For lane-local reuse, require validated physical demultiplexing before logical admission. Reject collisions in the combined D11 map and bind the mapping to the approved plan. This protects both concurrent stems and independent banks. An offline grouping check avoids a runtime registry or new packet fields. Physical provenance remains the adapter's responsibility.

Check earliest arrival against ring depth and latest delivery against separate lead, capacity, framing, guard and maintenance budgets. Preserve D01 history for a new listener. Retire transfers and old grants on replacement. Compute wiring, SWD power-on and concurrent maintenance remain unqualified.

## Runtime · approval retained

Confirmed short-load refusal, generation isolation, final-block ordering and exhaustion without wrap. The two-slot case needed retention and retry where four slots accepted immediately. Budget all attempts including rejected arrivals. Pin D05 operations through quiescence, withdraw copied grants externally and retire D10 groups in reverse. No global barrier is required.

Keep route validity checks for now. Moving checks to construction would require storing or encoding invalid state and preserving refusal on both paths. No measured deadline failure justifies that change. Prefer stopped construction to global startup work. Include memcpy and memset on success and loss paths in linked SRAM and timing audits. Each extra 64-byte subscriber adds 128 bytes of receive and take copying. Use a free local edit view directly when possible.

## Consumer · approval retained

The clipping monitor distinguishes a valid quiet bitmap from a missing interval. Keep signed PCM encoding, bitmap semantics, history depth and framing policy in the consumer or adapter. No specialized operation was requested. A clipping flag in the shared transport would duplicate payload semantics and add work for unrelated streams.

Keep D02 equal-offset order and recover releases per source. Compare Tracks independent chords and Rhythm flips, retriggers and choke after lead compensation at frame 31 to 0. Retain D07 assets and apply complete D08 versions. D11 adapters retain opaque data and obtain consent before restricted export. V08 replay and physical timing remain open. R280 demonstrates a resident receiver on a reduced lane only.
