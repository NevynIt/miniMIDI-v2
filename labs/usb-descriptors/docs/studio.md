# Keys and voice effects on one Pico

[Hear dry speech, processed speech and Keys](../artifacts/demo.wav) · [Raw four-channel recording](../artifacts/studio.wav) · [Load data](../artifacts/studio.json) · [Tested UF2](../artifacts/miniMIDI-rp2040-studio.uf2)

```text
USB MIDI 1–4 → select one → six-voice Keys ─────────────→ capture 1 + 2
USB playback 3 ┬──────────→ Robot voice → reverb ───────→ capture 3
               └────────────────────────────────────────→ capture 4
```

Open [the live bench](http://127.0.0.1:8111/), press **Connect Pico** and then **Start & listen**. Press A, D and G together, or hold the six-note button. Play the voice sample and compare Effects with Dry. The two meters by the keyboard show the change in busy time over the most recent polling interval. The panel below tracks averages and peaks since the last counter reset.

For DAW playback, activate the switches without starting the browser monitor. The monitor opens the physical ALSA capture device. Feed a microphone track or recording to playback 3 and monitor capture 3. Use headphones and avoid routing the return back to its input. There is no physical microphone input on this patch.

## Real processing cost

Measured on Linux 7.0.0-48-generic, RP2040 B2 at 125 MHz, 48 kHz PCM16, four channels in each direction. ALSA used 48-frame periods × 32 and 3 ms device queues. All trials ran duplex with CDC polling and **zero artificial work**. Five hundred milliseconds per chord included 360 ms held, about 120 ms of release and a short rest. MIDI echo was off.

| Workload | Duration | Core 0 avg / peak | Core 1 avg / peak | Worst block |
|---|---:|---:|---:|---:|
| Duplex loopback | 8 s | 9.54% / 39.3% | 1.05% / 1.1% | 13 µs |
| One voice | 8 s | 9.59% / 38.5% | 7.17% / 9.2% | 121 µs |
| Three voices | 8 s | 9.60% / 47.7% | 16.75% / 22.8% | 303 µs |
| Six voices | 8 s | 9.63% / 46.6% | 31.14% / 43.6% | 580 µs |
| Robot voice | 8 s | 9.54% / 45.1% | 4.95% / 5.0% | 66 µs |
| Reverb | 8 s | 9.59% / 33.8% | 23.88% / 24.4% | 323 µs |
| Both effects | 8 s | 9.59% / 43.0% | 25.37% / 25.9% | 344 µs |
| Six voices + both effects | **180 s** | **9.67% / 42.3%** | **55.23% / 67.6%** | **900 µs** |

The busiest measured block had **at least 433 µs** left in its 64-frame period. That margin is specific to this score, envelope settings, controller rate and USB host. Refer to the [meter and timing boundaries](design.md#measurement-boundaries). The [30-minute run](measurements.md) used the earlier synthetic workload.

**The three-minute run** checked all six fundamental frequencies in 360 chord windows, counted all 4,320 MIDI note events and compared 8,640,000 dry samples bit for bit. Capture 1 and 2 matched. A 700 Hz test signal produced the expected sidebands near 614 and 786 Hz. A tail remained after the input stopped. The Pico reported no in-stream queue faults, MIDI drops, missed blocks or gaps above 1.8 ms. After playback closed, capture continued briefly and the post-stop reading recorded one underrun. The saved four-channel WAV preserves the first four seconds, including the calibration tone. The mono preview skips the tone on the two speech excerpts.

Resetting during recording with six held notes restored silent startup. Linux read the same 521 device and configuration bytes. Each MIDI cable played the instrument when selected and ignored the test chord on another cable. The browser test checked actual nonzero samples reaching Web Audio. Browser playback adds latency and can depend on network conditions.

## How the port works

- The [copied DSP-VM sources](../dsp-vm/NOTICE.md) include [Keys](../dsp-vm/examples/keys.rack) and [Robot voice](../dsp-vm/examples/ring.dsp). The [host build](../host/patch.cpp) runs the original Fixed16 VM to derive pitch increments, envelope times, controller tables and gains.
- Core 1 runs [specialized C++ for these two patches](../src/studio.hpp). It shares the rack allocator, Q15 arithmetic, phase table and native ring operator with the VM. The two-oscillator voice has velocity, envelope and residual-corrected decay. [Parity tests](../tests/studio.cpp) compare 35,840 frames per patch with the interpreter. This measures a compiled implementation of fixed patches. General bytecode dispatch and live patch editing are outside this timing result.
- The new mono reverb mixes four damped feedback combs through two allpass stages. Turning off both effects restores the normal signal path. Keys replaces channels 1–2 and an enabled effect replaces 3–4. Tone switches override individual returns. Unclaimed channels follow loopback or silence.
- Core 0 tags and queues MIDI. Core 1 processes up to 16 events per block. A full 128-event queue counts a drop and resets the instrument to avoid stuck notes. Changing cable also clears the voices. Both cores keep running with the DAW stopped.
- All MIDI channels work, with the on-screen keyboard using channel 16. CC64 sustains, CC71 changes decay, CC72 release, CC73 attack and CC74 colour. CC123 releases notes and CC120 stops them. The last four patch parameters are shared by all voices.

## Replay

From the lab directory with exclusive access, build and flash the studio UF2 as in the [README](../README.md#build-and-flash). Close the browser monitor before using the CLI.

```sh
python3 host/console.py quiet "patch 7 1" clear
# Send from the DAW on MIDI cable 1 and use the audio routes above.
python3 host/console.py status
python3 host/console.py quiet
python3 host/studio.py --seconds 8 --combined 180
python3 host/verify.py --reset
```

The first patch argument sums 1 for Keys, 2 for Robot voice and 4 for reverb. The second selects a 1-based MIDI cable. The CDC `studio` array reports mask, cable, active voices, peak voices and processed events. The [benchmark](../host/studio.py) writes to `build/studio-results`. It uses the included [synthetic voice](../artifacts/phrase.wav), created with FFmpeg's Flite filter and its SLT voice.

```sh
ffmpeg -f lavfi -i "flite=text='Mini MIDI. This is my robot voice.':voice=slt" -ar 48000 -af volume=0.8 build/phrase.wav
```
