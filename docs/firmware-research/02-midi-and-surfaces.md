# MIDI transports and control surfaces

[Firmware recommendation](README.md)

**Recommendation.** Ship USB MIDI 1.0 device first, then qualify USB host on the flat bases. Give each direction an explicit role, and keep the adapters small. Physical controls, APC, a browser and a piano can share the same instrument while the onboard core owns the patch, routes, transport and parameter values.

```mermaid
flowchart LR
    Browser["Browser on computer"] <-->|"USB device / surface pair"| Web["Web MIDI surface adapter"]
    APC["APC Key 25 mk2"] <-->|"USB host / panel pair"| Panel["APC panel adapter"]
    APC -->|"USB host / keybed pair"| Music["MIDI ingress"]
    Piano["Digital piano + pedals"] -->|"USB or DIN MIDI"| Music
    Buttons["Button bank × N"] -->|"Control gestures"| Bind["Surface bindings"]
    Web -->|"Control gestures"| Bind
    Panel -->|"Control gestures"| Bind
    Bind -->|"Typed actions"| Core["Core state and routing"]
    Music -->|"Timestamped MIDI events"| Core
    Core -->|"Committed surface view"| Panel
    Core -->|"Committed surface view"| Web
    Core -->|"Key view / pad view"| LEDs["Pixel strips / matrices × N"]
    Core -->|"Scheduled note and control events"| Synth["Synth and effects"]
    Synth -->|"Audio blocks"| Audio["Codec / audio out"]
```

## What the earlier projects prove

| Evidence | Implication |
| --- | --- |
| GridPico ran a physical APC Key 25 mk2 keybed → MicroFreak route on an RP2040-Zero via PIO USB. Its audited configuration saw two APC virtual cable pairs sharing one MIDIStreaming interface and its data endpoints. On the separate native USB connection, GridPico exposed CDC plus two MIDI cable pairs for web keybed traffic and panel/LED feedback. [Pico target and bench evidence](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md#standalone-firmware-route) | Reuse the topology, protocol fixtures and link-scoped identities. Test the actual v2 target, including whether the host OS presents two independently selectable browser endpoints. |
| GridPico uses typed Graph operations, Session callbacks and committed readback. Its managed note path is deliberately scoped to Note On/Off and current-route transforms. Its browser tooling also has loopback and bridging paths. [Local router](https://github.com/NevynIt/gridpico/blob/main/api/local-router.md#production-graph) · [Browser integration](https://github.com/NevynIt/gridpico/blob/main/api/browser-midi.md) | Reuse typed composition and the separate panel and keybed paths. Define v2 sustain, held-note behavior and logical ports explicitly. |
| The original Mini MIDI declares separate USB class source files. The main-branch USB MIDI `Init` and `Tick` and MIDI-message `Process` are placeholders. [Original target sources](https://github.com/NevynIt/miniMIDI/blob/main/src/CMakeLists.txt) · [USB MIDI module](https://github.com/NevynIt/miniMIDI/blob/main/src/mod_USB_MIDI.cpp) · [MIDI message module](https://github.com/NevynIt/miniMIDI/blob/main/src/msg_MIDI.cpp) | Keep USB class ownership explicit and use the newer GridPico routing and test evidence for the implementation spike. |

## Transport choices

| Path | Proposed use | Cost or proof needed |
| --- | --- | --- |
| **Native USB MIDI 1.0 device** | Use Pico SDK and TinyUSB's device class. Start with a music pair and exercise a separately identified panel/feedback pair for the browser. Pin descriptors and dependency revisions after enumeration tests. [TinyUSB device example](https://github.com/hathach/tinyusb/blob/master/examples/device/midi_test/src/main.c) | USB-only is the project's minimum configuration. Check cable names and separation through the OS/browser stack. If the OS merges or ambiguously presents the pairs, qualify separate MIDI interfaces or keep a verified single-pair profile with explicit, opt-in surface binding. [Breadboard profiles](../../firmware/breadboard-builds.md#build-variants) |
| **USB MIDI 1.0 host** | On the Two-slot Base and Four-slot Base, keep native USB for the computer and use TinyUSB host over Pico-PIO-USB for peripherals. TinyUSB exposes class mount, receive and unmount. The Compact Base ships a device connector and can use a computer bridge during development. [Host API](https://github.com/hathach/tinyusb/blob/master/src/class/midi/midi_host.h) · [Pico-PIO-USB](https://github.com/sekigon-gonnoc/Pico-PIO-USB#resource-usage) · [Board capabilities](../product-guide/miniMIDI-v2.md#choose-a-base) | Upstream lists one PIO block, three state machines, all 32 instruction slots, two GPIOs and a 1 ms host timer. Admission counts actual hubs, endpoints, MIDIStreaming interfaces, cables and queue memory. Co-test host VBUS, enumeration and CPU/DMA/PIO headroom with audio and LEDs. [Flat-base verification](../../hardware/base/README.md) |
| **Serial MIDI 1.0 (DIN or TRS)** | The TRS MIDI board owns the UART/PIO ports. For DIN gear, use the board's Type A TRS design with the correct passive adapter. Normalized events travel over TDM to the Base Patchbay. The 31.25 kbit/s link with ten wire bits per byte takes 0.96 ms to serialize a three-byte message. [TRS MIDI board](../../hardware/trs-midi/README.md) · [MIDI electrical update](https://midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf#page=2) | Parse running status and interleaved realtime bytes per input. Verify sustain and overflow behavior under concurrent port traffic. FortySevenEffects is an MIT-licensed parser candidate for a UART spike. Disable its default serial software Thru when the Patchbay owns forwarding. [FortySevenEffects MIDI library](https://github.com/fortyseveneffects/arduino_midi_library) |
| **USB MIDI 2.0 / UMP** | Revisit once a concrete device requires UMP, higher-resolution controls or other MIDI 2.0 capabilities. Use that device as the acceptance witness. [USB MIDI class 2.0](https://www.usb.org/sites/default/files/USB%20MIDI%20v2_0.pdf) · [TinyUSB release history](https://github.com/hathach/tinyusb/releases) | Verify the shipped SDK's TinyUSB checkout and the complete host/device/OS path. Keep transport packet formats at the adapters so MIDI 2.0 can add distinct capabilities later. |

Use the [rppicomidi processor](https://github.com/rppicomidi/pico-usb-midi-processor) as a second reference for dual-role RP2040 middleware. Its separate [host driver](https://github.com/rppicomidi/usb_midi_host) is a reference for older TinyUSB integrations and for inspecting descriptors. Prefer one pinned TinyUSB host class in the firmware build to avoid competing ownership of an interface.

Include the system clock and silicon revision in the host qualification. 120 MHz is the clock to try first for the combined profile. The upstream Arduino host example explicitly checks for 120 or 240 MHz, and the low-level library contains a GPIO-input workaround for early RP2350 silicon. Confirm the selected Pico SDK build, USB signaling, and actual audio clocks at the chosen frequency before assigning the DSP budget. [PIO USB host example](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/main/examples/arduino/device_info/device_info.ino) · [RP2350 workaround](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/main/src/pio_usb_ll.h)

## Browser and APC

The browser is an optional surface on a computer that hosts miniMIDI's USB device connection. A top-level secure origin requests access via `navigator.requestMIDIAccess()`, asks the user to select the correct input and output, and handles permission denial and port state changes. Start with a published Note/CC surface map on the panel endpoint so the normal workflow needs no SysEx. The board may publish the projection through the same declared endpoint. Rebind and request a full refresh on reconnect. Keep page focus and display preferences local. Request SysEx separately if a later workflow needs it, and qualify supported browser/OS pairs on the bench. [W3C Web MIDI API](https://www.w3.org/TR/webmidi/) · [Chrome permissions](https://developer.chrome.com/blog/web-midi-permission-prompt)

For **APC Key 25 mk2**, use USB device observations and the hardware fixture to bind the panel and keybed directions. GridPico observed VID/PID `09e8:004e`, one interface with two cable pairs, and used logical panel and keybed roles. Treat model-specific Note and CC mappings as part of the APC adapter. Akai's pad feedback uses the note number for pad location, the channel for LED behavior, and velocity as its color index. The prose and tables in v1.1 use differing port numbering. Confirm the panel input and feedback output by observing controls and lighting a test pad before freezing the mapping. The protocol also defines inquiry and introduction SysEx for the device-specific path. Capture the initialization and selected modes when testing that path. [Akai MK2 protocol, pp. 1–3, 8–9 and 11–12](https://cdn.inmusicbrands.com/akai/attachments/APC%20Key%2025%20mk2%20-%20Communication%20Protocol%20-%20v1.1.pdf) · [GridPico host observation](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md#observed-usb-topology-and-configured-capacity)

The **original APC Key 25** also has a 5 × 8 grid. Treat it as its own profile with a captured USB identity, panel and keyboard mapping, supported LED colors and initialization sequence. Qualify input and visible feedback on that unit before claiming support. The same typed surface bindings can drive both profiles once each passes the fixture. [Akai legacy APC Key 25 downloads](https://www.akaipro.com/downloads-and-support/downloads/?legacy=true)

## Piano, pedals and per-key light

The Yamaha P-95 is a concrete DIN example. Its manual covers MIDI connectors and an optional half-pedal setup. Its GridPico DIN path is still an open bench check. For USB pianos, qualify a class-compliant host connection with the actual piano. On either transport preserve velocity and the full `CC64` value. The standard switch interpretation is values below 64 off and values 64 or above on. A mapped synth can use intermediate values when the piano and pedal emit them. Test the pedal and keyboard together, including whether half-pedal position is transmitted as distinct values. [Yamaha P-95 manual](https://data.yamaha.com/files/download/other_assets/5/314475/p95_en_om_b0.pdf) · [MIDI Association control changes](https://midi.org/midi-1-0-control-change-messages) · [GridPico physical census](https://github.com/NevynIt/gridpico/blob/main/api/pico-target.md#observed-usb-topology-and-configured-capacity)

An RGB strip along the keys renders an explicit view of played, sustained or guided notes. Keep those classifications in the core projection and use configuration to map note numbers to pixels. A physical-key view can follow input pitch while a sounding-note view follows transformed pitch and sustain. Each LED instance owns a pin or lane, pixel count, orientation, current brightness limit and output buffer. The LED defaults to its bay's TERM0, has a documented serpentine pixel map and can use external 5 V or a cascaded data path. Reuse an asynchronous PIO/DMA backend for the matrix and key strips. Group lanes in parallel only where the actual GPIO layout and resource allocation permit it. At 800 kbit/s, 88 RGB pixels take about 2.64 ms on one wire before latch time. Allocate the refresh cadence and test simultaneous audio/host operation. [LED power and expansion](../../hardware/led/README.md) · [LED pixel map](../../hardware/led/Interface/pixel_map.csv) · [Pico SDK parallel WS2812 example](https://github.com/raspberrypi/pico-examples/blob/master/pio/ws2812/ws2812_parallel.c)

## Firmware boundary

| Contract sketch | Owner and behavior |
| --- | --- |
| `MidiEvent → MidiInput` and `MidiOutput → trySend` | Each transport owns packet framing, endpoint identity and queues. Events carry a local monotonic receive timestamp, logical endpoint, attachment generation and a typed MIDI message. The Patchbay owns delivery. Keep timestamps in one local clock until events are assigned sample offsets. |
| `SurfaceGesture → ControlBindings → CoreActions` | A button bank owns debouncing. The APC adapter owns LED encoding and panel decoding. A surface owns its pages and knob map. It can emit a configured CC or issue a typed request. [The same knob](../../labs/orchestration/PLAY.md#change-only-what-you-choose) can keep sending CC74 through a change of instrument. |
| `CoreReadback → SurfaceView → render` | Projections are immutable, revisioned and limited to the data the surface needs. Draw incremental feedback where useful and send a full current view on reconnect. Coalesce obsolete LED frames without delaying notes or pedal release. |
| `EndpointDetached` | Retire the physical attachment and reject stale traffic. An instrument can handle device-loss notifications using its own voice state. Switching off a matrix cell sends no such notification. |

Follow the [current connections](../../labs/patchbay/docs/adr/0002-separate-patching-from-processing.md) for each delivery. A matrix edit generates no MIDI. A disconnected synth can miss Note Off or pedal-up. Leave any note pairing to the program or instrument that needs it. A MIDI decoder can interpret velocity-zero Note On as a release and preserve explicit release velocity.

Give the input and egress queues explicit overflow behaviour. Measure bursts containing releases, pedal changes and clock traffic. Keep APC and browser display feedback separate from performance gestures. [MIDI 1.0 detailed specification](https://midi.org/midi-1-0-detailed-specification) · [GridPico's managed routing contract](https://github.com/NevynIt/gridpico/blob/main/api/local-router.md#current-message-managed-routing)

## Prototype witnesses

1. **USB device and typed routing.** On a Pico 2 and a supported RP2040 bench board, send Note On/Off, CC64 and Program Change from a desktop tool. Verify transformations and exact output across cable boundaries. In Chromium, test the permission flow, port selection, one user action and committed feedback after unplug/replug. Verify that a stale browser event cannot move the replacement session or start a note.
2. **Standalone APC on the flat base.** Capture descriptors and map both cable pairs. Disconnect the computer and use the physical keybed to play a patch. Use a panel pad to change a documented setting and observe the physical LED. Reconnect under USB traffic, audio and pixel DMA load, then measure ingress-to-audio latency, queue high-water marks and underruns.
3. **Piano and independently configured strips.** Capture real pedal values. Play, retrigger and hold sustain. Compare an intact route, a cable edit and physical detach. Trace what reaches each instrument and the selected light projection, including a second configured LED instance. Distinguish event admission, transport completion, recorded audio onset and visible pixels in the recorded results.
