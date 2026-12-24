"""Stage the updated browser pages on the local, allowlisted Labs server."""
from pathlib import Path
import tempfile
lab = Path('/workspace/labs/usb-descriptors/labs/usb-descriptors')
dest = lab/'build/studio-live'
dest.mkdir(exist_ok=True)
for name in ['Classic.html','Guide.html','Studio.html']:
    src = Path('build/Studio-Live')/name
    data = src.read_text()
    assert 'href="/minimidi"' in data
    if name != 'Guide.html':
        assert 'window.openMidiTerminal = async' in data
        assert 'filters: [{ usbVendorId:' not in data
    if name == 'Studio.html':
        data = data.replace('<head>', '''<head><script>
if (/^#(synth|sequencer|patchbay|lua|crossing|projects|home)$/.test(location.hash))
  location.replace("Classic.html"+location.hash);
</script>''',1)
    with tempfile.NamedTemporaryFile(dir=dest,delete=False,mode='w') as f:
        f.write(data)
    Path(f.name).replace(dest/name)
server=lab/'host/server.py'
s=server.read_text().replace('"/studio/": "build/studio-live/Studio.html"', '"/studio/": "build/studio-live/Classic.html"')
key='        path = FILES.get(urlparse(self.path).path)'
if 'build/studio-live/Studio.html' not in s:
    assert s.count(key)==1
    s=s.replace(key,'''        route = urlparse(self.path).path
        path = FILES.get(route)
        # Keep the original packed desk as fallback for unstaged checkouts.
        live = {
            "/studio/": "build/studio-live/Classic.html",
            "/studio/Studio.html": "build/studio-live/Studio.html",
            "/studio/Guide.html": "build/studio-live/Guide.html",
            "/studio/Classic.html": "build/studio-live/Classic.html",
            "/studio/START.HTM": "build/studio-live/Classic.html",
        }.get(route)
        if live and (ROOT / live).is_file():
            path = live''')
if s != server.read_text(): server.write_text(s)
