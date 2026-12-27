# D04R · Calling a library

[Header](contract.hpp) · [Examples](examples.cpp) · [Support](support.hpp) · [Standalone player](player.html) · [Build guide](CHECKS.md) · [Decisions](DECISIONS.md)

Press **Play** and switch beat three between **On time**, **Empty slot** and **One block late**. The highest note disappears in both silent modes. Watch the label to see whether silence was requested or the reply missed its deadline. Beat four always plays.

Include `contract.hpp` in C++17 and use `minimidi::calls`. The only includes are cstdint and type_traits. A third party keeps its own signatures, context and return types. Call its function directly. Declare its cost beside the prepared binding. Instantiate a queue only for work that needs separate admission, dispatch and collection.

## Declare a synchronous call

Use `Bound<&function>` or `Bound<&Type::method>` in a constexpr plan. The first [diagnostic](acceptance.md) binds both. No inheritance, registration, wrapper, runtime lookup or scheduler entry. Select one overload explicitly. For shared native code bind a versioned C symbol with fixed-width fields and a matching target ABI, for example a scalar function on a caller-owned context. Keep C++ objects and tickets local to their build. Charge any import thunk to its caller.

| Initializer in order | Meaning |
|---|---|
| profile | Nonzero 32-bit key resolving the exact linked build and timing assumptions in the offline plan |
| path | Path::block for a PB-qualified closure, also usable on service under the same assumptions. Path::service for service only |
| limit | Maximum units per invocation. Use 1 for a fixed operation or one fixed multidimensional shape |
| cycles | Justified exclusive cycle bound before adding callees. Zero means unqualified |

Define the unit and all other fixed dimensions with the provider. Never narrow unvalidated inputs. Keep each profile key unique within its plan. Its evidence must identify the target, image hash, toolchain, placement, interference model and workload proofs. Match each entry to its selected implementation, arguments, state, memory and dependency list. A function address alone cannot identify a linked image. Omit unbounded maintenance operations from live plans.

Build from leaves toward callers at compile time. Use constexpr totals and static assertions to keep planner division out of live calls. `parent.including(child, units, calls)` returns a new bound with the child's inclusive cost charged at maximum invocations per parent call. Default multiplicity is one. Declare each selected synchronous edge once. Include all possible indirect targets conservatively. Omit disabled edges. Keep the sequence of declarations as evidence. The computed total stores no graph. Cycles, missing edges, unverifiable recursion or invalid schemas must be rejected during link analysis. For a qualified whole-path bound use that total alone and retain its audited closure separately. Never add helpers twice.

`total.fits(profile, callerPath, units, availableCycles)` checks one invocation. Smaller requests still pay the full price. An empty request is within a positive upper bound. Reject it separately if the provider requires a nonempty workload. An oversized child, missing proof, zero multiplicity, illegal path, different profile or arithmetic overflow invalidates the combined bound. Check the complete root against its caller's remaining budget. The helper does no runtime validation and cannot prove that the declared calls actually match the program.

Use an ordinary value or void for an infallible operation. For a fallible operation define the effect and success condition. A useful convention is Status::ok with a typed output, invalid for bad arguments and busy for capacity refusal, preserving state and output on refusal. Translate foreign errors at the binding if necessary. Pin shared read-only data, serialize mutable access and borrow block views only through return. No live call may throw, wait, allocate dynamically or start unbounded work.

## Work that completes later

Use `Queue<Request,Reply,N>` for 1 to 65535 small fixed descriptors. Request and Reply must be value-initializable, nothrow default constructible, trivially copyable and trivially copy assignable. Initialize the queue before play. Its address stays fixed. Use one serialized owner for **every** method, including poll. Workers receive copies through an independently synchronized handoff. No callback, thread safety or progress engine is implicit.

| Owner operation | State and result |
|---|---|
| submit(request, ticket) | accepted copies a descriptor and returns a fresh ticket. busy means no free slot. exhausted means the 32-bit serial is spent. Both refusals preserve the ticket |
| start(request, echo) | ok activates the oldest queued request and returns its copy and ticket. idle leaves both outputs untouched |
| finish(echo, reply) or fail(echo) | ok publishes exactly once from active after quiescence. Out-of-order completion is legal. Any other state returns stale |
| poll(ticket, out) | pending while queued or active. ok copies the reply and frees the slot. failed frees it without output. Foreign, default and consumed handles return stale |

Queued, active and unread terminal results all occupy capacity. A successful round trip copies each descriptor twice inside the queue, plus external handoffs. Keep distinct live ticket and output storage. A successful submit or start overwrites its output ticket. Copies represent the same single consumption right. Keep all referenced inputs and destinations valid through quiescence and collection, and any borrowed result through its last use. Never carry tickets through destruction or address reuse. Stop admission and drain before rebuilding a spent queue. No serial wrap. At one successful submission per 32-frame block at 48 kHz, plan for exhaustion after about 33 days.

Reserve worker capacity before start. If launch refuses, fail the active request. On shutdown stop submissions, dispatch remaining queued items without launching and fail them. For active items await confirmed worker retirement outside PB before terminal publication. Drain successes and failures. Missing a deadline cannot release memory. A failed operation may have touched external storage. Invalidate partial bytes separately.

D03R jobs may call these operations in an admitted PB or service turn. Map a lack of progress to the job's own policy. D04R Status and D03R Result are different types. Never spin on pending. Prefer collecting into prepared state before the playback boundary. Pay separately for submission, dispatch, service, publication and collection. D05 owns actual device completion and synchronization. A D01 transfer still requires complete even after request failure. The [integration probe](acceptance.md) demonstrates this distinction.

The original D04/D03 headers remain a separate build. Rebuild consumers against this revision. Sample formats, hit deadlines, parameter ranges, conversion algorithms and route activation live with their owners. No production, playback or target qualification is implied.

## When a result is due

For a scheduled decision keep the due block with the caller. Collect on that turn or later. A successful poll consumes the reply even if the caller asks too early. If the deadline arrives with a pending ticket, apply the consumer's fallback immediately, retain the ticket and drain it later. The queue leaves outputs untouched on pending or failure. For a missed sample flip the owner must explicitly select silence even when the previous selection was sounding. Discard a late success without replay. An intentional empty asset can be a valid reply. A busy submission created no ticket to drain.

## Trace the two paths

In [examples.cpp](examples.cpp) a level change takes effect immediately. The converter reads it once for a 32-frame window. Follow the declarations in [support.hpp](support.hpp) to see how one read and up to 32 scales contribute to the budget. The independent splice search chooses the earliest closest sample from a bounded prefix. It runs on service.

The route example submits twice, fills the queue and finishes in reverse order. The selected asset changes only when the owner collects the due result. Block 4 selects a hit, block 5 requests silence, block 6 waits without blocking audio and block 7 drains the late reply. Block 8 exercises invalid lookup and failure.

[listen.cpp](listen.cpp) uses those same queue, lookup, collection and conversion operations to render four half-second beats offline. The browser instantiates the embedded WASM module and loops 96000 mono floats at 48 kHz through Web Audio. Changing delivery starts the phrase again. The display follows the audio clock and uses the decision exported by C++. Mute keeps time running and Stop resets the position. Each beat starts with an empty selection. The preview simulates owner turns and leaves physical transfer latency unmeasured.
