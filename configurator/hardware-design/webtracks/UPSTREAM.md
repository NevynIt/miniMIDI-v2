# Web Tracks in miniMIDI Labs

[Web Tracks](https://github.com/namirsab/circuit-tracks-tools/tree/f064cee7fd9ba755ed768b152a7734ef7e9b114a/webapp) by Namir Sayed-Ahmad Baraza, version 1.3.0 at f064cee7fd9ba755ed768b152a7734ef7e9b114a. The [MIT license](LICENSE) applies to the upstream files. This is an independent fan project. Novation and Focusrite have no affiliation with this site.

The static application comes from the upstream webapp directory. It includes the original UI, browser synths and effects, sequencer, pack reader and writer, blank template and code-generated Web Tracks Starter pack. The bundled audio, patches and projects are synthetic. Upstream describes their generation in its [pack notes](https://github.com/namirsab/circuit-tracks-tools/blob/f064cee7fd9ba755ed768b152a7734ef7e9b114a/webapp/README.md#whats-bundled).

## Local adaptations

* Copy index.html, favicon.svg, css, js, data and pack from the pinned webapp and LICENSE from the repository root. Omit js/agent and the separate remote agent relay. The application serves its own files and needs no install step.
* Keep the upstream credits, remove external sharing metadata and the agent connection UI in the sidebar and welcome overlay, and reserve 40 pixels for Labs navigation. Text files have normalized trailing whitespace.
* Load js/midi.mjs from js/app.js. Standalone use keeps the upstream audio graph and IndexedDB restore. Linked tabs have separate in-memory workspaces. Save a pack or export a project before closing one.
* Controller mode intercepts the original live and sequenced notes in js/audio/synth.js and drums.js and routes them with their scheduled times. The master chain is disconnected. Sequencer stop cancels queued deliveries on that cable. Player mode plays incoming notes using the existing synth and drum engines and never echoes them.
* The link uses channels 1–4 for the two synth and two MIDI tracks, CC 80–87 for macro positions and channel 10 notes 60, 62, 64, 65 for drums. The attached player has the upstream software voices. Its sound, MIDI-track behaviour, macros and timing can differ from a physical Circuit Tracks. A physical instrument may use different MIDI settings. See [Novation's setup guide](https://userguides.novationmusic.com/hc/en-gb/articles/25494477003154-Circuit-Tracks-appendix) and [programmer reference](https://manuals.plus/m/c3c8852e44a3670465b945b6b57c19057929421f238925fbaa9b2d57c60357ef).

Use the wizard to open linked tabs. The standalone entry is the directory URL. The [browser replay](../../../../labs/hardware-design/controller-pages.cjs) exercises both roles and the standalone app with the same-origin Virtual Rig transport.
