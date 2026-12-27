# 02 · Hardware Abstraction Layer — capability catalogue

[Inventory](README.md) · [Platforms](01-platforms.md) · [Module catalogue](03-module-catalogue.md) · [Evidence register](05-evidence.md)

## Engine-visible classification

The agreed [five HAL device families](06-hal-device-families.md) group these 65 detailed capabilities by the protocol visible in shared memory, not by their physical transport. They are the controlling high-level interface refinement. The group headings below remain useful for locating driver and hardware evidence. No mandatory per-message MIDI timestamp is required at the Engine boundary; external adapters and diagnostic fixtures may retain timing information internally. All device-facing exchanges are asynchronous. Communication Streams includes generic RX/TX byte streams (e.g. H27 USB CDC and UART) alongside distinct MIDI records. HAL synchronous calls and service steps have bounded durations; physical transfers complete separately. IRQ, USB Audio, TDM/I2S and buffer handoffs have their own deadline allowances in the per-core plan.

## Interface contract

A HAL capability is an implementation of a logical endpoint or a platform mechanism, not a requirement for every board to physically contain it. It advertises identity, capabilities, current availability and configuration. It exposes prepared data, events and service requests through the shared arena contracts. DMA/OS/browser callbacks publish completion or input records; they do not call arbitrary engine C++ code. A thin ABI wrapper may submit a request. Physical media access and blocking OS calls belong outside audio processing.

```mermaid
flowchart LR
  P[Board / HAL profile] --> H[Selected HAL adapter]
  D[Real device or virtual fixture] <--> H
  H <--> Q[Static request / completion / event regions]
  H <--> B[Frame-tagged shared data blocks]
  Q <--> E[Portable native modules]
  B <--> E
  C[Frame clock + epoch] --> H
  C --> E
```

Every endpoint should have common identity/lifecycle metadata: stable logical ID, physical or virtual source, platform path, direction, signal type/format, capabilities, connection generation, configured/available/ready state, error information and current binding. Separate endpoint identity from current USB address; repeated identical devices and repeated I²C addresses need explicit path/instance selection. An endpoint can be absent, disconnected, simulated, blocked by permission or not configured. Do not silently substitute virtual data for missing physical input.

**Configuration is split:** physical GPIO, buses, clocks, electrical resources and platform APIs are Board/HAL Profile data; audio/MIDI routing, parameters, gestures, sequences and DSP choices are performance/module configuration. A device's user-facing UI may combine both without merging ownership. Use 64-byte logical storage units, not a requirement that every report, I²C transfer, USB packet or storage sector is 64 bytes. Publication, sample conversion and queue lifetimes follow [architecture chapters 02 and 04](../architecture/02-memory-buffers-and-clock.md).

The names below are proposed semantic interfaces. They are not existing header signatures. Generic hardware capabilities are deliberately listed alongside concrete endpoint profiles (for example GPIO versus UI button bank, USB HID versus mouse). This is a capability taxonomy, not a proposed one-driver-per-row code layout.

## Configuration catalogue and implementation matrix

The **configuration** table for each group specifies function, interface and fields. The following **platform matrix** specifies the intended backend or simulation. W = browser WASM (offline with virtual endpoints, connected where permitted); P = native PC (Windows/macOS/Linux backends as available); L = headless Linux/Pi Zero; M0 = generic RP2040; M33 = generic RP2350 ARM; S = dedicated board profiles; A/E = additional Android and ESP32-S3 considerations. The RP2350 RISC-V backend inherits hardware possibilities only after its separate ISA/SDK/HAL port is implemented. No physical peripheral is mandatory on a generic board.

P/F/B/D/N status is defined in [the overview](README.md#reading-the-status-correctly). Status describes prior evidence, **not** release readiness for the new native-module architecture. Links point to the evidence group containing the underlying reports and their limitations.

### Core hardware, clocks and execution

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H01 · CPU startup, identity, reset and recovery** | boot/reset reason, capabilities, board ID, restart/bootloader command | CPU/ISA/ABI, silicon/board revision, clocks, boot mode, unique ID, reset cause | D/P · [Evidence](05-evidence.md#boot) |
| **H02 · Frame clock and monotonic timer** | frame counter + epoch, monotonic timestamp, timer event | sample rate (48 kHz baseline), 32-frame job, clock source, epoch, timestamp conversion | P/F · [Evidence](05-evidence.md#tdm) |
| **H03 · Core/worker dispatch, IRQ and critical handoff** | scheduled work, wake, completion, CPU load counters | core/worker affinity, interrupt sources, queue depths, priority, ownership | D/F · [Evidence](05-evidence.md#architecture) |
| **H04 · GPIO digital in/out** | read/write pin, edge events, pin ownership | physical pin, mux, input/output, pull, drive strength, active level, startup state | D/P · [Evidence](05-evidence.md#boards) |
| **H05 · ADC general-purpose and analog controls** | raw code and timestamp, sample channel; calibration applies in adapter | channel, resolution, reference, rate, scale/offset, oversampling, attenuation | D · [Evidence](05-evidence.md#v1) |
| **H06 · PWM / basic DAC-like control** | set duty/frequency, enable output | pin, slice/channel, freq, duty, idle state, filter if analog use | D · [Evidence](05-evidence.md#v1) |
| **H07 · I²C controller and targets** | addressed transactions, read/write registers, completion | bus, SDA/SCL, rate, address, mux path, repeated-start, timeout, pull-ups | D/F · [Evidence](05-evidence.md#boards) |
| **H08 · SPI controller and targets** | transaction, chip select, DMA completion | bus, MOSI/MISO/SCK/CS, mode, rate, bit order, device ownership | D/F · [Evidence](05-evidence.md#hat) |
| **H09 · UART / byte-stream transport** | RX/TX records with timestamps; serial open/configure | pins, port, baud, parity, stop bits, buffer, framing/protocol | P · [Evidence](05-evidence.md#probe) |
| **H10 · PIO, DMA and transfer engine** | prepare transfer, submit, complete; hardware ownership outside engine | SM/program placement, DMA channels/DREQ, chain, transfer width, ring, alignment, IRQ | P/F · [Evidence](05-evidence.md#tdm) |
| **H11 · Power, USB-C role, VBUS and board enable** | power capability/state, enable switch, reset and fault events | supply profile, USB role, VBUS switch/sense, CC thresholds, stack enable, budget, startup defaults | D · [Evidence](05-evidence.md#boards) |
| **H12 · Memory discovery and mapped SRAM/PSRAM/flash** | report regions and attributes; init external memory; transfer/cache operations | region bases/sizes, bus/CS, part, clock, XIP/cache aliases, exec/write flags, reservation | P/B/D · [Evidence](05-evidence.md#native) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H01 | model / worker | process lifecycle | service lifecycle | ROM / SDK | ROM / SDK | per-controller; compute workers SWD | app / SDK |
| H02 | AudioWorklet or virtual ticks | OS audio clock / model | ALSA or local clock / model | timer/PIO/FS | timer/PIO/FS | Base master, followers count FS | OS audio / ESP timer |
| H03 | workers / deterministic scheduler | threads / model | threads / model | 2 cores, IRQ | 2 cores, IRQ | per MCU; optional separate real-time core | OS/RTOS mechanism |
| H04 | virtual pin | bridge / mock | GPIO character device if present | SDK GPIO | SDK GPIO | profile-selected lines | mock / ESP GPIO |
| H05 | slider / simulated | USB ADC / mock | external ADC / mock | on-chip ADC | on-chip ADC | CC sensing, board inputs where routed | touch/ESP ADC |
| H06 | virtual signal | bridge / mock | PWM if exposed | PWM | PWM | status/backlight/control where fitted | OS / ESP PWM |
| H07 | virtual register model | adapter / mock | i2c-dev / mock | I²C / PIO if qualified | I²C / PIO if qualified | selected stack/local buses | mock / ESP I²C |
| H08 | virtual transactions | adapter / mock | spidev / mock | SPI/PIO | SPI/PIO | SD, CV ADC/DAC, optional display | mock / ESP SPI |
| H09 | Web Serial / simulated | OS serial / virtual pair | tty / virtual pair | UART/PIO | UART/PIO | TRS MIDI or debug/commissioning | USB/ESP UART |
| H10 | timed model | copy / timing model | copy / device-specific DMA | PIO/DMA | PIO/DMA | TDM, USB, I²S, RGB and UART leases | native host / ESP DMA |
| H11 | virtual power | OS device power / model | OS / fitted GPIO | external circuitry required | external circuitry required | Base CC sense / stack power; per-board selectors | OS / ESP board |
| H12 | linear memory model | allocated regions | allocated regions | SRAM + XIP NOR; optional SPI storage not native PSRAM | SRAM + optional QMI memory | per-node fitted memory; worker can be SRAM-only | heap / ESP memory variant |

### Audio, conversion and distributed transport

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H13 · Digital audio I²S / PCM bus** | PCM RX/TX blocks, clock/configuration, channel map | BCLK/WCLK/FS/MCLK if needed, data in/out, master/follower, word width, sample rate, format, DMA | D · [Evidence](05-evidence.md#v1) |
| **H14 · Audio ADC / line-in / mic analog source** | timestamped capture blocks, overrun/level | input endpoint, gain, source select, mic bias if available, sample rate, channel map, mute | P/D · [Evidence](05-evidence.md#audio) |
| **H15 · Audio DAC / line-out / headphone** | submit PCM output blocks, mute/underrun | channel map, format/rate, gain, output path, ramp/mute, clock; amplifier if fitted | P/D · [Evidence](05-evidence.md#audio) |
| **H16 · Codec control (TLV320AIC3101 and other profiles)** | configure muted, register reads/writes, arm ADC, unmute, reset | codec model, I²C bus/path/address, clock/PLL, serial mode, ADC mux/gain, DAC routing/gain, reset/arm GPIO | D · [Evidence](05-evidence.md#codec) |
| **H17 · Multi-codec stack audio** | per-codec mono channels, readiness, slot mapping | instances, jack/source-to-converter routing, BCLK/FS domain, time slots, ADC arm and writer plan | D · [Evidence](05-evidence.md#codec) |
| **H18 · USB audio host input/output (UAC)** | audio endpoint enumeration, isochronous capture/playback, mute/gain if supported | interface/altsetting, rates/formats/channels, packet/feedback type, buffer lead, device role | P/B · [Evidence](05-evidence.md#usbhost) |
| **H19 · USB audio device (computer-facing)** | advertise capture/playback, PCM + feedback stream, USB timing | UAC version, channel count, rates/width, endpoint/FIFO sizes, sync, clock, device profile | P · [Evidence](05-evidence.md#usbdev) |
| **H20 · Bench speaker and microphone paths** | PCM sink/source, mute, capture selection, peak/level, acoustic fixture | transducer/amp, channel, gain, attenuation, rate, output limit, permission | P · [Evidence](05-evidence.md#acoustic) |
| **H21 · TDM physical bus and lane drivers** | clock sync, timed RX/TX words, block completion, owned writer windows | BCLK/FS, data lanes, direction, words/bits/slots, clock master, frame epoch, lead, PIO/DMA, enable/hi-Z | P/F · [Evidence](05-evidence.md#tdm) |
| **H22 · TDM packet/channel adapter** | frame-tagged typed records, block transfer, transport RX/TX, counters | channel ID, payload format/length, lane/slot, effective frame, lead, sequence/epoch, queues | P/F/D · [Evidence](05-evidence.md#tdm) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H13 | virtual PCM endpoints | USB bridge or model | ALSA I²S driver if wired | PIO I²S | PIO I²S | codec link and local audio adapter | OS / ESP I²S |
| H14 | getUserMedia / synthetic | OS capture / WAV | ALSA capture / WAV | external ADC/codec | external ADC/codec | Audio codec input routing | Android AudioRecord / ESP ADC/codec |
| H15 | Web Audio / digital sink | OS audio / file | ALSA output / file | external DAC/codec or qualified PWM | external DAC/codec | Audio line outputs; not assume speaker amp | Android output / ESP DAC path if fitted |
| H16 | register + PCM model | bridge or model | I²C + ALSA if fitted | wired codec I²C | wired codec I²C | one config per selected Audio branch; CODEC_TX/RX slot map | mock / ESP codec |
| H17 | multi-codec simulation | virtual rack | virtual / bridge | qualified external TDM codec topology | qualified external TDM codec topology | Base + repeated Audio boards; shared clock and isolated discovery | simulation / ESP qualification |
| H18 | OS audio via media APIs | OS class driver | ALSA USB | native/PIO host only if qualified | native/PIO host only if qualified | Base/Processing host profiles; not every USB controller combination | Android OS / ESP qualified host |
| H19 | simulated UAC / external OS endpoint | OS virtual driver optional | OS virtual/gadget only if supported | native USB device | native USB / qualified PIO device | Base/Processing/TRS/CV if selected descriptor/profile | mock / ESP USB if qualified |
| H20 | Web Audio and mic / model | OS devices / digital fixture | ALSA devices / digital fixture | external analog/USB fixture | external analog/USB fixture | external speaker/amp/mic as fitted, not implicit on Audio board | OS / optional external |
| H21 | WASM timed virtual wire | socket/memory virtual wire | model / external bridge | PIO/DMA TDM | PIO/DMA TDM | shared lanes, codec lanes, one slot map across bays; compute peers | model / ESP port pending |
| H22 | virtual packets | in-memory/socket | virtual/bridge | native packet adapter | native packet adapter | local copies; audio/MIDI/mod/control, no remote pointers | virtual / ESP pending |

### USB and device discovery

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H23 · USB host controller, hubs, attach/detach** | discover interface/class/cables, send/receive, mount/retire generation | native or PIO root, pins, USB speed, VBUS, hub depth/ports, endpoint count, class enable, budgets | P/B · [Evidence](05-evidence.md#usbhost) |
| **H24 · USB MIDI host** | ordered short MIDI and supported SysEx, cable endpoints, send feedback | VID/PID/serial/path, port/cable, direction, channel scope, delivery window, protocol/queue | P/F · [Evidence](05-evidence.md#usbhost) |
| **H25 · USB MIDI device** | host-facing named bidirectional MIDI endpoints | profile/cable count, labels, endpoint sizes, direction, SysEx support | P · [Evidence](05-evidence.md#usbdev) |
| **H26 · USB composite descriptors and role switching** | configure selected composite profile, enumeration/reset/suspend/resume | class combinations MIDI/audio/CDC/MSC/HID if selected, VID/PID, descriptors, endpoint budget, power, speed/role | P/B · [Evidence](05-evidence.md#usbdev) |
| **H27 · USB CDC device and host serial adapters** | byte stream, DTR/open/close, line coding, command transport | endpoint/port, baud where relevant, buffer, DTR, framing, timeouts, roles | P · [Evidence](05-evidence.md#probe) |
| **H28 · USB MSC host and USB stick** | block device read/write, geometry, mount/eject, media change | device/LUN, sector size/count, filesystem, write policy, read-ahead, flush | P · [Evidence](05-evidence.md#storage) |
| **H29 · USB MSC device, virtual disk, multiple LUNs** | export immutable or explicit writable block snapshot; SCSI lifecycle | LUN map, backing range, read-only policy, geometry, snapshot generation | P/F · [Evidence](05-evidence.md#usbdev) |
| **H30 · USB HID host generic report transport** | descriptor/usage parser, device report in/out, hotplug, timestamp | VID/PID/path/interface/report ID, usage page/usage, size, axis range, poll interval, report protocol, queue | N · [Evidence](05-evidence.md#hid) |
| **H31 · Mouse (relative HID)** | dx/dy/wheel/buttons, press/release, optional absolute pointer | axis resolution/sign, scale, rate, sensitivity, device identity, acceleration policy (raw vs OS) | N · [Evidence](05-evidence.md#hid) |
| **H32 · Computer keyboard / keypad (HID)** | key down/up, modifiers, repeat, rollover information if available | physical usage/key map, layout, capture scope, repeat policy, selected device | N · [Evidence](05-evidence.md#hid) |
| **H33 · Touchpad / digitizer / touchscreen** | absolute or relative axes, contacts, touch down/up, gestures when available | HID report schema, range, contacts/pressure, coordinate mapping, source kind, release policy | N · [Evidence](05-evidence.md#hid) |
| **H34 · Gamepad, joystick, other USB HID and optional HID device output** | axis/buttons/hat events; optional rumble/lights or outgoing HID reports | report descriptor, logical min/max, center, deadzone, output capability, selected class/profile | N · [Evidence](05-evidence.md#hid) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H23 | OS-mediated devices or model; WebUSB only permitted | OS host | OS host / hub | native or qualified PIO host | native or qualified PIO host | Four/Two-slot/Processing host; Compact device only unless extended | Android USB / ESP supported host |
| H24 | Web MIDI / virtual ports | OS MIDI | ALSA MIDI | TinyUSB class host | TinyUSB class host | native/PIO host profile | Android USB MIDI / ESP if supported |
| H25 | virtual named ports; cannot enumerate as USB gadget | OS virtual MIDI / physical bridge | virtual ALSA or gadget if supported | TinyUSB device | TinyUSB device | Base/Processing/TRS/CV device profile | virtual / ESP USB device |
| H26 | model or serial-managed MCU | host enumerator / fixture | host enumerator / fixture | native USB; optional PIO device qualification | native USB; optional PIO device qualification | per-board connector role/profile; not simultaneous same PHY | OS / ESP descriptors |
| H27 | Web Serial / model | COM/tty | ttyACM/ttyUSB | TinyUSB CDC | TinyUSB CDC | Base/Processing standalone commissioning; probe | Android USB / ESP CDC |
| H28 | user file/dir import; not raw USB disk normally | OS file/block | OS file/block | host MSC if qualified | host MSC if qualified | Base/Processing host, shared hub budget | Android document provider / ESP candidate |
| H29 | virtual exported image download | OS mount / test model | OS mount / test model | TinyUSB MSC | TinyUSB MSC | bootstrap link drive / exported content if selected | model / ESP supported device |
| H30 | WebHID only permitted collections; ordinary events fallback | OS HID/raw input | evdev/hidraw where allowed | TinyUSB HID host | TinyUSB HID host | host-enabled Base/Processing only | Android USB/input / ESP host candidate |
| H31 | PointerEvent / pointer lock if permitted | OS raw or pointer events | evdev / hidraw | H30 HID parser | H30 HID parser | H30 host profiles | Android pointer / E H30 |
| H32 | KeyboardEvent; focused page | OS key/raw input | evdev | H30 keyboard | H30 keyboard | H30 host profiles | Android key / E H30 |
| H33 | Pointer/TouchEvent XY area; raw touchpad not guaranteed | OS touch/raw HID when exposed | evdev/libinput/hidraw where allowed | H30; digitizer descriptor qualification | H30; digitizer descriptor qualification | H30 host profiles | Android touch / E H30 |
| H34 | Gamepad API / WebHID / virtual | OS input/gamepad | evdev/joystick | H30 or HID device if selected | H30 or HID device if selected | optional host/device profile | Android gamepad / ESP candidate |

### Storage and media

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H35 · SD / microSD block media** | read/write blocks, geometry, media lifecycle, async completion | SPI/SDIO if supported, pins, CS, clock, card detect/WP if fitted, sector count, timeouts | P · [Evidence](05-evidence.md#storage) |
| **H36 · Native flash storage and installed XIP catalog** | mapped read, explicit erase/program, catalog location | part/size, erase/page geometry, protected bootstrap reservation, catalog generation, XIP policy | D/P · [Evidence](05-evidence.md#storage) |
| **H37 · OS filesystem / disk / RAM disk** | enumerate volumes, open/read/write/range, rename/flush/close, error status | path/root, access mode, capacity, filesystem, permissions, cache/write policy | P/F · [Evidence](05-evidence.md#storage) |
| **H38 · IndexedDB / browser file import-export / optional OPFS** | persistent objects, byte ranges, save/load, quota/error, export | origin, database/version/store, key, quota, user-selected file/dir, persistence policy | F · [Evidence](05-evidence.md#browser) |
| **H39 · Async storage queue and stream transfer backend** | read/write/copy request completion, ready range, error, media change | source handle, destination arena, range, generation, queue depth, service budget, prefetch | F/P/D · [Evidence](05-evidence.md#storage) |
| **H40 · Arena-to-arena copy and preload (including native image)** | copy/fill/zero range, completion; flush/invalidate where required | source/destination, size, stride, alignment, DMA choice, direction, permissions, cache ownership | D/P · [Evidence](05-evidence.md#native) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H35 | virtual volume / files | OS reader | OS filesystem/block | SPI SD | SPI SD | Base/Processing, ESP optional; not compute default | Android provider / ESP SPI |
| H36 | persistent file model | image/file model | image/file model | QSPI NOR | QSPI NOR if fitted | per-board flash; N0 default, workers optional | file model / ESP flash |
| H37 | file picker or virtual FS | native files | native files incl SD/USB | FAT or configured object store over block media | FAT or object store | local SD/USB/flash stores as fitted | Android app files / ESP FS |
| H38 | IndexedDB; File API; optional OPFS | file adapter / virtual IndexedDB fixture | file adapter / fixture | not browser API; logical store adapter | not browser API; logical store adapter | same logical object service | Android file / ESP store |
| H39 | worker/file backend, synthetic stalls | threaded/simulated file | file worker | SD/MSC/flash worker | SD/MSC/flash/PSRAM worker | owner node service; explicit TDM staging | OS async / ESP worker |
| H40 | WASM copy / timed model | memcpy / model | copy / OS or device DMA | SRAM/flash reads, explicit flash install | SRAM/PSRAM/flash reads, explicit flash install | all nodes local; SWD deploy distinct | native copy / ESP DMA |

### Local controls, surfaces and display sinks

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H41 · Buttons / switch banks** | timestamped raw levels or debounced edges per instance | GPIO/expander path, map, active level, debounce interval, scan/poll/IRQ, held-at-start policy | D/F · [Evidence](05-evidence.md#surface) |
| **H42 · Rotary encoders and push buttons** | quadrature count/delta and button edges | A/B pins, direction, detents, debounce, count mode, polling/PIO, acceleration handled separately | D · [Evidence](05-evidence.md#v1) |
| **H43 · Analog X/Y joystick, potentiometers and pedals** | raw axis/ADC values, button state, pedal digital/continuous | ADC pins, min/center/max, dead zone, invert, rate, calibration, pull | D · [Evidence](05-evidence.md#v1) |
| **H44 · Digital 5-way joystick/D-pad (HAT or discrete)** | independent up/down/left/right/press events | contact pins/expander, orientation, debounce, repeat, simultaneous directions | F/D · [Evidence](05-evidence.md#hat) |
| **H45 · OLED display (I²C SSD1306-class)** | consume a configured monochrome pixel surface | controller/geometry, I²C path/address, orientation, contrast, refresh, reset, DMA if supported | P/F/D · [Evidence](05-evidence.md#surface) |
| **H46 · SPI LCD TFT / ST7789 HAT** | consume a configured RGB565 pixel surface/window, backlight control | 240×240 HAT profile, SPI bus/pins, CS/DC/RST/BL, orientation/offset, refresh, framebuffer/tile budget | F/B/D · [Evidence](05-evidence.md#hat) |
| **H47 · RGB addressable strip / 8×8 matrix / key lights sink** | consume configured RGB pixel surfaces; brightness, completion, independent instances | type WS2812 family, GPIO, length, geometry, order, RGB mapping, refresh, chain, brightness/power budget | P/D · [Evidence](05-evidence.md#surface) |
| **H48 · Onboard status LED / PWM LED / onboard RGB** | set status color/pattern, on/off or brightness | pin/model, polarity, GPIO/PWM/WS2812, refresh, brightness | P/B · [Evidence](05-evidence.md#probe) |
| **H49 · APC Key 25 / mk2 physical controller transport** | separate keybed/panel MIDI endpoints; dedicated APC feedback adapter encodes MIDI output, not pixels | model, cable/interface identities, VID/PID/serial/path, RGB/palette/SysEx capabilities, controller count | P/F · [Evidence](05-evidence.md#apc) |
| **H50 · MIDI keyboard, 25–88 keys / pedals, P85 transport** | notes, velocity, sustain/other pedal CC, program/bank, feedback if available | device/port, channel, key range, pedals 0–3, MIDI capabilities, profile identity | P/F · [Evidence](05-evidence.md#p85) |
| **H51 · Browser/PC/Android graphical or touch surface** | input events and display/feedback sink, local view lifecycle | viewport/orientation, focus/capture, key/pointer/touch mapping, client ID, display refresh | F · [Evidence](05-evidence.md#browser) |
| **H52 · Video/display expansion (HDMI/DVI or other OS screen)** | optional framebuffer/display sink; no baseline dedicated video driver | actual controller, pins/mode/resolution, framebuffer budget, conflicts | D/N · [Evidence](05-evidence.md#hat) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H41 | DOM / virtual bank | UI or GPIO bridge | GPIO/expander | GPIO/I²C expander | GPIO/I²C expander | UI TCA9555 12 switches, multiple terminals | touch / ESP GPIO |
| H42 | virtual knobs | HID/GUI/bridge | GPIO/HID | PIO/poll | PIO/poll | external wired / profile, not present on all UI boards | touch / ESP GPIO |
| H43 | virtual axes/sliders | HID/ADC bridge | GPIO ADC/HID external | ADC + GPIO | ADC + GPIO | external wired only, separate from HAT 5-way | touch / ESP ADC |
| H44 | virtual D-pad | UI / GPIO bridge | GPIO; HAT profile | GPIO; isolated HAT interposer on RP-PiZero | GPIO or compatible expander | optional wired controls | touch / ESP GPIO |
| H45 | virtual OLED | window / I²C bridge | I²C OLED / virtual | I²C | I²C | UI OLED per selected branch, independent same-address instances | virtual / ESP I²C |
| H46 | LCD model / canvas | window/bridge | stock HAT SPI0 with USB audio; pin conflicts | SPI; RP-PiZero interposer SPI1 + MCP23008 | SPI with qualified pin map | external optional; not standard UI terminal | touch screen / ESP SPI |
| H47 | canvas/DOM pixels | window/USB bridge | GPIO SPI/PWM backend if qualified | PIO/DMA | PIO/DMA | LED terminal/expansion, TERM lane, external strip | screen / ESP RMT candidate |
| H48 | virtual lamp | GUI/bridge | GPIO/LED class | board pin | board pin (e.g. R184 GP16 RGB) | per board boot/diagnostics | screen / ESP LED |
| H49 | Web MIDI or independent emulator | OS MIDI / emulator | ALSA / real USB | H24 MIDI host or external bridge | H24 MIDI host | USB host profile; multiple surfaces independent | Android USB / ESP MIDI candidate |
| H50 | Web MIDI or keyboard model | OS MIDI / model | ALSA / model | USB host or serial MIDI | USB host or serial MIDI | USB or TRS MIDI, optional strip | Android MIDI / ESP MIDI |
| H51 | DOM/canvas/touch | native UI or web | optional display/web; headless default | remote host UI or simulated fixture | remote host UI or simulated fixture | local OLED/LCD or remote surface, no mandatory web server | Android touch / optional ESP web |
| H52 | canvas | OS display | OS display/HDMI if fitted | separate optional DVI profile | optional controller/bridge | not a standard miniMIDI board capability | OS / ESP optional |

### External musical protocols, networks and stack services

| ID and capability | Common function / interface | Configuration fields | Previous evidence |
| --- | --- | --- | --- |
| **H53 · DIN/TRS serial MIDI** | ordered MIDI byte streams, independent ports, TX/RX | 31,250 baud MIDI, physical UART/PIO, Type A TRS electrical profile, RX/TX port IDs, running status/SysEx | D/P · [Evidence](05-evidence.md#boards) |
| **H54 · CV input and calibrated CV output** | DC scalar read/write, timestamped samples, conversion units | ADC/DAC model and SPI, gain/offset, range, sample/update rate, channel, calibration, voltage mode | D · [Evidence](05-evidence.md#cv) |
| **H55 · Gate, trigger, clock input/output** | timestamped edges, scheduled gate/pulse output, external clock capture | pin, threshold/hysteresis, polarity, pulse width, role gate/clock, level/idle state | D · [Evidence](05-evidence.md#cv) |
| **H56 · BLE MIDI / wireless controller (WARBL2)** | advertise/discover/connect, MIDI packets and lifecycle, delivery-window adaptation | BLE central/peripheral role, service UUID, device binding, connection params, pairing, queues | D/N · [Evidence](05-evidence.md#wireless) |
| **H57 · Wi-Fi / Ethernet / network interface** | link state, address and connection lifecycle; byte/datagram transport | enabled, interface, SSID/security via platform, address/DHCP, route, ports, network profile | D/P · [Evidence](05-evidence.md#network) |
| **H58 · WebSocket / local IPC / virtual MIDI Room transport** | send/receive timestamped records, connection generation, reconnect | URL/origin/session, link identity, framing, TLS when applicable, queue/rate, local-only vs network | F/P · [Evidence](05-evidence.md#network) |
| **H59 · RTP-MIDI / OS-presented network MIDI** | ordered MIDI endpoints + lifecycle; OS session transport | peer/session, local interface, route, delivery-window adaptation, reconnect, explicit scope | P/F · [Evidence](05-evidence.md#network) |
| **H60 · Stack I²C mux / descriptor EEPROM / discovery** | scan selected path, read identity, presence and module IRQ hints | root bus/address/channel, height addresses, EEPROM format/version/WP, slot IDs, orientation, reset | D/F · [Evidence](05-evidence.md#stack) |
| **H61 · Stack reset, ADC bus arm, output enable and module IRQ** | set/reset/arm selected lines, readiness, IRQ events | pin, active level, shared vs per-node, writer gate, safe startup state, reset delay, slot path | D/P · [Evidence](05-evidence.md#stack) |
| **H62 · Board/node provisioning and firmware transport** | stage image range, install/start result, recovery service | target ID, image/profile, ranges, transport USB/UART/I²C/TDM, boot mode, checksum | P/F/D · [Evidence](05-evidence.md#stack) |
| **H63 · SWD debug/programming and flashless deployment** | select target, halt/reset/load RAM/registers/start, status | SWCLK/SWDIO, target selection, debug clock, reset policy, RAM range, entry, core target | P/D · [Evidence](05-evidence.md#probe) |
| **H64 · Diagnostics sinks and console transport** | log/event counters, serial output, trace capture, diagnostic command transport | sink(s), level/channel, baud/CDC, timestamps, bounded queues, dropped count, filter | P/D · [Evidence](05-evidence.md#probe) |
| **H65 · Bench measurement: logic analyzer, acoustic capture, webcam** | timestamped pin/audio/camera observations and test results; not a normal musical endpoint | probe channels, trigger, sample rate, capture window, camera path, authorized bench profile | P/F · [Evidence](05-evidence.md#acoustic) |

#### Platform implementation

| ID | W | P | L | M0 | M33 | S | A / E |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H53 | virtual port or external Web MIDI adapter | OS MIDI/serial adapter | ALSA/serial adapter | UART/PIO + electrical circuit | UART/PIO + electrical circuit | TRS MIDI board four in/out, stack/standalone | OS MIDI / ESP UART |
| H54 | virtual voltage traces | bridge/mock | external ADC/DAC/bridge | external DC hardware | external DC hardware | Eurorack 2 in/2 out, ±10 V input target/±5 V output target; 1 V/oct mode | model / ESP external |
| H55 | virtual edges | bridge / model | GPIO with circuit | GPIO with circuit | GPIO with circuit | Eurorack 2 input/2 output, 0/+5 V output target | model / ESP GPIO |
| H56 | OS MIDI bridge or supported Web Bluetooth GATT (not general BLE host guarantee) | OS BLE/MIDI bridge | BlueZ/OS peer candidate | external radio only | external radio only | Wireless ESP32-S3 BLE central design | Android BLE / ESP native BLE |
| H57 | OS network via browser APIs | OS network optional | OS Wi-Fi/Ethernet optional | external network adapter / W variant only | external network adapter / W variant only | ESP32-S3 Wi-Fi or external peer; no wireless required | Android network / ESP Wi-Fi |
| H58 | SharedWorker / WebSocket | local socket/WS | local socket/WS | via network adapter/bridge | via network adapter/bridge | remote control bridge optional; TDM separate | Android / ESP network |
| H59 | Web MIDI when OS exposes port or bridge | OS MIDI / RTP peer | ALSA + rtpmidid candidate verified precedent | external bridge only initially | external bridge only initially | wireless/host gateway optional | OS adapter / ESP later candidate |
| H60 | virtual tree | model/bridge | I²C/bridge | wired stack test | wired stack test | 0x72 root or dual buses, height mux and 0x50 descriptors; spacer consumes height | virtual / ESP target |
| H61 | virtual register/line | model/bridge | GPIO/bridge | GPIO | GPIO | Base/Audio/Processing/Compute controls; physical contention is not software policy | model / ESP GPIO |
| H62 | Web Serial / model | CLI/USB/SWD tools | CLI/serial/SWD | UF2/UART etc by profile | UF2/UART etc by profile | Base commissioning; N0 SWD workers separate | app/ESP updater |
| H63 | simulated probe / serial bridge | external debug probe | external debug probe | probe controller / target | probe controller / target | Compute N0 to N1–N3; hardware design draft | bridge / optional ESP probe |
| H64 | console / trace view | stdout/log/serial | journal/serial | UART/CDC | UART/CDC | per-node IDs, optional remote report; no hot-loop blocking | Android logs / ESP UART |
| H65 | trace replay/visualizer | test tools | test tools | PIO analyzer / probe as assigned | PIO analyzer / probe as assigned | external bench instrumentation only | host only normally |

## HID as a first-class musical source

The new requirement is deliberately general. A physical mouse, ordinary computer keyboard, relative touchpad, absolute digitizer, gamepad or other HID can expose normalized input, not just emulate a conventional keyboard. The portable **HID-to-modulation** module ([M43](03-module-catalogue.md)) converts the report stream into MIDI CC, 14-bit pitch bend, note/gate, transport actions, shared values or interpolated audio-rate modulation. The HAL does not know which axis means pitch bend. It normalizes raw capabilities, units and timestamps while preserving enough information to distinguish absolute position from relative delta.

```mermaid
flowchart LR
  H[USB HID or OS input events] --> N[HAL: normalized axes, buttons, contacts, time]
  V[Browser XY pad / simulated mouse] --> N
  N --> M[Portable HID mapping: integrate, scale, curve, smooth]
  M --> P[Pitch bend / CC / note events]
  M --> A[Shared control or audio-rate modulation block]
  P --> R[Patchbay and sequencer]
  A --> D[Synth / effect]
```

Example mapping (illustrative, not wire schema): X is bipolar pitch bend around the contact origin, Y maps to CC1; contact release returns bend to centre while Y may hold or reset as configured. Relative mouse delta needs accumulation and clamping; a touchpad that reports only relative motion cannot be treated as an absolute two-axis surface without integration. Wheel can drive CC74; keys can select modes or emit notes; a gamepad axis can control pan or expression. Smoothing and interpolation are portable processing, not a USB polling feature. Expose range, curve, dead zone, invert, scaling, target channel/CC, output type, mode (absolute/integrated/relative), per-axis smoothing, rate and contact/press/release behavior. A detached device releases the input state it owns.

Browser ordinary mice/keyboards use PointerEvent/KeyboardEvent, and touchpads commonly appear as pointer motion, wheel events or OS gestures. Raw HID keyboard and mouse collections may be protected; WebHID is not a general way to capture arbitrary keyboards/touchpads. Provide a visual XY pad and explicit supported-device path, not a promise of raw multi-touch access on all browsers. The [WebHID specification](https://wicg.github.io/webhid/), [Pointer Events](https://developer.mozilla.org/en-US/docs/Web/API/Pointer_events) and [Gamepad API](https://developer.mozilla.org/en-US/docs/Web/API/Gamepad_API) establish the host API distinctions. The [TinyUSB host class documentation](https://docs.tinyusb.org/en/latest/reference/class/host.html) and [HID/MSC/CDC example](https://docs.tinyusb.org/en/latest/examples/host/cdc_msc_hid.html) are reuse references, not proof of HID operation in the current miniMIDI USB build.

## Audio and USB constraints that affect the whole matrix

A browser normally accesses USB MIDI through Web MIDI, audio through operating-system media devices and storage through selected files or origin storage, rather than claiming arbitrary USB class interfaces. WebUSB/WebHID/Web Serial availability, permissions and secure contexts differ by browser. AudioWorklet scheduling and browser/OS resampling need an adapter to the internal 32-frame/48 kHz baseline; a hardware stream's packet size or OS period does not define the engine block. [Web Audio](https://developer.mozilla.org/en-US/docs/Web/API/AudioWorklet), [media capture](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getUserMedia), [audio sink selection](https://developer.mozilla.org/en-US/docs/Web/API/AudioContext/setSinkId), [Web MIDI](https://developer.mozilla.org/en-US/docs/Web/API/Web_MIDI_API), [Web Serial](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API), [WebUSB](https://developer.mozilla.org/en-US/docs/Web/API/WebUSB_API), [IndexedDB](https://developer.mozilla.org/en-US/docs/Web/API/IndexedDB_API), [File System API](https://developer.mozilla.org/en-US/docs/Web/API/File_System_API).

TinyUSB's upstream class catalogue covers several requested host/device classes, but the SDK-pinned version, host controller (native or PIO), board VBUS/CC wiring, endpoints and isochronous/hub traffic must be qualified together. Do not infer simultaneous UAC + MIDI + MSC + HID capacity from separate enumeration successes. [R112](../../labs/usb-descriptors/r112/README.md) measured why bulk storage and feedback traffic matter. [R184](../../labs/stack-boot/r184/README.md) is a particular offline board candidate, not an instruction to reconfigure its electrical role in all profiles. The user’s historical four bidirectional MIDI cables + CDC + MSC is a desired composite profile, not a global maximum; the six-port/4×4 audio experiments and later two-cable standalone profiles establish alternate descriptor configurations.

### What must never be embedded in the portable DSP hot path

GPIO numbers, USB packet encoding, file path syscalls, I²C mux addresses, display bus transactions, network sockets, SWD commands and physical cache operations belong in HAL/deployment services. Portable modules use prepared buffer addresses and typed control/events, not direct peripheral-register access. Low-level transport parsing may live in a common adapter library compiled with each HAL; musical routing, mapping, voice allocation, smoothing and display composition remain portable engine code. The optional helper/service mechanisms support both binding models, but the baseline MCU Per Block call closure and all accessed data must reside in SRAM. Do not call XIP helpers or wait on hardware from that path. [Timing contracts](../architecture/08-module-execution-and-timing.md).
