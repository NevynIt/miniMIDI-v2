# FW-HAL-CONTROL · resource record

See README.md for the question, pins, acceptance and limits. See evidence.txt for reproduction, flags via measure.sh, object hashes and per-function stack records.

Callable only. No PB job or dedicated RR slot. A caller decides the report budget per turn. One hc_input call accepts one decoded report. One hc_buttons call scans at most 16 bits and emits at most 16 edges. One hc_quadrature call consumes one transition and emits at most one detent. One hc_axis call converts one value and calls hc_input once. One CV conversion or ranged axis uses at most one 64-bit division. Disconnect scans 16 buttons, 4 gates and 4 contacts, marks at most 24 releases and appends one loss. The worst output is 25 events, no dynamic queue. No recursion, waits, voices, audio, heap or persistent globals.

| GCC 12.2, Os | Provider text incl. constants | Data / BSS | Own stack, input / bank / quadrature / axis |
|---|---:|---:|---:|
| x86-64 | 2452 | 0 / 0 | 64 / 72 / 40 / 56 |
| Thumb M0+ soft float | 1768 | 0 / 0 | 64 / 56 / 64 / 64 |
| Thumb M33 soft float | 1716 | 0 / 0 | 64 / 56 / 56 / 56 |

Bytes. Native caller-owned port 40, optional bank 136, encoder 8 each, event 40, reusable batch 1008. A single native port with one bank, one decoder and one batch needs 1192 bytes plus the caller's reports, calibration and clock. Prefer static storage. No auxiliary arena.

Stack entries exclude callees. The dispatch path can include input → edge → emit or bank → edge → emit. Axis delegates to input. Arm also needs the compiler helpers listed in evidence.txt, including signed division. No linked SRAM closure, inclusive stack high-water, real service interval, CPU clock, IRQ/DMA/bus assumptions, observed time, emulator instruction count or justified cycle bound established. Strict timing remains unqualified. Recheck final code, literals, helpers, profile data, state, batch and stack placement and bound the caller's report rate before admission.
