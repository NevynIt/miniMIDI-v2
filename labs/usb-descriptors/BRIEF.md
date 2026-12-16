# USB descriptor tooling

**Goal:** bring Jill's descriptor generator into a reusable C++ tool with browser configuration, validation and inspection, covering the composite-device scenarios explored in the original work. Follow [shared guidance](../AGENTS.md).

## Original work

Read [uti/usb_descr](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/uti/usb_descr): `build_descriptor.py` and `tusb_const.py`. Compare [src](https://github.com/NevynIt/miniMIDI/tree/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src) files `autogen_usb_descriptors.h`, `autogen_tusb_config.h` and `mod_USB.cpp`. Preserve useful generator logic/configuration concepts while porting the implementation to C++; retain the Python as a reference where helpful.

## Full experiment

Develop the device/function model, descriptor generation, decoding/inspection, validation and deterministic firmware-facing export. Cover MIDI, CDC, MSC and the audio configurations investigated by the old generator, including composite combinations. Include the v2 target of four bidirectional MIDI virtual cables plus one CDC and one MSC function. Distinguish functions, interfaces, endpoints, jacks and cables.

Use identified USB specification revisions and stack/controller constraints to resolve unsupported or ambiguous configurations. Complete useful configuration breadth rather than stopping at one minimal MIDI descriptor. Clearly explain real limits rather than silently accepting invalid combinations.

The web app should edit functions, show interface/endpoint/cable allocations and decoded bytes, report problems, import descriptor data and export usable source/configuration artifacts.

Test representative composites, independently checked descriptor bytes, invalid configurations and generated consumers. Actual host enumeration remains a hardware check, not something byte inspection proves. Explain original generator decisions, changes, supported profiles and Pico/stack integration. The host editor need not fit on the Pico; its generated output must be usable there.
