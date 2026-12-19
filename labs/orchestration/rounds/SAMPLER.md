# Play the original sample libraries from SD on RP2350

**Proposed test, no measured polyphony yet.** Give the player a piano, a drum kit and a bank/program selector alongside Glass. Let Lua choose the initial palette, the sequencer play it and a VM effect process its output. Start with a native voice in the existing DSP lab. Loading its code dynamically is a separate experiment.

**The computer copies the original files once.** Keep the SoundFonts and Decent Sampler folders intact, including their relative paths. For the first tests prefer an uncompressed .sf2 and a .dspreset with its WAV folder. Other files can remain on the card. The [target](TARGET.md) is RP2350 with 8 MiB of planned PSRAM. The connected board A provides a smaller physical baseline.

## What to index

| Source | How it works | First useful subset |
|---|---|---|
| SoundFont 2 | FluidSynth is a player. A bank and program identify a preset. Presets combine instruments and instruments select sample zones. Several regions can sound for one note. [FluidSynth selection](https://www.fluidsynth.org/wiki/usage/loading-soundfonts/) and [Polyphone's format walkthrough](https://www.polyphone.io/en/documentation/tutorials/create-a-soundfont-from-scratch) | Choose one uncompressed SF2 preset. Resolve preset and instrument ranges, root pitch, tuning, gain, loop and envelope. Retain layered matches. Compare a few notes with FluidSynth on the host. |
| Decent Sampler | An ordinary .dspreset is XML describing external assets. Groups and samples define inherited key and velocity ranges, pitch, loops, triggers and round robins. Libraries can include a custom UI, modulation and effects. [File overview](https://decentsampler-developers-guide.readthedocs.io/en/latest/introduction.html), [groups](https://decentsampler-developers-guide.readthedocs.io/en/latest/the-groups-element.html) and [guide](https://decentsampler-developers-guide.readthedocs.io/en/latest/) | Begin with a loose preset and WAV folder. Flatten inheritance, alternate two hits on one key and preserve a release trigger. Report unsupported UI, effects, scripts, compressed containers or missing files visibly. |

[FluidSynth's optional dynamic loading](https://www.fluidsynth.org/api/settings_synth.html) brings samples into memory at preset selection and can allocate there. [Pinning](https://www.fluidsynth.org/api/group__soundfonts.html) keeps selected samples resident. Neither demonstrates sustained SD playback on a Pico. Use the desktop player as a comparison. Start with generated tones and owned or redistributable examples. Keep third-party banks local unless redistribution is permitted.

## Browser pass with the card on the computer

1. Select the originals in a local browser session. Read the required headers, preset tables and ranges on demand. No audio upload or bulk copy. A user-selected directory or relative file list supplies the library root. Save a versioned sidecar per source bank or preset in a separate miniMIDI index folder. Provide an index-only download for browsers without direct directory writes. Originals must stay byte-for-byte unchanged. Never mount a writable filesystem from both ends.
2. Include relative paths, file lengths, a source fingerprint and format version. Store the bank/program directory, resolved key and velocity zones, tuning, gain, envelope, trigger, round-robin group and sample references. Use fixed-width fields, explicit byte order and file-relative byte ranges. Store source rate, channel layout, encoding, bytes per frame and loop intervals in frames. Keep absolute pointers and physical card sectors out of the index.
3. For ordinary PCM16 SF2, locate the actual sample payload in the bank and resolve sample points and generator offsets into bounded reads in that file. Keep stereo links explicit. For a loose Decent Sampler preset resolve each WAV path relative to the preset, parse chunks and use its actual data offset. Never assume a fixed WAV header length. Check [SF3 compression](https://www.fluidsynth.org/wiki/SoundFont3Format/), packed libraries, encoded audio and 24-bit extensions separately. Report unsupported regions and reasons. A compressed stream needs a decoder and a suitable seek strategy. Never silently duplicate or transcode a bank.
4. Test sidecar size, bytes read and written, unchanged original hashes, changed files of equal size, a relocated library root, missing assets, stale indexes, truncated data, invalid loops and out-of-range references. Validate identity at load and on media change, before playback. Reject traversal outside the chosen library. Reindex stale files on the computer. Do expensive verification outside the audio thread.

## Native playback

1. Read the small directory and requested preset only. Seek into original files by the indexed byte ranges. Keep imminent blocks and voice state in internal SRAM. Use PSRAM for a bounded attack, loop and read-ahead cache keyed by source identity and range.
2. Resolve a note to one or more regions. Keep per-voice read position, pitch increment, envelope, release and loop state. Start with bounded linear interpolation. Test the final frame, interpolation over loop wrap, note-off, sustain, and velocity boundaries. Give each voice an explicit starvation policy and count every underrun.
3. Preload the beginning of each likely attack. Queue reads ahead for the remaining data from A's card. Keep SD operations outside the audio callback. Compare a compact sustained loop in SRAM with streamed tails. Try preset preparation ahead of a cue while leaving activation to the sequencer. A skipped cue never activates the prepared sound.
4. Test layer selection and tuning first, then compare PCM, attack delay, peak compute time, memory, missed deadlines and lost releases. Compare random reads to decoded reference slices and verify the source hashes again after the run. Record physical performance on the installed clock and firmware separately.

## Working budget

Budget 520 KiB internal SRAM and a distinct 8 MiB PSRAM on the intended build. Measure the smaller free pool on the current RP2040 independently. At 48 kHz, 16-bit PCM, normal pitch and no cache reuse, source demand is 96,000 bytes/s per mono stream. The following figures are arithmetic, excluding filesystem overhead, metadata and spare buffers.

| Workload | Source bytes/s | PCM for 50 ms |
|---|---:|---:|
| One mono stream | 96,000 | 4,800 B |
| Four mono streams | 384,000 | 19,200 B |
| Eight mono streams | 768,000 | 38,400 B |
| Eight stereo streams | 1,536,000 | 76,800 B |

A 20 ms mono attack for each of 24 zones takes 46,080 bytes. Four mono streams with 50 ms each plus those attacks take 65,280 bytes before overhead. The same attack policy over 88 keys and four velocity layers would require 675,840 bytes. That exceeds internal RAM alone but fits in the planned external cache. Even dedicating all 8 MiB to stereo PCM16 would hold only about 43.7 seconds at 48 kHz. Keep sustained playback streaming from SD. Count actual streams, including both sides of any layer crossfade. Pitching a 48 kHz source up an octave doubles its consumption rate. Measure tails of interleaved read latency as well as mean throughput.

[The last card report](../../probe-hub/docs/quiet-bench-results.md#storage-and-local-audio) found a locked card. No throughput was established. R12 can run without it. Jill is swapping media. R13 checks the replacement read-only before any assumptions about format, contents or speed. R14 should first play a drum kit, then a looped sustained note, then the longest playable layered chord. The answer can be a small instrument with character and measured limits.
