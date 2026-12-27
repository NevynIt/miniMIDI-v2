# D12 · Approved for offline use

Header SHA-256 `0b65af1c41f5fbd8d46cc73a6bccc7a7b1669f3f5c78ad164d7372810b475492`

| Artifact | Revision |
|---|---|
| Header and acceptance | 70b75eeac448d32d28d97efc2cfab1c1996a0823 |
| Planner approval | 41419f747ebfb1f36922dfce34ce49d6746902af |
| Runtime approval | b41958d7a2205ea3342bd4a1ecac5d11e56abe10 |
| Consumer approval and playback | 716291f2c8cef6c8d52840bca917bff6a0220ec5 |

1. **Independent extension passed.** A 12-byte record reached two subscribers at block 12 despite different windows. A retry after a priming gap affected only the shorter window.
2. **Remove examples passed.** The header compiles with D01 alone. Codecs, delivery simulation and musical choices stay with consumers.
3. **Coverage passed at contract level.** See the inventory below and acceptance.md for stopped replacement, timing, recovery and local history. R280 used a resident receiver and prior probe assistance on reduced lanes. Autonomous cold boot, full-width TDM, hardware timing and V08 remain unqualified.
4. **Uniform planning passed.** Check masks per lane and unique source identity across each decoder's inputs. Two lane-local maps can both fit and still deliver the wrong value. Reject ambiguous combinations offline. Bound all attempts including retries.
5. **Unused cost passed.** Local processors need no remote state. Each subscriber pays for its chosen window. One and two slots with 64-byte payloads cost 120 and 184 bytes on the test host. The extra slot can avoid retaining and retrying an early packet. Copy work scales with payload size per accepted transfer.

The following coverage comes from draft 4cdc1ff557683dd81ec6d9d13ed9358a1cf18b58.

## Compute A0 constraints

The b3275158 engineering floorplan is a proposal. Base provides slot grants and clocks. One discovery module has four logical RP2350A nodes. N0 boots from local NOR and may process audio. Flashless N1–3 require N0 bootstrap. No routing of all worker audio through N0. Optional PSRAM is manifest-dependent. Verify ROM probing, QMI initialization, mapped capacities, reset behavior and power sequencing independently. Never assume a second QMI chip doubles bandwidth.

Candidate GP2–5 observe the four shared MCU_D lanes. GP14 and GP15 receive bit and frame clocks. Base supplies 12.288 MHz and 48 kHz, eight 32-bit words per frame per lane with upper PCM16 and lower message16. No automatic lane per chip. D12 uses one writer per active lane until guarded handoffs are qualified. Codec nets pass through. PIO direction controls drive. RESET_RELEASE on GP29 is sensed, with no external output-enable gate. Boot as inputs. Verify high impedance and behavior on lost clocks before any reassignment. The old 64-frame bench target does not supersede 32-frame PB.

N0 candidate GP16 is common SWCLK, GP17–19 are separate SWDIO, GP20–22 control worker RUN via open-drain reset circuitry. Only one active debug transaction. Verify isolation of other branches, default held reset and RP2350 dormant activation. Keep GP26/27 local I²C and GP28 shared IRQ constraints. A resident replacement receiver cannot bootstrap itself. No additional pins, blind memory discovery or background debug bandwidth assumed. Controlled TDM staging is optional. Its receiver, protected stack, grant path, staging space and transfer traffic must survive the operation independently of the code being replaced. R280 demonstrates feasibility after bootstrap only.

## External comparison · accessed 2026-12-27

* [Raspberry Pi RP2350 datasheet, debug architecture](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=86) describes the shared debug port and dormant power-up state. Use RP2350-aware bootstrap and verify actual wiring. This says nothing about autonomous N0 implementation or board electrical qualification. Moving vendor document, reference only.
* [IETF RFC 3550 §5.1](https://www.rfc-editor.org/rfc/rfc3550.html#section-5.1), July 2003. Its distinction between sampling time and packet arrival supports source stamping. Use the existing absolute block and epoch domain instead of RTP sequence recovery, playout estimation or session machinery. Reference only under the RFC notice.

No third-party implementation or text imported. The five Firmware bundles carry MIT notices. Earlier sources inform behavior only.

## Profile replay

Tracks chords, sustain and independent releases and Rhythm flips, retriggers and choke require different peak event and asset budgets. Preserve seeded choices, automation, chain boundaries and ordered frame 31 to 0 delivery. Budget asset prefetch before a remote flip. A missed cut must not backdate an event. Pin the previous assets until all readers and transfers retire. Keep original archives, opaque bytes and pre-save loss consent in the D11 path. R187–203 first-pattern and sample projections are not proof of complete distributed replay. V08 remains open. Use the same records for both profiles and unrestricted projects.

## Inventory

The 57 unit rows are joined against 90 primary assignments in inventory 03 and 07. Direct identifies D12 use. Compose identifies the other owner. Local work needs no remote calls. Coverage is by inspection unless named in the probes.

| Unit | Capabilities | Entries | Boundary |
|---|---|---|---|
| P01 · MIDI transforms and event routing | M14, M15, M16, M17, M18 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P02 · Timed MIDI generators | M19, M35, M36 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P03 · Audio mixer and conditioning | M20, M22, M23 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P04 · Modulation processors | M24, M25, M26 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P05 · Musical transport and sync | M28, M29 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P06 · Sequencer and automation player | M30, M34, M37 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P07 · MIDI history and record tap | M33 | PB | Direct · ordered D02 records, shared frame identity and release recovery |
| P08 · Reference synth and voice primitives | M50, M53, M54, M55 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P09 · FM and phase-modulation synth | M51 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P10 · Additive, harmonic and formant synth | M52 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P11 · Sample and GM playback | M56, M58 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P12 · Drum instrument and kits | M57 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P13 · Instrument rack and layered voice engine | M49, M59 | PB | Compose · D03R private voices, fresh attack on rejoin, D07 asset pins |
| P14 · Delay and modulated delay effects | M60, M62 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P15 · Reverb and spatial return | M61 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P16 · Amplitude, nonlinear and dynamics effects | M63, M64 | PB | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P17 · Resample and PCM conversion | M65 | PB / Callable | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P18 · Audio analysis and test signals | M66 | PB / RR | Direct · receiver-local PCM or whole modulation, D01 history and lead |
| P19 · Legacy DSP-VM and interpreted MSP | M68, M69 | PB if qualified | Compose · node-local runtime, declare mixed streams separately |
| P20 · Mixed-I/O native reference and extension SDK | M70 | PB / RR / Callable | Compose · node-local runtime, declare mixed streams separately |
| P21 · Audio capture and tape runtime | M78, M79 | PB | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P22 · MIDI–CV/Gate mapping | M84 | PB | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P23 · Network and MIDI Room coordinator | M90 | RR | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| P24 · Stream and prefetch manager | M77 | RR / mandatory service | Compose · D05 transfers, D07 deadlines, explicit network clock bridge |
| I01 · APC Key 25 surface | M39 | RR / PB if required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I02 · P85 Wrap and generic piano surface | M40 | RR / PB if required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I03 · Local panel and gesture surface | M41 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I04 · Key Lights and pixel/LED feedback | M42, M47 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I05 · HID/XY modulation surface | M43 | RR / PB as required | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I06 · Web/desktop/mobile session surface | M44 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I07 · LCD HAT surface | M45 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I08 · OLED and text/status renderer | M46 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I09 · Control Learn and gesture macros | M48 | RR / Callable | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I10 · Library browser and mMedia surface | M83 | RR | Compose · D08 ordered controls and applied feedback, stale session rejection |
| I11 · Lua runtime and programmable console | M72 | RR / Callable | Local · offline D09 scripts cannot gate the wire deadline |
| L01 · Patchbay and graph-control library | M13, M21 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L02 · Shared values and parameter library | M27 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L03 · Session and applied-state library | M38 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L04 · Sequencer manager and MIDI editing library | M31, M32 | Callable | Compose · D08 route cut and applied values, serialize remote requests |
| L05 · Asset, program and instrument library | M71, M74 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| L06 · VFS and object-store library | M73 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| L07 · Media import and file codecs | M75, M76 | Callable / offline | Local · pin assets, prepare verified package bytes before deployment |
| L08 · Project persistence, take management and recall | M80, M82 | Callable | Local · pin assets, prepare verified package bytes before deployment |
| E01 · Bootstrap and recovery | M01 | Startup | Compose · resident bootstrap and independent recovery UI |
| E02 · Core runtime / kernel | M02, M03, M04, M05, M06 | PB / Callable / startup | Direct · D06 cursor, D10 stopped groups and per-node start authorization |
| E03 · Early UI / BIOS | M07 | Startup | Compose · resident bootstrap and independent recovery UI |
| E04 · Device and stack registry | M09 | RR / Callable | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E05 · Stack and compute deployment | M10 | Callable / maintenance | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E06 · TDM and remote buffer exchange | M11 | Mandatory service / PB / Callable | Direct · discovery identity, worker ticket, writer ownership and copied streams |
| E07 · Diagnostics and minimal console | M12 | Callable / RR | Compose · offline fault counters, no synchronous logging in PB |
| E08 · Numerical and native primitives | M67 | Callable | Local · include helpers in the linked SRAM closure |
| E09 · Performance and prepared-image manager | M08, M81 | Callable / maintenance | Direct · D06 cursor, D10 stopped groups and per-node start authorization |
| T01 · Configuration compiler and authoring | M85 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T02 · Native compiler, packer and offline linker | M86 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T03 · Resource and timing planner / deployment builder | M87 | Offline | Compose · D10 images and D11 per-node and cross-link checks |
| T04 · Workbench, editor and simulator | M88 | Offline | Compose · replay traces and qualify clocks, isolation, interference and recovery |
| T05 · Test, probe and conformance tools | M89 | Offline | Compose · replay traces and qualify clocks, isolation, interference and recovery |
