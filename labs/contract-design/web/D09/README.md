# D09 · Optional Lua turns

**Stock Lua stays offline.** The [C++17 header](contract.hpp) controls when a private provider may resume. It does not interrupt execution. No current MCU provider has a proven expiry-to-return bound. A fixed performance can omit D09 entirely. See [evidence and admission limits](DECISIONS.md) and [reproducible probes](acceptance.md).

## Give a workspace one owner

Use `minimidi::scripting::Task<Provider>` around a prepared Provider lvalue. Keep both at fixed addresses through the final scheduled reference. One task owns one continuation. No shared VM, reentrant entry, concurrent calls or IRQ mutation. The provider implements exactly `Phase resume(Cycles allowance) noexcept`. This is a C++ binding, independent of Lua headers. Contain interpreter errors inside a protected boundary. Never unwind or longjmp through a live C++ frame with nontrivial cleanup.

Prepare scripts, imports, libraries, stack, heap and error paths outside playback. Omit the workspace if allocation fails. Keep native recovery, Panic and the last validated playable state independent. A headless fixture can call offline() once per opportunity on a stopped engine or independent host. It passes zero to identify an offline turn. Zero gives no live execution permission. Set independent command, memory and runaway limits there.

| Phase | Meaning at the owner boundary |
|---|---|
| ready | Initial or safely suspended. A subsequent turn continues the same computation |
| running | Internal reentry guard. No concurrent inspection |
| waiting | No more execution until a matching completion has been copied and wake() succeeds |
| done | Completed once. Keep any result in private storage until consumed |
| failed | Provider fault or illegal return. Discard tentative output, preserve prior applied actions |
| detached | No provider remains. Never rebind this task |

One call resumes at most once. Return ready for expiry after safe suspension, waiting for a private asynchronous wait, done on completion or failed on error. Any other provider return faults. The D03R result is ok for a successful turn, even when it yielded. Inactive work returns idle. A fault returns fault once and remains visible through phase(). A recursive run or an offline attempt while armed returns invalid. Never treat a successful turn as proof of musical progress.

## Keep script commands asynchronous

Use a private bounded outbox. The workspace passes a complete value record to its owner at a safe boundary. Do not retain Lua pointers, shared mutable resources, borrowed pages, pending device locks or indispensable services across suspension. An owner may retain a ticket for work whose completion can progress without the VM. Use D04R for external work, D05 for hardware and D08 for ordered applied edits. No script runs inside a reducer or PB callback.

A minimal binding yields waiting with one copied command. The owner submits at an admitted time. On busy either retain the command and retry before newer work or deliver an explicit failure. Match domain, epoch, session, sequence and receipt. Confirm the applied revision and copy the actual result to private storage before wake(). Wake only transitions waiting to ready. It cannot authenticate a response. Never let a late callback wake a subsequent wait. Stale or refused results need an explicit response, not an optimistic UI update. An ambiguous lost reply requires resynchronization without duplicate execution. Keep blocked output separate from command execution.

Apply at the prepared D08 boundary, using the previous value until then. Subsequent script errors never undo committed changes. For all-or-none preparation submit one validated candidate index. Pin generations via D07 until readers retire. Lua may author score data and automation. The sequencer owns actual notes, deadlines, releases and jumps.

## Conditional live binding

Only a qualified build may use the live path. Verify the complete linked implementation, permitted libraries and native calls, private memory, clock and interruption model first. No command, including an apparently short one, establishes qualification. If evidence is missing, omit the RR entry. Never place Lua in the PB list.

1. Declare D04R `calls::Bound<&Job::rr>` with Job the concrete Task type, matching nonzero build profile, service path, one invocation and the full inclusive cycle limit. Use the same evidence.cycles for the D06 entry. Account for task dispatch, helpers, entry, timer, maximal delayed expiry, save, return and publication exactly once.
2. While stopped call arm(evidence, build, reserve). Reserve covers all costs outside the allowed execution interval including the worst delay from requested suspension to return. The positive allowance is the full limit minus reserve. The provider starts its elapsed timer at execution entry and must return safely within the complete bound. Admission checks metadata only. Zero, saturated or insufficient budgets, wrong build, wrong path, repeat arm or a non-ready task fail without changing the existing binding.
3. Bind `timing::Entry::bind<&Job::rr>(job, evidence.cycles)` as one D06 turn. D06 still checks the group plan and may defer the turn. No catch-up loop. Keep external replies and cleanup independently serviceable. An armed wait can wake without rearming. A frozen wait requires matched wake before a new arm.
4. On rrOver invalidate the timing assumption and freeze before any further dispatch. On late apply D06 recovery independently. A stuck call cannot report or freeze itself. Require an independent completion supervisor and safe output fallback. Measure publication and other mandatory service against the original release.

## Budget the whole rotation

D06 keeps its cursor on a deferred turn. Once D06 dispatches a slot it advances the cursor, even when a frozen or waiting task returns idle. Count every scheduled slot when checking lead for other services. With zero deferrals and transport delay, a 64-frame lead passes List::fitsLead for one slot and fails for two. Freeze protects the continuation. To recover the opportunity, remove the entry during stopped replanning and recheck lead for every affected service.

Construct tasks during stopped setup or budget global initialization. Include private stack and heap peaks, guards, queue storage, interrupt nesting, memory placement and bus contention in qualification. For native suspension save the complete register context including any active floating-point state. Bound masked intervals and prove allocator isolation and safe reentry. A count hook cannot see time spent inside a native binding or collection.

## End a session

Stop ingress and freeze between calls. Frozen rr() returns idle, including when a stale scheduled slot still exists. Freezing clears live admission and retains the continuation. It does not stop the processor or cancel a running call. Only enter offline mode on a compatible backend after isolating it from performance work.

Invalidate the old attachment, reconcile held actions, cancel or retire external tickets and quiesce device, timer, IRQ, cross-core and response paths. No worker may still reference the workspace. Remove scheduled references while stopped before reclaiming the task. take() refuses an armed or running task and otherwise returns its provider pointer once. Transfer cleanup to the offline owner. Never free a suspended native stack under execution or call lua_close from an IRQ. If a safe cancellation point cannot be established, quarantine the complete context and use independent recovery. Free only after finalizers, allocator and callbacks can no longer reach live resources.

## Hear the cue finder

Open [the player](player.html) and press Play. Finish analysis moves the accent from beat one to beat three. Stop after 10 turns and Skip Lua both leave it on one. The scan runs before the phrase. The WASM build runs Lua through Task::offline, submits a copied edit to D08 and resumes after application. Lua closes before Click generates the levels for four fading triangle tones. Web Audio loops 96,000 mono samples at 48 kHz. The position display follows its clock. Mute keeps time and Stop resets the phrase.

For a first build download [examples.cpp](examples.cpp), [support.hpp](support.hpp), [offline.hpp](offline.hpp) and the contract into D09/final. Keep sibling headers in D01/final through D06/final using D03R and D04R, plus D08/final. D05 is optional here. See [build instructions](CHECKS.md) for Lua and the complete replay. The cue finder trusts its bundled script and assumes successful VM allocation. Never run untrusted code in this fixture.
