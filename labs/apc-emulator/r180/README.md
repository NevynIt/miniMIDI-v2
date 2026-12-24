# Crossing 1.5 for Linux Zero and Zero 2 W

Two opt-in packages for Raspberry Pi OS with systemd, Python 3.11, libasound2, libstdc++6, audio group and glibc 2.36 or compatible. Tested under CPU emulation with simulated USB. Live timing, physical USB, HAT, audio and systemd boot still need board testing.

## Install on the selected Linux system

Preserve an independent SSH or console session. Check **dpkg --print-architecture** first. On the original Zero use ARMv6 hard float.

~~~sh
tar xzf crossing15-armhf.tar.gz
cd crossing15-armhf
sudo ./install.sh
~~~

On the Zero 2 W with 64-bit userspace use

~~~sh
tar xzf crossing15-arm64.tar.gz
cd crossing15-arm64
sudo ./install.sh
~~~

For 32-bit armhf on a Zero 2 W use the armhf archive instead. This combination was not emulated. Installation verifies hashes and refuses replacement. No boot switches occur during install. Record which old service is active and enabled. Starting 1.5 temporarily stops both conflicting players including travel web controls. Keep the existing network recovery and import services.

~~~sh
systemctl is-active minimidi.service minimidi-crossing.service
systemctl is-enabled minimidi.service minimidi-crossing.service
sudo systemctl daemon-reload
sudo systemctl start minimidi-crossing15.service
music() { sudo python3 -I -B /opt/minimidi-crossing15/crossing.py "$@"; }
music status
~~~

For dedicated headless startup only, disable the previously enabled player and enable minimidi-crossing15.service. Leave only one player enabled. No network or console client is required while playing. Closing a client leaves the session running.

## Play without a display

Connect one USB audio output and APC Key 25 mk2. Unique USB roles bind automatically. **Shift + Record** toggles monitoring on the APC. Start muted. Tap Shift alone to open Pages. Top row pad 8 opens Files. On APC A, double-tap top pad 2, 3, 4 or 5 for Glass Harbour, Moon Kite, Red Line or Drum Room. This replaces the song and loads its mixed instruments stopped and muted. Save first. Enable monitoring again and press Play. Row 2 columns 2–8 choose Tines, Script, Brass, Cascade, Velvet, Kit or Hybrid for slot 1 by default. Row 3 columns 3–8 choose Bass through Pluck. Row 4 columns 2–3 choose Organ or Glass. Column 1 retains temporary player controls. APC B keeps its own page and regular Files controls.

Tap Shift then top pad 5 for Steps. Follow four rows through 4 → 5 and 8 → 9. Hold a step while playing a key across a boundary. The original step owns the edit. Tap Shift and row 2 pad 4 for 32 steps. In Macros capture in row 2 and recall in row 1. Shift + Stop All Clips invokes Panic. Play resumes. For the optional stock Linux R162 HAT, K1 toggles sound, K2 transport, K3 Panic. Up/down choose Play, Channel, Steps and Overview. Left/right change pitch, channel or stopped cursor. Press the stick to play or edit.

HAT defaults off. Check R162 WIRING.md, exact header and device tree first. Stock SPI0 and USB audio only. Avoid I²S on BCM 19–21, SPI1 and other SPI0 owners. With GPIO and SPI groups and permissions configured, use sudo systemctl edit minimidi-crossing15.service to add the following and restart the service. Remove this override to return to headless operation.

~~~ini
[Service]
Environment=HAT=--hat
SupplementaryGroups=gpio spi
~~~

## Local control and recovery

Check main in **music status**. Use **music bind ROLE ID** with a listed ID, or - to release. Roles are main, keys, piano, a and b. Free keys before assigning the same controller to piano. IDs use serial or USB location. Isolate ambiguous matches. After audio loss re-enable explicitly. The local Unix socket is private to the service and root.

~~~sh
music song Red-Line
music steps 0 8
music steps 4 16
music chain 32 3
music program 1 56
music mix 2 85
music enable
music play
music mute
music enable
music stop
music chain 2304 5
music save Night
~~~

Scenes A–E use 0–4. Lengths are 1–32. Chain entries occupy three bits each starting at the low end, up to eight entries. AEA is 32 and AAEEA is 2304. Stop before changing order or length. Mute drops buffered playback while the song and MIDI continue. Stop ends score playback. **music panic** silences notes and tape. **music resume** releases Panic.

- **music note 1 60 101** plays C4. Repeat with velocity 0 to release. Use **backing**, **activate SLOT**, **disable SLOT**, **program SLOT ID**, **target SLOT**, **kit 0**, **trim PAD PERCENT** or **route CHANNEL MASK** after music. Slots 1–16, programs 0–6 stock, 8–15 Pocket, 16–143 GM, 144–151 GM kits. Device trims persist for pads 0–63. **mix LANE VALUE** changes volume, add 1 to set mute with VALUE 0 or 1. Lanes 0–7. **copy** then select a step or clip on APC A. **paste** then tap the target twice.
- **music arm 2** starts score overdub, **music end** ends it. **music print 10** captures ten seconds of the internal mix then loops. Try **dub** during playback, play on the next lap, then **unloop**, **save Take**, **undo**, **loop**. Prints accept 1–60 seconds. Finish recording before saving. Monitor audio is 48 kHz stereo S16LE, 480 frames per block.
- **save NAME** creates a fresh verified MMP1 project under /var/lib/minimidi-crossing15. **load NAME** opens it stopped. Transfer .mmp files with service permissions and fresh names. Maximum 32 MiB. **boot NAME** selects a startup override, **boot -** returns to automatic recovery. **load -** resets the session to Crossing. **song NAME** loads a built-in with mixed instruments. Save before replacing work.
- Current.mmp checkpoints dirty sessions at five-second intervals while idle and on orderly shutdown. Last successful snapshot wins. Active playback, unfinished takes, power loss or a refused save may leave earlier work. Named files remain independent. Stop the service explicitly with sudo systemctl stop minimidi-crossing15.service.

## Rollback

In the original Zero armhf folder or the matching Zero 2 W archive folder, remove only your 1.5 HAT override if used. Run

~~~sh
sudo systemctl disable --now minimidi-crossing15.service
sudo ./install.sh remove
sudo systemctl daemon-reload
~~~

Restore the previous player's enabled and active states with systemctl enable and start as appropriate. Confirm minimidi-network.service. Saved work remains separate. TimGM6mb is separate GPL-2 content. Keep its original editable SF2, notice and GPL text in pack/GM and retain the MIT and GridPico notices. The release handoff includes Pocket source WAVs and generator under inputs/R178/android.
