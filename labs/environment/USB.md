# Physical Pico bench

Adapted conceptually from the TinyRig USB hotplug provisioning: select physical USB ports and expose their changing device nodes, not the whole host bus. This is standalone and has no TinyRig runtime dependency.

## On the Linux Docker host (once)

Use rootful Docker Engine without user namespace remapping (agent UID 1000), systemd/udev and Python 3.9+. Connect the target Pico USB and the Pico Debug Probe USB; wire SWD from probe to target. Probe firmware stays intact. The actual physical port paths/VID:PID and board model must be confirmed on the server. USB access is built into the standard Compose service; no optional overlay or enable switch. The selected ports may be empty when the container starts and their devices can appear later.

```sh
./labs.sh usb-list
cp usb.example.json usb.local.json
# Edit usb.local.json with the actual two dedicated physical port paths and IDs.
./labs.sh usb-setup
./labs.sh prepare      # rebuild image with OpenOCD, picotool and USB tools
./labs.sh up           # starts/recreates shared container; preserves named volumes
```

Keep the target port dedicated to the Pico: its wildcard ID is intentional so arbitrary experimental firmware and BOOTSEL can enumerate. The probe example ID is 2e8a:000c; verify it and change if necessary. Only the exact selected ports are scanned; do not select a hub or a general-purpose port. Additional target Picos may be added later. Setup installs a root-owned udev helper, configuration, rules and tmpfiles entries. It refreshes selected nodes at add/change/remove, including after re-enumeration; tmpfiles recreates the directories at boot. If the host uses nonstandard boot ordering, ensure these directories exist before Docker auto-starts. `sudo /usr/local/libexec/minimidi-labs-usb sync` is a manual refresh. Do not run TinyRig and this bench on the same hardware concurrently.

The standard container exposes filtered USB, serial and ALSA device directories read-only as filesystem mounts, allowing actual character-device I/O. It permits changing minors for the relevant device classes but drops MKNOD; it does not mount the entire USB bus, grant privileged mode, mount the Docker socket or expose host disks. The selector checks actual device numbers and handles removal; it is best-effort hotplug isolation, not a hardened boundary against root-equivalent or malicious code. No global ALSA sequencer, USB packet monitor or unrelated sound cards are exposed.

## Inside the container

```sh
lsusb
ls -l /dev/lab-serial /dev/snd
aplay -l; arecord -l; amidi -l
picotool version
openocd --version
```

The host kernel must provide its USB audio/MIDI drivers. Use explicit ALSA hardware device names, not the default virtual PulseAudio sink, for physical tests. Raw MIDI can be tested through ALSA RawMIDI or appropriate libusb APIs; the global host sequencer is intentionally not passed through. Sysfs may list devices not accessible inside the container. USB node access, ALSA playback/capture and re-enumeration must be verified on the bench. Host services may hold audio/serial interfaces; coordinate release on the host if needed.

Use OpenOCD/CMSIS-DAP via the debug probe to flash and reset the target over SWD, independent of the target USB firmware. For a confirmed RP2040 target, a typical command with a lab-built ELF is:

```sh
openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg \
  -c 'adapter speed 1000' -c 'program build/firmware.elf verify reset exit'
```
Adjust for the actual chip, probe serial and ELF location. RP2350 may need a newer Raspberry Pi-compatible OpenOCD build. Picotool provides BOOTSEL-based USB operations where supported; it cannot guarantee recovery if the running USB firmware is broken. Use SWD recovery in that case. Do not program or reboot the debug probe itself. Do not automatically mount the target's MSC block device.

## Ownership

One shared YOLO container means all sessions can technically access the bench. The operator assigns one authorized hardware agent at a time; other sessions must not touch the devices. This is a coordination rule, not enforced per-agent isolation. Retain the last working target ELF/UF2 and record how to recover it. Stop the container before changing the bench configuration or physically moving the devices. The host selector remains installed until the operator removes its udev rule/config/helper/tmpfiles entries. No host setup, actual device access or flash has been performed by preparing these files.
