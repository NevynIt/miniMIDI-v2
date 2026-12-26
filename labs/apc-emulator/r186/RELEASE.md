# R186 · Zero recovery · 26 December 2026

Use the [first boot guide](README.md) with miniMIDI-Zero-IT-1.5.img.xz (740627032 bytes, 2688 MiB extracted). Verify the [checksum](evidence/miniMIDI-Zero-IT-1.5.img.xz.sha256) before flashing. This is a muted software-tested candidate for Zero 2 W first and the original Zero W and Zero using the same ARMv6 hard-float userspace.

## Findings

The [December audit](evidence/old.txt) checked the original XZ digest, decompressed stream against zero-work/image.img and exact second partition against root.ext4. The shipped filesystem passed e2fsck. The old MINI-HAT.TXT said auto and site.py only matched the original non-W Zero model prefix. This excludes both W models, independently of whether a HAT works. The old network required a protected setup profile, started with WirelessEnabled=false and rfkill default_state=0 and waited specifically for wlan0. It also tried to set IT and unblock Wi-Fi. Those settings establish a dependency on recovery. They do not prove which step failed on Jill's card. No evidence here identifies a bad flash, supply, RF fault or boot failure.

Built anew from the untouched 22 December Pi OS Lite armhf base. No modified December root, private configuration, credentials or signing material was copied. The fixed player starts after local filesystems. It retries the stock R162 SPI/GPIO panel and tolerates missing USB and radio. Driver open cannot detect an unplugged write-only display. No Pi Zero RP2040 header compatibility is implied. Early Linux status uses ACT heartbeat and ZERO.TXT. The optional local console uses the stock Pi user wizard with a physical marker.

Italy country request, initial Wi-Fi enabled, unblock, retry, detected interface, 2.4 GHz channel 6, no WAN sharing, fixed 10.42.0.1/24, standalone DHCP and numeric HTTP. No web administration, file browser, upload, network editor, generic control forwarding or shell. SSH units and discovery masked. The unprivileged HTTP process accepts fixed musical gestures. Anybody connected can hear the preview and control shared playback. Open HTTP supplies no confidentiality or abuse protection. Use the private card option around other people. The earlier web setup and import automation are omitted. Local console controls, private projects, prepared content and playback survive. The browser sends timed notes to slot 1 on Pi USB output. Its optional phone sound is a local Tines preview recorded digitally from this image's engine, not a live mix stream.

## Pins and checks

Linux source labs/apc-emulator 6f179b4e8a7589de5b81ac5599b39ea6ff2d0782, building from R180 208a1be and R178 e440397 with R162 06f5df3. Android 121a2e1 and stack-boot keys d929ff4 remained the latest relevant commits when checked. Applied the mk2 single-interface pairing, initial Pages, eight-message updates, complete repaint on connection, coexistence with a generic keyboard and first musical input enabling audio. Explicit mute remains effective. Linux keeps the full Android 64-bit mixing accumulators with final saturation, ALSA short-write handling and underrun prepare. RP2350 SRAM placement, USB FIFO paths, 32-bit compact accumulation and fixed voice budget are board-specific. No other target was rebuilt.

| Target | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|
| Zero 2 W compatible armhf | Pass | Pass | Pass | Pass | Pass | Pass |
| Original Zero W / Zero armhf | Pass | Pass | Pass | Pass | Pass | Pass |

Grades cover software only. [Common replay](evidence/final.txt) links the same player object and matches R178 gold (59 ordered events, 400000 stereo frames at 48 kHz PCM16LE and After.mmp, exact). Shared replay tests split, four-row boundaries, 32-step held edits, stream, unplug, Panic, missing assets and project recovery. The [extracted service tests](evidence/guest.txt) run the card's Python 3.13, ALSA null and engine under QEMU user ARM1176 and max AArch32, with simulated controller and HAT input. The latter is a compatibility run, not Cortex-A53 timing. They include all 136 GM choices, four songs, 64 active voices, ten-second overdub, undo and AAEEA mix through process restart. Android JNI exchange evidence remains R180. This round repeated local project save and reopen without a fresh APK run. [Browser test](evidence/browser.txt) used loopback Chromium muted, redirected only the socket address, and intercepted digital output. [Network rehearsal](evidence/network.txt) used process doubles. nmcli offline and dnsmasq syntax checks ran with guest binaries.

[Image inspection](evidence/inspect.txt) compares decompression, ext4 and scratch growth. Guest logs include firmware hashes, DTBs, kernel/initramfs matches, resize hooks, radio links, systemctl offline enablement and masks. The 43436s file has a CLM DATA marker without a separate blob. The OS initramfs handles partition growth and disk-ID rewrite once, then rpi-resize requests online root growth. Scratch resize only exercises filesystem growth. No suitable Pi full-system emulator was installed. Offline systemd-analyze could not create its runtime directory, so checks used systemctl --root, symlinks, entrypoints and explicit dependencies. PID 1 startup and first-boot transitions have not run. Real Wi-Fi association, regulatory acceptance, DHCP exchange, boot LED, pixels, controls, USB audio latency and sustained polyphony remain physical checks. Limits inherited from R180 include 32 MiB projects, RAM prints up to 60 seconds and idle autosave. Finish takes and save before replacing a song.

## Offline recipe

From labs/apc-emulator/r186 at REVISION, use a fresh build directory. Use Python 3.11, GNU tools, e2fsprogs, xz, libzstd, mtools, Chromium and Playwright. Keep the existing /mnt/data/zero-work kit with its cross GCC 12, startup objects, QEMU, armhf runtime and base.img. Source is the official 2026-12-22 raspios-trixie-armhf-lite.img.xz with decompressed SHA-256 3a120b6bd98aab534922013693c1a75b509658f8ad87cd18ce7b39a1fac4089c. The builder checks it before writing. Retain /mnt/data/Crossing-1.5/R178 and R180 and /mnt/data/miniMIDI-parity/R162. R178 contains original Pocket WAVs, generator, vendor notices and the separate TimGM GPL-2 source SF2 and license. These and Pi OS package sources and notices must accompany redistribution. This is a local handoff only.

~~~sh
export OUT="$PWD/build/release"
bash build.sh
bash extract.sh
bash guest.sh
python3 -B network_test.py
PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B browser_test.py
~~~

Run python3 audit.py separately for the original card audit with its XZ, checksum and private work images present. The audit never prints private values. Rebuild timestamps can change image digests. The release checksum identifies the tested file.
