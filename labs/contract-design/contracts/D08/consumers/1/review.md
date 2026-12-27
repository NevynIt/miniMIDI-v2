# Interaction consumer review · pass one

**Approve.** No missing common operation surfaced.

## 1. Independent extension

A musician rehearsing with both hands occupied can recall a loop range using a footswitch. In headless a D05 button on endpoint 3 selects steps 9 through 12 as a pair. A reversed range already occupies the only slot. Its reducer writes a private candidate then refuses it. The original 1–32 survives. Retrying the busy request with sequence 2 succeeds. Before the cut step 4 leads to 5. After the cut the next landing is 9 and step 12 wraps to 9. A saved copy still leads to 13. A competing remote edit based on revision zero is stale and changes neither endpoint.

## 2. Remove the examples

CHECKS.md compiles the pinned header with only D02 and D01. D05 and its D04R dependency are staged afterwards for the consumer. Knob scaling, cable mapping, score navigation, editing policy and picture layout live outside the contract. The pedal owner needs no display. No D06 scheduler or D07 persistence implementation is required for these serialized boundaries.

## 3. Coverage

| Area | Executed evidence |
|---|---|
| Panel control and P06 automation | local scales axis 32768 to 50 percent at frame 8. Automation writes 70 at the same offset. A refused 101 leaves 70 visible. Earlier samples retain 25. |
| APC control and P01 routing | surfaces maps a fixture MIDI pad press to port 1. A browser peer competes from the same revision. The first request applies, the second is stale. The D05 RGB projection changes only after the cut. |
| Held action and detach | Key 60 attacks on port 0. Switching the patch emits nothing. Recapture as 65 fails. Unavailable delivery retains 60. Retry sends its release through current port 1 before detach. Old work resolves offline after reattachment. A fresh sequence starts at one. |
| Recovery | Panic clears a queued Return despite a full edit queue. Control repair still applies. Fresh music stays blocked until acknowledgement and explicit Resume. |
| Startup | A minimal BIOS picture is returned once after local use. All subsequent access through the guard fails. Runtime uses separate storage. |

The examples assume serialized delivery, one distinguishable performance key and a dedicated output with room for its release. MIDI destination memory would break the cable rule. The original receiver may still sound. The external silence flag models an adapter request. No physical acknowledgement, output cancellation or boot device teardown is tested.

Tracks and Rhythm share frame ordering and applied edit visibility. A jump tests only its landing. By inspection the transport must preserve committed releases and tails on Stop, skip literal events outside the landing and retain independent synth ownership. These probes omit transport playback, actual Circuit import, display scrolling and V08. Browser and APC roles use local endpoint fixtures. HID, P85, OLED, remote authentication and wire decoding remain adapter concerns.

## 4. Planner uniformity

fits checks the same memory, FIFO depth, response capacity and inclusive step budget for the two domains. A two-slot route batch at 300 cycles per step fits 600 and needs two receipts. A one-slot range change at 450 fits 600. Tests reject a second range slot, a missing response and 449 cycles. These are arithmetic fixtures. The 256-byte cap covers the domain alone. Charge peers, endpoint windows, response storage, cleanup and projection separately. Freeze ingress for each cut, step the admitted count and consume receipts before publishing one coherent picture. Keep endpoints and peers alive through retirement. D06 service bounds need linked target evidence.

## 5. Unused cost

The host Level is two bytes and performs a direct bounded write without a revision or queue. One Held key uses two bytes. Board uses 80 bytes, Editor 48 and each Peer 24. A two-pixel lamp array adds six bytes. The local sample path never enters the reducer. Each queued edit stores one request and checks session liveness on submission and dispatch. A valid reducer works on a small candidate copy. Headless mode omits lamp storage and painting. Sizes are host observations. Replay on PC and WASM before publication and qualify device costs separately.
