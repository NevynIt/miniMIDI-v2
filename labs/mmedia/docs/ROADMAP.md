# Release checklist

## Browser preview

The public build includes an illustrated source catalog and a three-instrument demo generated in the browser. The folder picker remains read-only. Catalog links lead to third-party sources. The following checks are still open for the original collection and deployment.

## Collection and release checks

- Test on a private copy of the full reference collection. The saved guide reported 5.62 GB, 75 SoundFonts with 2,347 presets and 12 bundles with 32 presets. Investigate differences by path. The synth may expose a different number of playable patches from the raw RIFF table.
- Review all 87 source links and attributions. Verify terms with original publishers, especially the Sonatina conversion. Check the three illustration sheets against the reference covers. Never publish supplier images from local bundles.
- Test real directory permissions, cancellation, repeat selection, card removal, browser fallback, duplicate filenames, large banks and broken presets. Listen to WAV and AIFF at multiple velocities. Check CPU and memory after several bank changes.
- Test a physical USB MIDI keyboard, sustain pedal, device unplugging, focus changes, touch screens and small displays. Compare two full GM banks on a long song and verify seek, pause and replacement position.
- Run the automated suite from AGENTS.md. Check the deployed network log for local-only processing. Confirm no media payloads in the repository or deployment.

## Next experiments

1. Add lazy, bounded AIFF decoding and memory budgeting for large banks. Expand the preview engine against well-understood, redistributable fixtures.
2. Offer a separate missing-pack view and optional stronger identity matching. Keep unrecognized user instruments playable.
3. Agree on a versioned media contract with firmware maintainers before proposing firmware/contracts/media-library. Define supported formats, naming and path limits, case handling, indexing and error recovery. Keep any binary index export separate from library discovery.
4. Consider an installable offline shell or a separate portable localhost release. If shipping a launcher, bind only to loopback, stop on Enter and close after the last tab disconnects. Review runtime licensing separately.
5. Explore instruments and effects created in [DSP-VM](../../dsp-vm/BRIEF.md) and songs created in [Sequencer](../../sequencer/BRIEF.md). Keep these formats distinct from sampled instruments and MIDI files. Discuss how mMedia should show dependencies and missing files across the miniMIDI ecosystem.
