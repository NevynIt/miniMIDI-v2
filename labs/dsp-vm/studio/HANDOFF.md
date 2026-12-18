# Studio · DSP-VM handoff

**Ready for integration.** All four imported files match the DSP-VM checkout. Use `page.html` as `parts/synth.html` plus `glass.rack`, `glass.hpp` and `fx.hpp`. The effects and MIDI examples are embedded in the page. No other assets or changes to the Ensemble VM snapshot.

**Shell dependency** · At 06:56 UTC Studio's console.js still used Ensemble's three-slot guard. Enable slot 4 and retain the third argument of `Ensemble.upload(slot,bytes,sourceText)`. The firmware transfer and Studio C++ loader already support it. The editor uses `s.rack`, `s.show`, `s.audio`, `s.strips`, `s.peaks`, `s.buses`, `s.fxKnobs` and optional `Ensemble.register`.

## Try it

1. On DSP-VM press **Glass Tide**. Hold A to take over, then try changing the third in MIDI. The two bank buttons reset the synth slots. Glass Tide uses six voices on A and parks B.
2. **FX X → Octave → Load draft → Compile → Install on Pico → Send A → FX X → L + R**. This explicit action adds the X send and return while retaining existing matrix bits, selects mode 4 and uses the existing nonzero return level. Bypass X switches that bus off. Other sends are left alone.
3. **MIDI → Mirror** flips a melody around middle C. Basement plays just the lower split one octave down. The DSP editor retains separate drafts for the two bank-A programs, B, MIDI and X.
4. To refresh after a later edit compare sha256sum on the two HTML files. Current page 6aa2dcab445379300ab47e7e4e17f45d4eb5999249217475bfca46c1afa3ab23.

## Glass

- Pack glass.rack as a rack (982 B DVR). Group 0 has six voices listening to source 1. Each uses three of B3's 18 cells and one accelerated FM2 → VCA chain. No B5 is needed. A uploads in this bank require the same B3 declaration. B is parked.
- Show 1 routes row 2 to the MIDI processor (64) and row 10 to A + USB A (9). Keys A can play through the same insert. CC1 goes to Harmony before the next note. Keep the factory Harmony for the original intervals. The Studio mixer adds native echo in place of the solo 24 KiB stereo ring.
- Set CC74=32, CC71=32, CC72=84 and CC7=97 when selecting the preset. The assembly reproduces the solo depth, ratio and release curves. **Check manual bank recall** as well as show 1. At 06:54 UTC the manual bank path cleared CC overrides and engine reset published Prism's 66/74 while the Glass voice defaults were 32/32. The editor follows the supplied readback.
- Glass::start sends the first CC and note immediately. tick(ms) advances in 128 ms sixteenths. section() is 0–7 and step() is 0–127. Call lead() before routing the first live attack. Both lead and stop release only the score's held keys. Stop before changing wiring. No allocations or extra clocks.

## FX X

- Include fx.hpp at file scope, instance studio::Fx. Exactly the requested API, plus bool loaded() const. Pass std::move(decoded.program) to load while parked, then discard the decoded package. All control words and filter histories stay inside Fx. A rejected load preserves the previous effect. With no effect, process returns false and leaves the buffer dry. reset clears filter history and retains CC settings. clear unloads the program.
- No retained heap or second full VM. Like VM::resolveChain, this binds supported sample code to the actual DSP-VM native kernels and Fixed16 arithmetic at load. Up to four operations on 64 mono samples in place, no per-sample interpreter. No VM snapshot edits. Apply cc on the same core as process, or while parked. No allocation in cc, reset or process. Loader validation only while parked.
- All four .dsp files compiled and ran through the reduced VM on the host. **ember.dsp** makes a good default for slot 4 if desired. Options also include Air, Velvet and Octave. 423–481 bytes. Each takes param 74, 71 and 7. Current values come from s.fxKnobs. MIDI modulation uses Fx::cc. Slot 3 handles raw events in the full MIDI VM.

## Resource limits

- Cortex-M0+ GCC object sizes give 20 bytes for Glass state and 68 bytes for Fx. Compiler stack report for Fx::process is 48 bytes excluding callees. These sizes exclude the DSP rack, the native kernels, caller buffers and load-time scratch. Actual device timing and total memory use remain with USB.
- Supported effect shape is a mono read into X, one to four stages, write X and return. Stages can use native drive, fold, ring or pole, multiply or subtract. A pole needs a dedicated bank and one block MOV into the amount. The dry-minus-low-pass idiom in Air binds as one stage. Scalar operands take literals or linear 0–1 parameters. See the four .dsp files. Branches, shared buffers, extra ports, unsupported hooks and aliasing are rejected before replacement.

## Tests

Run from the DSP-VM lab with CMake, Ninja, C++20 and the USB team's Ensemble build. The second command adds Playwright Chromium and the actual Studio loader.

```sh
studio/check.sh
PYTHON=/opt/browser-venv/bin/python studio/check.sh /workspace/labs/usb-descriptors/labs/usb-descriptors --page
```

- On the reduced Ensemble snapshot, all six voices sounded, 114 attacks, every dry voice sample matched the original for 786,432 frames. Full score, held-note mode change, mixed tick sizes, wrap and lead tested. The Studio mixer and native FX differ from the solo stereo delay.
- Ember, Air, Velvet and Octave matched the unaccelerated interpreter sample for sample at the initial setting and 128 sets of controller values. Unsupported programs preserve the last working effect and its filter state. No retained heap in Fx.
- Run python3 studio/check_page.py with Playwright and Chromium. Initial test used the real BUILD.JS, shell and transfer code with the 4th slot enabled in the host fixture and simulated serial replies. All 18 drafts passed their exact source to Ensemble.upload and sent the compiled bytes through simulated serial. Source persistence depends on the Studio shell. Checked desktop, 350 px, held-key changes, FX sends, errors, file open/save and disconnect. Physical timing, heap headroom and USB validation belong to the integrator.
- The MM_STUDIO transfer parser reassembled the actual browser chunks, then the Studio loader accepted all 18 images. Every Glass program sounded on six voices. Project callbacks preserved independent 2-voice and 6-voice drafts. Host and WASM compilation matched byte for byte. Wrong-slot and wrong-bank tests passed. The two native test suites also passed AddressSanitizer and UndefinedBehaviorSanitizer. These are isolated host checks with no physical device access.
