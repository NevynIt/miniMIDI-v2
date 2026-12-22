# R114 · Alpha’s two read-only drives

[Try both drives](https://ai.dweomyr.it/minimidi/object-store/#drives) · [Test record](results/offline.txt) · [Browser checks](results/browser.txt) · [Adapter contract](disk.hpp)

**Offline result.** Live on the WeAct RP2350B links with one native mass-storage interface, two logical units, four MIDI cables, CDC recovery and stereo USB audio descriptors. The pinned TinyUSB device stack answered GET_MAX_LUN with **01** on the simulated control endpoint. Its bulk responses reproduced all 1,600 sectors. A real computer, cable, card, USB controller, operating system mount, timing and speaker were outside this test.

Jill selected **whole-card read-only access on her trusted computer**. LUN 1 passes card LBAs through unchanged, including sector zero, partition tables, free space and deleted material. A PC can copy private bytes. No filesystem filtering or host authentication is implied. Supply the reader only when approved for that computer. Keep card data, identifiers, logs containing paths and real disk images private.

| WeAct test link | LUN 0 | LUN 1 |
|---|---|---|
| [R114-absent.uf2](artifacts/R114-absent.uf2) | MMLAUNCH, 768 sectors | Unbound, NOT READY 02/3A/00, even if an SD is fitted |
| [R114-simulated.uf2](artifacts/R114-simulated.uf2) | Same bytes | TEST IMAGE ONLY, 832 sectors, FAT12 SIMCARD begins at sector 32 |

The two files are **offline storage fixtures** for a future assigned operator. Neither probes SD, writes flash slots, enables the PIO hub or configures local audio pins. They contain Live’s sequencer, digital renderer and native control loop. Use APC’s integrated release for travel. The [Live patch](live.patch) is the exact isolated test harness. An owner integrating the disk into current Live should keep that release’s existing player, USB host, speaker, recovery and Panic path.

## Use it

Open MMLAUNCH → START.HTM. Play silently on the illuminated keys. Enable sound and use A S D F G or Play phrase for a browser-only preview. Escape or Stop ends it. The launcher includes RECOVER.TXT and VERSION.TXT. It makes no device request. To run R115, find the show directory on the other drive and open its own START.HTM. Drive letters and the actual card label are host dependent. SIMCARD has an explicit test marker only.

In the lab page, select **Two drives**, inspect the last sector, read the partition start, try a write and eject one disk. Choose **No card** and select unit 0. Night keys ZIP contains the exact three flash files. The browser runs [the same C++ callbacks](disk.cpp) in WebAssembly on generated data. The separate native tests exercise USB protocol, slow storage and Panic. No hardware controls are hosted.

## Reproduce

From `labs/object-store/r114`, use an empty absolute path. All changes to other producers' sources occur in private build copies. The build uses Git, GNU patch, CMake, Ninja, Arm GCC 12.2.1, Pico SDK 2.1.1, host GCC, Python 3, Node, Playwright and local source caches. The scripts use Live `7abeff13487f`, TinyUSB `dae3f9a366bf` and Pico-PIO-USB `b186e36bea0f`. Override PICO_SDK_PATH and PROBE_CACHE for another lab container.

```sh
out=$(mktemp -d)
bash build.sh "$out"
bash test.sh "$out"
cmp results/offline.txt "$out/result.txt"
# Optional live workbench checks in the Labs container
bash ../web/build.sh
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright node browser.cjs "$out" http://127.0.0.1:8105
```

[build.sh](build.sh) regenerates the role definition with Live’s own Lua exporter and uses USB Descriptors’ profile generator and MIT [pico-drive packer](../../usb-descriptors/pico-drive/README.md). [verify.py](verify.py) reconstructs the UF2 payloads, checks RP2350 ARM-S family and addresses against the binaries, checks recovery strings and excludes the hardware SD reader and flash programming functions from both deployable fixtures. Hashes are in the test record. Different SDK or compiler builds can change them.

| Link | Flash bytes | Static SRAM bytes | Heap gap before allocations | UF2 file bytes |
|---|---:|---:|---:|---:|
| Absent | 165,488 | 233,532 | 290,756 | 331,776 |
| Simulated | 188,120 | 234,068 | 290,220 | 376,832 |

Flash runs through `__flash_binary_end`. Static SRAM runs through `__end__`, including Live’s 12 KiB core 1 stack array. The gap ends at `__HeapLimit`, with two 4 KiB scratch stack reservations beyond. Allow additional queue allocations, including 128 events and six stereo blocks. No measured peak or PSRAM assumption. The disk object alone measured 13,693 B text and constants including 11,932 B of stored flash image, 93 B BSS before link. Free flash-drive clusters are synthesized as zero. The optional SPI reader object fits 560 B including one 512-byte private sector. The native profile retains 10 endpoint directions excluding EP0. LUNs share bulk OUT 06 and IN 86. The second unit adds no endpoint, DMA or IRQ. A long command can delay the other disk.

## APC integration

1. Replace the one `pico-drive/disk.cpp` source with [disk.cpp](disk.cpp) and add this folder and the generated header folder to the include path. Retain one MSC interface with `CFG_TUD_MSC_EP_BUFSIZE=512`. Generate `drive_image.h` from the exact [flash files](media/) with the MMLAUNCH command in build.sh. The firmware reads only that fixed array and fills its logical tail with zeros.
2. Apply [tinyusb.patch](tinyusb.patch) once to a **private** checkout of the pinned TinyUSB revision. This class patch cancels pending I/O on USB and bulk-only reset, guards deferred completions with a ticket, checks the entire READ10 range and transfer length, and preserves independent sense data. Keep it with the adapter. The unmodified GET_MAX_LUN handler subtracts one from the application’s count of two.
3. Before native USB initialization, bind exactly one verified read-only reader or leave it absent. Use the actual 512-byte sector count from the card, including all partitions. Reject a zero count, overflow beyond UINT32_MAX sectors and unverified geometries. Keep the reader and context alive until detached. No application write, filesystem writer, repair, SD update or flash programming while exported. Ejecting a LUN does not grant write access.
4. Keep `pico_drive_mount()` in `tud_mount_cb`. Add `r114::disconnect()` to `tud_umount_cb`. The class reset hook handles reset even without an unmount notification. On removal or identity uncertainty call `r114::removed()`. Finish USB detach and identify the replacement afresh before rebinding. Never serve a new card under an old mapping.
5. One foreground owner on core 0 services both USB tasks, emergency input, MIDI and CDC. Then call `r114::poll(time_us_32())` and a bounded reader step. The 250 ms sector deadline starts at the first poll, handles counter wrap and cancels the exact token. Do not block on card readiness or reenter the USB task. No storage calls on the music core.

A custom reader receives `start(ctx, uint64_t token, uint32_t lba)`. Return true only if queued. Later, from that same foreground, call `r114::complete(token, sector512)` once, or pass nullptr on failure. `cancel(ctx, token)` must stop the work, release the bus and prevent late DMA into shared storage. A stale completion is discarded before reading its buffer. See [simulated.hpp](simulated.hpp) for a queued example. `stats()` counts submitted slices, faults, cancellations, stale responses, timeouts and resets. Submission counters alone cannot prove host receipt.

## What passed

- [wire.cpp](sim/wire.cpp) extends USB Descriptors R88’s memory controller with real control transfers and bulk-only CBW, data, stalls, clear-halt and CSW phases. It compiles the patched Live foreground and music tick with modeled SDK queues, identity and recovery sinks. It checks all sectors, 128 extra seeks per unit, capacity, MODE SENSE write protection, WRITE10, FORMAT, UNMAP, WRITE SAME, MODE SELECT, invalid LUN, malformed lengths and range ends. [partial.cpp](sim/partial.cpp) additionally splits every sector at a varying byte offset with guard bytes. Both reconstructed files match the sources byte for byte.
- Prevent, allow, independent ejection, reload and interleaved sense passed. The driver rejected old results during a new request, after bus reset, unplug, timeout and removal. Reset with a completion already deferred and removal before dispatch both passed. A failed second block returned 512 bytes of residue. A fresh request succeeded.
- With a 200 ms virtual SD wait, 200 USB MIDI messages reached Live with zero queue drops. 198 of 200 rendered blocks were nonzero. INFO replied. BOOTSEL and REBOOT reached simulated reset handlers. PANIC immediately invalidated six queued blocks despite a full 128-event queue. The next render latched stop, Record stayed blocked, fresh Play worked and Shift + Stop returned zero PCM. These are ordering checks. No physical timing, samples already handed to a controller or acoustic silence were measured.
- [card.cpp](sim/card.cpp) models CMD17, independently checks command CRC and supplies data CRC, variable delays, bad CRC, timeout, retry and missing response. All 832 sectors matched in permuted order. [browser.cjs](browser.cjs) verifies the extracted HTML offline in muted Chromium with disconnected output, no autoplay, phrase note sequence, keys, preference reload, immediate mute and recovery navigation.

## R121 panel recipe

Only under a separate physical assignment, use the primary BENCH, USB, R9-NIGHT and current handoffs. Confirm exclusive ownership, Alpha’s identity and the trusted computer. Preserve the probe, other boards and recovery. Keep sound off for the storage checks.

1. Recheck R95/R103 response and identification privately. If the card cannot be identified, keep it untouched, exercise the absent and SIMCARD fixtures separately and mark physical SD delivery open. A synthetic second drive cannot prove a real card.
2. With MSC **detached**, stage only the separately authorized fresh R115 folder. Sync, close, reread and verify the manifest and files. Retire the writer. Perform any R103 preload muted, then keep the volume read-only. The block reader requires exclusive SPI ownership. Serialize all local reads or suspend them after preload. Do not change any on-card volume label.
3. For an initialized block-addressed SDHC/SDXC on verified SPI1 GP10/11/12 with CS GP13 high, add [spi1.hpp](spi1.hpp) and `hardware_spi`. A compile-only SDK check instantiates all methods. In the actual authorized integration, use persistent objects and fail closed to the unbound drive on identification failure.

```cpp
static r114::AlphaSpi bus;
static r114::SdReader<r114::AlphaSpi> sd(bus);
// After trusted-PC approval, read-only identification and capacity checks
if (approved && !r114::bind(sd.reader(verified_sectors))) report_unavailable();
// At the end of each foreground USB service pass
r114::poll(time_us_32());
sd.step();
```

The [reader](sd_reader.hpp) issues CMD17 only, checks CRC16 and yields after at most 32 state steps plus one trailing clock byte. At 3 MHz, 33 bytes cost 88 µs of wire time before software overhead. Measure the actual limit, card latency, worst USB service gap, render deadlines, memory headroom and interference under copy. Keep the card fixed while exported. There is no independent hot-swap sensor in this adapter. On loss, invalidate before any replacement is admitted.

4. Verify one native identity, two read-only units, independent sense/eject where the OS supports it, original capacity and hashes of the delivered public files. Compare selected unchanged raw sectors privately. Exercise write rejection only on disposable images. The standard Labs container lacks MSC block nodes. Use an authorized trusted host session for actual mounted-file tests. Never take a device away from an active filesystem owner. Record any OS-wide eject separately.
5. Open both START pages in a fresh offline browser, verify the R115 marker and hashes, exercise a real edit, and distinguish local preview from explicit Alpha playback. Copy under MIDI and CDC load, inject a bounded reader failure, check Panic, recovery and absent-card startup. Finish silent with drives ejected, reader closed, verified player, idle probe and recorded handoff. These physical checks remain for R121.
