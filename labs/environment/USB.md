# Physical Pico bench

**The shared host is already configured.** Read the [bench handback](BENCH.md) before use. At handback, `3-1` was the Zero probe, `5-1` was A over USB-C and `3-2` was the [host-only webcam](WEBCAM.md). Keep the camera out of the USB selector.

For initial setup or a port change, the host operator connects the target and probe, then runs the following from this directory. The YD fixture has no application USB endpoint. Select it when it is visible in BOOTSEL or running USB-capable firmware.

```sh
./labs.sh usb-setup
```

Choose the numbers from the connected-device list (for example `1 3`). The script saves the physical ports and installs the host hotplug support. That's it. USB, serial, audio and RawMIDI from those ports are automatically available in the standard container, including after firmware changes, resets and BOOTSEL. VID/PID are displayed only to identify devices in the menu.

Use dedicated ports: anything subsequently plugged into a selected port can be accessed by the container. Run the same command to change the selection; Enter retains the previous selection. Stop active hardware work before changing ports. A host controller/topology change may require selecting again.

## Agent notes

- Only operate an explicitly assigned target. Match its path and full flash UID. Two RP2040 ROM devices can have identical USB serials. Leave the SWD debug probe firmware intact. Use OpenOCD/CMSIS-DAP for recovery if the target USB firmware stops working, and picotool when supported. Confirm the target chip and use a compatible OpenOCD version/configuration.
- Discover actual USB, serial and ALSA devices with `lsusb`, `ls /dev/lab-serial /dev/snd`, `aplay -l`, `arecord -l`, and `amidi -l`. Use the real ALSA device for USB audio tests, not the virtual PulseAudio sink. The host kernel must provide the relevant drivers. RawMIDI is exposed, not the global host sequencer or MSC block devices.
- All YOLO sessions share access. Only the operator-authorized agent may use the bench; retain working firmware and recovery instructions.

## Provisioning details

For rootful Docker Engine on Linux with udev/systemd, without UID remapping (agent UID 1000). The script stores port topology (controller, root-hub domain and downstream port chain) in `/etc/minimidi-labs-usb.json`. A root-owned udev helper refreshes selected character-device nodes under `/dev/minimidi-labs`; tmpfiles recreates the directories at boot. It does not expose the whole USB bus, grant privileged mode or mount the Docker socket. This is practical filtering, not hardened isolation from malicious root-equivalent code. If necessary, manually refresh with `sudo /usr/local/libexec/minimidi-labs-usb sync`. Do not run TinyRig on the same hardware concurrently.

Both RP2040s were accessible to picotool inside Labs in BOOTSEL. After application boot the probe exposed all four serial ports. See the [physical checks](BENCH.md#what-has-been-verified).
