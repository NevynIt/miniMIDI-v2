# Crossing 1.5 — supplied flash-footprint report

[Architecture overview](../README.md) · [Interpretation and limitations](../07-evidence-and-validation.md#crossing-15-footprint-baseline) · [Source register](../sources.md#u-crossing)

**Provenance:** supplied by Jill in the architecture discussion on 26 December 2026. The reporting agent stated that it analyzed the latest Waveshare Crossing Live APC2 firmware and matched the compiled binary byte-for-byte against the released UF2. This documentation preserves the supplied measurements; its author did not independently repeat that build or binary comparison. The report did not supply a commit hash, exact artifact filename, compiler flags or linker map attachment.

All sizes below are the report's rounded KiB estimates. They concern the existing Crossing architecture, not the future native-module ABI.

## Overall occupancy

1,961 KiB used out of 2,048 KiB; approximately 87 KiB free.

## Embedded content

| Component | Flash, KiB |
|---|---:|
| Eight drum samples | 513 |
| Two melodic samples | 675 |
| Glass sample | 188 |
| General MIDI sample-zone metadata | 137 |
| Default project | 93 |
| Virtual USB drive image | 16 |
| **Total embedded content** | **1,622** |

## Software components

Approximate attribution from the linker map and compiled symbols:

| Component | Flash, KiB |
|---|---:|
| Lua runtime and standard libraries | 56 |
| Crossing player and integration | 35 |
| Sequencer | 26 |
| APC interface and feedback | 21 |
| TinyUSB | 20 |
| P85 Wrap | 19 |
| PIO USB | 17 |
| Console and controls | 9 |
| Discovery | 8 |
| Patchbay | 7 |
| Project serialization | 6 |
| FAT filesystem | 5 |
| MIDI bridge | 4 |
| Audio tape | 3 |

## Synthesizers and DSP

| Component | Flash, KiB |
|---|---:|
| Voice allocation, rack and sample playback | 6 |
| Native DSP kernels and lookup tables | 5 |
| Instrument presets and programs | 4 |
| Shared DSP processing and tables | 3 |
| DSP VM instruction interpreter | 1 |

The report notes that individual synths share processing kernels, so assigning each an independent size would be misleading. Individual compiled voice kernels are generally under 1 KiB. Lua's instruction interpreter alone is approximately 13 KiB, included in its 56 KiB total.

## Aggregate conclusion from the report

| Category | Flash, KiB | Share of used flash |
|---|---:|---:|
| Embedded content | 1,622 | 82.7% |
| All software, SDK, libraries and remaining data | 339 | 17.3% |

Moving all embedded content to external storage could theoretically leave around 1.67 MiB on the 2 MiB device before fallback instruments and new overhead. The software subtotal is an aggregate including remaining data; the separately attributed components are not an exhaustive independent accounting that must sum exactly to it.

The supplied caveat is important: estimates are rounded to 1 KiB; compiler inlining and shared routines prevent exact attribution; removing one component would not necessarily recover its listed footprint. These numbers must not be used as exact SRAM reservations for future modules.
