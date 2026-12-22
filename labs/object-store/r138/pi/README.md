# PiZero provider and handback

The physical path, full flash UID and current operator check are in the private R138 ledger. The PiZero is an independent RP2040. SPI0 uses GP18 SCK, GP19 MOSI, GP20 MISO and GP21 CS **on the PiZero only**. Never apply this map to the R9 panel.

Build offline in labs/object-store/r138 with the shared Git clone, Pico SDK bddd20f (2.1.1), GCC Arm 12, Python, CMake and Ninja. No network or board needed.

```sh
out=$(mktemp -d)
PICO_SDK_PATH=/opt/pico-sdk bash pi/build.sh "$out"
sha256sum "$out/cmake/files138.uf2"
```

Files138 is the installed read-only build, SHA-256 `5cf2fbe472a8c20ff5633f800b115740c0419364f1663eaf2edcda3e79935427`. No CMD24, f_write, disk_write or f_mkdir. The operator checked the exact ROM flash ID on the assigned port at every change, loaded with verification, verified separately, returned to the same UID and tested serial BOOTSEL again on the final image. The final normal reboot also returned the same UID with 20/20 pings. Both host clients closed. SD off, pins released, voice clear. No physical audio endpoints. Watchdog preserved at 2.5 seconds with the R137 timeout-to-ROM route. No forced hang test.

## R139

Start with [the client](../API.md), [PiZero](sd.hpp), [board glue](board.cpp) and [the CMake target](CMakeLists.txt). [prepare.py](prepare.py) builds on Stack Boot 554af8265ca5, retaining the Bench Link parser, 115200 CDC, USB MIDI, in-memory Reed, watchdog, id, ping, reboot, bootsel, sd, read and off. A control transfer test still uses the original R137 host helpers. The generated sd.c appends [sd_ext.inc](sd_ext.inc) and includes R137 reader.h. Keep those include paths. The original SPI reset runs at the requested 300 kHz. A valid SDHC CSD v2 and repeated CID check are required. The driver now checks CRC7 and CRC16 and uses 20,833,333 Hz on the 125 MHz system clock.

For your own application use static `files::PiZero device`. Set `device.service` to a nonblocking bool callback, returning false on cancellation. Call `device.start()`, check `device.same()` at operation boundaries and use one `files::Store` and `files::Sampler`. The loader owns the filesystem. Use `device.stop()` after explicit close and detach. A change of CID, block failure or removal expires the logical session. There is no physical card-detect input. Discard cached selections on explicit detach or I/O failure. Reidentify before starting a new session. Keep all reads out of the audio interrupt. Poll between sectors and during token waits, with no recursive storage access.

The reference board glue cancels on CDC disconnect, extra input while busy or a 90-second command timeout. Its raw SD controls are unavailable while a file session is active. Adapt the service callback and session lifetime to the live player. USB serial recovery and the original voice must remain usable. A request to `start138` opens an exclusive foreground session. `wav138` checks three real WAVs. `post138` counts free clusters and compares both FATs. `bench138 7 0` verifies the two fixture files and `phrase138` returns the R134 checksum. `pace138 8` exercises the 16 KiB paced sink. `off` ends the session. Use only under a new assignment with the R137 exact-port, full-ID procedure. The original R137 notes.py reference was run with its expected build string set to Files138.

## Save provenance

The one-shot writer and first read-only measurements are at 71b7c9869a28. The private stage build required a generated authorization.h binding the checked board UID, card CID fingerprint, capacity, volume, pre-save free count and a single operator command. These values and the writer UF2 are excluded from the handoff. Its preconditions no longer hold with the folder present. [port.py](port.py) and [collect.py](collect.py) record the R138-only operator steps, including the original cutoff. Use the private R137 handoff for a new assignment. No commands here start a round.
