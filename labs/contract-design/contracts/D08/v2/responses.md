# D08 · First review decisions

All three [inputs](handoff.json) approved draft 9037ead3e9da99be6885be241258c52532b407ff. The refinement preserves signatures, state, ordering and runtime behavior. See [five tests and regression commands](acceptance.md) and [coverage](../v1/analysis.md).

## Compiler portability

Reproduced the reported failure on Debian GCC 12.2 with the pinned consumer and C++17, -Wall -Wextra -Werror -O2 -fsanitize=undefined. Both selectSpan and route triggered “non-constant condition for static assertion” at the draft's Reduce!=nullptr check. The earlier UBSan probe had passed for other reducers, so that probe alone missed the problem.

Followed D06's type-based check. Compare the integral_constant specialization for the typed reducer with the specialization for a null pointer of the same type. This avoids evaluating an instrumented function-address comparison while retaining compile-time rejection. The template still requires the same exact nonthrowing function signature. No runtime test, storage or special case for either reducer.

The original consumer files matched their Git blobs and passed the exact failing command with UBSAN_OPTIONS=halt_on_error=1. The documented suite also passed plain optimized GCC, nonrecovering UBSan and consumer WASM. Explicit step<nullptr>() failed with the intended diagnostic in both GCC modes. All 29 R240 rows and the draft Arm object sizes matched.

## Planner

1. Replayed signed trim at depths one and three. Pending state stayed hidden, busy allowed retry, refusal discarded the private write and a fresh generation accepted sequence one.
2. Header isolation still requires only D02 and D01. A dependent caller uses q.template step<replace>().
3. Keep release space separate. A 129-event burst on one sink requires at least three empty 51-event windows and a bounded drain plan. Tracks needs independent chord captures, Rhythm the original step and parameter. V08 retains scene, choke and frame 31→0 replay.
4. Accepted the backlog clarification in the guide. Deduct existing requests from both physical slots and guaranteed service before promising a cut. Count stale and offline requests and reserve replies.
5. The tested host rings cost 48 and 112 bytes, plus a 24-byte peer. No extra planner field or per-slot check is needed.

## Runtime

1. The paired update retained −8 on refusal. Busy retry, stale and duplicate rejection, reconnect and unchanged results left one applied revision.
2. Added the single-reducer rule beside step. Changing reducers between calls could reinterpret an already queued intent. Bind the domain consistently without storing a function pointer in every request.
3. Preserve session and endpoint lifetimes, synchronized feedback, sealed startup teardown and a separate Panic path. A release keeps its captured action and follows current cables. A jump tests its landing only.
4. Resolve one coherent state and revision before mutation. Lost replies require refresh. Keep device effects outside the reducer. Reserve two steps to guarantee two pending actions at one cut.
5. Documented idle receipt clearing, bounded drain termination and startup initialization. The runtime probe found a memset call even for idle on M0+. Charge linked helper work and placement. Its object includes storage and initialization beyond the acceptance wrappers.

## Consumer

1. The headless pedal applies steps 9–12 after a rejected reversed span. A stale remote edit cannot alter the accepted pair.
2. Keep knob conversion, pad mapping, navigation, loop rules and pixel layout in consumer support. None needs a shared field or new operation. No specialized additions requested.
3. Replayed same-frame automation, applied lamps, held disconnect, repair under Panic and one-way startup. These are digital fixtures. External silence acknowledgment, physical teardown and complete Circuit playback remain untested.
4. The illustrative two-route cut needs 600 cycles and two receipts. The range cut needs 450 cycles and one receipt. Reserve domain, peer, response, cleanup and projection costs separately. Neither fixture qualifies a device deadline.
5. The direct register and held key each remain two bytes. Headless operation needs no six-byte lamp array. The consumer ran unchanged on native and WASM targets.
