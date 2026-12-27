# Callable libraries · second consumer review

**Approve.** No missing shared operation surfaced.

## 1. Independent extension

I added a loop splice finder. Given the previous tail sample, cut searches a borrowed D01 head for the smallest absolute jump. It rejects 33 candidates without touching frame 99. Retrying with five returns frame 3, the first of two equally close samples to 10. This reduces one discontinuity without claiming a click-free loop. The search uses ordinary arguments and a service-only Bound. No provider registration or scheduler is required.

In examples.cpp the caller also sets a level, rejects 101 percent, retains 50 percent and converts PCM16 to float. A rejected oversized conversion preserves the output. A full valid block maps −32768 to −0.5. The level is serialized and the views expire on return.

## 2. Remove the examples

CHECKS.md compiles the pinned header before staging any other contract. Its two standard includes suffice. Only support.hpp needs D01 for Pcm and Block. The D03R final at cdcf44caa919773c02e4480f445d1b9b5e8014ed supplies lifecycle context for integration by inspection. There is no D03 job dependency in these calls. No retired D04 implementation is linked.

## 3. Coverage

| Inventory use | Support and evidence |
|---|---|
| P03 conditioning, P17 conversion | Direct member parameter access and bounded free conversion executed. Level is read once per call. |
| P18 analysis, P21 tape editing | Direct splice search executed. Long file traversal and decoding stay in maintenance. |
| P01 routing, P11 sample playback, P12 kits, P24 prefetch | Composed prepared slot routing and lookup executed. MIDI forwarding, actual streaming and synthesis remain outside the fixture. |
| P19 interpreted processing, P20 native binding | By inspection a bounded entry can declare a closure. VM preemption and native image qualification require separate evidence. |
| External transfers | D05 owns launch and quiescence. D01 reservations need separate retirement. No transfer or worker concurrency exercised. |

For both Tracks and Rhythm the route owner submits two descriptors, starts FIFO and completes in reverse. Completion alone leaves the selected pointer unchanged. Collection publishes the prepared hit at block 4 and explicit silence at 5. Pending at 6 leaves silence intact. Collection at 7 consumes and drops the late result. An invalid slot fails separately. Saturation returns busy even with one ready reply. Consumption enables retry and an obsolete completion cannot affect the reused slot. These are shared profile cases, without file import or full V08 playback.

The caller retains due blocks and collects only from the due turn onward, before publishing a coherent selection to audio. The bank stays immutable through queue drain and playback. One serialized owner performs all transitions. A real worker needs independent synchronization. Acceptance gives no completion deadline. No PB polling loop is needed.

## 4. Planner uniformity

The same admit template checks nonempty workloads for conversion and splice search. Profile 7 is synthetic. Conversion charges 90 exclusive plus 6 for get and 32 × 5 for scale, totaling 256 even for one sample. A remaining 255 fails. The service search fits 400 for twelve candidates and fails on the block path. Static assertions also reject profile mismatch, oversized units, an illegal service child and multiplicity overflow. Queue service and lookup are separate turns outside that synchronous closure. The example proves admission arithmetic only. Deployment needs measured build evidence for every selected edge and service turn.

## 5. Unused cost

The direct path stores a 4-byte Level and uses caller output. Bound declarations are constexpr and checked at compile time. No queue, dispatch table, ticket copies or capacity branches occur in convert. Enabling two routes adds 104 bytes for the queue on this host plus 16 per ticket, including separate dispatch echoes. Submit and start inspect at most two slots each. Finish and poll index one slot. Requests and replies copy descriptors, leaving PCM in place. Retire the queue with no outstanding handles before replacing an exhausted serial space. Host sizes and illustrative cycle values do not qualify physical targets. Remeasure on each hardware build.

## Second pass playback

The refined header documents that including retains no graph. Inspection of convert confirms one get and up to 32 scale calls. The unchanged standalone probes passed again on v2. These checks cover source edges and synthetic budgets only. A deployment still needs independent linked image analysis.

The preview uses actual Queue operations for four requests. On beat three a null asset and a one-block delay yield different decisions and identical silence. The late case checks pending at the due block before completing and draining one turn later. In this phrase each onset starts silent. A late reply cannot resurrect a previous note. The fourth beat remains audible in every mode. The service turns are simulated during offline rendering. Browser latency is outside the experiment.

The preview pays for 96000 floats in WASM plus a Web Audio copy. Neither buffer is in the contract. The browser test checked PCM, visual feedback and digital output in Chromium. It does not qualify acoustic output, real transfer timing, device budgets or V08.
