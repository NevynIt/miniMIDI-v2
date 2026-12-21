# Stage • Alpha MIDI interface for R124

Use [midi.mjs](midi.mjs) from the offline page or import it directly. Run `node r116/midi.test.mjs` from Virtual Rig for the synthetic ports, fault and lamp test. No hardware needed.

After explicit permission and user selection, supply Web MIDI ports to the adapter. Restrict the picker to the intended Alpha. Choose the **native computer** Panel output (zero-based cable 1) and Keys output (2) to replay R105 on an otherwise free controller. When someone owns the APC keys, use the separate PC row (0) if routed. Do not infer identity or cable order from a port index. R105 can reject a second writer on the same logical port. Edit never sends keyboard or panel events.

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

The two logical inputs are keybed/pedal (0) and APC panel (1). The optional lamp input expects the 55 native single-note messages, including explicit dark values. R105 `64061fdd9210` paints the USB host APC and simulator. Its PC endpoint alone gives no such guarantee. Require a fresh complete lamp return on attach, or display the gap. A send proves no acceptance. Never synthesize lights from sent notes.

On a view change call `link.contacts.release()`. On page exit call `link.close()`. Both attempt only the source’s outstanding edges, sustain last. No hidden Stop, transport seek, CC123, SysEx or device command. A missing output can prevent a release. USB session retirement remains a player responsibility. Verify gate counts after a real pull. Use one browser writer per physical port. Another client can edit by revision without a MIDI writer. No automatic reclaim after loss.
