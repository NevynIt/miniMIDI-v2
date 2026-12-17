# Patchbay

**Owned state.** Typed public ports, active connections, endpoint generations, ordered chains and delayed Return pairs.

| Assignment | Initial scope |
| --- | --- |
| Writable directory | `firmware/modules/patchbay/` |
| Placement | Base, optional Processing · service |
| Control | Bind ports, enable or disable routes, order inserts and create Returns. |
| Inputs | Published MIDI and audio ports, endpoint changes and explicit wiring edits. |
| Outputs | Current connections for MIDI delivery and audio rendering, plus the applied wiring or an edit rejection. |

## First implementation

Follow the [Patchbay brief](../../../labs/patchbay/BRIEF.md). Test MIDI routing and audio connections with the same [typed port model](../../../labs/orchestration/GRAPH.md#read-the-ports). The Audio Graph schedules audio work. Programs or native processors own the effects and any conversion between types. A route edit generates no MIDI.

## Acceptance fixture

Run the [three cable cases](../../../labs/orchestration/GRAPH.md#change-a-cable-while-a-chord-rings). Compare a still-connected transpose filter with a cable pulled before Note Off or pedal-up. Verify zero MIDI on edits and no replay on reconnection. Test physical device removal separately, including late data from a retired attachment.

Use [one instrument on two pages](../../../labs/patchbay/SCOPE.md#two-pages-one-instrument). Check one source effect before the split, a [unity-gain sum](../../../labs/patchbay/SCOPE.md#hear-the-room-in-both-places-the-echo-only-on-usb) before the sink effect and an explicit one-tick Return. Swap compatible instruments while preserving the slot's wiring and attached effects.

Run the [left and right channel checks](../../../labs/patchbay/SCOPE.md#wire-the-left-and-right-sides). One audio connection carries exactly one mono channel. Verify independent stereo wiring, deliberate splits and merges, and silence on an unpatched monitor.

Check [live edits](../../../labs/patchbay/SCOPE.md#change-the-wiring-live) at the next local tick. Swap two cables together, retain a cable on a silent published output and verify a hard cut with no automatic fade. The simple audio matrix has one channel per slot. Configure multichannel instruments in the browser.

Run the [feedback rehearsal](../../../labs/patchbay/SCOPE.md#make-the-loop-visible). The cable closing a same-tick loop adds one tick. Remove that automatic delay and its contents when the loop opens. An explicit Return left in place keeps its delay and contents. Distinguish an active delayed cable from a [pending external route](../../../labs/patchbay/SCOPE.md#move-to-an-unplugged-synth) in surface readback. Test two hardware slots drawing on [one running kit](../../../labs/patchbay/SCOPE.md#one-channel-on-the-hardware).

Run the [Panic rehearsal](../../../labs/patchbay/SCOPE.md#recover-from-feedback) under load. Flush musical MIDI and audio in the Patchbay, including automatic delays and explicit Returns. Discard new musical traffic until Resume. Keep wiring edits, surface feedback, silence requests and Resume available. Verify that neither an edit nor a device reconnection can substitute for Resume.

## Related sequences

- [01 · APC controls routes and synths](../../../docs/firmware-atlas.html#apc-base/sequence)
- [02 · APC plugged into Processing](../../../docs/firmware-atlas.html#apc-processing/sequence)
- [03 · DIN piano, sustain and Base synth](../../../docs/firmware-atlas.html#piano-sustain/sequence)
- [04 · Two independent key-light views](../../../docs/firmware-atlas.html#key-lights/sequence)
- [05 · Two button banks and OLEDs](../../../docs/firmware-atlas.html#dual-panels/sequence)
- [06 · Browser reconnect and parameter edit](../../../docs/firmware-atlas.html#web-midi/sequence)
- [07 · Split and transpose MIDI to two outputs](../../../docs/firmware-atlas.html#midi-split/sequence)
- [10 · Apply a patch while a key is held](../../../docs/firmware-atlas.html#apply-patch/sequence)
- [12 · Clocked pattern playback and Stop](../../../docs/firmware-atlas.html#sequencer-clock/sequence)
- [14 · Disconnect, release and rebind](../../../docs/firmware-atlas.html#detach-cleanup/sequence)

[Module interface](../../../docs/firmware-atlas.html#module/patchbay) · [All briefs](../../module-briefs.md)
