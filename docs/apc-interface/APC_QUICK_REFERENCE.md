# APC Interface Summary: Quick Reference

## What is APC?

**APC** = Application Programming Interface for the Akai APC Key 25 mk2 controller. It's the bridge between hardware gestures and the miniMIDI engine.

The user touches a pad → firmware interprets it → browser page renders response → LED lights up. All the layers sync via MIDI and snapshots.

---

## Five-Layer Stack (Bottom to Top)

```
┌─────────────────────────────────────────┐
│ Layer 5: Engine (C++ firmware)          │  Authoritative state
│ Sequencer, Patchbay, Session            │  (patterns, routes, mix)
└─────────────────────────────────────────┘
              ↑ State snapshots
              ↓ Typed commands
┌─────────────────────────────────────────┐
│ Layer 4: Bridge (JavaScript adapter)    │  Translation layer
│ Converts actions → engine API calls      │  (scoreCommands, rigDispatch)
└─────────────────────────────────────────┘
              ↑ State snapshots
              ↓ Structured actions
┌─────────────────────────────────────────┐
│ Layer 3: Browser Controller (JS)        │  State machine
│ Pages, gestures, LED rendering          │  (5 pages + file browser)
└─────────────────────────────────────────┘
              ↑ LED feedback
              ↓ Panel MIDI
┌─────────────────────────────────────────┐
│ Layer 2: Firmware APC Module (C++)      │  Surface interpreter
│ MIDI input/output, page config          │  (gesture normalization)
└─────────────────────────────────────────┘
              ↑ LED bytes
              ↓ Panel bytes
┌─────────────────────────────────────────┐
│ Layer 1: Hardware (APC Key 25 mk2)      │  Physical device
│ 40 pads, 8 knobs, MIDI IN/OUT           │  (stateless I/O)
└─────────────────────────────────────────┘
```

---

## Key Concepts

### 1. Pages
A **page** is a UI context. Five pages available:
- **Patchbay**: Route audio (sources → destinations)
- **Steps**: Edit individual notes in a pattern
- **Patterns**: Launch clips/patterns from 8 tracks
- **Mixer**: Control strip levels, pan, mute
- **Sends**: Assign effects sends per track

Each page is stateless. Pages compute their view fresh from engine state every render.

### 2. Gestures & Actions
- **Gesture**: Raw input (pad press, knob turn)
- **Action**: Structured intent sent to engine
  ```
  { type: "step", track: 0, slot: 1, pitch: 60, velocity: 100 }
  { type: "route", row: 2, col: 5, on: true }
  { type: "transport", op: "play" }
  ```

### 3. LED Feedback Loop
- Hardware pads send MIDI IN (panel gestures)
- Browser renders view (which pads should be lit, what colors)
- Firmware sends MIDI OUT (LED feedback, separate stream)
- Deduplication prevents redundant MIDI: only changed LEDs are sent

### 4. Owned State

| Data | Where | Why |
|------|-------|-----|
| APC model, page config | Firmware | Hardware-specific |
| Page selection, track focus | Browser | UI state |
| Patterns, routes, mix levels | Engine | Authoritative truth |
| Gesture in-flight (pad held) | Page instance | Temporary |

---

## How It Works: Pad Press Example

**Scenario:** User taps pad 10 (Mixer, Strip 2 volume level set to 75)

```
1. HARDWARE:
   Sends: [0x90, 10, 100]  (Note On, pad 10, velocity 100)
   
2. FIRMWARE (apc_surface):
   Receives MIDI on panel input
   Maps pad 10 → volume action on track 2
   Sends typed edit to Session module
   
3. ENGINE (Sequencer/Patchbay):
   Processes command: "set strip 2 level to 75"
   Updates state
   Emits snapshot with new level
   
4. BRIDGE:
   Receives snapshot
   Transforms to page-friendly view
   
5. BROWSER CONTROLLER:
   Calls page.draw(ctx) with new snapshot
   Mixer page computes colors:
     - Strip 2 is now at 75 → pad should be GREEN + FULL brightness
   Encodes into LED MIDI:
   
6. FIRMWARE (apc_surface):
   Sends LED feedback: [0x96, 10, 28]  (Full brightness, pad 10, green)
   
7. HARDWARE:
   Pad 10 lights up GREEN immediately
   User sees response ~40ms later (next refresh)
```

**Key insight:** Every step is independent. No state is assumed. Browser reads fresh snapshot from engine. Engine doesn't know about browser. Firmware doesn't know page names. Each layer is data-driven and composable.

---

## Common Patterns

### Pattern 1: Page Factory
```javascript
function myPage() {
  // Temporary state local to this page instance
  let someSelection = -1;
  
  return {
    title: "My Page",
    draw(ctx) {
      // Recompute everything from ctx.state
      return { pads: [...], tracks: [...], knobs: [...] };
    }
  };
}
```

### Pattern 2: Context Handoff
```javascript
draw(ctx) {
  const { state, track, shift, send, focus } = ctx;
  
  return {
    pads: state.items.map((item, i) =>
      pad(item.name, item.selected, () =>
        send({ type: "selectItem", id: item.id }, item.name)
      )
    )
  };
}
```

### Pattern 3: Gesture Ownership
Controller manages a `held` map so file browser can capture pads without page interference.

### Pattern 4: LED Deduplication
Only send LED changes if the pad state actually changed.

### Pattern 5: Revision Tracking
Engine includes revision number in snapshots. Browser only renders feedback for matching revision.

---

## Integration Checklist

### To Add a New Page

```javascript
// 1. Create the page factory (pages.js)
function myPage() {
  return {
    title: "My Page",
    draw(ctx) { /* ... */ }
  };
}

// 2. Register it
const pages = [..., myPage];

// 3. Add bridge handler
function dispatch(action) {
  if (action.type === "myAction") {
    emit({ type: "engineCommand", ... });
    return true;
  }
  return false;
}
```

### To Add a New Engine Module

```cpp
// 1. Define owned state (struct MyModule { ... })

// 2. Implement config and query interfaces

// 3. Emit snapshots via callback

// 4. Register with bridge (JavaScript)
```

---

## Persistence & Synchronization

### How State Persists
- Engine modules maintain persistent state in firmware memory
- Browser pages are **stateless** (computed fresh each render)
- File browser is the exception: it caches file listings locally

### How Synchronization Works
1. **User gesture** → Panel MIDI IN
2. **Firmware** interprets gesture, sends typed command to engine
3. **Engine** processes, emits **snapshot**
4. **Bridge** reads snapshot, transforms for pages
5. **Page** renders view
6. **Controller** encodes to LED feedback MIDI OUT
7. **Hardware** lights up

**Latency:** ~40–100ms from gesture to visual feedback (one refresh cycle + engine processing + MIDI round-trip)

---

## Debugging

### Real-Time Inspection

```javascript
// What's on screen now?
view

// What does the engine know?
read()

// Which page is active?
index

// Is shift held?
shift

// What's the error message?
message
```

### Monitor MIDI

```bash
# Panel input (gestures)
$ amidi -d -p hw:APC_Key25mk2,0

# LED feedback (responses)
$ amidi -d -p hw:APC_Key25mk2,1
```

### Test a Page Offline

```javascript
const page = mixer();
const mockState = { /* ... */ };
const view = page.draw({
  state: mockState,
  track: 0,
  shift: false,
  send: (action) => console.log("Would send:", action),
  focus: (t) => console.log("Focus:", t)
});
console.table(view.pads);
```

---

## Why This Design?

### Problem: UI ↔ Audio Timing Conflicts
- Real-time audio can't wait for browser redraws
- Browser can't block audio

**Solution:** Decouple layers completely. Engine never waits for UI. UI reads snapshots asynchronously.

### Problem: Multiple UIs (Hardware + Web)
- Hardware APC surface and web browser both control the engine
- Both need to see the same state

**Solution:** Engine is the source of truth. Both UIs read snapshots. Both UIs send commands via the same bridge.

### Problem: Page State Explosion
- Each page needs its own state (what's selected, panning on/off, etc.)
- Switching pages should be instant

**Solution:** Pages are stateless factories. Only temporary gesture state is kept (like "shift held?"). Everything else comes from the engine.

### Problem: LED Bandwidth
- 40 pads × 60 Hz = 2,400 updates per second
- Hardware can't keep up

**Solution:** Deduplication. Only send LEDs that changed. Browser caches last state.

---

## File Map

| File | Purpose | Layer |
|------|---------|-------|
| `firmware/modules/apc_surface/` | Firmware APC module | 2 |
| `labs/apc-emulator/web/surfaces/controller.js` | Page state machine | 3 |
| `labs/apc-emulator/web/surfaces/pages.js` | Page factories | 3 |
| `labs/apc-emulator/web/surfaces/bridge.js` | Action translator | 4 |
| `labs/sequencer/src/lab.cpp` | Sequencer engine | 5 |
| `labs/patchbay/src/engine.cpp` | Patchbay/mixer engine | 5 |

---

## Shared Language (Glossary)

| Term | Definition |
|------|-----------|
| **Page** | UI context (Mixer, Patterns, etc.) Stateless; computed fresh each render. |
| **Surface** | The APC hardware. 40 pads, 8 knobs, 1 panel input, 1 LED output. |
| **Gesture** | Raw panel input (pad press, knob turn). |
| **Action** | Structured intent (e.g., `{type:"launch",track:0,slot:1}`). |
| **Snapshot** | Serialized engine state passed to browser. Read-only. |
| **LED Feedback** | Separate MIDI output stream encoding rendered pad state. |
| **Bridge** | Adaptation layer translating actions to engine API calls. |
| **Owned State** | Data a module controls and is responsible for (APC module owns page config). |
| **Revision** | Unique ID on edits for acknowledgment tracking. |

---

## Related Documents

- **[APC_INTERFACE_GUIDE.md](./APC_INTERFACE_GUIDE.md)** – Full architecture deep-dive
- **[APC_CODE_EXAMPLES.md](./APC_CODE_EXAMPLES.md)** – Concrete code for each layer
- [mattpocock/skills](https://github.com/mattpocock/skills) – Engineering patterns these docs follow
- [miniMIDI labs/apc-emulator](../labs/apc-emulator/) – Working reference implementation
- [Session handoff protocol](../labs/orchestration/PLAY.md) – How APC syncs with engine

---

## Questions?

If something isn't clear, check:
1. **Quick recap?** → This document
2. **How do pages work?** → APC_CODE_EXAMPLES.md → Layer 3
3. **Full architecture?** → APC_INTERFACE_GUIDE.md
4. **Real code?** → labs/apc-emulator/web/ and firmware/modules/apc_surface/
5. **Patterns?** → mattpocock/skills

Good luck! 🎹
