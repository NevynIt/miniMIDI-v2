"""Bundle the workbench, measured Studio kits, verified scores and WebAssembly."""
import base64
import csv
import gzip
import hashlib
import json
import io
from pathlib import Path
import struct
import sys
import subprocess
import zlib
import zipfile

root = Path(sys.argv[1])


def enc(payload):
    return base64.b64encode(payload).decode()


def rows(path):
    with open(path) as f:
        yield from csv.DictReader(f)


def bundle(version, expected):
    kit = root / 'kit' / version
    image = (kit / 'disk.img').read_bytes()
    assert len(image) == 16 << 20 and not any(image[1 << 20:])
    names = ['MANIFEST.TXT', 'START.HTM', 'APC.HTM', 'AFTER.MMS', 'GLASS.TXT', 'QUIET.LUA']
    digest = hashlib.sha256()
    files = []
    for name in names:
        raw = (kit / 'miniMIDI' / name).read_bytes()
        crc = zlib.crc32(raw)
        files.append([name, len(raw), crc])
        for offset in range(0, len(raw), 2048):
            block = raw[offset:offset + 2048]
            digest.update(struct.pack('<H', len(block)) + block)
        digest.update(struct.pack('<HI', 0, crc))
    if digest.hexdigest() != expected:
        raise ValueError(f'Studio kit v{version} differs from the R34 capture. Check STUDIO_DIR.')
    return enc(gzip.compress(image[:1 << 20], mtime=0)), files


sd, usb, files, disks = {}, {}, {}, {}
for r in rows('../r13/trace.csv'):
    if r['streams'] == '0':  # independent random seeks have no stream cursor
        continue
    batch = sd.setdefault(r['source'] + r['streams'], [])
    assert int(r['request']) == len(batch)
    batch.append(int(r['us']))
assert len(sd) == 8 and all(len(t) == 1024 for t in sd.values())

for r in rows('../r34/usb/reads.csv'):
    if r['case'] in ('v1', 'v1q', 'new', 'newq'):
        batch = usb.setdefault(r['case'], [])
        assert int(r['index']) == len(batch)
        batch.append([int(r['sectors']), int(r['us'])])
assert len(usb) == 4 and all(len(t) == 431 for t in usb.values())

hashes = {name: h for h, name in (line.split() for line in Path('../r34/usb/wire.sha256').read_text().splitlines())}
for v in ('1', '2'):
    disks[v], files[v] = bundle(v, hashes[f'v{v}.wire'])

# The two pinned Studio releases carry the same board project. Decode only
# its bounded SQP1 payload, using the original three-slot Studio sequencer.
def score(version):
    project = json.loads((root / 'kit' / version / 'miniMIDI/AFTER.MMS').read_bytes())
    record = bytes.fromhex(project['bytes'])
    assert project['format'] == 'miniMIDI Studio 1' and record[:4] == b'MMS1'
    assert len(record) == struct.unpack_from('<I', record, 12)[0] <= 18432
    assert zlib.crc32(record[8:]) == struct.unpack_from('<I', record, 4)[0]
    start = 456 + sum(struct.unpack_from('<5I', record, 20))
    assert record[start:start+4] == b'SQP1'
    return record[start:]


payload = score('1')
assert payload == score('2')
timeline = subprocess.check_output([root / 'usb-score'], input=payload)
afterglow = [list(map(int, row.split())) for row in timeline.splitlines()]
assert len(afterglow) == 354 and all(0 <= frame < 12*48000 for frame, *_ in afterglow)

fonts = Path('../../sequencer/web/fonts')
style = Path('style.css').read_text()
for name in ('Space', 'Plex'):
    url = 'data:font/woff2;base64,' + enc((fonts / (name + '.woff2')).read_bytes())
    style = style.replace('@' + name.upper() + '@', url)
    style += '\n/* ' + (fonts / (name + '-LICENSE.txt')).read_text().replace('*/', '* /') + ' */'
style += '\n' + (root / 'readonly/ff.c').read_text().split('*/', 1)[0] + '*/'

style += Path('saves.css').read_text() + Path('restore.css').read_text() + Path('sound.css').read_text() + Path('drives.css').read_text() + Path('bank.css').read_text() + Path('media.css').read_text()
snapshot = root / 'r91'
restore = dict(wasm=enc((snapshot/'restore.wasm').read_bytes()),
               card=enc(gzip.compress((snapshot/'day.img').read_bytes(), mtime=0)),
               results=json.loads((snapshot/'results.json').read_text()))
lab = root / 'r65'
saves = dict(wasm=enc((lab / 'saves.wasm').read_bytes()),
             card=enc(gzip.compress((lab / 'night.img').read_bytes(), mtime=0)),
             replay=(lab / 'replay.jsonl').read_text(),
             results=json.loads((lab / 'results.json').read_text()))
drive = root / 'r114'
launch = [dict(name=p.name, payload=enc(p.read_bytes()), crc=zlib.crc32(p.read_bytes()))
          for p in sorted((drive / 'flash').iterdir())]
# Only the MIT R98 release and numeric measurements enter this view.
def usb_bank():
    archive = root / 'r103/NIGHT8-USB.zip'
    with zipfile.ZipFile(archive) as kit:
        files = {name: kit.read('miniMIDI/NIGHT8/' + name) for name in ('HALO.BIN', 'BANK.BIN')}
    # Recreate R99's 24 to 48 kHz interpolation at the root and velocity 127.
    samples = struct.unpack('<5568h', files['HALO.BIN'][28:])
    pcm = b''.join(struct.pack('<hh', a, int((a+b)/2)) for a,b in zip(samples, samples[1:] + (0,)))
    assert zlib.crc32(pcm) == 0x4ba09cca
    logs = Path('../r103/results/usb.txt').read_text().splitlines()
    def fields(line):
        return dict(pair.split('=') for pair in line.split()[1:])
    runs = []
    for i, line in enumerate(logs):
        if line.startswith('LOAD '):
            load, proof, end = map(fields, logs[i:i+3])
            assert end['pass'] == '1' and load['result'] == '8' and proof['reads_during'] == '0'
            assert proof['crc48'] == '4ba09cca' and proof['panic'] == '0'
            name, = [name for name,raw in files.items() if zlib.crc32(raw) == int(load['crc'],16)]
            assert len(files[name]) == int(load['bytes'])
            runs.append(dict(name=name, **{k:int(load[k]) for k in (
                'bytes','start_to_bank_us','preload_us','reads','worst_us','arena_struct')}))
    assert all(sum(r['name'] == name for r in runs) == 2 for name in files)
    return dict(kit=enc(archive.read_bytes()), audio=enc(pcm), runs=runs)


def media_lab():
    # Allowlist the numeric traces and portable client. No device logs,
    # operator helpers, card metadata, board images or personal libraries.
    import importlib.util
    spec=importlib.util.spec_from_file_location('compare',Path('../r140/report.py'))
    compare=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compare)
    traces=compare.files()
    scores=compare.scores()
    src=Path('../r138')
    evidence=io.BytesIO()
    with zipfile.ZipFile(evidence,'w') as archive:
        for path in ('results/summary.csv','results/sd.csv','results/baseline.csv','results/paced.csv',
                     'results/save.csv','results/verify.csv','results/fixtures.txt','report.py','API.md',
                     'fixture.hpp','storage.hpp','disk.cpp','phrase.hpp','paced.hpp','shield.hpp',
                     'client.hpp','model.hpp','native.cpp','native.sh','prepare.sh'):
            info=zipfile.ZipInfo('r138/'+path,(2026,12,22,0,0,0))
            archive.writestr(info,(src/path).read_bytes(),zipfile.ZIP_DEFLATED)
        for name in ('summary.csv','usb.csv','save.csv','verify.csv','paced.csv','vectors.txt','crc.txt',
                     'usb-scores.csv','sd-scores.csv','scores.csv','prepare.txt','hub.csv','link.txt'):
            info=zipfile.ZipInfo('r140/results/'+name,(2026,12,22,0,0,0))
            archive.writestr(info,(compare.results/name).read_bytes(),zipfile.ZIP_DEFLATED)
        archive.writestr(zipfile.ZipInfo('r140/report.py',(2026,12,22,0,0,0)),
                         Path('../r140/report.py').read_bytes(),zipfile.ZIP_DEFLATED)
    path=root/'r138'
    return dict(zip=enc(evidence.getvalue()),wasm=enc((path/'media.wasm').read_bytes()),
                usb=traces,scores=scores,reference=enc((root/'r140/score.wasm').read_bytes()),
                readings=json.loads((path/'readings.json').read_text()))


copies = [list(map(int, Path('../r121/results/'+name+'-us.txt').read_text().split()))
          for name in ('nightusb', 'simstudio')]
assert all(len(row)==1024 and min(row)>0 for row in copies)
data = dict(copies=copies, media=media_lab(), bank=usb_bank(), drives=enc((drive / 'disk.wasm').read_bytes()), launch=launch, afterglow=afterglow, restore=restore, saves=saves, wasm=enc((root / 'player.wasm').read_bytes()), sd=sd, usb=usb, files=files, disks=disks)
page = Path('index.html').read_text()
tokens = dict(MEDIA=Path('media.html').read_text(), BANK=Path('bank.html').read_text(), DRIVES=Path('drives.html').read_text(), RESTORE=Path("restore.html").read_text(), STYLE=style, DATA=json.dumps(data, separators=(',', ':')),
              CARD=Path('card.svg').read_text(), SAVES=Path('saves.html').read_text(),
              SCRIPT=Path('app.js').read_text().replace('/* SAVES */', Path('saves.js').read_text())
              .replace('/* RESTORE */', Path('restore.js').read_text())
              .replace('/* DRIVES */', (root/'r121/preview.min.js').read_text() + Path('drives.js').read_text())
              .replace('/* MEDIA */', Path('media.js').read_text())
              .replace('/* BANK */', Path('bank.js').read_text())
              .replace('/* SOUND */', Path('sound.js').read_text()))
for key, value in tokens.items():
    page = page.replace('@' + key + '@', value)

import runpy
page = runpy.run_path("../r197/build.py")["integrate"](page)
page = runpy.run_path("../r215/embed.py")["integrate"](page)
page = runpy.run_path("../r238/embed.py")["integrate"](page)
page = runpy.run_path("../r269/embed.py")["integrate"](page)
page = runpy.run_path("../r264/embed.py")["integrate"](page)
page = runpy.run_path("../r273/embed.py")["integrate"](page)
page = runpy.run_path("../r279/embed.py")["integrate"](page)
out = Path('build')
out.mkdir(exist_ok=True)
icon = 'data:image/svg+xml;base64,' + enc(Path('mark.svg').read_bytes())
for path, mark, home in [('index.html', 'mark.svg', '/minimidi'),
                         ('Object-Store.html', icon, 'https://ai.dweomyr.it/minimidi')]:
    tmp = out / (path + '.tmp')
    tmp.write_text(page.replace('@ICON@', mark).replace('@HOME@', home))
    tmp.replace(out / path)
