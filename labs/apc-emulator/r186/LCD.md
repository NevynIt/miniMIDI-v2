# Zero LCD startup revision

Use the LCD-labelled image with README.md. Keep the previous card intact.
The new mini-lcd service requests GPIO24 high before DC, RESET and SPI. It sends a solid mint frame for 420 ms, then the splash. The player and miniMIDI network services wait up to two seconds for the splash at boot. Base OS networking may already be running. A display failure permits headless playback and automatic LCD retries. A missing GPIO24 cannot be signalled by backlight. Inspect ZERO.TXT after shutdown. The SPI panel has no readback, so sent frames do not prove visible output.

The engine reads buttons separately and publishes the latest screen at 20 Hz via a private nonblocking Unix datagram socket. A failed button read releases held edits and schedules a retry. The display reports missing player frames after 12 seconds on startup or 3 seconds after connection and automatically recovers. No change to other targets.

Build from labs/apc-emulator/r186 with the R186 toolchain and a fresh output directory. Set OUT as described in build.sh. Run bash lcd_test.sh, bash extract.sh and bash guest.sh. The downloadable XZ was renamed after extraction verification. Logs alongside this file cover the synthetic LCD bus including an injected transfer failure, ARM guest player runs, image checks and shared replay. No board boot, physical LCD, button, radio or audio test.
