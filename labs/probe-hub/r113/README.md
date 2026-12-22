# R113 · Read Alpha’s player on the OLED

**Ready for optional APC integration.** The player can report Show, Play, Stop and Panic on Alpha’s 128 × 64 display. In the native replay, Shift + Stop retired Delta’s held note within the next 48-frame block even with the screen stalled. The display has no authority over playback. **This was an offline check.** The installed player, probe, camera and physical panel were untouched.

[Live lab report](https://ai.dweomyr.it/minimidi/probe-hub/#r113) · [Standalone header](oled.hpp) · [R105 adapter](player_view.hpp) · [Drop-in patch](r105.patch) · [Reproduce](build.sh) · [Run record](results.txt)

![Four screens decoded from successful simulated I²C writes. Show with Delta, missing reply, mixed scenes with synth fallback and the full-screen Panic instructions.](simulator.png)

## Drop into APC Live

Use the R113 producer revision recorded in the ledger. The example applies to `labs/apc-emulator` at **64061fdd9210dfe88fb06931cbe32bf4b68a3c8a**. Copy `oled.hpp` and `player_view.hpp` into its `r105/` directory and apply `patch -p1 < /path/to/r105.patch` from the APC lab directory. Configure R105 with `-DAPC_OLED=ON`. The option defaults off. [build.sh](build.sh) does this in a fresh pinned copy and compares both builds. A later player can use the two hooks below directly.

```cpp
#include "player_view.hpp"
r113::PlayerView view;
r113::Screen screen;
r113::PicoBus oled;

// Renderer, once per 48-frame block after render, Delta meters and fold48.
view.publish(player, answer, fold.peak,
             player.bank ? r113::Bank::Flash : r113::Bank::Synth);

// Foreground, after USB, Delta and watchdog service. Use current time.
// The patch waits for the first audio heartbeat and polls at most every 100 us.
screen.poll(oled, time_us_32(),
            view.read(host.online(r96::Origin::Apc), host.online(r96::Origin::Sim)));
```

For a different engine, include only [oled.hpp](oled.hpp) and pass a plain `r113::View` to `screen.poll`. One foreground owner services the screen. To blank it, pass `false` as the fourth argument on subsequent polls until `screen.asleep()`. Keep the main loop running. Re-enabling sends a full image. A failed transfer releases the pins. It cannot guarantee that an isolated display went dark.

[The R95 check](../r95/README.md) saw address `0x3c`, lit pixels and clearing. This module reuses that SSD1306 setup, orientation, contrast and font. Reserve **I²C0, GP36 SDA and GP37 SCL** at 100 kHz on the WeAct RP2350B. Delta keeps I²C1 GP2/3. No strip, PIO, DMA, interrupt, heap, PSRAM, storage or audio interface is required by the display. Setup and shutdown only touch the OLED bus. The example keeps both R105 host and speaker backends disabled.

## What the player sees

- **SHOW / PLAY / STOP** follows the script and transport. Tempo is the sequencer BPM. SCENE follows the enabled clip rows after rendering. A shared row is 01–05, differing rows give MIX and all stopped gives two dashes. The page cursor can move independently. R105’s `m.scene` counts changes.
- **BANK** reports the active sample source. R105 supplies FLASH or SYNTH. A future loader may supply `Bank::SD` once the player actually binds a validated card bank. The model exercises the SD label with synthetic state only.
- **APC** distinguishes ON for a controller session, SIM for a simulator alone and OFF for neither. A PC connection alone leaves it OFF. The stock R105 build has the controller host disabled.
- **DELTA** shows OFF when disabled, IDLE while stopped, TEMPO outside 120 BPM, WAIT during binding, LINK for a bound worker and LOST after a failed exchange. LINK reflects the last protocol state. There is no extra presence probe.
- **K8** is master 0–127. The 15 segments show the post-master digital mono peak with a one-segment decay every 32 blocks. The renderer publishes a single atomic 32-bit snapshot every 16 blocks and on either Panic edge.
- **PANIC** replaces the entire display. Release Shift and Stop, then press Play again. Pressing Play while still holding the chord did not clear the latch. A lost display can freeze on old text. The player’s Panic latch remains authoritative.

## Test and limits

From `labs/probe-hub`, run `bash r113/build.sh native` for the model and pinned replay or `bash r113/build.sh` for both plus the two target links. Both use a local Git archive of R105, its kit and embedded bank. The full command uses cached TinyUSB and Pico-PIO-USB from `PROBE_CACHE` (defaults to this lab’s build directory), the pinned APC Emscripten workflow, SDK 2.1.1 at `bddd20f928ce` and Arm GCC 12.2.1. Outputs stay under `build/r113/check.*`. Nothing deploys automatically.

[The native replay](replay.cpp) ran 16,000 blocks per show at 48 kHz into memory. Disabled, healthy, address NACK and missing STOP all matched R105’s eight per-bar stereo CRCs and full `cdca5ba3`, with 109 flash strikes, four Delta notes released and zero engine drops. A missing Delta produced the separate dry reference `2e57a821`. The healthy run drew 76 frames in 1,593 transfers. In a separate run, Shift + Stop at frame 204000 during a held Halo note cancelled the answer, and the recovered display repainted Panic. No sound was played or recorded. The [screenshots](frames.py) come from the simulated controller’s acknowledged bytes. The browser check used muted Chromium at widths 320, 390, 768 and 1380.

[The timing model](test.cpp) uses [a 16-byte transmit FIFO](model.hpp), nine clocks per address or byte and 20 µs for start and stop. A foreground poll submits at most one transaction, spaced by at least 2 ms. Only changed pages refresh, at most five ordinary frames per second. Panic edges preempt ordinary refresh. At 100 µs intervals the model measured the following.

| Test | Result |
| --- | --- |
| First complete display | 164.5 ms, 83 transfers, 115.33 ms on the wire. No further writes while unchanged. |
| Level only and rapid changes | 20 transfers for the two meter pages. Under churn across timer wrap, 50 frames and 4.938 s on the bus in 10 s. |
| 2,001 Panic arrival phases | Old text hidden within 2.2 ms. Complete warning visible within 164.2 ms of submitting Panic. |
| Absent, missing STOP, reset stuck, FIFO refused | First release at 0.4, 4.2, 4.0 and 0.2 ms respectively. Five failed attempts per 10 s. |
| Removed during a page | Detected once, pins released, whole image redrawn on reconnection. |

A reset or transaction has a 4 ms timeout checked at the next poll. Failures back off for 2 s. A separate irregular schedule with gaps up to 2.4 ms blanked in 2.5 ms and showed Panic in 195.6 ms. These are simulated bus times. Polling delays, physical panel scanout and the interval to the next published audio block can add latency.

| WeAct RP2350B build | Flash image | Static SRAM including copied code | Space to heap limit |
| --- | ---: | ---: | ---: |
| R105, option off, exact original UF2 | 428,800 B | 362,388 B | 161,900 B |
| Option on | 434,648 B | 368,252 B | 156,036 B |

The Arm Cortex-M33 softfp build uses the SDK’s nominal 150 MHz profile. Screen state takes 184 bytes including one 128-byte row. The adapter takes 16 bytes. The full change costs 5,848 bytes of flash and 5,864 bytes of static internal SRAM. No PSRAM or SD is used. **Physical timing is open.** Earlier R105 reported 961 µs for its worst 1 ms block. Before enabling this option on a release build, check readable text, Panic, USB underruns and worst render time under that build’s load. Keep the display optional if that margin disappears.
