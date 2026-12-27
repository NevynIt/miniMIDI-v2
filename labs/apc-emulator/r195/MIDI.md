# Circuit MIDI boundary

## Evidence and scope

Novation [Tracks Programmer’s Reference V3](https://fael-downloads-prod.focusrite.com/customer/prod/downloads/circuit_tracks_programmer_s_reference_guide_v3.pdf) pages 3–8 and 10–15, [Rhythm Programmer’s Reference V5](https://fael-downloads-prod.focusrite.com/customer/prod/downloads/circuit_rhythm_programmer_s_reference_guide_v5_2.pdf) pages 3–6. See also the [Tracks user guide v3](https://fael-downloads-prod.focusrite.com/customer/prod/downloads/circuit_tracks_user_guide_v3_en.pdf) pages 34–37, 57–59, 85 and 102–107 and [Rhythm user guide](https://fael-downloads-prod.focusrite.com/customer/prod/s3fs-public/downloads/Circuit%20Rhythm%20User%20Guide%20v1.0%20English%20-%20EN.pdf) pages 43–44, 63 and 88–93. Source hashes in guides.sha256. Versions are document versions, not tested firmware. No original Circuit, Components service, firmware-specific port enumeration, device echo or LED reaction assumed.

## Wire map

Channel numbers below start at 1. Data bytes and storage slots start at 0. Hex examples use two digits. This is a routing subset and lookup guide, not a declaration that all parameters transmit and receive symmetrically.

| Area | Tracks | Rhythm |
|---|---|---|
| Channel defaults | Synths 1/2, MIDI lanes 3/4, four drums together on 10 | Parts 1–8 on 1–8. Global channel 16 notes 36,38,40,41,43,45,47,48 trigger parts 1–8 |
| Notes | MIDI 1 on ch3, middle C at velocity 96 is 92 3C 60. Drum notes 60,62,64,65 on ch10 | Part 1 middle C is 90 3C 60. The ch16 shortcut is a separate trigger map, not guaranteed transmitted notes |
| Performance CC | MIDI template defaults 1,2,5,11,12,13,71,74. Templates are editable. Synth macros 80–87. Synth filter 74/71. Drum selects 8,18,44,50 for values 0–63 | Tune, start, length, slope, distortion, high pass, low pass and resonance use 21–28. Level 29, pan 30, sends 31/32. Sample choice 8 for 0–127, playback mode 12, reverse 14, choke 15, slice 16, slice count 17 |
| Globals | Ch16 master filter 74/71, synth levels 12/14. Delay feedback NRPN 1:8, reverb decay 1:19, FX bypass 1:21 | Master filter 79/71. Dipper source through depth NRPN 1:0–4. Delay feedback 1:8, reverb decay 1:19. Grid effects include Beat Repeat CC39–41. CC64 is Phaser Centre here, not a generic sustain assignment |
| Programs | Ch1/2 program 0–63 selects a synth patch. Drum choice uses CC | No per-part synth program assumed. Select samples by CC |
| Projects | Both models use ch16 program 0–63 for immediate and 64–127 for queued. CF 02 and CF 42 address index 2 | Queue timing, launch state, Pack switching and project contents cannot be inferred from that event |

Parts can be reassigned to channels 1–15. Channel 16 is reserved. Use one explicit endpoint, not both a USB route and a DIN mirror. Treat USB MIDI and the DIN interface as distinct IDs. DIN In receives, Out transmits, Thru normally repeats input electrically and can instead duplicate Out. Neither Thru mode acknowledges a change. The templates and channel choices must be verified before trusting these defaults. MIDI output does not imply audio routing. Use separate audio paths.

Setup pads 25/26, 27/28, 29/30, 31/32 control receive/transmit for notes, CC, programs and clock respectively. Clock Rx off selects internal timing, on permits external sync over USB or DIN. Clock Tx can forward the selected clock on both outputs. Disable it on the follower. Keep analog Sync Out and its selectable rates separate from MIDI F8 (24 per quarter). FA starts from zero, FB continues, FC stops, F2 low/high carries 14-bit song position in six-clock units. Both charts list F3 Song Select but provide no basis to treat it as a Pack load. The adapter ignores F3 and unsupported traffic. Realtime bytes must already be separated from other messages by the transport.

For NRPN, the prototype emits CC99 high, CC98 low and CC6 value on the same channel. Example Tracks project reverb decay BF 63 01, BF 62 13, BF 06 40. Selection state is per port/channel and cancelled by RPN selection. Only coarse values are modelled. No CC38, incremental entry, assumed Rhythm effect channel or automatic dispatch. Rhythm p3 disagrees on Tune limits between the macro and sampler tables. Do not normalize its extremes or assume zero reflects a default. Programs and NRPN are reported as intentions by input(), never auto-loaded.

## SysEx and feedback

Tracks current patch query F0 00 20 29 01 64 40 pp F7 uses pp 00 or 01. Either input can accept the query, replies use **USB only**. A 350-byte current patch reply has command 00 at offset 6, part at 7, reserved zero at 8, 340 seven-bit bytes at offsets 9–348 and F7 at 349. Sending the response back replaces live RAM. Command 01 can overwrite flash. Never echo dumps. The guide suggests at least 20 ms between messages and about 10 ms after a patch change before a dump request. Busy units may ignore requests. The demo only inspects local current-patch files. No device requests, writes, inferred Rhythm SysEx or project dumps.

One R187 entry, Tracks/02_Shadow Child/Patches/09_PATCHBANK.cpb, offsets [0,340), begins 53 69 6E 65 and has maximum byte 127. Its length and range fit a payload. That does not establish a safe conversion. Larger banks are not concatenated blindly. See evidence.txt for hashes. Read-only NCS preview draws on [Namir Sayed-Ahmad Baraza's parser](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/src/circuit_tracks/ncs_parser.py) via R188 and R189 independent Rhythm findings. See TOOLS-LICENSE. No proprietary files included.

No arbitrary pad-colour, button-light or remote display protocol appears in these guides. The units own their views and local indicators, including Tracks macro brightness. A parameter message may affect the sound. Its display, pickup, automation and retransmission behaviour require testing. A successful send is not confirmation. Do not emulate an APC or Launchpad LED protocol on these ports.

The demo deliberately maps Tracks MIDI 1 CC1/74/11 to Reed Drive/Tone/Level and returns local edits to Synth 1 macros CC80/81/82. The audible result there depends on the selected patch. Rhythm uses part 1 CC25/27/29 and returns the same controllers to **part 2**. These are example bindings, not linked factory functions. The second destination is simulated even when receiving Web MIDI. No channel 16 project or global writes. No hidden note thru. The live browser only consumes notes and mapped CC on its selected channel and clock on the System route. Other messages are ignored or available for classification in the adapter.

## Later physical check, only after explicit authorization

1. Use a disposable project, record firmware and prior Setup, turn Record off and monitor quietly. Choose a single path (USB first or one DIN interface). Disable parallel Thru, program changes and competing sync. No save operations.
2. Select Clock Rx off, Tx on at Circuit. Enable note and CC transmission. Start from the simulator, then opt into the matching input. Check one note with release, one mapped knob, Play, Stop, Continue, one wrap and unplug while held. The host should follow without doubling, drop its gates and leave unrelated sources playing. Repeat over the other path separately.
3. For any later separately enabled output test, confirm the destination first. Enable CC Rx, send one small reversible change on the return lane, compare device sound, indicator and captured return traffic. Restore the value. Never send test LED notes, programs or dumps. For reverse sync disable Circuit Clock Tx before enabling Rx and sending a single external clock. Restore Setup afterward.
