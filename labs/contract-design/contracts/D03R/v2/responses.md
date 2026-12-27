# D03R revision 2 · first-pass responses

All three reports approved draft 6badfa06091eb0c5f6b173d34bfefb3ad7eed6c0. [Handoff](handoff.json) pins each report. Followed 34 distinct predecessor commits. Compared the local D01 and D02 headers, draft header and analysis, and audit probe and coverage table with those pins. The only header edit adds two comment lines. GCC preprocessing including macro definitions produced identical output. [Conformance](acceptance.md) records the reruns.

## Planner · da844fd4f89405829b26459eb04893ea4da9bb58

* Accepted the editorial request. The export macro now names the lowercase tokens and spells out the RR-only omission of Ports and process. Tap and Ack reproduced successful recovery and selection. A block input on an RR-only job failed compilation.
* Retain explicit entry selection. Arity cannot distinguish a portless PB from pure service. Checking the repeated token at compile time costs one declaration and removes absent symbols and runtime selection. Keep the approved D03/D04 build isolated. D04R migration stays separate.
* Work gives dimensions for all jobs. The owner still verifies schemas, aliases, rates, lifetimes, outputs and whole-plan costs. Reject any missing bound. Count 51 events per MIDI input, downstream expansion and release obligations. Budget each live arena and context, shared tables and code once per actual copy, inclusive PB work, eligible RR, mandatory service, IRQ, bus and scheduler margin. Require SRAM closure on the baseline MCU. A service entry alone gives no latency guarantee.

## Runtime · ed892eb8b08b855573b1a615f87104d339990fcd

* The edge and countdown probes passed. Rejecting RR on a PB-only provider also diagnoses a missing step on GCC. No reason to add a dummy step. The loader owns construction and exact ABI checks. Native null guards cannot detect a wrong live type.
* Keep serialized calls and owner cleanup. Discard costs one 64-byte PCM clear or MIDI count reset per failed destination. Suppression must cover delayed readers too. Confirm DMA retirement and cross-owner synchronization externally. A fault requires quiescence, cleanup and fresh state.
* Clarified predicate copies in the README. A rank lookup is constant work. Vacancy, oldest and occupied replacement each cost up to N slot visits plus any predicate cost. Refreshing N tails can take N² visits. A directed lane can omit ranks. The reported separate countdown callee illustrates why symbol length alone cannot establish timing.

## Consumer · 020b1c4d08d9758fde8ba3af270794b857f0e114

* Replayed the unchanged musical client on host and WASM. Polarity tests the combined entry form and signed readings after restart. The 96,000-byte echo arena demonstrates why external lifetime and capacity remain explicit planner inputs. Reject 1501 blocks for that binding. Reuse typed setup and service for both cases.
* The consumer uses 64-bit accumulation per sample for its full-range diagnostic. This is a host correctness fixture. It has no constrained-target approval. For Pico profiles bound and rescale inputs before choosing narrower arithmetic or defer analysis to a separately budgeted step over a retained snapshot. Never retain borrowed ports. Keep numerical policy out of Job.
* The consumer demonstrates one and three voices, mixing, onset limiting, stopping and clearing a stale output. Its stopped-output check does not simulate partial DSP failure. The separate fence test checks fault deactivation. Continue to require disposal before advancing time. Three solo jobs cost three entry checks and separate routing, while batching visits at most 96 voice frames with one input pass. Template specializations may duplicate code.
* Tracks and Rhythm fixtures exercise a shared choke group, replacement, missing flip, stale off for a different key and timed CC. Preserve independent Tracks chords. A silent missing sample does not itself retire the consumer slot. Distinct-key fixtures cannot establish same-key FIFO, pedal or tail parity. Retain the [worked-path obligations](../v1/analysis.md#worked-paths-to-preserve-in-consumer-libraries) including repeated flips and 24000-frame sustain for V08. File conversion, full arrangements and remote compensation remain outside this check.

No report requested a specialized operation. Keep sample selection, FIFO identity, tuning, gain, metering and echo storage in consumer libraries. They vary independently across workloads and would impose irrelevant fields or policy on other jobs. Repeat target checks for desktop, WASM, Pi, mobile, RP2040 and RP2350 as applicable. Physical timing, concurrent execution and playback publication remain unqualified.
