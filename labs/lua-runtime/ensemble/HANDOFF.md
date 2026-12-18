# Lua · ready for integration

Copy page.html into the #lua wrapper and show.lua to the drive as SHOW.LUA. Uses Ensemble.lua, onLine, status, onStatus and send('quiet') as specified. No adapter or firmware changes needed. Uses existing Duet Lua bindings, keys A and B on current routes. Play from native prompt, exit any persistent shell first. All score lines joined as a single printable eval below 767 bytes. Stop all uses quiet. Board status provides heap and voice readback. Refresh page.html (7,195 bytes) over the initial 6,165-byte copy. Snapshot and browser tests passed. No hardware access.

## Verified

The 457-byte eval and all six snippets passed the native Duet Lua snapshot and actual Fixed16 rack. One full cycle produced 80 note-ons, 80 matching releases, 64 CC messages, 8 program changes and nonzero stereo audio. Host Lua peak 22,362 bytes for eval, zero after completion. Chromium tested the recording transport at 350 and 1280 px including connection, heap display, script edits, shell, quiet and disconnect. The fragment assumes id="lua" on its enclosing div. Use unchanged scripts in both Pico builds. Physical confirmation belongs to the USB integrator.

## Final page update

Please refresh page.html for the live 48-reading heap graph, named programs, shorter command echoes and standard command forwarding. show.lua is unchanged. Arm emulation against the RP2040 Duet-linked Lua archives passed the embedded and flattened serial score. Peak requested Lua bytes were 17,986 and 17,978 respectively. Both returned all tracked Lua heap, context and stack bytes. This is separate from the ensemble's actual board timing and free RAM. Standalone images are in build-tide/Tide-pico.uf2 and build-tide/Tide-pico2.uf2. They are separate demos and should not be used in the combined build. No hardware accessed here.

The final page.html is 7,195 bytes. Both UF2s and FAT12 files verified offline. The standalone build and DAW-only auto-start are documented in ../tide/README.md. Reproduce in this lab with make tide-check.
