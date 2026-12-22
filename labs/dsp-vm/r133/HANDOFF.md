# Atlas for R110 · opt in only

**Keep the travel player independent.** The wired test on Alpha demonstrated the loader inside an R112 diagnostic. It did not fit Atlas into the complete APC Live player. Only enable native programs after measuring that specific build. Use the existing instrument on boot and keep Panic independent of storage.

[Hear both measured takes](https://ai.dweomyr.it/minimidi/dsp-vm/atlas.html#alpha) · [Results and build](README.md) · [Trusted objects](../r132/PACK.md)

## Play it

Hold D4, F4, A4, C5, E5 and G5 on Felt Organ. Select Neon Brass. Play D5 and F5 after Ready. Let go of the organ first. Browse the remaining sounds, then recall Felt Organ. Its page can move only after its last voice finishes. The test switched during the chord, checked all eight owners, reclaimed 67 pages over the take and read the first instrument again.

## Use the small part

- Take [the player](../r132/player.hpp), [pool and tickets](../r132/library.hpp), [verifier](../r132/verified.hpp), [mapped reader](../r132/sectors.hpp) and their R132 dependencies. Use [the R133 integration](show.hpp) for the two owners. The timing trace, R112 traffic generator and fixed desktop reference are diagnostic. Do not copy the whole test image into Live.
- Use the existing Alpha host, one verified read-only FatFs session and a single MSC owner. Match the drive and volume, verify the trusted pack and scope the map to that mount. Drop it on loss. Table and envelope share two pages, leaving 62 one-page roots. A native root has two direct fixups. Never dispatch unchecked code. These modules have the privileges of the firmware.
- On the music core retire released slots, consume a completed ticket and place and link it between blocks. Commit before the next attacks. Bind each voice to the current slot for its entire release. Keep a struck note on that slot if a newer request later finishes. No chasing late selections.
- On the storage core perform the row and payload reads and digest checks. Publish one completion via the atomic mailbox. Wait for its acknowledgment before reusing Stage. Keep MIDI delivery and lamp service in the transfer wait. An in-progress bulk request holds the bus until completion. Give new tickets priority over the next background request.
- Start at **2 KiB background reads**. In the 144 MHz duplex test all 126 successive switches took at most 16 ms once dependencies were warm. At 16 KiB the maximum was 43 ms. At 32 KiB some changes took 76 ms. Leave the old sound active until Ready. Preserve user control over retry. An immediate selection during another pending load can return Busy.
- Panic must cancel the pending selection, mute queued output and clear voices. The storage owner still owns a transfer in flight. Drop its stale result. The demo has unconditionally silent USB audio and observes the R112 lease. An audible build must retain the real output queue's mute and clear.

## Wired handback · 02:42 UTC, 22 December 2026

Alpha 5-1, WeAct RP2350B, `R133A rev=3 mhz=144 variant=on`. Flash UF2 SHA-256 `494588fb7de1786d29ca24c2f52d0fb8af09fab1faf8854d982c8e170ffb5c86`. The archive is separate in the previously erased 84 KiB span `0x10400000–0x10414fff`. The candidate at 2 MiB was occupied and left untouched. Native CDC `id` and `BOOTSEL` with LF worked, followed by exact-path ROM chip and UID checks, flash verification and return to CDC. Watchdog enabled. P2 service preserved.

The final session had `host=0`, `audio_oe=sd_oe=0`, no reads, held notes, capture or output traffic, ISO mode and alt zero, mute on. Bravo stopped and cleared. Probe 7-1 idle, slot 0, no pending operations, all bridges disabled, pins and pulls clear. Charlie 3-1 unchanged. Delta and its resident updater untouched. No SD or local audio. No real APC attached.

For the next **assigned** operator, use the primary BENCH guide and rediscover the current paths first. Alpha speaks native CDC `2e8a:0009`. Check `id`, `panic`, `iso`, `tour` and use `BOOTSEL` with LF on the verified Alpha. The probe stays intact. R133 requires no writer on a later visit. Keep `miniMIDI/NATIVE01` and `miniMIDI/NIGHT8` intact. See [final counters](results/start-stop.txt).
