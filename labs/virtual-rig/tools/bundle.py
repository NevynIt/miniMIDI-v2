"""Package the built workbench, including dependency notices, for localhost."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

with ZipFile('build/virtual-rig.zip', 'w', compression=ZIP_DEFLATED) as out:
    out.writestr('START.txt', '''miniMIDI Virtual Rig

Extract the archive. From the directory containing START.txt run

    python3 -m http.server 8106 --bind 127.0.0.1 --directory web

In desktop Chromium, visit http://127.0.0.1:8106/ in a normal browser window.
Use the same address and profile for every tab. Everything runs locally.

Open Mixer, choose Enable sound and leave that tab open. Open Sequencer and
press Play. In Rig, choose a sound to add a player, or click a player name
to edit it. Open APC Key 25, focus the keys and play Q E T. On the Steps
page, hold a step and play a key to edit the pattern. Switch back to Play
for percussion pads, scene launches and mixer encoders. Patchbay shows
each player as a MIDI input and audio source. Choose Wiring to drag cables.
In Mixer, Record mix captures the stereo master for up to two minutes.
Stop recording and choose Save WAV before closing the tab.

Panic silences all players until Resume. The session ends with the last tab.
The top-left miniMIDI link points to the authenticated Labs index, which is
outside this archive. Use the Rig tab to return to the local workbench.
''')
    out.write('../../LICENSE','LICENSE')
    out.write('docs/GRIDPICO-LICENSE','GRIDPICO-LICENSE')
    for path in sorted(Path('web').rglob('*')):
        if path.is_file() and path.suffix in {'.html','.css','.js','.wasm','.woff2','.txt'}:
            out.write(path)
