# Update the first R186 Zero 1.5 card

Only for an already booted R186 image (original XZ SHA-256 starts 2201b3b4). This cannot recover a Pi that never boots Linux. Leave earlier December images alone. Back up the card first. The update runs as root once. Use only this trusted package.

1. Shut down the Pi and insert the card into a computer. Decline any offer to format a partition. Open the small bootfs partition containing config.txt and cmdline.txt. Save a copy of cmdline.txt on the computer.
2. Copy the extracted LCD folder there. Check that LCD/update.sh exists directly beneath bootfs. Leave all files inside LCD unchanged. Remove NOHAT.TXT if present and you want to use the stock HAT.
3. In a plain text editor append a space and the following text to the end of the existing single line of cmdline.txt. Keep the quotes straight and the file on one line. Do not replace the existing contents.

```
systemd.run="/bin/bash /boot/firmware/LCD/update.sh" systemd.run_success_action=reboot systemd.run_failure_action=poweroff
```

4. Safely eject and boot. The update boot can stay dark. It should remove that extra text, install the LCD revision and reboot automatically. Allow several minutes. Expect backlight, solid mint, miniMIDI splash, then player. The update leaves projects and network configuration alone. See LCD-LOG.TXT and ZERO.TXT on bootfs after safe shutdown. If installation fails, the Pi should halt. If the startup command is still present or the Pi fails to boot normally, restore your original cmdline.txt before retrying.
5. To revert after successful installation, add an empty UNDO.TXT inside LCD and repeat step 3 and 4. Remove UNDO.TXT afterwards. The original software backup remains on the Linux partition in /opt/minimidi-crossing15/pre-lcd.

Verified the ARM systemd generator with these arguments and tested install, version refusal and rollback on extracted files. No physical boot tested. The boot partition START.TXT remains the original guide.
