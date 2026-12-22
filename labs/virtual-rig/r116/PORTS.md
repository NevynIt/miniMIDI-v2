# Stage • Alpha MIDI interface for R124

Use [midi.mjs](midi.mjs) from the offline page or import it directly. Run `node r116/midi.test.mjs` from Virtual Rig for the synthetic ports, fault and lamp test. No hardware needed.

After explicit permission and user selection, supply Web MIDI ports to the adapter. Restrict the picker to the intended Alpha. Choose the **native computer** Panel output (zero-based cable 1) and Keys output (2) to replay R105 on an otherwise free controller. When someone owns the APC keys, use the separate PC row (0) if routed. Do not infer identity or cable order from a port index. R105 can reject a second writer on the same logical port. Edit sends no key, knob or page gestures. An optional lamp query is separate.

```js
const access = await requestPorts()
const link = await connectMidi({
  panel: access.outputs.get(panelId), keys: access.outputs.get(keysId),
  returns: access.inputs.get(lampId),
  onLamp: bytes => apc.receive(apc.ports.feedback, bytes),
  onLoss: missed => showDisconnect(missed)
})
link.contacts.input(0, [144, 62, 92])
link.contacts.input(0, [128, 62, 0])
const missed = link.close()
```

The two logical inputs are keybed/pedal (0) and APC panel (1). The optional lamp input expects the 55 native single-note messages, including explicit dark values. R105 `64061fdd9210` disables the host lamp routines and offers no PC return. Require a fresh complete lamp return on attach, or display the gap. A send proves no acceptance. Never synthesize lights from sent notes.

On a view change call `link.contacts.release()`. On page exit call `link.close()`. The contact ledger attempts only the source’s outstanding edges, sustain last. APC Live can also lift individual contacts itself on loss of focus. No hidden Stop, transport seek, CC123, SysEx or device command. A missing output can prevent a release. USB session retirement remains a player responsibility. Verify gate counts after a real pull. Use one browser writer per physical port. Another client can edit by revision without a MIDI writer. No automatic reclaim after loss.

## Control and rehearsal transport

From Virtual Rig, run `bash r116/engine.sh && node r116/play.test.mjs` with the pinned Git objects available. Set STAGE_GIT to the primary checkout if building outside a worktree. The application uses the same [Inspector](transport.mjs) on both links.

```js
const f = new Fixture(await StagePlayer(), true)
const link = f.attach()
const view = new Inspector(link)
const {strips} = await view.poll()
await view.set(2,'tone',92,strips[2].revision)
const interleaved = f.render(48) // 48 blocks, each 48 frames
view.close()
link.close()
```

For R118 firmware and an explicit choice on a compatible secure page, use `const link = await connectControls()` instead. It filters native R105 stereo USB by VID/PID CAFE/4052. Select only Alpha. Confirm hello and graph boot agree. An older image may offer MIDI alone. No arbitrary console lines, hardware service or probe controls. A graph change uses a separate graph token. A waiting vote does not change the active room. Read back the applied state. Losing the response may mean a write applied. Reconnect, read again, never replay the write.

The fixture uses the real R118 console on APC Live R101 plus R100, with R96 APC keys and pedal, a PC input and one shared APC panel. Its PC and APC rows start on Reed for the unison test. The browser mirrors the same panel in Follow. These routes, the full lamp feed, costs, votes and clock are fixture choices. Check the actual routes, authorization and available return path on device. R105 alone lacks R118 control messages. The R119 Charlie process and R117 mixer use the R120 three-block offset. No assumption of available PSRAM or physical worker timing.

## Optional R105-M1-L return for integration

The R101 host build paints APC and Sim. R105 compiles both routines out. Stock R105 and R105-M1 therefore cannot supply a native browser lamp feed. On these builds leave **Request lamp frames** off. Report absent return data separately from successful sends.

A small opt-in producer is in [native/lamps.hpp](native/lamps.hpp). Apply [native/lamps.patch](native/lamps.patch) in the private R105 source **after** the R118 fast overlay at `8a8442ca1966`. Run `bash r116/native/link.sh` from Virtual Rig to reproduce both links without touching any device. This uses the R105 toolchain and pinned local TinyUSB and PIO USB source caches. No changes to the card, USB image contents, recovery, probe or local output profile are required. The result is a link check only. Do not infer a 1 ms deadline pass.

* With a compatible build only, select Panel output 1 and Panel input 1, check **Request lamp frames** and connect. The browser issues `B0 77 tt` on native Panel cable 1. This experimental allocation uses CC119 with a rolling nonzero 7-bit tag. The device consumes the request before the musical queue. It never acquires the panel or advances an edit revision. The keyboard and ordinary encoder traffic stay separate.
* The music owner samples five lamps per block for eleven blocks. The USB owner emits the same tagged header and 55 native mk2 light packets, four packets per heartbeat at most. A busy FIFO retains its cursor. Expire at 180 ms or on loss of the PC lease. This is a progressive repaint. A page may change during the read.
* The browser accepts the current header and 55 unique addresses, waits 75 ms after a success and clears lamps on a 350 ms timeout. A source change, hidden document or lost port also clears the mirror. Leave the input dedicated to lamps. The short tag detects ordinary stale packets on an ordered link and cannot identify arbitrary traffic after wrap.
* From Virtual Rig, `make check-stage` includes [native/lamps_test.cpp](native/lamps_test.cpp) and [midi.test.mjs](midi.test.mjs). Both check dropped and partial returns. The new state occupies 244 bytes on this target. The two linked images differ by 6,476 bytes through flash end and 6,724 through BSS end because R105 copies code to RAM. The combined build leaves 153,240 bytes from BSS end to heap limit before dynamic allocations. No actual stack, CPU or USB timing measurement is implied.
