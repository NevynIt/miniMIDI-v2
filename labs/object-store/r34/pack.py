"""Generate a local Studio kit from USB Descriptors' built Studio directory."""
import sys, zlib, hashlib
from pathlib import Path

src, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
page = (src/'START.HTM').read_bytes()
assert b'<title>miniMIDI Studio</title>' in page[:512]
updated = page.replace(b'<title>miniMIDI Studio</title>', b'<title>miniMIDI USB v2</title>', 1)
assets = {name:(src/name).read_bytes() for name in ('APC.HTM','AFTER.MMS','GLASS.TXT')}
assets['QUIET.LUA'] = b'-- Inspect the mixer without changing it or playing notes.\nprint(mm.studio.get("master"))\n'
marker = b'<textarea data-t="code"'
assert updated.count(marker) == 1
example = (b'<details><summary>Quiet Lua example</summary>'
           b'<p>Read the master level. The score stays unchanged.</p>'
           b'<pre id="quiet-score">' + assets['QUIET.LUA'] + b'</pre></details>')
updated = updated.replace(marker, example + marker)
for i, data in enumerate([page, updated],1):
    root = out/str(i)/'miniMIDI'
    root.mkdir(parents=True,exist_ok=True)
    kit = {'START.HTM':data, **assets}
    manifest = ''
    for name, blob in kit.items():
        (root/name).write_bytes(blob)
        manifest += f'{name} {len(blob)} {zlib.crc32(blob):08x} {hashlib.sha256(blob).hexdigest()}\n'
    (root/'MANIFEST.TXT').write_text(manifest)
    print(i, manifest)
