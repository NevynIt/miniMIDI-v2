# Which APC and which messages?

The [recorded USB product string](../probe-hub/docs/results/apc.log#L24) identifies **APC Key 25 mk2**, VID/PID `09e8:004e`, device release `0522`. The [earlier host report, item 14](../probe-hub/docs/quiet-bench-results.md#usb-surfaces-and-host-drivers) records interface 1, cable 1 LED output and two green pads clearing. This is prior evidence. R09 used no USB device, bench or camera. [R20](hardware/README.md) subsequently compared the same messages with the physical mk2 through C.

Akai's [Communications Protocol v1.1, pp. 1–8 and 14–15](https://cdn.inmusicbrands.com/akai/attachments/APC%20Key%2025%20mk2%20-%20Communication%20Protocol%20-%20v1.1.pdf) defines MIDI values, palette and behavior. Its [mk2 User Guide v1.2, pp. 4–9](https://cdn.inmusicbrands.com/akai/apc-key-25-mkii/APC%20Key%2025%20mk2%20-%20User%20Guide%20-%20v1.2.pdf#page=4) provides the layout, momentary Sustain, octave reset and shifted legends. The [original APC Key 25 guide, pp. 3–6](https://cdn.inmusicbrands.com/akai/attachments/apckey25/APC_Key_25_User_Guide.pdf#page=3) also has 40 pads but describes amber/green clip states and puts Rec Arm before Mute. This implementation follows the mk2 RGB map and Mute before Rec Arm. It has no original-generation profile or APC Mini mode.

## From the controller

The first column is a zero-based cable, independent of any host port ID. Bytes in this table are hex. All control output uses MIDI channel 1 (status low nibble 0). The [portable examples](fixtures/gestures.json) use decimal arrays.

| Cable | Physical control | Press or movement | Release |
| --- | --- | --- | --- |
| 0 | 25 keys | `90 nn vv` | `80 nn 00` |
| 0 | Sustain | `B0 40 7F` | `B0 40 00` |
| 1 | Pads from bottom left, left to right then upward | `90 00–27 7F` | `80 nn 00` |
| 1 | Track 1–8, scene 1–5 from the top | `90 40–47 7F`, `90 52–56 7F` | `80 nn 00` |
| 1 | Stop All Clips, Play/Pause, Record, Shift | `90 nn 7F` with `51`, `5B`, `5D`, `62` respectively | `80 nn 00` |
| 1 | Knobs 1–8 | `B0 30–37 01` forward, `B0 30–37 7F` backward | None |

**Local octave lamps.** Jill observed the mk2’s Oct − and Oct + lamps directly. At centre both rest dark. The first step lights its side. Further changes count the new distance on that side and leave it lit, including on the way back. Returning to zero flashes both once. The simulator uses a provisional red tint and a 360 ms period with a short dark lead-in. Each new change interrupts the previous count. Reduced motion uses the steady state. No MIDI message, external clock or host LED reset controls these lamps. Run `node tests/octave.cjs` to check both directions, cancellation and isolation.

**Browser conventions.** The mk2 has velocity-sensitive keys. The slider or property chooses an attack value, without measuring strike speed. GridPico's starting range is 48–72 decimal, with Q at 60. Octave changes send no MIDI. The guide says ten octaves and protocol p. 15 specifies 0–127. To cover this range, shifts run from −4 to +5, disabling the last five keys at +5. Boundaries and behavior during held notes remain unverified. The R20 physical sample matched key release velocity zero, panel velocity 127 and Sustain 127/0. The real encoders sent 01, 02, 03, 7F, 7E and 7D. The host decodes them as +1 to +3 and −1 to −3. The simulator emits unit steps. Akai lists relative CC numbers without specifying the encoding, acceleration or direction. A drag emits one step per eight CSS pixels. As Jill observed on the physical controller, endless encoders have no position marks. APC Live can show the assigned parameter and current value separately when Show labels is on.

**Shift and transport.** The component sends ordinary button edges, including momentary Shift for mouse, touch and computer keys. Shift combinations retain their separate notes. The host can interpret navigation, track modes, knob assignment and playback. The controller performs no DAW operations. A press outline shows contact even without incoming LED data.

## To the controller

For compatibility with the physical unit, light pads with palette Note On and clear them with **zero colour** (for example `96 11 00` for pad 17).

The panel and feedback default to cable 1. Protocol p. 3 lists port 0 for RGB, while pp. 1–2 and 14–15 specify port 1. Cable 1 agrees with the recorded LED packets and the [User Guide's second port](https://cdn.inmusicbrands.com/akai/apc-key-25-mkii/APC%20Key%2025%20mk2%20-%20User%20Guide%20-%20v1.2.pdf#page=4) in one-based software. For example, the USB event packet `19 96 00 15` contains a cable/CIN header `19`. Pass just `[0x96, 0x00, 0x15]` to the feedback ID. Output on the keyboard cable carries no lighting authority.

| Input | Effect |
| --- | --- |
| `90–96 pp cc` | Solid pad `pp` with palette index `cc`, at 10, 25, 50, 65, 75, 90 or 100 percent respectively |
| `97–9A pp cc` | Pulse once per 1/16, 1/8, 1/4 or 1/2 note |
| `9B–9F pp cc` | Blink once per 1/24, 1/16, 1/8, 1/4 or 1/2 note |
| `90 nn vv` for single-color lamps | Track red, scene green, Play green, Record red. Value 02 blinks, 00 clears, other data values light steadily. |
| Note Off or zero color | Both clear the addressed light in the browser. Physical pads 17–19 stayed on after Note Off on channels 1 and 7. Zero color worked on both channels. Single-color commands require channel 1. |
| `F0 47 7F 4E 24 hi lo … F7` | Custom RGB ranges. Length counts payload bytes. Each block contains inclusive start and end pad, then high/low pairs for red, green and blue. |

All 128 RGB entries were checked against the chart on pp. 4–5. The DOM approximates LED diffusion, brightness and off-state material. Repeated commands are idempotent. Local time runs at 120 BPM. One blink cycle is half bright and half dim. A pulse falls to 18% opacity. Single-color blink uses a half note. With `externalClock = true`, `receive` accepts a single `[0xFA]` to reset phase or `[0xF8]` per tick at [24 ticks per quarter note](https://midi.org/summary-of-midi-1-0-messages). No ticks means no advance. The phase convention, waveform, duty cycle and fixed blink period are approximations. Browser paint and timer throttling can delay visible transitions.

**Conflicting tables.** The LED list on p. 2 gives Play and Record colors. Page 15 lists neither lamp, p. 6 stops at Play and the p. 7 bulk example omits Record. The emulator uses p. 2 and skips the unlit Stop All Clips slot in mixed bulk writes. Stop All Clips alone, Shift and the other unlit controls reject lamp writes. For p. 8 custom RGB, each 8-bit component is encoded as `high * 128 + low`. Only actual pads 0–39 decimal are accepted despite the table's upper bound of `3F` hex. Ranges apply in order. Black clears.

There is no running status, interleaved byte-stream parser, USB enumeration, device inquiry or introduction exchange. The p. 13 introduction response describes nine faders despite the keyboard's eight knobs and a stated length of four. The browser accepts the RGB command directly. In R20, the [custom red range](fixtures/clear.json) produced no visible change on the physical unit over cable 1, either from dark or from green. No mode exchange or alternate cable was tried. A real device's startup state, replies, mode and transport lamps remain open questions.

## Replay and provenance

[Corner replay](fixtures/corners.json) uses decimal MIDI bytes and millisecond offsets from the start. Begin with a dark surface. For each step pass every triplet, in order, to `device.receive(device.ports.feedback, bytes)`. The first step clears the four targets. Each steady state lasts two seconds. Expect green bottom left, red bottom right, blue top left, orange top right, then clear at 10 s. The example sends the same messages under **Test corners**. This sequence tests positions and clearing without relying on motion or exact color calibration.

Positions refer to a player facing the keys. Earlier camera notes put pad 0 lower right and pad 7 upper right in the image. Establish orientation from a known corner before comparing. Keep [outgoing gestures](fixtures/gestures.json) separate from feedback observations. They give expected defaults for operator actions, with no synthetic hardware timestamps. The [R20 comparison](hardware/README.md) kept the original simulator expectations separate from the observed physical results.

GridPico revision `2fa07061ca184bee3b4c56f3320a6d7efc78adb0` supplied [Web APC](https://github.com/NevynIt/gridpico/tree/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/web/apc) and its [browser role contract](https://github.com/NevynIt/gridpico/blob/2fa07061ca184bee3b4c56f3320a6d7efc78adb0/api/browser-midi.md#production-startup-and-page-roles). Reused the keyboard layout, counted input ownership, pad orientation, palette, timing divisions and relative step convention under [MIT](GRIDPICO-LICENSE). A custom element replaces the page-global listeners and routing clients so each controller owns its state. This exposes Sustain and encoder output directly and uses momentary mouse Shift in place of GridPico's mouse latch. Router starter IDs 1/2/3 are host assignments. They are separate from physical cables. The local protocol copy was checked at [miniMIDI revision 0554c95](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/ref/Keyboards/APC%20Key%2025%20mk2%20-%20Communication%20Protocol%20-%20v1.1%20%281%29.pdf).
