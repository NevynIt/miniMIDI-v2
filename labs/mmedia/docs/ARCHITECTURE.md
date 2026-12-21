# How the lab works

The static Vite build uses relative assets and can live below a repository subpath. There is no backend. The library and comparison views share one page so browser grants and local File objects survive navigation. Only the sound switch writes `minimidi.sound` in localStorage. The exact values are `on` and `off`. Missing or invalid values default to off. Load, pageshow and same-origin storage events restore the setting without starting playback. The external SpessaSynth site and source links are ordinary explicit links.

- src/main.ts owns the catalog, read-only picker, fallback, optional metadata, search, hash routing and object URL lifetime. The reference catalog appears before import. Play demo and Open folder each replace the grid with the selected library. Source links are matched by basename or known archive alias. Full relative paths distinguish duplicate files for playback.
- src/sound.js owns the single header toggle and Web Audio output. The menu link and switch move into the active modal. Switching off closes the gain before stopping transports, sampler queues, held MIDI notes and HTML media. No play request carries across a sound switch.
- src/night.js and src/reed.js preview the real R46 score and the current two-bar Reed waveform. A state change cancels the previous preview. src/web-editor.js uses the same sampler, controls and preview functions in a self-contained HTML download. Vite bundles it in memory. The original R90 firmware files and their measured sizes remain unchanged.
- src/scan.ts reads RIFF chunk headers and the SoundFont preset table with slices. Audio sample data is loaded by the synth on demand. The Decent Sampler scanner groups XML presets, resolves relative paths locally and records sample index, root, key range, velocity range, tuning and group number in each zone. It skips malformed presets, unsupported files and missing samples. XML is never injected into the UI.
- src/audio.ts makes short WAV previews from uncompressed AIFF mono or stereo PCM. It reads up to 8 MiB per referenced AIFF and converts at most ten seconds during import. WAV files use local blob URLs. The player chooses the closest mapped root and cycles equivalent matches. It approximates pitch and velocity. Effects, scripts, loops, full envelopes, complex layering, compressed AIFF and proprietary library archives are outside the preview scope.
- src/player.js and src/engine.js adapt the working SD player. SpessaSynth runs in a locally bundled AudioWorklet. The comparison view uses two synchronized sequencers and gain switching. Keyboard audition uses a separate synth. Large banks can exhaust tab memory, especially during comparison. The upstream standalone SpessaSynth application is linked separately.
- src/demo.ts generates four short PCM tones on demand. src/samples.js wraps them as two WAV files for a two-preset Decent Sampler bundle and two single-preset SoundFonts. A temporary file map passes these through the normal scanner. The illustrations are reused independently of the source catalog. None of the demo audio comes from a listed pack.
- src/songs.ts generates three original format-0 MIDI studies. tests/fixture.js shares the PCM file builders. Browser tests exercise the fallback chooser with temporary files, simulate the directory handle and MIDI input, check transport movement and measure a signal on the SoundFont output. Fidelity and hardware performance require separate listening and measurement.

## Deploying

Serve dist on the Labs port. For [GitHub Pages](../../../docs/showcase/README.md), refresh the Vite snapshot as described in the [README](../README.md#run-and-verify). The gallery rewrites the miniMIDI home link from /minimidi to ../ during assembly. Preserve credits.txt, atlas sheets and worklet JS with correct MIME types. Use HTTPS, no remote script dependencies, and allow local blob images and media if applying a Content Security Policy. Validate the final URL and refresh the comparison hash route. A future offline cache should cover only versioned application assets.

## API references

- [Read-only directory selection](https://developer.mozilla.org/en-US/docs/Web/API/Window/showDirectoryPicker)
- [Relative paths in folder input](https://developer.mozilla.org/en-US/docs/Web/API/File/webkitRelativePath)
- [Web MIDI](https://developer.mozilla.org/en-US/docs/Web/API/Web_MIDI_API)
- [SpessaSynth](https://github.com/spessasus/SpessaSynth)
