# APC Interface Architecture Documentation

This folder contains comprehensive documentation about the APC interface in miniMIDI—how pages integrate, interact, and connect to the engine and hardware.

**Two independent implementations:**
- **RP2040 Firmware (C++)** – Authoritative state, persistent, deterministic latency
- **Browser Host (JavaScript)** – Secondary UI, remote-capable, rich interface

This guide covers both clearly and separately.

## Documents

### 🚀 **Start Here**

#### 1. **APC_QUICK_REFERENCE.md** ⚡
**Quick overview of the whole system.**
- 5-layer stack diagram
- Key concepts (pages, gestures, actions, LED feedback)
- How it works (pad press example with timing)
- Common patterns
- File map and glossary
- **~10 min read**

#### 2. **FIRMWARE_VS_BROWSER.md** 🔀 (NEW!)
**Understand which does what and why they're separate.**
- Quick reference table: Firmware vs. Browser responsibilities
- Detailed data flow: Pad press example (complete timing)
- Why two implementations? (performance vs. flexibility)
- Synchronization strategy (revisions, deduplication)
- Conflict resolution & desynchronization
- FAQ (crashes, latency, unification)
- **~20 min read** · Start here if you're confused about browser vs. firmware

### 📖 **Deep Dives**

#### 3. **FIRMWARE_RP2040_GUIDE.md** 🔧 (NEW!)
**Complete RP2040 firmware implementation.**
- Five firmware layers (transport → input dispatch → surface → pages → session)
- Surface state machine (gesture ownership, LED rendering)
- Page controllers (Mixer, Patchbay, Files, etc.)
- LED feedback encoding (brightness, palette, animation)
- Revisions & hardware variants (R85, R101, R110, R136, R169)
- Persistence & synchronization (SD card, revision tracking)
- Class patterns (ownership, deduplication, revision tracking)
- Building & testing (emulation, bench, live hardware)
- Debugging & probe instrumentation
- Integration checklist (add page, add engine module)
- **~45 min read** · Essential reading for firmware development

#### 4. **APC_INTERFACE_GUIDE.md** 📚
**Comprehensive browser + architecture guide.**
- Shared language glossary (16 terms)
- Five-layer architecture overview
  - Layer 1: Hardware (APC Key 25 mk2)
  - Layer 2: Firmware (apc_surface module)
  - Layer 3: Browser controller (pages + state machine)
  - Layer 4: Bridge adapter (action translation)
  - Layer 5: Engine (C++ authoritative state)
- Persistence & state flow
- Class patterns used in miniMIDI
  - Page factory pattern
  - Context object (ctx) pattern
  - Gesture ownership pattern
  - LED feedback deduplication
  - Revision-linked acknowledgment
- Integration checklist (add new page, add engine module)
- Debugging & inspection guide
- **~30 min read** · Best for browser/bridge development

#### 5. **APC_CODE_EXAMPLES.md** 💻
**Concrete code examples for each layer.**
- Hardware layer: MIDI message format
- Firmware layer: C++ Surface struct and refresh loop
- Browser controller: Page factory, state machine, LED refresh
- Bridge adapter: scoreView, scoreCommands, rigView, rigDispatch
- Engine layer: Sequencer C++ with put/edit/erase
- Full integration example: Adding a clip launcher page
- Debugging tips with real console commands
- **~30 min read**

## Visual Diagrams

The `/images/` folder contains generated diagrams:

1. **image-8e7bb7e571801f47.png** – Full APC integration architecture (layer overview)
2. **image-3c6eee91e13bec98.png** – Pad press sequence (complete interaction flow with timing)

## How to Use These Docs

### I want a quick overview
→ Read **APC_QUICK_REFERENCE.md** (10 min)

### I'm confused: firmware vs. browser?
→ Read **FIRMWARE_VS_BROWSER.md** (20 min) · NEW!
→ Shows clear responsibilities, synchronization, and why there are two

### I need to understand RP2040 firmware implementation
→ Read **FIRMWARE_RP2040_GUIDE.md** (45 min) · NEW!
→ Complete guide to Surface, pages, LED feedback, persistence

### I need to understand browser implementation
→ Read **APC_INTERFACE_GUIDE.md** § "Layer 3: Browser Controller & Pages" (20 min)
→ Then **APC_CODE_EXAMPLES.md** § "Layer 3: Browser Controller & Pages"

### I need to add a new page (firmware)
→ **FIRMWARE_RP2040_GUIDE.md** § "Integration Checklist → Add a New Page"
→ Code is in `labs/apc-emulator/r110/show.hpp`

### I need to add a new page (browser)
→ **APC_CODE_EXAMPLES.md** § "Full Integration Example"
→ **APC_INTERFACE_GUIDE.md** § "Integration Checklist → To Add a New Page"

### I need to add a new engine module
→ **FIRMWARE_RP2040_GUIDE.md** § "Integration Checklist → Add a New Engine Module"
→ Or **APC_INTERFACE_GUIDE.md** § "Integration Checklist → To Add a New Engine Module"
→ Understand the bridge pattern in **APC_CODE_EXAMPLES.md** § "Layer 4: Bridge Adapter"

### I'm debugging a problem
→ **FIRMWARE_RP2040_GUIDE.md** § "Debugging" (if firmware)
→ **APC_INTERFACE_GUIDE.md** § "Debugging & Inspection" (if browser)
→ **APC_CODE_EXAMPLES.md** § "Debugging Tips"

### I want to understand persistence
→ **FIRMWARE_RP2040_GUIDE.md** § "Persistence & Synchronization" (SD card, revision tracking)
→ **FIRMWARE_VS_BROWSER.md** § "Synchronization Strategy"
→ **APC_QUICK_REFERENCE.md** § "Persistence & Synchronization"

### I want to know why the design is this way
→ **FIRMWARE_VS_BROWSER.md** § "Why Two Implementations?"
→ **APC_QUICK_REFERENCE.md** § "Why This Design?"

## Key Takeaways

1. **Five independent layers**: Hardware → Firmware → Browser → Bridge → Engine
2. **Stateless pages**: Pages compute their view fresh from engine state every render
3. **LED deduplication**: Only changed LEDs are sent to hardware (~95% bandwidth reduction)
4. **Gesture ownership**: File browser can claim pads without interfering with page dispatch
5. **Revision tracking**: Engine includes revision number for acknowledgment verification
6. **~40–100ms latency**: From gesture to visual feedback (one refresh cycle)

## Glossary

| Term | Definition |
|------|-----------|
| **Page** | UI context (Mixer, Patchbay, etc.). Stateless; computed fresh each render. |
| **Surface** | The APC hardware. 40 pads, 8 knobs, 1 panel input, 1 LED output. |
| **Gesture** | Raw panel input (pad press, knob turn). |
| **Action** | Structured intent (e.g., `{type:"launch",track:0,slot:1}`). |
| **Snapshot** | Serialized engine state passed to browser. Read-only. |
| **LED Feedback** | Separate MIDI output stream encoding rendered pad state. |
| **Bridge** | Adaptation layer translating actions to engine API calls. |
| **Owned State** | Data a module controls and is responsible for. |
| **Revision** | Unique ID on edits for acknowledgment tracking. |

## File Map (miniMIDI Repository)

| Path | Purpose | Layer |
|------|---------|-------|
| `firmware/modules/apc_surface/` | Firmware APC module | 2 |
| `firmware/modules/web_surface/` | Web MIDI adapter | 2 |
| `labs/apc-emulator/web/surfaces/controller.js` | Page state machine | 3 |
| `labs/apc-emulator/web/surfaces/pages.js` | Page factories | 3 |
| `labs/apc-emulator/web/surfaces/bridge.js` | Action translator | 4 |
| `labs/apc-emulator/r85/surface.hpp` | Bench Surface (R85) | 2 |
| `labs/sequencer/src/lab.cpp` | Sequencer engine | 5 |
| `labs/patchbay/src/engine.cpp` | Patchbay/mixer engine | 5 |
| `labs/orchestration/PLAY.md` | Session handoff protocol | Integration |

## Patterns from mattpocock/skills

This documentation follows patterns from [mattpocock/skills](https://github.com/mattpocock/skills/tree/main/skills/engineering):

- **Glossary first**: Define terms before explaining architecture
- **Layer by layer**: Break complex system into independent layers
- **Code examples**: Show, don't just tell
- **Integration checklist**: Practical steps to extend the system
- **Debugging guide**: Real commands and inspection tools
- **Why this design?**: Explain trade-offs and decisions

## Related Resources

- [miniMIDI labs/apc-emulator](../labs/apc-emulator/) – Working reference implementation
- [mattpocock/skills/engineering](https://github.com/mattpocock/skills/tree/main/skills/engineering) – Engineering patterns used here
- [Session handoff protocol](../labs/orchestration/PLAY.md) – How APC syncs with engine
- [APC Surface Module README](../firmware/modules/apc_surface/README.md)
- [Web MIDI Surface Module README](../firmware/modules/web_surface/README.md)

## Questions?

1. **What's this layer for?** → APC_INTERFACE_GUIDE.md § "Layer X" section
2. **Show me code** → APC_CODE_EXAMPLES.md § "Layer X" section
3. **How do I add X?** → APC_INTERFACE_GUIDE.md § "Integration Checklist"
4. **How do I debug X?** → APC_INTERFACE_GUIDE.md § "Debugging & Inspection"
5. **Why is it designed this way?** → APC_QUICK_REFERENCE.md § "Why This Design?"

---

**Version**: 1.0  
**Updated**: 2026-12-22  
**Scope**: miniMIDI APC interface architecture  
**Audience**: Backend engineers, firmware developers, UI builders
