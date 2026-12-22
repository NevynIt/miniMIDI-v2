# APC Interface: RP2040 Firmware Implementation (C++)

## Overview: Two Independent Implementations

miniMIDI has **two distinct APC implementations** that never mix:

1. **RP2040 Firmware (C++)** – This document. Runs on bare metal. Owns persistent state.
2. **Browser Host (JavaScript)** – See [APC_INTERFACE_GUIDE.md](APC_INTERFACE_GUIDE.md). Runs in a web page. Read-only view of engine state.

The firmware is authoritative. The browser is a secondary UI.

---

## Architecture: Firmware Layers (RP2040)

```
┌──────────────────────────────────────────────────────────┐
│ Layer 1: Hardware Transport (R112 Patchbay)              │
│ - USB MIDI IN from physical APC Key 25 mk2 (or emulator) │
│ - MIDI OUT for LED feedback                              │
│ - Pico USB device mode (tinyusb)                         │
└──────────────────────────────────────────────────────────┘
            ↓ [status, note, velocity]      ↑ [LED bytes]
            │                               │
┌──────────────────────────────────────────────────────────┐
│ Layer 2: Input Dispatch (host.hpp, r96–r110 revisions)   │
│ - Enumerate connected USB MIDI devices                   │
│ - Route input cables to apc_surface module               │
│ - Poll for panel gestures on cable 1                     │
│ - Send LED feedback on cable 1 out                       │
└──────────────────────────────────────────────────────────┘
            ↓ [gesture]                     ↑ [lamp codes]
            │                               │
┌──────────────────────────────────────────────────────────┐
│ Layer 3: Surface State Machine (surface.hpp, r85 ref)    │
│ - Hold pan MIDI events (pads, knobs, buttons)            │
│ - Track ownership (who owns a pad: free, panel, file)    │
│ - Apply page-specific gesture routing                    │
│ - Convert to actions (launch, select, turn)              │
└──────────────────────────────────────────────────────────┘
            ↓ [action: type, track, slot]  ↑ [lamp state]
            │                               │
┌──────────────────────────────────────────────────────────┐
│ Layer 4: Page Controllers (picker.hpp, etc)              │
│ - Interpret actions in page context                      │
│ - Page selection (Mixer, Patchbay, Files, etc)           │
│ - Gesture routing (pads, knobs, file browser)            │
│ - Mode tracking (normal, selecting, confirming)          │
└──────────────────────────────────────────────────────────┘
            ↓ [edit: session ID, field, value]  ↑ [lamp map]
            │                                   │
┌──────────────────────────────────────────────────────────┐
│ Layer 5: Session Module (session.hpp – not shown)         │
│ - Owns authoritative state: routes, faders, records      │
│ - Processes edits: apply constraints, persist            │
│ - Emits snapshots (read-only) for browser                │
│ - Syncs to SD card via VFS                               │
└──────────────────────────────────────────────────────────┘
            ↓ [snapshot]
            │
            ↓ (to browser via USB CDC or separate channel)
      ┌─────────────┐
      │ Browser     │  Read-only view
      │ (optional)  │  of engine state
      └─────────────┘
```

---

## Key Concepts

### 1. Surface State Machine (Layer 3)

**File:** `labs/apc-emulator/r85/surface.hpp` (reference implementation for logic)

The `Surface` struct holds:
- **Gesture ownership**: `held[128]` tracks who owns each MIDI note (Free, Panel, Chooser, File)
- **Page state**: Current page, selection mode, mode (normal/selecting/confirming)
- **Button states**: Key press tracking, pedal state
- **Statistics**: Key count, attack/release counters, latency probes

**Core flow:**

```cpp
struct Surface {
  Picker pick{};          // Page controller (owns page logic)
  files::RamCatalog ram{};  // File browser state
  Route route = Select;   // How pads route: Sustain | Select | Direct
  Owner held[128]{};      // Pad ownership: Free | Panel | Chooser | File
  bool keys[128]{};       // Keybed state
  
  void gesture(Input input, int v = 0) {
    // Interpret input (pad down, knob turn, sustain, etc)
    // Update ownership if overlay (file browser) is active
    // Call page.input() with the gesture
    // Page updates its visual state
  }
  
  void event(uint32_t ms, unsigned cable, unsigned status, unsigned n, unsigned v) {
    // Called on each MIDI message
    // cable: 0=keybed, 1=panel
    // status: 128/144 (note off/on), 176 (CC)
    // n: note number or CC; v: velocity or value
    
    gesture(Input::Tick);  // Timing event
    if (status == 176) handle_cc(n, v);      // Knob, sustain
    if (status == 144) handle_note_on(n, v);  // Panel or keybed
    if (status == 128) handle_note_off(n);    // Release
  }
};
```

**Gesture ownership pattern:**

Pads are "owned" to prevent double-interpretation:
- **Free**: No handler
- **Panel**: Normal page routing
- **Chooser**: File browser can intercept
- **File**: File editor (up/down on file list) consumes it

```cpp
if (down) {
  held[n] = Panel;  // Claim on press
  ++panelDown;
} else {
  if (held[n] == Chooser) gesture(Input::PadUp, n);     // File browser
  if (held[n] == File)    ram.apply(...);               // Edit file
  held[n] = Free;  // Release
  --panelDown;
}
```

### 2. Page Controller (picker.hpp)

**File:** `labs/apc-emulator/r68/picker.hpp` (reference)

The `Picker` struct interprets gestures in a page context. Each page has its own:
- Display mode (normal vs. selecting vs. confirming)
- Action routing (which pad/knob does what)
- LED rendering logic

**Example: Mixer page**

```cpp
namespace pages::mixer {
  void draw(Panel &p) {
    // Render 8 track faders (pads 0–7)
    // Render master level (pad 32)
    // Show current values as lamp brightness
  }
  
  void input(Input gesture, int value) {
    if (gesture == Input::PadDown && n < 8)
      current_track = n;  // Select track
    if (gesture == Input::Knob && n == 0)
      fader[current_track] = value;  // Turn knob K1
  }
};
```

### 3. LED Feedback Rendering

**Key principle:** Firmware computes LEDs from current state; browser does the same independently.

The `Surface` struct tracks the last sent lamp state and only emits changes:

```cpp
struct Trial {
  uint16_t last[lampCount]{};  // Last state sent
  uint8_t bytes[lampCount * 3]{};  // MIDI bytes to send
  unsigned count = 0;
  
  bool step(const char *line) {
    // ... parse gesture ...
    panel.event(...);
    
    // Collect LED changes
    count = 0;
    for (unsigned i = 0; i < lampCount; ++i) {
      const auto code = panel.lamp(i);  // Render LED for pad i
      if (last[i] == code) continue;    // No change
      last[i] = code;
      
      bytes[3 * count] = code >> 8;        // Status byte (brightness)
      bytes[3 * count + 1] = noteAt(i);   // Pad number
      bytes[3 * count + 2] = code & 127;  // Color
      ++count;
    }
  }
};
```

**LED encoding:**

```
Status byte (0x90–0x9F):
  0x90–0x96: Solid (10%, 25%, 50%, 65%, 75%, 90%, 100%)
  0x97–0x9A: Pulse (1/16, 1/8, 1/4, 1/2 note)
  0x9B–0x9F: Blink (1/24, 1/16, 1/8, 1/4, 1/2 note)

Velocity byte (0–63): Color palette
  0–9: Black (off)
  10–19: Green
  20–29: Red
  ... (see APC protocol pp. 2–5)

Note number (0–39): Pad 0–39 (40 pads)
  40–47: Track buttons (64–71 in raw MIDI)
  48–52: Scene/transport buttons
```

---

## Revisions & Hardware Variants

miniMIDI tested APC firmware across many revisions. Each major revision refines the architecture:

| Revision | Hardware | Focus | Key File | Status |
|----------|----------|-------|----------|--------|
| **R85** | Bench (Emscripten) | Silent surface comparison | `protocol.hpp`, `surface.hpp` | Reference |
| **R101** | WeAct (RP2350) | Player prototype | `r101/player.hpp` | Archived |
| **R110** | Pico (RP2040) | Full APC Live | `r110/show.hpp`, main.cpp | Current (alpha) |
| **R136** | Pico (RP2040) | Sampler + player | `r136/interface.hpp`, main.cpp | Current |
| **R169** | Linux (RPi Zero/Zero2W) | Crossing (emulation) | `r169/README.md` | Live host |

**R110 is production alpha.** It includes:
- Pico native USB (CDC + 2 MIDI cables)
- Dual-core: Core 0 = USB/panel, Core 1 = audio (48 kHz)
- 283 KB text, 412 KB BSS (tight memory)
- Persistent storage on SD card via VFS
- SoundFont + sampler library (67 SF2, 442 WAV indexed)

**Key R110 files:**

```
r110/main.cpp           → Entry point, USB init, multicore setup
r110/show.hpp           → Page controllers (Mixer, Patchbay, etc)
r110/check.hpp          → Verification (unused in production)
r110/output.hpp         → LED feedback encoding
travel.hpp              → Boot mode, restart handlers
interface.hpp           → APC module public API
```

---

## Persistence & Synchronization

### How State Flows

1. **User presses pad** → USB MIDI panel message
2. **Surface.event()** parses MIDI, calls gesture handler
3. **Gesture updates page state** (e.g., selected track)
4. **Page controller** emits action (e.g., `{type: "setTrack", id: 0}`)
5. **Session module** receives action, applies edit, updates persistent state
6. **LED feedback computed** from new state, sent back to hardware
7. **(Optional) Snapshot sent to browser** via CDC

### Revision Tracking

The engine includes a **revision number** to disambiguate old vs. new state:

```cpp
struct Edit {
  unsigned revision;  // Increments on every change
  unsigned track;
  float level;
};
```

The firmware uses this to reject stale edits:

```cpp
if (edit.revision < last_applied_revision) {
  return false;  // Reject old edit
}
```

### SD Card Persistence

Sessions live on the SD card (`/minimidi/sessions/<uuid>/`):
- `config.json` – APC model, page order, knob assignments
- `state.bin` – Full session snapshot (routes, faders, records, samples)
- `samples/` – Streamed audio files (SoundFonts, WAV, DS presets)

**Load workflow:**

1. User selects file from browser → File browser sends path
2. Session module reads from VFS → Parses JSON → Applies edits
3. LED feedback reflects loaded state
4. Browser receives snapshot (read-only copy)

---

## Class Patterns

### 1. Gesture Ownership (Exclusive Routing)

```cpp
enum Owner { Free, Panel, Chooser, File };
Owner held[128];  // Per-MIDI-note ownership

void press(unsigned n) {
  if (held[n] != Free) {
    ++blocks;  // Reject: already owned
    return;
  }
  held[n] = Panel;
  ++panelDown;
  // Page handler receives gesture
}

void release(unsigned n) {
  Owner who = held[n];
  held[n] = Free;
  --panelDown;
  
  if (who == Chooser)      gestures.padUp(n);     // File browser
  if (who == File)         ram.editor.up(n, false);  // Edit
  if (who == Panel) {
    if (pick.selecting)    pick.padUp(n);         // Page handler
  }
}
```

**Why?** Prevents double-interpretation. File browser can claim pads without interfering with page dispatch.

### 2. LED Deduplication

```cpp
uint16_t last[lampCount]{};  // Track what we sent

for (i = 0; i < lampCount; ++i) {
  uint16_t code = render_lamp(i);  // Compute LED state
  if (last[i] == code) continue;   // No change, skip
  last[i] = code;
  emit_midi(code >> 8, noteAt(i), code & 127);  // Send only changes
}
```

**Result:** ~95% fewer MIDI messages (40 pads × 3 bytes each ≈ 120 bytes/frame → ~6 bytes/frame on average).

### 3. Revision Tracking (Acknowledgment)

```cpp
struct Snapshot {
  unsigned revision;  // Increments on each change
  State data;
};

// Firmware side
unsigned acked_revision = 0;
Snapshot snap{/* current state */};

void send_to_browser() {
  if (snap.revision > acked_revision) {
    // Browser hasn't seen this revision yet
    send_snapshot(snap);
  }
}

// Browser side
function onSnapshot(snap) {
  acked_revision = snap.revision;  // Acknowledge receipt
  updateUI(snap.data);
}
```

**Why?** Prevents duplicate renders and mismatched state.

---

## Building & Testing

### Compile Firmware (R110 on Pico)

```bash
cd labs/apc-emulator/r110
cmake -B build -DCMAKE_TOOLCHAIN_FILE=/path/to/pico-sdk/cmake/cortex_m0plus.cmake
cmake --build build
# Output: r110.uf2 → Hold BOOTSEL, copy to Pico
```

### Bench Test (R85 on Emscripten)

Silent surface comparison (no I/O):

```bash
cd labs/apc-emulator/r85
./build.sh
./analyze.py results/  # Parse test reports
```

**Input:** ASCII commands
```
R 0 1 0    # Reset surface, strategy=0, page=1, probes=off
M 100 1 144 60 100   # Emit MIDI: timestamp=100, cable=1, status=0x90, note=60, vel=100
T 150      # Tick (timing event)
```

**Output:** State dump + LED changes in hex
```
0 0 -1 0 0 ... 90 3c 64  # LED for pad 60, velocity 100 (red)
```

### Bench Tests (cases.py)

Automated test suite:

```python
# test.py
def test_pad_press():
  surf = Surface()
  surf.start(0, 1, False)  # Strategy 0, page 1, no probes
  
  # Press pad 0
  surf.event(0, 1, 144, 0, 127)  # ms, cable, status, note, velocity
  report = surf.report()
  
  # Verify LED for pad 0 changed
  assert "9" in report  # At least one LED emitted
```

---

## Debugging

### Probe Instrumentation

The `Surface` struct tracks statistics for profiling:

```cpp
unsigned panelDown = 0;      // Pads held
unsigned keyCount = 0;       // Keys held
unsigned attacks = 0;        // Key-on events
unsigned releases = 0;       // Key-off events
unsigned pedals = 0;         // Sustain pedal on
unsigned lifts = 0;          // Sustain pedal off
unsigned launches = 0;       // Clip launches
unsigned hits = 0;           // Note triggers
unsigned bleed = 0;          // Missed events (buffer full)
unsigned blocks = 0;         // Rejected inputs (double-press)
unsigned device = 0;         // USB device enumeration count
```

**To inspect:** Dump `Surface` struct to serial/USB CDC.

### LED Verification via Camera

R20 and R110 used a webcam to verify LED output:

```
# Physical mk2 RGB map
Pad 0 (bottom-left): Black (off) or color
Pad 7 (bottom-right): Expected color
Pad 32 (top-left): Expected color
Pad 39 (top-right): Expected color
```

Compare with render output. See [labs/probe-hub/BENCH.md](../environment/BENCH.md) for camera setup.

---

## Integration Checklist: Firmware

### Add a New Page (e.g., Effects Chain)

1. **Define page controller** in `r110/show.hpp`:
   ```cpp
   namespace pages::effects {
     void draw(Panel &p) {
       // Render 5 effect slots (pads 10–14)
       // Show effect type as brightness
     }
     void input(Input gesture, int value) {
       if (gesture == Input::PadDown && n < 5) {
         selected_effect = n;
       }
     }
   };
   ```

2. **Register in page list** (`Picker`):
   ```cpp
   pick.page = 5;  // Effects
   pick.draw(panel);  // Call pages::effects::draw()
   ```

3. **Connect to Session module** (Session owns effect data):
   ```cpp
   session.setEffect(selected_effect, effect_id);
   ```

### Add a New Engine Module (e.g., Mixer)

1. **Define data struct** (C++):
   ```cpp
   struct Mixer {
     float fader[8];
     unsigned record_track;
     void edit(unsigned track, float level) { fader[track] = level; }
   };
   ```

2. **Publish snapshot** (for browser):
   ```cpp
   struct Snapshot {
     Mixer mixer;
   };
   snapshot.mixer = {/* current state */};
   send_to_browser(snapshot);
   ```

3. **Connect via page** (Surface → Page → Session):
   ```cpp
   session.mixer.edit(track, level);  // Page calls this
   ```

---

## References

- **R110 alpha build**: `labs/apc-emulator/r110/`
- **Surface reference** (R85): `labs/apc-emulator/r85/surface.hpp`
- **APC protocol**: `PROTOCOL.md` (Akai Communications Protocol v1.1)
- **Pico SDK**: https://github.com/raspberrypi/pico-sdk
- **TinyUSB**: https://github.com/hathach/tinyusb
