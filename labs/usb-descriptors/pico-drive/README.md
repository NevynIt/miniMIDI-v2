# A demo drive for Pico labs

Flash one UF2. Open **PICOLAB → START.HTM** in desktop Chrome or Edge. Click **Connect**, choose **Pico Lab**, then switch On and Off. The board echoes each command and drives the LED on a standard Pico. The files work offline. Browser security requires opening the file and granting device access.

## First project

Use the Pico SDK with TinyUSB, Arm GCC, Python 3, CMake 3.17+ and Ninja. Set `PICO_SDK_PATH`. From this folder run

```sh
cmake -S example -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
python3 check.py build/demo_drive/drive_image.img build/extracted
```

Flash `build/demo.uf2` to an RP2040 Pico in BOOTSEL mode. Replace `example/start.html` and the command handler in `example/main.cpp`. Rebuild after edits. The starter uses a development USB identity. If you change it, update the browser filter too.

## Existing TinyUSB project

Copy this directory into your project. After defining the executable and before `pico_add_extra_outputs` add

```cmake
include(pico-drive/drive.cmake)
pico_demo_drive(my_target MYLAB web/demo.html web/README.TXT)
```

- Use a C++ target linked with `tinyusb_device`. Enable `CFG_TUD_MSC 1` and `CFG_TUD_MSC_EP_BUFSIZE 512`. Include one MSC interface with a free bulk endpoint pair in your descriptor. Keep your other device classes. See the [complete example](example/main.cpp).
- The component supplies the MSC callbacks for a single read-only volume. Remove conflicting disk callbacks. Call `pico_drive_mount()` from your `tud_mount_cb` to clear the eject flag. Service TinyUSB continuously. Keep flash available during reads.
- The first file becomes `START.HTM`. Additional files use uppercase DOS 8.3 names. Relative paths resolve from your CMake source directory. Use a short volume label with uppercase letters, digits or underscores. `VERSION.TXT` contains SHA-256 hashes. Up to 29 extra files fit. The packer grows the FAT12 volume from 384 KiB (759 data sectors) to 1,920 KiB (3,813 data sectors) as needed. Count the page and manifest in the total. Use the same version of `check.py` for both sizes.
- Inline scripts, CSS and assets for reliable local file access. Avoid localhost dependencies, fetch, ES modules and external fonts. Web Serial needs a CDC interface. A static manual or Web MIDI page can use a different transport.
- The generated image lives at `<build>/<target>_drive/drive_image.img`. The two FAT copies, directory and used clusters live in flash. Empty sectors are synthesized during reads. Check flash size and your link map, especially with a custom linker script. Pico SDK 2.1.1 uses `.flashdata` for flash-resident assets even with copy-to-RAM firmware.
- Eject before replacing the firmware. A content-derived volume ID helps hosts distinguish revisions. This component exposes only the packaged files. It does not expose user storage or arbitrary flash.

Adapted from GridPico revision 2fa0706, particularly `app/pack_pico_usb_drive.py` and `app/tests/pico7_readonly_drive_assets/extract_fat.py`. The C++ callbacks build on miniMIDI’s USB lab. See [MIT license](LICENSE).
