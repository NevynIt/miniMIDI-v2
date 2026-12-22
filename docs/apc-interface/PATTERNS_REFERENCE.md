# APC Interface: 5 Key Design Patterns

This document explains the five design patterns that make miniMIDI's APC interface robust, efficient, and extensible.

## Pattern 1: Page Factory

**Problem:** Pages must be stateless and re-creatable. Switching between banks (e.g., 8 tracks → another 8 tracks) should be instant without memory leaks.

**Solution:** Each page is a **factory function** that returns a fresh object with:
- Temporary local state (e.g., `panning` toggle, `selectedClip` ID)
- A stateless `draw(ctx)` method that recomputes everything from `ctx.state`

```javascript
function mixer() {
  let panning = false;  // local to this factory instance
  
  return {
    title: "Mixer",
    draw(ctx) {
      // Everything computed fresh from ctx.state
      // No dependencies on previous renders
      return { pads: [...], tracks: [...], knobs: [...] };
    }
  };
}
```

**Lifetime:**
1. Factory function called → returns page object
2. Object stored in `slots[pageIndex]`
3. `page.draw(ctx)` called every refresh (~60 Hz)
4. When switching pages: old object discarded, factory called again for new page
5. `replace(i, factory)` can hot-swap a factory without losing state

**Benefit:**
- Pages are lightweight (can have 50+ of them)
- Fast page switching (no teardown, just replace reference)
- Stateless `draw()` → predictable, testable
- Temporary state keeps UI responsive without blocking engine

**Anti-pattern:** Storing engine state in page instance

```javascript
// WRONG: Page caches engine state
draw(ctx) {
  if (!this.cache) this.cache = ctx.state;  // stale after first render!
  return { ... };
}
```

---

## Pattern 2: Context Object (`ctx`)

**Problem:** Pages need access to controller state, action dispatch, engine snapshots, and UI context. Direct coupling to controller breaks encapsulation and makes pages hard to test.

**Solution:** Controller passes a **context bag** with everything a page needs:

```javascript
interface Ctx {
  state: Snapshot;              // engine state (read-only)
  track: number;                // currently focused track
  shift: boolean;               // shift key held?
  send(action, label?): boolean;  // dispatch action + optional feedback label
  focus(track: number): void;   // request focus on a track
}
```

**Usage in pages:**

```javascript
draw(ctx) {
  const { state, track, shift, send, focus } = ctx;
  
  return {
    pads: state.tracks.map((t, i) =>
      pad(t.name, i === track, () =>
        send({ type: "selectTrack", id: i }, t.name)
      )
    ),
    knobs: state.strips.map((s, i) =>
      knob(s.name, s.level, (delta) =>
        send({ type: "setLevel", strip: i, level: s.level + delta })
      )
    )
  };
}
```

**Benefits:**
- Pages can't directly modify controller state (only via `send()`)
- Pages are agnostic to how controller works (testable in isolation)
- Easy to mock for testing:
  ```javascript
  const ctx = {
    state: mockState,
    track: 0,
    shift: false,
    send: (action) => console.log("Action:", action),
    focus: (t) => console.log("Focus:", t)
  };
  const view = page.draw(ctx);
  ```

**Anti-pattern:** Direct access to controller

```javascript
// WRONG: Page couples to controller internals
draw(ctx) {
  window.controller.state = { ... };  // breaks isolation
  window.controller.refresh();        // blocks render
}
```

---

## Pattern 3: Gesture Ownership

**Problem:** File browser needs to intercept pad presses for file navigation. Without ownership tracking, both file browser and page would process the same gesture, causing double-handling and conflicts.

**Solution:** Controller maintains a **held map** tracking gesture ownership:

```javascript
const held = new Map();  // note → handler function

function panel([status, n, v]) {
  if (status === 0x80 || v === 0) {
    // Release: call handler with release=true
    held.get(n)?.(false);
    held.delete(n);
    return;
  }
  
  // Press: claim it
  if (held.has(n)) return;  // already claimed
  held.set(n, null);        // claim it
  
  // Dispatch to current owner (page or file browser)
  if (files?.shortcut(shift, n)) {
    // File browser claims it
    held.set(n, (released) => {
      if (!released) files.down(n);
      else files.up(n);
    });
  } else {
    // Page claims it
    const pad = view.pads[n];
    held.set(n, (released) => {
      if (released) pad.press?.();
    });
  }
}
```

**Lifetime of a gesture:**
1. User presses pad → `held.set(n, handler)`
2. Handler is called repeatedly if the page processes the same gesture
3. User releases pad → `handler(false)` called
4. `held.delete(n)` → gesture complete

**Safety guarantees:**
- Each gesture is owned by exactly one handler
- No double-handling (pad can't trigger both file browser and page)
- File browser can steal pads without page knowing
- Smooth transitions (page releases all gestures when file browser opens)

**Anti-pattern:** Duplicate handling

```javascript
// WRONG: Both page and file browser process the same pad
page.pads[n].press?.();
files.down(n);  // double handling!
```

---

## Pattern 4: LED Feedback Deduplication

**Problem:** 40 pads × 60 Hz refresh rate = 2,400 LED updates/second. MIDI bandwidth is limited (~2 KB/sec). Without deduplication, the interface would be overwhelmed.

**Solution:** Track **last rendered state** per note. Only send MIDI for changed pads:

```javascript
const leds = new Map();  // note → [status, color] tuple

function light(force, note, color, status = 0x90) {
  const code = status * 128 + color;
  
  // Skip if unchanged (and not forcing)
  if (!force && leds.get(note) === code) return;
  
  // Send MIDI only for changed pads
  feedback(port, [status, note, color]);
  leds.set(note, code);
}
```

**Efficiency:**
- Without deduplication: 2,400 MIDI messages/sec
- With deduplication: ~60–100 messages/sec (only changed pads)
- **~95% bandwidth reduction**

**Example:**
```
1st refresh:  Send all 40 pads (initialization)
2nd refresh:  Only pad 10 changed color → send 1 message
3rd refresh:  Pads 5, 7, 12 changed → send 3 messages
4th refresh:  Nothing changed → send 0 messages
```

**Edge case: Force refresh**
```javascript
// On controller startup or format change, force all LEDs
refresh(force = true);  // sends all 40 pads regardless
```

**Anti-pattern:** Sending all pads every frame

```javascript
// WRONG: Wastes bandwidth
function refresh() {
  for (let n = 0; n < 40; n++) {
    feedback(port, [0x96, n, colors[n]]);  // always sends
  }
}
```

---

## Pattern 5: Revision-Linked Acknowledgment

**Problem:** Network latency, dropped MIDI packets, stale edits. If an action is sent but not received, how does the UI know? If feedback arrives out of order, how do we avoid rendering stale state?

**Solution:** Each **action includes a unique revision ID**. Engine echoes it back in acknowledged state. UI only renders feedback for matching revisions:

```cpp
// C++ Engine side:
struct Snapshot {
  uint32_t revision;      // incremented on each state change
  vector<Track> tracks;
  vector<Route[8]> routes;
  // ...
};

void processEdit(const Action& action) {
  // Apply the edit
  if (action.type == "setLevel") {
    strips[action.strip].level = action.level;
  }
  
  // Increment revision and emit snapshot
  ++state.revision;
  emitSnapshot(state);
}
```

```javascript
// JavaScript side:
function refresh() {
  view = draw();
  const latestRevision = view.state.revision;
  
  for (let n = 0; n < 40; n++) {
    const p = view.pads[n];
    
    // Check if this pad's color is from the latest revision
    if (latestRevision !== lastRenderedRevision[n]) {
      // This is stale feedback; skip it
      continue;
    }
    
    light(force, n, p.color, p.mode);
  }
}
```

**Safety guarantees:**
1. No stale feedback (old edits won't light up)
2. No duplicate feedback (revision mismatch is ignored)
3. Ordering issues don't matter (later revision always overwrites)

**Timeline:**
```
T0:  Browser sends action with revision 42
T10ms: Engine receives, increments state.revision → 43, emits snapshot
T20ms: Browser receives snapshot revision 43
T30ms: Browser renders feedback only if state.revision == 43
T40ms: Old packets with revision 42 arrive → ignored (mismatched)
```

**Anti-pattern:** Trusting packet order

```javascript
// WRONG: Assumes feedback arrives in order
function onFeedback(msg) {
  state = msg.state;  // could be old if packets arrived out-of-order
  render();
}
```

---

## How They Work Together

```
┌─────────────────────────────────────────────────────────────────┐
│ Hardware: User presses pad 10                                   │
└──────────────────────────┬──────────────────────────────────────┘
                           │ MIDI IN [0x90, 10, 100]
┌──────────────────────────▼──────────────────────────────────────┐
│ [3] Gesture Ownership: Claim pad 10                             │
│     held.set(10, pageHandler);                                  │
└──────────────────────────┬──────────────────────────────────────┘
                           │ 
┌──────────────────────────▼──────────────────────────────────────┐
│ [2] Context Object: Pass ctx to page.draw()                     │
│     page.draw({ state, track, shift, send, focus })            │
└──────────────────────────┬──────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────────┐
│ [1] Page Factory: Render view (stateless)                       │
│     draw(ctx) → { pads: [...], tracks: [...] }                 │
└──────────────────────────┬──────────────────────────────────────┘
                           │ send({ type: "setLevel", level: 75 })
┌──────────────────────────▼──────────────────────────────────────┐
│ Engine: Process edit, increment revision, emit snapshot         │
│ state.revision → 123, emit Snapshot { level: 75, revision: 123} │
└──────────────────────────┬──────────────────────────────────────┘
                           │ Snapshot { strips: [...], revision: 123 }
┌──────────────────────────▼──────────────────────────────────────┐
│ [2] Context Object: Page receives fresh state                   │
│     ctx.state.strips[2].level === 75                            │
└──────────────────────────┬──────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────────┐
│ [1] Page Factory: Render view with new level                    │
│     pad 10 color = GREEN (because level >= target)              │
└──────────────────────────┬──────────────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────────────┐
│ [4] LED Deduplication: Track last state                         │
│     leds.set(10, [0x96, 10, 28]);  // only send if changed      │
└──────────────────────────┬──────────────────────────────────────┘
                           │ MIDI OUT [0x96, 10, 28]
┌──────────────────────────▼──────────────────────────────────────┐
│ [5] Revision-Linked Acknowledgment: Verify revision matches     │
│     latestRevision == 123 → safe to render                      │
└──────────────────────────┬──────────────────────────────────────┘
                           │
                           ▼
                    Pad 10 lights GREEN
```

---

## Testing Patterns

### Test Page Factory Offline

```javascript
// Create a mock state
const mockState = {
  tracks: [
    { name: "Kick", slot: 0, mute: false },
    { name: "Clap", slot: 1, mute: false }
  ],
  strips: [
    { name: "Strip 0", level: 100, pan: 64 },
    { name: "Strip 1", level: 50, pan: 64 }
  ]
};

// Create a page and render
const page = mixer();
const actions = [];
const view = page.draw({
  state: mockState,
  track: 0,
  shift: false,
  send: (action) => actions.push(action),
  focus: (t) => { /* ... */ }
});

// Assert
expect(view.pads[0].color).toBe(28);  // green (level 100 >= 100)
expect(view.pads[1].color).toBe(0);   // off (level 100 < 75)
expect(actions).toHaveLength(0);      // no actions sent in render
```

### Test Gesture Ownership

```javascript
// Simulate file browser opening
files.open();

// Simulate pad press
controller.panel([0x90, 10, 100]);
// → Should call files.down(10), not page.pads[10].press()

// Simulate file browser closing
files.close();

// Now pad press should go to page
controller.panel([0x90, 10, 100]);
// → Should call page.pads[10].press()
```

### Test Revision Tracking

```javascript
// Send action
let revision = 42;
dispatch({ type: "setLevel", level: 75, revision });

// Engine emits snapshot with same revision
emitSnapshot({ strips: [...], revision: 42 });

// Browser renders
refresh();

// LED should be sent (revision matches)
expect(lastLedSent).toBe([0x96, 10, 28]);

// Later, stale action arrives with old revision
dispatch({ type: "setLevel", level: 25, revision: 40 });

// Engine emits snapshot with new revision
emitSnapshot({ strips: [...], revision: 43 });

// Browser renders
refresh();

// LED should NOT be sent for revision 40 (mismatched)
// Only revision 43 feedback is rendered
```

---

## Real-World Implications

### Responsiveness
Stateless pages + factory pattern → pages can be swapped in <1ms without stuttering.

### Reliability
Revision tracking + gesture ownership + deduplication → no duplicate edits, no phantom feedback, no bandwidth exhaustion.

### Extensibility
New pages only need to understand `ctx` and return `{ pads, tracks, knobs }`. No need to know about MIDI, revision numbers, or LED optimization.

### Debuggability
Each pattern is independent. You can test gesture ownership without testing LED feedback. You can test pages without touching firmware.

---

## References

- **Full Architecture:** APC_INTERFACE_GUIDE.md
- **Code Examples:** APC_CODE_EXAMPLES.md
- **Quick Reference:** APC_QUICK_REFERENCE.md
- **Sequence Diagram:** See image-3c6eee91e13bec98.png
- **Pattern Diagram:** See image-0e747e0097430028.png
