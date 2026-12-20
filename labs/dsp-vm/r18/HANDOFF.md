# R18 → Studio, R29 and the placement model

**Scope** — Live replacement on the six-voice A rack and mono insert X in one Studio process. [Try it](https://ai.dweomyr.it/minimidi/dsp-vm/live-edits.html) · [Measurements](README.md) · [Command tests](session.cjs)

## Bring the experiment into one build

From `labs/dsp-vm` run `bash r18/integration.sh` with R08 commit `68a258cb8d291e708386e02ea72895a77140dd26` available locally. [prepare.py](prepare.py) checks the source hashes and generates the rack hooks. [integrate.py](integrate.py) applies the hooks and links [Live](live.cpp), the [desk adapter](port.inc) and the [command handler](commands.inc) into a private copy under `build-r18/full/labs/usb-descriptors`. The unmodified Studio loader decodes the shadow with isolated defaults and IDs. No separate firmware, new transport, controller requirement or edits to another checkout.

The complete worker and both ELFs use the same Studio session dispatcher. Only the simulator counts C++ heap requests. The live DSP Lab page uses a smaller WASM host with the same C++ assembler, transfer, loader, renderer and transition code. All tests are offline. There is no physical firmware handback or timing claim.

## Rehearse a change

[session.cjs](session.cjs) contains executable commands, packet sizes, the virtual controller disconnect and the switch back to Afterglow. The worker accepts unprefixed strings. The Studio console prefixes commands with `@`. These additions exist only in the R18 integration build.

1. Select `show 1`, then `quiet`. With the transport stopped, load A and X once through the original `upload`, `chunk` and `install` sequence. A is slot 1 and X is slot 4. Use `edit on` to enter the rehearsal before playback. Entry parks the engine, clears its frame counter and sets an isolated dry-left and wet-right desk. Then use `follow` and `start`.
2. While playing, send `upload 1 911` followed by `chunk OFFSET HEX` with contiguous byte offsets and lowercase hex. Use `edit keep` to retain this A packet. Then send `upload 4 481` and X chunks. Send `edit stage 3`. A malformed X rejects the pair. For a single slot, just upload one complete image and stage with mask 1 for A or 2 for X. Skip `edit keep` for single edits.
3. At render frame 23,360 use `edit go 10 1` to transfer both at 24,000. At frame 95,360 send `edit back 10 1` for rollback at 96,000. The first number is the delay in complete 64-frame blocks from the observed render head. The second selects new notes (0), transfer (1) or fade (2). The page instead chooses an aligned absolute frame in the same engine. A missed boundary never chases the change.
4. Read `edit status` for the next frame and state. States are idle (0), staged (1), queued (2) and draining (3). Use `status` for the four image IDs. `edit discard` drops an unarmed candidate. Detachment clears partial packets. A validated edit and the score do not require a connected editor.
5. Recall another cover with `show 5` to drop all rehearsal state. A full factory rebuild releases the retained VMs while parked. Rehearsals are volatile. Snapshot, boot save, direct install, bank and slot replacement are blocked during rehearsal so saved bytes cannot silently disagree with the running images.

| Slot | Original ID | Edited ID | Bytes per image |
|---|---|---|---:|
| A · Glass Tide → Softer Tide | `98e6f616` | `fb5cc442` | 911 |
| X · Velvet → Dark Velvet | `624d6960` | `1c0ce14d` | 481 |

The IDs are the little-endian 32-bit DVM checksums. Source match means the draft compiles to the active ID. The editor keeps the source text separately. The off-device assembler accepts up to 8,192 source bytes here. Each Studio transfer holds at most 2,048 image bytes. The paired adapter adds one static 2,060-byte transfer object.

## Timing contract

- [Glasshouse-1](glasshouse.csv) comes from R04 `b7df872a2384c44e292b98073bbddb7a1c6ced1c`. Read by run, frame and order at 48 kHz. This excerpt repeats from frame 264,000 every 153,600 frames. At 288,000, bind the score's instrument 11 and effect 21 to A and X before CC74 and the new attack. The note-off at 295,200 is offset 32. A jump skips the edit. The editor uses the slot-1 note/CC lane and this binding only. Route and program changes are outside the fixed desk.
- [Glass Tide](results/glass.csv) runs the actual R08 sequencer and Patchbay. Compare the reference against the three transitions with the same desk for 1,596,800 frames each. Each timeline has 21 cues and 463 engine events. Check seven consecutive blocks centered on activation and rollback. Detach the simulated controller at 96,640. The six cover regression checks use the stock desk on each unedited cover.
- The control side validates one private candidate and preflights a note-on and release for A. The render side publishes before boundary MIDI. One previous version can be restored. An invalid edit leaves it available. A new stage waits for a fade or old voices to finish. New-notes rollback can reverse ownership while the old voices ring. The one-shot check cannot rule out every future data-dependent VM fault.
- **New notes** retain per-voice VMs and split sends by physical voice until the next attack or sleep. The prior X receives another 64 blocks of silence after its last owner, a bounded 85.33 ms drain appropriate to these filters. Do not infer an unlimited reverb tail.
- **Transfer** copies non-parameter registers, phase, envelope, indirect selectors and pole history. New defaults take effect, then later CCs win. Register descriptions, buffer layouts, effect kernels and CC bindings must agree. Private tables and curved parameters fall back to another policy. The author still owns the musical meaning of register reuse.
- **Fade** uses both renderers for exactly four blocks, with old and new endpoints included. Matching layouts carry state. A different layout retriggers held and sustained notes and retires old release tails over the fade. The fade never replays past MIDI.
- Reserve setup and release work outside render. The 24 KiB Studio workspace is shared with setup and projects. The sample desk is fixed during this trial. General routing edits, persistence of live images, flash or SD arbitration, the 32-bit frame rollover, board stack watermarks, bus contention and transport deadlines still need separate integration checks. Keep this experiment away from a saturated RP2040. [Memory and CPU evidence](README.md#space-and-time) separates simulator payload, static link spans and older board measurements.
