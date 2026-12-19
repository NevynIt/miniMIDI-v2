# mMedia maintenance

Jill's original MIDI Media ZIP has been imported here. Follow the [shared guidance](../AGENTS.md) and [brief](BRIEF.md). Keep this sample browser independent of firmware builds. The [gallery](../../docs/showcase/README.md) consumes a checked static build.

## Verify the browser and release files

Follow the [setup and test commands](README.md#run-and-verify). After changing the app, regenerate both the local build and the offline gallery snapshot before testing.

    npm run build
    npm run snapshot
    npm test

For installed Edge on Windows, skip the browser installation and set $env:BROWSER_CHANNEL='msedge' in PowerShell before running npm test. Playwright launches a preview on loopback port 4179. Build again before rerunning tests after edits. The example in docs/check-lab.example.yml is inactive until reviewed and installed in the repo workflow directory.

## Preserve these boundaries

- Never commit user libraries, sample excerpts, vendor screenshots, rendered previews, third-party demo tracks, credentials or card paths. Keep generated test signals in code. Inspect staged changes including ignored files deliberately force-added. guard.mjs checks extensions, static assets and catalog fields. Review the content too.
- Keep catalog and credits useful without an SD card. Update docs/CATALOG.md alongside src/catalog.json. Keep atlas coordinates stable when reordering entries. Cite verifiable authors, identify publishers and mirrors separately, and leave uncertain authors unconfirmed.
- Use read-only, gesture-initiated access. Treat metadata, XML and filenames as untrusted. Resolve sample paths inside the selected file map. Never fetch paths from presets, upload user data, add analytics or require a cloud account.
- Preserve the shared player, compact header, separate comparison view, keyboard focus, cross-instrument navigation, bottom dock and autoplay preference. Leave text entry usable. Test changes with MIDI disabled as well as enabled.
- Keep SpessaSynth attribution visible. Recheck all dependency notices when updating the locked versions. Review large-bank memory use and run the real-card checklist before declaring parity.
- Keep the storage proposal in this lab until firmware owners agree to a contract. No changes to firmware, hardware or hosting are required for local testing.
