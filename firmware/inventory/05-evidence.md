# 05 · Evidence, source register and coverage crosswalk

[Inventory](README.md) · [Platform profiles](01-platforms.md) · [HAL catalogue](02-hal-catalogue.md) · [Native modules](03-module-catalogue.md) · [Architecture research register](../architecture/sources.md)

## Inspection scope and provenance

This inventory was prepared from the miniMIDI-v2 main snapshot [92437f71a3c1bcc949161506eab9ea687f5d0136](https://github.com/NevynIt/miniMIDI-v2/tree/92437f71a3c1bcc949161506eab9ea687f5d0136), the miniMIDI v1 snapshot [0554c951f9e52ea1ed30e5dffdb40c7ba37192d5](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5) and GridPico [2fa07061ca184bee3b4c56f3320a6d7efc78adb0](https://github.com/NevynIt/gridpico/tree/2fa07061ca184bee3b4c56f3320a6d7efc78adb0). Relative links below are convenient repository navigation; use these snapshots to reproduce the inspection. Lab documents may themselves identify more specific branch revisions and fixture artifacts.

The recursive main tree contained 6,785 entries (files and directories). All firmware module directories, hardware board families and top-level lab areas were inventoried through their tree, briefs, indices, design notes, selected handoffs and measurements. The experiment plan covers R01–R185 with non-contiguous order/IDs; a planned round is **not** a passed test. No bench access, reflashing, new hardware measurement or complete per-file/branch audit was performed. Some coordinated releases have inputs/evidence outside the checked-in main tree; use the recorded release pins rather than treating the plan as proof. Original v1 driver headers and selected GridPico API docs are primary historical references. Exact current hardware qualification of custom boards remains open.

The new USB HID-to-modulation requirement comes from Jill's request in this discussion, not a previously completed lab. Additional optional targets and candidate host adapters have been included so the future plan does not overlook them. P/F/B/D/N markers refer to the bounded evidence below, not new implementation completion. Where a broad capability combines physical and offline precedents, the text identifies which part was physical.

<a id="architecture"></a>
## Consolidated architecture and contracts

- [Firmware architecture overview](../architecture/README.md), [memory and time](../architecture/02-memory-buffers-and-clock.md), [native modules](../architecture/03-native-modules-and-linking.md), [async storage](../architecture/04-storage-and-streaming.md), [deployment](../architecture/05-build-and-deployment.md), [toolchains](../architecture/06-toolchains-and-reuse.md). These are agreed design direction, not implemented interfaces.
- [Old module briefs](../module-briefs.md), [shared contracts](../contracts/README.md), [target assembly](../targets/README.md), [interface decisions](../../docs/firmware-research/07-module-interface-decisions.md), [firmware atlas](../../docs/firmware-atlas.html). Preserve behavior and update interfaces deliberately.
- [Public port graph](../../labs/orchestration/GRAPH.md), [events, values and audio](../../labs/orchestration/BUFFERS.md), [design decision map](../../labs/orchestration/REVIEW.md). Separate musical routes, shared values and local resource binding. Previous implementation protection/queue policies are not automatically requirements for every new native package.

<a id="boards"></a>
## Board design and electrical capability

See the [complete board matrix](01-platforms.md#all-dedicated-board-families), [hardware import](../../docs/hardware-import.md) and [board profile research](../../docs/firmware-research/05-hardware-and-processing-nodes.md). The design files include Base A1, two-slot A2, compact dual-face A0, Processing A3, ESP32-S3 A1, Compute A0, Audio, UI, LED, TRS MIDI, CV/Gate and Spacer. PCB/ERC/DRC results are not powered functional proof. Compute A0 is a floorplan, not fabrication-ready. Each board README and linked GPIO/pinout table is the authoritative proposed wiring reference. The [breadboard build guide](../breadboard-builds.md) covers external adapters.

<a id="boot"></a>
## Boot, resident firmware and commissioning

- [Stack Boot brief](../../labs/stack-boot/BRIEF.md), [Boot](../modules/boot/README.md), [Runtime](../modules/runtime/README.md), [Resource Plan](../modules/resource_plan/README.md), [R23](../../labs/stack-boot/r23/README.md): startup/discovery/recovery and profile planning precedents.
- [R40 UART](../../labs/stack-boot/r40/README.md), [R41 I²C](../../labs/stack-boot/r41/README.md), [R44 update orchestration](../../labs/stack-boot/r44/README.md), [R137](../../labs/stack-boot/r137/README.md), [R166](../../labs/stack-boot/r166/README.md), [R177](../../labs/stack-boot/r177/README.md), [R184](../../labs/stack-boot/r184/README.md). Consult each handoff for exact evidence; R184 explicitly says offline candidate, not qualified hardware.
- [Wired bench guide](../../labs/environment/BENCH.md): existing Delta requires resident UART updater, a different device from the proposed flashless Compute workers. [Compute A0](../../hardware/compute/README.md): N0 with flash + three default-flashless SWD-loaded workers, design only.

<a id="stack"></a>
## Stack discovery, packet transport and deployment

[Stack I²C](../modules/stack_i2c/README.md), [Discovery](../modules/discovery/README.md), [Stack Setup](../modules/stack_setup/README.md), [TDM Packets](../modules/tdm_packets/README.md), [R123 browser-directed quartet](../../labs/stack-boot/r123/README.md), [R126 compute response](../../labs/stack-boot/r126/README.md), [R163 host/discovery](../../labs/stack-boot/r163/README.md), [R42 TDM update](../../labs/audio-buffers/r42/README.md). These contain earlier transport, recovery and multi-board fixture work. They do not prove the new offline-link-plan loader or Compute A0 SWD topology. Physical design paths and mux identities: [compact base](../../hardware/base-dual-face/README.md), [two-slot](../../hardware/base-two-slot/README.md), [spacer](../../hardware/spacer/README.md).

<a id="tdm"></a>
## Shared audio buffers and TDM

- [Audio Buffers brief](../../labs/audio-buffers/BRIEF.md) and [architecture sources on rings, clock and wire slots](../architecture/sources.md#r-rings). The original ring model permits shared history/current/future and deliberately ordered writes.
- [R02 physical three-board result](../../labs/audio-buffers/docs/results/README.md): three YD-RP2040 boards at 120 MHz, 21 five-second takes; +2 lead removed tested stressed-route misses; +1 missed 62 sends per loaded take. This is a particular lead profile, not a universal rule.
- [R21 WASM rehearsal](../../labs/virtual-rig/r21/README.md): same pinned route, 19 comparisons including faults. [R109 fixed lanes](../../labs/audio-buffers/r109/README.md), [R120 inter-board transport](../../labs/audio-buffers/r120/README.md), [R38 pin-release study](../../labs/probe-hub/r38/README.md), [TDM I/O brief](../modules/audio_tdm/README.md), [transport proposal](../../docs/firmware-research/08-tdm-peer-transport.md).
- [R122 physical RP2350/RP2040 bridge](../../labs/usb-descriptors/r122/README.md): digital USB/TDM duplex, 13 of 16 takes passed all checks; one selected run matched all compared markers/samples, not universal loss-free proof. [R143 paired model](../../labs/usb-descriptors/r143/README.md) explicitly substitutes memory USB and socket pair for physical transport.
- [R15 tape](../../labs/audio-buffers/r15/README.md) and [R97 bounded mono](../../labs/audio-buffers/r97/README.md) are useful ring/output fixtures. Original v1 sources also have independent USB buffer cursors.

<a id="codec"></a>
## I²S, codec and multi-codec design

[Audio board](../../hardware/audio/README.md), [BOM TLV320AIC3101](../../hardware/audio/bom.csv), [connector pinout](../../hardware/audio/connector_pinout.csv), [Codec Config brief](../modules/codec_config/README.md). The design exposes shared BCLK/FS, CODEC_RX/TX and MCU lanes plus CFG SDA/SCL, RESET_RELEASE and ADC_BUS_ARM. Board has two stereo input jacks and two line-output jacks; do not infer converter/channel count solely from connectors. The brief explicitly calls for fake register-bus and physical stereo loopback/reset tests. Prior digital TDM/USB audio measurements are not proof of multi-codec I²S analog operation. [v1 I²S driver](#v1) provides historical source.

<a id="audio"></a>
## Audio endpoints, microphones and speakers

[USB-host synth experiment](../../labs/usb-descriptors/USB-HOST.md): native-host class audio builds and simulated transfers, physical enumeration and sound then untested. [R112 measured hub audio/MIDI](../../labs/usb-descriptors/r112/README.md) provides later physical duplex and contention evidence, scoped to its exact profile. [R20 APC/sound fixture](../../labs/apc-emulator/hardware/README.md) includes actual controller and host-rendered mono speaker/mic capture, not an all-embedded product. [R97](../../labs/audio-buffers/r97/README.md), [R95](../../labs/probe-hub/r95/README.md), [R02](../../labs/audio-buffers/docs/results/README.md). Separate analog, USB-audio and OS audio paths. No new acoustic trial has been done.

<a id="usbhost"></a>
## USB host, hubs, MIDI, audio and mass storage

- [USB Host module brief](../modules/usb_host/README.md), [standalone host build](../../labs/usb-descriptors/USB-HOST.md): prior native host image build and simulated functional transfers; explicit VBUS and recovery conditions.
- [R102](../../labs/usb-descriptors/r102/README.md): physical PIO USB hub and simulated device Bravo, 1,152 MIDI packets plus 211,145 extra lamp messages. **No real APC enumerated** in that specific test.
- [R112](../../labs/usb-descriptors/r112/README.md): physical USB host duplex audio, MIDI, hub/bulk traffic on Alpha. 38 timed runs; bulk reads substantially increased host-frame cost. Preload advice is profile-specific.
- [R136](../../labs/apc-emulator/r136/README.md): dedicated physical USB library player, instrument search/OLED and sample playback; limited integrated scope.
- [R184](../../labs/stack-boot/r184/README.md): offline candidate Waveshare RP2350-USB-C 34641; native host and PIO device, fixed CC caveat, USB stick and audio card. Do not claim physical validation.
- [GridPico Pico target](#gridpico): physical native USB + separate powered PIO USB hub precedent. [TinyUSB host classes](https://docs.tinyusb.org/en/latest/reference/class/host.html), [class support](https://docs.tinyusb.org/en/latest/reference/class/), [HID/MSC/CDC example](https://docs.tinyusb.org/en/latest/examples/host/cdc_msc_hid.html) are upstream reuse references. The project's SDK pin and PIO host combination need separate qualification.

<a id="usbdev"></a>
## USB device, composite MIDI/audio/CDC/MSC

[USB Device brief](../modules/usb_device/README.md), [USB lab brief](../../labs/usb-descriptors/BRIEF.md), [DSP engine handoff](../../labs/usb-descriptors/HANDOFF.md): earlier six-port/4×4 audio profile and digital test harness. [R84 physical control detach](../../labs/usb-descriptors/r84/README.md): all 166,416 compared stereo frames matched during three control disconnects. [R122](../../labs/usb-descriptors/r122/README.md) real digital bridge. [R114](../../labs/object-store/r114/README.md) and [R121](../../labs/object-store/r121/README.md) two independent read-only drives and SD studio experiments. [R80 WeAct](../../labs/usb-descriptors/r80/README.md) is explicitly offline at that stage. [R181 Studio 1.5](../../labs/usb-descriptors/r181/README.md) browser package and serial-adapter lineage. Historical descriptor variations are not a single immutable USB interface count.

<a id="storage"></a>
## Object store, SD, USB media, sample libraries and streaming

- [Object Store brief](../../labs/object-store/BRIEF.md), [Flash Store](../modules/flash_store/README.md), [SD Store](../modules/sd_store/README.md), [Patch Loader](../modules/patch_loader/README.md), [Recorder](../modules/recorder/README.md). Earlier interfaces are not the new async queue spec.
- [R103 physical SD bank](../../labs/object-store/r103/README.md), [R138](../../labs/object-store/r138/README.md) and [API](../../labs/object-store/r138/API.md) real RP2040-PiZero SD service traces; individual stalls exceed 30 ms, prefetch depth matters. [R140](../../labs/object-store/r140/README.md) USB/SD comparison. Do not confuse MCU PiZero with Linux Zero.
- [R134 sample library](../../labs/mmedia/r134/README.md), [R136](../../labs/apc-emulator/r136/README.md), [R139](../../labs/mmedia/r139/README.md), [R142 prepared higher octaves](../../labs/mmedia/r142/README.md), [sampler R14](../../labs/dsp-vm/sampler/r14/README.md), [mMedia library](../../labs/mmedia/README.md). Support is a subset: source format, loops, layers and indexed ranges must be recorded; not every SoundFont/Decent Sampler feature is supported.
- [R161 portable storage](../../labs/object-store/r161/README.md) host/WASM exchange, SF2 and loose DS regions, prepared sample banks, streaming and tape. [R179 Crossing 1.5 media](../../labs/mmedia/r179/README.md) 38 MiB external content for later constrained targets; external file does not imply a verified physical deployment on every target.
- [R182](../../labs/virtual-rig/r182/README.md) local IndexedDB checkpoint, Save As, recover privately; no file/audio sent over room transport. Browser storage and file APIs have different permissions/quotas from mounted OS disks.

<a id="surface"></a>
## GPIO controls, LEDs, OLED and local surfaces

[UI board](../../hardware/ui/README.md), [button map](../../hardware/ui/button_map.csv), [OLED pins](../../hardware/ui/oled_pinout.csv), [Button Bank](../modules/buttons/README.md), [OLED](../modules/oled/README.md), [Panel Surface](../modules/panel_surface/README.md), [LED board](../../hardware/led/README.md), [Pixel Output](../modules/pixels/README.md), [Key Lights](../modules/key_lights/README.md). UI TCA9555 and repeated I²C display instances need per-instance configuration. LED board has 64 WS2812C pixels, separate supply option and expansion chain. Board designs need prototype checks. [R95](../../labs/probe-hub/r95/README.md) prior visual-path bench checks; [R113](../../labs/probe-hub/r113/README.md) offline OLED integration; [R135](../../labs/apc-emulator/r135/README.md) simulated display/selection; [R136](../../labs/apc-emulator/r136/README.md) physical dedicated player with OLED; [v1](#v1) encoder/analog joystick/display/strip drivers.

<a id="hat"></a>
## Waveshare LCD HAT and header conflicts

[R162](../../labs/probe-hub/r162/README.md), [pin-by-pin wiring](../../labs/probe-hub/r162/WIRING.md): 1.3-inch 240×240 ST7789, three independent keys plus four direction contacts and press. Simulated RGB565 captures, C++ adapter/build checks, not electrically commissioned. Linux Pi Zero/Zero 2 W stock SPI0 and USB audio; RP2040-PiZero requires isolated SPI1/MCP23008 interposer, direct seating conflicts with SD, USB, HDMI/DVI and I²S pins. Headless default. Do not treat those other pin functions as implemented product video output. [R180](../../labs/apc-emulator/r180/README.md) Linux package has optional HAT path, CPU emulation only.

<a id="apc"></a>
## APC Key 25, feedback and emulators

[APC lab brief](../../labs/apc-emulator/BRIEF.md), [R20 hardware report](../../labs/apc-emulator/hardware/README.md): actual APC Key 25 mk2 on bench, musical cable 0, panel cable 1, feedback, 55 isolated lamp checks; host rendered, not all-embedded engine. [R157 portable surface](../../labs/apc-emulator/r157/README.md), [APC surface brief](../modules/apc_surface/README.md), [common product behavior](../../docs/one-minimidi.md). Earlier emulation and GridPico code support independent controller instances. [R102](../../labs/usb-descriptors/r102/README.md) is a separate physical hub test using a simulated controller device. Do not conflate actual lamps and echoed USB packets.

<a id="p85"></a>
## P85 Wrap and generic keyboard

[P85 Wrap lab](../../labs/p85-wrap/README.md) and [brief](../../labs/p85-wrap/BRIEF.md) preserve Jill's original chart, MIDI 21–108 for full keyboard, two middle playable octaves (48–71), hand split, pedal commands, 24 presets, four arp slots and five drum loops, click/meter/accent controls. [Original chart PDF link in v1](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/Keyboards/P85%20wrap%20manual.pdf) is a pointer from the lab, not a newly reviewed PDF. [R164 common player](../../labs/virtual-rig/r164/baseline/COMMON.md) pins R156 P85, [Android R176](../../labs/android/r170/README.md) provides native UI/USB profile implementation, [One miniMIDI](../../docs/one-minimidi.md) defines 25–88 keys/zero-to-three pedals. P85 Wrap functional evidence is distinct from physical generic MIDI input; no claim that every piano/pedal/strip combination was tested.

<a id="hid"></a>
## New HID mapping requirement

New scope: ordinary USB mouse, computer keyboard, touchpad/digitizer, gamepad/joystick and extensible report parser. The existing browser surfaces already demonstrate touch, pointer and keyboard interactions; those are not physical MCU USB HID-host validation. [TinyUSB example](https://docs.tinyusb.org/en/latest/examples/host/cdc_msc_hid.html) supports a reuse candidate. [WebHID specification](https://wicg.github.io/webhid/) explains why common input uses high-level browser events and why raw access is not universally available. [WebHID API](https://developer.mozilla.org/en-US/docs/Web/API/WebHID_API), [Pointer Events](https://developer.mozilla.org/en-US/docs/Web/API/Pointer_events), [KeyboardEvent](https://developer.mozilla.org/en-US/docs/Web/API/KeyboardEvent), [Gamepad API](https://developer.mozilla.org/en-US/docs/Web/API/Gamepad_API). New M43 mapping contract in [module catalogue](03-module-catalogue.md); no dedicated prior HID-musical report evidence was identified in the inspected indices.

<a id="cv"></a>
## TRS MIDI, CV/Gate and wireless hardware

[TRS MIDI board](../../hardware/trs-midi/README.md), [Serial MIDI brief](../modules/serial_midi/README.md), [CV/Gate A0](../../hardware/eurorack-cv/README.md), [CV/Gate brief](../modules/cv_gate/README.md). TRS board has four Type-A input and four output jacks and optional standalone USB. CV board defines 2 CV inputs/outputs and 2 gate/clock inputs/outputs, ADS8684 and DAC8552, proposed ±10 V input and ±5 V output, calibrated 1 V/octave and 0/+5 V gate. These are design targets requiring analog/physical checks; no general Eurorack voltage assumption.

<a id="wireless"></a>
## ESP32-S3 wireless processing

[Wireless Processing A1](../../hardware/processing-esp32/START_HERE.md) design: ESP32-S3-WROOM-1U-N8R2, Wi-Fi/BLE, WARBL2 central candidate, optional microSD, UART recovery, USB-C and TDM stack. This does not establish a working Xtensa module toolchain, BLE MIDI bridge or stack TDM firmware. The radio is optional in the overall system.

<a id="network"></a>
## Network and headless operation

[Virtual Rig R10/R11](../../labs/virtual-rig/README.md), [R167](../../labs/virtual-rig/r167/README.md), [R182](../../labs/virtual-rig/r182/README.md): SharedWorker/tab and WebSocket room behavior, local rendering, permissions and private file/IndexedDB boundaries. [R180](../../labs/apc-emulator/r180/README.md) headless Linux install/CPU emulation; live USB/HAT/systemd boot still need physical testing. [GridPico native Linux and WSS](#gridpico) supplies real earlier Linux/RTP and LAN precedents, with partial repeatability limits. Wi-Fi/network off is a fully valid local mode, not failure.

<a id="browser"></a>
## Browser, mobile, desktop and simulation

[Public Labs gallery](https://nevynit.github.io/miniMIDI-v2/), [Studio](../../labs/usb-descriptors/r181/README.md), [R178 portable player](../../labs/virtual-rig/r178/README.md), [R21](../../labs/virtual-rig/r21/README.md), [R182](../../labs/virtual-rig/r182/README.md), [Android R176](../../labs/android/r170/README.md). R178 exposes common serialized calls in Linux player.so and WASM; host tests compare digital results, not OS/MCU timing. R181 reuses Android touch UI and R178 WASM. R180 Linux CPU-emulated, not live Pi qualification. Browser API references: [AudioWorklet](https://developer.mozilla.org/en-US/docs/Web/API/AudioWorklet), [media capture](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getUserMedia), [IndexedDB](https://developer.mozilla.org/en-US/docs/Web/API/IndexedDB_API), [File System](https://developer.mozilla.org/en-US/docs/Web/API/File_System_API), [Web MIDI](https://developer.mozilla.org/en-US/docs/Web/API/Web_MIDI_API), [Web Serial](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API). Native Windows/macOS adapters are proposed scope, not verified by Linux binaries.

<a id="probe"></a>
## Debug, SWD, serial, diagnostics and board instruments

[Probe Hub brief](../../labs/probe-hub/BRIEF.md), [README](../../labs/probe-hub/README.md), [BENCH.md](../../labs/environment/BENCH.md), [R26 signal inspection](../../labs/probe-hub/r26/README.md), [R38 pin release](../../labs/probe-hub/r38/README.md), [R95 fitted peripherals](../../labs/probe-hub/r95/README.md), [R131 handback](../../labs/probe-hub/r131/README.md), [webcam procedure](../../labs/environment/WEBCAM.md). Physical four-port probe provides UART links and selectable SWD; Delta is UART-only under current bench rules. Probe functions are development tools as well as a precedent for the new Compute controller, not evidence that the final four-MCU board exists. [Diagnostics lab](../../labs/diagnostics/BRIEF.md) is retired independently; v1 logging and probe work remain references.

<a id="acoustic"></a>
## Acoustic paths, metering and instrumented measurements

[R20 actual controller/speaker/mic trial](../../labs/apc-emulator/hardware/README.md), [R02 digital/acoustic records](../../labs/audio-buffers/docs/results/README.md), [R97 bounded mono](../../labs/audio-buffers/r97/README.md), [Probe Hub](../../labs/probe-hub/README.md). The round plan lists R01/R30 acoustic and R95 peripheral trials. R20 explicitly noted speaker breakup, so it is evidence of a test configuration, not a recommended output level or full acoustic certification. Prefer silent digital fixtures and exact PCM/event comparisons for development. Webcam/logic analysis are external test instrumentation, not mandatory product peripherals.

<a id="patchbay"></a>
## Patchbay, audio graph and MIDI routing

[Patchbay scope](../../labs/patchbay/SCOPE.md), [R158 graph](../../labs/patchbay/r158/README.md), [R158 ARM size report](../../labs/patchbay/r158/results/arm.txt), [Audio Graph brief](../modules/audio_graph/README.md), [shared product baseline](../../docs/one-minimidi.md). R158 is portable C++ with physical/simulated endpoint roles, independent mono paths, held-map retirement and explicit graph behavior; actual physical I/O lives elsewhere. No generic arbitrary SysEx/MIDI2 support claimed by R158. Earlier physical routing fixtures include GridPico and the USB/TDM bridge.

<a id="dsp"></a>
## DSP, instruments, filters, MIDI processing and modulation

[DSP-VM brief](../../labs/dsp-vm/BRIEF.md), [scope](../../labs/dsp-vm/SCOPE.md), [lab](../../labs/dsp-vm/README.md), [original synth scope](../../labs/synth-engine/BRIEF.md), [shared values](../../labs/orchestration/BUFFERS.md), [R128 drum-driven modulation](../../labs/dsp-vm/r128/README.md), [R159 rack](../../labs/dsp-vm/r159/README.md). The current rack includes native two-/six-operator FM, VM instruments, drums and mixed effects, fixed/shared/hybrid voice limits and preserved releases. Other algorithms (harmonic/inharmonic/formant, general oscillator/noise, RBJ filters) are original scope. Chorus/flanger, arbitrary dynamics, other custom DSP algorithms are explicitly candidate capability families, not asserted existing independent measured modules. Use the existing source and fixtures before choosing the final package split.

<a id="native"></a>
## Native-code execution, packing and memory placement

[Architecture native research](../architecture/sources.md#r-native-r17), [R16](../../labs/dsp-vm/r16/README.md), [R17](../../labs/dsp-vm/r17/README.md), [R35/R36](../architecture/sources.md#r-native-pool), [R132/R159](../architecture/sources.md#r-native-later), [R33 physical RP2350](../../labs/dsp-vm/r33/README.md). R16 compares VM and native paths on actual hardware; R17 loads restricted native code; later pools share components/tables. The complete generic C++ ABI, offline linker, context-linked XIP contract and PSRAM timing are not yet established. R16 PSRAM CSV is analytical; distinguish XIP flash tests from measured PSRAM. See [detailed native evidence](../architecture/07-evidence-and-validation.md), [external compiler/linker research](../architecture/06-toolchains-and-reuse.md) and [source register](../architecture/sources.md).

<a id="sequencer"></a>
## Transport, recording, loops and automation

[Sequencer scope](../../labs/sequencer/SCOPE.md), [R47](../../labs/sequencer/r47/README.md), [R92 retrospective](../../labs/sequencer/r92/README.md), [R141 tape relay](../../labs/sequencer/r141/README.md), [R160 score/tape](../../labs/sequencer/r160/README.md), [R15](../../labs/audio-buffers/r15/README.md), [transport brief](../modules/transport/README.md). R160 verifies score/tape exchange and emulated Arm builds; its larger code size includes test harness and other functionality. R141 uses simulated storage service traces. Physical board/SD evidence is separately in storage and TDM groups. Preserve original jump decision: no automatic reconstruction of skipped cues/releases, no implicit Panic. A standalone arp can run without a playing score.

<a id="lua"></a>
## Lua setup, console, macros and shared state

[Lua runtime brief](../../labs/lua-runtime/BRIEF.md), [README](../../labs/lua-runtime/README.md), [R07 setup without resident script](../../labs/lua-runtime/r07/README.md), [R43 USB/UART consoles](../../labs/lua-runtime/r43/README.md), [R118](../../labs/lua-runtime/r118/README.md), [R129 gesture Learn](../../labs/lua-runtime/r129/README.md). Current console logic supports temporary workspaces, binary packing, closing script while music continues. Historical tests free workspace allocation, not necessarily every linked interpreter code byte. The new optional native package design adds actual code residency/lifecycle separation. Lua remains optional at runtime and useful offline; no full device-side planner is required.

<a id="crossing"></a>
## Integrated Crossing and common product evidence

[One miniMIDI](../../docs/one-minimidi.md), [build record template](../../docs/build-record.md), [R164 common nine-build baseline](../../labs/virtual-rig/r164/baseline/COMMON.md), [R171 alignment](../../labs/patchbay/r171/README.md), [R178 Crossing 1.5 portable player](../../labs/virtual-rig/r178/README.md), [R180 Linux](../../labs/apc-emulator/r180/README.md), [R181 Studio](../../labs/usb-descriptors/r181/README.md), [R182 MIDI Room](../../labs/virtual-rig/r182/README.md), [R184 offline candidate](../../labs/stack-boot/r184/README.md), [R176 Android](../../labs/android/r170/README.md). Later R183/R185 appear in the experiment plan; no final ten-target pass is inferred from that plan. The exact common project and source pins are recorded by the releases. [Jill's supplied Crossing 1.5 footprint](../architecture/evidence/crossing-1.5-footprint.md): 1,622 KiB embedded content, 339 KiB software/remaining data, approximate linked attribution. Not independently rebuilt during this census.

<a id="v1"></a>
## Original miniMIDI v1 driver and runtime sources

All paths below refer to pinned v1 commit 0554c951f9e52ea1ed30e5dffdb40c7ba37192d5. The tree and selected headers were reviewed; source presence is historical implementation evidence, not proof of current hardware tests.

| Source | Capabilities retained in census |
| --- | --- |
| [mod_Display.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Display.h) | SSD1306-style framebuffer, text/geometry, DMA refresh |
| [mod_Encoders.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Encoders.h) | quadrature/PIO decoder and buttons |
| [mod_Joys.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Joys.h) | ADC X/Y joystick and button |
| [mod_LedStrip.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_LedStrip.h), [mod_Blink.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Blink.h) | LED strip, PIO/DMA, HSV and pixel mapping, PWM/status light |
| [mod_I2S_Audio.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_I2S_Audio.h) | PIO I²S start/stop and DMA handler |
| [mod_USB.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB.h), [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src) | SOF timing, USB_Audio/USB_MIDI/USB_CDC/USB_MSC modules, SD, UART, configuration |
| [mod_UART.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_UART.h) | UART MIDI/CLI and log target |
| [src/dsp](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/dsp), [mod_DSP.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_DSP.h), [mod_USB_Audio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_USB_Audio.cpp) | fixed-point, wave/filter/envelope primitives and circular shared tracks |
| [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src) | mod_Sequencer, mod_Synth, mod_Lua, mod_config, mod_Stdio, parser and packing source |

<a id="legacy"></a>
## Parser/compiler and retired experimental areas

[Config Compiler](../../labs/config-compiler/BRIEF.md), [Parser Engine](../../labs/parser-engine/BRIEF.md), [Fixed Point](../../labs/fixed-point/BRIEF.md), [Diagnostics](../../labs/diagnostics/BRIEF.md), [Synth Engine](../../labs/synth-engine/BRIEF.md). Parked/retired as independent labs; preserve useful original language, package/label/alignment, grammar/regex, binary packing, numerical and synthesis ideas. Do not restart them or prescribe separate binaries simply because they exist. Their output may become Workbench tools, portable helpers or engine modules under the final architecture.

<a id="gridpico"></a>
## GridPico — reusable implementation precedents

All links pinned to 2fa07061ca184bee3b4c56f3320a6d7efc78adb0:

- [Pico target](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/pico-target.md): RP2040-Zero installed release with native USB CDC, separate powered PIO USB hub GP14/15, managed route edit, autonomous startup and cooperative BOOTSEL. Do not copy its pinout to unrelated boards.
- [Linux MIDI adapter](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/linux-midi-adapter.md): ALSA verified locally; real x86-64/arm64 Pi RTP-MIDI selected sessions exact receipts and scoped releases; other attempts timed out, repeatability/latency/Windows acceptance open.
- [Pi recorder](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/pi-recorder.md): native LAN router/recorder and SSH fallback verified on stated versions; headless service precedent.
- [Browser MIDI](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/browser-midi.md): offline read-only landing drive, serial terminal and Web APC verified for stated release/origin.
- [WebSocket MIDI](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/websocket-midi.md): loopback, isolated TLS/mTLS, selected independent native LAN tests and headed Linux Chrome WSS; wider operator/two-host acceptance open.
- [Local router](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/local-router.md), [MIDI file](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/midi-file.md), [Patchbay](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/patchbay.md) are additional interface references. No third-party or older project source is copied into firmware by this inventory.

## Crosswalk: every existing firmware module directory

The inspected main tree confirms **32 module directories** plus two computer tool directories, matching the old overview. The table enumerates every directory actually present. Several legacy briefs split differently from the agreed HAL/native-module architecture; preserve their functions, not necessarily their file boundaries.

| Existing brief | New inventory IDs |
| --- | --- |
| [apc_surface](../modules/apc_surface/README.md) | H49, M39, M42 |
| [audio_graph](../modules/audio_graph/README.md) | M20–M23 |
| [audio_tdm](../modules/audio_tdm/README.md) | H21, M05, M11 |
| [biquad](../modules/biquad/README.md) | M55 |
| [boot](../modules/boot/README.md) | H01, M01, M07 |
| [buttons](../modules/buttons/README.md) | H41, M41 |
| [codec_config](../modules/codec_config/README.md) | H13–H17 |
| [cv_gate](../modules/cv_gate/README.md) | H54, H55, M84 |
| [discovery](../modules/discovery/README.md) | H23, H60, M09 |
| [dsp_vm](../modules/dsp_vm/README.md) | M49–M71, especially M68–M70 |
| [flash_store](../modules/flash_store/README.md) | H36, M73, M74 |
| [key_lights](../modules/key_lights/README.md) | H47, M42 |
| [oled](../modules/oled/README.md) | H45, M46 |
| [panel_surface](../modules/panel_surface/README.md) | M41, M38 |
| [patch_loader](../modules/patch_loader/README.md) | M02, M81 |
| [patchbay](../modules/patchbay/README.md) | M13–M21 |
| [pixels](../modules/pixels/README.md) | H47, M47 |
| [recorder](../modules/recorder/README.md) | M78, M79 |
| [reference_synth](../modules/reference_synth/README.md) | M49–M55 |
| [resource_plan](../modules/resource_plan/README.md) | M87 offline, M02 on device |
| [runtime](../modules/runtime/README.md) | M01–M06 |
| [sd_store](../modules/sd_store/README.md) | H35, H39, M73, M77 |
| [sequencer](../modules/sequencer/README.md) | M28–M37 |
| [serial_midi](../modules/serial_midi/README.md) | H53, M14 |
| [session](../modules/session/README.md) | M38, M80, M82 |
| [stack_i2c](../modules/stack_i2c/README.md) | H07, H60 |
| [stack_setup](../modules/stack_setup/README.md) | M10, H61–H63 |
| [tdm_packets](../modules/tdm_packets/README.md) | H22, M11 |
| [transport](../modules/transport/README.md) | M28, M29 |
| [usb_device](../modules/usb_device/README.md) | H19, H25–H29, M14 |
| [usb_host](../modules/usb_host/README.md) | H18, H23, H24, H28, H30–H34 |
| [web_surface](../modules/web_surface/README.md) | H51, H58, M44 |
| [patch_compiler tool](../tools/patch_compiler/README.md) | M85–M87 |
| [web_app tool](../tools/web_app/README.md) | M88 |

The directory list above is the census coverage check.

## Crosswalk: every top-level lab area

[Round plan](../../labs/orchestration/rounds/PLAN.md) and [lab index](../../labs/README.md) provide the comprehensive historical experiment entry points. This table records what each family contributes; detailed references above indicate inspected results and limitations. No rounds were started or resumed.

| Lab area | Inventory coverage |
| --- | --- |
| [_template](../../labs/_template/README.md) | lab conventions; not product feature |
| [android](../../labs/android/r170/README.md) | A profile, touch, USB MIDI, native player, files/audio |
| [apc-emulator](../../labs/apc-emulator/README.md) | APC, panel/LED feedback, Linux headless player |
| [audio-buffers](../../labs/audio-buffers/BRIEF.md) | shared tracks, physical TDM, clock, tape, output |
| [config-compiler](../../labs/config-compiler/BRIEF.md) | authoring, package/link preparation, parked |
| [diagnostics](../../labs/diagnostics/BRIEF.md) | log channels/targets, retired independently |
| [dsp-vm](../../labs/dsp-vm/README.md) | DSP, MSP, native code, sample player, shared values and effects |
| [environment](../../labs/environment/BENCH.md) | actual bench boards, serial/SWD, acoustic and camera checks |
| [fixed-point](../../labs/fixed-point/BRIEF.md) | numerical helpers, retired independently |
| [lua-runtime](../../labs/lua-runtime/README.md) | setup, console, bindings, packing, macros |
| [mmedia](../../labs/mmedia/README.md) | asset library, preparation, portable media and travel builds |
| [object-store](../../labs/object-store/README.md) | file, object, flash, SD, USB snapshot, project and persistence |
| [orchestration](../../labs/ORCHESTRATION.md) | shared contracts, musical design, experiment ledger |
| [p85-wrap](../../labs/p85-wrap/README.md) | generic piano/control surface, pedals and feedback |
| [parser-engine](../../labs/parser-engine/BRIEF.md) | grammar/regex and authoring tools, parked |
| [patchbay](../../labs/patchbay/README.md) | MIDI/audio graph, endpoint identity, routing and state |
| [probe-hub](../../labs/probe-hub/README.md) | UART/SWD, measurements, OLED, LCD HAT |
| [sequencer](../../labs/sequencer/README.md) | musical time, MIDI Memory, patterns, tape and automation |
| [stack-boot](../../labs/stack-boot/BRIEF.md) | discovery/boot, update, board profiles, RP2350 host builds |
| [synth-engine](../../labs/synth-engine/BRIEF.md) | historical synth primitives, retired independently |
| [tools](../../labs/tools/) | lab utilities and development/test tooling |
| [usb-descriptors](../../labs/usb-descriptors/README.md) | composite USB, USB host, MIDI/audio/MSC/CDC, Studio |
| [virtual-rig](../../labs/virtual-rig/README.md) | WASM, simulated stack, cross-platform player, network |

The next step is a separate development plan using these capability IDs and precise contract/test dependencies. This register does not mark untested features as complete or rank them by priority.
