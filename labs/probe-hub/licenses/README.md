# Binary and source notices

Keep this directory and the notices in the source files with distributions of the baseline, Zero firmware, target fixture and demos. The [build references](../docs/operations.md#development) pin their inputs.

| Code | Notice |
|---|---|
| Raspberry Pi [debugprobe v2.3.1](https://github.com/raspberrypi/debugprobe/tree/debugprobe-v2.3.1), unmodified baseline and adapted components | [MIT project license](debugprobe-MIT) with individual notices below |
| Upstream endpoint handling, transport design | Copyright (c) 2023 Raspberry Pi (Trading) Ltd. [BSD-3-Clause](transport-BSD) |
| CMSIS Core headers, DAP.c, DAP_config.h and SWD implementation | Copyright (c) ARM Limited and contributors, including Raspberry Pi Ltd for the PIO shim. [Apache-2.0](Apache-2.0) |
| Raspberry Pi Pico SDK, including boot code and hardware_flash used for the target algorithm | [BSD-3-Clause](pico-sdk) |
| TinyUSB device stack and USB examples | [MIT](TinyUSB) |
| FreeRTOS kernel, original baseline only | Copyright (C) 2021 Amazon.com, Inc. or its affiliates. All Rights Reserved. [MIT](FreeRTOS.md) |

The Zero build links the upstream CMSIS-DAP command engine directly. [sw_dp_pio.c](../src/sw_dp_pio.c) adds a deadline and disconnect check to the Apache-licensed transfer implementation. [swd.c](../src/swd.c) adapts probe.c for slot-dependent pin setup, bounded FIFO interaction, pin release and reset. The SWD [PIO program](../src/probe.pio) is retained. [usb_descriptors.c](../src/usb_descriptors.c) adapts the interface list, identity strings and endpoint numbers while keeping the Microsoft descriptors. [get_serial.c](../src/get_serial.c) retains upstream flash-identity formatting. [main.cpp](../src/main.cpp) replaces the stock task and endpoint scheduling for single-owner dispatch. The unmodified source tree is external.

Additional MIT copyright notices for the above files and the baseline apply with the [MIT permission and warranty text](debugprobe-MIT).

- Copyright (c) 2021–2023 Raspberry Pi (Trading) Ltd.
- Copyright (c) 2022 Raspberry Pi Ltd
- Copyright (c) 2021 Peter Lawrence
- Copyright (c) 2021 Federico Zuccardi Merli
- Copyright (c) 2019 Ha Thach (tinyusb.org)

OpenOCD, GDB and picotool run as separate host tools. No copies of these executables are distributed here.

## Three-board experiments

The YD visual fixture uses TinyUSB 0.21.0 [MIT](TinyUSB-0.21). The temporary measurement builds also use [Pico-PIO-USB](Pico-PIO-USB) and the SDK copy of ChaN's [FatFs](FatFs). The ISO transport comes from the sibling [USB host lab](../../usb-descriptors/usb-host/iso.c). APC LED feedback follows Jill's GridPico example in `api/demo_apc_surface.h` at revision `2fa07061ca18`.
