# R162 · Play from the LCD HAT

[Pin-by-pin wiring, conflicts and alternatives](WIRING.md) · [Player replay](evidence/replay.txt) · [Sequencer checks](evidence/clock.txt) · [Driver checks](evidence/drivers.txt)

**Choose the board first.** Linux Pi Zero and Zero 2 W support stock seating with USB audio, or three isolated switch contacts for PCM. Waveshare RP2040-PiZero requires the isolated SPI1 and MCP23008 interposer. Direct seating collides with microSD, USB and HDMI. Leave the HAT disconnected for RP bus roles. The player can always start headless.

| Quiet start | Held note | Load refused |
|---|---|---|
| ![Muted at note 60](evidence/start.png) | ![Note 60 held](evidence/play.png) | ![Channel two refused](evidence/refusal.png) |
| Follow at step 5 | All 32 steps | Panic |
| ![First cell of beat two](evidence/follow.png) | ![Step 32](evidence/pattern.png) | ![Panic and mute](evidence/panic.png) |

These captures decode the RGB565 bytes sent to simulated ST7789 RAM. No screen photos, recordings, physical tests or private samples are included.

## Play

Press **1** to request sound, hold the joystick in to play and release to lift. **2** requests Play or Stop and **3** requests Panic, even with other keys down. Panic takes priority. A held key at startup or reconnection must first be released. The display follows the applied player state, including refusals.

Up and Down cycle through four local views. Left and Right change the note in Play or select the HAT's transmit channel in Channel. Green cells represent enabled routes, amber assigned but inactive ones. Neither action repatches the player. Steps shows one beat of four sixteenths. Pattern shows all 32. While stopped, browse with Left and Right. During playback both use the applied head. Press and release to edit the same lane, clip and step even after a jump. Numbers on screen are one-based except MIDI note numbers.

## Integrate

Copy the C++17 headers here. The adapter has no DSP or sequencer dependency. Only optional [clock.hpp](clock.hpp) needs R160. Use one Surface per attachment, keep the applied State owned by the player and serialize input with musical edits. On Linux compile with GPIO v2 and spidev headers. For Pico SDK projects add this directory with CMake after SDK initialization and link `hat162` or include the headers and link hardware_gpio, hardware_i2c and hardware_spi. Use the existing target image and recovery setup.

```cpp
#include "linux_hat.hpp"  // or pico_hat.hpp with hat::Pico
extern bool request(void *, hat::Action);
static hat::Surface keys(48000,request,nullptr);
static hat::Panel<hat::Linux> panel;
static hat::State applied;

auto attach(bool installed, uint32_t reserved) {
    return panel.start(installed ? hat::Mode::LinuxStock : hat::Mode::Off, reserved);
}
auto service(uint64_t frame, uint32_t milliseconds) {
    return panel.tick(keys,frame,milliseconds,applied);
}
void detach(uint64_t frame) { panel.stop(keys,frame); }
```

- Pass actual claimed GPIO bits before enabling a mode. Use `LinuxPcm` only with the remap or `RpExpander` only with the wired breakout. On RP also reserve the SPI1 and I²C0 controllers exclusively. Stop before changing modes. No auto-probe of write-only glass. Off issues no transactions. On Conflict, Unavailable or Failed continue headless and show the reason in the host. Linux exposes startup errno in `panel.bus.error`. Failure after attachment retires the held action and closes the bus. Call stop before discarding the graph ticket or shutting down. An unplugged write-only display cannot report its absence.
- Feed nondecreasing absolute audio frames at the declared rate, even while stopped or muted. The 10 ms debounce is per switch. Foreground service reads buttons and sends at most one four-row strip per call. Stay off the audio callback. With separate I/O and player threads pass pressed masks and applied snapshots across the boundary and use `Surface::sample`, `Surface::lost`, `Surface::screen` and `Display::poll` separately. Preserve edges and order. The panel helper assumes one writer.
- The callback returns true on accepted actions. On refusal publish a short reason in `State::message` and keep prior music. An accepted note or edit gets a matching end with its original bytes or coordinates. A refused release escalates to Panic. Map Midi a/b/c directly to the distinct HAT Keys port via R158 receive. Use its graph routes to fill routes and enabled. Inside the graph the status is channel-neutral. Keep normal held-route protection and session retirement.
- Sound and Transport carry the requested boolean in a. Map Panic to the player's immediate global mute, release and transport stop. Populate sound, panic, running, bpm and lane from applied state. The [worked player](replay.cpp) uses R158 and R159 and deliberately routes stereo only to memory. Transport and edits there are a fixture. The [separate clock example](clock_test.cpp) applies them to R160, including a real recorded row on release. EditBegin/End carry zero-based lane, clip and step. Call follow before input and paint, refresh hits on edits and clip changes. It supports 1–32 steps on one projected track. On an unsupported length show a message and leave the score alone. The helper is for a playing lane or a stopped project. Supply the transport's running lane as reference if the chosen lane is stopped.

## Reproduce offline

Use the staged directory or this checkout with R158–160 in `/mnt/data/miniMIDI-parity`. No physical peripherals required. GNU C++17, C++20 for the R159 engine, Linux headers, Bash and Python 3 suffice for native replay.

```sh
bash verify.sh
OUT="$PWD/build/san" SAN=1 bash verify.sh
bash cross.sh
bash pico.sh
```

Native replay compares the logs and all six RAM hashes against evidence. The driver tests replace GPIO, SPI, I²C and file operations. The two Linux runs use the R147 toolchain and sysroots under ZERO_WORK (default /mnt/data/zero-work), QEMU arm1176 and cortex-a53. The Pico build needs PICO_SDK_PATH (default /opt/pico-sdk), CMake, Ninja and arm-none-eabi GCC. The optional board audit is described in the wiring guide. From a committed checkout, `bash stage.sh /absolute/path/to/new-folder` verifies dependency manifests and rebuilds all artifacts from a clean export. In the staged folder check `sha256sum --quiet -c SHA256SUMS`, then run bin/native/replay from an empty writable directory for the raw frames, or run bin/native/clock and bin/native/drivers. The binaries never open audio devices. The Pico archive is the adapter object only. No replacement travel image is shipped.

## Evidence and budget

- Native, ASan/UBSan and both emulators passed. The [cross results](evidence/cross.txt) are ARMv6 followed by AArch64. At 48 kHz, interleaved stereo S16, the replay processed 131,088 frames with four attacks, zero outstanding notes and zero simulated graph xruns. The rolling FNV-style hash over sample words was e37c1b71 on all three CPUs. Startup, mute and Panic assert digital zeros. The one-page rack refused a second part while preserving slot 1. Screen bytes matched exactly. No realtime performance claim.
- The R160 test holds an edit across 4→5, 8→9, 32→1 and two seeks. Step 4 receives the edit. The overview keeps first step 1 throughout. The driver tests cover headless, occupied resources, missing expander or denied GPIO, first paint, active keys, SPI error and release. Tests inject failures at the bus boundary. No electrical ACK or optical result is implied.
- [Pico adapter object](evidence/pico.txt) on SDK 2.1.1 at MinSizeRel uses 5,116 text and 16 data bytes before linking. Linux ARMv6 and AArch64 objects use 7,221 and 7,137 text bytes at Os. Surface takes 112 bytes on ARMv6 and 120 on AArch64. Display takes 2,100 bytes including a 1,920-byte strip. State takes 72 bytes. Excludes SDK, OS, stack and player. A changed screen needs 60 strips, 115,200 pixel bytes plus 660 command/address bytes. At a requested 20 MHz the wire alone takes at least 46.34 ms. Unchanged screens issue no new paint. First light waits for reset, sleep-out and a complete frame. Measure service latency and SD/USB load on hardware before assigning deadlines.
- Inputs are R158 e3cd03835a3d, R159 02345b589855 and R160 3f6a8b28eff0. Font from Probe Hub R95/R113. Initialization and Linux key order reuse R147. Retain the supplied licenses and R159 notices. R165 and R169 own final player, installation and recovery integration.
