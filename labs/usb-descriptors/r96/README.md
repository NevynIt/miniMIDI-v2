# R96 · Pull the keys mid-note

[Try the two replays](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [Host](host.hpp) · [APC Live patch](apc-live.patch) · [Test output](results/offline.txt) · [Link sizes and hashes](results/linked.txt)

**Offline pass.** Hold D4 over the same sequenced D4. Remove the PC, pull the controller with the pedal down, strike again and remove the guest. The backing note kept playing. A full 128-slot queue discarded the departed source’s 32 events and delivered the remaining 96 in order.

The RP2350B link and USB tests used no hardware. The separate R95 handback on 21 December recorded no black-hub descriptors in two eight-second windows. Keep host startup gated pending the operator’s current handback. R50 remains a separate role-selector trial. Actual hub discovery, live presses, visible lamps, board load and reboot recovery are unverified here.

## Bring it into APC Live

Apply [apc-live.patch](apc-live.patch) to stock `labs/apc-emulator/performance` at `7abeff13487f99edf4a90ba75ce760a6afa2f92e` with `git apply` from the checkout root. Keep the five headers `host.hpp`, `pico.hpp`, `midi.hpp`, `callbacks.hpp` and `live.hpp` together under `labs/usb-descriptors/r96/`. When combining other adapters, merge the call sites. APC owns the single panel, musical state, clock and lamp values.

**Core 0** calls `r96::host.begin(powerCleared)` once before launching core 1. Its return value reports native availability. Check `hosting()` separately. Native USB stays on root 0 with CDC BOOTSEL, REBOOT, the four-second watchdog and the existing composite device. A serial client is optional. Only a cleared build starts PIO root 1 at 120 MHz, GP16 D+, GP17 D−, PIO0 SM0–2, DMA7. GP27 stays open. The patch disables the former GP22 line output. Local audio belongs to R97.

Call `r96::poll()` without sleeps. It pumps both USB tasks and the PC input. Call `Lamps::paint` once per target per 1 ms heartbeat. It uses `sendLamp(session, packet)` with Live’s `panelPacket`, retries a blocked write, flushes on the next poll and invalidates the whole cache on session change. A zero velocity is a real off command. Only the exact mk2 or explicit simulator can receive lamps.

| Origin | Match | Cable → current Live input |
|---|---|---|
| Apc | 09e8:004e, two cables each way | 0 keys/pedal, 1 panel/lamps |
| Sim | F00D:0096, two cables each way, lab fixture only | Same mapping, independent RX and lamp counters |
| Guest | First other MIDI input | 0 → Guest, no output |
| Pc | Native device | 0 USB, 1 panel, 2 keys, 3 Guest |
| Replay | Explicit in-memory injection | 0 keys/pedal, 1 panel, no USB output |

For Bravo’s proposed simulator, expose one USB MIDI 1.0 streaming interface with two embedded jack IDs per direction. Start inert. Use the Sim identity even when a real APC joins. Example packets in hex are `09 90 3e 63` for D4, `0b b0 40 7f` for sustain and `19 90 1b 7f` for pad 27. Lamp replies arrive on cable 1 with CIN 9. [The controller protocol](../../apc-emulator/PROTOCOL.md) gives the physical controls.

For deliberate software input on core 0, independent of host power and the USB test fixture, use the following sequence. Drain on core 1 between the strike and release, and before detaching.

```cpp
auto id = host.replay();
host.receive(id, {0x09, 0x90, 62, 99}, 0);
host.receive(id, {0x08, 0x80, 62, 0}, 120000);
host.detach(id);
```

**Core 1** calls `host.drain(retire, dispatch, 64)` before rendering each 48-frame block. `retire(Origin, uint32_t oldSession)` runs even with zero dequeue budget. `dispatch(const r96::Event& e)` receives validated channel messages in FIFO order. Fields are `origin`, `session`, zero-based `cable`, `us` (32-bit receipt time in microseconds modulo 2³²), `status`, `data1`, `data2`, plus optional `epoch` and `play`. Check `host.session(origin)` independently of the queue. Odd means attached. Use token equality across wrap. A dropped packet renews only its source’s token, so a missed release cannot leave that source held. Read the fresh token before resuming injection.

[The reference bridge](live.hpp) gives each logical port one writer. Dedicated hardware takes priority over an overlapping simulation. It clears that port’s pedal, held voices, gestures and pending attacks, preserving the sequencer and returns. R100 can replace this shim for finer voice and sample ownership. This link uses stock Live instruments and no SD, PSRAM, speaker driver or Delta.

**R97 hook.** Set `host.observe` and `host.disconnected` on core 0 as in [the tested example](sim/tickets.cpp). Observe validated trusted panel edges before queue admission. Stamp all other events. Clear the appropriate Buttons on actual disconnect. Pass `{e.epoch, e.play}` to R97 after session validation. Keep Shift + Stop independent of queue space. The test uses the real R97 header and a counter for the clamp.

## Offline evidence and budget

- [TinyUSB memory controller](sim/usb.cpp) runs the pinned host core, actual VIA-adjusted hub driver, MIDI class, endpoint FIFOs and shared callbacks. The four-port hub and Bravo CDC are models. Sound card and APC configuration bytes come from [R79](../r79/fixtures.py). Both non-MIDI devices stayed mounted and idle through mk2 → Sim → mk2. Six configurations, 18 incoming events, 165 lamp packets with stalled writes. A separate [Live test](test.cpp) checked all 55 actual Panel messages twice, shared-index reuse, old detach, malformed input, timer wrap and 200,000 packets across two desktop threads.
- At 120 MHz, each core has 120,000 cycles per millisecond. Call USB continuously. The pinned tasks process up to 16 events each per pass. The adapter takes up to 16 PC packets per poll and eight lamp writes per controller per heartbeat. A stable 55-lamp snapshot needs seven writable heartbeats, plus USB scheduling and any stalls. Live recomputes lamp state every 12 blocks.
- The 128 FIFO slots reserve 32 APC, 16 guest, 32 PC, 32 Sim and 16 replay events. Live drains up to 64 per block and defers dispatch once its musical queue reaches 16 entries to leave room for sustain fan-out. A backlog can take more than two blocks. Inspect CDC `PORTS` for PIO ticks, descriptor count, current mounted interfaces, peak poll time, per-origin packets, drops and accepted versus completed lamp messages. Ticks alone establish no attachment.
- [Desktop stress](load.cpp) ran 16,000 blocks, 16,258 Sim packets, 120,464 lamp writes and 942 blocked attempts with zero queue or music drops. [Wall times](results/offline.txt) describe the desktop with modeled I/O. Physical IRQ time, actual rendering headroom and hub wire latency remain for the bench.

| WeAct RP2350B, Cortex-M33 softfp | ELF text | BSS | Flash image |
|---|---:|---:|---:|
| Stock Live | 465,764 B | 223,860 B | 467,784 B |
| R96 gated | 472,724 B | 225,784 B | 475,992 B |
| R96 enabled | 472,972 B | 225,784 B | 475,992 B |

The enabled link leaves 282,424 B from BSS end to heap limit before runtime allocations. The host instance uses 2,848 B. Two lamp caches add 456 B. These are static link figures.

## Reproduce from labs/usb-descriptors

```sh
bash r96/build.sh base
bash r96/build.sh
bash r96/test.sh
bash r96/sim/tickets.sh
make test-hub
/opt/browser-venv/bin/python -B r96/page.py "http://$(hostname -I | awk '{print $1}'):8111/"
```

[The build](build.sh) extracts the pinned tree into ignored storage. It uses Arm GCC 12.2.1, Pico SDK bddd20f, TinyUSB dae3f9a and Pico-PIO-USB b186e36. Set `PROBE_CACHE` to an offline mirror containing the last two Git repositories. The optional ticket check reads Audio Buffers commit bd415ab266b6. The page check uses the running lab host.

Linked proofs are in `build/r96/source/labs/apc-emulator/build/live/{gated,enabled}/apc_live.{elf,uf2}`. Both share a single source. The build toggles `R96_HOST_POWER_CLEARED` with default OFF. APC Emulator owns the integrated release. These link checks do not authorize deployment.
