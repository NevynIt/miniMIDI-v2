# miniMIDI Zero • Italy • Crossing 1.5

Flash the .img.xz as a whole disk to a spare 4 GB or larger card. Writing the image erases that card. Verify the SHA-256 and use the imager's verify option. Skip OS customisation. Keep the December card intact.

With power disconnected fit the 240×240 Waveshare 1.3 inch LCD HAT in its correct orientation only on a Linux Zero header. Stock mode uses SPI0 and USB audio. Avoid I²S, PCM and other SPI owners. Add an empty NOHAT.TXT to the boot partition before powering up to disable it. Connect USB audio and MIDI to a powered hub on the data port. Power via PWR IN. Start with low amplifier volume.

Allow several minutes for first boot and disk growth. Watch the green activity LED, HDMI boot messages or the LCD. Linux requests the heartbeat LED trigger. The player runs independently of networking. Use the original Zero, Zero W or Zero 2 W. The original Zero needs a USB sound card for local sound and an AP-capable Wi-Fi adapter with a supported driver for the hotspot.

APC Key 25 mk2 starts on Pages. Press a key with USB audio connected for sound. Shift + Record toggles monitoring. Shift opens or closes Pages. In Files (top right), double-tap top pad 2–5 for a song, press Play. Shift + Stop All Clips invokes Panic. HAT button 1 toggles sound, 2 transport, 3 Panic. Up/down choose Play, Channel, Steps, Overview. Left/right change pitch, channel or stopped cursor. Press the stick to play or edit. Keep a second keyboard on channel 1. Connect the intended USB audio device first.

On W models join miniMIDI (open 2.4 GHz). Stay connected without internet. Open http://10.42.0.1:8080/ exactly. Enable sound for Pi USB audio or tick phone preview to play rendered Tines without a sound card. Nearby users can play, stop or mute. No setup page or SSH. For a private hotspot create PRIVATE.TXT on the boot partition with 12–63 letters, digits, underscores or hyphens. Reboot. The card holds this password in plain text. Invalid contents prevent AP startup. Remove that file to restore open operation.

Expect backlight, a solid mint test for about half a second, then a miniMIDI splash and the player. Two short backlight dips indicate a display startup or transfer problem. PLAYER ERROR means no player frames for 12 seconds at startup or 3 seconds during use. BUTTONS OFFLINE leaves the display running. The LCD retries independently. NOHAT.TXT skips both display and buttons.

If dark, check HDMI and activity LED. After safe shutdown inspect ZERO.TXT on the boot partition. An unchanged awaiting message means the diagnostic service has not written yet. Check image verification, card seating and supply before blaming Wi-Fi. A heartbeat alone does not confirm the player. Hat 1 indicates splash sent and player connected, not visible pixels. Check header, NOHAT.TXT and SPI conflicts. Radios 0 suggests no wireless interface. AP address no with radios present suggests a blocked radio, private setup error or activation failure. Try the numeric URL and disable mobile data switching. For silent keys check ALSA count, powered hub, USB sound card and monitor. Avoid removing power during disk writes. Use the local Linux console for shutdown if configured.

This is an offline-tested recovery candidate. Physical boot, radio range, USB devices and LCD wiring await confirmation.

Optional local administration requires physical access. Before first boot create an empty LOCAL.TXT beside START.TXT and attach HDMI and a keyboard. Complete Pi OS local user setup at the console. Remove the marker after setup. SSH stays masked. Use sudo poweroff at the console for a clean shutdown. For local diagnostics run systemctl status minimidi-crossing15 mini-radio mini-web mini-progress. The player runs without creating a login.
