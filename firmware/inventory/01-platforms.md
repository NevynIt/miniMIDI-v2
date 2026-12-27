# 01 · Platforms, peripherals and board profiles

[Inventory](README.md) · [HAL catalogue and matrix](02-hal-catalogue.md) · [Modules](03-module-catalogue.md) · [Evidence](05-evidence.md)

## Target families

Each configuration selects ISA/ABI, a Board Profile, Memory Profile and HAL capability set. The same package is independent of the memory capacity of compatible targets; the linked performance plan is not. See [architecture chapter 01](../architecture/01-system-and-targets.md) and [deployment](../architecture/05-build-and-deployment.md).

| ID | Target / mode | Implementation route | Configuration and constraints | Existing evidence |
| --- | --- | --- | --- | --- |
| W | Browser WASM, standalone offline | C++ WASM engine; JS host adapter; virtual audio/MIDI/HID/LED/display/stack; Web Audio | Sample rate/quantum adapter; origin-local IndexedDB; import/export; no network needed after app assets available | [R178](../../labs/virtual-rig/r178/README.md), [R181](../../labs/usb-descriptors/r181/README.md), [R21](../../labs/virtual-rig/r21/README.md) |
| W+ | Browser with physical gear or network | W plus Web MIDI, Web Serial, media, permitted WebHID/WebUSB and WebSocket; local bridge if required | Permission, origin, device selection, secure-context/support limits; network opt-in, local playback remains independent | [R181](../../labs/usb-descriptors/r181/README.md), [R182](../../labs/virtual-rig/r182/README.md), [GridPico browser](05-evidence.md#gridpico) |
| P | Native PC, offline or connected | C++ native engine/test harness; OS MIDI/audio/files/serial/HID; desktop UI optional | OS/CPU ABI; Linux ALSA, Windows native audio/MIDI, macOS Core Audio/Core MIDI are candidate adapters; raw hardware access optional; Wi-Fi/Ethernet not required | [R178 Linux x86-64](../../labs/virtual-rig/r178/README.md), [GridPico Linux](05-evidence.md#gridpico); Windows/macOS new adapters |
| L | Headless Linux PC / Pi Zero / Zero W / Zero 2 W | Same native engine, ALSA, file store, OS USB, serial, optional GPIO/I²C/SPI/HAT, service supervisor | Original Zero ARMv6 hard-float; Zero 2 W select actual userspace ABI (arm64/armhf); network off or on; local control, boot profile, logs and recovery independent of remote UI | [R180](../../labs/apc-emulator/r180/README.md) CPU emulation; physical Linux adapter precedents in GridPico |
| M0 | RP2040 Cortex-M0+ generic | Pico SDK, TinyUSB, PIO/DMA, optional modules, external interfaces as wired | 264 KiB SRAM; actual flash geometry; no RP2350-native PSRAM XIP assumption; no mandatory Wi-Fi, display, codec or SD | [R122](../../labs/usb-descriptors/r122/README.md), [R02](../../labs/audio-buffers/docs/results/README.md) |
| M33 | RP2350 Cortex-M33 generic | Same firmware contracts plus target-specific native code and QMI | 520 KiB SRAM; PSRAM optional; flash optional only with supported RAM boot; explicit float/security ABI, clock and resource map | [R16/R17](../architecture/sources.md#r-native-r17), [R122](../../labs/usb-descriptors/r122/README.md), [R184](../../labs/stack-boot/r184/README.md) offline |
| RV | RP2350 Hazard3 | Separate RISC-V native toolchain and HAL port | Same logical capabilities if implemented, distinct calling convention/relocations/startup; do not run ARM packages | New port; [toolchain architecture](../architecture/06-toolchains-and-reuse.md) |
| S | Dedicated miniMIDI stack / standalone module | M33 (and supported other controllers) with board-specific HAL profile; combinations below | TDM topology, mux paths, slot writers, reset/power/IRQ, per-board memories, terminal lanes, SWD peers | Board designs and separate lab proofs; not all assembled combinations verified |
| A | Android native (existing additional target) | Native C++ engine via JNI; Java/Kotlin OS adapters/UI; USB host, touch, app files/audio | Android permissions and activity/service/audio focus lifecycle; no assumption of continuous background sound | [R170/R176](../../labs/android/r170/README.md) |
| E | ESP32-S3 Wireless Processing (additional hardware) | ESP-IDF HAL candidate; Wi-Fi/BLE, USB native where supported, optional SD, stack TDM | Xtensa backend/package ABI and memory layout distinct from ARM; no automatic RP PIO compatibility | [Wireless Processing A1](../../hardware/processing-esp32/START_HERE.md) design |

P and L share portable code; a native desktop and a headless target are runtime profiles, not separate musical engines. The HAT and physical GPIO are optional adapters on suitable Linux targets. A Wi-Fi-less target does not lose local musical functionality. W/W+ are one browser target with different permissions/capabilities. PC and browser virtual peripherals also provide deterministic fixtures for embedded HAL behavior. None of the candidate PC OS adapters is claimed verified merely from the x86-64 replay.

## Named development and travel boards

| Board / profile | Capabilities to describe in Board Profile | Qualification / reference |
| --- | --- | --- |
| Raspberry Pi Pico / Pico 2 (non-W) | Native USB role, GPIO/ADC/PWM, PIO/DMA, flash, SWD, optional wired SD/I²S/display | [USB host builds](../../labs/usb-descriptors/USB-HOST.md), [digital board fixture](../../labs/virtual-rig/r108/board/README.md) |
| Waveshare RP2040-Zero | Native USB, alternate PIO USB pins when fitted, tiny breakout, onboard pixel/LED as applicable, UART/SWD | [GridPico Pico target](05-evidence.md#gridpico), [bench profiles](../../labs/environment/BENCH.md) |
| YD-RP2040 (Bravo/Charlie and earlier three-board rigs) | Own pinout, TDM lanes, UART/SWD, external USB audio/SD only as fitted; no cross-copy of board wiring | [R02](../../labs/audio-buffers/docs/results/README.md), [bench R9](../../labs/environment/BENCH.md) |
| WeAct RP2350B / Alpha | Actual flash/SD, native USB and host breakout, RP2350B pin map, 520 KiB SRAM; optional PSRAM only if actually fitted | [R80 offline](../../labs/usb-descriptors/r80/README.md), [R122 physical](../../labs/usb-descriptors/r122/README.md) |
| Waveshare RP2040-PiZero | This is an MCU board, not a Linux Pi. Native/PIO USB, microSD, exposed SPI/ADC/GPIO, optional HAT interposer; other pin functions (HDMI/DVI, etc.) must be reserved if used | [R138](../../labs/object-store/r138/README.md), [R162 wiring](../../labs/probe-hub/r162/WIRING.md) |
| Waveshare RP2350-USB-C 34641 | R184 uses native host, PIO device GP12/13, GP16 RGB, reserved SPI0 SD GP4–7, 2 MiB W25Q16; fixed CC constraints and shared supply | [R184](../../labs/stack-boot/r184/README.md) offline candidate. Other role choices require their own electrical/firmware qualification |
| Delta compute-only RP2040-Zero | Existing bench resident UART update path, external power, no PC USB in normal bench use | [BENCH.md](../../labs/environment/BENCH.md); not the proposed flashless RP2350 SWD workers |
| Linux Raspberry Pi Zero / Zero W / Zero 2 W | Actual USB/ALSA endpoints, SD filesystem, optional Wi-Fi and HAT. ARMv6 vs AArch64/armhf | [R180](../../labs/apc-emulator/r180/README.md), [R162](../../labs/probe-hub/r162/README.md) |
| Probe Hub 4 | Four independent UART paths, selectable SWD, host serial/command channel; bench tool not required in a music performance | [Probe Hub](../../labs/probe-hub/README.md), [wired bench](../../labs/environment/BENCH.md) |

A generic Pico W/Pico 2 W or other RP board is a possible extra Board Profile, not a validated wireless target. A bare MCU/board without a particular peripheral advertises it absent. Do not equate bare CPU capability with the existence of connectors or drivers.

## All dedicated board families

| Board | HAL resources and configurable features | Logical contribution | Source / status |
| --- | --- | --- | --- |
| Base A1, four-slot | USB device and PIO host wiring, SD, shared TDM clock/data, root I²C mux and terminal lanes, power/reset/IRQ, flash and fitted memory | System coordinator, local engine and stack services | [Design](../../hardware/base/README.md), [GPIO](../../hardware/base/interface/base_gpio_map.csv); prototype checks outstanding |
| Base A2 two-slot dual-face | Two bays per face, four mux branches, USB device/host, dedicated 5 V, microSD; share TDM across both faces | Same coordinator contract, distinct topology | [Design](../../hardware/base-two-slot/README.md), [GPIO](../../hardware/base-two-slot/interface/base_gpio_map.csv) |
| Compact Base A0 dual-face | One bay per face; independent I²C controllers, common TDM, single native USB device/power, CC ADC sensing and stack power switch | Two independently scanned faces, same audio timeline | [Design/GPIO](../../hardware/base-dual-face/README.md), [GPIO map](../../hardware/base-dual-face/interface/gpio_map.csv) |
| Processing A3 RP2350A | Local flash, optional PSRAM/SD, native/PIO USB paths, local I²C and descriptor, stack follower TDM/driver controls, reset/debug | General purpose processing, standalone or stack | [Design](../../hardware/processing/START_HERE.md) |
| Wireless Processing A1 ESP32-S3 | Wi-Fi 2.4 GHz, BLE central (WARBL2 candidate), USB device, optional SPI SD, UART recovery, selected stack/USB power, I²C/TDM | Network and BLE MIDI, remote processing if qualified | [Design](../../hardware/processing-esp32/START_HERE.md); distinct MCU port, stack not proven |
| Compute A0 | N0 RP2350 with flash, N1–N3 flashless by default, optional per-node memory, SWD to workers, per-node TDM writers, mux/EEPROM, no external USB/SD/analog ports | Four logical compute endpoints under one physical board | [Floorplan](../../hardware/compute/README.md), [GPIO candidates](../../hardware/compute/gpio_map.csv); not fabrication-ready |
| Audio | TLV320AIC3101, two stereo input jacks, two line-output jacks, isolated I²C branch, reset/ADC arm, BCLK/FS and codec lanes; selectable analog routing and codec time slots | ADC/DAC PCM endpoints, repeated Audio modules | [Design/BOM](../../hardware/audio/README.md), [pinout](../../hardware/audio/connector_pinout.csv), [codec brief](../modules/codec_config/README.md) |
| UI terminal | 12 tactile switches via TCA9555, I²C OLED header, discovery; one independent button/display instance per terminal | Physical surface and startup status | [Design](../../hardware/ui/README.md), [button map](../../hardware/ui/button_map.csv), [OLED pins](../../hardware/ui/oled_pinout.csv) |
| LED terminal | WS2812C 8×8 RGB, data input/expansion output, selectable 5 V supply and data source, descriptor | Pixel matrix or chain; key lights, meters and state | [Design](../../hardware/led/README.md) |
| TRS MIDI A0 | Four independent Type-A inputs and outputs, native USB standalone, 2 UART pairs + 2 PIO RX/TX pairs proposed, isolated electrical receivers/drivers, stack TDM | Serial MIDI endpoints, MIDI bridge | [Design](../../hardware/trs-midi/README.md); PCB verified digitally, physical timing not proven |
| Eurorack CV/Gate A0 | 2 CV in, 2 CV out, 2 gate/clock in, 2 gate/clock out; ADS8684 ADC, DAC8552 DAC, calibrated ranges; standalone USB, TDM | DC modulation, pitch 1 V/octave, clock/gate/trigger | [Design](../../hardware/eurorack-cv/README.md); calibration/electrical tests pending |
| Spacer | Pass-through and height advance, no active descriptor/CPU | Topology placeholder, scan past empty height | [Design](../../hardware/spacer/README.md) |

The two base variants with root mux use the selected branch and strapped height; the compact base uses independent buses. Address identity includes path, not only I²C address. UI/LED are end modules; spacers consume height. Audio line jacks do not imply eight simultaneous independent codec channels. The codec's actual converter and analog-routing capabilities, clock mode and slot map determine what is available; each Audio board receives an explicit configuration. Multiple codec transmitters must not drive the same bus slot simultaneously.

## Execution and timing profile

The Board/Memory Profile is paired with a timing profile: CPU/ISA and frequency, qualified executable and data regions, allowed SRAM banks/bus/DMA/IRQ assumptions, each core's Per Block/RR/service budget, job affinity, and maximum service intervals. Baseline MCU Per Block execution is internal SRAM-only for the complete hot path. The default two-core split reserves Core 0 for HAL and services and Core 1 for musical processing; other qualified splits and single-core execution are supported. PC and browser fixtures exercise the same 32-frame contract without implying OS/browser hard-real-time qualification. See [execution and timing](../architecture/08-module-execution-and-timing.md).

## Board Profile semantic example

```yaml
target: rp2350-arm
board_id: my-rp2350-base
capabilities:
  usb: {native_role: device, optional_pio_role: host}
  sd: {bus: spi0, pins: {sck: profile, miso: profile, mosi: profile, cs: profile}}
  tdm: {clock_role: master, lanes: profile, slot_map: prepared}
  audio: {codec_instances: [], endpoints: []}
  display: {instances: []}
  hid_host: {enabled_classes: [mouse, keyboard, digitizer, gamepad]}
  memory: {flash_bytes: probed_or_profile, psram_bytes: 0}
network: {enabled: false}
```

This example is intentionally not an actual pin map. The compiler/workbench consumes physical pin/clock/resource assignments and optional endpoint configs; the resident kernel loads an explicit plan. A real profile includes GPIO/pin mux, active levels, clock dividers, IRQ/DMA/PIO allocations, power and USB role constraints, bus identity, device addresses, codec clocks and flash geometry. See [HAL catalogue](02-hal-catalogue.md) for per-capability fields and [architecture deployment](../architecture/05-build-and-deployment.md) for the boot compatibility boundary.
