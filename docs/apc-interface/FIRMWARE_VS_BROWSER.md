# APC Interface: Firmware vs. Browser (Comparison Guide)

## Quick Answer: Which Does What?

| Concern | RP2040 Firmware | Browser Host |
|---------|-----------------|--------------|
| **Authoritative state** | ✅ Owns it (session module) | ❌ Read-only snapshot |
| **Page selection** | ✅ User pressed button | ✅ Shows in UI (follows firmware) |
| **Page rendering** | ✅ Computes LEDs from state | ✅ Renders DOM independently |
| **Persistence** | ✅ Saves to SD card | ❌ Receives snapshots |
| **Gesture input** | ✅ Receives MIDI from APC | ✅ Receives MIDI from APC |
| **LED feedback** | ✅ Sends MIDI to hardware | ❌ Just observes |
| **Latency** | ~40–100 ms (one render cycle) | ~40–100 ms (independent) |

**Core rule:** The firmware *never* asks the browser what to do. The browser *never* tells the firmware state changed.

---

## Data Flow: Pad Press Example

### Scenario: User presses pad 0 (bottom-left) in Mixer page

```
TIME    FIRMWARE (RP2040)              BROWSER (JavaScript)
────────────────────────────────────────────────────────────────

T=0ms   [USB MIDI in]
        0x90 0x00 0x7F
        (Note On, note 0, velocity 127)
           ↓
        surface.event(
          cable=1, 
          status=0x90, 
          n=0, v=127
        )

T=1ms   gesture(Input::PadDown, 0)
        pick.padDown(0)  // Page handler
        
        Current page = Mixer
        Track 0 selected? No
        Track = 0 (render effect)
           ↓
        Action: select track 0
           ↓
        session.setTrack(0)
           ↓
        snapshot.track = 0
        snapshot.revision++

T=2ms   surface.refresh()
        render_lamp(0)  // "Pad 0 in Mixer"
        
        Old state: 0x9004  // 50% brightness
        New state: 0x9607  // 100% brightness (selected)
        
        Emit LED feedback:
        0x96 0x00 0x07     // Note On, pad 0, 100% brightness
           ↓
        [USB MIDI out]
        (APC LED feedback)

T=3ms                               [No change yet]

T=4ms   snapshot sent to browser     [USB CDC or separate channel]
        (via USB CDC or poll)         receive(snapshot)
           ↓                         ↓
        revision=42                  if (snap.revision > acked) {
        track=0                        acked = snap.revision
        ...                            updateUI(snap)
                                     }

T=5ms                               page.draw(ctx)
                                    renderMixer(track=0)
                                    
                                    Pad 0 ← bright
                                    Others ← dim

T=10ms  [APC hardware receives LED]
        Pad 0 lights up (100%)

TOTAL LATENCY:
  Firmware: 2ms (gesture → LED feedback)
  Browser: 5–10ms (gesture → screen update)
  Hardware: 10ms (LED visible)
```

### Key observations

1. **Independent loops:** Firmware and browser both compute the LED for pad 0, but separately.
2. **No mutual queries:** Firmware doesn't ask browser "what should pad 0 be?" Browser doesn't tell firmware anything.
3. **Snapshots are read-only:** Browser receives `snapshot.track=0` but can't modify it. Only firmware can.
4. **Gestures come from same source:** Both receive the same MIDI message from APC hardware.

---

## Why Two Implementations?

### Firmware (RP2040)

**Pros:**
- Deterministic latency (~2–5 ms gesture → LED visible)
- Persistent state lives here (can survive browser crash)
- Runs offline (no server, no network required)
- Low resource footprint (283 KB text, 412 KB BSS)

**Cons:**
- Limited memory for UI
- Tight timing (multicore coordination)
- C++ development cycle slower than JavaScript

**Use case:** Live performance, studio rehearsal, offline mode

### Browser (JavaScript)

**Pros:**
- Rich UI (many pages, complex layouts)
- Fast iteration (reload page, test immediately)
- Can be remote (run via SSH, VNC, web share)
- Easier debugging (browser dev tools)

**Cons:**
- Network/server dependency (usually)
- Latency less predictable (~50–200 ms typical)
- Browser can crash independently
- Not persistent (snapshots only)

**Use case:** Authoring, learning, secondary interface, monitoring

---

## Synchronization Strategy

The two implementations **never query each other.** Instead:

### Forward: Browser → Firmware

**Browser sends nothing directly to firmware.**

Exceptions:
- Browser can send MIDI note-on/off to keybed (like a keyboard player)
- Browser can't directly edit firmware state (must go through APC MIDI in)

### Backward: Firmware → Browser

**Firmware sends snapshots on state change:**

```cpp
// Firmware side
unsigned last_acked = 0;

void on_state_change() {
  snapshot.revision++;
  if (snapshot.revision > last_acked) {
    send_snapshot_to_browser();
  }
}

// Browser side
function onSnapshot(snap) {
  last_acked = snap.revision;
  if (snap.revision > local_revision) {
    // Fresh data
    updateUI(snap);
    local_revision = snap.revision;
  }
}
```

**Why revision tracking?**

1. **Deduplication:** Prevents rendering the same state twice
2. **Acknowledgment:** Firmware knows browser has seen the new state
3. **Ordering:** Handles out-of-order or duplicate snapshots

---

## Conflict Resolution

### Scenario: Same action from firmware and browser

User presses pad on **physical APC** (firmware sees it):

```
Firmware:
  gesture(Input::PadDown, 0)
  session.setTrack(0)
  snapshot.revision = 42, track = 0
  
Browser (1 second later):
  Receives snapshot(revision=42, track=0)
  updateUI()
```

User clicks pad 0 in **browser emulator** (browser thinks it occurred):

```
Browser:
  User clicks pad DOM
  controller.padDown(0)
  dispatch({type: "selectTrack", id: 0})
  
Firmware:
  No MIDI message (browser doesn't send MIDI)
  session.track stays unchanged
  Firmware sends snapshot(revision=42, track=old)
  Browser receives and reverts
```

**Result:** Browser always defers to firmware. If browser has local change, it's reverted on next snapshot.

---

## Memory & Performance Budgets

### Firmware (RP2040 at 144 MHz)

```
Text:  283 KB  (code + read-only data)
BSS:   412 KB  (RAM: statics, arrays, state)
Free:    4.5 KB (linker headroom after 512 KB total)

USB:   2 cables MIDI + 1 CDC
Audio: 48 kHz stereo (48 frames/ms)
Clock: 1 render cycle = 20 ms (50 Hz LED refresh)

Multicore:
  Core 0: USB, panel, LED feedback loop
  Core 1: Audio (music), 7 KB stack
```

**R110 measured performance:**

| Event | Latency | Jitter |
|-------|---------|--------|
| Panel input → surface.event() | <1 ms | <0.1 ms |
| surface.event() → render_lamp() | <2 ms | <0.2 ms |
| render_lamp() → USB MIDI out | <5 ms | <1 ms |
| LED visible on hardware | ~10 ms | ±2 ms (transport dependent) |

### Browser (Typical host)

```
Page DOM: ~100 pads + controls
MIDI in:  1 controller
MIDI out: Keybed only (no feedback authority)
Refresh:  requestAnimationFrame (~16 ms @ 60 FPS)
Budget:   <16 ms per frame

Latency budget:
  Gesture parse:      2 ms
  Page render:        5 ms
  LED encode:         2 ms
  DOM update:         3 ms
  Total:              ~12 ms
  → Visual: 50–100 ms (includes APC feedback travel)
```

---

## Extension Points

### Add a new page (firmware only)

Firmware-only pages run faster (no browser latency):

```cpp
namespace pages::hardware_monitor {
  void draw(Panel &p) {
    // Show CPU usage, memory, temperature
    // Poll every render cycle (20 ms)
    // Real-time performance data
  }
};
```

**Add to firmware:**
1. Write page controller
2. Register in `Picker` page list
3. Connect to Session module (read-only)

**Browser automatically shows it** (via snapshot).

### Add a new page (browser only)

Browser-only pages offer rich UI without firmware changes:

```javascript
// controller.js
const pages = [
  mixerPage,
  patchbayPage,
  newComplexPage,  // New page, firmware unchanged
];
```

**Firmware automatically reflects it** (browser sends MIDI gestures).

### Add a new engine module (firmware)

New persistent state:

```cpp
struct Effects {
  unsigned slots[5];     // Effect plugin IDs
  float params[5][4];    // 4 params per effect
};

// In Snapshot
struct Snapshot {
  Effects effects;  // New field
};

// Page connects to it
namespace pages::effects {
  void draw(Panel &p) {
    for (auto i : 0..5)
      p.lamp(i) = render_effect(effects.slots[i]);
  }
};
```

**Browser automatically picks it up** (included in snapshot).

---

## Testing Strategies

### Unit Test: Firmware Logic (Bench)

**R85 bench test** (Emscripten):

```cpp
// test.cpp
apc::bench::Surface surf;
surf.start(0, 1, false);  // strategy, page, probes

// Inject MIDI
surf.event(0, 1, 0x90, 0, 0x7F);  // ms, cable, status, note, velocity

// Check LED output
auto report = surf.report();
assert(report.contains("96"));  // 100% brightness sent
```

**Run:** `./analyze.py results/` → Parse test reports

### Integration Test: Firmware + Hardware

**R110 live test**:

1. Flash UF2 to Pico
2. Connect physical APC
3. Press pad → LED feedback appears
4. Measure latency with probe oscilloscope
5. Verify LED color matches expected

### Browser Emulator Test

**Mock firmware** (browser-only):

```javascript
// Mock a firmware session module
class MockEngine {
  snapshot() {
    return {
      revision: this.rev++,
      track: this.track,
      mixer: {...}
    };
  }
  edit(action) {
    this.track = action.track;  // Simulate
  }
}

const controller = create({
  read: () => mockEngine.snapshot(),
  dispatch: (a) => mockEngine.edit(a),
  feedback: (port, bytes) => console.log('LED:', bytes)
});

// Test
controller.padDown(0);
assert(mockEngine.track === 0);
```

---

## FAQ

### Q: Can the browser make the APC LED flash?

**A:** Yes, but indirectly. Browser must:
1. Send MIDI note-on to firmware (simulated keypress)
2. Firmware interprets it → State change → LED feedback

The browser itself doesn't control LEDs. Only firmware does.

### Q: What if firmware crashes?

**A:** Pico reboots (watchdog timer ~1 second). Browser can still receive MIDI from physical APC (if it stays connected), but no LED feedback. Browser will show "device offline" and can optionally send MIDI to other devices or save to local storage.

### Q: What if browser crashes?

**A:** Firmware keeps running unchanged. LEDs stay lit, panel still responds, state persists. Browser can reconnect later and receive current snapshot.

### Q: Can they desynchronize?

**A:** Yes, in edge cases:
- Browser holds stale snapshot while firmware state changes rapidly
- Firmware sends snapshot, browser doesn't receive (dropped CDC packet)
- Browser tries to edit via MIDI while firmware reboots

**Mitigations:**
- Revision tracking (browser requests resync on mismatch)
- Periodic snapshot broadcast (every 500 ms minimum)
- Firmware polls for browser ACKs

### Q: Why not unify into one implementation?

**A:** Performance vs. flexibility trade-off:
- Firmware: Fast (~2 ms latency), tight memory, persistent
- Browser: Slow (~100 ms latency), rich UI, remote-capable

Both are needed for different workflows (live performance vs. authoring).

---

## Resources

- **Firmware RP2040 Guide**: This document
- **Browser JavaScript Guide**: [APC_INTERFACE_GUIDE.md](APC_INTERFACE_GUIDE.md)
- **Quick Reference**: [APC_QUICK_REFERENCE.md](APC_QUICK_REFERENCE.md)
- **R110 Alpha Source**: `labs/apc-emulator/r110/`
- **R85 Bench Reference**: `labs/apc-emulator/r85/`
- **APC Protocol**: `labs/apc-emulator/PROTOCOL.md`
