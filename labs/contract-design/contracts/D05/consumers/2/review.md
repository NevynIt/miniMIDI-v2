# HAL consumer review · pass two

**Approve.** All five families composed through the public headers. No shared change requested.

## 1. Independent extension

A gate glitch recorder helps diagnose triggers too short to survive a final-state display. In support.hpp pulse checks both offsets and reserves two edges on an empty dedicated endpoint. A reversed pair fails without mutation. Retrying at frame 9 for both transitions succeeds. A third edge returns busy. draw puts rising and falling marks on separate rows. Both byte 1 and byte 6 equal 64 in a padded mono tile. The padding stays zero. Output borrows all ten bytes until collection. This records presence per edge type within one block, without estimating subframe duration.

## 2. Remove the examples

CHECKS.md compiles the header in isolation with only the pinned D01 and D04R dependencies. D02 is added afterwards for the client's MIDI and gate sessions using the draft README pin. The header's ownership comments and the separate family descriptions were sufficient to wire the example. The trigger policy, gain, display geometry and resource assumptions live in the consumer.

## 3. Coverage

The following cases ran in examples.cpp. Identifiers refer to the draft HAL inventory groups. Each test samples the group's interface.

| Family | Evidence and limits |
|---|---|
| Communication H09, H24–25 and related streams | D02 forwards a scheduled attack and release through a detachable endpoint. One RX/TX window with two of 51 events. Old session access fails. Byte streams and transport framing inspected only. |
| Audio H13–20 | Disjoint D01 capture and playback tracks. Capture hidden until complete. One 32-frame job halves 1200 to 600 at frame 9. Future output borrowed at lead one refuses edits. No clock drift model. |
| Controls H04–06, H30–34 and related inputs | Gate ties survive. Normalized axis rejects 65536 and accepts 65535. Calibration and physical debounce remain adapter work. |
| Pixels H45–48, H51–52 | Direct mono rendering plus Output. Column 32 rejected. RGB packing and panel refresh inspected only. |
| Storage H28–29, H35–40 | One typed 2048-byte read at byte offset 2048. Odd offset rejected. Pending and busy observed. A stale echo cannot finish a replacement. A two-byte completion posts failure without exposing a prefix. A full retry publishes 42 at both ends. Confirmed removal drains through fail and poll. |

For Tracks and Rhythm scene changes the application can keep the sounding page in separate pinned storage while preparing the next. The probe checks a one-page burst limit, pending at a possible switch, busy even after finish until poll, and full-range publication. Wait for readiness before switching or use separate silence on a missed cue. End all readers before resubmission. Retire a removed generation before binding another. This is a shared lifetime policy by inspection. Full scene playback, real lead margins and V08 remain unverified.

## 4. Planner uniformity

reserve charges payload plus Lane size against 4096 bytes and claims one exclusive channel bit for each simultaneous binding. The same template rejects one block of lead against a two-block requirement for PCM, admits two, rejects the tile on the occupied channel and admits it on a second at lead one. These are fixture inputs. The typed page and immutable output have separate backing arrays pinned beyond terminal collection. Scratch, alignment padding, audio tracks, endpoint state and stack need separate allocation. A real plan must also qualify core, bus, IRQ, staging, accessibility, contention and wire deadlines.

## 5. Unused cost

The audio job accepts only two PCM and two MIDI references. It performs 32 sample operations and at most 51 forwards with no storage queries. Storage adds a 56-byte host lane beside the 2048-byte page plus owner tickets and scratch. One submit, one start, one finish and one terminal poll suffice for success. The pending probe is diagnostic. The simulated adapter writes 1024 samples in one fixture loop after PB. No per-cell owner calls or payload copies through the queue occur. The tile occupies 10 bytes and one versus two control entries cost 16 versus 28 bytes. No pixel or control storage is mandatory for audio alone.

Serialization demonstrates ordering only. DMA progress, cache visibility, IRQ synchronization, latency and bandwidth require target evidence. Qualify physical adapters separately.

## Playback and revised ownership

The v2 clarification matches the original client's use of one attach generation for both MIDI directions. The original probes passed unchanged. In listen.cpp the owner constructs a lane over a live local page before rendering any audio. The first two beats use only the independent bass while the request is outstanding. A simulated adapter then retires once. Only successful collection exposes the full 1024-sample table to the high part. On short read or confirmed removal the pointer stays null. The display names the simulated cause because both failures return the same terminal status.

Chromium and the native shared library produced byte-identical float PCM in all three modes. Short read and removal sounded the same by digital comparison. The first half matched across all modes, and both later beats differed after successful publication. The preview uses 96000 floats in WASM plus one Web Audio copy. Neither buffer is a HAL requirement. The preview demonstrates readiness policy with synthetic timing. Real lead, speaker output and full V08 scene replay remain unqualified.
