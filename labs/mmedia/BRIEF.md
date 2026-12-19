# mMedia

**Browser lab · port 8107 · `/minimidi/mmedia/` · no round claimed**

## Sample browser preview

Build on Jill’s original MIDI Media prototype in [this lab](README.md). The gallery entry is `mmedia/`. A musician can audition three generated instruments, browse sources for 75 SoundFonts and 12 Decent Sampler packs, open a local collection read-only, and compare banks with the same MIDI song. Keep the player, comparison view, keyboard navigation, MIDI input, cover sheets, credits and local-only file handling together.

The [gallery](../../docs/showcase/README.md) publishes the static application and illustrations. The authenticated Labs workbench serves the same features with its own index link. No private collection, uploaded archive, local artwork or recordings belong in Git or the published files. The [release checklist](docs/ROADMAP.md) tracks real collection, hardware and attribution checks.

## Future miniMIDI integration

Extend the browser to [DSP-VM](../dsp-vm/BRIEF.md) instruments and effects and [Sequencer](../sequencer/BRIEF.md) songs. Today a MIDI file can drive a SoundFont comparison. Opening a miniMIDI project, managing files and playing through the device remain future work.

The [sampler study](../orchestration/rounds/SAMPLER.md) proposes separate, versioned indexes over the original files. The optional `library.json` only supplies display metadata. Coordinate any binary format with DSP-VM and Object Store before export.

## Possible next experiment

Discuss the size, ID and placement with Jill before scheduling. Use the same small SF2 and loose preset with WAVs in two locations.

- **USB mass storage**. Open an immutable [Object Store snapshot](../object-store/BRIEF.md) through the mounted folder. Show only the files exposed by [USB](../usb-descriptors/BRIEF.md). Omit one WAV, check the missing-sample warning and verify that the accessible preset still plays without writes.
- **Direct reader**. Open a copy of the complete folder, audition both instruments and verify identical source hashes before and after. Decide which edits or separate index downloads musicians need before adding writes.

Follow the [shared lab guidance](../AGENTS.md). Keep board work independent of this browser preview.
