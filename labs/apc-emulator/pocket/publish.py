"""Stage the tested Android build and its matching Pocket browser player."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

base = Path(__file__).resolve().parent
web = base.parent / 'web/pocket'
name = 'miniMIDI-Pocket-P85-R154.apk'
digest = 'd7322a76a37a0c6e981950eca75d32aff953f35fef890d01a85d358332f06331'
apk = web / name
if not apk.exists():
    apk = base / 'out/miniMIDI-arm64-test.apk'
data = apk.read_bytes()
if sha256(data).hexdigest() != digest:
    raise SystemExit('Expected the verified R154 ARM64 APK. Check evidence/R154.md.')
with ZipFile(apk) as package:
    if package.read('assets/index.html') != (base / 'app/assets/index.html').read_bytes():
        raise SystemExit('Run pack.py and check the Android assets against R154.')

html = (base / 'out/index.html').read_text()
link = (f'<a href="./{name}" download style="margin:18px 0;color:var(--mint);'
        'font-size:15px;letter-spacing:0">Download Android APK · ARM64 · test build</a>')
if html.count('</footer>') != 1:
    raise SystemExit('Check the Pocket download link placement.')
html = html.replace('</footer>', '</footer>' + link)
html = html.replace('</body>', '<!-- Pocket engine notices\n' +
                    (base / 'engine/NOTICE.TXT').read_text() + '\n-->\n</body>')
web.mkdir(parents=True, exist_ok=True)
(web / name).write_bytes(data)
(web / 'index.html').write_text(html)
