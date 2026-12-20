# Integrating APC surfaces

The reusable unit consists of [controller.js](../web/surfaces/controller.js) and [pages.js](../web/surfaces/pages.js), two classic scripts with no browser or audio dependency. The host supplies two functions. `read()` returns the latest coherent snapshot. `dispatch(action)` issues one intent and returns false on rejection. Only readback changes musical LEDs. A host may accept a queued request, then refresh when the owner applies it.

## Attach to an APC

```js
// Load controller.js and pages.js. Supply your own device, read and dispatch.
const pages = [...ApcPages.defaults]
pages[1] = [ApcPages.steps, ApcPages.lanes]
const surface = ApcSurface.create({
  pages, read, dispatch, ports: device.ports,
  feedback: (portId, bytes) => device.receive(portId, bytes)
})
const receive = ({detail: {portId, bytes, time}}) => surface.input(portId, bytes, time)
device.addEventListener("midioutput", receive)
// On a new state message or playhead update call surface.refresh().
// When detaching, remove the listener before clearing the old LEDs.
function detach() {
  device.removeEventListener("midioutput", receive)
  surface.dispose()
}
```

- Ports are `{keybed, panel, feedback}`. Preserve the exact IDs. Defaults are 0, 1, 1. Timestamps are epoch milliseconds, computed from the browser time origin plus a monotonic offset. [midi.js](../web/surfaces/midi.js) binds two selected Web MIDI inputs and one output. Supply already authorized access. See the [demo wiring](../web/surfaces/demo.js) for explicit device changes, loss and cancellation.
- A device emits three-byte messages on channel 1, with notes on 0x90, releases on 0x80 or zero-velocity 0x90 and CC on 0xb0. Panel pad notes run from 32–39 at the top to 0–7 at the bottom. Track notes are 64–71, scene notes 82–86, Shift 98, Play 91, Stop 81 and Record 93. CC 48–55 are relative encoders. Keybed CC64 stays musical.
- `refresh(true)` sends all 55 LED messages. Subsequent `refresh()` calls send differences. They never replay a musical action. `rebind(ports)` releases old keys and clears old lights before a redraw. Route both old and new feedback IDs until this returns. `release()` cancels unfinished presses and releases played keys and pedal. Run it before synthesizing releases on window blur. Call `cancelPad(note)` before a cancelled pointer's release to suppress its tap.
- `select(i)` switches slots. `select(i,true)` cycles a factory list just like Shift + scene. `replace(i,factory)` installs a new page in place. `transport(op)` uses the selected track. `view()` exposes the last drawing. Optional `change(view)` receives updates. [labels.js](../web/surfaces/labels.js) is a presentation layer specific to R09's open shadow tree.
- The controller pairs press and release despite page changes. A held key continues sounding until released. A captured step-entry key stays out of the musical path, including its release. A half-completed step tap is discarded on a page switch. A page may retain local choices while inactive. Replacing it creates a fresh instance.

## Optional Files overlay

The [R66 workbench](../r66/README.md) loads [files.js](../web/surfaces/files.js) before creating the session. Passing `files: session.files` to `ApcSurface.create` enables Shift + Track 8 ahead of page dispatch. Hosts without that adapter retain the five slots and their existing bindings. `toggleFiles()` returns to the same layout. The selected music page keeps its local state.

Use `release()` on lost input, before synthesizing releases. `release(false)` cancels pending gestures but retains the directory while focus moves to an adjacent UI control. For a cancelled pointer, call `cancelPad(note)` before forwarding the resulting note-off. The browser demo also handles Tab leaving a held confirmation inside the shadow root. See [the replay](../web/surfaces/r66.json) for the packet and LED contract.

## Write a page

A factory returns a title and a drawing function. Pads are in reading order. Cells can omit controls. A press can return a release callback that receives a cancellation flag. The following page turns the top-left pad into a tempo control.

```js
function tempoPage() {
  return {
    title: "Tempo",
    draw({state, shift, send}) {
      const bpm = Math.min(300, Math.max(20, state.bpm + (shift ? -1 : 1)))
      return { pads: [{
        label: String(state.bpm), color: 32, mode: 0x96,
        press: () => send({type: "tempo", bpm}, bpm + " BPM")
      }] }
    }
  }
}
surface.replace(4, tempoPage)
surface.select(4)
```

The example targets the pure controller. A host which also uses the demo's teaching sidebar supplies `lead, sub, help, hint, heading, info` for it. Factories receive `state, shift, track, focus(track), send(action, label)`. Drawing runs frequently and must not issue commands. Optional `capture(pitch, velocity)` returns true to own a key. Other controls use `tracks[i] = {label, lit, press}` and `knobs[i] = {label, value, turn(delta)}`. LED modes are mk2 status bytes and colors are palette indices.

## Host contract

All indices are zero-based. The [local session adapter](../web/surfaces/session.js) shows a complete example. A surface host only has to implement the actions its pages use.

| Snapshot field | Meaning |
|---|---|
| `playing, panic, bpm, bar, step, recorder` | Boolean transport flags, integer BPM, playback position and recording track. Recorder −1 means off. |
| `inputs, outputs, routes[row][col]` | 10 source and 8 sink labels. Route values are 0 off, 1 live, 2 delayed, 3 pending, 4 submitted until the next block. Null disables a pair. Optional `online` controls the demo Out. |
| `tracks[0..7]` | Each has name, optional defaultPitch, slot, pending (negative means no queued slot), step, mute, swing, transpose, slots[8] with note counts, steps[16] and takes[16] with recorded attack counts. |
| `steps[i]` | Null or `{id,pitch,velocity,gate,chance,count}`. Gate is percent of a sixteenth, chance percent, count is the chord size. |
| `strips[0..7]` | Each has name, level, pan, mute, routes, available and peak (0–32768). Optional empty and canMute. Bits 1, 2, 4, 8 select L, R, X, Y. Masks for five channels, X, Y, Main are 15, 11, 3 and 0 respectively. |

| Action type | Fields |
|---|---|
| `midi` | `portId, bytes, time`. Synthesized releases may omit time. |
| `route`, `online` | `row, col, on` for a connection, `on` for simulated availability. |
| `strip` | `index, level, pan, mute, routes`. |
| `transport` | `track, op`. Operations are play, stop, record, undo, panic and resume. |
| `launch`, `tempo` | `track, slot` with track −1 for scene. Tempo takes `bpm`. |
| `mix` | `track, mute, swing, transpose`. |
| `step` | `track, slot, step, id, pitch, velocity, gate, chance`. ID 0 means insert. Pitch −1 means erase. The owner checks both the slot and the current gate ID. |

## To Virtual Rig

The optional [bridge.js](../web/surfaces/bridge.js) translates the APIs inspected in the Virtual Rig checkout on 19 December. It has no imports. Keep your single score owner, audio clock, worker and player IDs. Do not copy `stock.js`, `session.js` or the demo music into the rig.

1. In the sequencer tab call `ApcBridge.scoreView(S)` on a full snapshot from the stock `run("state", 1)` API. Send the normalized view after edits and playhead changes. On a structured action from a trusted surface, flush to the current frame and call `ApcBridge.scoreCommands(S, action)` against fresh state. Reject null. Execute each argument array via `send(...args)`, checking Applied or Queued before the next, then refresh. A step edit retains microtiming, channel, source, repeats, every and unchanged fractional gate length. The view handles the rig's Kick-first track order.
2. On the wiring owner combine `ApcBridge.rigView(rig, scoreView, model, peaks)` with `ApcBridge.rigDispatch(rig, action, emit, toScore)`. Here `model` is the namespace from your `web/model.js`. `emit` accepts the existing APC peer's messages and `toScore` forwards a structured action to step 1. Wait for the first score view before enabling the sequencing layouts. Disable them on score loss. Keep edits serialized with their readback, particularly relative knob turns and toggles. A worker can host the controller directly and relay only MIDI and view updates. Do not post the callback functions in the drawing across a port.
3. In surface mode bypass `configureAPC`'s old drum mapping, default pad paint and old transport LED writes. Pass the original port IDs to the controller. Only unclaimed keybed MIDI reaches the existing `apc` message with input 0. Keep the rig's route-cut release behavior. Its five player columns, keybed capture, returns X/Y and master are distinct from the example's patch. Unsupported pairs and master mute are disabled.
4. To reproduce the compatibility check from this lab run `make check-surfaces RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web`. It loads that worker in Node with test ports, uses the native Sequencer command parser, and supplies the score relay in-process. On an initially empty score, scene button 2 then pad note 24 writes a kick at step 1. Scene button 4 then note 16 sets the first strip to 50. See [the executable example](../tests/bridge.cjs). No other checkout is required by the ordinary checks.

## Consumer verification

Virtual Rig committed the page integration at `92e526d28ec7fd70ccd8e88c64ccc464bbc8e6e2` on `labs/virtual-rig`. Its `web/controller.js` owns the extra Play mode. Its `web/rig.js`, `web/session.js` and `src/score.js` coordinate the score tab and the worker. The rig's copies of pages, labels and bridge match this handoff. This lab's controller additionally passes the keybed port ID with the host's MIDI action. The receiver already has its port mapping.

Run `node tests/rig-browser.cjs` while the Rig workbench is available on port 8106. This [browser check](../tests/rig-browser.cjs) opens four tabs in an isolated profile, with audio directed to a silent browser sink. It passed with both the Rig's committed scripts and this lab's current scripts substituted in a fresh test browser. It verified a cable edit arriving in Patchbay, holding step 2 and playing Q writing C4 into the Sequencer, and a reverse edit clearing the Lanes LED. No musical key or drum event leaked from those gestures. A slot change, stereo activity, fader change, send change and Stop reached the other tabs. No Rig files are changed by either test.
