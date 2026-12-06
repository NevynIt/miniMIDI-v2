# Eurorack CV and gate module A0

The A0 project contains the schematic and PCB layout. The saved PCB passes KiCad connectivity, design rule and schematic parity checks. [KiCad project](miniMIDI_Eurorack_CV_A0.kicad_pro) · [Verification reports](verification/)

![Top-down Eurorack CV and gate placement and signal paths](concept.svg)

This module connects miniMIDI to **Eurorack patch signals** through 3.5 mm mono jacks. It lets a MIDI note drive pitch and gate on a rack oscillator and envelope, with a second CV for modulation. In the other direction, the Base can read a rack sequencer's CV and gate or follow its clock. A patch can also route input CV or gate back to an output through the module at control rates. These are stack-mounted patch jacks for a nearby rack. A rack-mounted version would need a separate panel and mounting arrangement. [Doepfer A-100 technical details](https://doepfer.de/a100_man/a100t_e.htm)

## Placement and channels

Use the common 69.8 × 50 mm outline, four M2 holes and stack header pattern. Each long edge has one CV input, one gate/clock input, one CV output and one gate/clock output. The jack opening centers are at **15.4, 28.4, 41.4 and 54.4 mm** from the left board edge on both sides, at 13 mm pitch. The half-turn swaps the edges and reverses the order on each edge. Every position keeps its signal type and direction.

| Top view, left to right | 15.4 mm | 28.4 mm | 41.4 mm | 54.4 mm |
| --- | --- | --- | --- | --- |
| Upper edge at 0° | CV IN 1 | Gate/Clock IN 1 | CV OUT 1 | Gate/Clock OUT 1 |
| Upper edge at 180° | CV IN 2 | Gate/Clock IN 2 | CV OUT 2 | Gate/Clock OUT 2 |
| Lower edge at 0° | Gate/Clock OUT 2 | CV OUT 2 | Gate/Clock IN 2 | CV IN 2 |
| Lower edge at 180° | Gate/Clock OUT 1 | CV OUT 1 | Gate/Clock IN 1 | CV IN 1 |

Socket numbers follow the PCB. Both gate/clock inputs use the same circuit, and both gate/clock outputs use the same circuit. By default channel 1 is gate and channel 2 is clock in each direction. The proposed 180° mounting profile swaps those assignments so gate and clock stay at the same physical patch positions. Either gate/clock output can generate a trigger when assigned that role.

The board uses the Audio board’s PJ-3200 footprint, with Eurorack patch signals on tip and sleeve. The assembled fit check covers TS plug contact behavior, the 9 × 14.5 mm jack envelopes, solder tails, and straight and right-angle plug clearances. [Audio jack drawing and fit notes](../audio/README.md) · [PJ-3200 footprint](../audio/Universal.pretty/XKB_PJ-3200_TRS_THT.kicad_mod)

| Jacks | Proposed range and behavior | Main circuit blocks |
| --- | --- | --- |
| **CV 1 and CV 2 IN** | ±10 V measurement target for pitch or modulation | High-impedance DC-coupled attenuation, filtering and protection ahead of two ADS8684 ADC channels |
| **Gate/Clock IN 1 and 2** | Two inputs independently assignable to gate or clock, with detection from common positive Eurorack levels, including +5 V and +12 V sources | Input current limiting, overvoltage clamps and hysteretic comparator or Schmitt stage to 3.3 V logic |
| **CV 1 and CV 2 OUT** | ±5 V for bipolar modulation, with a calibrated 1 V/octave pitch mode over 0 to +5 V | DAC8552 dual 16-bit DAC, REF5025 reference, DC-coupled gain and offset, output buffering and series protection |
| **Gate/Clock OUT 1 and 2** | Two 0/+5 V outputs independently assignable to gate, clock or trigger | Buffered level shifting, series protection and default-low outputs while starting up or after reset |

These are design targets. Set a powered and unpowered protection target for patching a sustained ±12 V signal into an input, and verify gate thresholds, DAC linearity, warm-up drift and pitch calibration across the selected range. Eurorack modules vary in their voltage ranges and trigger behavior. [Doepfer A-100 levels and patch leads](https://doepfer.de/a100_man/a100t_e.htm) · [Doepfer A-190-4 example](https://www.doepfer.de/a1904.htm)

## Standalone USB

The same six-pin short-edge header connects to an external USB-C breakout for native USB data, UF2 flashing and 5 V standalone power. Without the Base, the proposed firmware can map USB MIDI notes, controls and clock to CV, gate and sync, and map incoming patch signals to USB MIDI. A stored local mapping can also run from a USB power supply without a computer. Keep the bipolar converter and output drivers inactive during recovery. Enable them only after checking the available power, and verify pitch stability and startup behavior on USB power. [Shared header pinout, power and recovery design](../standalone-usb.md)

## Stack and power

- Share the TRS MIDI concept's **RP2350A, 2 MiB QSPI flash and stack discovery block**. Add the usual local 3.3 V supply, oscillator and service pads. The Base sees CV values and timestamped gate or clock events over the selected module link. Capture edges and schedule output pulses locally. Characterize jitter and bound the CV reporting rate for the shared bus. [TRS MIDI concept](../trs-midi/README.md) · [Existing Processing node link](../../docs/firmware-research/05-hardware-and-processing-nodes.md)
- Select stack 5 V or USB VBUS through the shared reverse-current-blocking power input. Use a filtered local bipolar analog supply with enough headroom for the CV output buffers, plus a quiet reference. The patch sleeves share signal ground with the analog section. Plan their return paths away from converter switching current. Rack ±12 V is a separate power option for a future rack-mounted version. [Doepfer rack power and signal levels](https://doepfer.de/a100_man/a100t_e.htm)
- Carry the stack signals through with the existing height shift and leave the shared audio lanes undriven by this module. The first design targets pitch, modulation, gate and sync. The Audio board provides the platform's separate audio interface. [Stack interface](../base-two-slot/interface/connector_pinout.csv) · [Audio board](../audio/README.md)

The prototype checks cover input protection, gate thresholds, drift and pitch calibration with the selected converter and reference circuits.
