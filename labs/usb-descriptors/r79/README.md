# R79 · Swap gear mid-song

[Open the live hub](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [Firmware component](../usb-host/inventory.hpp) · [Hardware comparison traces](results/)

**Offline rehearsal for R57.** Choose **Start five streams → Run clock → Unplug**. Watch Studio Zero keep counting. Add another device on that socket, open one cable, then release the streams. An empty socket also accepts your own configuration bytes.

## Six replays

| Scene | Result |
| --- | --- |
| [Discover](results/discover.jsonl) | Four devices, 834 configuration bytes, 13 selectable functions. Zero stream buffers in use. |
| [Start five streams](results/band.jsonl) | Headset OUT, Studio IN, drive reads, APC keyboard IN and panel. The panel combines pad input with one exclusive LED return. |
| [Pull the headset](results/unplug.jsonl) | Unplug at 250 ms, reconnect at 500 ms. A late completion was rejected. Studio IN kept the same lease and matched **144,000 PCM bytes** over 750 ms. |
| [Swap twins](results/twins.jsonl) | Two identical DIN adapters returned in reverse order. Only the explicitly reopened input resumed. Studio OUT matched **96,000 PCM bytes** over 500 ms. |
| [Fill the bus](results/capacity.jsonl) | Two duplex Studio devices reserved 792 B/ms. The 208 B/ms microphone request failed with 168 B/ms left. Closing one Studio OUT allowed a retry at 800 B/ms. |
| [Seventh device](results/seventh.jsonl) | Six peripherals filled the table. Removing one let the seventh attach. The two simulated hubs have separate addresses. |

Both PCM comparisons used an uninterrupted native replay as the reference. The desktop test compared every byte. WebAssembly matched all 86 native events and the rolling checksums. The test clock advances in 1 ms steps. No audio was played, no USB device was opened and no media was mounted. R50 stays held.

## Modeled resource use

| State | Streams | Pipes | Pool used | Audio + feedback | Periodic estimate per ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Discovered | 0 | 0 | 0 B | 0 B | 0 µs |
| Playing | 5 | 6 | 5,376 B | 580 B | 468.252 µs |
| Headset removed | 4 | 5 | 3,840 B | 196 B | 161.321 µs |
| Reattached, awaiting selection | 4 | 5 | 3,840 B | 196 B | 161.321 µs |
| Released | 0 | 0 | 0 B | 0 B | 0 µs |

- The [Cortex-M33 size probe](target.cpp) built with Arm GCC 12.2.1, Thumb, softfp, `-Os`. The unlinked object has **4,480 B text**, zero initialized data and **12,108 B BSS** including an 8 KiB pool. Releasing a stream returns pages to that pool. The largest compiler-reported individual stack frame was 640 B. This excludes the USB stack, other applications, simulator and final link overhead.
- The RP2350 plan uses internal SRAM only. No stream buffers consume the planned 8 MiB PSRAM, flash or SD. The trial allows six peripherals, four active MIDI interfaces, 12 transfer pipes and 16 streams. Each MIDI direction/cable takes one 256 B page. Cables on one endpoint share a pipe. The panel uses two pages. Storage reserves four 512 B sectors. Audio reserves four maximum-size packets rounded up to pages.
- The model applies the [existing 960 B/ms admission policy](../usb-host/audio.hpp) and [full-speed transaction estimate](../src/full_speed.hpp) with a 900 µs periodic ceiling. Bulk transfers, hub polling, discovery, retry, CPU cost and the simultaneous PC connection still need measurement. The full-speed plan is optimistic. The firmware component defaults to a conservative 64 B gate because the pinned [PIO transmit path](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/b186e36bea0f3bcc2ee94ca1fa81e7f71281443a/src/pio_usb.c#L589) stages small packets. Try **Release streams → Limit each packet to 64 B**. Larger audio packets stay visible and cannot open.

## Inputs and boundaries

[Probe Hub’s saved configurations](../../probe-hub/docs/results/native.log) at 01:06:27 supply the headset (218 B), Studio Zero (439 B) and APC (145 B). [R19](../r19/README.md) supplies Studio’s 48 kHz reference. [R34](../../object-store/r34/discovery.txt) supplies the flash drive identity, geometry and class. Its 32 B configuration uses reconstructed bulk endpoints. The one- and four-cable fixtures use the [USB profile generator](../src/profile.cpp). [Fixture extraction](fixtures.py) runs offline.

The same [MIDI parser](../usb-host/router.hpp), [audio catalog and packet clock](../usb-host/audio.hpp) and [APC verification and LED encoder](../usb-host/patchbay.hpp) run in the native tool and the lab’s existing WebAssembly module. Device labels are presentation metadata. Only 09e8:004e on interface 1 with two cables both ways gets the cable-1 panel. Cable 0 stays ordinary. The page labels cables starting at 1.

Supported inputs are complete configurations up to 1,024 B with up to 36 choices per peripheral. MIDI 1.0 uses one bulk endpoint per direction per interface and up to 16 cables. The PCM parser supports its existing UAC1 modes and single-clock UAC2 with a supplied clock reply. MSC uses SCSI bulk-only read simulation. Unsupported formats, vendor protocols, MIDI 2.0, multiple clocks and real file operations remain outside this rehearsal.

[Traffic generation](traffic.hpp) writes signed 16-bit tags into the advertised PCM slots, alternating MIDI notes at 100 messages/s and synthetic storage blocks at 125 reads/s. A manual pad gesture and its LED reply are logged separately. Transfer completion is modeled. It makes no prediction of physical dropouts.

## R57 handoff

1. On core 0, pass a fresh hub path, temporary address, VID/PID, full configuration and actual UAC2 clock to `Hub::attach`. Keep the returned epoch. An identical device on the same socket after unplug is a new attachment.
2. Select by epoch and option. `open` preflights every budget and issues a stream lease. Bind the real interface and endpoint only after admission. On a driver refusal, cancel the pending operation and close that lease. Keep other streams untouched.
3. Recheck the lease when accessing a page or completing a transfer. Cancel hardware transfers before close or detach. Reopen explicitly after reconnect. The native stress test covered 2,000 reattachments and 4,000 stale completions.
4. Compare the JSONL event records after each change. Match `path`, interface, alternate, direction, endpoint and zero-based cable. Each path byte is one port, so 260 means 1.4. Compare descriptor bytes, active leases, buffer bytes and periodic nanoseconds. `units` counts PCM frames, MIDI messages, 512 B reads or pad presses. `fnv32` covers the deterministic data payload. Match that checksum only when replaying identical test bytes. Capture hardware CPU, transfers, missed deadlines and recovery latency separately.

## Reproduce

From `labs/usb-descriptors`, run `bash r79/check.sh` for native, WASM, Arm size, sanitizers and regressions. Use `make test-hub` for the fast check. Regenerate reference files deliberately with `node r79/compare.cjs --save` after rebuilding both executables.

The [browser test](page.py) takes the live lab base URL. It checks served files, download contents, hot-plug, budget retry, pasted descriptors, APC ownership and 17 viewport widths. It blocks API calls and external requests. Browser traces retain the last 2,000 events. The two idle reference files include an extra no-op release that the page disables.
