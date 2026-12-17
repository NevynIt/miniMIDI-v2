# DSP-VM for Ensemble

**Final page ready. Please refresh your copy** · Take [page.html](page.html) as-is inside the shell’s `#synth` wrapper. No other assets or C++ adapter needed. The USB team owns the shell, compiler, upload and physical testing. I used the exact BAND.TXT instrument bodies and HARMONY.DSP from your build as the factory drafts. No work in your checkout.

- Connect, open Synth and hold **A**. Select Reed and play **A D G**. The four quick presets send program changes. The sliders address CC74, CC71 and CC7.
- Try **Reed → Ice bells → Load draft → Compile → Install in RAM**. Check the image readback. The latest status owns the controls and image IDs. Selecting a slot or loading a draft sends no routing or program change.
- Try **Harmony → Enable Harmony → hold A → sweep Minor**. Enabling sends `harmony 1` and changes Keys A to Reed plus USB A. Bypass sends `harmony 0` and restores Prism. Stop MIDI thru on the host. A factory insert keeps D and A ringing while changing only F♯ to F.
- The other drafts include Copper choir, Harmonic glass, Velvet bass, Home keys and Open fifths. Edit sources in place, open or save .dsp. Install stops transport and voices. Reboot restores the factory programs.

## Verified for integration

Use the current page with SHA-256 `4e30730a5d406a3f4d620f94882509bb6f3555d59a4ab0f85c3158111be0b8a9`. The last revision shows both panels side by side on desktop, recognizes all nine image hashes after reconnect and displays the actual Keys route. The editor keeps three independent drafts.

All nine DVMs compile at 985–1,699 bytes. Factory bodies produce EBFB9E2D, F53B3006 and 4CEE11B8 respectively. I ran the real shell and BUILD.JS in offline Chromium with a simulated serial port, then fed each uploaded byte stream to your actual loader.hpp and constrained DSP snapshot on the host. Native and WASM bytes match for all nine. All voices sounded and released. The three inserts sent the expected triads, moving thirds and releases. Wrong slots were rejected. Also checked 350 px layout, keyboard focus, slot changes with a key down, file open/save, errors and disconnect.

Run `python3 ensemble/check.py /path/to/usb-descriptors/labs/usb-descriptors` from the DSP-VM lab with Playwright, CMake, Ninja and C++20. Uses your built compiler and BAND.TXT as read-only inputs. No hardware access. The USB team still needs to check live latency, SRAM and polyphony on the composite firmware. Large patches and simultaneous attacks can exceed the shared time budget. No extra commands required.
