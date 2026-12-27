# Firmware research queue

[Source plan](../../firmware-rounds/README.md) at 603a5a2, architecture unchanged since 3a51b72. [Live briefs](PLAN.md) and [dependency map](MAP.md). All 81 registered independently, 71 offline. Jill has authorized completion of all 81, including all ten equipment rounds. Q07 selects the standalone PiZero. Check actual availability at assignment. Jill authorized continuous offline execution through completion. Keep up to four distinct regular owners busy on Astra low. Use the existing scheduler and verified notes. No broad builds, pushes or unlisted physical reservations. Reconsider readiness after every handoff. Prioritize R207, R213, R212 and R209 after R204, then scheduler, asynchronous queues, linker, audit, loader and an early playable path. Skip blocked branches while independent work remains. Stop at FIRMWARE-STOP or when no eligible work can advance. Record any unresolved provider gaps.

## Final four rounds and continued recovery

Continue R284 under the recovery instructions below. R279 can proceed independently on prior physical captures while the standalone PiZero is absent. After verified bench release prioritize R278 then R277 and R235. One bench owner at a time. Read BENCH.md, confirm identities and safe handback first. Jill authorizes SWD reset and necessary A/C reflashing without backup. Prefer SRAM. Keep probe unchanged, silent, no push, no unverified wiring, no unrelated equipment, no sound or microphone use. Release idle with evidence. All four must publish hosted demos. If a device is absent, exhaust recorded physical traces, deliver a reproducible fixture, and hold any unmet physical acceptance. Never call simulation a hardware pass. Continue independent work through holds.
- R279 use R138/R139/R140 and USB storage measurements with the R269 stall model. No live access to R9, unrelated disks or absent PiZero.
- R278 use the proven physical A/C TDM digital PCM link, with DMA timing and alignment. Reuse R280.
- R277 verify fitted host topology before enabling anything. Use prior real traces if hub absent. No power switching or guessed loads.
- R235 check available wired controls and displays against prior evidence. No operator present to press keys. Avoid driving unidentified pins.

## R284 recovery authorization after hold 3eb5bd0afb45

Jill explicitly authorizes remote SWD recovery, testing and required target flash changes without backup. This supersedes the flash restriction below for R284. Probe Hub alone owns the bench. Read BENCH.md and the hold evidence. Verify identity and port before access. Try Alpha SWD reset first. Reflash Alpha only as needed with a verified silent, reflashable build. No backup or firmware restore, no probe changes, no other board changes, no sound, USB host, SD or push. Verify responsiveness and silence and record a recovery note. Keep RAM execution for the benchmark. Never rerun the broken pilot. Review and test corrected bounds and fault/timeout recovery offline first. Verify idle before mixed load. Record measured limits, failures, hosted replay and complete handback. Stop if unsafe.

## RAM-only bench scope

Jill authorized R271 first, then R281, R280, R275, R276 and R284 when ready. One exclusive owner, both reservations, inside four total. Read current BENCH.md and previous handback before access. Verify probe and A/C by UID and SWD topology before driving anything. R271 establish both routes and benchmark both where available. R281 distinguish probe loading from autonomous worker boot. R280 verify actual TDM wiring before enabling one clock master. Record elapsed time, jitter, maxima, duration, failures and safe release. Use silent digital data only. Explicit SRAM-only image and debugger writes, no flash erase/program, backup, restore, probe changes, B/D, SD, USB host, microphones or speaker. Stop on uncertainty and report evidence. Keep independent offline work moving. Before each subsequent bench dispatch check R271 handback and latest release.

### Priority after R271

Dispatch R281 then R280 ahead of other bench work. R281 hands off a reproducible SRAM loader and release procedure for R280. Identify who actually loaded Charlie. Use existing verified paths only. If only probe loading is possible, run the TDM-only synth test that way and report autonomous Alpha loading separately as unresolved. R280 must demonstrate the musical round trip in PLAN.md. Prior R37 and R42 results on three YD boards establish reusable transport evidence only.

### Worker loading comparison for R281 and R280

Check hardware/compute/README.md and gpio_map.csv. A0 proposes N0 local SWD to N1–3, shared clock, independent data and reset. Base owns TDM timing and slot grants. No dedicated worker UART is assigned. Bench A/C are proxies with probe access and different pinouts. Never infer direct A-to-C wiring. Label each path by actual initiator, target, transport and evidence level. No rewiring, probe change or flash writes.

- R281 compare full SWD SRAM image against SWD loading only a resident SRAM receiver followed by a UART synth payload via the verified probe bridge. Report the latter as a bench alternative. Hand off a reusable transport-independent receiver, memory layout, test payload and recovery fixture to R280. Reuse R236 and R254. Distinguish M0+ and M33 binaries.
- R280 use the same receiver with TDM message slots to load the synth from Alpha. Compare a cold deployment with replacing just the instrument while the resident receiver stays up. Demonstrate two distinct renders after a switch without another debugger load. Keep other slots running. Once playing use only TDM. Reuse the full-image baseline if the staged path fails.
- Use known local test code only. Bound length, placement, entry, stack and receiver separation. Test truncated, corrupt and stale transfers, timeout and retry. Verify before activating at a granted frame. Keep failed workers muted and reloadable. Compare bootstrap size, payload bytes, peak RAM, ready time, reload gap, transfer rate and interference with PCM. Publish the comparison with captured traces. Simulate missing routes and identify untested physical claims explicitly.

## Coordinator dispatch

Use the [mobile explorer](https://ai.dweomyr.it/minimidi/apc-emulator/firmware/) to preview dependencies. Preview clicks never change claims. For live status use rounds.py. After verifying a completed producer’s source, reusable interface and acceptance results, record the usable scope with `python3 labs/orchestration/rounds/firmware_gate.py accept Rnnn COMMIT "evidence path and verified scope"` from the primary checkout. Check each consumer against that scope. Never accept a missing or incompatible provider. Continue independent branches while reporting the gap. The firmware dispatcher checks reviews against the actual completed claims before starting work. Helpful links are optional.

## Updated evidence through R203

- R185 (2f2e0cbc) compared ten Crossing targets. Four RP profiles matched 59 events and 400,000 stereo frames. Reuse these fixtures for common behavior. The simulated hub, short M33 take and unverified adapters cannot clear sustained timing or real devices.
- R186 (96af3fd) provides the Linux recovery image and headless/LCD software checks. Real boot, radio and display remain separate. R172–176 covered Android lifecycle, controller usability, kits and persistence. Use the current shared player for behavior.
- R187–190 preserve Pack bytes. R191–199 demonstrate scoped edits, playback and conversion. The six paths cover first-pattern projections only. Preserve unknown bytes and expose losses. Treat unresolved send fields and Rhythm defaults as provisional. R194 native/WASM render agreement cannot establish synth fidelity.
- Prefer R200 (548fea90b6) over R198 for sample scheduling. Both ZIPs produced 445 nonzero scenes across 47 projects after 32,790 same-track cuts. Preserve inter-track sustain and chords. This is a Circuit profile rule only. R201–203 supersede early file pickers. Use synthetic redistributable fixtures and optional local archives. R202 verified 320 WAVs. No vendor assets in demos.

## Reuse and acceptance

The queue through R203 has 186 completed investigations. No prior result establishes the new versioned contract and all acceptance cases. Reuse implementations and fixtures below, checking the tested commit via rounds.py history. Run only the missing contract, boundary, failure and resource checks plus relevant regression replay. No completed provider substitutions yet. R26 signal inspection, R159 rack 02345b5 and R178 player e440397 supply traces and entry examples for T05, which still needs a standalone deterministic harness.

Keep R49–63 and R124/R32 separate. Their rig commissioning, storage, scripting, USB, audio, control and performance checks remain open and rig-specific. Q01–09 and G03 need fresh qualification with declared configurations. Avoid repeating commissioning for the offline contracts. Circuit results are additional fixtures, especially the R200 sample retrigger regression. Never gate on optional evidence.

Follow the [standard handoff](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#standard-handoff-for-every-round) and [shared experience](../../../docs/one-minimidi.md). Verify required provider revisions and acceptance before dispatch, including negative outcomes. PC first, small independent providers and explicit doubles. Publish a working demo as you go on the existing hosted Lab with relative links, Labs return, source credits, opt-in audio and mute where musical. For infrastructure show real traces or checks. Record URL, commit, import path, golden replay command, limits and affected targets. No push. A measured maximum alone cannot qualify strict timing.

| FW | Ledger | Owner | Resource | Reuse leads and newer checks |
|---|---|---|---|---|
| FW-T05 | R204 | probe-hub | offline | R26 signal inspection; R159 target parity; R178 serialized player API; architecture timing chapter · R185 parity traces |
| FW-E01 | R205 | stack-boot | offline | R23, R40, R44, R184; existing bootstrap notes · R186 recovery path |
| FW-E02-CLOCK | R206 | sequencer | offline | audio-buffers ADR 0006/0011; R160 · R192 frame partition replay |
| FW-E02-MEM | R207 | audio-buffers | offline | audio-buffers ADRs 0002/0004/0005; R15; R97 |
| FW-E08 | R208 | dsp-vm | offline | R132 Atlas; R159; retired fixed-point and synth-engine references |
| FW-HAL-COMM | R209 | usb-descriptors | offline | R122, R84, R43 console; USB descriptor lab |
| FW-HAL-CONTROL | R210 | probe-hub | offline | R162 HAT model; HID requirement; button/encoder briefs · R186 HAT controls |
| FW-HAL-PIXEL | R211 | apc-emulator | offline | R162; R157; pixel and LED briefs |
| FW-T01 | R212 | stack-boot | offline | parked config-compiler/parser-engine code; R23; board profiles |
| FW-T02 | R213 | dsp-vm | offline | R17, R35 packer, R132, R159 |
| FW-E02 | R214 | virtual-rig | offline | R16/R17 job fixtures; R164/R178 runners; timing contract · R185 event trace |
| FW-E02-ASYNC | R215 | object-store | offline | R138 API, R161; shared memory/async chapter |
| FW-E03 | R216 | stack-boot | offline | Stack Boot/BIOS design; UI briefs |
| FW-E04 | R217 | stack-boot | offline | R123, R163, R158; stack discovery evidence |
| FW-E07 | R218 | probe-hub | offline | R26, R43, Probe Hub diagnostics |
| FW-HAL-AUDIO | R219 | audio-buffers | offline | R02, R21, R97, R122 |
| FW-I03 | R220 | apc-emulator | offline | R162, panel surface and buttons briefs · R186 button fixtures |
| FW-I04 | R221 | apc-emulator | offline | R152, R157; Key Lights brief |
| FW-I08 | R222 | probe-hub | offline | R136, OLED and panel briefs |
| FW-L01 | R223 | patchbay | offline | R06, R158; routing ADRs |
| FW-L02 | R224 | dsp-vm | offline | R05, R128, existing Shared Values |
| FW-P01 | R225 | dsp-vm | offline | R158, MSP scope, R128 |
| FW-P03 | R226 | patchbay | offline | R158, Crossing footprint, R97 · R196 mixer uncertainty |
| FW-P04 | R227 | dsp-vm | offline | R05, R128, R159 · R195 feedback loop checks |
| FW-P05 | R228 | sequencer | offline | R03, R47, R160; shared product behavior · R192 transport replay |
| FW-P08 | R229 | dsp-vm | offline | R16, R17, R132, R159; synth-engine · R194 native/WASM patch renders |
| FW-P17 | R230 | dsp-vm | offline | R12, R14 sampler, R161 · R202 PCM fixture checks |
| FW-P18 | R231 | probe-hub | offline | R26, R97, digital acoustic fixtures |
| FW-P21 | R232 | sequencer | offline | R15, R141, R160 |
| FW-P22 | R233 | dsp-vm | offline | CV/Gate design and evidence register |
| FW-T02-LINK | R234 | dsp-vm | offline | R17, R35/R36, R132; ELF/ABI chapter |
| FW-Q06 | R235 | probe-hub | bench | R162 wiring, R95 peripheral map, UI boards · R186 display checks |
| FW-E02-LOAD | R236 | stack-boot | offline | R17, R35/R36; native ABI and deployment chapters |
| FW-E06 | R237 | audio-buffers | offline | R02, R21, R109, R120, R122, R143 · R185 simulated transport only |
| FW-HAL-STORAGE | R238 | object-store | offline | R103, R138, R140, R161 · R187 source retention |
| FW-I05 | R239 | apc-emulator | offline | HID requirement; browser virtual controls |
| FW-L03 | R240 | virtual-rig | offline | R158, R167, R178, R182 |
| FW-L07 | R241 | mmedia | offline | R12, R134, R161, R179; mMedia · R187–190 byte preservation, R202 WAV imports |
| FW-P02 | R242 | sequencer | offline | R03/R04, P85 arp notes, sequencer scope |
| FW-P06 | R243 | sequencer | offline | R04, R47, R160; jump/stop agreement · R192 chains and reverse |
| FW-P07 | R244 | sequencer | offline | R92, R160 · R185 overdub replay |
| FW-P09 | R245 | dsp-vm | offline | R16, R35, R132/R159 |
| FW-P10 | R246 | dsp-vm | offline | v1 synthesis research; retired synth-engine |
| FW-P11 | R247 | dsp-vm | offline | R12, R14, R132, R159, R161 · R193 stream comparison, R200 same-track replacement |
| FW-P12 | R248 | dsp-vm | offline | Crossing R159/R178; R128 drums · R175 drum balance, R200 choke regressions |
| FW-P13 | R249 | dsp-vm | offline | R148, R159; shared native kernel evidence |
| FW-P14 | R250 | dsp-vm | offline | R02, R15, R159; audio buffer labs |
| FW-P16 | R251 | dsp-vm | offline | R128, R159, DSP-VM scope |
| FW-T02-AUDIT | R252 | dsp-vm | offline | R35 Unicorn instruction counts; R159; rp2040js/unicorn.js references |
| FW-T03 | R253 | stack-boot | offline | R23, R123, R17/R35; architecture build chapter |
| FW-E05 | R254 | stack-boot | offline | R123, R126, R44; flashless compute architecture |
| FW-E09 | R255 | stack-boot | offline | R44, R123, R184; deployment chapter |
| FW-I01 | R256 | apc-emulator | offline | R09, R20, R157 · R195, R203 simulated control feedback |
| FW-I02 | R257 | p85-wrap | offline | R152–R156, P85 Wrap brief and original chart · R185 surface evidence limits |
| FW-I06 | R258 | virtual-rig | offline | R10/R11, R167, R178, R182 · R172–176 lifecycle, R182, R185 two seats |
| FW-I07 | R259 | probe-hub | offline | R162, HAT wiring and model · R186 LCD software model |
| FW-I09 | R260 | lua-runtime | offline | R129, R118, Lua/Shared Values briefs |
| FW-I11 | R261 | lua-runtime | offline | R07, R43, R118, R129; Crossing size report · R185 per-target comparison |
| FW-L04 | R262 | sequencer | offline | R04, R92, R160; shared score contracts · R192 sequence profiles |
| FW-L05 | R263 | mmedia | offline | R132, R134, R136, R161, R179 · R197 recovery, R202 asset hashes |
| FW-L06 | R264 | object-store | offline | R138 API, R161, object-store |
| FW-P15 | R265 | dsp-vm | offline | R159 and effect scope · R196 impulse and bypass checks |
| FW-P19 | R266 | dsp-vm | offline | R16/R35/R159, existing MSP assembler |
| FW-P20 | R267 | dsp-vm | offline | R17, R35, R159; Faust/toolchain references |
| FW-P23 | R268 | virtual-rig | offline | R10/R11, R167, R182 |
| FW-P24 | R269 | object-store | offline | R138, R140, R161; prefetch experiments |
| FW-T03-TIME | R270 | virtual-rig | offline | R16, R35; timing chapter and existing timing explorer |
| FW-Q01 | R271 | probe-hub | bench rp2350 | R16, R33, R35; target profile |
| FW-I10 | R272 | mmedia | offline | R134, R136, R179; mMedia · R201–203 format labels and import errors |
| FW-L08 | R273 | object-store | offline | R161, R179, R182; common project formats · R176 restore, R187 lossless trees, R197 loss previews |
| FW-T04 | R274 | virtual-rig | offline | R21, R164, R178, R181; architecture explorer · R185 replay, R199–203 local file controls |
| FW-Q02 | R275 | audio-buffers | bench rp2350 | R16 placement matrix; R02/R122 transport; RP2350 bus profile |
| FW-Q03 | R276 | usb-descriptors | bench rp2350 | R84, R122, R143; USB composite specs |
| FW-Q04 | R277 | usb-descriptors | bench | R102, R112, R184 offline candidate · R177, R184, R185 simulated hub |
| FW-Q05 | R278 | audio-buffers | bench | R02, R122; codec design evidence |
| FW-Q07 | R279 | object-store | pizero | R138, R140, R103, R161 · R179, R185 stall gaps |
| FW-Q08 | R280 | audio-buffers | bench rp2350 | R02, R109, R120, R122 |
| FW-Q09 | R281 | stack-boot | bench rp2350 | R123/R126, probe-hub SWD evidence; compute-board design |
| FW-G01 | R282 | virtual-rig | offline | R21, R164, R178; current architecture · R185 reference replay, R200 sampler regression |
| FW-G02 | R283 | virtual-rig | offline | R21, R143, R123, R126 · R185 simulated hub only |
| FW-G03 | R284 | probe-hub | bench rp2350 | R16, R33, R122, R159; timing contract · R185 timing gaps |
