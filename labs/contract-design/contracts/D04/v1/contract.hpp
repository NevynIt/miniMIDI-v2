#pragma once
#include <cstdint>

namespace minimidi::d04 {
// D04 draft. Typed calls, no common object or dispatch entry. Pure or
// infallible operations may inline and return their value directly.
// For fallible calls use these uint32_t values (not D03 job returns).
inline constexpr std::uint32_t done    = 0; // synchronous success or collected success
inline constexpr std::uint32_t busy    = 1; // no admission, capacity unavailable
inline constexpr std::uint32_t invalid = 2; // rejected arguments, binding or identity
inline constexpr std::uint32_t pending = 3; // submit accepted or collection not ready
inline constexpr std::uint32_t failed  = 4; // collected terminal non-success

// Bind typed symbols offline. For native exports use target C linkage,
// exact signature and fixed-layout arguments, no exceptions. Pass explicit
// context only for state or bindings. Share immutable code and tables.
// Serialize each mutable owner. Borrow typed arguments through return
// only, except explicitly pinned D01 ranges. No implicit scheduler slot.
//
// Declare allowed contexts, units, extents, aliases, side effects, result
// validity, call counts and finite workload. Caller pays inclusive worst
// path and peak nested stack, including helpers and refusal. Inherit
// D03 caller restrictions transitively (MCU PB internal SRAM throughout).
// No waits, allocation, locks, recursion or retry loops on live paths.
// Reject unproved strict paths. Unbounded work belongs in maintenance.
//
// Synchronous fallible calls return done, busy or invalid. On refusal
// leave inputs, state and outputs unchanged. A successful write is visible
// in local order or at its declared publication boundary. Under D03 resolve
// all coupled refusals before dependent mutation or keep work tentative.
// Never forward these codes as job status. Fault on contract violation.
//
// Deferred operations use this same convention, including HAL submissions.
// Operation-specific descriptor and result, no second library queue required.
// Submit once: busy/invalid grants nothing. Pending accepts exactly once,
// reserves completion space, copies transient arguments and grants declared
// ranges until confirmed retirement. Keep one unambiguous identity per live
// request (owner/session plus slot generation where reused). Never alias an
// outstanding or stale completion. Keep descriptors outside rotating tracks.
//
// Independent service publishes one terminal result after last service
// access, with identity, outcome and actual valid extent/effect. Collect
// once per eligible check: invalid for unknown identity, pending while
// live, neither exposes data nor releases anything. Done or failed consumes
// that matching completion once and retires the service loan. Only done
// exposes validated payload. Keep backing storage pinned for later readers.
// Apply D01 publication, coherence, stale rejection and failed RX recovery.
//
// Cancellation, timeout or detach cannot free busy storage. Close admission
// on teardown, retain an owner to drain even obsolete requests, suppress
// obsolete results. Cancellation can race success. Report actual side effects.
// Bound service, observation and retirement separately from call response.
// No guaranteed media latency. Preload, admit safe fallback or reject.
} // namespace minimidi::d04
