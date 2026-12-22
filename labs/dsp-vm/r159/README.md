# R159 · A rack that can change sound under a held chord

Hold two Tines notes with the pedal. Select Cascade. A new key and a kick enter together while the old notes keep their sound. Lift the pedal, swap Brass to Velvet mid-note and finish on Hybrid. [The 27 actions](take.cpp) run at exact 48 kHz frames. The last 50 ms are silent.

## R164 quick start

In the staged R159 folder run `bash smoke.sh`. Copy **runtime/** as a unit. Either add that directory with CMake and link target `mm159`, or compile its **engine.cpp only** as a separate C++20 translation unit. Use C++17 or newer for the player, with runtime on the include path. No lab headers, file API, heap, SDK, generated files from another checkout or target macros are needed. The embedded DSP implementation has a private namespace. Keep normal C++ static initialization, including the native kernel registry, before using it. See [example.cpp](example.cpp) or the staged reference/example.cpp.

```cpp
#include "rack.hpp"
using namespace mm159;
static Rack<6,4> rack;                       // 6 voices, 4 program pages
// During setup
auto kit = rack.enable(10);                  // check Status::ok
auto bass = rack.load(2, Sound::Velvet);
auto cap = rack.configure(1, 2, 4);          // reserve two, allow four
// On the audio owner, render up to each event, then dispatch in order
auto rc = rack.send({rack.frame(), 1, 0x90, 60, 96});
int16_t lr[96];
rack.render(lr, 48);                        // interleaved L,R signed PCM16
auto changed = rack.load(1, Sound::Cascade);
if (changed == Status::ok) rack.send({rack.frame(), 1, 0x90, 67, 96});
// Always forward both releases. Show reason(changed) on failure.
```

- **Clock** · Split blocks at events. The first frame is zero. `send({frame, slot, status, a, b})` rejects past and future timestamps. Same-frame messages apply in caller order. `tick()` returns one Stereo. The caller owns summing, headroom, storage, muting, peripherals and time. One owner serializes all operations. Panic clears voices, pairing, pedals and effects immediately while preserving the sample clock, assignments and active programs.
- **Destinations** · Use R158 one-based internal cables as slots 1–16 according to the saved patchbay route. Only slot 1 boots active. Slot 10 defaults to Kit. Status low nibble is ignored. Merged pitches release FIFO without device identity, including dropped attacks. Keep alternate sources on different cables to distinguish them. Forward note off and zero-velocity note on even after disable or theft. At disconnect forward the graph's paired releases. Use `releaseSlot(s)` only when resetting the **whole** destination stream. CC123 resets that slot with a release and CC120 cuts it. CC64 sustains, CC7 sets slot volume, CC74 colour, CC10 pan and CC71/72 the two insert knobs. Unsupported messages return a status.
- **Programs** · MIDI PC data1 is zero based in the table below. Supply data2 zero. A successful `load` publishes a complete patch at the cursor. Held notes keep their old page, knob snapshot and effect history through release. Slot volume and sustain remain shared. Check `applied(s)`, `assigned(s)`, `sounding(voiceIndex)`, `voices()`, `layout()` and `demand()` for actual feedback. Copy snapshots before subsequent edits. Assignment and volume survive disable. For portable save store the exact 347 bytes at `*applied(s)` including current patch knobs, plus the slot ID, enable flag, separate CC7 value, voice limits and desired mode. Reload on a fresh rack at setup. Do not serialize the object or pointers. The project owns external records across unload.
- **Switching** · `disable(s)` deliberately cuts that slot. `enable(s)` restores its assigned stock sound. Reload custom data with `load(s, bytes, size)`. For deliberate single mode use `select(s, *stock(Sound::Brass), Mode::single)`. This unloads other slots on success. Use `Mode::multi` to resume adding. Neither mode edits routing.
- **Capacity** · Use fixed `configure(s,k,k)`, shared `configure(s,0,N)` or hybrid `configure(s,min,max)`. Active minima cannot exceed N. A limit below the current voice count is refused. Unreserved capacity can be borrowed. Eligible released voices are stolen first. A stolen note's later off cannot kill its replacement. At 65,535 outstanding attacks of one pitch the FIFO latches until stream reset.
- **Refusal** · Publish UI and project changes only on `Status::ok`. Show `reason(rc)`. Memory means disable a chosen instrument. Draining means wait for holds or tails. Voices means lower a guarantee or wait before reducing a limit. Busy on attack means no eligible voice or full FIFO. Unavailable, malformed, unsupported and time are separate from capacity. Old notes and routes survive failed loads. No implicit eviction, fallback sound or retry.

## Factory and portable programs

| PC | Sound | Source | Ordered inserts |
|---|---|---|---|
| 0 | Tines | Native two-operator FM | dry |
| 1 | Script | R16 FM expressed in VM arithmetic and table lookups | dry |
| 2 | Brass | Native six-operator FM algorithm 5 | dry |
| 3 | Cascade | Script | native drive → VM Shade |
| 4 | Velvet | Native six-operator FM algorithm 1 | VM Shade → native drive |
| 5 | Kit | FM pitch dive with seeded percussion noise | native pole |
| 6 | Hybrid | VM calling the native FM2 kernel | dry |

Staged factory/*.m159 files are [Patch](engine.hpp) records. Byte layout is version 1, colour, pan, two amounts, then three 114-byte units. A unit is kind, instruction count, four little-endian 32-bit literals and up to 24 four-byte DVM instructions. Native units resolve installed kernel numbers, with zero instructions. A VM unit uses 255. Storage supplies bytes, handles integrity and owns the name. The rack validates and copies everything needed. Exported time-critical programs contain no executable machine addresses. The native kernels are linked into each build. New native machine code requires a build. Arbitrary platform binaries are outside this portable format.

The installed VM profile uses [R16's script and pair](../r16/) and [Shade](shade.dsp) assembled with the production assembler. [extract.py](extract.py) shares the pitch table and instruction cases with src/vm.cpp. The compact dispatcher binds i0 and i1 to the shared packed FM base and delta. See [engine.cpp](engine.cpp) for the full accepted opcode set and operand checks. One sample hook, r0–20, temporary X/Y/Out cleared each frame, mono write then ret. No branching, arbitrary buffers, MIDI hooks or entire Studio packages. Voice registers start as FM triples with r5 driven by colour. Insert r1 receives its knob. An independent `Insert` can load a validated unit and process an external mono bus with `tick(sample, knob)`. Use one instance per channel. Insert replacement resets its history. For ringing patches use the rack's complete page swap. Its 4,096-frame full voice release is followed by a bounded 128-frame insert fade. Long delay returns belong on a separate bus.

## Measured limits and replay

[Raw checks and timings](results/check.txt) · Fixed16, 32-bit phase, 48 kHz. No hardware run. No PSRAM assumed.

| Build | Player bytes | Evidence |
|---|---:|---|
| Desktop 4 voices / 3 pages | 6,864 | 27 events, peak 4 voices, peak PCM 6,830 |
| Desktop 16 / 16 | 15,264 | same stereo bytes and event trace |
| Standalone Wasm 4 / 3 | 6,864 | Node blocks 1, 32, 48, 127 and 256, offline Chromium 48 |
| Cortex-M0+ code on M0 emulator | 6,864 | 20,760 flash bytes, 8,160 BSS, 896 stack watermark |
| Cortex-M33 emulated | 6,864 | 17,640 flash bytes, 8,160 BSS, 888 stack watermark |

The example with six voices and four pages reserves 7,648 bytes. The base is 4,768 bytes including R148's 4,352-byte FIFO. Each program page costs 528 bytes and each voice 128. These are simultaneous reservations, with no second heap budget. Use one extra page for a held swap. SRAM for both Arm tests was capped at 12 KiB, including the caller, a 1,024-byte output buffer, registry and 4 KiB stack reservation. Flash includes the test score and negative preflight. Watermarks cover the executed paths only. The Wasm fixture reserves two linear memory pages and has no imports. Emulator results establish correctness and footprint only. Choose a measured CPU allowance separately on the integrated target.

The common reference is 48,000 stereo frames of little-endian PCM16. SHA-256 `4833e3930323775e8f6932ebf2bae0712b9a7593e1dfaceac5aba6254ca7740d`. Ordered event and occupancy trace `db7d47f5` uses 32-bit FNV-style accumulation in [take.cpp](take.cpp). [preflight.hpp](preflight.hpp) exercises guarantee, memory, invalid code and draining refusal, recovery and Panic on each constrained run. The larger desktop comparison uses the performance only.

- Full VM comparison covers 79,488 samples plus state for Script, Hybrid and Shade. Two-note Tines, Script and Hybrid have identical PCM. Reversing the native and VM inserts changes the render. Six refused edits under notes matched an untouched control for 10,000 stereo frames. The old chain matched an unswapped control for 9,100 frames through release.
- Desktop timings in the log cover 2,000 renders of 48 frames with four voices, retriggered every 64 blocks on a Ryzen AI MAX+ 395. Wall time excludes retriggers and loading. OS noise affects maxima. The explicit RAM, voice and opcode checks do not claim a CPU deadline.

## Reproduce from labs/dsp-vm

Run `bash r159/check.sh --host` with GCC 12 or newer and Python 3. Run `bash r159/check.sh` for sanitizers, Arm GNU, Python Unicorn 2.1.4, Emscripten, Node and Playwright Chromium. Set PYTHONPATH to an installed Unicorn if build-r132/tools is absent. All checks use local digital buffers. Run `bash r159/export.sh /absolute/fresh/path` for a new ready-to-link export. The staged source/ directory contains the rebuild subset. Copy it to a working directory before running checks and keep the exported license and NOTICE. The test Arm ELF files have a synthetic linker map and no board startup. Never flash them.

The voice policy adapts R148 voices.hpp (SHA-256 `0c93d8c40b7527a6730c031f5e0856dbacba9b7b2be9c301b530d912862e914d`) under the mm159 namespace. Additions cover empty boot, configuration and explicit stream reset. The original FM and numeric credits travel with the export.
