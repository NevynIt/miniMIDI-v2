# Atlas on Alpha · R133 handoff

The R132 diagnostic plays into a private 48 kHz mono sum. It never opens a DAC, I²S, PIO host or USB audio route. The player runs privileged code only after an explicit command. This is a local cross-build and M33 CPU test. No physical panel or volume was used.

## Rebuild on the lab host

From `labs/dsp-vm` on this revision, using the local SDK and Arm GCC 12.2.1, run

```sh
bash r132/pack.sh
bash r132/check.sh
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
