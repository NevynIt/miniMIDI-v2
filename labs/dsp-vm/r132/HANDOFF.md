# Atlas on Alpha · R133 handoff

The R132 diagnostic plays into a private 48 kHz mono sum. It never opens a DAC, I²S, PIO host or USB audio route. The player runs privileged code only after an explicit command. This is a local cross-build and M33 CPU test. No physical panel or volume was used.

## Rebuild on the lab host

From `labs/dsp-vm` on this revision, using the local SDK and Arm GCC 12.2.1, run

```sh
bash r132/pack.sh
bash r132/check.sh
bash r132/usb.sh
bash r132/arm.sh
# Use Unicorn 2.1.4 from the R35 requirements in the active environment
PYTHONPATH="build-r132/tools:${PYTHONPATH:-}" python3 -B r132/emulate.py
(cd build-r132 && sha256sum -c ../r132/results/player.sha256)
```

[Pack and trust anchors](PACK.md) were pinned at `7907a722b83f`. [The Alpha fingerprints](results/player.sha256) cover the standalone image and digital references. Use the same toolchain for byte comparisons. Investigate any drift before executing code. The pack, built firmware and test PCM remain in the ignored build directory.

## Two separate readers

1. **USB first in R133.** Follow the current R9-NIGHT handback, drive and volume verification, authorized single-writer staging into one unused directory, flush and protected reread of all 135 paths against `files.sha256`. Keep the installer manifest off the volume. Bind [Folder](folder.hpp) to that verified NATIVE number and a new nonzero session on the existing R103 FatFs host. Keep removal, detach and any rebind on the storage owner. Abort stale transfers and reopen the manifest before resuming. No second USB stack or flash disk symbols on this path. R132 exercised the folder against a temporary private file only.
2. **Flash comparison.** `build-r132/alpha/atlas.uf2` is the silent flash diagnostic. It expects a separate, unchanged `ATLAS.FAT` prefix at XIP `0x10200000` (offset 2 MiB, length 205824). Confirm this span is available and the board identity, recovery and permissions are current before any separate R133 installation. The player checks the entire prefix against its own SHA-256 before mounting the read-only reader. No volume bytes are compiled into this player. There is no installer in this round.

## Player and timing

Use CDC with one lowercase command per line. Start with `id` and independently prove recovery on the assigned panel before execution. `bootsel` calls ROM USB boot. A watchdog reset also requests ROM boot. Neither route was physically exercised here. `run` plays the five-second digital concert once. `panic` cancels the performance, drops pins and mutes until another deliberate run. `scan` runs the finite 128-attack checksum while idle. It is synchronous, so CDC commands wait until it completes. On missing media the player checks its built-in triangle and stays idle. Expect `b6cea7ac` for the concert and `617c50b1` for the scan (FNV-1a over unsigned 16-bit sample values). Keep the speaker path disabled.

Use [Concert](concert.hpp) and [Library](library.hpp) for integration. One aligned R35 arena and one pool per player. `Concert::start(media)` is a cold synchronous open while parked. `prepare` provides the serial flash baseline. It includes storage cost. Do **not** make a blocking USB read in the audio path.

- At a control boundary call `retire()`, `bank.request(program, earliestTick)`, then `bank.begin()`. A ready hit needs no ticket. A valid ticket gives the storage owner exclusive access to `bank.stage.get(media, ticket.id)`. Pass the result through a synchronized queue and call `bank.finish(ticket, result)` on the control side. Repeat as needed for shared imports. Never reuse Stage until its ticket returns. A cancelled request can finish late without changing a voice. See [the stalled owner test](latency.cpp).
- Commit once per 48-frame boundary before attacks, as in `Concert::audio`. Keep the old selection on any error or delay. A current or sounding page stays pinned until its last tail ends. The 126-selection bursts are an eviction stress test. For a real USB reader also measure paced browsing separately, counting genuinely late requests.
- Record request, read and verification, dependency reads, placement and link, commit, note-on, first matching sample, misses and peak SRAM independently. The CDC fixture reports aggregate setup and audio times. USB transport, competing panel jobs, interrupts, hardware deadline margins and recovery remain unmeasured. Use the benchmark as a comparison, never as physical clearance.

## USB reader correction and direct sector option

Use the **latest** [folder.hpp](folder.hpp) and [sectors.hpp](sectors.hpp). The original reader at the pack pin assumed FatFs could seek. R103 (`f11c27b5858d`) sets `FF_FS_MINIMIZE=3` and omits that API. The revised folder reader skips index rows in the same 64-byte destination on that build. The pack itself is unchanged. Check `sha256sum -c ../r132/results/pack.sha256` in the build directory before using the independent file list.

**Recommendation for R133** · Keep R103 read-only. Compare the simple folder reader with the verified sector map during a protected session. Run `bash r132/usb.sh` after pack generation for the [offline comparison](results/folder.txt). The M33 object file in each profile also checks the API at compile time. No USB port is opened.

```cpp
// Existing verified disk 0 only, 512-byte sectors. Allocate once in static memory.
static atlas::MappedFolder media;
static atlas::Concert concert;
auto rc = media.prepare(number, session, capacityInSectors, concert.player.bank.stage);
if (rc == atlas::Status::Ok) rc = concert.start(media);  // still parked
// On removal, detach on the storage owner and cancel pending work on the control owner.
```

This optional reader learns file-relative sectors from FatFs during **a full pass**. It records each sector separately, including when a file crosses clusters. It checks every executable row and payload before readiness and again on each cold load. Its knowledge expires with that mounted, verified, immutable session. No sector addresses come from untrusted pack metadata. The disk adapter must retain the R103 device, bounds, transfer lifetime and timeout checks, including invalidation on loss. Do not retain the map across a mount or change of media.

The R103-profile FAT16 fixture used 46 sectors for the slowest selection with the simple reader, 23 with seek enabled (`MINIMIZE=2`) and 3 with the map. A cache hit used zero. The map costs 1,660 B including a 512 B window and reader, plus a 1,630-sector preflight before playing. This is a startup tradeoff. Measure that preflight before making it the default. The separate mandatory installer comparison covers **all** 135 paths. The map's internal pass covers the executable set only. Directory layout, fragmentation, transport pacing and panel traffic can change the physical results.
