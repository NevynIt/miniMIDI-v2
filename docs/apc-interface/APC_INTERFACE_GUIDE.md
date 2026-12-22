# APC Interface Architecture Guide

## Glossary: miniMIDI Shared Language

| Term | Definition |
|------|-----------|
| **Page** | A distinct UI context (Mixer, Patchbay, Patterns, Steps, Lanes, Sends) with independent state rendering. Only temporary selections and gestures live here; all persistent data lives in the host/engine. |
| **Surface** | The APC Key 25 mk2 controller hardware. 40 pads, 8 track buttons, 5 page select buttons, 8 knobs, 1 panic button. 1 keybed port, 1 panel MIDI port, 1 LED feedback port. |
| **Controller** | Host-side JavaScript object that bridges panel gestures to pages and dispatches actions to the engine. Owns the page state machine, gesture capture, and LED refresh loop. |
| **Bridge** | Adaptation layer between the controller's abstract action protocol and backend engines (Sequencer, Patchbay, etc). Translates generic actions into engine-specific commands. |
| **LED Feedback** | Distinct MIDI output stream (separate from panel input) that encodes rendered pad state into Note On messages sent to the APC hardware. Each pad gets a color (0–63) and mode (dim, medium, full, pulse, blink). |
| **Gesture** | A panel interaction: pad press/release, knob turn, button press. Captured by the page's `draw()` callback and optionally owned by a file browser or other overlay. |
| **Action** | Structured intent from the page (e.g., `{ type: "launch", track: 0, slot: 1 }`). Dispatched to the engine. If the engine rejects it, the pad flashes red. |
| **Owned State** | Persistent data the APC surface module controls (APC configuration, model, knob map, page state). Lives in firmware; the browser provides read-only *views* of engine state. |

---

## Architecture: Five Layers

```
┌─────────────────────────────────────────────────────────┐
│ Hardware Layer: APC Key 25 mk2                          │
│ - 40 pads (8×5), 8 track buttons, 5 page buttons        │
│ - 1 keybed, 1 panel MIDI IN, 1 LED feedback OUT         │
└─────────────────────────────────────────────────────────┘
              ↓                              ↑
              │                              │
         MIDI IN                        LED FEEDBACK
         (Patchbay)                     (Patchbay)
              │                              │
              ↓                              ↑
┌─────────────────────────────────────────────────────────┐
│ Firmware: apc_surface module                            │
│ - Interprets panel gestures via MIDI input              │
│ - Owns APC configuration, model, LED state              │
│ - Sends CCs or typed edits to Session module            │
│ - Encodes feedback into LED MIDI                        │
└─────────────────────────────────────────────────────────┘
              ↓                              ↑
         Patchbay                      Patchbay
      (panel MIDI)                  (LED feedback)
              │                              │
              ↓                              ↑
┌─────────────────────────────────────────────────────────┐
│ Browser Host: controller.js                             │
│ - Receives panel gestures from MIDI                     │
│ - Maintains page state machine (5 pages + file browser) │
│ - Calls page.draw(ctx) to render pads                   │
│ - Dispatches actions to bridge                          │
│ - Encodes rendered state into LED feedback              │
└─────────────────────────────────────────────────────────┘
              ↓                              ↑
       Structured Actions          Engine State
       (dispatch)                   (read)
              │                              │
              ↓                              ↑
┌─────────────────────────────────────────────────────────┐
│ Bridge: bridge.js (Optional Adaptation)                 │
│ - Maps controller actions to backend commands           │
│ - scoreCommands: Sequencer v1 protocol (put, edit, etc) │
│ - rigDispatch: Patchbay/mixer (channel, master, etc)    │
│ - Reads full engine state (snapshots)                   │
└─────────────────────────────────────────────────────────┘
              ↓                              ↑
        Typed Commands              Full State
       (emit)                      (snapshots)
              │                              │
              ↓                              ↑
┌─────────────────────────────────────────────────────────┐
│ Engine: Sequencer, Patchbay, etc (C++)                  │
│ - Authoritative state: patterns, strips, routes, timing │
│ - Processes typed commands                              │
│ - Emits snapshots on state changes                      │
│ - Independent of UI (web or hardware panel)             │
└─────────────────────────────────────────────────────────┘
```

---

## Layer Details

### 1. Hardware Layer: APC Key 25 mk2

**Physical interface** with MIDI IN and LED feedback OUT.

```
┌──────────────────────────────────────────┐
│  5 PAGE SELECT (82–86)                   │
├──────────────────────────────────────────┤
│  PADS (0–39, indexed row-major)          │ 40 pads
│  8 columns × 5 rows                      │ (notes 0–39)
│                                          │
│  TRACK BUTTONS (64–71)                   │ 8 tracks
│  SHIFT (98)  SELECT (86)                 │ Control
│  PANIC (81)  RESUME (91)  RECORD (93)    │ Transport
└──────────────────────────────────────────┘
  K1–K8 KNOBS (48–55 CC)
```

- **Keybed**: Channel 1, any note (0–127), velocity 1–127
- **Panel**: Channel 2, `Note On` (0x90) or `CC` (0xb0)
- **LED Feedback**: `Note On` with status byte 0x9X (brightness mode) → `[0x9d, note, 0–63 color]`

---

### 2. Firmware: `apc_surface` Module

**Owned state:** APC model, knob map, local page state, last rendered LED state.

**Interface:**

```cpp
struct Surface {
  void configure(model, panelIn, feedbackOut);
  void refresh();  // Render LED feedback
};
```

**Data flow:**

1. Receives MIDI panel gestures from the **Patchbay** (a routing matrix, not USB)
2. Interprets gestures according to **active page configuration**
3. Sends typed edits or CCs to the **Session module** (which owns game state: synth config, routes, etc.)
4. Encodes **acknowledged state** (what Session returned) into LED feedback MIDI
5. Sends LED feedback through **Patchbay** back to the hardware

**Key behavior:**

- Owns page selection but not page content (that's the browser's job)
- LED feedback is *separate* from panel input (two independent MIDI flows)
- Handles Panic, Learn, and manual recalls (session handoff protocol)
- Rejects stale edits via revision tracking

---

### 3. Browser Host: `controller.js`

**The page state machine.** Owns the lifecycle of 5 pages + an optional file browser overlay.

**Core class:**

```javascript
function create({
  pages,                // array of page factories
  read,                 // fn() → engine state snapshot
  dispatch,             // fn(action) → boolean (accepted?)
  feedback,             // fn(port, bytes) → send MIDI
  files,                // optional file browser
  ports = { keybed: 0, panel: 1, feedback: 1 }
}) {
  // Returns:
  return {
    refresh(force),     // re-render all pads and return view
    select(i, cycle),   // switch to page i (or cycle variants)
    replace(i, factory),// hot-replace a page factory
    keyboard(bytes),    // route keybed Note/CC
    panel(bytes),       // route panel Note/CC
    transport(op),      // "play", "stop", "record", "panic", "resume"
    toggleFiles(),      // open/close file browser if available
  };
}
```

**Data flow:**

1. **Input**: Panel MIDI bytes from hardware (via Patchbay or USB)
   - `keyboard([status, pitch, velocity], time)` → passes through or captures if page claims it
   - `panel([status, note, value])` → pad press, knob turn, control

2. **Render** (on each gesture or timer):
   ```javascript
   view = draw();  // calls page.draw({ state, track, shift, send, focus })
   ```

3. **Page factory contract** (`pages.js`):
   ```javascript
   {
     title: "Mixer",
     draw(ctx) {
       const { state, track, shift, send, focus } = ctx;
       return {
         pads: [ /* 40 pad objects */ ],
         tracks: [ /* 8 track buttons */ ],
         knobs: [ /* 8 knob objects */ ],
         lead: "...",      // header text
         sub: "...",       // subheader
         help: "...",      // help text
         info: [ /* strip status */ ]
       };
     }
   }
   ```

4. **Page–Controller handshake**:
   - Page calls `ctx.send(action, label)` → controller dispatches to engine
   - If engine rejects: pad flashes red
   - If accepted: LED feedback updates immediately

5. **Output**: Encodes rendered state into LED MIDI
   ```javascript
   light(note, color, mode);  // sends [mode | color, note, color]
   ```

**Key patterns:**

- **Owned state = temporary only**: selection, gesture in-flight, page index, track focus
- **Read-only snapshots**: engine state via `read()` callback
- **Stateless pages**: pages compute their view fresh every refresh
- **Gesture ownership**: file browser can claim pads and block page dispatch
- **Fallback rendering**: if `pads[i]` is undefined, renders as off

---

### 4. Bridge: `bridge.js` (Optional Adaptation Layer)

**Maps controller's abstract actions to backend engine commands.**

Two example engines:

#### `scoreView` / `scoreCommands` (Sequencer v1)

```javascript
// Convert engine snapshot to page-friendly view:
scoreView(engineSnapshot) → {
  tracks: [ { name, slot, pending, steps: [...] }, ... ],
  bpm, playing, step, bar, ...
}

// Map page actions to engine commands:
scoreCommands(engineSnapshot, action) → [
  ["put",   id, slot, at, gate, status, pitch, velocity, channel, chance, every, pass],
  ["edit",  id, slot, ...],
  ["erase", id],
  ...
]
```

#### `rigView` / `rigDispatch` (Patchbay + Mixer)

```javascript
// Merge Patchbay routes, strips, and player state:
rigView(rig, score, model, peaks) → {
  panic, routes, strips, inputs, outputs, ...
}

// Map actions to Patchbay API:
rigDispatch(rig, action, emit, toScore) {
  if (action.type === "route") emit({ type: "input", id, input });
  if (action.type === "strip") emit({ type: "channel", row, key, value });
  ...
}
```

**Key property:** Bridge never modifies state; it only *reads* snapshots and *emits* typed commands.

---

### 5. Engine: Authoritative State (C++)

**Lives in firmware.** Engine modules are independent of UI.

**Sequencer v1:**

```cpp
struct Score {
  vector<Track> tracks;      // 8 lanes
  vector<Pattern> patterns;  // slots
  vector<Row> rows;          // events
  uint32_t time[7];          // play position, tempo, recording state
};
```

**Patchbay:**

```cpp
struct Rig {
  vector<Player> players;    // synth instances
  vector<Strip> strips;      // mixer channels
  vector<Route[8]> routes;   // 5 inputs → 8 outputs matrix
  uint8_t master, capture;   // mix levels
};
```

**Session:**

```cpp
// Owns all persistent config: instrument assignments, MIDI mappings, etc.
// Can emit snapshots to multiple subscribers (APC surface, web UI, etc.)
```

---

## Persistence & State Flow

### What Lives Where?

| Data | Location | Owner | Mutable By |
|------|----------|-------|-----------|
| APC model, knob map | Firmware `apc_surface` module | Firmware config | Manual reconfigure |
| Page selection, track focus | Browser controller | Controller | Panel gestures |
| Patterns, routes, mix | Firmware `Sequencer`, `Patchbay` modules | Engine | Typed commands from APC or web UI |
| Synth config, program numbers | Firmware `Session` module | Session | Typed commands from APC or web UI |
| Temporary gesture state | Page instance (stateless render) | Page factory | Controller dispatch |
| File browser state (if active) | Browser `files` object | File browser | File editor UI |

### Synchronization Protocol

**APC surface → Engine:**

1. Panel sends MIDI gesture (pad press)
2. `apc_surface` firmware module receives it
3. Maps gesture to typed edit (e.g., `{ type: "step", track, slot, step, pitch }`)
4. Sends to `Session` module
5. `Session` applies edit to `Sequencer` / `Patchbay`
6. `Session` emits **acknowledged snapshot** back to `apc_surface`
7. `apc_surface` encodes snapshot into LED feedback MIDI
8. LED feedback sent back to hardware

**Browser → Engine (via Bridge):**

1. Page calls `ctx.send(action)`
2. Controller calls `dispatch(action)` (bridge function)
3. Bridge translates to typed commands and calls `emit({ type, ... })`
4. Engine processes command
5. Engine emits **snapshot** via callback
6. Controller calls `read()` → receives fresh snapshot
7. Controller refreshes page → renders new LED state

**Key insight:** Engine is the source of truth. UI reflects acknowledged state, never speculative.

---

## Class Patterns in miniMIDI

### 1. Page Factory Pattern

**Problem:** Pages must be stateless and re-creatable. Paging through banks requires fast switching without memory leaks.

**Solution:** Each page is a **factory function** that returns a fresh object:

```javascript
function mixer() {
  let panning = false;  // local variable (temporary state)
  return {
    title: "Mixer",
    draw(ctx) {
      // Recompute everything from ctx.state
      // panning is shared across renders for this page instance
    }
  };
}
```

**Lifetime:** Factory is called once; returned object lives until `replace(i, factory)` is called or controller is closed.

### 2. Context Object (`ctx`) Pattern

**Problem:** Page callbacks need access to controller state, action dispatch, and UI feedback without coupling to the controller.

**Solution:** Controller passes a **context bag** to `page.draw()`:

```javascript
{
  state: snapshot,     // engine state (read-only)
  track: i,            // currently focused track
  shift: boolean,      // shift key held?
  send(action, label), // dispatch action + optional label
  focus(track),        // request focus on a track
}
```

**Benefit:** Pages can't directly modify controller state; they can only send intents.

### 3. Gesture Ownership Pattern

**Problem:** File browser needs to intercept pad presses. Without ownership, both page and file browser would process the same gesture.

**Solution:** `controller.js` maintains a **held map** of gestures:

```javascript
const held = new Map();  // note → handler fn
// When a note is pressed:
if (held.has(note)) return;  // already claimed
held.set(note, pageHandler);  // claim it
// Later, when released:
held.get(note)?.(false);      // call handler with release
held.delete(note);
```

**Users:**
- Pages own pads (unless file browser is active)
- File browser can claim pads for file navigation
- Once a gesture is owned, it can't be re-claimed

### 4. LED Feedback Deduplication

**Problem:** 40 pads × 60 Hz = 2,400 LED updates/sec. Hardware can't keep up. Firmware doesn't have bandwidth.

**Solution:** Controller tracks **last rendered state** per note:

```javascript
const leds = new Map();  // note → [status, color] tuple
function light(force, note, color, status = 0x90) {
  const code = status * 128 + color;
  if (force || leds.get(note) !== code) {
    feedback(port, [status, note, color]);  // only send if changed
    leds.set(note, code);
  }
}
```

**Benefit:** Reduces MIDI bandwidth by ~95%.

### 5. Revision-Linked Acknowledgment Pattern

**Problem:** How do you know if an action succeeded? Network latency, dropped MIDI packets, stale edits.

**Solution:** Each action includes a **revision number**. Engine echoes it back in the acknowledged state:

```javascript
// APC surface sends edit with revision 42
{ type: "step", id: 7, revision: 42, pitch: 60 }

// Engine processes it, emits snapshot with revision 42
// APC surface receives acknowledgment → updates LED
```

**Benefit:** Prevents stale feedback. If revision doesn't match, ignore the acknowledgment.

---

## Integration Checklist

### To Add a New Page

1. **Define the page factory** in `pages.js`:
   ```javascript
   function myPage() {
     return {
       title: "...",
       draw(ctx) {
         const { state, track, shift, send, focus } = ctx;
         return {
           pads: [ /* 40 pads */ ],
           tracks: [ /* 8 buttons */ ],
           knobs: [ /* 8 knobs */ ],
           ...
         };
       }
     };
   }
   ```

2. **Register the factory** in the pages array:
   ```javascript
   const pages = [patch, steps, patterns, myPage];
   ```

3. **Define the bridge handler** in `bridge.js`:
   ```javascript
   function myDispatch(engine, action, emit) {
     if (action.type === "myAction") {
       emit({ type: "someCommand", ... });
       return true;  // accepted
     }
     return false;   // not handled
   }
   ```

4. **Hook up the page renderer** to map actions:
   ```javascript
   function myPage() {
     return {
       draw(ctx) {
         const { send, state } = ctx;
         return {
           pads: state.items.map((item, i) =>
             pad(item.name, item.selected, () =>
               send({ type: "myAction", id: item.id }, item.name)
             )
           ),
           ...
         };
       }
     };
   }
   ```

### To Add a New Engine Module

1. **Define owned state** in firmware (e.g., `struct MyModule { ... }`)
2. **Implement the config and query interfaces** (how Session talks to it)
3. **Emit snapshots** via callback when state changes
4. **Register with the bridge** in `bridge.js`:
   ```javascript
   function myBridge(module, action, emit) {
     if (action.type === "myType") {
       // Translate to typed command
       emit({ type: "command", ... });
       return true;
     }
     return null;  // not mine
   }
   ```

---

## Common Patterns & Gotchas

### ✓ Stateless Pages

Pages **never** store engine state. Everything is computed fresh from `ctx.state` on every render.

```javascript
// GOOD:
draw(ctx) {
  const { state } = ctx;
  const isSelected = state.tracks[track].id === ctx.track;
  return { ... };
}

// BAD:
draw(ctx) {
  if (!this.cache) this.cache = ctx.state;  // stale!
  return { ... };
}
```

### ✓ Immutable Snapshots

Engine snapshots are read-only. Pages must `send()` actions to request changes.

```javascript
// GOOD:
send({ type: "mute", track: i }, "Mute");

// BAD:
state.tracks[i].mute = true;  // doesn't sync to engine
```

### ✓ LED Feedback Timing

LED updates lag behind pad presses by one refresh cycle. Acceptable; keeps UI responsive.

```javascript
// User presses pad
// → 40ms (next refresh): pad lights up
// → ~100ms: engine acknowledges, confirms state
```

### ✗ Direct Firmware Access from Browser

Browser controller **cannot** directly access firmware state. It must use the **bridge** to request data.

```javascript
// BAD:
apcSurface.getPadState(0);

// GOOD:
read()  // returns snapshot from bridge
```

### ✗ Blocking on Engine Responses

Pages are synchronous. Never wait for engine acknowledgment inside `draw()`.

```javascript
// BAD:
draw(ctx) {
  const result = await dispatch(action);  // blocks render!
  return { ... };
}

// GOOD:
draw(ctx) {
  return {
    pads: [ pad("...", lit, () => send(action)) ]  // async OK
  };
}
```

---

## Debugging & Inspection

### View Current Page State

```javascript
// In browser console:
view  // Last render result (pads, tracks, knobs, state, ...)
```

### Monitor MIDI Traffic

```bash
# Watch panel gestures:
$ amidi -l  # list devices
$ amidi -d -p hw:APC_Surface,0  # monitor input

# Check LED feedback:
$ amidi -d -p hw:APC_Surface,1
```

### Inspect Engine Snapshots

Bridge emits full snapshots on state changes. Add logging:

```javascript
const original = bridge.read;
bridge.read = function() {
  const snap = original.call(this);
  console.log("Engine snapshot:", snap);
  return snap;
};
```

### Test Page Rendering Offline

```javascript
// Fake state for testing:
const fakeState = {
  tracks: [ ... ],
  strips: [ ... ],
  routes: [ ... ],
};

// Call page factory and render:
const page = mixer();
const view = page.draw({
  state: fakeState,
  track: 0,
  shift: false,
  send: (action) => console.log("Action:", action),
  focus: (t) => console.log("Focus:", t),
});
```

---

## References

- [APC Surface Module README](../firmware/modules/apc_surface/README.md)
- [Web MIDI Surface Module README](../firmware/modules/web_surface/README.md)
- [Sequencer Lab](../labs/sequencer/BRIEF.md)
- [Patchbay Lab](../labs/patchbay/BRIEF.md)
- [APC Emulator Web](../labs/apc-emulator/web/)
- [Session Handoff Protocol](../labs/orchestration/PLAY.md)
