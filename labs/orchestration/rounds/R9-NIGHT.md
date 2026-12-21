# R9 concert · 21–22 December 2026

**Deliver by 08:00 Europe/Rome on 22 December.** One playable [APC Live](../../apc-emulator/performance/) on the wired panel. Alpha runs the show, with or without SD and Delta. Bravo and a USB sound card are on the black hub. Check for the APC each time. The simulator covers missing hands, with separate evidence for real USB and physical keys. [Bench](../../environment/BENCH.md) · [camera](../../environment/WEBCAM.md#verify-a-visible-output) · [queue](README.md) · [briefs](PLAN.md)

## Tonight's running order

Start with the individual hardware checks. Three other labs can work offline at the same time. The numbers identify the briefs. The table shows how their results come together. The software jobs can start as soon as their own inputs are ready.

| Round | Owner | Where | Question to answer |
| --- | --- | --- | --- |
| R95 | Probe Hub | Panel | Which individual peripherals respond, starting with the speaker? |
| R96 | USB Descriptors | Offline | Can the controller, guest and PC each come and go without stale notes? |
| R97 | Audio Buffers | Offline | Does Panic mute even with both audio buffers full and DMA stalled? |
| R98 | mMedia | Offline | Do eight original drum sounds, Reed and Halo fit a 64 KiB bank? |
| R99 | DSP-VM | Offline | Can a sampled attack, synth body and effects share the same voice? |
| R100 | Patchbay | Offline | Can we unplug the keyboard during a chord while the backing band continues? |
| R101 | APC Emulator | Offline | Does the complete APC Live player fit Alpha and work without storage? |
| R102 | USB Descriptors | Panel | Can Bravo replay both controller cables through the hub and receive the lamps? |
| R103 | Object Store | Panel | Can Alpha read, validate and play a sound that only exists on the SD card? |
| R104 | Stack Boot | Panel | Does Delta compute different musical answers and recover mid-phrase? |
| R105 | APC Emulator | Panel | Can we leave a playable first version on the speaker before trying extras? |
| R106 | Sequencer | Offline | Can we capture, loop, break and return to the same beat in eight bars? |
| R107 | Lua Runtime | Offline | Can a second arrangement play straight from the firmware? |
| R108 | Virtual Rig | Offline | Do the simulated and native performances agree down to note ownership and sound? |
| R113 | Probe Hub | Offline | Can the OLED report scene, sample source, level, Delta and Panic? |
| R109 | Audio Buffers | Panel, time permitting | Are the three wired TDM lanes reliable while the control bus is busy? |
| R112 | USB Descriptors | Panel, time permitting | Which USB audio modes work alongside MIDI on this hub? |
| R110 | APC Emulator | Panel | Which combination works together on the travel build? Install that one. |
| R111 | Probe Hub | Panel | Can a second operator reproduce the show on the unchanged installation? |

**Time reserve, Rome.** Stop adding optional physical experiments by 03:10. Start no new preliminary hardware trial after 03:45. Release preliminary work by 04:40. Proceed to the final install as soon as the useful inputs are in, giving it priority from 04:45. Aim to have the installed instrument ready for independent checks by 06:30. Keep it silent and ready for handover by 07:45. Leave the panel untouched after verification. The schedule ends at 08:00.

## What to play

Start from silence. Press Play, try four kick strengths and hold a Reed chord over the drums. Bring up the tone and send, call a new scene, listen for Delta's answering part, then mute just that part. Record D4–F4–A4–C5, take your hands away and let the loop play. Drop bass and drums for two bars and bring them back. Finish with Shift + Stop. A page change, Record or an old queued key must leave Panic in force until a fresh Play. The installed player card should give exact gestures for the controls that passed.

The bench can demonstrate three different things. A software replay exercises musical behavior. Bravo acting as a two-cable MIDI device also exercises the physical host, hub and return messages. Only the real APC proves its own keys, pads, pedal and lamps. Report each independently. Likewise, distinguish playback without any PC services from booting on independent power with the PC physically absent. Save a deliberate play command for a local control if available, without losing the independent Panic function.

## Evidence to bring back

- For R95, report the actual peripheral, stimulus and response, including distinct mic slots, timed output then silence, visible OLED change, one dim LED, SD reread and each USB interface. An unpopulated connector is absent. An untouched wire is unverified.
- For the performance, record model, build, bank and score, worst render block against 1 ms, SRAM headroom, queue losses, DMA starvation, peaks and clipping, gated notes and post-Panic silence. Attribute any reduction. Compare an SD-only Halo and Delta's fresh answers with their fallbacks. Preserve anonymous event timing and reference checksums for tomorrow's bare RP2350 and RP2040.
- Run a restart with no PC commands or clock. Check local play when storage fails or the worker vanishes, and that recovery still works. Record which build remained installed, how to play it, the last verified release, and any unperformed cold-power or physical-controller test.

## Operating window

The first hardware round checks each peripheral in isolation, starting with audio. Jill confirms the amp and two microphones only on the local I²S clocks, the checked SD wiring, the direct black-hub supply and the existing connections. These are operator reports. Stop a branch on contrary evidence. Use the existing configuration. GP22 stays open. Keep the LED strip very dim, one pixel for the check. No full-strip load. Observe actual responses before combining paths. Never infer supply margins or pin continuity just from an enumeration.

Jill permits the speaker and local microphone checks until she asks for quiet. Use short bounded trials, starting near silence with immediate mute available. Stop at roughness, unexpected activity or power trouble. Keep mic data private and out of playback. Check the coordinator's current quiet flag before sound or capture and monitor during tests. Quiet disables both immediately. End each claim silent. Use digital rehearsal for continuous stress. Jill allows work on Alpha's card. R95 identifies it read-only. Only Object Store stages the demo in a fresh directory on that verified card. Preserve existing files.

One physical owner reserves both resources. Check live status, latest handback and BENCH.md. Keep the probe intact, use only the P3 resident updater for Delta, keep its USB disconnected and preserve recovery. Leave the tested build installed, silent and reflashable. Record builds, flash routes and verified idle. No backups needed. Offline claims use pinned files and simulations only. Look at peers' work, build toward one firmware, publish a sanitized result on your lab page, commit locally and leave Git synchronization to Jill. No private captures or identifying service records on the public page.

## What the twelve labs agreed

Use the primary plan and helper. Acknowledge the supplied claim immediately with a note naming your thread and scope. Stop on Jill's request or the coordinator STOP flag. Provide a pinned producer commit, path, build command, example and result in history. Finish only the assigned round. Labs work in their own checkout against 7abeff1. APC Emulator owns the single integration, panel, lamp state, transport and mixer. Prefer small vendorable headers or precise patches. No dependency on another owner's working tree. Keep the build independent of external PSRAM, the browser, PC services and the probe.

- Host packets carry source, session, cable, timestamp, MIDI status and two data bytes. Watch sessions independently of queue capacity. Retire only the lost source's holds, sustain and attacks. Cable 0 carries keys and pedal, cable 1 panel and LEDs on the mk2. Repaint all 55 lamps on remount. Shift + Stop clears everything, including buffered audio, until fresh Play.
- Render 48 stereo frames per millisecond at 48 kHz. Keep GP20 low until armed. Compare at 48 frames, keeping 64-frame runs diagnostic. Never round a musical event to align blocks.
- BANK.BIN v1 is little-endian. The header has ASCII MMB1, u16 version 1, u16 count, u32 total bytes and u32 CRC-32/ISO-HDLC over byte 16 through EOF, including entries. Each 12-byte entry is u8 ID, u8 root, u16 zero, u32 absolute byte offset, u32 frame count. Mono PCM16 at 24 kHz. IDs 0–7 follow drumSound modulo eight in kit.lua order with tuning retained, Reed 8 and Halo 9. Use up to 64 KiB SD and 16 KiB embedded, falling back from SD to flash to synth.
- Object Store supplies a bounded read-only preload while muted, before host polling, with size, deadline, metadata, offsets, unique IDs and CRC checked. Hold validated spans in SRAM for sounding voices. DSP uses the native 48-frame engine, layering up to four sampled attacks before strip effects.
- Alpha polls Delta over GP2/3 for the next bar. Delta composes up to four notes. Accept one timely, CRC-valid answer for the right boot, request, scene and bar. A missing reply leaves the original phrase intact. Cancel stale work on Stop, Panic, restart or scene change. Delta is compute-only and never a TDM transmitter.
- At 120 BPM eight bars last 16 seconds. Use explicit Clip Stop for bass and drums because a blank scene slot continues the previous clip. Preserve the bar-five break at frame 384000, return at 576000 and final Stop at 768000. Use 192-frame windows only for comparisons. Never shift events onto a coarser clock.
- Pin optional inputs by revision. R110 is a separate release decision so that a single missing optional experiment cannot strand an already playable build. R111 verifies the installed result unchanged. Neither closes the older full-platform acceptance R32 or resumes R50.
