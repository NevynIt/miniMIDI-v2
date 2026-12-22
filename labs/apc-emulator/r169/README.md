# Crossing v1 on Linux Zero and Zero 2 W

These opt-in archives run the R164 player on an existing Raspberry Pi OS installation. Offline CPU emulation passed. Live USB, physical audio, HAT, boot and sustained performance still need a separate Pi session.

## Choose the archive by userspace

Use a systemd installation with Python 3.11, libasound.so.2, glibc 2.36 or compatible, libstdc++6, libgcc and the audio group. Keep the existing travel player, recovery network and storage services installed. Confirm a local console or independent SSH session works first. The travel web controls leave service during a Crossing session. No image, network settings or credentials ship here.

### Original Zero, ARMv6 with hard float

Check that **dpkg --print-architecture** reports armhf on Raspberry Pi OS. From beside the archives run

~~~sh
tar xzf crossing-armhf.tar.gz
cd crossing-armhf
sudo ./install.sh
sudo systemctl daemon-reload
~~~

### Zero 2 W, Cortex-A53

When **dpkg --print-architecture** reports arm64 run

~~~sh
tar xzf crossing-arm64.tar.gz
cd crossing-arm64
sudo ./install.sh
sudo systemctl daemon-reload
~~~

For a Zero 2 W with 32-bit armhf userspace use the original Zero archive and instructions. Only the A53 with arm64 and the ARM1176 with armhf were emulated. The installer checks the userspace and file hashes, refuses replacement and never starts a service.

## Headless rehearsal

Note whether minimidi.service is active and enabled before starting. The Crossing unit conflicts with that unit to avoid two ALSA or HAT owners. Leave minimidi-network.service and the import path alone. This temporary switch preserves the travel boot choice.

~~~sh
systemctl is-active minimidi.service
systemctl is-enabled minimidi.service
sudo systemctl start minimidi-crossing.service
crossingctl() { sudo /usr/bin/python3 -I -B /opt/minimidi-crossing/crossing.py "$@"; }
crossingctl status
~~~

Check main in active before enabling. The factory has Tines on slot 1. No keyboard is required.

~~~sh
crossingctl enable
crossingctl note 1 60 101
sleep 0.4
crossingctl note 1 60 0
crossingctl mute
crossingctl load Crossing
crossingctl activate 10
crossingctl activate 2
crossingctl streams 3
crossingctl enable
crossingctl play
~~~

Hear the drum pattern. Try channel 1, channel 10 note 36, piano notes 48 and 67, or local notes on slots 15 and 16 for Wood and Dusk. On APC Key 25 mk2 tap and release Shift and press the fifth pad across the top row for Steps. Watch 4 → 5 and 8 → 9. Hold a step across the change and enter a pitch on the keys. The held edit stays at the original step. On a second APC choose Detail from the fourth pad of row two. Local navigation is independent. Main keeps playing.

~~~sh
crossingctl stop
crossingctl print 96000
crossingctl note 1 67 90
sleep 0.4
crossingctl note 1 67 0
sleep 2
crossingctl disable 2
crossingctl program 3 4
crossingctl dub
~~~

The two-second print loops after the first lap. Dub queues at the next wrap. Play slot 3 during that lap. Wait until status shows two takes, then try

~~~sh
crossingctl unloop
crossingctl save Night
crossingctl boot Night
crossingctl load Night
crossingctl enable
crossingctl loop
crossingctl unloop
crossingctl undo
crossingctl loop
crossingctl panic
~~~

Panic clears playback and held notes. Use resume then enable to start again. Mute drops the PCM handle while the score advances. No microphone capture. Use an explicit reboot selection only if desired. Set boot - for the factory, or load - to reset the session now. Project selection never enables playback. Save the original before Undo if you want to keep both takes.

## Controls and storage

- The local Unix socket is private to the service and root. Use the crossingctl function above. The status reply contains ALSA addresses, assignments, missing or ambiguous ports, applied step, enabled slot bitmask, held count, takes, diagnostics and files. Use journalctl -u minimidi-crossing.service for startup errors.
- Unique USB playback, keyboard and APC A can bind automatically. Identification uses USB product and serial, with physical path as fallback. Keep a serial-less device in its assigned socket. Duplicate serials remain ambiguous until isolated. Use **bind ROLE ID** with an exact port ID from status. Roles are keys, piano, a, b and main. First use **bind keys -** to free a keyboard for piano. The piano profile comes from the project. Each APC binds keys and panel together, with feedback sent only to its panel. **lights 0** or **lights 1** gives 55 four-byte packets and 73 key-light bytes in hex. No RGB strip is required. Unplug retires the affected roles. After playback loss check main and explicitly enable again.
- **note SLOT KEY VELOCITY** uses zero to release. **local SLOT STATUS KEY VALUE** also accepts explicit 144 and 128 with release velocity. **route CHANNEL MASK** replaces one generic input assignment, for example route 1 3 layers slots 1 and 2. Release held keys before repatching. **activate SLOT**, **disable SLOT**, **voices SLOT MIN LIMIT**, **program SLOT ID** and **single SLOT ID** operate on slots 1–16. IDs 0–6 are Tines, Script, Brass, Cascade, Velvet, Kit and Hybrid. Six voices and three rack pages are shared. If refused, free a slot and retry. **streams MASK** uses bits 1 and 2 for Wood and Dusk.
- **seek STEP** uses 1–32. **play**, **arm LANE**, **end**, **stop** control score overdubs on lanes 0–7. **print FRAMES** starts a fresh tape up to 384000 frames. **dub**, **loop**, **unloop** and **undo** operate on that tape. Unsaved prints are in RAM. The stereo output format is 48 kHz signed 16-bit. Live inputs are dispatched at a 240-frame block boundary.
- Put MMP1 files in /var/lib/minimidi-crossing with service ownership and access. To import a new file, stop transport and use sudo install -m600 -o minimidi-crossing -g minimidi-crossing while the service is running, choosing a fresh filename. Export with sudo cp. Use names of 1–48 letters, digits, underscores or hyphens without the .mmp extension in commands. **save NAME** verifies and creates a new file. **boot NAME** independently validates and persists a local name. **load NAME** only replaces the session on success. A missing boot project leaves the factory quiet with a diagnostic. Restore the named file and retry. The project limit is 4 MiB including prepared media. Do large file operations between performances.
- Optional persistent Crossing startup requires disabling the old player first. Only if wanted, run sudo systemctl disable minimidi.service and sudo systemctl enable minimidi-crossing.service. Remember the old enabled state. Never enable both. Startup remains silent.

## Optional stock 1.3-inch LCD HAT

Default off. On either Linux Zero, confirm the header, power-off orientation and SPI0 setup against R162 WIRING.md before use. Stock requires USB audio. BCM 19, 20 and 21 conflict with PCM/I²S. Leave off with PCM, SPI1 or another SPI0 owner. The RP2040-PiZero header is different. Only after independent checks, use sudo systemctl edit minimidi-crossing.service to add the following and restart the unit. This requires spi and gpio groups with access to spidev0.0 and gpiochip0.

~~~ini
[Service]
Environment=HAT=--hat
SupplementaryGroups=gpio spi
~~~

K1 sound, K2 transport, K3 Panic. Up/down choose Play, Channel, Steps or Overview. Left/right change pitch, channel or stopped cursor. Center holds a note or edits the applied step. **lane 2** targets the first melodic slot. K1 can resume after Panic. Status hat=1 means the driver opened. Remove this override to return to headless operation.

## Rollback

**Original Zero** uses the retained crossing-armhf folder. **Zero 2 W** uses crossing-arm64 or the matching armhf folder used during installation. In that folder run

~~~sh
sudo systemctl disable --now minimidi-crossing.service
sudo ./install.sh remove
sudo systemctl daemon-reload
~~~

Remove only a HAT override you added. If minimidi.service was previously enabled and you disabled it, run sudo systemctl enable minimidi.service. If previously running, run sudo systemctl start minimidi.service. Check its status and minimidi-network.service through the original console. Crossing project data stays in place. The normal temporary switch also rolls back on reboot with the original travel unit enabled.
