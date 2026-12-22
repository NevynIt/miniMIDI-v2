# APC Interface: Code Examples & Patterns

## Layer 1: Hardware (APC Key 25 mk2)

The physical device speaks MIDI. All communication is stateless bytes.

```
Pad Layout (8 columns × 5 rows, 0–39 in row-major order):
  0   1   2   3   4   5   6   7
  8   9  10  11  12  13  14  15
 16  17  18  19  20  21  22  23
 24  25  26  27  28  29  30  31
 32  33  34  35  36  37  38  39

Track Buttons: 64–71
Shift: 98, Select: 86, Panic: 81, Resume: 91, Record: 93
Knobs: 48–55 (CC) on channel 2
```

**Panel Input (MIDI IN):**
```
// Pad press
[0x90, padNumber, velocity]  // Note On, channel 1

// Pad release
[0x80, padNumber, 0x00]      // Note Off

// Knob turn (relative CC)
[0xb0, 48+knobIndex, relativeValue]  // CC, channel 1, ±64 offset

// Keybed (channel 1, independent)
[0x90, pitch, velocity]      // Note On, any pitch
```

**LED Feedback (MIDI OUT, separate stream):**
```
// Set a single pad's LED
[0x9d, padNumber, colorIndex]  // Note On, 0x9d = flash mode, color 0–63
[0x96, padNumber, colorIndex]  // Note On, 0x96 = full brightness
[0x92, padNumber, colorIndex]  // Note On, 0x92 = medium brightness
[0x90, padNumber, colorIndex]  // Note On, 0x90 = dim brightness

// Colors (Ableton color palette):
0  = off
3  = white
4  = red
5  = red (alt)
8  = amber
12 = gold
20 = orange
28 = green
32 = mint
36 = blue
40 = cyan
48 = lilac
52 = purple
56 = magenta
```

---

## Layer 2: Firmware (`apc_surface` module)

The firmware interprets raw MIDI and enforces page logic via configuration.

```cpp
#pragma once

namespace apc {

// Forward declared from patchbay (the MIDI routing hub)
class MidiPort;

// APC configuration: which pages are available, knob assignments
struct Config {
  int model;              // APC Key 25 mk2 identifier
  int knobCount = 8;
  int padRows = 5, padCols = 8;
  
  // Page options (firmware doesn't know page names; that's browser's job)
  struct Page {
    int id;               // 0–4 available pages
    bool enabled;
    int defaultKnobMode;  // CC, fader, etc.
  } pages[5];
};

// Owned state: what the APC module tracks across time
struct Surface {
  Config cfg;
  int currentPage = 0;
  uint8_t ledState[40];           // last rendered LED for each pad
  uint8_t knobState[8];           // last knob position (0–127)
  
  // Constructor receives the Patchbay's MIDI ports
  explicit Surface(MidiPort* panelIn, MidiPort* feedbackOut)
    : panelIn_(panelIn), feedbackOut_(feedbackOut) {}
  
  // Called periodically: process panel input, update LED feedback
  void refresh() {
    // 1. Poll panel MIDI for gestures
    while (auto msg = panelIn_->read()) {
      processGesture(msg);
    }
    
    // 2. Query Session for acknowledged state (what synths and routes are active)
    auto snapshot = session_->getSnapshot();
    
    // 3. Render LED feedback based on snapshot + current page
    updateLeds(snapshot);
    
    // 4. Send any changed LEDs to hardware via feedbackOut
    for (int i = 0; i < 40; ++i) {
      if (ledState[i] != prevLedState[i]) {
        uint8_t mode = 0x96;  // full brightness
        feedbackOut_->write({mode, (uint8_t)i, ledState[i]});
        prevLedState[i] = ledState[i];
      }
    }
  }
  
  void configure(const Config& newCfg) {
    cfg = newCfg;
  }
  
private:
  MidiPort* panelIn_;
  MidiPort* feedbackOut_;
  uint8_t prevLedState[40]{};
  
  void processGesture(const MidiMessage& msg) {
    if (msg.isNoteOn()) {
      int padNumber = msg.note();
      // Send gesture to Session for processing
      // Session owns the pages; firmware just forwards
      session_->onPadPress(currentPage, padNumber, msg.velocity());
    } else if (msg.isNoteOff()) {
      session_->onPadRelease(currentPage, msg.note());
    } else if (msg.isControlChange()) {
      // Knob turn
      int knobIndex = msg.cc() - 48;
      session_->onKnobTurn(knobIndex, msg.value());
    }
  }
  
  void updateLeds(const Snapshot& snapshot) {
    // For each of 40 pads, compute color based on page + snapshot
    for (int i = 0; i < 40; ++i) {
      ledState[i] = renderPadColor(currentPage, i, snapshot);
    }
  }
  
  uint8_t renderPadColor(int page, int pad, const Snapshot& snap) {
    // This logic is *parameterized* by page configuration
    // Firmware doesn't know pages by name; it's data-driven
    
    // Example: Mixer page, pad 0 (strip 0 volume indicator)
    if (page == PageId::Mixer) {
      int strip = pad % 8;
      int volumeBand = pad / 8;
      int targetLevel = 100 - volumeBand * 25;
      
      if (snap.strips[strip].level >= targetLevel) {
        return snap.strips[strip].mute ? 4 : 28;  // red if muted, green if active
      }
      return 0;  // off
    }
    
    // Another example: Patchbay page, pad shows route status
    if (page == PageId::Patchbay) {
      int row = pad / 8;
      int col = pad % 8;
      auto route = snap.routes[row][col];
      
      if (route == RouteStatus::Live) return 28;        // green
      if (route == RouteStatus::Pending) return 8;      // amber (waiting for bar)
      if (route == RouteStatus::Delayed) return 32;     // mint (loop feedback)
      return 0;  // off
    }
    
    return 0;
  }
  
  Session* session_;
};

} // namespace apc
```

**Key firmware behaviors:**

1. **Data-driven pages:** Firmware doesn't hardcode page logic. It reads configuration from Session and renders accordingly.
2. **LED feedback loop:** Separate from input. Runs at 60 Hz to avoid blocking panel gesture processing.
3. **Revision tracking:** Each edit includes a revision ID. Firmware only renders LED feedback for edits with matching revision.
4. **No audio processing:** Firmware APC module is purely I/O and routing. It never touches audio buffers.

---

## Layer 3: Browser Controller & Pages

The stateful part that the user interacts with. Lives entirely in JavaScript.

### 3.1 Page Factory Pattern

```javascript
// File: pages.js
// Each page is a factory function + a render method

function mixer() {
  // Temporary state: local to this page instance
  let panning = false;
  
  return {
    title: "Mixer",
    
    draw(ctx) {
      // Render: convert engine state to UI
      const { state, track, shift, send, focus } = ctx;
      
      // 8 columns (tracks) × 4 rows = 32 pads (volume levels)
      const pads = [];
      for (let i = 0; i < 32; i++) {
        const stripIndex = i % 8;
        const volumeBand = Math.floor(i / 8);  // 0–3
        const strip = state.strips[stripIndex];
        
        const targetLevel = 100 - volumeBand * 25;  // 100, 75, 50, 25
        const isAtTarget = strip.level >= targetLevel;
        
        pads.push({
          label: strip.name + "\n" + targetLevel,
          color: strip.mute ? 4 : isAtTarget ? 28 : 32,
          mode: isAtTarget ? 0x96 : 0x92,  // full or medium brightness
          press: () => {
            send(
              { type: "strip", index: stripIndex, level: targetLevel },
              `${strip.name} · ${targetLevel}`
            );
          }
        });
      }
      
      // 8 mute buttons at the bottom
      state.strips.forEach((strip, i) => {
        pads.push({
          label: strip.mute ? "Muted" : "Mute",
          color: strip.mute ? 4 : 0,  // red if muted
          mode: 0x96,
          press: () => {
            send(
              { type: "strip", index: i, mute: !strip.mute },
              `Mute ${strip.name}`
            );
          }
        });
      });
      
      // 8 track buttons on the right
      const tracks = state.strips.slice(0, 8).map((strip, i) => ({
        label: "Center",
        lit: i < 7 ? strip.pan === 64 : panning,
        press: () => {
          if (i < 7) {
            send({ type: "strip", index: i, pan: 64 });
          } else {
            panning = !panning;
          }
        }
      }));
      
      // 8 rotary knobs
      const knobs = state.strips.map((strip, i) => ({
        label: strip.name,
        value: i < 7 && panning ? strip.pan : strip.level,
        turn: (delta) => {
          const field = i < 7 && panning ? "pan" : "level";
          send(
            { type: "strip", index: i, [field]: Math.max(0, Math.min(127, strip[field] + delta)) }
          );
        }
      }));
      
      return {
        pads,
        tracks,
        knobs,
        lead: panning ? "Pan" : "Level",
        sub: state.playing ? "Playing" : "Stopped",
        help: "Tap a level to set. Turn a knob for fine control. Bottom row mutes.",
        info: state.strips.map(s => ({
          name: s.name,
          value: s.level,
          peak: s.peak
        }))
      };
    }
  };
}
```

### 3.2 Controller: State Machine

```javascript
// File: controller.js
// Coordinates pages, handles gestures, manages LED refresh

function createController({
  pages,                    // array of page factories
  read,                     // fn() → engine snapshot
  dispatch,                 // fn(action) → boolean (accepted?)
  feedback,                 // fn(port, bytes)
  ports = { keybed: 0, panel: 1, feedback: 1 }
}) {
  
  const variants = pages.map(factory => [factory]);  // support cycling variants
  const slots = variants.map(choices => choices[0]());  // current page instances
  
  let index = 0;            // current page index (0–4)
  let track = 0;            // focused track
  let shift = false;        // shift key held?
  
  const held = new Map();   // gesture ownership: note → handler
  const leds = new Map();   // last sent LED state: note → [status, color]
  
  let view = null;          // last rendered page view
  let message = "";         // feedback message
  let rejected = false;     // was last action rejected?
  let failedPad = -1;       // which pad failed? (for red flash)
  
  // Core render: call page.draw() with context
  function draw() {
    const state = read();
    const page = slots[index];
    
    // Create the context object pages receive
    const ctx = {
      state,
      track,
      shift,
      send: (action, label) => {
        const ok = dispatch(action) !== false;
        if (!ok) {
          rejected = true;
          failedPad = -1;  // updated when pad is known
          message = label || action.type;
        } else {
          message = label || "";
        }
        return ok;
      },
      focus: (t) => {
        if (state.tracks && state.tracks[t]) track = t;
      }
    };
    
    view = page.draw(ctx);
    
    // Normalize view
    return {
      pads: view.pads || [],
      tracks: view.tracks || [],
      knobs: view.knobs || [],
      lead: view.lead || "",
      sub: view.sub || "",
      help: view.help || "",
      info: view.info || [],
      state,
      track,
      shift,
      index,
      message,
      rejected
    };
  }
  
  // LED feedback: encode view into MIDI
  function refresh(force = false) {
    view = draw();
    
    // Flash red if pad was rejected
    const now = performance.now();
    const isFlashing = now < flashUntil;
    
    // Send LED feedback for pads
    for (let n = 0; n < 40; ++n) {
      const p = view.pads[n] || {};
      let status = p.mode || 0x96;
      let color = p.color || 0;
      
      // Override if rejected
      if (isFlashing && failedPad === n) {
        status = 0x9d;  // flash mode
        color = 5;      // red
      }
      
      light(force, n, color, status);
    }
    
    // Track buttons
    for (let i = 0; i < 8; i++) {
      const btn = view.tracks[i] || {};
      light(force, 64 + i, btn.lit ? 1 : 0, 0x90);
    }
    
    // Page select buttons (82–86)
    for (let i = 0; i < 5; i++) {
      light(force, 82 + i, i === index ? 1 : 0, 0x90);
    }
    
    // Transport buttons
    light(force, 91, view.state.playing ? 2 : 1, 0x90);  // play/stop
    light(force, 93, view.state.recorder >= 0 ? 1 : 0, 0x90);  // recording
    
    return view;
  }
  
  // Send LED feedback, deduplicating unchanged notes
  function light(force, note, color, status = 0x90) {
    const code = status * 128 + color;
    if (force || leds.get(note) !== code) {
      feedback(ports.feedback, [status, note, color]);
      leds.set(note, code);
    }
  }
  
  // Handle panel MIDI input
  function panel([status, n, v]) {
    if (status === 0xb0) {
      // CC: knob turn
      if (v && v !== 64) {
        const knob = view.knobs[n - 48];
        knob?.turn?.(v < 64 ? v : v - 128);
      }
      return;
    }
    
    if (status === 0x80 || v === 0) {
      // Note Off: release
      if (n === 98) shift = false;
      
      const handler = held.get(n);
      handler?.(false);  // call with release=true
      held.delete(n);
      return;
    }
    
    // Note On: press
    if (held.has(n)) return;  // already held
    
    if (n === 98) {
      shift = true;
    } else if (n >= 82 && n <= 86) {
      // Page select
      select(n - 82, shift);  // cycle if shift
    } else if (n === 91) {
      // Play/Resume
      send({ type: "transport", op: shift ? "resume" : view.state.playing ? "stop" : "play" });
    } else if (n === 81) {
      // Stop/Panic
      send({ type: "transport", op: shift ? "panic" : "stop" });
    } else if (n >= 64 && n < 72) {
      // Track button
      track = n - 64;
    } else if (n < 40) {
      // Pad
      const pad = view.pads[n];
      if (pad?.press) {
        held.set(n, (released) => {
          if (released) {
            pad.press?.();
          }
        });
        failedPad = n;
      }
    }
    
    refresh();
  }
  
  function select(pageIndex, cycle = false) {
    if (cycle && variants[pageIndex].length > 1) {
      // Rotate factories
      variants[pageIndex].push(variants[pageIndex].shift());
      slots[pageIndex] = variants[pageIndex][0]();
    }
    if (index !== pageIndex) {
      index = pageIndex;
      message = "";
      rejected = false;
      failedPad = -1;
    }
    refresh();
  }
  
  // Public API
  return {
    refresh,
    select,
    panel,
    keyboard: (bytes, time) => {
      // Keybed routing (simpler: just pass through or capture)
      feedback(ports.keybed, bytes);
    }
  };
}
```

---

## Layer 4: Bridge Adapter

Translates abstract actions to engine-specific commands.

```javascript
// File: bridge.js
// Owns the adaptation logic between controller and engines

// Example: Sequencer v1 (Tracks, patterns, notes)
function scoreView(engineSnapshot) {
  // Transform engine data into page-friendly view
  return {
    tracks: engineSnapshot.tracks.map((track, i) => ({
      name: track.name,
      slot: track.currentSlot,
      pending: track.pendingSlot,
      mute: !!track.mute,
      swing: track.swing,
      transpose: track.transpose,
      slots: Array(8).fill(0),  // pattern lengths
      steps: Array(16).fill(null)  // current notes
    })),
    bpm: engineSnapshot.tempo,
    playing: engineSnapshot.isPlaying,
    recorder: engineSnapshot.recordingTrack,
  };
}

function scoreCommands(engineSnapshot, action) {
  // Convert page actions to Sequencer API calls
  if (action.type === "launch") {
    return [["request", +(action.track === -1), Math.max(action.track, 0), action.slot]];
  }
  if (action.type === "step") {
    const { track, slot, step, pitch, velocity } = action;
    if (pitch < 0) {
      // Delete note
      return [["erase", action.id]];
    } else {
      // Add or edit note
      return [["put", track, slot, step * 720000, 72000, 144 + track, pitch, velocity]];
    }
  }
  if (action.type === "transport") {
    if (action.op === "play") return [["play"]];
    if (action.op === "stop") return [["stop"]];
    if (action.op === "record") return [["dub", action.track]];
  }
  return null;  // not handled
}

// Example: Patchbay (Mixer, routing)
function rigView(engineRig, engineScore, model) {
  return {
    panic: !!engineRig.panic,
    routes: engineRig.matrix,  // 2D array of route states
    strips: engineRig.channels,
    inputs: model.inputs,
    outputs: model.outputs
  };
}

function rigDispatch(engineRig, action, emit) {
  if (action.type === "route") {
    // Change a route
    emit({
      type: "setRoute",
      row: action.row,
      col: action.col,
      enabled: action.on
    });
    return true;
  }
  if (action.type === "strip") {
    // Change a mixer channel
    if (action.mute !== undefined) {
      emit({ type: "setMute", strip: action.index, mute: action.mute });
    }
    if (action.level !== undefined) {
      emit({ type: "setLevel", strip: action.index, level: action.level });
    }
    return true;
  }
  return false;  // not handled
}

// Main bridge function: dispatch any action to the right handler
function dispatch(action) {
  // Try Sequencer first
  const scoreCmd = scoreCommands(engineSnapshot, action);
  if (scoreCmd) {
    engineSequencer.emit(...scoreCmd);
    return true;
  }
  
  // Try Patchbay
  if (rigDispatch(engineRig, action, (cmd) => enginePatchbay.emit(cmd))) {
    return true;
  }
  
  return false;  // action not recognized
}
```

---

## Layer 5: Engine (Firmware)

Authoritative state, independent of UI.

```cpp
// File: sequencer.hpp
namespace sequencer {

struct Score {
  struct Track {
    std::string name;
    int currentSlot = 0;
    int pendingSlot = -1;
    bool mute = false;
    uint8_t transpose = 0;
    uint8_t swing = 0;
    std::array<std::vector<Row>, 8> patterns;  // 8 slots
  };
  
  struct Row {
    uint16_t id;
    uint8_t track;
    uint8_t slot;
    uint32_t at;      // time in ticks
    uint32_t gate;    // duration
    uint8_t status;   // 0x90 = Note On
    uint8_t pitch;
    uint8_t velocity;
  };
  
  std::array<Track, 8> tracks;
  std::vector<Row> rows;
  uint32_t time[7];  // play position, tempo, recording state
  
  Snapshot snapshot() const {
    // Serialize to JSON for browser
    return Snapshot {
      tracks: /* ... */,
      tempo: time[2],
      playing: time[3] != 0,
    };
  }
};

class Sequencer {
public:
  void put(uint8_t track, uint8_t slot, uint32_t at, uint32_t gate, uint8_t pitch, uint8_t velocity) {
    // Add a note to the pattern
    score_.rows.push_back({
      .id = nextId_++,
      .track = track,
      .slot = slot,
      .at = at,
      .gate = gate,
      .pitch = pitch,
      .velocity = velocity
    });
    notifySubscribers();
  }
  
  void edit(uint16_t id, uint32_t at, uint8_t pitch, uint8_t velocity) {
    // Modify an existing note
    auto it = std::find_if(score_.rows.begin(), score_.rows.end(),
      [id](const Row& r) { return r.id == id; });
    if (it != score_.rows.end()) {
      it->at = at;
      it->pitch = pitch;
      it->velocity = velocity;
      notifySubscribers();
    }
  }
  
  void erase(uint16_t id) {
    // Delete a note
    auto it = std::find_if(score_.rows.begin(), score_.rows.end(),
      [id](const Row& r) { return r.id == id; });
    if (it != score_.rows.end()) {
      score_.rows.erase(it);
      notifySubscribers();
    }
  }
  
private:
  Score score_;
  uint16_t nextId_ = 1;
  
  void notifySubscribers() {
    // Emit snapshot to all subscribed UI clients
    for (auto& cb : subscribers_) {
      cb(score_.snapshot());
    }
  }
  
  std::vector<std::function<void(const Snapshot&)>> subscribers_;
};

} // namespace sequencer
```

---

## Full Integration Example: Adding a "Clip Launcher" Page

### Step 1: Create the page factory (`pages.js`)

```javascript
function clipLauncher() {
  let selectedClip = -1;
  
  return {
    title: "Clips",
    draw(ctx) {
      const { state, track, send, focus } = ctx;
      const clips = state.tracks[track].clips || [];
      
      const pads = clips.map((clip, i) => ({
        label: clip.name,
        color: clip.playing ? 28 : clip.queued ? 8 : 36,
        mode: clip.playing ? 0x96 : 0x92,
        press: () => {
          send({ type: "launch", track, clip: i }, clip.name);
        }
      }));
      
      return {
        pads,
        tracks: state.tracks.map((t, i) =>
          ({ label: t.name, lit: i === track, press: () => focus(i) })
        ),
        knobs: [],
        lead: `${state.tracks[track].name} · Clips`,
        help: "Tap a clip to launch. Hold Shift for scene launch."
      };
    }
  };
}
```

### Step 2: Register the page

```javascript
const pages = [patch, steps, patterns, mixer, sends, clipLauncher];
// Now it's page #5
```

### Step 3: Add bridge handler

```javascript
function dispatch(action) {
  if (action.type === "launch") {
    engineSequencer.emit("launchClip", action.track, action.clip);
    return true;
  }
  // ... other handlers
}
```

### Step 4: Add engine support

```cpp
// In sequencer.hpp
void launchClip(uint8_t track, uint8_t clip) {
  if (track < 8 && clip < tracks[track].clips.size()) {
    tracks[track].pendingClip = clip;
    notifySubscribers();
  }
}
```

### Step 5: Test offline

```javascript
// In browser console
const page = clipLauncher();
const fakeState = {
  tracks: [{
    name: "Kick",
    clips: [
      { name: "Kick 1", playing: true, queued: false },
      { name: "Kick 2", playing: false, queued: false },
    ]
  }]
};
const view = page.draw({
  state: fakeState,
  track: 0,
  send: (a) => console.log(a),
  focus: (t) => console.log("Focus track", t)
});
console.log(view);
```

---

## Debugging Tips

### 1. Monitor Real-Time Actions

```javascript
// In browser console: intercept all dispatched actions
const originalDispatch = controller.dispatch;
controller.dispatch = function(action) {
  console.log("Action:", action);
  return originalDispatch.call(this, action);
};
```

### 2. Inspect Current View State

```javascript
// What's currently rendered?
view  // from last refresh()

// What does the page see?
read()  // engine snapshot

// What page is active?
index  // 0–4
```

### 3. Test Page Rendering in Isolation

```javascript
// Create a fake engine state
const mockState = {
  tracks: Array(8).fill().map((_, i) => ({
    name: `Track ${i+1}`,
    slot: i % 4,
    pending: -1,
    mute: false
  })),
  strips: Array(8).fill().map((_, i) => ({
    name: `Strip ${i+1}`,
    level: 64 + Math.random() * 60,
    pan: 64,
    mute: false
  })),
  routes: Array(5).fill().map(() => Array(8).fill(0)),
  panic: false,
  playing: true,
  recorder: 0
};

// Render any page
const page = mixer();
const result = page.draw({
  state: mockState,
  track: 0,
  shift: false,
  send: (action) => console.log("Would send:", action),
  focus: (t) => console.log("Would focus:", t)
});

// Inspect pads, tracks, knobs
console.table(result.pads.slice(0, 8));
```

### 4. Verify MIDI Communication

```bash
# Terminal: monitor panel input
$ amidi -d -p hw:APC_Key25mk2,0

# Terminal: monitor LED feedback
$ amidi -d -p hw:APC_Key25mk2,1

# Trigger a pad press on the hardware, watch bytes fly
```

---

## References

- [APC Interface Architecture Guide](./APC_INTERFACE_GUIDE.md)
- [mattpocock/skills: Engineering patterns](https://github.com/mattpocock/skills/tree/main/skills/engineering)
- [miniMIDI labs/apc-emulator](../labs/apc-emulator/)
- [Session handoff protocol](../labs/orchestration/PLAY.md)
