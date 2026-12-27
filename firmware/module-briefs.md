# Initial module briefs

**Historical first-round briefs.** For the current implementation grouping and scheduling/placement contracts use the [57-unit binary module plan](inventory/07-binary-module-plan.md) and [module execution and timing](architecture/08-module-execution-and-timing.md). The briefs below retain earlier implementation and acceptance-fixture context; they do not prescribe current binary boundaries.

The 32 firmware modules and two computer tools each have an owned directory, proposed interface, first implementation slice and acceptance fixture. The [firmware atlas](../docs/firmware-atlas.html) illustrates the main integration paths in 15 scenarios.

**Revised musical scope.** The [Patchbay](../labs/patchbay/BRIEF.md) connects MIDI and audio, including chains and Returns. [DSP-VM](../labs/dsp-vm/BRIEF.md) covers instruments, effects, [MIDI processing](../labs/dsp-vm/SCOPE.md#midi-signal-processing) and mixed programs. The [port model](../labs/orchestration/GRAPH.md#read-the-ports) also applies to native routines. How much execution code the programs share remains open.

Assign the brief’s directory to one implementation agent. Supply the published [shared contracts](contracts/README.md) and fixtures as read-only inputs. The [target assembly](targets/README.md) owner builds the end-to-end profile and handles changes that cross module boundaries.

## Boot, runtime and hardware binding

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [Boot](modules/boot/README.md) | Base / Processing · startup | [08](../docs/firmware-atlas.html#cold-boot) · [11](../docs/firmware-atlas.html#save-recovery) |
| [Runtime](modules/runtime/README.md) | Base / Processing · cores 0 + 1 | [08](../docs/firmware-atlas.html#cold-boot) · [11](../docs/firmware-atlas.html#save-recovery) |
| [Resource Plan](modules/resource_plan/README.md) | Base / Processing · startup | [08](../docs/firmware-atlas.html#cold-boot) |
| [Stack I²C](modules/stack_i2c/README.md) | Base · service | [05](../docs/firmware-atlas.html#dual-panels) · [08](../docs/firmware-atlas.html#cold-boot) |
| [Discovery](modules/discovery/README.md) | Base · service | [08](../docs/firmware-atlas.html#cold-boot) |

## Musical I/O and routing

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [USB Device](modules/usb_device/README.md) | Base / Processing · computer-facing | [06](../docs/firmware-atlas.html#web-midi) · [07](../docs/firmware-atlas.html#midi-split) · [14](../docs/firmware-atlas.html#detach-cleanup) |
| [USB Host](modules/usb_host/README.md) | Two-slot Base / Four-slot Base / Processing · instrument-facing | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [04](../docs/firmware-atlas.html#key-lights) · [06](../docs/firmware-atlas.html#web-midi) · [07](../docs/firmware-atlas.html#midi-split) · [12](../docs/firmware-atlas.html#sequencer-clock) · [14](../docs/firmware-atlas.html#detach-cleanup) |
| [Serial MIDI](modules/serial_midi/README.md) | TRS MIDI · firmware target | [03](../docs/firmware-atlas.html#piano-sustain) · [07](../docs/firmware-atlas.html#midi-split) |
| [CV and Gate I/O](modules/cv_gate/README.md) | Eurorack CV and gate · firmware target | [Standalone USB](../hardware/eurorack-cv/README.md#standalone-usb) |
| [Patchbay](modules/patchbay/README.md) | Base, optional Processing · service | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [03](../docs/firmware-atlas.html#piano-sustain) · [04](../docs/firmware-atlas.html#key-lights) · [05](../docs/firmware-atlas.html#dual-panels) · [06](../docs/firmware-atlas.html#web-midi) · [07](../docs/firmware-atlas.html#midi-split) · [10](../docs/firmware-atlas.html#apply-patch) · [12](../docs/firmware-atlas.html#sequencer-clock) · [14](../docs/firmware-atlas.html#detach-cleanup) |

## Control surfaces and feedback

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [APC Controller](modules/apc_surface/README.md) | Base / Processing · service | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [14](../docs/firmware-atlas.html#detach-cleanup) |
| [Web MIDI Surface](modules/web_surface/README.md) | Base · service | [06](../docs/firmware-atlas.html#web-midi) |
| [Button Bank](modules/buttons/README.md) | Base · service · per panel | [05](../docs/firmware-atlas.html#dual-panels) |
| [Panel Surface](modules/panel_surface/README.md) | Base · service · per panel | [05](../docs/firmware-atlas.html#dual-panels) |
| [OLED Output](modules/oled/README.md) | Base · service · per display | [05](../docs/firmware-atlas.html#dual-panels) |
| [Pixel Output](modules/pixels/README.md) | Base / Processing · per strip or matrix | [04](../docs/firmware-atlas.html#key-lights) |
| [Key Lights](modules/key_lights/README.md) | Base · service · per view | [04](../docs/firmware-atlas.html#key-lights) |

## Session, patches and storage

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [Session](modules/session/README.md) | Base / Processing · one per active owner | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [05](../docs/firmware-atlas.html#dual-panels) · [06](../docs/firmware-atlas.html#web-midi) · [09](../docs/firmware-atlas.html#import-patch) · [10](../docs/firmware-atlas.html#apply-patch) · [11](../docs/firmware-atlas.html#save-recovery) · [12](../docs/firmware-atlas.html#sequencer-clock) · [13](../docs/firmware-atlas.html#remote-effect) · [14](../docs/firmware-atlas.html#detach-cleanup) · [15](../docs/firmware-atlas.html#record-to-sd) |
| [Patch Loader](modules/patch_loader/README.md) | Base / Processing · service | [09](../docs/firmware-atlas.html#import-patch) · [11](../docs/firmware-atlas.html#save-recovery) |
| [Flash Store](modules/flash_store/README.md) | Base / Processing · maintenance | [11](../docs/firmware-atlas.html#save-recovery) |
| [SD Store](modules/sd_store/README.md) | Base / Processing · service | [09](../docs/firmware-atlas.html#import-patch) · [15](../docs/firmware-atlas.html#record-to-sd) |

## Clock, sequencing and sound

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [Transport](modules/transport/README.md) | Base · service | [12](../docs/firmware-atlas.html#sequencer-clock) |
| [Sequencer](modules/sequencer/README.md) | Base · service | [12](../docs/firmware-atlas.html#sequencer-clock) |
| [DSP-VM](modules/dsp_vm/README.md) | Base / Processing · execution placement under review | [07](../docs/firmware-atlas.html#midi-split) |
| [Audio Graph](modules/audio_graph/README.md) | Base / Processing · audio core | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [03](../docs/firmware-atlas.html#piano-sustain) · [04](../docs/firmware-atlas.html#key-lights) · [06](../docs/firmware-atlas.html#web-midi) · [08](../docs/firmware-atlas.html#cold-boot) · [10](../docs/firmware-atlas.html#apply-patch) · [12](../docs/firmware-atlas.html#sequencer-clock) · [13](../docs/firmware-atlas.html#remote-effect) · [14](../docs/firmware-atlas.html#detach-cleanup) · [15](../docs/firmware-atlas.html#record-to-sd) |
| [Reference Synth](modules/reference_synth/README.md) | Base / Processing · audio core · per instrument | [01](../docs/firmware-atlas.html#apc-base) · [02](../docs/firmware-atlas.html#apc-processing) · [03](../docs/firmware-atlas.html#piano-sustain) · [10](../docs/firmware-atlas.html#apply-patch) |
| [Biquad](modules/biquad/README.md) | Base / Processing · audio core · per effect | [03](../docs/firmware-atlas.html#piano-sustain) · [13](../docs/firmware-atlas.html#remote-effect) |
| [TDM I/O](modules/audio_tdm/README.md) | Base clock owner / CPU board followers | [03](../docs/firmware-atlas.html#piano-sustain) · [08](../docs/firmware-atlas.html#cold-boot) · [10](../docs/firmware-atlas.html#apply-patch) · [13](../docs/firmware-atlas.html#remote-effect) |
| [Codec Config](modules/codec_config/README.md) | Base · startup / service | [08](../docs/firmware-atlas.html#cold-boot) |
| [Recorder](modules/recorder/README.md) | Base / Processing · service with audio tap | [15](../docs/firmware-atlas.html#record-to-sd) |

## Stack commissioning and TDM messages

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [TDM Packets](modules/tdm_packets/README.md) | Base / Processing / TRS MIDI | [02](../docs/firmware-atlas.html#apc-processing) · [03](../docs/firmware-atlas.html#piano-sustain) · [07](../docs/firmware-atlas.html#midi-split) · [13](../docs/firmware-atlas.html#remote-effect) · [15](../docs/firmware-atlas.html#record-to-sd) |
| [Stack Setup](modules/stack_setup/README.md) | Base / MCU board · commissioning | [08](../docs/firmware-atlas.html#cold-boot) |

## Computer tools

| Brief | Placement | Scenarios |
| --- | --- | --- |
| [Patch Compiler](tools/patch_compiler/README.md) | Computer · host tool | [09](../docs/firmware-atlas.html#import-patch) |
| [Browser Surface](tools/web_app/README.md) | Computer · Web MIDI | [06](../docs/firmware-atlas.html#web-midi) |
