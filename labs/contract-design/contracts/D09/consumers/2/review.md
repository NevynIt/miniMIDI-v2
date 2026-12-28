# Optional Lua consumer review · pass two

**Approve for offline Lua and conditional admission.** No new shared operation requested. Live Lua remains unqualified.

## 1. Independent extension

I built a cue finder for a rehearsal player. An offline script scores four beats across 4096 synthetic peak observations, creates scratch labels and requests incremental collection. A native binding checks the chosen beat and yields a private command. Lua 5.4.8 reached the request on turn 189 with a 500-instruction count hook. The stack survived repeated yields. The C continuation returned the actual applied beat to Lua.

In rehearsal the stopped-host replay renders separate 32-frame Click blocks between turns. Beat one stays accented at 8192 through queueing. At the D08 boundary the old beat drops to 1024 and beat three becomes accented. The one-domain mailbox rejects a wrong generation, accepts the matching receipt, then wakes exactly once. A fresh script attempting beat nine faults inside protected resume. The applied beat remains three. Both tasks freeze and transfer disposal to the offline owner. This test assumes one attachment epoch, one outstanding command and immediate owner receipt delivery. A lost response requires explicit resynchronization.

## 2. Remove the examples

CHECKS.md builds the header with D04R and D06 and the latter's dependencies before staging D08 or Lua. Only the offline example imports Lua headers. Beat selection, score analysis, reply correlation, PCM and disposal all belong to the consumer. The fixture opens the base library for trusted input only. Interpreter setup assumes successful allocation. External timeout and bounded turn counts constrain this replay. A deployed offline host still needs memory limits and protected setup.

## 3. Coverage

| Area | Evidence and limits |
|---|---|
| P19 scripting, P20 native binding | Executed long loop, allocation, explicit GC steps, count-hook suspension, native yield, continuation, invalid binding and teardown. No timer interruption of native code. |
| P06 automation, shared edits | Executed D08 queue, application and click projection. Tracks and Rhythm can use the same validated accent selection. Neither depends on a script meeting a cue. No file conversion or full V08 replay. |
| P24 prefetch and D05 device work | By inspection external work must progress independently. No device handle, borrowed page or lock survives in the script. Hardware cancellation and synchronization remain adapter duties. |
| D06 scheduling | Executed two synthetic RR turns alongside mandatory PB. Host Lua runs only on the separate offline path. |

A count hook cannot cap elapsed cycles in allocation, collection, strings or a native call. A resumable restricted interpreter would need proven bounds for every safe point. Native timer suspension additionally needs private C stack and register preservation, allocator isolation, interrupt latency and reentrancy evidence. None is demonstrated here. Keep Panic, note releases and sequencer deadlines independent. Freeze between calls, revoke ingress, retire replies and remove scheduled references before disposal. A stuck provider needs an independent supervisor.

## 4. Planner uniformity

The same prepare template uses a typed D04R bound, profile 11, one service call and available slot. Zero evidence refuses stock Lua. The synthetic provider rejects a 499-cycle slot and a reserve equal to its 500-cycle limit. With 100 reserved it gets 400 modeled cycles. Four 100-cycle units finish before suspension, then the remaining three complete. D06 uses the same 500 limit at 150 MHz and 48 kHz. The mock clock counts only modeled execution. It assigns no measured cost to PB, dispatch or return. The signature and numeric fit cannot qualify a backend.

## 5. Unused cost

The host beat value takes two bytes. A fixed click uses the applied value and one PCM block without script calls, mailbox checks or VM pointers. Enabling the fixture adds a 16-byte Task and a 12-byte Mail plus provider, D08, stack, heap and any scheduled entry. Lua memory is variable and unmeasured. One active call resumes at most once. A frozen scheduled task still costs idle dispatch, so omit the entry when disabled. No target execution or expiry guarantee follows from host sizes.

## Second pass replay and player

The refined header matches the original draft byte for byte. The shared consumer provider and script now live in offline.hpp. The player runs this same trusted fixture through Task::offline on native Linux and in the embedded WASM build. Both use the pinned stock Lua 5.4.8 source. A complete scan took 189 turns to reach the command. The displayed count excludes final receipt handling. The renderer copies the applied value into Click after teardown and shapes each impulse into a short tone. Beat three was strongest. Stopping at the tenth safe yield and skipping the provider entirely both retained beat one and produced identical PCM. Each mode matched native PCM in Chromium.

The preview uses a 96000-float array plus a Web Audio copy. Skip avoids VM creation but the page still contains the interpreter. Lua setup assumes allocation succeeds and requires assertions enabled. The browser only executes a fixed local script with bounded replay turns. No live arm, hardware timer or concurrent Lua execution is claimed. Tracks sustain and Rhythm flips, choke and releases still require independent sequencer replay in V08.
