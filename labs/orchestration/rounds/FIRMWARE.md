# Firmware research queue

[Source plan](../../firmware-rounds/README.md) at 603a5a2, architecture unchanged since 3a51b72. [Live briefs](PLAN.md) and [dependency map](MAP.md). All 81 registered independently, 71 offline. The ten equipment reservations apply only after separate authorization. Q07 selects the standalone PiZero. Check actual availability at assignment. No automatic starts.

## Reuse and acceptance

The queue through R203 has 186 completed investigations. No prior result establishes the new versioned contract and all acceptance cases. Reuse implementations and fixtures below, checking the tested commit via rounds.py history. Run only the missing contract, boundary, failure and resource checks plus relevant regression replay. No completed provider substitutions yet. R26 signal inspection, R159 rack 02345b5 and R178 player e440397 supply traces and entry examples for T05, which still needs a standalone deterministic harness.

Keep R49–63 and R124/R32 separate. Their rig commissioning, storage, scripting, USB, audio, control and performance checks remain open and rig-specific. Q01–09 and G03 need fresh qualification with declared configurations. Avoid repeating commissioning for the offline contracts. Circuit results are additional fixtures, especially the R200 sample retrigger regression. Never gate on optional evidence.

Follow the [standard handoff](../../firmware-rounds/miniMIDI_v2_lab_rounds_plan.md#standard-handoff-for-every-round) and [shared experience](../../../docs/one-minimidi.md). Verify required provider revisions and acceptance before dispatch, including negative outcomes. PC first, small independent providers and explicit doubles. Publish a working demo as you go on the existing hosted Lab with relative links, Labs return, source credits, opt-in audio and mute where musical. For infrastructure show real traces or checks. Record URL, commit, import path, golden replay command, limits and affected targets. No push. A measured maximum alone cannot qualify strict timing.

| FW | Ledger | Owner | Resource | Reuse leads and newer checks |
|---|---|---|---|---|
| FW-T05 | R204 | probe-hub | offline | R26 signal inspection; R159 target parity; R178 serialized player API; architecture timing chapter |
| FW-E01 | R205 | stack-boot | offline | R23, R40, R44, R184; existing bootstrap notes |
| FW-E02-CLOCK | R206 | sequencer | offline | audio-buffers ADR 0006/0011; R160 |
| FW-E02-MEM | R207 | audio-buffers | offline | audio-buffers ADRs 0002/0004/0005; R15; R97 |
| FW-E08 | R208 | dsp-vm | offline | R132 Atlas; R159; retired fixed-point and synth-engine references |
| FW-HAL-COMM | R209 | usb-descriptors | offline | R122, R84, R43 console; USB descriptor lab |
| FW-HAL-CONTROL | R210 | probe-hub | offline | R162 HAT model; HID requirement; button/encoder briefs |
| FW-HAL-PIXEL | R211 | apc-emulator | offline | R162; R157; pixel and LED briefs |
| FW-T01 | R212 | stack-boot | offline | parked config-compiler/parser-engine code; R23; board profiles |
| FW-T02 | R213 | dsp-vm | offline | R17, R35 packer, R132, R159 |
| FW-E02 | R214 | virtual-rig | offline | R16/R17 job fixtures; R164/R178 runners; timing contract |
| FW-E02-ASYNC | R215 | object-store | offline | R138 API, R161; shared memory/async chapter |
| FW-E03 | R216 | stack-boot | offline | Stack Boot/BIOS design; UI briefs |
| FW-E04 | R217 | stack-boot | offline | R123, R163, R158; stack discovery evidence |
| FW-E07 | R218 | probe-hub | offline | R26, R43, Probe Hub diagnostics |
| FW-HAL-AUDIO | R219 | audio-buffers | offline | R02, R21, R97, R122 |
| FW-I03 | R220 | apc-emulator | offline | R162, panel surface and buttons briefs |
| FW-I04 | R221 | apc-emulator | offline | R152, R157; Key Lights brief |
| FW-I08 | R222 | probe-hub | offline | R136, OLED and panel briefs |
| FW-L01 | R223 | patchbay | offline | R06, R158; routing ADRs |
| FW-L02 | R224 | dsp-vm | offline | R05, R128, existing Shared Values |
| FW-P01 | R225 | dsp-vm | offline | R158, MSP scope, R128 |
| FW-P03 | R226 | patchbay | offline | R158, Crossing footprint, R97 |
| FW-P04 | R227 | dsp-vm | offline | R05, R128, R159 |
| FW-P05 | R228 | sequencer | offline | R03, R47, R160; shared product behavior · R192 |
| FW-P08 | R229 | dsp-vm | offline | R16, R17, R132, R159; synth-engine · R194 |
| FW-P17 | R230 | dsp-vm | offline | R12, R14 sampler, R161 · R193 R202 |
| FW-P18 | R231 | probe-hub | offline | R26, R97, digital acoustic fixtures |
| FW-P21 | R232 | sequencer | offline | R15, R141, R160 |
| FW-P22 | R233 | dsp-vm | offline | CV/Gate design and evidence register |
| FW-T02-LINK | R234 | dsp-vm | offline | R17, R35/R36, R132; ELF/ABI chapter |
| FW-Q06 | R235 | probe-hub | bench | R162 wiring, R95 peripheral map, UI boards |
| FW-E02-LOAD | R236 | stack-boot | offline | R17, R35/R36; native ABI and deployment chapters |
| FW-E06 | R237 | audio-buffers | offline | R02, R21, R109, R120, R122, R143 · R198 |
| FW-HAL-STORAGE | R238 | object-store | offline | R103, R138, R140, R161 |
| FW-I05 | R239 | apc-emulator | offline | HID requirement; browser virtual controls |
| FW-L03 | R240 | virtual-rig | offline | R158, R167, R178, R182 |
| FW-L07 | R241 | mmedia | offline | R12, R134, R161, R179; mMedia · R202 |
| FW-P02 | R242 | sequencer | offline | R03/R04, P85 arp notes, sequencer scope |
| FW-P06 | R243 | sequencer | offline | R04, R47, R160; jump/stop agreement |
| FW-P07 | R244 | sequencer | offline | R92, R160 |
| FW-P09 | R245 | dsp-vm | offline | R16, R35, R132/R159 |
| FW-P10 | R246 | dsp-vm | offline | v1 synthesis research; retired synth-engine |
| FW-P11 | R247 | dsp-vm | offline | R12, R14, R132, R159, R161 · R193 R200 |
| FW-P12 | R248 | dsp-vm | offline | Crossing R159/R178; R128 drums · R200 |
| FW-P13 | R249 | dsp-vm | offline | R148, R159; shared native kernel evidence |
| FW-P14 | R250 | dsp-vm | offline | R02, R15, R159; audio buffer labs |
| FW-P16 | R251 | dsp-vm | offline | R128, R159, DSP-VM scope |
| FW-T02-AUDIT | R252 | dsp-vm | offline | R35 Unicorn instruction counts; R159; rp2040js/unicorn.js references |
| FW-T03 | R253 | stack-boot | offline | R23, R123, R17/R35; architecture build chapter |
| FW-E05 | R254 | stack-boot | offline | R123, R126, R44; flashless compute architecture |
| FW-E09 | R255 | stack-boot | offline | R44, R123, R184; deployment chapter |
| FW-I01 | R256 | apc-emulator | offline | R09, R20, R157 · R195 R203 |
| FW-I02 | R257 | p85-wrap | offline | R152–R156, P85 Wrap brief and original chart |
| FW-I06 | R258 | virtual-rig | offline | R10/R11, R167, R178, R182 · R198 |
| FW-I07 | R259 | probe-hub | offline | R162, HAT wiring and model · R186 |
| FW-I09 | R260 | lua-runtime | offline | R129, R118, Lua/Shared Values briefs |
| FW-I11 | R261 | lua-runtime | offline | R07, R43, R118, R129; Crossing size report |
| FW-L04 | R262 | sequencer | offline | R04, R92, R160; shared score contracts |
| FW-L05 | R263 | mmedia | offline | R132, R134, R136, R161, R179 · R197 |
| FW-L06 | R264 | object-store | offline | R138 API, R161, object-store |
| FW-P15 | R265 | dsp-vm | offline | R159 and effect scope · R196 |
| FW-P19 | R266 | dsp-vm | offline | R16/R35/R159, existing MSP assembler |
| FW-P20 | R267 | dsp-vm | offline | R17, R35, R159; Faust/toolchain references |
| FW-P23 | R268 | virtual-rig | offline | R10/R11, R167, R182 |
| FW-P24 | R269 | object-store | offline | R138, R140, R161; prefetch experiments |
| FW-T03-TIME | R270 | virtual-rig | offline | R16, R35; timing chapter and existing timing explorer |
| FW-Q01 | R271 | probe-hub | rp2350 | R16, R33, R35; target profile |
| FW-I10 | R272 | mmedia | offline | R134, R136, R179; mMedia · R193 |
| FW-L08 | R273 | object-store | offline | R161, R179, R182; common project formats · R187 R197 |
| FW-T04 | R274 | virtual-rig | offline | R21, R164, R178, R181; architecture explorer · R185 |
| FW-Q02 | R275 | audio-buffers | rp2350 | R16 placement matrix; R02/R122 transport; RP2350 bus profile |
| FW-Q03 | R276 | usb-descriptors | rp2350 | R84, R122, R143; USB composite specs |
| FW-Q04 | R277 | usb-descriptors | bench | R102, R112, R184 offline candidate |
| FW-Q05 | R278 | audio-buffers | bench | R02, R122; codec design evidence |
| FW-Q07 | R279 | object-store | pizero | R138, R140, R103, R161 |
| FW-Q08 | R280 | audio-buffers | bench | R02, R109, R120, R122 |
| FW-Q09 | R281 | stack-boot | bench | R123/R126, probe-hub SWD evidence; compute-board design |
| FW-G01 | R282 | virtual-rig | offline | R21, R164, R178; current architecture |
| FW-G02 | R283 | virtual-rig | offline | R21, R143, R123, R126 |
| FW-G03 | R284 | probe-hub | rp2350 | R16, R33, R122, R159; timing contract |
