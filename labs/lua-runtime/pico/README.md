# RP2040 integration probe

[R43](../r43/README.md) measured the shared adapter with USB CDC and UART0 on YD A. Its serial-only build selects `MM_CDC_ONLY=ON`, omits the audio worker and configures only GP0/1 on RP2040. GP4/5 and GP20/21 remain untouched. `make r43` rebuilds it offline.

The multicore USB profiles below cross-build. The portable core and stack switch also run in Arm instruction emulation. R43 did not measure audio or composite USB timing. The [bench rules](../../environment/USB.md) and Jill's explicit assignment govern device access.

## Reproduce the offline checks

In the Lua lab directory use a Pico SDK with TinyUSB, Arm GCC with newlib and C++ support, CMake and Ninja. `make pico` defaults to SDK 2.1.1 at `/opt/pico-sdk` in the lab environment. Override `PICO_SDK_PATH` to use another installation. The script builds both configurations without opening or flashing a device.

```sh
make pico
arm-none-eabi-size -A build-pico/lua_probe.elf
arm-none-eabi-size -A build-pico-off/lua_probe.elf
wc -c build-pico/lua_probe.bin build-pico-off/lua_probe.bin
# Optional, with the Python unicorn 2 package installed
python3 tests/arm.py
```

Read [the measurements](../docs/results.md) for what these checks establish. The freestanding emulator uses its own linker script and limited sbrk. It runs the linked runtime archives separately from the multicore USB application.

## Wiring

- The [USB lab snapshot](usb/) provides a four-channel USB audio profile, six USB MIDI cables, CDC, an example disk and timing counters. The disk is separate from the [source provider](../include/storage.hpp). The injected example provider has 8 KiB of temporary writable space.
- Core 0 owns the consoles and upstream Lua. A zero open mask skips Lua scheduling. Only the first live workspace leases 24 KiB for the interpreter's C stack. A privileged Thumb trampoline selects PSP around each call. IRQs retain MSP. The last close frees the lease. This arrangement assumes core 0 thread mode with MSP on entry. Do not call it from an IRQ or a task that already owns PSP.
- The probe reserves 8 KiB for the main stack via the SDK linker layout and runs the audio worker on its own 8 KiB array. A watermark and post-call guard help investigate stack use. Neither prevents overflow. Newlib, the standard containers, USB queues, output and startup copies need headroom outside the Lua allocation cap. The 104 KiB shared budget is a test setting.
- Core 1 receives a copy of the latest native Tone through a one-entry queue, plus a bounded event queue. Intermediate edits can coalesce. It plays the eight-voice native synth on channels 1 and 2. The desktop effects VM is disabled on this board profile. Use dry examples such as `orbit.lua`, `tuning.lua` or `packet.lua`. The native `delay` command reserves control-side memory for the admission test. The probe does not run that delay on the audio core. Inspect `!status` for audio-core activity. The normal `status` and `mm.stats()` describe the control instance.
- Default UART tests use both peripherals at 115200 baud with internal loopback, without assigning external pins. The stimulus writes commands only. Replies are consumed by the checker, never retransmitted into its own prompt. `MM_WIRED_UART=ON` is a separate build choice for external peers, using GP0/1 and GP20/21 on a YD only with explicit MM_YD_FREE_GP20_21 approval. GP4/5 stay free for TDM. See the [R69 profiles and test](../r69/README.md). Silence on a UART does not close a shell. Dropping CDC DTR or unmounting disconnects the foreground CDC workspace.

## Future physical run, once assigned

Retain the working firmware and recovery path before any change. Compare both builds under the same playback, capture and MIDI schedules. Allow the audio stream to settle, arm the native engine, reset the meters, then compare dormant, open, busy and closed states. Preserve serial input, the counter snapshots and captured audio together.

| CDC command | Purpose |
|---|---|
| `!engine 1` | Arm native playback. Use `!loop 1` with the engine disabled to check USB loopback separately. |
| `!clear` and `!zero` | Reset USB/audio counters and Lua-side timing counters respectively. |
| `!ports 1` and `!ports 0` | Start and stop paced UART stimuli every 50 ms. The two expected replies are 18 and 23 with line feeds. Compare sent and matched counts after draining. |
| `!probe` | Read Lua heap, peak, maximum control-loop gap, slice and command times, UART traffic, queue drops and errors. |
| `!status` | Inspect streams, active engine, processor meters, USB packet gaps, block timing, misses, queue levels, MIDI counters and underruns. |
| `status`, `panic`, `stop ID` | Inspect or recover through the native interface, including when another shell cannot fit. |

Use the same six-note traffic at 48 kHz and 64 frames per block. Include source compilation, printing to a stalled reader, forced collection pressure, UART workload, interruption, disconnect, boot and repeated reclamation. Record the longest service gap and peer response, note loss, jitter and capture discontinuities. Check both disabled and enabled measurement costs. Measure actual allocator headroom and the stack watermark with deeply nested input. An external peer test is separate from internal loopback.
